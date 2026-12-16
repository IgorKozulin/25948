#include <errno.h>
#include <stdio.h>
#include <unistd.h>
#include "shell.h"

int promptline(const char *prompt, char *line, int size)
{
    int length = 0;
    int overflow = 0;
    int saw_input = 0;
    char previous = '\0';

    fputs(prompt, stdout);
    if (fflush(stdout) == EOF)
        return -1;

    for (;;) {
        char ch;
        ssize_t got = read(STDIN_FILENO, &ch, 1);

        if (got < 0 && errno == EINTR)
            continue;
        if (got < 0)
            return -1;
        if (got == 0)
            break;
        saw_input = 1;

        if (ch == '\n') {
            if (previous != '\\')
                break;
            if (!overflow)
                line[length - 1] = ' ';
            previous = ' ';
            continue;
        }

        if (length < size - 1 && !overflow)
            line[length++] = ch;
        else
            overflow = 1;
        previous = ch;
    }

    if (overflow) {
        fputs("line too long\n", stderr);
        return -2;
    }
    line[length] = '\0';
    return length > 0 ? length : saw_input;
}
