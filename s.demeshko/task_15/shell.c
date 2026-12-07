/* Задачи 13–15: запуск команд, фон, перенаправление ввода/вывода */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/wait.h>

#include "shell.h"

struct command cmds[MAXCMDS];
char *infile  = NULL;
char *outfile = NULL;
char *appfile = NULL;
char bkgrnd   = 0;

static int redirect_io(int i, int ncmds)
{
    int fd;

    /* "<" — только для первой команды */
    if (i == 0 && infile != NULL) {
        fd = open(infile, O_RDONLY);
        if (fd < 0) { perror(infile); return -1; }
        if (dup2(fd, STDIN_FILENO) < 0) { perror("dup2"); close(fd); return -1; }
        close(fd);
    }

    /* ">" — только для последней команды, перезапись */
    if (i == ncmds - 1 && outfile != NULL) {
        fd = open(outfile, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd < 0) { perror(outfile); return -1; }
        if (dup2(fd, STDOUT_FILENO) < 0) { perror("dup2"); close(fd); return -1; }
        close(fd);
    }

    /* ">>" — только для последней команды, дописывание */
    if (i == ncmds - 1 && appfile != NULL) {
        fd = open(appfile, O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (fd < 0) { perror(appfile); return -1; }
        if (dup2(fd, STDOUT_FILENO) < 0) { perror("dup2"); close(fd); return -1; }
        close(fd);
    }

    return 0;
}

int main(int argc, char *argv[])
{
    char line[1024];
    char prompt[50];
    pid_t pids[MAXCMDS];
    int ncmds, i, j;

    (void)argc;

    snprintf(prompt, sizeof prompt, "[%s] ", argv[0]);

    while (promptline(prompt, line, sizeof line) > 0) {
        ncmds = parseline(line);
        if (ncmds <= 0)
            continue;

#ifdef DEBUG
        for (i = 0; i < ncmds; i++) {
            for (j = 0; cmds[i].cmdargs[j] != NULL; j++)
                fprintf(stderr, "cmd[%d].cmdargs[%d] = %s\n",
                        i, j, cmds[i].cmdargs[j]);
            fprintf(stderr, "cmds[%d].cmdflag = %o\n",
                    i, (unsigned)cmds[i].cmdflag);
        }
        if (infile != NULL)  fprintf(stderr, "infile = %s\n", infile);
        if (outfile != NULL) fprintf(stderr, "outfile = %s\n", outfile);
        if (appfile != NULL) fprintf(stderr, "appfile = %s\n", appfile);
        fprintf(stderr, "bkgrnd = %d\n", bkgrnd);
#endif

        for (i = 0; i < ncmds; i++) {
            pid_t pid = fork();

            if (pid < 0) {
                perror("fork");
                break;
            }

            if (pid == 0) {
                if (redirect_io(i, ncmds) < 0)
                    _exit(1);

                execvp(cmds[i].cmdargs[0], cmds[i].cmdargs);
                perror(cmds[i].cmdargs[0]);
                _exit(127);
            }

            pids[i] = pid;
        }

        if (bkgrnd) {
            if (i > 0)
                printf("[%d]\n", (int)pids[i - 1]);
        } else {
            for (j = 0; j < i; j++) {
                int status;

                while (waitpid(pids[j], &status, 0) == -1 && errno == EINTR)
                    ;
            }
        }
    }

    return 0;
}
