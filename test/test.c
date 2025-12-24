#include <signal.h>

#include "lexer.h"
#include "parser.h"
#include "print_parced.h"
#include "executor.h"

ExecContext g_ctx = {
    .last_status = 0
};

/*
pwd
echo test
echo test > a
cat a
ls nofile 2> e
cat e
ls nofile 2>&1
cat <<< hello
ls ; echo ok
*/

int main() {
    char str3[] = "echo hello | cat > out.txt";
    TokenStruct *t = lexer(str3);
    for (size_t i = 0; i < t -> tokens_i; ++i) 
    {
        printf("Token[%ld] - \"%s\", type - %d\n", i, (t -> tokens)[i].val, (t -> tokens)[i].type);
    }
    putchar('\n');

    Node p = parse(t);
    if (p) 
    {
        print_ast(p, 0);
    }

    execute(p);
}