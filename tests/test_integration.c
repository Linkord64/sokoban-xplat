/* Интеграционные тесты: полный игровой сценарий и эталонный хэш экрана. */
#include "test.h"

/* Эталонная контрольная сумма экрана (FNV-1a) после полного сценария.
 * Обязана совпадать на x86-64 (64-bit LE), MIPS (32-bit BE) и Windows. */
#define GOLDEN_HASH 0xC1B48496UL

static uint32_t run_full_scenario(Engine *e) {
    /* Сценарий: справка -> старт -> ошибочный ход и отмена -> решение ур. 1
     * -> переход на ур. 2 -> толкание первого ящика на цель (6,2). */
    static const int script[] = {
        KEY_HELP, KEY_ENTER, KEY_ENTER,
        KEY_DOWN, KEY_UNDO,
        KEY_UP, KEY_DOWN, KEY_LEFT, KEY_LEFT,
        KEY_RIGHT, KEY_RIGHT, KEY_RIGHT, KEY_RIGHT,
        KEY_ENTER,
        KEY_UP, KEY_RIGHT, KEY_RIGHT, KEY_RIGHT
    };
    size_t i;
    for (i = 0; i < sizeof(script) / sizeof(script[0]); i++) {
        ticks(e, script[i], 1);
    }
    return screen_hash(engine_screen(e));
}

static void test_full_playthrough_and_golden_hash(void) {
    Engine *e = make_game(2026U);
    uint32_t h = run_full_scenario(e);

    printf("    level=%ld moves=%ld pushes=%ld best1=%ld hash=0x%08lX\n",
           val(e, "G.level"), val(e, "G.moves"), val(e, "G.pushes"),
           val(e, "G.best[1]"), (unsigned long)h);

    CHECK(val(e, "G.level") == 2);
    CHECK(val(e, "G.state == 'play'") == 1);
    CHECK(val(e, "G.best[1]") == 8);
    CHECK(val(e, "G.moves") == 4);
    CHECK(val(e, "G.pushes") == 3);
    CHECK(val(e, "count_placed()") == 1);
    CHECK(val(e, "check_invariants()") == 1);
    CHECK((unsigned long)h == GOLDEN_HASH);
    engine_free(e);
}

static void test_determinism_across_runs(void) {
    Engine *a = make_game(42U);
    Engine *b = make_game(42U);
    uint32_t ha = run_full_scenario(a);
    uint32_t hb = run_full_scenario(b);
    CHECK(ha == hb);
    engine_free(a);
    engine_free(b);
}

void suite_integration(void) {
    RUN(test_full_playthrough_and_golden_hash);
    RUN(test_determinism_across_runs);
}
