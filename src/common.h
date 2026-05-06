#ifndef __COMMON__
#define __COMMON__

#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/time.h>
#include <sys/types.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#define COLOR_RESET     "\033[0m"
#define COLOR_WHITE     "\x1B[37m"
#define COLOR_RED       "\x1B[31m"
#define COLOR_GREEN     "\x1B[32m"
#define COLOR_YELLOW    "\x1B[33m"
#define COLOR_BLUE      "\x1B[34m"
#define COLOR_DARK_GRAY "\033[90m"
#define COLOR_CYAN      "\033[1;36m"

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

/**
 * Vetor 2D.
 */
typedef struct vec2_t {
    i64 x;
    i64 y;
} vec2_t;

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

static inline bool
has_enough_space(char* path, i64 file_size) {
    struct statvfs fs;

    if (statvfs(path, &fs) != 0) {
        perror("statvfs");
        return false;
    }

    u64 free_bytes = (u64) fs.f_bavail * fs.f_frsize;
    fprintf(stderr, "free_bytes: %lu, file_size: %ld\n", free_bytes, file_size);

    return free_bytes >= (u64) file_size;
}

static inline bool
can_write(char* path) {
    return access(path, W_OK) == 0;
}

static inline int64_t
get_file_size(char* file_path) {
    struct stat st;
    if (stat(file_path, &st) == -1) {
        log_panic("Erro ao obter o tamanho do arquivo: %s\n", file_path);
    }
    return st.st_size;
}

static inline void
print_usage(char* program) {
    fprintf(stderr,
            "USAGE:\n"
            "SERVER: ./%s <network_interface_name> [custom_map.csv]\n"
            "CLIENT: ./%s <network_interface_name>\n",
            program,
            program);
}

/* Funções para operações matemáticas com vetores */
static inline vec2_t
vec2_add(vec2_t lhs, vec2_t rhs) {
    return (vec2_t) {
            .x = lhs.x + rhs.x,
            .y = lhs.y + rhs.y,
    };
}

static inline vec2_t
vec2_sub(vec2_t lhs, vec2_t rhs) {
    return (vec2_t) {
            .x = lhs.x - rhs.x,
            .y = lhs.y - rhs.y,
    };
}

static inline bool
vec2_equal(vec2_t lhs, vec2_t rhs) {
    return lhs.x == rhs.x && lhs.y == rhs.y;
}

/**
 * O modo canônico armazena, num buffer, a entrada do usuário e a processa
 * somente após pressionar enter. Desativar esse modo permite que o terminal
 * processe instataneamente a entrada. Além disso, também desabilita o echo do
 * terminal.
 */

static struct termios old_terminal_config = {0};

static void
disable_canonical_terminal() {
    struct termios new_terminal_config = {0};
    tcgetattr(STDIN_FILENO, &old_terminal_config);
    new_terminal_config = old_terminal_config;
    new_terminal_config.c_lflag &= ~(ICANON | ECHO);
    tcsetattr(STDIN_FILENO, TCSANOW, &new_terminal_config);
}

static inline void
enable_canonical_terminal() {
    tcsetattr(STDIN_FILENO, TCSANOW, &old_terminal_config);
}

/************************************************************/

#endif // __COMMON__