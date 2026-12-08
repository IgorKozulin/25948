/* Задача 12: каркас shell — приглашение, разбор строки, отладочный вывод.
 * Запуск процессов появится в задаче 13.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>

#include "shell.h"

/* Глобальные переменные, объявленные extern в shell.h */
struct command cmds[MAXCMDS];
char *infile  = NULL;
char *outfile = NULL;
char *appfile = NULL;
char bkgrnd   = 0;

int main(int argc, char *argv[])
{
    char line[1024];
    char prompt[50];
    int ncmds, i, j;

    (void)argc;

    /* приглашение вида "[./myshell] " */
    snprintf(prompt, sizeof prompt, "[%s] ", argv[0]);

    while (promptline(prompt, line, sizeof line) > 0) {
        ncmds = parseline(line);
        if (ncmds <= 0)
            continue;               /* пустая строка или syntax error */

#ifdef DEBUG
        for (i = 0; i < ncmds; i++) {
            for (j = 0; cmds[i].cmdargs[j] != NULL; j++)
                fprintf(stderr, "cmd[%d].cmdargs[%d] = %s\n",
                        i, j, cmds[i].cmdargs[j]);
            fprintf(stderr, "cmds[%d].cmdflag = %o\n",
                    i, (unsigned)cmds[i].cmdflag);
        }

        if (infile != NULL)
            fprintf(stderr, "infile = %s\n", infile);
        if (outfile != NULL)
            fprintf(stderr, "outfile = %s\n", outfile);
        if (appfile != NULL)
            fprintf(stderr, "appfile = %s\n", appfile);

        fprintf(stderr, "bkgrnd = %d\n", bkgrnd);
#endif

        /* FORK AND EXECUTE */
        /* PLACE SIGNAL CODE HERE */
    }

    return 0;
}
