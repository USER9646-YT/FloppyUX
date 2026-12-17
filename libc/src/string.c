#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <errno.h>

void *memcpy(void *dst, const void *src, size_t n) {
    unsigned char *d = dst;
    const unsigned char *s = src;
    while (n--) *d++ = *s++;
    return dst;
}

void *memmove(void *dst, const void *src, size_t n) {
    unsigned char *d = dst;
    const unsigned char *s = src;
    if (d < s) {
        while (n--) *d++ = *s++;
    } else {
        d += n;
        s += n;
        while (n--) *--d = *--s;
    }
    return dst;
}

void *memset(void *dst, int c, size_t n) {
    unsigned char *d = dst;
    while (n--) *d++ = (unsigned char)c;
    return dst;
}

int memcmp(const void *a, const void *b, size_t n) {
    const unsigned char *x = a, *y = b;
    while (n--) {
        if (*x != *y) return *x - *y;
        x++; y++;
    }
    return 0;
}

void *memchr(const void *s, int c, size_t n) {
    const unsigned char *p = s;
    while (n--) {
        if (*p == (unsigned char)c) return (void *)p;
        p++;
    }
    return NULL;
}

size_t strlen(const char *s) {
    size_t n = 0;
    while (s[n]) n++;
    return n;
}

size_t strnlen(const char *s, size_t max) {
    size_t n = 0;
    while (n < max && s[n]) n++;
    return n;
}

int strcmp(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return (unsigned char)*a - (unsigned char)*b;
}

int strncmp(const char *a, const char *b, size_t n) {
    while (n && *a && *a == *b) { a++; b++; n--; }
    return n ? (unsigned char)*a - (unsigned char)*b : 0;
}

int strcasecmp(const char *a, const char *b) {
    while (*a && tolower((unsigned char)*a) == tolower((unsigned char)*b)) { a++; b++; }
    return tolower((unsigned char)*a) - tolower((unsigned char)*b);
}

int strncasecmp(const char *a, const char *b, size_t n) {
    while (n && *a && tolower((unsigned char)*a) == tolower((unsigned char)*b)) { a++; b++; n--; }
    return n ? tolower((unsigned char)*a) - tolower((unsigned char)*b) : 0;
}

char *strcpy(char *dst, const char *src) {
    char *d = dst;
    while ((*d++ = *src++)) ;
    return dst;
}

char *strncpy(char *dst, const char *src, size_t n) {
    size_t i = 0;
    for (; i < n && src[i]; i++) dst[i] = src[i];
    for (; i < n; i++) dst[i] = '\0';
    return dst;
}

char *strcat(char *dst, const char *src) {
    strcpy(dst + strlen(dst), src);
    return dst;
}

char *strncat(char *dst, const char *src, size_t n) {
    char *d = dst + strlen(dst);
    while (n-- && *src) *d++ = *src++;
    *d = '\0';
    return dst;
}

char *strchr(const char *s, int c) {
    for (;; s++) {
        if (*s == (char)c) return (char *)s;
        if (!*s) return NULL;
    }
}

char *strrchr(const char *s, int c) {
    const char *found = NULL;
    for (;; s++) {
        if (*s == (char)c) found = s;
        if (!*s) return (char *)found;
    }
}

char *strstr(const char *hay, const char *needle) {
    size_t n = strlen(needle);
    if (n == 0) return (char *)hay;
    for (; *hay; hay++)
        if (*hay == *needle && strncmp(hay, needle, n) == 0) return (char *)hay;
    return NULL;
}

size_t strspn(const char *s, const char *accept) {
    size_t n = 0;
    while (s[n] && strchr(accept, s[n])) n++;
    return n;
}

size_t strcspn(const char *s, const char *reject) {
    size_t n = 0;
    while (s[n] && !strchr(reject, s[n])) n++;
    return n;
}

char *strpbrk(const char *s, const char *accept) {
    s += strcspn(s, accept);
    return *s ? (char *)s : NULL;
}

char *strtok_r(char *s, const char *delim, char **save) {
    if (!s) s = *save;
    if (!s) return NULL;

    s += strspn(s, delim);
    if (!*s) { *save = NULL; return NULL; }

    char *tok = s;
    s += strcspn(s, delim);
    if (*s) { *s = '\0'; *save = s + 1; }
    else    { *save = NULL; }
    return tok;
}

char *strtok(char *s, const char *delim) {
    static char *save;
    return strtok_r(s, delim, &save);
}

char *strdup(const char *s) {
    size_t n = strlen(s) + 1;
    char *p = malloc(n);
    if (p) memcpy(p, s, n);
    return p;
}

char *strndup(const char *s, size_t max) {
    size_t n = strnlen(s, max);
    char *p = malloc(n + 1);
    if (p) { memcpy(p, s, n); p[n] = '\0'; }
    return p;
}

static const struct { int code; const char *msg; } errs[] = {
#ifdef EPERM
    { EPERM,        "Operation not permitted" },
#endif
#ifdef ENOENT
    { ENOENT,       "No such file or directory" },
#endif
#ifdef ESRCH
    { ESRCH,        "No such process" },
#endif
#ifdef EINTR
    { EINTR,        "Interrupted" },
#endif
#ifdef EIO
    { EIO,          "I/O error" },
#endif
#ifdef ENODEV
    { ENODEV,       "No such device" },
#endif
#ifdef E2BIG
    { E2BIG,        "Argument list too long" },
#endif
#ifdef ENOEXEC
    { ENOEXEC,      "Exec format error" },
#endif
#ifdef EBADF
    { EBADF,        "Bad file descriptor" },
#endif
#ifdef ECHILD
    { ECHILD,       "No child processes" },
#endif
#ifdef EAGAIN
    { EAGAIN,       "Try again" },
#endif
#ifdef ENOMEM
    { ENOMEM,       "Out of memory" },
#endif
#ifdef EACCES
    { EACCES,       "Permission denied" },
#endif
#ifdef EFAULT
    { EFAULT,       "Bad address" },
#endif
#ifdef EEXIST
    { EEXIST,       "File exists" },
#endif
#ifdef EXDEV
    { EXDEV,        "Cross-device link" },
#endif
#ifdef ENOTDIR
    { ENOTDIR,      "Not a directory" },
#endif
#ifdef EISDIR
    { EISDIR,       "Is a directory" },
#endif
#ifdef EINVAL
    { EINVAL,       "Invalid argument" },
#endif
#ifdef EMFILE
    { EMFILE,       "Too many open files" },
#endif
#ifdef EFBIG
    { EFBIG,        "File too large" },
#endif
#ifdef ENOSPC
    { ENOSPC,       "No space left on device" },
#endif
#ifdef EPIPE
    { EPIPE,        "Broken pipe" },
#endif
#ifdef ERANGE
    { ERANGE,       "Result too large" },
#endif
#ifdef ENAMETOOLONG
    { ENAMETOOLONG, "File name too long" },
#endif
#ifdef ENOSYS
    { ENOSYS,       "Function not implemented" },
#endif
#ifdef ENOTEMPTY
    { ENOTEMPTY,    "Directory not empty" },
#endif
    { 0, NULL }
};

char *strerror(int e) {
    for (int i = 0; errs[i].msg; i++)
        if (errs[i].code == e) return (char *)errs[i].msg;
    return e == 0 ? "Success" : "Unknown error";
}