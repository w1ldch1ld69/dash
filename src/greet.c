#include <unistd.h>
#include <pwd.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "greet.h"

#define CMD_SIZE 128
#define HOSTNAME_LEN 256
#define GREET_LEN 512



void greet(void)
{
    struct passwd *pw = getpwuid(getuid());
    char hostname[HOSTNAME_LEN];
    char buf[GREET_LEN];
    char *cwd = getcwd(NULL, 0);
    size_t n = strlen(cwd);
    size_t cur;
    for (size_t i = 0; i < n; ++i) if (cwd[i] == '/') cur = i + 1;
    gethostname(hostname, sizeof(hostname));
    n = sprintf(buf, "[%s@%s %s] :> ", pw->pw_name, hostname, &cwd[cur]);
    write(STDOUT_FILENO, buf, n);
    free(cwd);
}