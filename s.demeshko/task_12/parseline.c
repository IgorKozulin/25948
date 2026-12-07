/* Разбор строки: команды через ; & |, перенаправления < > >>.
 * Возвращает число команд, 0 — пустая строка, -1 — синтаксическая ошибка.
 */
#include <stdio.h>
#include <string.h>

#include "shell.h"

static int syntax_error(void)
{
    fprintf(stderr, "syntax error\n");
    return -1;
}

static int handle_op(char op, char **pp, int *ncmds, int *argc, int *pending_in)
{
    char *p = *pp;

    if (op == ';' || op == '&' || op == '|') {
        if (*argc == 0)
            return -1;                   /* команда пустая */

        if (op == '&')
            bkgrnd = 1;

        if (op == '|') {
            cmds[*ncmds].cmdflag |= OUTPIP;
            *pending_in = 1;
        }

        (*ncmds)++;
        *argc = 0;

        if (*ncmds >= MAXCMDS)
            return -1;

        return 0;
    }

    if (op == '<' || op == '>') {
        int append = 0;
        char *name;

        if (op == '>' && *p == '>') {
            append = 1;
            p++;
        }

        while (*p == ' ' || *p == '\t')
            p++;

        if (*p == '\0' || *p == ';' || *p == '&' || *p == '|')
            return -1;

        name = p;
        while (*p && *p != ' ' && *p != '\t' && *p != ';' &&
               *p != '&' && *p != '|' && *p != '<' && *p != '>')
            p++;
        if (*p)
            *p++ = '\0';

        if (op == '<')
            infile = name;
        else if (append)
            appfile = name;
        else
            outfile = name;

        *pp = p;
        return 0;
    }

    return 0;
}

int parseline(char *line)
{
    char *p = line;
    char *word;
    char op;
    int ncmds = 0;
    int argc = 0;
    int pending_in = 0;

    infile = NULL;
    outfile = NULL;
    appfile = NULL;
    bkgrnd = 0;

    memset(cmds, 0, MAXCMDS * sizeof(struct command));

    for (;;) {
        while (*p == ' ' || *p == '\t')
            p++;

        if (*p == '\0')
            break;

        if (*p == ';' || *p == '&' || *p == '|' || *p == '<' || *p == '>') {
            op = *p++;
            if (handle_op(op, &p, &ncmds, &argc, &pending_in) < 0)
                return syntax_error();
            continue;
        }

        word = p;
        while (*p && *p != ' ' && *p != '\t' && *p != ';' &&
               *p != '&' && *p != '|' && *p != '<' && *p != '>')
            p++;

        op = *p;
        if (op)
            *p++ = '\0';

        if (argc == 0 && pending_in) {
            cmds[ncmds].cmdflag |= INPIP;
            pending_in = 0;
        }

        if (argc >= MAXARGS - 1)
            return syntax_error();

        cmds[ncmds].cmdargs[argc++] = word;
        cmds[ncmds].cmdargs[argc] = NULL;

        if (op == '\0')
            break;
        if (op == ' ' || op == '\t')
            continue;

        if (handle_op(op, &p, &ncmds, &argc, &pending_in) < 0)
            return syntax_error();
    }

    if (pending_in)
        return syntax_error();

    if (argc > 0)
        return ncmds + 1;
    if (ncmds > 0)
        return ncmds;
    return 0;
}
