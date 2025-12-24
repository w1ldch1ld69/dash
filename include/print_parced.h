#pragma once

#include "ast.h"
#include <stdio.h>

static void print_indent(int depth) {
    for (int i = 0; i < depth; i++)
        printf("    ");
}

void print_redirects(Redirect *r, int depth) {
    while (r) {
        print_indent(depth);
        printf("Redirect: ");

        switch (r->type) {
            case REDIR_HERESTRING: 
                printf("<<<"); break;
            case REDIR_INPUT_FD: 
                printf("<&"); break;
            case REDIR_INPUT: 
                printf("<"); break;
            case REDIR_APPEND: 
                printf(">>"); break;
            case REDIR_OUTPUT_FD:   
                printf(">&"); break;
            case REDIR_OUTPUT:      
                printf(">"); break;
        }

        printf(" (src_fd=%d)", r->src_fd);

        if (r->target)
            printf(" target=\"%s\"", r->target);

        printf("\n");

        r = r->next;
    }
}

void print_ast(AST *node, int depth) {
    if (!node) return;

    print_indent(depth);

    switch (node->type) {

    case NODE_COMMAND:
        printf("COMMAND\n");
        print_indent(depth + 1);
        printf("Args:");

        if (node->cmd.args)
            for (int i = 0; node->cmd.args[i]; i++)
                printf(" \"%s\"", node->cmd.args[i]);

        printf("\n");

        if (node->cmd.redir)
            print_redirects(node->cmd.redir, depth + 1);

        break;

    case NODE_PIPE:
        printf("PIPE\n");
        print_indent(depth + 1);
        printf("Left:\n");
        print_ast(node->pipe.left, depth + 2);

        print_indent(depth + 1);
        printf("Right:\n");
        print_ast(node->pipe.right, depth + 2);
        break;
        
    case NODE_AND:
        printf("AND (&&)\n");
        print_indent(depth + 1);
        printf("Left:\n");
        print_ast(node->logic.left, depth + 2);

        print_indent(depth + 1);
        printf("Right:\n");
        print_ast(node->logic.right, depth + 2);
        break;

    case NODE_OR:
        printf("OR (||)\n");
        print_indent(depth + 1);
        printf("Left:\n");
        print_ast(node->logic.left, depth + 2);

        print_indent(depth + 1);
        printf("Right:\n");
        print_ast(node->logic.right, depth + 2);
        break;

    case NODE_SEQUENCE:
        printf("SEQUENCE (;)\n");
        print_indent(depth + 1);
        printf("Left:\n");
        print_ast(node->seq.left, depth + 2);

        print_indent(depth + 1);
        printf("Right:\n");
        print_ast(node->seq.right, depth + 2);
        break;

    case NODE_BACKGROUND:
        printf("BACKGROUND (&)\n");
        print_indent(depth + 1);
        printf("Node:\n");
        print_ast(node->bg.node, depth + 2);
        break;
    }
}
