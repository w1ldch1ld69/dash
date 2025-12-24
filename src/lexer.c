#include "lexer.h"

const char metachar[] = "<>;&|\\";

Operator operators[] = 
{
    {"<<<", 3}, 
    {"<&", 2}, 
    {"<", 1}, 
    {">>", 2}, 
    {">&", 2}, 
    {">", 1}, 
    {";", 1}, 
    {"&&", 2}, 
    {"&", 1}, 
    {"||", 2}, 
    {"|&", 2}, 
    {"|", 1}, 
    {"\\", 1}
}; 

bool ismeta(char c) 
{
    bool flag = false;
    for (size_t i = 0; i < sizeof(metachar); ++i) 
    {
        if (c == metachar[i]) 
        { 
            flag = true;
            break;
        }
    }

    return flag;
}

int isoperator(const char *str) 
{
    int flag = -1;
    for (int i = 0; i < TOKEN_ESCAPE; ++i) 
    {
        if (!strncmp(str, operators[i].op, operators[i].len)) 
        {
            flag = i;
            break;
        }
    }

    return flag;
}

void allocerror(const char *str)
{
    fprintf(stderr, "Unable to allocate memory in heap: %s\n", str);
    return;
}

void valerror(const char *str) 
{   
    (void)str;
    fprintf(stderr, "Incorrect usage of '='\n");
}

void operror(const char *str) 
{
    int i = 0; 
    while (ismeta(str[i])) ++i;
    char *tmp = (char *) malloc(i + 1);
    strncpy(tmp, str, i);
    tmp[i] = '\0';
    fprintf(stderr, "Unexpected token: \"%s\"", tmp);
    free(tmp);
    return;
}

void escerror(char c) 
{
    fprintf(stderr, "Unable to escape this character: \"%c\"", c);
    return;
}

void quoterror(const char *start, const char *end) 
{
    char errmsg[2 * ERR_CHARS + 2];
    for (int i = 0; i < 2 * ERR_CHARS + 1; ++i) 
    {
        errmsg[i] = *(start + i);
        if (start + i == end) 
        {
            errmsg[i + 1] = '\0';
            break;
        }
    }
    errmsg[2*ERR_CHARS + 1] = '\0';
    fprintf(stderr, "...%s...\nNo end of the quote\n", errmsg);
    return;
}

void lexer_free(Token **tokens, size_t iter) 
{
    size_t i = 0;
    while (i < iter) 
    {
        free((*tokens)[i].val);
        ++i;
    }
    free(*tokens);
    return;
}

TokenStruct *lexer(const char *input) 
{
    Token *tokens = (Token *) malloc(DEFAULT_TOKEN_COUNT * sizeof(Token));
    if (!tokens)
    {
        allocerror("tokens");
        return NULL;
    }
    int tokens_i = 0;
    int overflow = 1;
    for (int i = 0; input[i] != '\n' && input[i] != '\0' && input[i] != '#';) 
    {
        if (tokens_i == overflow * DEFAULT_TOKEN_COUNT - 1) 
        {
            ++overflow;
            tokens = realloc(tokens, overflow * DEFAULT_TOKEN_COUNT);
            if (!tokens)
            {
                allocerror("tokens");
                return NULL;
            }
        }

        if (isblank(input[i])) 
        {
            ++i;
            continue; 
        }
        
        if (ismeta(input[i])) 
        {
            int op = isoperator(&input[i]);
            if (op < 0) 
            {
                operror(&input[i]);
                lexer_free(&tokens, tokens_i);
                return NULL;
            } 
            else 
            {
                if (op == TOKEN_PIPE_AMP)
                {
                    char *l = (char *) malloc(2);
                    strcpy(l, "2");
                    l[1] = '\0';
                    tokens[tokens_i].type = TOKEN_WORD;
                    tokens[tokens_i].val = l;
                    ++tokens_i;

                    char *rdr = (char *) malloc(3);
                    strcpy(rdr, ">&");
                    rdr[2] = '\0';
                    tokens[tokens_i].type = TOKEN_RBRACK_AMP;
                    tokens[tokens_i].val = rdr;
                    ++tokens_i;

                    char *r = (char *) malloc(2);
                    strcpy(r, "1");
                    r[1] = '\0';
                    tokens[tokens_i].type = TOKEN_WORD;
                    tokens[tokens_i].val = r;
                    ++tokens_i;

                    char *oper = (char *) malloc(2);
                    strcpy(oper, "|");
                    oper[2] = '\0';
                    tokens[tokens_i].type = TOKEN_PIPE;
                    tokens[tokens_i].val = oper;
                    ++tokens_i;
                }
                else
                {
                    char *tmp = (char *) malloc(operators[op].len + 1);
                    if (!tmp)
                    {
                        allocerror("tmp");
                        lexer_free(&tokens, tokens_i);
                        return NULL;
                    }
                    strncpy(tmp, operators[op].op, operators[op].len);
                    tmp[operators[op].len] = '\0';
                    tokens[tokens_i].val = tmp;
                    tokens[tokens_i].type = (TokenType) op;
                    ++tokens_i;
                }
                i += operators[op].len;
            }
            continue;
        }

        if (input[i] == '\'') 
        {
            int j = 1;
            while (input[i + j] != '\'') 
            {
                if (input[i + j] == '\0') 
                {
                    quoterror(input + i - ((i < ERR_CHARS) ? i : ERR_CHARS), input + i + ERR_CHARS);
                    lexer_free(&tokens, tokens_i);
                    return NULL;
                }
                ++j;
            }

            if (j > 1)
            {
                char *tmp = (char *) malloc(j + 2);
                if (!tmp) 
                {
                    allocerror("tmp");
                    lexer_free(&tokens, tokens_i);
                    return NULL;
                }
                strncpy(tmp, input + i, j + 1);
                tmp[j + 1] = '\0';
                tokens[tokens_i].val = tmp;
                tokens[tokens_i].type = TOKEN_WORD;
                ++tokens_i;
                i += j + 1;
            }
            continue;       
        }

        if (input[i] == '"') 
        {
            int j = 1;
            while (input[i + j] != '"') 
            {
                if (input[i + j] == '\\')
                {
                    if (input[i + j + 1] != '\\' && input[i + j + 1] != '$' && input[i + j + 1] != '"')
                    {
                        escerror(input[i + j + 1]);
                        lexer_free(&tokens, tokens_i);
                        return NULL;
                    }
                }
                ++j;
            }
            char *tmp = (char *) malloc(j + 1);
            if (!tmp) 
            {
                allocerror("tmp");
                lexer_free(&tokens, tokens_i);
                return NULL;
            }
            strncpy(tmp, input + i, j);
            tmp[j] = '\0';
            tokens[tokens_i].val = tmp;
            tokens[tokens_i].type = TOKEN_WORD;
            ++tokens_i;
            i += j + 1;
            continue;
        }

        int j = 0;
        int k = 1;
        int eqflag = 0;
        while(!(isspace(input[i + j]) || ismeta(input[i + j]) || input[i + j] == '#')) 
        {
            if (eqflag && input[i + j] == '=') {
                valerror(&input[i + j]);
                lexer_free(&tokens, tokens_i);
                return NULL;
            }
            else if (eqflag)
            {
                ++eqflag;
            }
            else if (!eqflag && input[i + j] == '=' && j == 0) 
            {
                valerror(&input[i + j]);
                lexer_free(&tokens, tokens_i);
                return NULL;
            } 
            else if (!eqflag && input[i + j] == '=' && j > 0)
            {
                eqflag = 1;
            }
            ++j;
        }
        while (j >= k * DEFAULT_STRING_SIZE) ++k;
        char *tmp = (char *) malloc(k * DEFAULT_STRING_SIZE);
        if (!tmp) 
        {
            allocerror("tmp");
            lexer_free(&tokens, tokens_i);
            return NULL;
        }
        if (eqflag == 1) 
        {
            valerror("");
            lexer_free(&tokens, tokens_i);
            return NULL;
        }
        strncpy(tmp, input + i, j);
        tmp[j] = '\0';
        tokens[tokens_i].val = tmp;
        tokens[tokens_i].type = TOKEN_WORD;
        ++tokens_i;
        i += j;

    }
    if (tokens_i == overflow * DEFAULT_TOKEN_COUNT - 1) 
    {
        tokens = realloc(tokens, overflow * DEFAULT_TOKEN_COUNT + 1);
        if (!tokens)
        {
            allocerror("tokens");
            return NULL;
        }
    }
    tokens[tokens_i].val = NULL;
    tokens[tokens_i].type = TOKEN_EOF;
    TokenStruct *retval = (TokenStruct *) malloc(sizeof(TokenStruct));
    if (!retval) 
    {
        allocerror("retval");
        lexer_free(&tokens, tokens_i);
        return NULL;
    }
    retval->tokens = tokens;
    retval->tokens_i = tokens_i;
    return retval;
}