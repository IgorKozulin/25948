#include <poll.h>
#include "server_common.h"

int main(void)
{
    struct pollfd fds[MAX_CLIENTS + 1];
    nfds_t used = 1;
    nfds_t i;
    int status = 0;

    fds[0].fd = open_listener();
    if (fds[0].fd < 0) {
        perror("listen on " SOCKET_PATH);
        return 1;
    }
    fds[0].events = POLLIN;
    for (i = 1; i <= MAX_CLIENTS; ++i) {
        fds[i].fd = -1;
        fds[i].events = POLLIN;
    }

    fprintf(stderr, "poll server listening on %s\n", SOCKET_PATH);
    while (running) {
        int ready = poll(fds, used, 1000);

        if (ready < 0) {
            if (errno == EINTR)
                continue;
            perror("poll");
            status = 1;
            break;
        }
        if (ready == 0)
            continue;

        for (i = 1; i < used; ++i) {
            unsigned char buf[4096];
            ssize_t n;

            if (fds[i].fd < 0 || fds[i].revents == 0)
                continue;
            if (fds[i].revents & POLLNVAL) {
                fds[i].fd = -1;
                continue;
            }

            n = read(fds[i].fd, buf, sizeof(buf));
            if (n > 0) {
                if (display_uppercase(buf, (size_t)n) < 0) {
                    perror("stdout");
                    status = 1;
                    running = 0;
                    break;
                }
                continue;
            }
            if (n < 0 && (errno == EINTR || errno == EAGAIN ||
                          errno == EWOULDBLOCK))
                continue;
            if (n < 0)
                perror("read");
            fprintf(stderr, "Client fd=%d disconnected\n", fds[i].fd);
            close(fds[i].fd);
            fds[i].fd = -1;
        }

        while (used > 1 && fds[used - 1].fd < 0)
            --used;
        if (!running)
            break;

        if (fds[0].revents & (POLLERR | POLLHUP | POLLNVAL)) {
            fputs("Listener stopped responding\n", stderr);
            status = 1;
            break;
        }
        if (fds[0].revents & POLLIN) {
            int fd = accept(fds[0].fd, NULL, NULL);

            if (fd < 0) {
                if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK)
                    continue;
                perror("accept");
                status = 1;
                break;
            }
            for (i = 1; i <= MAX_CLIENTS && fds[i].fd >= 0; ++i)
                ;
            if (i > MAX_CLIENTS) {
                fputs("Too many clients\n", stderr);
                close(fd);
                continue;
            }
            if (set_nonblocking(fd, 1) < 0) {
                perror("fcntl");
                close(fd);
                continue;
            }
            fds[i].fd = fd;
            if (i >= used)
                used = i + 1;
            fprintf(stderr, "Client fd=%d connected\n", fd);
        }
    }

    for (i = 0; i < used; ++i)
        if (fds[i].fd >= 0)
            close(fds[i].fd);
    unlink(SOCKET_PATH);
    return status;
}
