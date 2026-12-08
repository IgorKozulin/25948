/* Читает строку с приглашением. Возвращает число прочитанных символов,
 * 0 — конец файла (Ctrl+D).
 */
#include <unistd.h>
#include <string.h>

#include "shell.h"

int promptline(char *prompt, char *line, int sizeline)
{
    int total = 0;
    int n;
    char c;

    if (prompt != NULL)
        write(1, prompt, strlen(prompt));

    while (total < sizeline - 1) {
        n = read(0, &c, 1);

        if (n < 0)
            return -1;
        if (n == 0) {                    /* EOF */
            if (total == 0)
                return 0;
            break;
        }
        if (c == '\n')
            break;

        line[total++] = c;
    }

    line[total] = '\0';
    return total;
}
