#include <aio.h>
#include <time.h>
#include "server_common.h"

struct client {
    int fd;
    struct aiocb request;
    unsigned char byte;
    int pending;
};

static struct client clients[MAX_CLIENTS];
static volatile sig_atomic_t aio_notice;

static void read_completed(int signal_number)
{
    (void)signal_number;
    aio_notice = 1;
}

static void close_client(struct client *client)
{
    fprintf(stderr, "Client fd=%d disconnected\n", client->fd);
    close(client->fd);
    client->fd = -1;
}

static void queue_read(struct client *client)
{
    struct aiocb *request = &client->request;

    memset(request, 0, sizeof(*request));
    request->aio_fildes = client->fd;
    request->aio_buf = &client->byte;
    request->aio_nbytes = 1;
    request->aio_sigevent.sigev_notify = SIGEV_SIGNAL;
    request->aio_sigevent.sigev_signo = SIGUSR1;

    if (aio_read(request) == 0) {
        client->pending = 1;
    } else if (errno != EAGAIN && errno != EINTR) {
        perror("aio_read");
        close_client(client);
    }
}

static int add_clients(int listener)
{
    int accepted;

    for (accepted = 0; running && accepted < MAX_CLIENTS; ++accepted) {
        int i;
        int fd = accept(listener, NULL, NULL);

        if (fd < 0) {
            if (errno == EINTR)
                continue;
            if (errno == EAGAIN || errno == EWOULDBLOCK)
                return 0;
            perror("accept");
            return -1;
        }
        for (i = 0; i < MAX_CLIENTS && clients[i].fd >= 0; ++i)
            ;
        if (i == MAX_CLIENTS) {
            fputs("Too many clients\n", stderr);
            close(fd);
            continue;
        }

        /* Solaris AIO needs a blocking socket for each client. */
        if (set_nonblocking(fd, 0) < 0) {
            perror("fcntl");
            close(fd);
            continue;
        }
        clients[i].fd = fd;
        fprintf(stderr, "Client fd=%d connected\n", fd);
        queue_read(&clients[i]);
    }
    return 0;
}

static int handle_read(struct client *client)
{
    int error;
    ssize_t count;

    if (!client->pending) {
        queue_read(client);
        return 0;
    }

    error = aio_error(&client->request);
    if (error == EINPROGRESS)
        return 0;

    count = aio_return(&client->request);
    client->pending = 0;
    if (error == EAGAIN || error == EINTR) {
        queue_read(client);
        return 0;
    }
    if (error != 0 || count <= 0) {
        if (error > 0 && error != ECANCELED)
            fprintf(stderr, "aio_read: %s\n", strerror(error));
        else if (count < 0 && error != ECANCELED)
            perror("aio_return");
        close_client(client);
        return 0;
    }
    if (display_uppercase(&client->byte, 1) < 0)
        return -1;
    queue_read(client);
    return 0;
}

static void stop_client(struct client *client)
{
    if (client->pending) {
        const struct aiocb *requests[] = { &client->request };
        const struct timespec timeout = { 0, 50000000L };

        shutdown(client->fd, SHUT_RDWR);
        aio_cancel(client->fd, &client->request);
        if (aio_error(&client->request) == EINPROGRESS)
            aio_suspend(requests, 1, &timeout);
        if (aio_error(&client->request) != EINPROGRESS)
            aio_return(&client->request);
    }
    close(client->fd);
}

int main(void)
{
    const struct timespec delay = { 0, 10000000L };
    int listener, i, status = 0;

    for (i = 0; i < MAX_CLIENTS; ++i)
        clients[i].fd = -1;

    if (install_handler(SIGUSR1, read_completed) < 0) {
        perror("sigaction");
        return 1;
    }
    listener = open_listener();
    if (listener < 0) {
        perror("listen on " SOCKET_PATH);
        return 1;
    }
    fprintf(stderr, "POSIX AIO server listening on %s\n", SOCKET_PATH);

    while (running) {
        aio_notice = 0;
        if (add_clients(listener) < 0) {
            status = 1;
            break;
        }
        for (i = 0; running && i < MAX_CLIENTS; ++i) {
            if (clients[i].fd >= 0 && handle_read(&clients[i]) < 0) {
                perror("stdout");
                status = 1;
                running = 0;
            }
        }

        /* SIGUSR1 wakes nanosleep. The timeout also checks for new clients. */
        if (running && !aio_notice)
            nanosleep(&delay, NULL);
    }

    close(listener);
    unlink(SOCKET_PATH);
    for (i = 0; i < MAX_CLIENTS; ++i)
        if (clients[i].fd >= 0)
            stop_client(&clients[i]);
    return status;
}
