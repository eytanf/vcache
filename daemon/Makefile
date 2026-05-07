CC = gcc
CFLAGS = -Wall -Wextra

all: daemon

daemon: daemon.c
	$(CC) $(CFLAGS) -o daemon daemon.c

clean:
	rm -f daemon
