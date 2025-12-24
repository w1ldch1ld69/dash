#pragma once

#include "history.h"

extern int exit_requested;

typedef int (*builtin_fn)(int argc, char **argv);

typedef struct Builtin
{
    const char *name;
    builtin_fn fn;
} Builtin;

int is_builtin(const char *name);
int exec_builtin(char **argv);

int builtin_cd(int argc, char **argv);
int builtin_pwd(int argc, char **argv);
int builtin_echo(int argc, char **argv);
int builtin_exit(int argc, char **argv);
int builtin_help(int argc, char **argv);
int builtin_jobs(int argc, char **argv);
int builtin_fg(int argc, char **argv);
int builtin_bg(int argc, char **argv);
int builtin_kill(int argc, char **argv);
int builtin_set(int argc, char **argv);
int builtin_unset(int argc, char **argv);
int builtin_export(int argc, char **argv);
int builtin_history(int argc, char **argv);