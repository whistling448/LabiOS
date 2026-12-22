#include "game.h"

static int exchange(int index, int id, const char *line)
{
    Slot *slot = bus->slots + index;
    if (!access_bus(1)) return failure("Ошибка блокировки");
    int online = bus->server == id && alive(id);
    if (online) {
        copy_text(slot->input, line);
        slot->state = REQUEST;
    }
    if (!access_bus(0)) return failure("Ошибка снятия блокировки");
    if (!online) {
        message(2, "Сервер остановлен.\n");
        return 1;
    }
    if (!post(&wake)) return failure("Ошибка отправки");
    for (int retry = 0; retry < 20; ++retry) {
        int ready = take(replies + index, 250);
        if (ready < 0) return failure("Ошибка ожидания");
        if (!access_bus(1)) return failure("Ошибка блокировки");
        int answered = slot->state == ANSWER;
        online = bus->server == id;
        char text[512];
        if (answered) {
            copy_text(text, slot->output);
            slot->state = EMPTY;
        }
        if (!access_bus(0)) return failure("Ошибка снятия блокировки");
        if (answered) {
            message(1, text);
            message(1, "\n");
            return 0;
        }
        if (!online || !alive(id)) break;
    }
    message(2, "Нет ответа от сервера.\n");
    return 1;
}

int main(int argc, char **argv)
{
    int id;
    if (argc != 2 || !integer(argv[1], &id) || id < 1) {
        message(2, "Запуск: client номер_сервера\n");
        return 1;
    }
    if (!setup(id, 0)) return cleanup(failure("Не удалось подключиться"));
    if (!access_bus(1)) return cleanup(failure("Ошибка блокировки"));
    int index = 0;
    while (index < USERS && bus->slots[index].pid) ++index;
    if (index == USERS || bus->server != id || !alive(id)) {
        access_bus(0);
        message(2, "Сервер недоступен или все места заняты.\n");
        return cleanup(1);
    }
    bus->slots[index].pid = process_id();
    bus->slots[index].state = EMPTY;
    if (!access_bus(0)) return cleanup(failure("Ошибка снятия блокировки"));
    message(1, "Игрок ");
    number(1, index + 1);
    message(1, "\nКоманды: create имя N, join имя, guess слово, status, leave, quit\n");
    int status = 0;
    for (;;) {
        char line[256];
        int result = read_line(line, sizeof line);
        if (result == -2) {
            message(2, "Команда слишком длинная.\n");
            continue;
        }
        if (result == -1) status = failure("Ошибка чтения");
        if (result <= 0) copy_text(line, "quit");
        if (!*line) continue;
        if (exchange(index, id, line)) {
            status = 1;
            break;
        }
        if (same(line, "quit")) break;
    }
    if (!status) {
        if (!access_bus(1)) return cleanup(failure("Ошибка блокировки"));
        bus->slots[index].pid = 0;
        if (!access_bus(0)) return cleanup(failure("Ошибка снятия блокировки"));
    }
    return cleanup(status);
}
