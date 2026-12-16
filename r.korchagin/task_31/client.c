#include <signal.h>
#include <stdio.h>
#include <time.h>
#include "socket_common.h"

int main(int argc, char **argv)
{
    const char *messages[] = {
        "hello from client\n",
        "this is a test message\n",
        "unix domain sockets are awesome\n"
    };
    const char *name = argc > 1 ? argv[1] : "client";
    struct sockaddr_un address;
    int fd, status = 0;
    size_t i;

    if (signal(SIGPIPE, SIG_IGN) == SIG_ERR) {
        perror("signal");
        return 1;
    }
    fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) {
        perror("socket");
        return 1;
    }
    socket_address(&address);
    if (connect(fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
        perror("connect to " SOCKET_PATH);
        close(fd);
        return 1;
    }
    for (i = 0; i < sizeof(messages) / sizeof(messages[0]); ++i) {
        char line[512];
        int length = snprintf(line, sizeof(line), "[%s] %s", name, messages[i]);

        if (length < 0 || (size_t)length >= sizeof(line)) {
            fputs("Client name is too long\n", stderr);
            status = 1;
            break;
        }
        if (write_all(fd, line, (size_t)length) < 0) {
            perror("write");
            status = 1;
            break;
        }
        if (i + 1 < sizeof(messages) / sizeof(messages[0])) {
            struct timespec delay = { 0, 500000000L };
            while (nanosleep(&delay, &delay) < 0 && errno == EINTR)
                ;
        }
    }
    close(fd);
    return status;
}
