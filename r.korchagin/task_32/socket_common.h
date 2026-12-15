#ifndef SOCKET_COMMON_H
#define SOCKET_COMMON_H

#include <errno.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#define SOCKET_PATH "./socket"

static void socket_address(struct sockaddr_un *address)
{
    memset(address, 0, sizeof(*address));
    address->sun_family = AF_UNIX;
    memcpy(address->sun_path, SOCKET_PATH, sizeof(SOCKET_PATH));
}

static int write_all(int fd, const void *data, size_t count)
{
    const char *bytes = data;

    while (count != 0) {
        ssize_t written = write(fd, bytes, count);

        if (written < 0 && errno == EINTR)
            continue;
        if (written <= 0) {
            if (written == 0)
                errno = EIO;
            return -1;
        }
        bytes += written;
        count -= (size_t)written;
    }
    return 0;
}

#endif
