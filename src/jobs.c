#include <stdlib.h>     // malloc, free
#include <stdio.h>      // printf
#include <string.h>     // strdup
#include <sys/wait.h>   // waitpid, WNOHANG

// для остановленныех

#include "jobs.h"       // Определение структуры Job и enum состояния

// Список всех фоновых процессов (jobs)
static Job *job_list = NULL;

// Следующий ID для нового задания
static int next_job_id = 1;

/**
 * Добавляет новую задачу в список jobs
 * pgid — идентификатор группы
 * cmd — строка с командой
 */
void jobs_add(pid_t pgid, const char *cmd)
{
    Job *j = malloc(sizeof(Job));  // выделяем память под структуру Job
    j->id = next_job_id++;          // присваиваем уникальный ID
    j->pgid = pgid;                   // сохраняем PID группы
    j->cmd = strdup(cmd);           // копируем строку команды
    j->state = JOB_RUNNING;         // помечаем как выполняющуюся
    j->next = job_list;             // вставляем в начало списка
    job_list = j;

    printf("[%d] %d\n", j->id, j->pgid);  // выводим информацию о новой работе
}

/**
 * Удаляет задачу из списка по PID
 */
void jobs_remove(pid_t pgid)
{
    Job **pp = &job_list;  // двойной указатель для удобного удаления узла
    while (*pp)
    {
        if ((*pp)->pgid == pgid)  // нашли задачу
        {
            Job *tmp = *pp;
            *pp = tmp->next;   // исключаем из списка
            Proc *ptmp = (*pp)->proc_list;
            while((*pp)->proc_list)
            {
                (*pp)->proc_list = (*pp)->proc_list->next;
                free(ptmp);
                ptmp = (*pp)->proc_list;
            }
            free(tmp->cmd);    // освобождаем команду
            free(tmp);         // освобождаем структуру
            return;
        }
        pp = &(*pp)->next;     // переходим к следующему элементу
    }
}

/**
 * Обновляет состояния всех задач.
 * Если работа завершилась, помечаем как JOB_DONE
 */
void jobs_update(void)
{
    Job *j = job_list;
    int status;

    while (j)
    {
        if (j->state == JOB_RUNNING)
        {
            pid_t r = waitpid(-j->pgid, &status, WNOHANG | WUNTRACED);
            if (r > 0)
            {
                if (WIFSTOPPED(status))
                    j->state = JOB_STOPPED;
                else
                    j->state = JOB_DONE;
            }
        }
        j = j->next;
    }
}

/**
 * Выводит список задач в консоль
 */
void jobs_print(void)
{
    jobs_update();  // сначала обновляем состояния процессов

    Job *j = job_list;
    while (j)
    {
        // %-8s — выравнивание строки состояния по левому краю в поле шириной 8 символов
        printf("[%d] %-8s %s\n", j->id, j->state == JOB_RUNNING ? "Running" : "Done", j->cmd);
        j = j->next;
    }
}

/**
 * Получение задачи по её ID
 */
Job *jobs_get(int id)
{
    Job *j = job_list;
    while (j)
    {
        if (j->id == id)
            return j;  // нашли
        j = j->next;
    }
    return NULL;  // не нашли
}

Job *jobs_get_list(void)
{
    return job_list;
}

/**
 * Пометить задачу как завершённую по PID
 */
void jobs_mark_done(pid_t pgid)
{
    Job *j = job_list;
    while (j)
    {
        if (j->pgid == pgid)
        {
            j->state = JOB_DONE;
            return;
        }
        j = j->next;
    }
}

/**
 * Освобождает память, занятую всеми задачами
 */
void jobs_free(void)
{
    Job *j = job_list, *tmp;
    while(j)
    {
        free(j->cmd);  // освобождаем команду
        tmp = j;
        j = j->next;   // переходим к следующему
        free(tmp);     // освобождаем структуру Job
    }
    job_list = NULL;  // обнуляем указатель на список
}