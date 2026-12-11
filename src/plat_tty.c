
/* Платформенный слой для Linux/Unix: терминал (termios + ANSI-коды). */
#define _POSIX_C_SOURCE 200809L

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#include "platform.h"

static struct termios saved_term;
static int term_active = 0;

/* Перекодировка 8 базовых цветов CGA -> ANSI (синий и красный поменяны). */
static const int cga_to_ansi[8] = {0, 4, 2, 6, 1, 5, 3, 7};

static void restore_term(void) {
    static const char seq[] = "\033[?7h\033[0m\033[?25h\033[?1049l";
    if (!term_active) return;
    term_active = 0;
    if (write(STDOUT_FILENO, seq, sizeof(seq) - 1) < 0) {}
    tcsetattr(STDIN_FILENO, TCSANOW, &saved_term);
}

static void on_signal(int sig) {
    restore_term();
    _exit(128 + sig);
}

int plat_init(void) {
    struct termios raw;
    if (!isatty(STDIN_FILENO) || tcgetattr(STDIN_FILENO, &saved_term) != 0) {
        perror("plat_tty: tcgetattr");
        return -1;
    }
    raw = saved_term;
    raw.c_lflag &= (tcflag_t)~(ICANON | ECHO);
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;
    if (tcsetattr(STDIN_FILENO, TCSANOW, &raw) != 0) {
        perror("plat_tty: tcsetattr");
        return -1;
    }
    term_active = 1;
    atexit(restore_term);
    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);
    fputs("\033[?1049h\033[?25l\033[?7l\033[2J\033[H", stdout);
    fflush(stdout);
    return 0;
}

void plat_quit(void) {
    restore_term();
}

int plat_key(void) {
    unsigned char buf[8];
    ssize_t n = read(STDIN_FILENO, buf, sizeof(buf));
    if (n <= 0) return KEY_NONE;
    if (buf[0] == 27) {
        if (n >= 3 && buf[1] == '[') {
            switch (buf[2]) {
            case 'A': return KEY_UP;
            case 'B': return KEY_DOWN;
            case 'C': return KEY_RIGHT;
            case 'D': return KEY_LEFT;
            }
            return KEY_NONE;
        }
        return KEY_QUIT;
    }
    switch (buf[0]) {
    case 'w': case 'W': return KEY_UP;
    case 's': case 'S': return KEY_DOWN;
    case 'a': case 'A': return KEY_LEFT;
    case 'd': case 'D': return KEY_RIGHT;
    case '\n': case '\r': case ' ': return KEY_ENTER;
    case 'u': case 'U': case 'z': case 'Z': case 127: case 8: return KEY_UNDO;
    case 'r': case 'R': return KEY_RESTART;
    case 'n': case 'N': case '+': case '=': return KEY_NEXT;
    case 'p': case 'P': case '-': case '_': return KEY_PREV;
    case 'h': case 'H': case '?': return KEY_HELP;
    case 'q': case 'Q': return KEY_QUIT;
    }
    return KEY_NONE;
}

uint32_t plat_ticks(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)((uint64_t)ts.tv_sec * 1000ULL +
                      (uint64_t)(ts.tv_nsec / 1000000L));
}

void plat_sleep(int ms) {
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (long)(ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
}

void plat_present(const Screen *s) {
    static char out[SCREEN_W * SCREEN_H * 24];
    char *p = out;
    int x;
    int y;
    int last = -1;

    p += sprintf(p, "\033[H");
    for (y = 0; y < SCREEN_H; y++) {
        for (x = 0; x < SCREEN_W; x++) {
            int a = s->attr[y][x];
            if (a != last) {
                int fg = a & 15;
                int bg = (a >> 4) & 15;
                p += sprintf(p, "\033[0;%d;%dm",
                             (fg & 8 ? 90 : 30) + cga_to_ansi[fg & 7],
                             (bg & 8 ? 100 : 40) + cga_to_ansi[bg & 7]);
                last = a;
            }
            *p++ = (char)s->ch[y][x];
        }
        if (y < SCREEN_H - 1) {
            p += sprintf(p, "\033[0m\r\n");
            last = -1;
        }
    }
    fwrite(out, 1, (size_t)(p - out), stdout);
    fflush(stdout);
}
