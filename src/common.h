#ifndef __COMMON__
#define __COMMON__

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/time.h>
#include <sys/types.h>
#include <time.h>

#define COLOR_RESET "\033[0m"
#define COLOR_WHITE "\x1B[37m"
#define COLOR_RED   "\x1B[31m"
#define COLOR_GREEN "\x1B[32m"

typedef uint8_t  u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int8_t   i8;
typedef int16_t  i16;
typedef int32_t  i32;
typedef int64_t  i64;
typedef size_t   usize;
typedef ssize_t  isize;

typedef unsigned char uchar;

typedef u8 kermit_message_t[36];

typedef enum {
    LOG_DEBUG,
    LOG_PANIC,
} LogLevel;

#define log_panic(...) log_display(LOG_PANIC, __FILE__, __LINE__, __VA_ARGS__)

#ifdef DEBUG /* Use make debug para ativar essa flag.  */
/* Modo de uso igual do printf().  */
#define log_debug(...) log_display(LOG_DEBUG, __FILE__, __LINE__, __VA_ARGS__)
#else
#define log_debug(...)
#endif // DEBUG

static const char* colors[] = {COLOR_GREEN, COLOR_RED};
static const char* labels[] = {"DEBUG", "PANIC"};

static inline void
log_display(LogLevel level, const char* file, int line, const char* fmt, ...) {
    time_t now;
    time(&now);
    struct tm* tm_info = localtime(&now);
    char       time_str[20];
    strftime(time_str, sizeof(time_str), "%H:%M:%S", tm_info);

    printf("%s[%s]%s %s%-5s%s [%s:%d] ",
           COLOR_WHITE,
           time_str,
           COLOR_RESET,
           colors[level],
           labels[level],
           COLOR_RESET,
           file,
           line);

    va_list args;
    va_start(args, fmt);
    vprintf((const char*) fmt, args);
    va_end(args);
    printf("\n");
    fflush(stdout);

    if (level == LOG_PANIC) {
        exit(1);
    }
}

static inline time_t
timestamp() {
    struct timeval tp;
    gettimeofday(&tp, NULL);
    return tp.tv_sec * 1000 + tp.tv_usec / 1000;
}

#endif // __COMMON__