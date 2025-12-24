#pragma once

#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include <errno.h>

#include "parser.h"
#include "variables.h"
#include "commands.h"
#include "jobs.h"
#include "shell.h"
#include "raw_mode.h"



extern volatile sig_atomic_t fg_pid;

typedef struct PipeList {
    Node cmd;             // команда
    struct PipeList *next; // следующая команда в пайпе
} PipeList;

PipeList *pipe_to_list(Node node);
void pipe_list_free(PipeList *list);

int execute(Node);
void fix_args(char **argv, Redirect *r);
void apply_redirects(Redirect *r);
int execute_cmd(Node node);
int execute_pipe(Node node);
int execute(Node node);
int exec(Node node);