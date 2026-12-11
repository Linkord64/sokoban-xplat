/* Платформенный слой для MS-DOS (i386, DJGPP): текстовый режим 80x25. */
#include <conio.h>
#include <dos.h>
#include <keys.h>
#include <pc.h>
#include <time.h>

#include "platform.h"

int plat_init(void) {
    textmode(C80);
    intensevideo();
    _setcursortype(_NOCURSOR);
    return 0;
}

void plat_quit(void) {
    blinkvideo();
    textattr(LIGHTGRAY);
    clrscr();
    _setcursortype(_NORMALCURSOR);
}

int plat_key(void) {
    if (!kbhit()) return KEY_NONE;
    switch (getkey()) {
    case K_Up: case 'w': case 'W': return KEY_UP;
    case K_Down: case 's': case 'S': return KEY_DOWN;
    case K_Left: case 'a': case 'A': return KEY_LEFT;
    case K_Right: case 'd': case 'D': return KEY_RIGHT;
    case K_Return: case ' ': return KEY_ENTER;
    case 'u': case 'U': case 'z': case 'Z': case K_BackSpace: return KEY_UNDO;
    case 'r': case 'R': return KEY_RESTART;
    case 'n': case 'N': case '+': case '=': return KEY_NEXT;
    case 'p': case 'P': case '-': case '_': return KEY_PREV;
    case 'h': case 'H': case '?': return KEY_HELP;
    case K_Escape: case 'q': case 'Q': return KEY_QUIT;
    }
    return KEY_NONE;
}

uint32_t plat_ticks(void) {
    return (uint32_t)(uclock() / (UCLOCKS_PER_SEC / 1000));
}

void plat_sleep(int ms) {
    delay((unsigned)ms);
}

void plat_present(const Screen *s) {
    static unsigned short cells[SCREEN_H * SCREEN_W];
    int x;
    int y;

    for (y = 0; y < SCREEN_H; y++) {
        for (x = 0; x < SCREEN_W; x++) {
            cells[y * SCREEN_W + x] =
                (unsigned short)(s->ch[y][x] | ((unsigned short)s->attr[y][x] << 8));
        }
    }
    ScreenUpdate(cells);
}
