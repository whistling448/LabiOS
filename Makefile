CFLAGS = -std=c11 -O2 -Wall -Wextra -Werror -fno-builtin -D_GNU_SOURCE

all: parent child

parent: parent.c channel.h ipc.h io.h
	$(CC) $(CFLAGS) parent.c -o $@ -pthread -lrt

child: child.c numbers.c numbers.h channel.h ipc.h io.h
	$(CC) $(CFLAGS) child.c numbers.c -o $@ -pthread -lrt

clean:
	$(RM) parent child
