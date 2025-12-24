#pragma once

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <ctype.h>
#include "token.h"

#define DEFAULT_STRING_SIZE 32
#define DEFAULT_TOKEN_COUNT 16
#define ERR_CHARS 8

typedef struct 
{
    char *op;
    size_t len;
} Operator;

typedef struct 
{
    Token *tokens;
    size_t tokens_i;
} TokenStruct;

bool ismeta(char c);
int isoperator(const char *str);

void allocerror(const char *str);
void valerror(const char *str);
void operror(const char *str);
void escerror(char c);
void quoterror(const char *start, const char *end);

void lexer_free(Token **tokens, size_t iter);

TokenStruct *lexer(const char *input);
char *lexer_word(const char *input, size_t *pos);
char *process_word(const char *val);
