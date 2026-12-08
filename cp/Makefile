CC      = gcc
CFLAGS  = -std=c99 -Wall -Wextra
LDLIBS  = -pthread

all: server client

server: server.c game.c net.c
	$(CC) $(CFLAGS) -o $@ server.c game.c net.c $(LDLIBS)

client: client.c net.c
	$(CC) $(CFLAGS) -o $@ client.c net.c $(LDLIBS)

clean:
	rm -f server client

.PHONY: all clean
