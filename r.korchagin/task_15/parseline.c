#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "shell.h"

static int separator(unsigned char ch)
{
    return ch == '\0' || isspace(ch) || strchr("|&<>;", ch) != NULL;
}

int parseline(char *line)
{
    char *cursor = line;
    char *endings[strlen(line) + 1];
    size_t ends = 0;
    int index = 0;
    int argc = 0;

    infile = outfile = appfile = NULL;
    bkgrnd = 0;
    memset(cmds, 0, sizeof(cmds));

    while (*cursor) {
        char symbol = *cursor;
        char *start;
        int append = 0;

        if (isspace((unsigned char)symbol)) {
            ++cursor;
            continue;
        }

        if (symbol == '&') {
            if (argc == 0)
                goto syntax;
            bkgrnd = 1;
            ++cursor;
            while (isspace((unsigned char)*cursor))
                ++cursor;
            if (*cursor != '\0')
                goto syntax;
            break;
        }

        if (symbol == '|' || symbol == ';') {
            if (argc == 0)
                goto syntax;
            if (symbol == '|')
                cmds[index].cmdflag |= OUTPIP;
            ++cursor;
            while (isspace((unsigned char)*cursor))
                ++cursor;
            if (*cursor == '\0' && symbol == ';')
                break;
            if (++index == MAXCMDS || *cursor == '\0')
                goto syntax;
            if (symbol == '|')
                cmds[index].cmdflag |= INPIP;
            argc = 0;
            continue;
        }

        if (symbol == '<' || symbol == '>') {
            ++cursor;
            if (symbol == '>' && *cursor == '>') {
                append = 1;
                ++cursor;
            }
            while (isspace((unsigned char)*cursor))
                ++cursor;
        }

        if (separator((unsigned char)*cursor))
            goto syntax;
        start = cursor;
        while (!separator((unsigned char)*cursor))
            ++cursor;

        /* Keep separators intact until the whole line has been parsed. */
        endings[ends++] = cursor;

        if (symbol == '<')
            infile = start;
        else if (symbol == '>') {
            outfile = append ? NULL : start;
            appfile = append ? start : NULL;
        } else {
            if (argc == MAXARGS - 1)
                goto syntax;
            cmds[index].cmdargs[argc++] = start;
        }
    }

    if (argc == 0) {
        if (index != 0 || ends != 0)
            goto syntax;
        return 0;
    }
    while (ends != 0)
        *endings[--ends] = '\0';
    return index + 1;

syntax:
    fputs("syntax error\n", stderr);
    return -1;
}
