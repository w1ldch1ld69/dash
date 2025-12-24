#pragma once

#include <sys/types.h>

typedef struct ShellContext
{
    int last_status;
    char **env;
    int env_count;
    int env_capacity;

} ShellContext;

extern ShellContext g_ctx;

void shell_env_free(ShellContext *ctx);