#pragma once

#include <unistd.h>
#include <pwd.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HISTORY_SIZE 32
#define CHUNK_SIZE 128
#define KEY_BACKSPACE 127
#define KEY_ESC 27
#define KEY_ENTER '\n'



typedef struct history_node 
{
    char *cmd;
    struct history_node *prev, *next;
} 
*history_node;

typedef struct history_t
{
    history_node start, cur, end;
    size_t len;
} 
*history_t;

extern history_t g_history;

history_t init_hist(void);
int del_hist(history_t hist);
int add_hist(history_t hist, const char *cmd);
const char *history_prev(history_t h);
const char *history_next(history_t h);
void history_append_to_file(const char *cmd);
char *read_line_with_history(void);
history_t fill_history(void);
void free_history(history_t hist);
