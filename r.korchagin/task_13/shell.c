#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include "shell.h"

char *infile, *outfile, *appfile;
struct command cmds[MAXCMDS];
char bkgrnd;

#ifdef DEBUG
static void show_parse(int count)
{
    int i, j;
    for (i = 0; i < count; ++i) {
        for (j = 0; cmds[i].cmdargs[j] != NULL; ++j)
            fprintf(stderr, "cmd[%d].cmdargs[%d] = %s\n",
                    i, j, cmds[i].cmdargs[j]);
        fprintf(stderr, "cmds[%d].cmdflag = %o\n",
                i, (unsigned int)cmds[i].cmdflag);
    }
    if (infile != NULL)
        fprintf(stderr, "infile = %s\n", infile);
    if (outfile != NULL)
        fprintf(stderr, "outfile = %s\n", outfile);
    if (appfile != NULL)
        fprintf(stderr, "appfile = %s\n", appfile);
    fprintf(stderr, "bkgrnd = %d\n", bkgrnd);
}
#endif

#if SHELL_STAGE >= 13
static void wait_foreground(pid_t pid)
{
    pid_t result;
    int status;

    do {
        result = waitpid(pid, &status, 0);
    } while (result < 0 && errno == EINTR);

    if (result < 0)
        perror("waitpid");
    else if (WIFEXITED(status) && WEXITSTATUS(status) != 0)
        fprintf(stderr, "Command exited with status %d\n", WEXITSTATUS(status));
    else if (WIFSIGNALED(status))
        fprintf(stderr, "Command terminated by signal %d\n", WTERMSIG(status));
}
#endif

#if SHELL_STAGE >= 15
static void redirect(const char *path, int flags, int target)
{
    int fd = open(path, flags, 0644);

    if (fd < 0) {
        perror(path);
        _exit(1);
    }
    if (fd != target) {
        if (dup2(fd, target) < 0) {
            perror("dup2");
            _exit(1);
        }
        close(fd);
    }
}
#endif

int main(int argc, char **argv)
{
    char line[1024];
    char prompt[50];

    (void)argc;
    snprintf(prompt, sizeof(prompt), "[%s] ", argv[0]);

    for (;;) {
        int count, bytes;
#if SHELL_STAGE >= 14
        while (waitpid(-1, NULL, WNOHANG) > 0)
            ;
#endif
        bytes = promptline(prompt, line, sizeof(line));
        if (bytes == -2)
            continue;
        if (bytes < 0) {
            perror("promptline");
            return 1;
        }
        if (bytes == 0)
            return 0;
        count = parseline(line);
        if (count <= 0)
            continue;
#ifdef DEBUG
        show_parse(count);
#endif

#if SHELL_STAGE >= 13
        {
            int i;
            for (i = 0; i < count; ++i) {
                if (cmds[i].cmdflag & (INPIP | OUTPIP))
                    break;
            }
            if (i < count) {
                fputs("Pipelines are unsupported\n", stderr);
                continue;
            }

            for (i = 0; i < count; ++i) {
                pid_t pid = fork();

                if (pid < 0) {
                    perror("fork");
                    continue;
                }
                if (pid == 0) {
#if SHELL_STAGE >= 15
                    if (i == 0 && infile != NULL)
                        redirect(infile, O_RDONLY, STDIN_FILENO);
                    if (i == count - 1 && outfile != NULL)
                        redirect(outfile, O_WRONLY | O_CREAT | O_TRUNC,
                                 STDOUT_FILENO);
                    if (i == count - 1 && appfile != NULL)
                        redirect(appfile, O_WRONLY | O_CREAT | O_APPEND,
                                 STDOUT_FILENO);
#endif
                    execvp(cmds[i].cmdargs[0], cmds[i].cmdargs);
                    perror(cmds[i].cmdargs[0]);
                    _exit(127);
                }
#if SHELL_STAGE >= 14
                if (bkgrnd) {
                    printf("[%ld]\n", (long)pid);
                    fflush(stdout);
                    continue;
                }
#endif
                wait_foreground(pid);
            }
        }
#endif
    }
}
