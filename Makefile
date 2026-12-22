CFLAGS = -std=c11 -O2 -Wall -Wextra -Werror -fno-builtin -D_GNU_SOURCE

all: server client

server client: %: %.c game.h ipc.h io.h
	$(CC) $(CFLAGS) $< -o $@ -pthread -lrt

clean:
	$(RM) server client
