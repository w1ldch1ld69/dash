#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <pwd.h>
#include <errno.h>
#include <fcntl.h>
#include <termios.h>

#include "lexer.h"
#include "parser.h"
#include "executor.h"
#include "variables.h"
#include "jobs.h"
#include "signals.h"
#include "greet.h"
#include "history.h"
#include "shell.h"
#include "raw_mode.h"

ShellContext g_ctx = {
    .last_status = -1,
    .env = NULL,
    .env_count = 0,
    .env_capacity = 0
};

extern char **environ;

/*
Баш создает группу и забирает терминал
*/

void shell_init(void)
{
    pid_t shell_pid = getpid();

    // Переводим shell в отдельную группу
    setpgid(shell_pid, shell_pid);

    // Забираем терминал под shell
    tcsetpgrp(STDIN_FILENO, shell_pid);

    // Сохраняем оригинальные настройки терминала для raw_mode
    if (tcgetattr(STDIN_FILENO, &orig_termios) < 0)
    {
        perror("tcgetattr");
        exit(1);
    }
}

void env_init(void)
{
    for (int i = 0; environ[i]; i++)
    {
        char *eq = strchr(environ[i], '=');
        if (!eq)
            continue;

        size_t key_len = eq - environ[i];
        char key[256];

        if (key_len >= sizeof(key))
            continue;

        strncpy(key, environ[i], key_len);
        key[key_len] = '\0';

        env_set(key, eq + 1);
    }
}

void shell_loop(void)
{
    char *line = NULL;
    
    shell_init();
    env_init();
    locals_init();
    setup_signals();
    g_history = fill_history();


    while (!exit_requested)
    {
        jobs_update(); 
        greet();
        fflush(stdout);

        line = read_line_with_history();

        if (!line)
        {
            char *tmp = malloc(5);
            strcpy(tmp, "exit");
            tmp[4] = '\0';
            builtin_exit(1, &tmp);
            continue;
        }
        
        if (*line)
        {
            add_hist(g_history, line);
            history_append_to_file(line);
        }

        // --- Лексер ---
        TokenStruct *tokens = lexer(line);
        free(line);
        if (!tokens)
            continue;
        
        // --- Парсер ---
        Node ast = parse(&tokens);
        if (!ast)
            continue;

        // --- Исполнение ---
        exec(ast);  // foreground по умолчанию

    }
    if (!exit_requested)
    {
        locals_free();
        shell_env_free(&g_ctx);
        jobs_free();
        free_history(g_history);
    }
}

int main()
{
    shell_loop();
    return 0;
}