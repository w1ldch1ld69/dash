#pragma once

#include "shell.h"

extern ShellContext g_ctx;

typedef struct LocalVar
{
    char *key;
    char *value;
    struct LocalVar *next;
} LocalVar;

extern LocalVar *local_vars;

void locals_init(void);
const char *local_get(const char *key);
int local_unset(const char *key);
int local_set(const char *key, const char *value);
void locals_free(void);

char **build_envp(void);
const char *env_get(const char *key);
int env_set(const char *key, const char *value);
int env_unset(const char *key);
void env_init(void);