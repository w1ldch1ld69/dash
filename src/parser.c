#include "lexer.h"
#include "ast.h"
#include "ast_build.h"
#include "parser.h"

/**
 * Основная функция парсинга токенов в AST.
 * Освобождает память токенов после разбора.
 */
Node parse(TokenStruct **tokens) 
{
    size_t index = 0;
    Node tmp = parse_seq(*tokens, &index); // начинаем с последовательности команд (;)
    
    // Освобождаем память токенов после создания AST
    lexer_free(&((*tokens)->tokens), (*tokens)->tokens_i);
    free(*tokens);

    return tmp;
}

/**
 * Разбор последовательностей команд, разделенных ';'
 */
Node parse_seq(TokenStruct *tokens, size_t *index)
{
    Node left = parse_bg(tokens, index); // парсим первый элемент
    while (*index < tokens->tokens_i && tokens->tokens[*index].type == TOKEN_SEMICOL) 
    {
        ++*index; // пропускаем ';'
        Node right = parse_bg(tokens, index);
        left = create_seq(left, right); // создаем узел последовательности
    }
    return left;
}

/**
 * Разбор фоновых команд (с '&')
 */
Node parse_bg(TokenStruct *tokens, size_t *index)
{
    Node arg = parse_logic(tokens, index); // сначала парсим логические выражения (&&, ||)
    if (*index < tokens->tokens_i && tokens->tokens[*index].type == TOKEN_AMP)
    {
        arg = create_bg(arg); // оборачиваем узел в NODE_BACKGROUND
        ++*index;
    }
    return arg;
}

/**
 * Разбор логических операторов (&&, ||)
 */
Node parse_logic(TokenStruct *tokens, size_t *index)
{
    Node left = parse_pipe(tokens, index); // сначала парсим пайпы
    while (*index < tokens->tokens_i && (tokens->tokens[*index].type == TOKEN_2AMP || tokens->tokens[*index].type == TOKEN_2PIPE)) 
    {
        TokenType type = tokens->tokens[*index].type;
        ++*index; 
        Node right = parse_pipe(tokens, index); 
        left = create_logic(left, right, type); // создаем узел логики
    }
    return left;
}

/**
 * Разбор пайпов '|'
 */
Node parse_pipe(TokenStruct *tokens, size_t *index)
{
    Node left = parse_cmd(tokens, index); // сначала парсим команду
    while (*index < tokens->tokens_i && tokens->tokens[*index].type == TOKEN_PIPE)
    {
        ++*index; 
        Node right = parse_cmd(tokens, index);
        left = create_pipe(left, right); // создаем узел пайпа
    }
    return left;
}

/**
 * Разбор простой команды
 */
Node parse_cmd(TokenStruct *tokens, size_t *index)
{
    return create_cmd(tokens, index); // делегируем функции create_cmd
}

/**
 * Очистка списка перенаправлений
 */
void redir_free(Redirect *redir)
{
    while (redir)
    {
        Redirect *next = redir->next;
        free(redir->target);
        free(redir);
        redir = next;
    }
}

/**
 * Очистка массива аргументов команды
 */
void args_free(char **args)
{
    if (!args)
        return;

    for (int i = 0; args[i]; i++)
        free(args[i]);

    free(args);
}

/**
 * Рекурсивная очистка AST
 */
void ast_free(Node node)
{
    if (!node)
        return;

    switch (node->type)
    {
        case NODE_COMMAND:
            args_free(node->cmd.args);      // очищаем аргументы
            redir_free(node->cmd.redir);    // очищаем перенаправления
            break;

        case NODE_PIPE:
            ast_free(node->pipe.left);      // рекурсивно очищаем левый узел
            ast_free(node->pipe.right);     // и правый узел
            break;

        case NODE_AND:
        case NODE_OR:
            ast_free(node->logic.left);
            ast_free(node->logic.right);
            break;

        case NODE_SEQUENCE:
            ast_free(node->seq.left);
            ast_free(node->seq.right);
            break;

        case NODE_BACKGROUND:
            ast_free(node->bg.node);
            break;
    }

    free(node); // освобождаем сам узел
}
