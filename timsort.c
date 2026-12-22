#include "io.h"
#ifndef _WIN32
#include <pthread.h>
#endif

enum { MAX_THREADS = 1024, MAX_SIZE = 16777216 };
typedef struct { int start, length; } Run;
static int *values, *scratch;

static int min_run(int size)
{
    int remainder = 0;
    while (size >= 64) {
        remainder |= size & 1;
        size >>= 1;
    }
    return size + remainder;
}

static int extend_run(int first, int end, int minimum)
{
    int stop = first + 1;
    if (stop == end) return stop;
    int descending = values[first] > values[stop];
    while (stop < end && (values[stop - 1] > values[stop]) == descending)
        ++stop;
    if (descending) {
        for (int low = first, high = stop - 1; low < high; ++low, --high) {
            int temp = values[low];
            values[low] = values[high];
            values[high] = temp;
        }
    }
    while (stop < end && stop - first < minimum) {
        int key = values[stop], low = first, high = stop;
        while (low < high) {
            int mid = (low + high) / 2;
            if (values[mid] <= key) low = mid + 1;
            else high = mid;
        }
        for (int pos = stop; pos > low; --pos) values[pos] = values[pos - 1];
        values[low] = key;
        ++stop;
    }
    return stop;
}

static int gallop(const int *array, int start, int end, int key, int equal)
{
    int step = 1, low = start;
    while (start + step < end) {
        int value = array[start + step];
        if (value > key || (!equal && value == key)) break;
        low = start + step + 1;
        step *= 2;
    }
    int high = start + step < end ? start + step + 1 : end;
    while (low < high) {
        int mid = (low + high) / 2;
        if (array[mid] < key || (equal && array[mid] == key)) low = mid + 1;
        else high = mid;
    }
    return low;
}

static void merge(int first, int mid, int end)
{
    if (mid == end || values[mid - 1] <= values[mid]) return;
    for (int pos = first; pos < mid; ++pos) scratch[pos] = values[pos];
    int left = first, right = mid, out = first, wins = 0;
    while (left < mid && right < end) {
        if (scratch[left] <= values[right]) {
            values[out++] = scratch[left++];
            wins = wins > 0 ? wins + 1 : 1;
            if (wins == 7) {
                int stop = gallop(scratch, left, mid, values[right], 1);
                while (left < stop) values[out++] = scratch[left++];
                wins = 0;
            }
        } else {
            values[out++] = values[right++];
            wins = wins < 0 ? wins - 1 : -1;
            if (wins == -7) {
                int stop = gallop(values, right, end, scratch[left], 0);
                while (right < stop) values[out++] = values[right++];
                wins = 0;
            }
        }
    }
    while (left < mid) values[out++] = scratch[left++];
}

static void timsort(int first, int end)
{
    Run stack[64];
    int count = 0, minimum = min_run(end - first);
    while (first < end) {
        int stop = extend_run(first, end, minimum);
        stack[count++] = (Run){first, stop - first};
        first = stop;
        while (count > 1) {
            int pos = count - 2;
            int top = stack[pos + 1].length;
            int next = stack[pos].length;
            int unbalanced = pos > 0 && stack[pos - 1].length <= next + top;
            if (pos > 1 && stack[pos - 2].length <= stack[pos - 1].length + next)
                unbalanced = 1;
            if (first < end && !unbalanced && next > top) break;
            if (pos > 0 && stack[pos - 1].length < top) --pos;
            Run right = stack[pos + 1];
            merge(stack[pos].start, right.start, right.start + right.length);
            stack[pos].length += right.length;
            if (pos + 2 < count) stack[pos + 1] = stack[pos + 2];
            --count;
        }
    }
}

typedef struct { int first, mid, end; } Job;
static Job jobs[MAX_THREADS];
#ifdef _WIN32
static HANDLE threads[MAX_THREADS];
static DWORD WINAPI worker(void *arg)
#else
static pthread_t threads[MAX_THREADS];
static void *worker(void *arg)
#endif
{
    Job *job = arg;
    if (job->mid < 0) timsort(job->first, job->end);
    else merge(job->first, job->mid, job->end);
    return 0;
}

static int phase(int count)
{
    int created = 0, failed = 0;
    for (int index = 1; index < count; ++index) {
#ifdef _WIN32
        threads[index] = CreateThread(NULL, 0, worker, jobs + index, 0, NULL);
        if (!threads[index]) {
            failed = failure("Ошибка CreateThread");
            break;
        }
#else
        int code = pthread_create(threads + index, NULL, worker, jobs + index);
        if (code) {
            errno = code;
            failed = failure("Ошибка pthread_create");
            break;
        }
#endif
        ++created;
    }
    if (!failed) worker(jobs);
    for (int index = 1; index <= created; ++index) {
#ifdef _WIN32
        if (WaitForSingleObject(threads[index], INFINITE) != WAIT_OBJECT_0)
            ExitProcess(failure("Ошибка ожидания потока"));
        if (!CloseHandle(threads[index])) failed = failure("Ошибка CloseHandle");
#else
        int code = pthread_join(threads[index], NULL);
        if (code) {
            errno = code;
            _exit(failure("Ошибка pthread_join"));
        }
#endif
    }
    return failed;
}

static int parallel(int size, int count)
{
    int boundaries[MAX_THREADS + 1];
    for (int index = 0; index <= count; ++index)
        boundaries[index] = (int)((int64_t)size * index / count);
    for (int index = 0; index < count; ++index)
        jobs[index] = (Job){boundaries[index], -1, boundaries[index + 1]};
    if (phase(count)) return 1;
    for (int step = 1; step < count; step *= 2) {
        int pairs = 0;
        for (int index = 0; index + step < count; index += 2 * step) {
            int stop = index + 2 * step;
            jobs[pairs++] = (Job){boundaries[index], boundaries[index + step],
                                  boundaries[stop < count ? stop : count]};
        }
        if (phase(pairs)) return 1;
    }
    return 0;
}

static int64_t micros(void)
{
#ifdef _WIN32
    LARGE_INTEGER ticks, rate;
    if (!QueryPerformanceFrequency(&rate) || !QueryPerformanceCounter(&ticks))
        ExitProcess(failure("Ошибка таймера"));
    return ticks.QuadPart / rate.QuadPart * 1000000 +
           ticks.QuadPart % rate.QuadPart * 1000000 / rate.QuadPart;
#else
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now))
        _exit(failure("Ошибка clock_gettime"));
    return now.tv_sec * 1000000LL + now.tv_nsec / 1000;
#endif
}

static int input(int *array, int size)
{
    for (int index = 0; index < size; ++index) {
        char word[16];
        int length = 0, byte;
        do {
            byte = next_byte();
        } while (byte >= 0 && byte <= ' ');
        while (byte > ' ') {
            if (length == 15) return 0;
            word[length++] = (char)byte;
            byte = next_byte();
        }
        word[length] = 0;
        if (byte == -2 || !integer(word, array + index)) return 0;
    }
    return 1;
}

int main(int argc, char **argv)
{
    int size, count;
    int generated = argc == 6 && same(argv[5], "--generate");
    if ((argc != 5 && !generated) || !same(argv[1], "-n") ||
        !same(argv[3], "-t") || !integer(argv[2], &size) ||
        !integer(argv[4], &count) || size < 1 || size > MAX_SIZE ||
        count < 1 || count > MAX_THREADS || count > size) {
        message(2, "Запуск: timsort -n размер -t потоки [--generate]\n");
        return 1;
    }
    size_t bytes = 3 * sizeof(int) * size;
#ifdef _WIN32
    int *original = VirtualAlloc(NULL, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!original) return failure("Ошибка VirtualAlloc");
#else
    int *original = mmap(NULL, bytes, PROT_READ | PROT_WRITE,
                         MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (original == MAP_FAILED) return failure("Ошибка mmap");
#endif
    values = original + size;
    scratch = values + size;
    if (generated) {
        uint32_t seed = 42;
        for (int index = 0; index < size; ++index) {
            seed ^= seed << 13;
            seed ^= seed >> 17;
            seed ^= seed << 5;
            original[index] = (int)(seed % 2000001) - 1000000;
        }
    } else if (!input(original, size)) {
        message(2, "Ошибка ввода массива\n");
        return 1;
    }
    for (int index = 0; index < size; ++index) {
        values[index] = original[index];
        scratch[index] = 0;
    }
    int64_t start = micros();
    timsort(0, size);
    int64_t serial = micros() - start;
    for (int index = 0; index < size; ++index) {
        int temp = original[index];
        original[index] = values[index];
        values[index] = temp;
    }
    start = micros();
    if (parallel(size, count)) return 1;
    int64_t threaded = micros() - start;
    for (int index = 0; index < size; ++index) {
        if (values[index] != original[index] ||
            (index && values[index - 1] > values[index])) {
            message(2, "Ошибка проверки сортировки\n");
            return 1;
        }
        if (!generated) {
            number(1, values[index]);
            message(1, index + 1 == size ? "\n" : " ");
        }
    }
    message(1, "Последовательно (мкс): ");
    number(1, serial);
    message(1, "\nПараллельно (мкс): ");
    number(1, threaded);
    message(1, "\n");
#ifdef _WIN32
    if (!VirtualFree(original, 0, MEM_RELEASE)) return failure("Ошибка VirtualFree");
#else
    if (munmap(original, bytes)) return failure("Ошибка munmap");
#endif
    return 0;
}
