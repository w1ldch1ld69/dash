#include "history.h"
#include "greet.h"
#include "raw_mode.h"

// Глобальная переменная для истории команд
history_t g_history = NULL;

/**
 * Очистка текущей строки в терминале.
 * Используется при навигации по истории.
 */
void clear_line(void)
{
    write(STDOUT_FILENO, "\33[2K\r", 5); // ANSI-код для очистки строки и возврата курсора в начало
}

/**
 * Инициализация структуры истории.
 */
history_t init_hist()
{
    history_t hist = (history_t) malloc(sizeof(struct history_t));
    hist->start = hist->end = NULL; // начало и конец списка пусты
    hist->len = 0;                  // длина списка 0
    return hist;
}

/**
 * Удаление первой (старейшей) команды из истории.
 */
int del_hist(history_t hist)
{
    if (!hist || hist->len == 0)
        return 1;

    history_node first = hist->start;

    hist->start = first->next; // сдвигаем начало
    if (hist->start)
        hist->start->prev = NULL;
    else
        hist->end = NULL; // если удалена последняя команда

    free(first->cmd);
    free(first);
    hist->len--;
    return 0;
}

/**
 * Добавление команды в историю.
 */
int add_hist(history_t hist, const char *cmd)
{
    if (!cmd || !*cmd) // пустые строки не добавляем
        return 0;

    // Если достигнут лимит HISTORY_SIZE, удаляем первую команду
    if (hist->len == HISTORY_SIZE)
        del_hist(hist);

    // Создаем новый узел истории
    history_node tmp = malloc(sizeof(*tmp));
    if (!tmp)
        return -1;

    tmp->cmd = strdup(cmd); // копируем строку команды
    tmp->next = NULL;
    tmp->prev = hist->end;

    // Добавляем узел в конец списка
    if (hist->len == 0)
        hist->start = hist->end = tmp;
    else
        hist->end = hist->end->next = tmp;

    hist->len++;
    return 0;
}

/**
 * Получение предыдущей команды в истории (стрелка вверх).
 */
const char *history_prev(history_t h)
{
    if (!h || h->len == 0)
        return NULL;

    if (!h->cur)
        h->cur = h->end;           // если курсор не установлен, начинаем с конца
    else if (h->cur->prev)
        h->cur = h->cur->prev;     // переходим к предыдущей команде

    return h->cur ? h->cur->cmd : NULL;
}

/**
 * Получение следующей команды в истории (стрелка вниз).
 */
const char *history_next(history_t h)
{
    if (!h || h->len == 0)
        return NULL;

    if (h->cur && h->cur->next)
        h->cur = h->cur->next;     // переходим к следующей команде
    else
        h->cur = NULL;             // если достигнут конец списка

    return h->cur ? h->cur->cmd : NULL;
}

/**
 * Добавление команды в файл истории.
 */
void history_append_to_file(const char *cmd)
{
    int fd = open("/home/w1ldch1ld/Documents/dash/history.txt", O_WRONLY | O_CREAT | O_APPEND, 0666);
    if (fd < 0) return;

    write(fd, cmd, strlen(cmd));
    write(fd, "\n", 1);
    close(fd);
}

/**
 * Чтение строки с поддержкой истории и редактирования.
 * Реализована поддержка стрелок и backspace.
 */
char *read_line_with_history(void)
{
    enable_raw_mode(); // включаем режим raw для считывания по символам

    size_t cap = 128, len = 0;
    char *buf = malloc(cap);
    if (!buf) return NULL;

    g_history->cur = NULL; // курсор истории в начале

    while (1)
    {
        char c;
        if (read(STDIN_FILENO, &c, 1) != 1)
            continue;

        // CTRL+D (EOF)
        if (c == 4)   // ASCII EOT
        {
            if (len == 0)
            {
                disable_raw_mode();
                free(buf);
                write(STDOUT_FILENO, "\n", 1);
                return NULL;   // сигнал основному циклу: exit
            }
            // если строка НЕ пустая — bash просто игнорирует
            continue;
        }

        // ENTER
        if (c == '\n' || c == '\r')
        {
            write(STDOUT_FILENO, "\n", 1);
            break;
        }

        // BACKSPACE
        if (c == 127)
        {
            if (len > 0)
            {
                len--;
                write(STDOUT_FILENO, "\b \b", 3); // удаляем символ с экрана
            }
            continue;
        }

        // ESC (стрелки)
        if (c == 27)
        {
            char seq[2];
            if (read(STDIN_FILENO, &seq[0], 1) != 1) continue;
            if (read(STDIN_FILENO, &seq[1], 1) != 1) continue;

            const char *hist_cmd = NULL;

            if (seq[0] == '[' && seq[1] == 'A')           // стрелка вверх
                hist_cmd = history_prev(g_history);
            else if (seq[0] == '[' && seq[1] == 'B')      // стрелка вниз
                hist_cmd = history_next(g_history);
            else
                continue;

            clear_line();
            greet(); // вывод приглашения

            if (hist_cmd)
            {
                len = strlen(hist_cmd);
                if (len + 1 > cap)
                {
                    cap = len + 1;
                    buf = realloc(buf, cap);
                }
                strcpy(buf, hist_cmd);
                write(STDOUT_FILENO, buf, len);
            }
            else
            {
                len = 0;
            }
            continue;
        }

        // Печатаемые символы
        if (c >= 32 && c <= 126)
        {
            if (len + 1 >= cap)
            {
                cap *= 2;
                buf = realloc(buf, cap);
            }
            buf[len++] = c;
            write(STDOUT_FILENO, &c, 1);
        }
    }

    disable_raw_mode(); // отключаем raw режим
    buf[len] = '\0';
    return buf;
}

/**
 * Заполнение истории из файла.
 */
history_t fill_history(void)
{
    int fd = open("/home/w1ldch1ld/Documents/dash/history.txt", O_RDONLY | O_CREAT, 0666);
    if (fd < 0)
        return init_hist();

    history_t hist = init_hist();
    FILE *f = fdopen(fd, "r");
    if (!f)
    {
        close(fd);
        return hist;
    }

    char *line = NULL;
    size_t cap = 0;

    while (getline(&line, &cap, f) != -1)
    {
        line[strcspn(line, "\n")] = '\0'; // удаляем символ новой строки
        add_hist(hist, line);
    }

    free(line);
    fclose(f);
    return hist;
}

/**
 * Очистка всей памяти, занятой историей.
 */
void free_history(history_t hist)
{
    if (!hist) return;

    history_node cur = hist->start;
    while (cur)
    {
        history_node next = cur->next;
        free(cur->cmd);
        free(cur);
        cur = next;
    }
    free(hist);
}
