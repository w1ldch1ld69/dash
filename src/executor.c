#include "executor.h"

PipeList *pipe_to_list(Node node)
{
    if (!node)
        return NULL;

    PipeList *head = NULL;
    PipeList *tail = NULL;

    Node stack[64]; // временный стек
    int top = 0;

    // обходим левое дерево
    stack[top++] = node;

    while (top > 0)
    {
        Node n = stack[--top];

        if (!n)
            continue;

        if (n->type == NODE_PIPE)
        {
            // правая часть будет выполнена позже, добавляем в стек
            stack[top++] = n->pipe.right;
            stack[top++] = n->pipe.left;
        }
        else if (n->type == NODE_COMMAND)
        {
            PipeList *p = malloc(sizeof(PipeList));
            p->cmd = n;
            p->next = NULL;

            if (!head)
            {
                head = tail = p;
            }
            else
            {
                tail->next = p;
                tail = p;
            }
        }
        else
        {
            fprintf(stderr, "pipe_to_list: встречен не NODE_COMMAND / NODE_PIPE\n");
        }
    }

    return head;
}

/**
 * Освобождение списка команд
 */
void pipe_list_free(PipeList *list)
{
    while (list)
    {
        PipeList *tmp = list;
        list = list->next;
        free(tmp);
    }
}

void fix_args(char **argv, Redirect *r)
{
    if (!argv || !argv[0] || !r)
        return;

    /* считаем argc */
    int argc = 0;
    while (argv[argc])
        argc++;

    for (; r; r = r->next)
    {
        /* если редирект использует явный fd (2>&1) */
        if (r->type == REDIR_OUTPUT_FD || r->type == REDIR_INPUT_FD)
        {
            if (argc < 2)
                continue;

            /* если последний аргумент == src_fd */
            char buf[16];
            snprintf(buf, sizeof(buf), "%d", r->src_fd);

            if (strcmp(argv[argc - 1], buf) == 0)
            {
                argv[argc - 1] = NULL;
                argc--;
            }
        }
    }
}

void apply_redirects(Redirect *r)
{
    for (; r; r = r->next)
    {
        int fd;
        int src = r->src_fd;

        /* ---- НОРМАЛИЗАЦИЯ FD ---- */
        if (src == -1)
        {
            switch (r->type)
            {
                case REDIR_INPUT:
                case REDIR_INPUT_FD:
                case REDIR_HERESTRING:
                    src = STDIN_FILENO;
                    break;

                case REDIR_OUTPUT:
                case REDIR_APPEND:
                case REDIR_OUTPUT_FD:
                    src = STDOUT_FILENO;
                    break;
            }
        }

        switch (r->type)
        {
            case REDIR_INPUT:
                fd = open(r->target, O_RDONLY);
                dup2(fd, src);
                close(fd);
                break;

            case REDIR_OUTPUT:
                fd = open(r->target, O_WRONLY | O_CREAT | O_TRUNC, 0644);
                dup2(fd, src);
                close(fd);
                break;

            case REDIR_APPEND:
                fd = open(r->target, O_WRONLY | O_CREAT | O_APPEND, 0644);
                dup2(fd, src);
                close(fd);
                break;

            case REDIR_INPUT_FD:
            case REDIR_OUTPUT_FD:
                dup2(atoi(r->target), src);
                break;

            case REDIR_HERESTRING:
                int p[2];
                pipe(p);
                write(p[1], r->target, strlen(r->target));
                write(p[1], "\n", 1);
                close(p[1]);
                dup2(p[0], src);
                close(p[0]);
                break;
        }
    }
}

int execute_cmd(Node node)
{
    char **argv;
    Redirect *redir;
    pid_t pid;
    int status;

    if (!node || node->type != NODE_COMMAND)
        return 0;

    argv  = node->cmd.args;
    redir = node->cmd.redir;

    if (!argv || !argv[0])
        return 0;

    /* фикс для 2>&1 и похожих костылей парсера */
    fix_args(argv, redir);

    /* =========================================================
     * BUILTIN (foreground)
     * ========================================================= */
    if (is_builtin(argv[0]))        // в отдельную функцию
    {
        int saved_fds[3];
        int ret;

        /* сохраняем stdin/stdout/stderr shell */
        for (int i = 0; i < 3; i++)
            saved_fds[i] = dup(i);

        /* применяем редиректы */
        fflush(NULL);
        apply_redirects(redir);

        /*
         * builtin выполняется В SHELL,
         * сигналы уже перехвачены shell'ом
         */
        ret = exec_builtin(argv);

        /* восстанавливаем fd */
        for (int i = 0; i < 3; i++)
        {
            dup2(saved_fds[i], i);
            close(saved_fds[i]);
        }

        g_ctx.last_status = ret;
        return ret;
    }

    /* =========================================================
     * EXTERNAL COMMAND (foreground)
     * ========================================================= */

    pid = fork();
    if (pid < 0)
    {
        perror("fork");
        g_ctx.last_status = 1;
        return 1;
    }

    if (pid == 0)
    {
        /* ---------- CHILD ---------- */
        pid_t cpid = getpid();

        // каждая команда в отдельной группе
        setpgid(cpid, cpid);

        // если foreground, забираем терминал
        tcsetpgrp(STDIN_FILENO, cpid);

        /* foreground процесс должен принимать Ctrl+C / Ctrl+Z */
        disable_raw_mode();
        
        signal(SIGINT,  SIG_DFL);
        signal(SIGTSTP, SIG_DFL);
        signal(SIGQUIT, SIG_DFL);

        /* применяем редиректы */
        apply_redirects(redir);

        execvp(argv[0], argv);
        perror(argv[0]);
        _exit(1);
    }

    /* ---------- PARENT (shell) ---------- */

    setpgid(pid, pid);             // убедимся, что группа создана
    fg_pid = pid;                  // для сигналов
    tcsetpgrp(STDIN_FILENO, pid);  // передаем терминал команде

    do {
        if (waitpid(pid, &status, 0) < 0)       // untraced
        {
            if (errno == EINTR)
                continue;
            perror("waitpid");
            fg_pid = -1;
            g_ctx.last_status = 1;
            return 1;
        }
        break;
    } while (1);

    tcsetpgrp(STDIN_FILENO, getpid());      // возвращаем терминал
    fg_pid = -1;
                                            
    if (WIFEXITED(status))
        g_ctx.last_status = WEXITSTATUS(status);
    else if (WIFSIGNALED(status))
        g_ctx.last_status = 128 + WTERMSIG(status);
    else
        g_ctx.last_status = 1;

    return g_ctx.last_status;
}


int execute_pipe(Node node)
{
    if (!node)
        return 1;

    PipeList *plist = pipe_to_list(node);
    if (!plist)
        return 1;

    int n = 0;
    for (PipeList *p = plist; p; p = p->next)
        n++;

    int pipefd[2*n][2]; // создаем все необходимые трубы

    for (int i = 0; i < n-1; i++)
    {
        if (pipe(pipefd[i]) < 0)
        {
            perror("pipe");
            pipe_list_free(plist);
            return 1;
        }
    }

    pid_t pgid = 0; // группа процесса пайпа
    int i = 0;
    PipeList *p = plist;

    for (; p; p = p->next, i++)
    {
        pid_t pid = fork();
        if (pid < 0)
        {
            perror("fork");
            pipe_list_free(plist);
            return 1;
        }

        if (pid == 0)
        {
            // ---------- CHILD ----------
            disable_raw_mode();

            // Сигналы по умолчанию
            signal(SIGINT,  SIG_DFL);
            signal(SIGQUIT, SIG_DFL);
            signal(SIGTSTP, SIG_DFL);

            // Устанавливаем pgid
            if (pgid == 0)
                pgid = getpid();
            setpgid(0, pgid);

            // Левый конец: stdin
            if (i > 0)
            {
                dup2(pipefd[i-1][0], STDIN_FILENO);
            }

            // Правый конец: stdout
            if (i < n-1)
            {
                dup2(pipefd[i][1], STDOUT_FILENO);
            }

            // Закрываем все неиспользуемые трубы
            for (int j = 0; j < n-1; j++)
            {
                close(pipefd[j][0]);
                close(pipefd[j][1]);
            }

            // Применяем редиректы команды
            apply_redirects(p->cmd->cmd.redir);

            if (is_builtin(p->cmd->cmd.args[0]))
                _exit(exec_builtin(p->cmd->cmd.args));

            execvp(p->cmd->cmd.args[0], p->cmd->cmd.args);
            perror(p->cmd->cmd.args[0]);
            _exit(127);
        }
        else
        {
            // ---------- PARENT ----------
            if (pgid == 0)
                pgid = pid;
            setpgid(pid, pgid);
        }
    }

    // Закрываем все концы труб в родителе
    for (int j = 0; j < n-1; j++)
    {
        close(pipefd[j][0]);
        close(pipefd[j][1]);
    }

    // Забираем терминал для fg
    fg_pid = pgid;
    tcsetpgrp(STDIN_FILENO, pgid);

    int status;
    for (int j = 0; j < n; j++)
    {
        waitpid(-pgid, &status, WUNTRACED);
        if (WIFSTOPPED(status))
        {
            // Остановка пайпа, можно добавить в job control
            break;
        }
    }

    // Возвращаем терминал shell
    tcsetpgrp(STDIN_FILENO, getpgrp());
    fg_pid = -1;

    pipe_list_free(plist);

    return WIFEXITED(status) ? WEXITSTATUS(status) : 1;
}

int execute(Node node) 
{
    switch(node->type)
    {
        case NODE_SEQUENCE:
            execute(node->seq.left);
            execute(node->seq.right);
            return 0;

        case NODE_AND:
            return (execute(node->logic.left)) ? 1 : execute(node->logic.right);
        
        case NODE_OR:
            return (execute(node->logic.left)) ? execute(node->logic.right) : 1;
            
        case NODE_PIPE:
            return execute_pipe(node);

        case NODE_BACKGROUND:
            {
                Node n = node->bg.node;
            
                if (n->type == NODE_COMMAND)
                {
                    pid_t pid = fork();
                    if (pid == 0)
                    {
                        disable_raw_mode();
                        apply_redirects(n->cmd.redir);
                    
                        if (is_builtin(n->cmd.args[0]))
                            _exit(exec_builtin(n->cmd.args));
                    
                        execvp(n->cmd.args[0], n->cmd.args);
                        perror(n->cmd.args[0]);
                        _exit(127);
                    }
                
                    jobs_add(pid, n->cmd.args[0]);
                    return 0;
                }
            
                /* background + pipe */
                if (n->type == NODE_PIPE)
                {
                    pid_t pid = fork();
                    if (pid == 0)
                    {
                        execute_pipe(n);
                        _exit(0);
                    }
                
                    jobs_add(pid, "pipeline");
                    return 0;
                }
            
                return execute(n);
            }
        case NODE_COMMAND: 
            return execute_cmd(node);
    }
    return -1;
}

int exec(Node node)
{
    int res = execute(node);
    if (!exit_requested)
        ast_free(node);
    return res;
}