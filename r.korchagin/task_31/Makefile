CC = gcc
CFLAGS = -O2 -Wall -Wextra -std=c99 -D_POSIX_C_SOURCE=200112L -D__EXTENSIONS__
LDLIBS = -lsocket -lnsl -lrt

all: server client

server: server.c server_common.h socket_common.h
	$(CC) $(CFLAGS) -o server server.c $(LDLIBS)

client: client.c socket_common.h
	$(CC) $(CFLAGS) -o client client.c $(LDLIBS)

clean:
	rm -f server client
