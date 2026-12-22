#include "channel.h"
#include "numbers.h"

#ifdef _WIN32
static HANDLE output;
#else
static int output;
#endif

static int consume(int byte)
{
    static char token[256];
    static int length, has_value;
    static float result;
    if (byte != ' ' && byte != '\r' && byte != '\t' && byte != '\n') {
        if (length == 255 || !byte) return INVALID;
        token[length++] = (char)byte;
        return OK;
    }
    if (length) {
        float value;
        token[length] = 0;
        length = 0;
        if (parse_number(token, &value) < 0) return INVALID;
        if (!has_value) {
            result = value;
            has_value = 1;
        } else if (value == 0) {
            return ZERO;
        } else {
            result /= value;
        }
    }
    if (byte == '\n' && has_value) {
        char text[32];
        size_t size = format_number(result, text);
#ifdef _WIN32
        DWORD written;
        if (!WriteFile(output, text, (DWORD)size, &written, NULL) || written != size)
#else
        if (!put_bytes(output, text, size))
#endif
        {
            failure("Ошибка записи в файл");
            return IO_ERROR;
        }
        has_value = 0;
    }
    return OK;
}

static int respond(int status)
{
    packet->status = status;
    if (post(&reply)) return 0;
    return failure("Ошибка отправки ответа");
}

static int process_commands(void)
{
    if (respond(OK)) return 1;
    for (;;) {
        int ready = take(&request, 500);
        if (ready < 0) return failure("Ошибка ожидания команды");
        if (!ready) {
            if (!alive(packet->owner)) return 1;
            continue;
        }
        int length = packet->length;
        if (length < 0 || length > (int)sizeof packet->data) return 1;
        int status = length ? OK : consume('\n');
        for (int index = 0; index < length && status == OK; ++index)
            status = consume(packet->data[index]);
        if (respond(status)) return 1;
        if (status != OK) return status == ZERO ? 2 : 1;
        if (!length) return 0;
    }
}

#ifdef _WIN32
int wmain(int argc, WCHAR **argv)
#else
int main(int argc, char **argv)
#endif
{
    if (argc != 3) {
        message(2, "Запустить родительскую программу parent.\n");
        return 1;
    }
    int id;
#ifdef _WIN32
    char digits[16];
    if (!WideCharToMultiByte(CP_UTF8, 0, argv[1], -1, digits, 16, NULL, NULL))
        return 1;
#else
    char *digits = argv[1];
#endif
    if (!integer(digits, &id) || id < 1) return 1;
    if (!connect_channel(id, 0)) return disconnect(failure("Ошибка подключения"));
#ifdef _WIN32
    output = CreateFileW(argv[2], GENERIC_WRITE, FILE_SHARE_READ, NULL,
                         CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (output == INVALID_HANDLE_VALUE) {
#else
    output = open(argv[2], O_CREAT | O_TRUNC | O_WRONLY, 0666);
    if (output < 0) {
#endif
        failure("Не удалось открыть выходной файл");
        respond(IO_ERROR);
        return disconnect(1);
    }
    int status = process_commands();
#ifdef _WIN32
    if (!CloseHandle(output))
#else
    if (close(output))
#endif
        status = failure("Ошибка закрытия файла");
    return disconnect(status);
}
