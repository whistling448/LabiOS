#include "game.h"

typedef struct {
    char name[NAME];
    int target, players, started, attempts;
    const char *secret;
} Room;

static Room rooms[ROOMS];
static Room *joined[USERS];
static char notice[USERS][160];
static int stopping;

static const char *words[] = {
    "лампа", "сосна", "книга", "парта", "лодка", "ветер",
    "берег", "кошка", "трава", "город", "школа", "билет",
    "маска", "волна", "рыбак", "кубик", "сахар", "дверь",
    "груша", "метро", "поезд", "песок", "озеро", "стена"
};

static uint32_t seed;
static int demo;
static const char *choose_word(void)
{
    if (demo) return "лампа";
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return words[seed % (sizeof words / sizeof words[0])];
}

static int letters(const char *text, int *out)
{
    const unsigned char *ptr = (const unsigned char *)text;
    for (int pos = 0; pos < LETTERS; ++pos) {
        if (ptr[0] != 0xd0 && ptr[0] != 0xd1) return 0;
        if ((ptr[1] & 0xc0) != 0x80) return 0;
        int code = ((ptr[0] & 31) << 6) | (ptr[1] & 63);
        if (code >= 0x410 && code <= 0x42f) code += 32;
        if (code == 0x401) code = 0x451;
        if ((code < 0x430 || code > 0x44f) && code != 0x451) return 0;
        out[pos] = code == 0x451 ? 32 : code - 0x430;
        ptr += 2;
    }
    return !*ptr;
}

static int score(const char *secret, const char *guess, int *cows)
{
    int answer[LETTERS], input[LETTERS], remaining[33] = {0};
    if (!letters(secret, answer) || !letters(guess, input)) return -1;
    int bulls = 0;
    *cows = 0;
    for (int pos = 0; pos < LETTERS; ++pos) {
        if (input[pos] == answer[pos]) ++bulls;
        else ++remaining[answer[pos]];
    }
    for (int pos = 0; pos < LETTERS; ++pos) {
        if (input[pos] != answer[pos] && remaining[input[pos]] > 0) {
            --remaining[input[pos]];
            ++*cows;
        }
    }
    return bulls;
}

static char *append(char *dest, const char *source)
{
    while (*source) *dest++ = *source++;
    *dest = 0;
    return dest;
}

static char *digits(char *dest, unsigned value)
{
    if (value >= 10) dest = digits(dest, value / 10);
    *dest++ = '0' + value % 10;
    *dest = 0;
    return dest;
}

static void leave(int index)
{
    Room *room = joined[index];
    if (room && --room->players == 0) room->name[0] = 0;
    joined[index] = NULL;
    notice[index][0] = 0;
}

static void describe(Room *room, char *out)
{
    char *end = append(out, room->name);
    end = append(end, room->started ? " | Игра идёт | " : " | Ожидание | ");
    end = digits(end, room->players);
    end = digits(append(end, "/"), room->target);
    digits(append(end, " | Попыток: "), room->attempts);
}

static void finish(Room *room, int winner, char *out)
{
    char *end = digits(append(out, "Победил игрок "), winner + 1);
    end = append(end, ". Слово: ");
    end = append(end, room->secret);
    digits(append(end, ". Попыток: "), room->attempts);
    for (int index = 0; index < USERS; ++index) {
        if (joined[index] != room) continue;
        if (index != winner) copy_text(notice[index], out);
        joined[index] = NULL;
    }
    room->name[0] = 0;
}

static void command(int index, char *line, char *out)
{
    char *args[3];
    int count = split(line, args, 3);
    Room *room = joined[index];
    if (count == 1 && same(args[0], "quit")) {
        leave(index);
        copy_text(out, "Выход.");
        return;
    }
    if (notice[index][0]) {
        copy_text(out, notice[index]);
        notice[index][0] = 0;
        return;
    }
    if (count == 1 && same(args[0], "leave")) {
        leave(index);
        copy_text(out, "Вы вышли из комнаты.");
        return;
    }
    if (count == 1 && same(args[0], "status")) {
        if (room) describe(room, out);
        else copy_text(out, "Вы вне игры.");
        return;
    }
    int create = count == 3 && same(args[0], "create");
    if (create || (count == 2 && same(args[0], "join"))) {
        if (room) {
            copy_text(out, "Сначала выйти из текущей комнаты.");
            return;
        }
        int length = 0;
        while (args[1][length]) ++length;
        if (length >= NAME) {
            copy_text(out, "Имя комнаты слишком длинное.");
            return;
        }
        Room *available = NULL;
        for (int pos = 0; pos < ROOMS; ++pos) {
            if (!rooms[pos].name[0]) available = &rooms[pos];
            else if (same(rooms[pos].name, args[1])) room = &rooms[pos];
        }
        if (create) {
            int target;
            if (room || !available) {
                copy_text(out, room ? "Имя занято." : "Нет свободных комнат.");
                return;
            }
            if (!integer(args[2], &target) || target < 2 || target > LIMIT) {
                copy_text(out, "Нужно от 2 до 8 игроков.");
                return;
            }
            room = available;
            *room = (Room){.target = target, .secret = choose_word()};
            copy_text(room->name, args[1]);
        }
        if (!room || room->started) {
            copy_text(out, room ? "Игра уже началась." : "Комната не найдена.");
            return;
        }
        joined[index] = room;
        if (++room->players == room->target) room->started = 1;
        describe(room, out);
        return;
    }
    if (count == 2 && same(args[0], "guess")) {
        if (!room || !room->started) {
            copy_text(out, "Игра ещё не началась.");
            return;
        }
        int cows, bulls = score(room->secret, args[1], &cows);
        if (bulls < 0) {
            copy_text(out, "Ввести пять русских букв.");
            return;
        }
        ++room->attempts;
        if (bulls == LETTERS) finish(room, index, out);
        else {
            char *end = digits(append(out, "Быки: "), bulls);
            digits(append(end, ". Коровы: "), cows);
        }
        return;
    }
    copy_text(out, "Команды: create имя N, join имя, guess слово, status, leave, quit");
}

#ifdef _WIN32
static HANDLE stop_event;
static BOOL WINAPI interrupt(DWORD event)
{
    if (event != CTRL_C_EVENT && event != CTRL_BREAK_EVENT) return FALSE;
    SetEvent(stop_event);
    return TRUE;
}
#else
static volatile sig_atomic_t interrupted;
static void interrupt(int signal_number)
{
    interrupted = signal_number;
}
#endif

static int serve(void)
{
    while (!stopping) {
        if (take(&wake, 250) < 0) return failure("Ошибка семафора");
#ifdef _WIN32
        stopping = WaitForSingleObject(stop_event, 0) == WAIT_OBJECT_0;
#else
        stopping = interrupted;
#endif
        if (!access_bus(1)) return failure("Не удалось заблокировать память");
        if (stopping) bus->server = 0;
        for (int index = 0; index < USERS; ++index) {
            Slot *slot = bus->slots + index;
            if (!slot->pid) continue;
            if (!alive(slot->pid)) {
                leave(index);
                slot->pid = 0;
                slot->state = EMPTY;
            } else if (slot->state == REQUEST) {
                slot->input[sizeof slot->input - 1] = 0;
                command(index, slot->input, slot->output);
                slot->state = ANSWER;
                if (!post(replies + index)) {
                    access_bus(0);
                    return failure("Ошибка отправки ответа");
                }
            }
        }
        if (!access_bus(0)) return failure("Не удалось снять блокировку");
    }
    return 0;
}

int main(int argc, char **argv)
{
    demo = argc == 2 && same(argv[1], "--demo");
    if (argc != 1 && !demo) {
        message(2, "Запуск: server [--demo]\n");
        return 1;
    }
    int id = process_id();
#ifdef _WIN32
    seed = GetTickCount() ^ (uint32_t)id;
    stop_event = CreateEventA(NULL, TRUE, FALSE, NULL);
    if (!stop_event || !SetConsoleCtrlHandler(interrupt, TRUE))
        return failure("Ошибка обработчика остановки");
#else
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now)) return failure("Ошибка таймера");
    seed = (uint32_t)now.tv_nsec ^ (uint32_t)id;
    struct sigaction action = {.sa_handler = interrupt};
    if (sigaction(SIGINT, &action, NULL) || sigaction(SIGTERM, &action, NULL))
        return failure("Ошибка обработчика остановки");
#endif
    if (!setup(id, 1)) return cleanup(failure("Ошибка создания сервера"));
    bus->server = id;
    message(1, "Сервер готов. ID: ");
    number(1, id);
    message(1, "\nДля остановки нажать Ctrl+C.\n");
    int status = serve();
#ifdef _WIN32
    SetConsoleCtrlHandler(interrupt, FALSE);
    CloseHandle(stop_event);
#endif
    return cleanup(status);
}
