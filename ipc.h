#ifndef OS_IPC_H
#define OS_IPC_H
#include "io.h"
#ifndef _WIN32
#include <fcntl.h>
#include <semaphore.h>
#include <sys/stat.h>
#include <signal.h>
#endif

typedef struct {
    char name[80];
    void *view;
    size_t size;
    int owned;
#ifdef _WIN32
    HANDLE file;
#endif
} Mapping;

typedef struct {
    char name[80];
    int owned;
#ifdef _WIN32
    HANDLE handle;
#else
    sem_t *handle;
#endif
} Gate;

static inline void object_name(char *name, const char *prefix, uint64_t id, int index)
{
    char reversed[32];
    int count = 0;
#ifndef _WIN32
    *name++ = '/';
#endif
    while (*prefix) *name++ = *prefix++;
    do {
        reversed[count++] = '0' + id % 10;
        id /= 10;
    } while (id);
    while (count) *name++ = reversed[--count];
    *name++ = '_';
    *name++ = '0' + index / 10;
    *name++ = '0' + index % 10;
    *name = 0;
}

static inline int map_open(Mapping *map, size_t size, int create)
{
    map->size = size;
#ifdef _WIN32
    if (create) {
        map->file = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL,
                                      PAGE_READWRITE, 0, (DWORD)size, map->name);
        if (!map->file || GetLastError() == ERROR_ALREADY_EXISTS) return 0;
    } else {
        map->file = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, map->name);
        if (!map->file) return 0;
    }
    map->view = MapViewOfFile(map->file, FILE_MAP_ALL_ACCESS, 0, 0, size);
#else
    int flags = O_RDWR | (create ? O_CREAT | O_EXCL : 0);
    int fd = shm_open(map->name, flags, 0600);
    if (fd < 0) return 0;
    map->owned = create;
    struct stat info;
    if ((create && ftruncate(fd, size)) || fstat(fd, &info) ||
        info.st_size != (off_t)size) {
        close(fd);
        return 0;
    }
    void *memory = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (memory != MAP_FAILED) map->view = memory;
    if (close(fd)) return 0;
#endif
    return map->view != NULL;
}

static inline int map_close(Mapping *map)
{
    int bad = 0;
#ifdef _WIN32
    if (map->view && !UnmapViewOfFile(map->view)) bad = 1;
    if (map->file && !CloseHandle(map->file)) bad = 1;
#else
    if (map->view && munmap(map->view, map->size)) bad = 1;
    if (map->owned && shm_unlink(map->name)) bad = 1;
#endif
    return bad;
}

static inline int gate_open(Gate *gate, int create, int initial)
{
#ifdef _WIN32
    if (create) {
        gate->handle = CreateSemaphoreA(NULL, initial, 32767, gate->name);
        if (!gate->handle || GetLastError() == ERROR_ALREADY_EXISTS) return 0;
    } else {
        gate->handle = OpenSemaphoreA(SYNCHRONIZE | SEMAPHORE_MODIFY_STATE,
                                     FALSE, gate->name);
    }
    return gate->handle != NULL;
#else
    gate->handle = sem_open(gate->name, create ? O_CREAT | O_EXCL : 0,
                            0600, (unsigned)initial);
    if (gate->handle == SEM_FAILED) {
        gate->handle = NULL;
        return 0;
    }
    gate->owned = create;
    return 1;
#endif
}

static inline int gate_close(Gate *gate)
{
    int bad = 0;
#ifdef _WIN32
    if (gate->handle && !CloseHandle(gate->handle)) bad = 1;
#else
    if (gate->handle && sem_close(gate->handle)) bad = 1;
    if (gate->owned && sem_unlink(gate->name)) bad = 1;
#endif
    return bad;
}

static inline int post(Gate *gate)
{
#ifdef _WIN32
    return ReleaseSemaphore(gate->handle, 1, NULL) != 0;
#else
    return sem_post(gate->handle) == 0;
#endif
}

static inline int take(Gate *gate, int millis)
{
#ifdef _WIN32
    DWORD status = WaitForSingleObject(gate->handle, (DWORD)millis);
    if (status == WAIT_TIMEOUT) return 0;
    return status == WAIT_OBJECT_0 ? 1 : -1;
#else
    struct timespec until;
    if (clock_gettime(CLOCK_REALTIME, &until)) return -1;
    until.tv_sec += millis / 1000;
    until.tv_nsec += (millis % 1000) * 1000000L;
    if (until.tv_nsec >= 1000000000L) {
        ++until.tv_sec;
        until.tv_nsec -= 1000000000L;
    }
    int result;
    do {
        result = sem_timedwait(gate->handle, &until);
    } while (result && errno == EINTR);
    if (!result) return 1;
    return errno == ETIMEDOUT ? 0 : -1;
#endif
}

static inline int process_id(void)
{
#ifdef _WIN32
    return (int)GetCurrentProcessId();
#else
    return (int)getpid();
#endif
}

static inline int alive(int pid)
{
    if (pid <= 0) return 0;
#ifdef _WIN32
    HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, (DWORD)pid);
    if (!process) return GetLastError() == ERROR_ACCESS_DENIED;
    DWORD status = WaitForSingleObject(process, 0);
    CloseHandle(process);
    return status == WAIT_TIMEOUT;
#else
    return kill(pid, 0) == 0 || errno == EPERM;
#endif
}

#endif
