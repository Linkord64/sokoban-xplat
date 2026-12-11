/* Платформенный слой для Windows (x86-64): консоль WinAPI. */
#include <stdio.h>
#include <windows.h>

#include "platform.h"

static HANDLE h_out;
static HANDLE h_in;
static DWORD saved_mode;
static CONSOLE_CURSOR_INFO saved_cursor;

int plat_init(void) {
    CONSOLE_CURSOR_INFO cursor;
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    COORD home = {0, 0};
    DWORD written;

    h_out = GetStdHandle(STD_OUTPUT_HANDLE);
    h_in = GetStdHandle(STD_INPUT_HANDLE);
    if (h_out == INVALID_HANDLE_VALUE || h_in == INVALID_HANDLE_VALUE) {
        fprintf(stderr, "plat_win: invalid console handle\n");
        return -1;
    }
    GetConsoleMode(h_in, &saved_mode);
    SetConsoleMode(h_in, ENABLE_EXTENDED_FLAGS);
    FlushConsoleInputBuffer(h_in);

    if (GetConsoleCursorInfo(h_out, &saved_cursor)) {
        cursor = saved_cursor;
        cursor.bVisible = FALSE;
        SetConsoleCursorInfo(h_out, &cursor);
    }
    if (GetConsoleScreenBufferInfo(h_out, &csbi)) {
        DWORD cells = (DWORD)csbi.dwSize.X * (DWORD)csbi.dwSize.Y;
        FillConsoleOutputAttribute(h_out, 7, cells, home, &written);
        FillConsoleOutputCharacterA(h_out, ' ', cells, home, &written);
        SetConsoleCursorPosition(h_out, home);
    }
    SetConsoleTitleA("Sokoban (1982)");
    return 0;
}

void plat_quit(void) {
    COORD home = {0, 0};
    DWORD written;
    FillConsoleOutputAttribute(h_out, 7, SCREEN_W * SCREEN_H, home, &written);
    FillConsoleOutputCharacterA(h_out, ' ', SCREEN_W * SCREEN_H, home, &written);
    SetConsoleCursorPosition(h_out, home);
    SetConsoleCursorInfo(h_out, &saved_cursor);
    SetConsoleMode(h_in, saved_mode);
}

int plat_key(void) {
    INPUT_RECORD rec;
    DWORD count = 0;

    while (GetNumberOfConsoleInputEvents(h_in, &count) && count > 0) {
        ReadConsoleInputA(h_in, &rec, 1, &count);
        if (rec.EventType != KEY_EVENT || !rec.Event.KeyEvent.bKeyDown) {
            continue;
        }
        switch (rec.Event.KeyEvent.wVirtualKeyCode) {
        case VK_UP: case 'W': return KEY_UP;
        case VK_DOWN: case 'S': return KEY_DOWN;
        case VK_LEFT: case 'A': return KEY_LEFT;
        case VK_RIGHT: case 'D': return KEY_RIGHT;
        case VK_RETURN: case VK_SPACE: return KEY_ENTER;
        case 'U': case 'Z': case VK_BACK: return KEY_UNDO;
        case 'R': return KEY_RESTART;
        case 'N': case VK_OEM_PLUS: case VK_ADD: return KEY_NEXT;
        case 'P': case VK_OEM_MINUS: case VK_SUBTRACT: return KEY_PREV;
        case 'H': return KEY_HELP;
        case VK_ESCAPE: case 'Q': return KEY_QUIT;
        }
    }
    return KEY_NONE;
}

uint32_t plat_ticks(void) {
    return (uint32_t)GetTickCount();
}

void plat_sleep(int ms) {
    Sleep((DWORD)ms);
}

void plat_present(const Screen *s) {
    static CHAR_INFO buf[SCREEN_H * SCREEN_W];
    COORD size = {SCREEN_W, SCREEN_H};
    COORD origin = {0, 0};
    SMALL_RECT rect = {0, 0, SCREEN_W - 1, SCREEN_H - 1};
    int x;
    int y;

    for (y = 0; y < SCREEN_H; y++) {
        for (x = 0; x < SCREEN_W; x++) {
            buf[y * SCREEN_W + x].Char.AsciiChar = (CHAR)s->ch[y][x];
            buf[y * SCREEN_W + x].Attributes = s->attr[y][x];
        }
    }
    WriteConsoleOutputA(h_out, buf, size, origin, &rect);
}
