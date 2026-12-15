#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/un.h>

#define SOCK_FILE "./socket"

static int send_all(int fd, const char *data, size_t count) {
    while (count > 0) {
        ssize_t done = write(fd, data, count);
        if (done < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        data += done;
        count -= (size_t)done;
    }
    return 0;
}

// Отправляет одно сообщение и сообщает об ошибке; 0 — успех, -1 — ошибка
static int send_message(int conn, const char *text) {
    size_t len = strlen(text);
    int shown = (int)len;
    if (shown > 0 && text[shown - 1] == '\n') shown--;  // без \n в выводе

    printf("[CLIENT] Отправляю: %.*s\n", shown, text);
    fflush(stdout);

    if (send_all(conn, text, len) == -1) {
        if (errno == EPIPE)
            fprintf(stderr, "[CLIENT] Сервер закрыл соединение\n");
        else
            perror("write");
        return -1;
    }
    return 0;
}

// Использование:
//   ./uds_client                   — отправляет три готовых сообщения
//   ./uds_client "Hello" "World"   — каждый аргумент отправляется строкой
//   ./uds_client -i                — вводите строки с клавиатуры (Ctrl+D или
//                                    пустая строка — конец)
int main(int argc, char *argv[]) {
    int conn;
    struct sockaddr_un remote;

    signal(SIGPIPE, SIG_IGN);

    conn = socket(AF_UNIX, SOCK_STREAM, 0);
    if (conn == -1) {
        perror("socket");
        return EXIT_FAILURE;
    }

    memset(&remote, 0, sizeof(remote));
    remote.sun_family = AF_UNIX;
    strncpy(remote.sun_path, SOCK_FILE, sizeof(remote.sun_path) - 1);

    if (connect(conn, (struct sockaddr *)&remote, sizeof(remote)) == -1) {
        perror("connect (сервер запущен?)");
        close(conn);
        return EXIT_FAILURE;
    }

    printf("Подключено к серверу. Отправка сообщений...\n");

    if (argc == 1) {
        // Режим 0 (по умолчанию): три готовых сообщения
        const char *defaults[] = {
            "Hello World!\n",
            "This is a Test Message!!!\n",
            "Unix domain sockets are awesome.\n",
        };
        for (size_t k = 0; k < sizeof(defaults) / sizeof(defaults[0]); k++) {
            if (send_message(conn, defaults[k]) == -1) {
                close(conn);
                return EXIT_FAILURE;
            }
        }
    } else if (strcmp(argv[1], "-i") != 0) {
        // Режим 1: сообщения берутся из аргументов командной строки
        for (int k = 1; k < argc; k++) {
            char line[1024];
            snprintf(line, sizeof(line), "%s\n", argv[k]);
            if (send_message(conn, line) == -1) {
                close(conn);
                return EXIT_FAILURE;
            }
        }
    } else {
        // Режим 2 (флаг -i): сообщения вводятся с клавиатуры (или из pipe/файла)
        char line[1024];
        printf("Вводите текст (пустая строка или Ctrl+D — конец):\n");
        for (;;) {
            printf("> ");
            fflush(stdout);
            if (fgets(line, sizeof(line), stdin) == NULL) {
                printf("\n");
                break;
            }
            if (line[0] == '\n') break;
            if (send_message(conn, line) == -1) {
                close(conn);
                return EXIT_FAILURE;
            }
        }
    }

    printf("[CLIENT] Все сообщения отправлены. Закрытие соединения...\n");

    close(conn);
    return EXIT_SUCCESS;
}

