#ifndef GAME_H
#define GAME_H

#include "ipc.h"

enum { USERS = 32, ROOMS = 12, LIMIT = 8, LETTERS = 5, NAME = 64 };
enum { EMPTY, REQUEST, ANSWER };
typedef struct {
    int pid, state;
    char input[256];
    char output[512];
} Slot;

typedef struct {
    int server;
    Slot slots[USERS];
} Bus;

static Bus *bus;
static Mapping memory;
static Gate wake;
static Gate replies[USERS];
#ifdef _WIN32
static HANDLE mutex;
#else
static int lock_fd = -1;
#endif

static int setup(int id, int create)
{
    object_name(memory.name, "words_bus_", id, 0);
    object_name(wake.name, "words_wake_", id, 0);
    if (!map_open(&memory, sizeof(Bus), create)) return 0;
    bus = memory.view;
#ifdef _WIN32
    char name[80];
    object_name(name, "words_mutex_", id, 0);
    mutex = create ? CreateMutexA(NULL, FALSE, name)
                   : OpenMutexA(SYNCHRONIZE | MUTEX_MODIFY_STATE, FALSE, name);
    if (!mutex) return 0;
#else
    lock_fd = shm_open(memory.name, O_RDWR, 0);
    if (lock_fd < 0) return 0;
#endif
    if (!gate_open(&wake, create, 0)) return 0;
    for (int index = 0; index < USERS; ++index) {
        object_name(replies[index].name, "words_answer_", id, index);
        if (!gate_open(replies + index, create, 0)) return 0;
    }
    return 1;
}

static int access_bus(int enter)
{
#ifdef _WIN32
    if (!enter) return ReleaseMutex(mutex) != 0;
    DWORD result = WaitForSingleObject(mutex, 5000);
    return result == WAIT_OBJECT_0 || result == WAIT_ABANDONED;
#else
    struct flock lock = {.l_type = enter ? F_WRLCK : F_UNLCK, .l_whence = SEEK_SET};
    int result;
    do {
        result = fcntl(lock_fd, F_SETLKW, &lock);
    } while (result == -1 && errno == EINTR);
    return result == 0;
#endif
}

static int cleanup(int status)
{
    int bad = 0;
#ifdef _WIN32
    if (mutex && !CloseHandle(mutex)) bad = 1;
#else
    if (lock_fd >= 0 && close(lock_fd)) bad = 1;
#endif
    for (int index = 0; index < USERS; ++index)
        bad |= gate_close(replies + index);
    bad |= gate_close(&wake);
    bad |= map_close(&memory);
    if (bad) return failure("Ошибка освобождения ресурсов");
    return status;
}

static void copy_text(char *to, const char *from)
{
    while ((*to++ = *from++) != 0) {}
}
#endif
