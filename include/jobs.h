#pragma once

#include <sys/types.h>
                            // регулировка остановленных и фоновых

/*

Необходимо верно выставлять статусы
Выставляем флаг только для процесса, которого дождались
Остановка процесса не регулирует состояние работы (хотя бы 1 активная => работа активна, хотя хотя бы 1 остановленный ...)

*/

typedef enum JobState
{
    JOB_RUNNING,
    JOB_DONE,
    JOB_STOPPED             // реализовать
} JobState;

typedef struct Proc
{
    pid_t pid;
    JobState state;
    struct Proc *next;
} Proc;

typedef struct Job
{
    int id;
    pid_t pgid;
    char *cmd;
    JobState state;
    struct Job *next;
    Proc *proc_list;
} Job;

void jobs_add(pid_t pid, const char *cmd);
void jobs_remove(pid_t pid);
void jobs_update(void);
void jobs_print(void);
Job *jobs_get(int id);
Job *jobs_get_list(void);
void jobs_mark_done(pid_t pid);
void jobs_free(void);