#pragma once

typedef enum NodeType 
{
    NODE_SEQUENCE,      // ;
    NODE_BACKGROUND,    // &
    NODE_AND,           // &&
    NODE_OR,            // ||
    NODE_PIPE,          // |
    NODE_COMMAND       
} NodeType;

typedef enum RedirType
{
    REDIR_HERESTRING,    // <<<
    REDIR_INPUT_FD,      // <&
    REDIR_INPUT,         // <
    REDIR_APPEND,        // >>
    REDIR_OUTPUT_FD,     // >&
    REDIR_OUTPUT         // >
} RedirType;

typedef struct Redirect 
{
    char *target;
    struct Redirect *next;
    RedirType type;
    int src_fd;
} Redirect;

typedef struct AST 
{
    NodeType type;

    union 
    {

        struct Command 
        {
            char **args;
            Redirect *redir;
        } cmd;

        struct Pipe 
        {
            struct AST *left;
            struct AST *right;
        } pipe;
        
        struct Logic 
        {
            struct AST *left;
            struct AST *right;
        } logic;
        
        struct Sequence 
        {
            struct AST *left;
            struct AST *right;
        } seq;
        
        struct Background 
        {
            struct AST *node;
        } bg;
        
    };
} *Node, AST;
