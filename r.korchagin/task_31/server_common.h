#ifndef SERVER_COMMON_H
#define SERVER_COMMON_H

#include <ctype.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <sys/stat.h>
#include "socket_common.h"

#define MAX_CLIENTS 64

static volatile sig_atomic_t running = 1;

static void stop_server(int signal_number)
{
    (void)signal_number;
    running = 0;
}

static int install_handler(int signal_number, void (*handler)(int))
{
    struct sigaction action;

    memset(&action, 0, sizeof(action));
    action.sa_handler = handler;
    sigemptyset(&action.sa_mask);
    return sigaction(signal_number, &action, NULL);
}

static int set_nonblocking(int fd, int enabled)
{
    int flags = fcntl(fd, F_GETFL);

    if (flags < 0)
        return -1;
    return fcntl(fd, F_SETFL, enabled ? flags | O_NONBLOCK : flags & ~O_NONBLOCK);
}

static int remove_stale_socket(const struct sockaddr_un *address)
{
    struct stat info;
    int probe, error;

    if (lstat(SOCKET_PATH, &info) < 0)
        return -1;
    if (!S_ISSOCK(info.st_mode)) {
        errno = EADDRINUSE;
        return -1;
    }

    probe = socket(AF_UNIX, SOCK_STREAM, 0);
    if (probe < 0)
        return -1;
    if (set_nonblocking(probe, 1) < 0) {
        error = errno;
        close(probe);
        errno = error;
        return -1;
    }
    error = EADDRINUSE;
    if (connect(probe, (const struct sockaddr *)address, sizeof(*address)) < 0)
        error = errno;
    close(probe);
    if (error == ECONNREFUSED)
        return unlink(SOCKET_PATH);
    errno = error;
    return -1;
}

static int open_listener(void)
{
    struct sockaddr_un address;
    int fd, error;

    if (install_handler(SIGINT, stop_server) < 0 ||
        install_handler(SIGTERM, stop_server) < 0 ||
        install_handler(SIGPIPE, SIG_IGN) < 0)
        return -1;

    fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0)
        return -1;
    socket_address(&address);
    if (bind(fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
        if (errno != EADDRINUSE || remove_stale_socket(&address) < 0 ||
            bind(fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
            error = errno;
            close(fd);
            errno = error;
            return -1;
        }
    }

    if (set_nonblocking(fd, 1) < 0 || listen(fd, MAX_CLIENTS) < 0) {
        error = errno;
        close(fd);
        unlink(SOCKET_PATH);
        errno = error;
        return -1;
    }
    return fd;
}

static int display_uppercase(unsigned char *bytes, size_t count)
{
    size_t i;

    for (i = 0; i < count; ++i)
        bytes[i] = (unsigned char)toupper(bytes[i]);
    return write_all(STDOUT_FILENO, bytes, count);
}

#endif
