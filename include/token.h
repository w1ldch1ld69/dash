#pragma once

typedef enum 
{

    TOKEN_3LBRACK,          // <<<
    TOKEN_LBRACK_AMP,       // <&
    TOKEN_LBRACK,           // <
    TOKEN_2RBRACK,          // >>
    TOKEN_RBRACK_AMP,       // >&
    TOKEN_RBRACK,           // >
    
    TOKEN_SEMICOL,          // ;
    TOKEN_2AMP,             // &&
    TOKEN_AMP,              // &
    TOKEN_2PIPE,            // ||
    TOKEN_PIPE_AMP,         // |&
    TOKEN_PIPE,             // |
    
    TOKEN_ESCAPE,           /* \ */

    TOKEN_WORD,             // word

    TOKEN_EOF               // end of file
} TokenType;

typedef struct 
{
    char *val;
    TokenType type; 
} Token;