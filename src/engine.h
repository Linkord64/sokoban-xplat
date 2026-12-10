/* Интерфейс ядра: экранный буфер 80x25, логические клавиши, запуск Lua. */
#ifndef ENGINE_H
#define ENGINE_H

#include <stddef.h>
#include <stdint.h>

#define SCREEN_W 80
#define SCREEN_H 25
#define KEY_QUEUE_SIZE 8
#define TICK_MS 50U /* 20 тактов в секунду */
#define EVAL_ERROR (-2147483647L)

/* 16 цветов CGA/EGA: байт атрибута = (фон << 4) | цвет_символа. */
enum {
    C_BLACK, C_BLUE, C_GREEN, C_CYAN, C_RED, C_MAGENTA, C_BROWN, C_LGRAY,
    C_DGRAY, C_LBLUE, C_LGREEN, C_LCYAN, C_LRED, C_LMAGENTA, C_YELLOW, C_WHITE
};

/* Логические клавиши, единые для всех платформ. */
enum {
    KEY_NONE = 0,
    KEY_UP,
    KEY_DOWN,
    KEY_LEFT,
    KEY_RIGHT,
    KEY_ENTER,
    KEY_UNDO,
    KEY_RESTART,
    KEY_NEXT,
    KEY_PREV,
    KEY_HELP,
    KEY_QUIT,
    KEY_COUNT
};

/* Экранный буфер: ASCII-символ и цветовой атрибут каждой клетки. */
typedef struct {
    uint8_t ch[SCREEN_H][SCREEN_W];
    uint8_t attr[SCREEN_H][SCREEN_W];
} Screen;

typedef struct Engine Engine;

/* Создать ядро, выполнить скрипт и вызвать init(). NULL при ошибке. */
Engine *engine_new(const char *code, size_t len, const char *name,
                   uint32_t seed, char *err, size_t errsize);
void engine_free(Engine *e);

/* Положить логическую клавишу в кольцевую очередь. */
void engine_push_key(Engine *e, int key);

/* Выполнить один такт: update(key) и draw(). 1 — успех, 0 — ошибка Lua. */
int engine_tick(Engine *e);

/* Запросил ли скрипт завершение программы через quit(). */
int engine_quit_requested(const Engine *e);

/* Получить указатель на текущий экранный буфер. */
const Screen *engine_screen(const Engine *e);

/* Текст последней ошибки Lua (пустая строка, если ошибок не было). */
const char *engine_error(const Engine *e);

/* Вспомогательные функции для автотестов. */
int engine_run(Engine *e, const char *code, size_t len, const char *name);
long engine_eval_int(Engine *e, const char *expr);

/* 32-битная контрольная сумма экрана FNV-1a (не зависит от архитектуры). */
uint32_t screen_hash(const Screen *s);

/* Низкоуровневые операции с экранным буфером. */
void screen_clear(Screen *s, int attr);
void screen_text(Screen *s, int x, int y, const char *str, int attr);
void screen_fill(Screen *s, int x, int y, int w, int h, int ch, int attr);

#endif
