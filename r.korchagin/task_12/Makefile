CC = gcc
CFLAGS = -O2 -Wall -Wextra -std=c99 -D_POSIX_C_SOURCE=200112L
DEBUG = -DDEBUG
STAGE = 12

all: myshell

myshell: shell.c promptline.c parseline.c shell.h
	$(CC) $(CFLAGS) $(DEBUG) -DSHELL_STAGE=$(STAGE) -o myshell shell.c promptline.c parseline.c

clean:
	rm -f myshell
