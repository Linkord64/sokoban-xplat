
/* Минимальный переносимый фреймворк автотестов на C99. */
#ifndef TEST_H
#define TEST_H

#include <stdio.h>
#include "engine.h"

extern int tests_failed;
extern int checks_total;

#define CHECK(cond)                                                          \
    do {                                                                     \
        checks_total++;                                                      \
        if (!(cond)) {                                                       \
            tests_failed++;                                                  \
            printf("    FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);       \
        }                                                                    \
    } while (0)

#define RUN(fn)                      \
    do {                             \
        printf("  %s\n", #fn);       \
        fn();                        \
    } while (0)

/* Создать ядро с игрой sokoban.lua и инвариантами invariants.lua. */
Engine *make_game(uint32_t seed);

/* Выполнить фрагмент Lua в текущем состоянии игры. */
void lua_exec(Engine *e, const char *code);

/* Вычислить целочисленное/логическое Lua-выражение. */
long val(Engine *e, const char *expr);

/* Подать клавишу key и выполнить n тактов ядра. */
void ticks(Engine *e, int key, int n);

void suite_core(void);
void suite_logic(void);
void suite_integration(void);
void suite_properties(int runs);

#endif
