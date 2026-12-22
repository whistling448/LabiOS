CFLAGS = -std=c11 -O2 -Wall -Wextra -Werror -fno-builtin -D_GNU_SOURCE

timsort: timsort.c io.h
	$(CC) $(CFLAGS) timsort.c -pthread -o $@

clean:
	$(RM) timsort
