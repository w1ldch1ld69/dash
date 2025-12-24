#pragma once

#include "lexer.h"
#include "ast.h"

Node parse(TokenStruct**);
Node parse_seq(TokenStruct*, size_t*);
Node parse_bg(TokenStruct*, size_t*);
Node parse_logic(TokenStruct*, size_t*);
Node parse_pipe(TokenStruct*, size_t*);
Node parse_cmd(TokenStruct*, size_t*);
void redir_free(Redirect *redir);
void args_free(char **args);
void ast_free(Node node);


