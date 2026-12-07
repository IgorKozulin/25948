#ifndef SHELL_H
#define SHELL_H

#define MAXARGS 256
#define MAXCMDS 50

#define OUTPIP 01
#define INPIP  02

struct command {
    char *cmdargs[MAXARGS];
    char  cmdflag;
};

extern struct command cmds[];
extern char *infile;
extern char *outfile;
extern char *appfile;
extern char bkgrnd;

int promptline(char *prompt, char *line, int sizeline);
int parseline(char *line);

#endif /* SHELL_H */
