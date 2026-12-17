#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <unistd.h>
#include <assert.h>

char **environ;

// ---------- exit and friends ---------- //

#define ATEXIT_MAX 32
static void (*exit_fns[ATEXIT_MAX])(void);
static int n_exit_fns;

int atexit(void (*fn)(void)) {
    if (n_exit_fns == ATEXIT_MAX) return -1;
    exit_fns[n_exit_fns++] = fn;
    return 0;
}

void exit(int code) {
    while (n_exit_fns > 0) exit_fns[--n_exit_fns]();
    fflush(NULL);
    _exit(code);
}

void abort(void) {
    fflush(NULL);
    kill(getpid(), SIGABRT);
    _exit(128 + SIGABRT);
}

void __assert_fail(const char *expr, const char *file, int line) {
    fprintf(stderr, "assertion failed: %s (%s:%d)\n", expr, file, line);
    abort();
}

char *getenv(const char *name) {
    if (!environ) return NULL;
    size_t n = strlen(name);
    for (char **e = environ; *e; e++)
        if (strncmp(*e, name, n) == 0 && (*e)[n] == '=') return *e + n + 1;
    return NULL;
}

// ---------- number parsing ---------- //

static unsigned long parse(const char *s, char **end, int base, int *neg, int *ovf) {
    const char *p = s;
    while (isspace((unsigned char)*p)) p++;

    *neg = 0;
    *ovf = 0;
    if (*p == '-') { *neg = 1; p++; }
    else if (*p == '+') p++;

    if ((base == 0 || base == 16) && p[0] == '0' && (p[1] == 'x' || p[1] == 'X') && isxdigit((unsigned char)p[2])) {
        p += 2;
        base = 16;
    } else if (base == 0) {
        base = (p[0] == '0') ? 8 : 10;
    }

    unsigned long v = 0;
    int any = 0;
    for (;; p++) {
        int d;
        char c = *p;
        if (c >= '0' && c <= '9')      d = c - '0';
        else if (c >= 'a' && c <= 'z') d = c - 'a' + 10;
        else if (c >= 'A' && c <= 'Z') d = c - 'A' + 10;
        else break;
        if (d >= base) break;

        any = 1;
        if (v > (0xFFFFFFFFul - (unsigned long)d) / (unsigned long)base) *ovf = 1;
        else v = v * (unsigned long)base + (unsigned long)d;
    }
    if (end) *end = (char *)(any ? p : s);
    return v;
}

long strtol(const char *s, char **end, int base) {
    int neg, ovf;
    unsigned long v = parse(s, end, base, &neg, &ovf);

    if (ovf || (!neg && v > (unsigned long)LONG_MAX) ||
        (neg && v > (unsigned long)LONG_MAX + 1ul)) {
        errno = ERANGE;
        return neg ? LONG_MIN : LONG_MAX;
    }
    return neg ? (long)(0ul - v) : (long)v;
}

unsigned long strtoul(const char *s, char **end, int base) {
    int neg, ovf;
    unsigned long v = parse(s, end, base, &neg, &ovf);

    if (ovf) {
        errno = ERANGE;
        return ULONG_MAX;
    }
    return neg ? 0ul - v : v;
}

int  atoi(const char *s) { return (int)strtol(s, NULL, 10); }
long atol(const char *s) { return strtol(s, NULL, 10); }
int  abs(int x)          { return x < 0 ? -x : x; }
long labs(long x)        { return x < 0 ? -x : x; }

// ---------- random numbers ---------- //

static unsigned rand_state = 1;

void srand(unsigned seed) { rand_state = seed; }

int rand(void) {
    rand_state = rand_state * 1103515245u + 12345u;
    return (int)((rand_state >> 16) & 0x7FFF);
}

// ---------- sorting and searching ---------- //

static void swap_bytes(char *a, char *b, size_t n) {
    while (n--) {
        char t = *a;
        *a++ = *b;
        *b++ = t;
    }
}

// Shell sort: no recursion, so it is safe on the small user stack
void qsort(void *base, size_t n, size_t size, int (*cmp)(const void *, const void *)) {
    char *b = base;
    for (size_t gap = n / 2; gap > 0; gap /= 2) {
        for (size_t i = gap; i < n; i++) {
            for (size_t j = i; j >= gap && cmp(b + (j - gap) * size, b + j * size) > 0; j -= gap)
                swap_bytes(b + (j - gap) * size, b + j * size, size);
        }
    }
}

void *bsearch(const void *key, const void *base, size_t n, size_t size,
              int (*cmp)(const void *, const void *)) {
    const char *b = base;
    size_t lo = 0, hi = n;

    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        int c = cmp(key, b + mid * size);
        if (c == 0) return (void *)(b + mid * size);
        if (c < 0) hi = mid;
        else       lo = mid + 1;
    }
    return NULL;
}