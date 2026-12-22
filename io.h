#ifndef OS_IO_H
#define OS_IO_H

#include <stdint.h>
#include <stddef.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <errno.h>
#include <unistd.h>
#include <sys/mman.h>
#include <time.h>
#endif

static inline int same(const char *left, const char *right)
{
    while (*left && *left == *right) {
        ++left;
        ++right;
    }
    return *left == *right;
}

static inline int integer(const char *text, int *out)
{
    int negative = *text == '-';
    if (negative || *text == '+') ++text;
    if (!*text) return 0;
    int64_t value = 0;
    while (*text) {
        if (*text < '0' || *text > '9') return 0;
        value = value * 10 + *text++ - '0';
        if (value > (int64_t)INT32_MAX + negative) return 0;
    }
    *out = (int)(negative ? -value : value);
    return 1;
}

static inline int put_bytes(int stream, const char *data, size_t size)
{
#ifdef _WIN32
    HANDLE file = GetStdHandle(stream == 1 ? STD_OUTPUT_HANDLE : STD_ERROR_HANDLE);
    DWORD mode;
    if (GetConsoleMode(file, &mode)) {
        WCHAR wide[4096];
        int count = MultiByteToWideChar(CP_UTF8, 0, data, (int)size, wide, 4096);
        DWORD written;
        return count && WriteConsoleW(file, wide, count, &written, NULL)
               && written == (DWORD)count;
    }
#endif
    while (size) {
#ifdef _WIN32
        DWORD count;
        if (!WriteFile(file, data, (DWORD)size, &count, NULL) || !count) return 0;
#else
        ssize_t count = write(stream, data, size);
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) return 0;
#endif
        data += count;
        size -= count;
    }
    return 1;
}

static inline void message(int stream, const char *text)
{
    size_t size = 0;
    while (text[size]) ++size;
    if (size) put_bytes(stream, text, size);
}

static inline void number(int stream, int64_t value)
{
    char buffer[32];
    int pos = 32;
    uint64_t magnitude = value < 0 ? 0u - (uint64_t)value : (uint64_t)value;
    do {
        buffer[--pos] = '0' + magnitude % 10;
        magnitude /= 10;
    } while (magnitude);
    if (value < 0) buffer[--pos] = '-';
    put_bytes(stream, buffer + pos, 32 - pos);
}

static inline int failure(const char *what)
{
#ifdef _WIN32
    DWORD code = GetLastError();
#else
    int code = errno;
#endif
    message(2, what);
    message(2, " (код ");
    number(2, code);
    message(2, ")\n");
    return 1;
}

static inline int next_byte(void)
{
    static unsigned char data[4096];
    static int index, size;
    if (index >= size) {
#ifdef _WIN32
        DWORD count, mode;
        HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
        if (GetConsoleMode(input, &mode)) {
            WCHAR line[1024];
            if (!ReadConsoleW(input, line, 1024, &count, NULL)) return -2;
            if (!count || line[0] == 26) return -1;
            size = WideCharToMultiByte(CP_UTF8, 0, line, count,
                                       (char *)data, sizeof data, NULL, NULL);
            if (!size) return -2;
        } else {
            if (!ReadFile(input, data, sizeof data, &count, NULL))
                return GetLastError() == ERROR_BROKEN_PIPE ? -1 : -2;
            size = (int)count;
        }
#else
        do {
            size = (int)read(0, data, sizeof data);
        } while (size < 0 && errno == EINTR);
        if (size < 0) return -2;
#endif
        if (!size) return -1;
        index = 0;
    }
    return data[index++];
}

static inline int read_line(char *text, int capacity)
{
    int length = 0, byte, invalid = 0;
    while ((byte = next_byte()) >= 0 && byte != '\n') {
        if (byte == '\r') continue;
        if (!byte || length >= capacity - 1) invalid = 1;
        else text[length++] = (char)byte;
    }
    text[length] = 0;
    if (byte == -2) return -1;
    if (invalid) return -2;
    return length || byte == '\n';
}

static inline int split(char *line, char **parts, int limit)
{
    int count = 0;
    while (*line) {
        while (*line == ' ' || *line == '\t') ++line;
        if (!*line) break;
        if (count == limit) return -1;
        parts[count++] = line;
        while (*line && *line != ' ' && *line != '\t') ++line;
        if (*line) *line++ = 0;
    }
    return count;
}

#endif
