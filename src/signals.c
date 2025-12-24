#include <stdio.h>
#include <stdlib.h>
#include <signal.h>       // для сигналов
#include <unistd.h>       // для kill
#include <stdatomic.h>    // для атомарных переменных
#include <sys/wait.h>     // waitpid
#include <sys/types.h>
#include <errno.h>

#include "signals.h"      // объявление функций обработки сигналов
#include "jobs.h"         // работа со списком jobs

// Флаги и переменные для обработки сигналов
volatile sig_atomic_t sigchld_flag = 0; // флаг, установленный при SIGCHLD
volatile sig_atomic_t fg_pid = -1;      // PID текущего foreground процесса

// ======================= Обработчики сигналов =======================

void sigquit_handler(int sig)
{
    (void)sig;
    if (fg_pid > 0)
        kill(fg_pid, SIGQUIT);
}

// Обработчик SIGCHLD (сигнал, что ребёнок завершился или изменил состояние)
static void sigchld_handler(int sig)
{
    (void)sig;          // подавляем предупреждение о неиспользуемой переменной
    sigchld_flag = 1;   // устанавливаем флаг, чтобы основной цикл оболочки узнал о событии
}

// Обработчик SIGINT (Ctrl+C)
static void sigint_handler(int sig)
{
    (void)sig;

    if (fg_pid > 0)
        kill(fg_pid, SIGINT); // перенаправляем сигнал в foreground процесс
}

// Обработчик SIGTSTP (Ctrl+Z)
static void sigtstp_handler(int sig)
{
    (void)sig;

    if (fg_pid > 0)
        kill(fg_pid, SIGTSTP); // приостановка foreground процесса
}

// ======================= Настройка сигналов =======================
void setup_signals(void)
{
    struct sigaction sa;

    // --- SIGCHLD ---
    sa.sa_handler = sigchld_handler;  // обработчик
    sigemptyset(&sa.sa_mask);         // не блокируем другие сигналы
    sa.sa_flags = SA_RESTART | SA_NOCLDSTOP; // SA_RESTART: автоматический рестарт системных вызовов
                                              // SA_NOCLDSTOP: не получать сигнал, если ребёнок просто приостановился
    sigaction(SIGCHLD, &sa, NULL);

    // --- SIGINT ---
    sa.sa_handler = sigint_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;         // системные вызовы будут перезапущены после обработки сигнала
    sigaction(SIGINT, &sa, NULL);

    // --- SIGTSTP ---
    sa.sa_handler = sigtstp_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    sigaction(SIGTSTP, &sa, NULL);

    // quit, ttin, ttou
    sa.sa_handler = sigquit_handler;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGQUIT, &sa, NULL);

    sa.sa_handler = SIG_IGN;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGTTIN, &sa, NULL);

    sa.sa_handler = SIG_IGN;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGTTOU, &sa, NULL);
}

// ======================= Уборка дочерних процессов =======================

/**
 * Проверяет завершившиеся дочерние процессы и помечает их как JOB_DONE
 */
void reap_children(void)
{
    int status;
    pid_t pid;

    // WNOHANG: waitpid не блокирует, если ребёнок ещё жив
    while ((pid = waitpid(-1, &status, WNOHANG)) > 0)
    {
        jobs_mark_done(pid); // помечаем задачу в списке как завершённую
    }
}