#pragma once

#include "lexer.h"
#include "ast.h"
#include "variables.h"

#define ARGS_COUNT 8
#define BUILD_BUF_SIZE 64
#define VAR_NAME_SIZE 256

int str_to_int(char *str);
char *lexer_word(const char *input, size_t *pos);
char *process_word(const char *val);

Redirect *create_redir(RedirType type, int src_fd, const char *target);
Node create_seq(Node left, Node right);
Node create_bg(Node arg);
Node create_logic(Node left, Node right, TokenType type);
Node create_pipe(Node left, Node right);
Node create_cmd(TokenStruct *tokens, size_t *index);
