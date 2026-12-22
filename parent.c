#include "channel.h"
#ifndef _WIN32
#include <sys/wait.h>
static pid_t child;
static int reaped, child_status;
#else
static PROCESS_INFORMATION child;
#endif

static int launch(char *filename, int id)
{
    char digits[16];
    int pos = 15;
    digits[pos] = 0;
    do {
        digits[--pos] = '0' + id % 10;
        id /= 10;
    } while (id);
#ifdef _WIN32
    static WCHAR command[4200];
    const WCHAR prefix[] = L"child.exe ";
    int index = 0;
    while (prefix[index]) {
        command[index] = prefix[index];
        ++index;
    }
    while (digits[pos]) command[index++] = digits[pos++];
    command[index++] = ' ';
    command[index++] = '"';
    int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, filename,
                                    -1, command + index, 4096);
    if (!count) return 0;
    command[index + count - 1] = '"';
    STARTUPINFOW startup = {.cb = sizeof startup};
    if (!CreateProcessW(L".\\child.exe", command, NULL, NULL, FALSE, 0,
                        NULL, NULL, &startup, &child)) return 0;
    if (!CloseHandle(child.hThread)) failure("Ошибка закрытия потока");
#else
    child = fork();
    if (child < 0) return 0;
    if (!child) {
        char *args[] = {"./child", digits + pos, filename, NULL};
        extern char **environ;
        execve(args[0], args, environ);
        _exit(failure("Не удалось запустить child"));
    }
#endif
    return 1;
}

static int response(void)
{
    for (;;) {
        int ready = take(&reply, 300);
        if (ready < 0) return failure("Ошибка ожидания ответа");
        if (ready) {
            if (packet->status == ZERO) {
                message(2, "Деление на ноль. Оба процесса завершаются.\n");
                return 2;
            }
            if (packet->status == INVALID) message(2, "Некорректное число.\n");
            return packet->status != OK;
        }
#ifdef _WIN32
        if (WaitForSingleObject(child.hProcess, 0) == WAIT_TIMEOUT) continue;
#else
        pid_t status = waitpid(child, &child_status, WNOHANG);
        if (!status || (status < 0 && errno == EINTR)) continue;
        reaped = status == child;
#endif
        if (take(&reply, 0) == 1) return packet->status == ZERO ? 2 : 1;
        message(2, "Нет ответа от дочернего процесса.\n");
        return 1;
    }
}

static int exchange(void)
{
    int status = response();
    while (!status) {
        int length = 0, byte = 0;
        while (length < (int)sizeof packet->data) {
            byte = next_byte();
            if (byte < 0) break;
            packet->data[length++] = (char)byte;
            if (byte == '\n') break;
        }
        if (byte == -2) return failure("Ошибка чтения команды");
        packet->length = length;
        if (!post(&request)) return failure("Ошибка отправки команды");
        status = response();
        if (!length) break;
    }
    return status;
}

int main(void)
{
    static char filename[4096];
    if (read_line(filename, sizeof filename) != 1 || !filename[0]) {
        message(2, "В первой строке нужно указать имя файла.\n");
        return 1;
    }
#ifdef _WIN32
    for (int index = 0; filename[index]; ++index) {
        if (filename[index] == '"' || (filename[index] == '\\' && !filename[index + 1])) {
            message(2, "Недопустимый путь.\n");
            return 1;
        }
    }
    unsigned tick = GetTickCount();
#else
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now)) return failure("Ошибка таймера");
    unsigned tick = (unsigned)now.tv_nsec;
#endif
    int id = (int)(((unsigned)process_id() * 2654435761u + tick) % 2147483646u) + 1;
    if (!connect_channel(id, 1)) return disconnect(failure("Ошибка создания объектов"));
    if (!launch(filename, id)) return disconnect(failure("Ошибка запуска child"));
    int status = exchange();
    if (status) {
        packet->length = -1;
        if (!post(&request)) failure("Ошибка остановки");
    }
#ifdef _WIN32
    DWORD code;
    if (WaitForSingleObject(child.hProcess, INFINITE) != WAIT_OBJECT_0 ||
        !GetExitCodeProcess(child.hProcess, &code)) status = failure("Ошибка ожидания");
    else if (!status) status = code != 0;
    if (!CloseHandle(child.hProcess)) status = failure("Ошибка закрытия процесса");
#else
    if (!reaped) {
        pid_t result;
        do {
            result = waitpid(child, &child_status, 0);
        } while (result < 0 && errno == EINTR);
        if (result < 0) status = failure("Ошибка waitpid");
    }
    if (!status && (!WIFEXITED(child_status) || WEXITSTATUS(child_status))) status = 1;
#endif
    return disconnect(status);
}
