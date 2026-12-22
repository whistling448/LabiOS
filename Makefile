CFLAGS = -std=c11 -O2 -Wall -Wextra -Werror -fno-builtin -D_GNU_SOURCE

all: libfirst.so libsecond.so linked dynamic

libfirst.so: library.c contracts.h
	$(CC) $(CFLAGS) -fPIC -shared library.c -o $@

libsecond.so: library.c contracts.h
	$(CC) $(CFLAGS) -fPIC -shared -DSECOND library.c -o $@

linked: main.c io.h contracts.h numbers.c numbers.h libfirst.so
	$(CC) $(CFLAGS) main.c numbers.c -L. -lfirst -Wl,-rpath,'$$ORIGIN' -o $@

dynamic: main.c io.h contracts.h numbers.c numbers.h
	$(CC) $(CFLAGS) -DDYNAMIC main.c numbers.c -ldl -o $@

clean:
	$(RM) linked dynamic libfirst.so libsecond.so
