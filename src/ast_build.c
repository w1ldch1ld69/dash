#include "ast_build.h"
#include "variables.h"

/**
 * Преобразует строку в целое число.
 * Если строка не корректна, возвращает -1.
 * Используется для определения файловых дескрипторов в перенаправлениях.
 */
int str_to_int(char *str) 
{
    if (!str)
        return -1;

    int number = 0;
    for (int i = 0; str[i] != '\0'; ++i)
    {
        if (str[i] >= '0' && str[i] <= '9') 
        {
            number = (number + str[i] - '0') * 10;
        }
        else
        {
            number = -1;
            break;
        }
    }

    if (number >= 0)
        number /= 10; // корректировка из-за умножения на 10 в цикле

    return number;
}

/**
 * Разбирает одно слово из строки ввода, обрабатывает кавычки и переменные окружения.
 * pos указывает текущую позицию в input, обновляется по мере чтения.
 */
char *lexer_word(const char *input, size_t *pos)
{
    size_t len = 0;
    size_t buf_size = BUILD_BUF_SIZE; 
    char *buf = malloc(buf_size);
    if (!buf) return NULL;

    int in_single = 0; // флаг одинарной кавычки
    int in_double = 0; // флаг двойной кавычки

    while (input[*pos] != '\0') 
    {
        char c = input[*pos];

        // Обработка одинарных кавычек
        if (c == '\'' && !in_double) {
            in_single = !in_single;
            (*pos)++;
            continue;
        }

        // Обработка двойных кавычек
        if (c == '\"' && !in_single) {
            in_double = !in_double;
            (*pos)++;
            continue;
        }

        // Прерываем слово при пробеле или метасимволе вне кавычек
        if (!in_single && !in_double && (isspace(c) || c == ';' || c == '|' || c == '&')) {
            break;
        }

        // Подстановка переменных окружения
        if (c == '$' && !in_single) {
            (*pos)++;
            size_t start = *pos;
            while (isalnum(input[*pos]) || input[*pos] == '_') (*pos)++;
            size_t var_len = *pos - start;
            if (var_len > 0) {
                char var_name[VAR_NAME_SIZE];
                if (var_len >= sizeof(var_name)) var_len = sizeof(var_name) - 1;
                strncpy(var_name, input + start, var_len);
                var_name[var_len] = '\0';
                const char *value = env_get(var_name);
                if (value) {
                    size_t value_len = strlen(value);
                    while (len + value_len + 1 > buf_size) {
                        buf_size *= 2;
                        char *tmp = realloc(buf, buf_size);
                        if (!tmp) { free(buf); return NULL; }
                        buf = tmp;
                    }
                    strcpy(buf + len, value);
                    len += value_len;
                }
                else
                {
                    value = local_get(var_name);
                    if (value) {
                        size_t value_len = strlen(value);
                        while (len + value_len + 1 > buf_size) {
                            buf_size *= 2;
                            char *tmp = realloc(buf, buf_size);
                            if (!tmp) { free(buf); return NULL; }
                            buf = tmp;
                        }
                        strcpy(buf + len, value);
                        len += value_len;
                    }
                }
            }
            continue;
        }

        // Расширяем буфер при необходимости
        if (len + 1 >= buf_size) {
            buf_size *= 2;
            char *tmp = realloc(buf, buf_size);
            if (!tmp) { free(buf); return NULL; }
            buf = tmp;
        }

        buf[len++] = c;
        (*pos)++;
    }

    buf[len] = '\0';
    return buf;
}

/**
 * Обертка для lexer_word для обработки целого слова сразу
 */
char *process_word(const char *val) 
{
    size_t pos = 0;
    return lexer_word(val, &pos);
}

/**
 * Создает структуру перенаправления
 */
Redirect *create_redir(RedirType type, int src_fd, const char *target)
{
    Redirect *r = malloc(sizeof(Redirect));
    if (!r) return NULL;

    r->type = type;
    r->src_fd = src_fd;
    r->target = target ? strdup(target) : NULL; // копируем строку цели
    r->next = NULL;
    return r;
}

/**
 * Создает узел последовательности команд ';'
 */
Node create_seq(Node left, Node right)
{
    Node tmp = (Node) malloc(sizeof(AST));
    tmp->type = NODE_SEQUENCE;
    tmp->seq.left = left;
    tmp->seq.right = right;
    return tmp;
}

/**
 * Создает узел фоновой команды '&'
 */
Node create_bg(Node arg)
{
    Node tmp = (Node) malloc(sizeof(AST));
    tmp->type = NODE_BACKGROUND;
    tmp->bg.node = arg;
    return tmp;
}

/**
 * Создает узел логических операций (&& или ||)
 */
Node create_logic(Node left, Node right, TokenType type)
{
    Node tmp = (Node) malloc(sizeof(AST));
    tmp->type = (type == TOKEN_2AMP) ? NODE_AND : NODE_OR;
    tmp->logic.left = left;
    tmp->logic.right = right;
    return tmp;
}

/**
 * Создает узел пайпа '|'
 */
Node create_pipe(Node left, Node right)
{
    Node tmp = (Node) malloc(sizeof(AST));
    tmp->type = NODE_PIPE;
    tmp->pipe.left = left;
    tmp->pipe.right = right;
    return tmp;
}

/**
 * Создает узел команды
 * - Разбирает аргументы
 * - Обрабатывает перенаправления
 * - Обрабатывает объявления переменных KEY=VALUE
 */
Node create_cmd(TokenStruct *tokens, size_t *index) 
{
    size_t i = *index;

    Node node = malloc(sizeof(AST));
    if (!node) return NULL;
    node->type = NODE_COMMAND;
    node->cmd.args = NULL;
    node->cmd.redir = NULL;

    size_t argc = 0;
    size_t cap = 4;
    char **args = malloc(cap * sizeof(char *));
    if (!args) { 
        free(node); 
        return NULL; 
    }

    Redirect *redir_list = NULL;
    Redirect **redir_tail = &redir_list;

    while (tokens->tokens[i].type != TOKEN_EOF) {
        TokenType t = tokens->tokens[i].type;

        // Прерывание при метасимволах конца команды
        if (t == TOKEN_SEMICOL || t == TOKEN_AMP || t == TOKEN_2AMP ||
            t == TOKEN_2PIPE || t == TOKEN_PIPE || t == TOKEN_PIPE_AMP) {
            break;
        }

        // Обработка перенаправлений
        if (t <= TOKEN_RBRACK) {
            RedirType rt;
            int src_fd = str_to_int(tokens->tokens[i - 1].val);

            switch (t) {
                case TOKEN_3LBRACK: 
                    rt = REDIR_HERESTRING; break;
                case TOKEN_LBRACK:     
                    rt = REDIR_INPUT; break;
                case TOKEN_LBRACK_AMP: 
                    rt = REDIR_INPUT_FD; break;
                case TOKEN_RBRACK:     
                    rt = REDIR_OUTPUT; break;
                case TOKEN_2RBRACK:    
                    rt = REDIR_APPEND; break;
                case TOKEN_RBRACK_AMP: 
                    rt = REDIR_OUTPUT_FD; break;
                default: free(args); free(node); return NULL;
            }

            i++;
            if (tokens->tokens[i].type != TOKEN_WORD) {
                free(args); free(node);
                return NULL;
            }

            Redirect *r = create_redir(rt, src_fd, tokens->tokens[i].val);
            if (!r) { free(args); free(node); return NULL; }

            *redir_tail = r;
            redir_tail = &r->next;

            i++;
            continue;
        }

        // Обработка аргументов и переменных окружения
        if (t == TOKEN_WORD) {
            char *processed = process_word(tokens->tokens[i].val); 
            if (!processed) { free(args); free(node); return NULL; }

            char *eq = strchr(processed, '=');
            if (eq) {
                // Объявление переменной KEY=VALUE
                size_t name_len = eq - processed;
                char *name = malloc(name_len + 1);
                if (!name) { free(processed); free(args); free(node); return NULL; }
                strncpy(name, processed, name_len);
                name[name_len] = '\0';

                char *value = strdup(eq + 1);
                local_set(name, value);

                free(name);
                free(value);
                free(processed);
                i++;
                continue;
            }

            // Добавление аргумента в массив
            if (argc + 1 >= cap) {
                cap *= 2;
                char **tmp = realloc(args, cap * sizeof(char *));
                if (!tmp) { free(processed); free(args); free(node); return NULL; }
                args = tmp;
            }
            args[argc++] = processed;
            i++;
            continue;
        }

        break; 
    }

    args[argc] = NULL;
    node->cmd.args = args;
    node->cmd.redir = redir_list;

    *index = i;
    return node;
}
