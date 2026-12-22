#include "io.h"
#include "contracts.h"
#include "numbers.h"

#ifdef DYNAMIC
#ifdef _WIN32
typedef HMODULE Library;
#define LOAD(path) LoadLibraryA(path)
#define SYMBOL(handle, name) GetProcAddress(handle, name)
#define UNLOAD(handle) FreeLibrary(handle)
static const char *paths[] = {".\\first.dll", ".\\second.dll"};
#else
#include <dlfcn.h>
typedef void *Library;
#define LOAD(path) dlopen(path, RTLD_NOW | RTLD_LOCAL)
#define SYMBOL(handle, name) dlsym(handle, name)
#define UNLOAD(handle) (dlclose(handle) == 0)
static const char *paths[] = {"./libfirst.so", "./libsecond.so"};
#endif

static Library library;
static int current;
static float (*integrate)(float, float, float);
static float (*approximate)(int);

static int load_library(int index)
{
    Library next = LOAD(paths[index]);
    if (!next) {
        message(2, "Не удалось загрузить библиотеку ");
        message(2, paths[index]);
        message(2, "\n");
        return 0;
    }
    float (*area)(float, float, float) = (void *)SYMBOL(next, "sin_integral");
    float (*series)(int) = (void *)SYMBOL(next, "pi");
    if (!area || !series) {
        message(2, "В библиотеке отсутствует нужная функция.\n");
        (void)UNLOAD(next);
        return 0;
    }
    if (library && !UNLOAD(library)) {
        message(2, "Не удалось выгрузить библиотеку.\n");
        (void)UNLOAD(next);
        return 0;
    }
    library = next;
    current = index;
    integrate = area;
    approximate = series;
    return 1;
}
#else
#define integrate sin_integral
#define approximate pi
#endif

static int command(char *line)
{
    char *args[4];
    int count = split(line, args, 4);
    if (!count) return 0;
#ifdef DYNAMIC
    if (count == 1 && same(args[0], "0")) {
        if (!load_library(1 - current)) return 1;
        message(1, current ? "Библиотека 2\n" : "Библиотека 1\n");
        return 0;
    }
#endif
    float result;
    if (count == 4 && same(args[0], "1")) {
        float first, last, step;
        if (parse_number(args[1], &first) || parse_number(args[2], &last) ||
            parse_number(args[3], &step) || step <= 0 || first > last ||
            first < -1000000 || last > 1000000 ||
            ((double)last - first) / step > 10000000) {
            message(2, "Проверить границы, шаг и число интервалов.\n");
            return 1;
        }
        result = integrate(first, last, step);
    } else if (count == 2 && same(args[0], "2")) {
        int terms;
        if (!integer(args[1], &terms) || terms < 1 || terms > 10000000) {
            message(2, "Число членов должно быть от 1 до 10000000.\n");
            return 1;
        }
        result = approximate(terms);
    } else {
        message(2, "Неизвестная команда или неверное число аргументов.\n");
        return 1;
    }
    char text[32];
    size_t size = format_number(result, text);
    if (!put_bytes(1, text, size)) return failure("Ошибка вывода");
    return 0;
}

int main(void)
{
#ifdef DYNAMIC
    if (!load_library(0)) return 1;
#endif
    char line[1024];
    int status = 0, read_status;
    while ((read_status = read_line(line, sizeof line)) != 0) {
        if (read_status == -1) {
            status = failure("Ошибка чтения");
            break;
        }
        if (read_status == -2) {
            message(2, "Некорректная или слишком длинная строка.\n");
            status = 1;
        } else if (command(line)) status = 1;
    }
#ifdef DYNAMIC
    if (!UNLOAD(library)) {
        message(2, "Не удалось выгрузить библиотеку.\n");
        status = 1;
    }
#endif
    return status;
}
