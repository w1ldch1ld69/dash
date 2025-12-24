#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <unistd.h>    // chdir, getcwd
#include <signal.h>    // kill, SIGCONT, SIGTERM
#include <sys/types.h>
#include <sys/wait.h>  // waitpid

#include "commands.h"
#include "jobs.h"
#include "history.h"
#include "variables.h"
#include "executor.h"

#define PATH_MAX 1024   // Максимальная длина пути для pwd

int exit_requested = 0;

// -----------------------------
// Структура для связи имени команды и функции
// -----------------------------
static const Builtin builtins[] =
{
    {"cd", builtin_cd},
    {"pwd", builtin_pwd},
    {"echo", builtin_echo},
    {"exit", builtin_exit},
    {"help", builtin_help},
    {"jobs", builtin_jobs},
    {"fg", builtin_fg},
    {"bg", builtin_bg},
    {"kill", builtin_kill},
    {"set", builtin_set},
    {"export", builtin_export},           // выгружается в окружение, в ином случае хранить копию environ локально для шелла
    {"unset", builtin_unset},
    {"history", builtin_history},
    {NULL, NULL} // маркер конца массива
};

// -----------------------------
// Подсчет количества аргументов в argv
// -----------------------------
static int argv_len(char **argv)
{
    int i = 0;
    while (argv && argv[i])
        i++;
    return i;
}

static void terminate_children(void)
{
    Job *j = jobs_get_list();  // возвращает head списка jobs
    while (j)
    {
        if (j->state == JOB_RUNNING || j->state == JOB_STOPPED)
        {
            // посылаем SIGTERM группе процесса
            if (j->pgid > 0)
                kill(-j->pgid, SIGTERM);

            // ждём завершения процессов группы
            int status;
            waitpid(-j->pgid, &status, 0); // блокирующий wait для всей группы
        }
        j = j->next;
    }
}

// -----------------------------
// Проверка, является ли команда встроенной
// -----------------------------
int is_builtin(const char *name)
{
    for (int i = 0; builtins[i].name; i++)
        if (strcmp(builtins[i].name, name) == 0)
            return 1;
    return 0;
}

// -----------------------------
// Выполнение встроенной команды
// -----------------------------
int exec_builtin(char **argv)
{
    int argc = argv_len(argv);

    for (int i = 0; builtins[i].name; i++)
    {
        if (strcmp(builtins[i].name, argv[0]) == 0)
            
            return builtins[i].fn(argc, argv);
    }

    return 1; // команда не найдена
}

// -----------------------------
// cd — смена директории
// -----------------------------
int builtin_cd(int argc, char **argv)
{
    const char *path;

    if (argc < 2)
        path = getenv("HOME"); // если аргумент не задан, используем HOME
    else
        path = argv[1];

    if (!path)
    {
        fprintf(stderr, "cd: HOME not set\n");
        return 1;
    }

    // pwd обновить

    if (chdir(path) < 0)
    {
        perror("cd");
        return 1;
    }

    return 0;
}

// -----------------------------
// pwd — вывод текущей директории
// -----------------------------
int builtin_pwd(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    char buf[PATH_MAX];

    if (!getcwd(buf, sizeof(buf)))
    {
        perror("pwd");
        return 1;
    }

    puts(buf);
    return 0;
}

// -----------------------------
// echo — вывод текста
// -----------------------------
int builtin_echo(int argc, char **argv)
{
    int i = 1;
    bool newline = true;

    // Проверка опции -n (без новой строки)
    if (i < argc && strcmp(argv[i], "-n") == 0)
    {
        newline = false;
        i++;
    }

    // Вывод аргументов
    for (; i < argc; i++)
    {
        write(STDOUT_FILENO, argv[i], strlen(argv[i]));
        if (i + 1 < argc)
            write(STDOUT_FILENO, " ", 1);
    }

    if (newline)
        write(STDOUT_FILENO, "\n", 1);

    return 0;
}

// -----------------------------
// exit — завершение оболочки
// -----------------------------
int builtin_exit(int argc, char **argv)
{
    int status = -1;

    if (argc > 1)
        status = atoi(argv[1]);

    terminate_children();    // убиваем и ждём всех детей
    locals_free();       // очищаем локальные переменные
    shell_env_free(&g_ctx);  // очищаем env
    jobs_free();             // освобождаем память списка jobs
    free_history(g_history); // освобождаем историю

    exit_requested = status; // флаг для основного цикла
    return status;
}

// -----------------------------
// help — вывод справки по встроенным командам
// -----------------------------
int builtin_help(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    puts("Built-in commands:");
    for (int i = 0; builtins[i].name; i++)
        printf("  %s\n", builtins[i].name);

    return 0;
}

// -----------------------------
// jobs — вывод списка фоновых задач
// -----------------------------
int builtin_jobs(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    jobs_print(); // печать фоновых (и остановившихся) работ
    return 0;
}

// -----------------------------
// fg — перенос фоновой задачи в foreground
// -----------------------------
int builtin_fg(int argc, char **argv)       
// pid - группа < 0, при существовании остановившегося sigcont, передать терминал, дождаться группу, забрать терминал, если остановилась одна не удалять из jobs, если все - удалять
// учесть raw_mode
{
    if (argc < 2)
    {
        fprintf(stderr, "fg: usage: fg %%job\n");
        return 1;
    }

    int id = atoi(argv[1] + 1); // убираем %
    Job *j = jobs_get(id);
    if (!j)
    {
        fprintf(stderr, "fg: no such job\n");
        return 1;
    }

    tcsetpgrp(STDIN_FILENO, j->pgid);
    kill(-j->pgid, SIGCONT);

    int status;
    waitpid(-j->pgid, &status, WUNTRACED);

    tcsetpgrp(STDIN_FILENO, getpid());
    return 0;
}

// -----------------------------
// bg — возобновление фоновой задачи
// -----------------------------
int builtin_bg(int argc, char **argv)
{
    // отправить группе sigcont, не процессу
    if (argc < 2)
    {
        fprintf(stderr, "bg: usage: bg %%job\n");
        return 1;
    }

    int id = atoi(argv[1] + 1);
    Job *j = jobs_get(id);
    if (!j)
    {
        fprintf(stderr, "bg: no such job\n");
        return 1;
    }

    kill(-j->pgid, SIGCONT); // возобновляем работу
    return 0;
}

// -----------------------------
// kill — завершение процесса по PID
// -----------------------------
int builtin_kill(int argc, char **argv)
// третий параметр для самого сигнала
{
    if (argc < 2)
    {
        fprintf(stderr, "kill: usage: kill PID\n");
        return 1;
    }

    pid_t pid = atoi(argv[1]);
    if (kill(pid, SIGTERM) < 0)
    {
        perror("kill");
        return 1;
    }

    return 0;
}

int builtin_set(int argc, char **argv)
{
    int i = 1;

    // Обрабатываем VAR=value
    for (; i < argc; i++)
    {
        char *eq = strchr(argv[i], '=');
        if (!eq)
        {
            break;  // не VAR=value, дальше идут аргументы команды
        }

        *eq = '\0';
        local_set(argv[i], eq + 1);
        *eq = '=';  // восстанавливаем
    }

    // Возврат 0, чтобы можно было использовать set в цепочках
    return 0;
}


// -----------------------------
// unset — удаление переменных окружения
// -----------------------------
int builtin_unset(int argc, char **argv)
{
    for (int i = 1; i < argc; i++)
        env_unset(argv[i]); // удаляем переменную

    return 0;
}

int builtin_export(int argc, char **argv)
{
    if (argc < 2)
    {
        // если без аргументов, выводим все exported
        for (int i = 0; i < g_ctx.env_count; i++)
            printf("%s\n", g_ctx.env[i]);
        return 0;
    }

    for (int i = 1; i < argc; i++)
    {
        char *eq = strchr(argv[i], '=');
        if (eq)
        {
            // form VAR=value
            *eq = '\0';
            local_set(argv[i], eq + 1);
            env_set(argv[i], eq + 1);
            *eq = '=';
        }
        else
        {
            // просто VAR
            const char *val = local_get(argv[i]);
            if (!val) val = "";
            env_set(argv[i], val);
        }
    }

    return 0;
}

// -----------------------------
// history — вывод истории команд
// -----------------------------
int builtin_history(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    int i = 1;
    for (history_node n = g_history->start; n; n = n->next)
    {
        printf("%5d  %s\n", i++, n->cmd);
    }
    return 0;
}