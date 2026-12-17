#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>

#define F_READ   0x001
#define F_WRITE  0x002
#define F_EOF    0x004
#define F_ERR    0x008
#define F_LINE   0x010
#define F_UNBUF  0x020
#define F_OWNBUF 0x040
#define F_STATIC 0x080
#define F_INIT   0x100
#define F_APPEND 0x200

struct _FILE {
    int            fd;
    int            flags;
    unsigned char *buf;
    size_t         size;            // 1 = unbuffered (uses tiny)
    size_t         rpos, rlen;      // pending input: buf[rpos..rlen)
    size_t         wlen;            // pending output: buf[0..wlen)
    unsigned char  tiny[1];
    struct _FILE  *next;            // list of fopen()ed files
};

static FILE f_in  = { .fd = 0, .flags = F_READ  | F_STATIC };
static FILE f_out = { .fd = 1, .flags = F_WRITE | F_STATIC };
static FILE f_err = { .fd = 2, .flags = F_WRITE | F_STATIC | F_UNBUF };

FILE *stdin  = &f_in;
FILE *stdout = &f_out;
FILE *stderr = &f_err;

static FILE *all_files;

// ---------- buffer management ---------- //

static void setup(FILE *f) {
    if (f->buf) return;

    if (!(f->flags & F_INIT)) {
        f->flags |= F_INIT;
        if (!(f->flags & F_UNBUF) && isatty(f->fd)) f->flags |= F_LINE;
    }

    if (!(f->flags & F_UNBUF)) {
        f->buf = malloc(BUFSIZ);
        if (f->buf) {
            f->size = BUFSIZ;
            f->flags |= F_OWNBUF;
            return;
        }
    }
    f->buf  = f->tiny;
    f->size = 1;
}

static int flush_w(FILE *f) {
    size_t off = 0;
    while (off < f->wlen) {
        int n = write(f->fd, f->buf + off, f->wlen - off);
        if (n <= 0) {
            f->flags |= F_ERR;
            f->wlen = 0;
            return EOF;
        }
        off += (size_t)n;
    }
    f->wlen = 0;
    return 0;
}

// Switch a stream from reading to writing: give back unread input
static int to_write(FILE *f) {
    if (!(f->flags & F_WRITE)) {
        errno = EBADF;
        f->flags |= F_ERR;
        return EOF;
    }
    if (f->rlen > f->rpos)
        lseek(f->fd, -(int)(f->rlen - f->rpos), SEEK_CUR);
    f->rpos = f->rlen = 0;
    setup(f);
    return 0;
}

static int fill(FILE *f) {
    setup(f);
    if (f == &f_in) fflush(&f_out);         // show prompts before blocking on input

    int n = read(f->fd, f->buf, f->size);
    if (n < 0) { f->flags |= F_ERR; return EOF; }
    if (n == 0) { f->flags |= F_EOF; return EOF; }

    f->rpos = 0;
    f->rlen = (size_t)n;
    return 0;
}

// ---------- opening and closing ---------- //

static FILE *make_file(int fd, int flags) {
    FILE *f = calloc(1, sizeof(*f));
    if (!f) return NULL;
    f->fd    = fd;
    f->flags = flags;
    f->next  = all_files;
    all_files = f;
    return f;
}

FILE *fdopen(int fd, const char *mode) {
    int flags = 0;
    int plus = strchr(mode, '+') != NULL;

    switch (mode[0]) {
    case 'r': flags = plus ? F_READ | F_WRITE : F_READ; break;
    case 'w': flags = plus ? F_READ | F_WRITE : F_WRITE; break;
    case 'a': flags = (plus ? F_READ | F_WRITE : F_WRITE) | F_APPEND; break;
    default:  errno = EINVAL; return NULL;
    }
    return make_file(fd, flags);
}

FILE *fopen(const char *path, const char *mode) {
    int plus = strchr(mode, '+') != NULL;
    int oflags;

    switch (mode[0]) {
    case 'r': oflags = plus ? O_RDWR : O_RDONLY; break;
    case 'w': oflags = (plus ? O_RDWR : O_WRONLY) | O_CREAT | O_TRUNC; break;
    case 'a': oflags = (plus ? O_RDWR : O_WRONLY) | O_CREAT | O_APPEND; break;
    default:  errno = EINVAL; return NULL;
    }

    int fd = open(path, oflags);
    if (fd < 0) return NULL;
    if (mode[0] == 'a') lseek(fd, 0, SEEK_END);

    FILE *f = fdopen(fd, mode);
    if (!f) close(fd);
    return f;
}

int fflush(FILE *f) {
    if (!f) {
        int r = 0;
        if (fflush(&f_out)) r = EOF;
        if (fflush(&f_err)) r = EOF;
        for (FILE *p = all_files; p; p = p->next)
            if (fflush(p)) r = EOF;
        return r;
    }
    return f->wlen ? flush_w(f) : 0;
}

int fclose(FILE *f) {
    int r = fflush(f);
    if (close(f->fd) != 0) r = EOF;

    if (f->flags & F_STATIC) {                  // stdin/stdout/stderr stay allocated
        f->buf = NULL;
        f->size = f->rpos = f->rlen = f->wlen = 0;
        return r;
    }

    for (FILE **pp = &all_files; *pp; pp = &(*pp)->next) {
        if (*pp == f) {
            *pp = f->next;
            break;
        }
    }
    if (f->flags & F_OWNBUF) free(f->buf);
    free(f);
    return r;
}

int setvbuf(FILE *f, char *buf, int mode, size_t size) {
    (void)buf; (void)size;                      // always uses its own buffer
    if (f->wlen || f->rlen > f->rpos) return -1;

    f->flags &= ~(F_LINE | F_UNBUF);
    f->flags |= F_INIT;
    if (mode == _IONBF) f->flags |= F_UNBUF;
    else if (mode == _IOLBF) f->flags |= F_LINE;

    if (f->flags & F_OWNBUF) free(f->buf);
    f->flags &= ~F_OWNBUF;
    f->buf = NULL;
    f->size = 0;
    return 0;
}

// ---------- character and block I/O ---------- //

int fputc(int c, FILE *f) {
    unsigned char ch = (unsigned char)c;
    if (to_write(f)) return EOF;

    if (f->size < 2) {                          // unbuffered
        if (write(f->fd, &ch, 1) != 1) { f->flags |= F_ERR; return EOF; }
        return ch;
    }

    f->buf[f->wlen++] = ch;
    if (f->wlen == f->size || ((f->flags & F_LINE) && ch == '\n'))
        if (flush_w(f)) return EOF;
    return ch;
}

int fgetc(FILE *f) {
    if (!(f->flags & F_READ)) {
        errno = EBADF;
        f->flags |= F_ERR;
        return EOF;
    }
    if (f->wlen && flush_w(f)) return EOF;

    if (f->rpos == f->rlen && fill(f)) return EOF;
    return f->buf[f->rpos++];
}

int ungetc(int c, FILE *f) {
    if (c == EOF || !(f->flags & F_READ)) return EOF;
    setup(f);

    if (f->rpos == 0) {
        if (f->rlen != 0 || f->size < 2) return EOF;
        f->rpos = f->rlen = f->size;            // empty buffer: use the last slot
        f->rpos--;
        f->buf[f->rpos] = (unsigned char)c;
    } else {
        f->buf[--f->rpos] = (unsigned char)c;
    }
    f->flags &= ~F_EOF;
    return (unsigned char)c;
}

size_t fread(void *ptr, size_t size, size_t nmemb, FILE *f) {
    if (size == 0 || nmemb == 0) return 0;
    if (nmemb > 0xFFFFFFFFu / size) return 0;
    if (!(f->flags & F_READ)) { errno = EBADF; f->flags |= F_ERR; return 0; }
    if (f->wlen && flush_w(f)) return 0;

    size_t total = size * nmemb, got = 0;
    unsigned char *dst = ptr;

    while (got < total) {
        if (f->rpos == f->rlen) {
            if (total - got >= BUFSIZ && f != &f_in) {      // big request: skip the buffer
                int n = read(f->fd, dst + got, total - got);
                if (n < 0) { f->flags |= F_ERR; break; }
                if (n == 0) { f->flags |= F_EOF; break; }
                got += (size_t)n;
                continue;
            }
            if (fill(f)) break;
        }
        size_t chunk = f->rlen - f->rpos;
        if (chunk > total - got) chunk = total - got;
        memcpy(dst + got, f->buf + f->rpos, chunk);
        f->rpos += chunk;
        got += chunk;
    }
    return got / size;
}

size_t fwrite(const void *ptr, size_t size, size_t nmemb, FILE *f) {
    if (size == 0 || nmemb == 0) return 0;
    if (nmemb > 0xFFFFFFFFu / size) return 0;

    size_t total = size * nmemb;
    const unsigned char *src = ptr;

    if (to_write(f)) return 0;

    if (f->size < 2) {                          // unbuffered: one write for the whole block
        size_t off = 0;
        while (off < total) {
            int n = write(f->fd, src + off, total - off);
            if (n <= 0) { f->flags |= F_ERR; break; }
            off += (size_t)n;
        }
        return off / size;
    }

    for (size_t i = 0; i < total; i++)
        if (fputc(src[i], f) == EOF) return i / size;
    return nmemb;
}

char *fgets(char *s, int n, FILE *f) {
    if (n <= 0) return NULL;

    int i = 0;
    while (i < n - 1) {
        int c = fgetc(f);
        if (c == EOF) {
            if (i == 0 || (f->flags & F_ERR)) return NULL;
            break;
        }
        s[i++] = (char)c;
        if (c == '\n') break;
    }
    s[i] = '\0';
    return s;
}

int fputs(const char *s, FILE *f) {
    size_t n = strlen(s);
    return fwrite(s, 1, n, f) == n ? 0 : EOF;
}

int getchar(void)     { return fgetc(stdin); }
int putchar(int c)    { return fputc(c, stdout); }

int puts(const char *s) {
    if (fputs(s, stdout) == EOF) return EOF;
    return fputc('\n', stdout) == EOF ? EOF : 0;
}

// ---------- positioning and status ---------- //

int fseek(FILE *f, long off, int whence) {
    if (fflush(f)) return -1;
    if (whence == SEEK_CUR) off -= (long)(f->rlen - f->rpos);

    f->rpos = f->rlen = 0;
    f->flags &= ~F_EOF;
    return lseek(f->fd, (int)off, whence) < 0 ? -1 : 0;
}

long ftell(FILE *f) {
    int pos = lseek(f->fd, 0, SEEK_CUR);
    if (pos < 0) return -1;
    return (long)pos - (long)(f->rlen - f->rpos) + (long)f->wlen;
}

void rewind(FILE *f) {
    fseek(f, 0, SEEK_SET);
    f->flags &= ~F_ERR;
}

int  feof(FILE *f)     { return (f->flags & F_EOF) != 0; }
int  ferror(FILE *f)   { return (f->flags & F_ERR) != 0; }
void clearerr(FILE *f) { f->flags &= ~(F_EOF | F_ERR); }
int  fileno(FILE *f)   { return f->fd; }

// ---------- formatted output ---------- //

struct out { char *buf; size_t cap, len; };

static void put(struct out *o, char c) {
    if (o->len + 1 < o->cap) o->buf[o->len] = c;
    o->len++;
}

static void emit(struct out *o, char prefix, const char *body, size_t len,
                 int width, int left, int zero) {
    int total = (int)len + (prefix ? 1 : 0);
    int padn  = width > total ? width - total : 0;

    if (!left && zero) {
        if (prefix) put(o, prefix);
        while (padn-- > 0) put(o, '0');
    } else if (!left) {
        while (padn-- > 0) put(o, ' ');
        if (prefix) put(o, prefix);
    } else {
        if (prefix) put(o, prefix);
    }

    for (size_t i = 0; i < len; i++) put(o, body[i]);
    if (left) while (padn-- > 0) put(o, ' ');
}

// No floating point: %f/%e/%g are not supported (the kernel builds with -mno-80387)
int vsnprintf(char *buf, size_t cap, const char *fmt, va_list ap) {
    struct out o = { buf, cap, 0 };

    for (; *fmt; fmt++) {
        if (*fmt != '%') { put(&o, *fmt); continue; }
        fmt++;

        int left = 0, zero = 0, width = 0, prec = -1;
        for (;; fmt++) {
            if (*fmt == '-') left = 1;
            else if (*fmt == '0') zero = 1;
            else break;
        }
        if (*fmt == '*') {
            width = va_arg(ap, int);
            if (width < 0) { left = 1; width = -width; }
            fmt++;
        } else {
            while (*fmt >= '0' && *fmt <= '9') width = width * 10 + (*fmt++ - '0');
        }
        if (*fmt == '.') {
            fmt++;
            prec = 0;
            if (*fmt == '*') { prec = va_arg(ap, int); fmt++; }
            else while (*fmt >= '0' && *fmt <= '9') prec = prec * 10 + (*fmt++ - '0');
        }
        while (*fmt == 'l' || *fmt == 'h' || *fmt == 'z') fmt++;     // long == int on i386

        switch (*fmt) {
        case 'c': {
            char c = (char)va_arg(ap, int);
            emit(&o, 0, &c, 1, width, left, 0);
            break;
        }
        case 's': {
            const char *s = va_arg(ap, const char *);
            if (!s) s = "(null)";
            size_t n = 0;
            while (s[n] && (prec < 0 || (int)n < prec)) n++;
            emit(&o, 0, s, n, width, left, 0);
            break;
        }
        case 'd': case 'i': case 'u': case 'x': case 'X': case 'o': {
            unsigned v, base = 10;
            char prefix = 0;
            const char *digits = "0123456789abcdef";

            if (*fmt == 'd' || *fmt == 'i') {
                int x = va_arg(ap, int);
                v = x < 0 ? 0u - (unsigned)x : (unsigned)x;
                if (x < 0) prefix = '-';
            } else {
                v = va_arg(ap, unsigned);
                if (*fmt == 'x') base = 16;
                else if (*fmt == 'X') { base = 16; digits = "0123456789ABCDEF"; }
                else if (*fmt == 'o') base = 8;
            }

            char tmp[32], rev[32];
            int i = 0;
            if (v == 0) tmp[i++] = '0';
            while (v) { tmp[i++] = digits[v % base]; v /= base; }
            for (int k = 0; k < i; k++) rev[k] = tmp[i - 1 - k];

            emit(&o, prefix, rev, (size_t)i, width, left, zero && !left);
            break;
        }
        case 'p': {
            unsigned v = (unsigned)(size_t)va_arg(ap, void *);
            char s[10] = "0x";
            for (int k = 0; k < 8; k++)
                s[2 + k] = "0123456789abcdef"[(v >> (28 - 4 * k)) & 15];
            emit(&o, 0, s, 10, width, left, 0);
            break;
        }
        case '%':
            put(&o, '%');
            break;
        case '\0':
            goto done;
        default:
            put(&o, '%');
            put(&o, *fmt);
            break;
        }
    }
done:
    if (cap) buf[o.len < cap ? o.len : cap - 1] = '\0';
    return (int)o.len;
}

int vsprintf(char *buf, const char *fmt, va_list ap) {
    return vsnprintf(buf, (size_t)-1 >> 1, fmt, ap);
}

int snprintf(char *buf, size_t cap, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, cap, fmt, ap);
    va_end(ap);
    return n;
}

int sprintf(char *buf, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int n = vsprintf(buf, fmt, ap);
    va_end(ap);
    return n;
}

int vfprintf(FILE *f, const char *fmt, va_list ap) {
    char small[256];
    va_list ap2;
    va_copy(ap2, ap);

    int n = vsnprintf(small, sizeof(small), fmt, ap);
    int r;

    if (n < (int)sizeof(small)) {
        r = fwrite(small, 1, (size_t)n, f) == (size_t)n ? n : -1;
    } else {                                    // too long for the stack buffer
        char *big = malloc((size_t)n + 1);
        if (!big) {
            va_end(ap2);
            errno = ENOMEM;
            return -1;
        }
        vsnprintf(big, (size_t)n + 1, fmt, ap2);
        r = fwrite(big, 1, (size_t)n, f) == (size_t)n ? n : -1;
        free(big);
    }
    va_end(ap2);
    return r;
}

int vprintf(const char *fmt, va_list ap) {
    return vfprintf(stdout, fmt, ap);
}

int printf(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int n = vfprintf(stdout, fmt, ap);
    va_end(ap);
    return n;
}

int fprintf(FILE *f, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int n = vfprintf(f, fmt, ap);
    va_end(ap);
    return n;
}

void perror(const char *s) {
    if (s && *s) fprintf(stderr, "%s: ", s);
    fprintf(stderr, "%s\n", strerror(errno));
}

int remove(const char *path) {
    if (unlink(path) == 0) return 0;
    if (errno == EISDIR) return rmdir(path);
    return -1;
}