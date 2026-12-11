/* Тестирование свойств (property-based testing) с shrinking контрпримера. */
#include <string.h>

#include "test.h"

#define STEPS 400

/* Собственный LCG-генератор: одинаковый на Linux, MIPS и Windows. */
static uint32_t rng_state;

static int next_rand(int n) {
    rng_state = rng_state * 1103515245U + 12345U;
    return (int)((rng_state >> 16) % (uint32_t)n);
}

static int ex_keys[STEPS];
static int ex_len;
static uint32_t ex_seed;

static const char *key_label(int k) {
    static const char *const labels[KEY_COUNT] = {
        "none", "up", "down", "left", "right", "enter",
        "undo", "restart", "next", "prev", "help", "quit"
    };
    return (k >= 0 && k < KEY_COUNT) ? labels[k] : "?";
}

/* Взвешенная генерация клавиш: больше движений, реже служебные. */
static int generate_key(void) {
    static const int dirs[4] = {KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT};
    int r = next_rand(100);
    if (r < 68) return dirs[next_rand(4)];
    if (r < 78) return KEY_UNDO;
    if (r < 85) return KEY_ENTER;
    if (r < 90) return KEY_NEXT;
    if (r < 94) return KEY_PREV;
    if (r < 97) return KEY_RESTART;
    return KEY_HELP;
}

static int replay(uint32_t seed, const int *keys, int n, const char *prop) {
    Engine *e = make_game(seed);
    int t;
    int failed_at = -1;

    for (t = 0; t < n; t++) {
        engine_push_key(e, keys[t]);
        engine_tick(e);
        if (val(e, prop) != 1) {
            failed_at = t;
            break;
        }
    }
    engine_free(e);
    return failed_at;
}

/* Уменьшение контрпримера (shrinking): удаляем лишние нажатия. */
static int shrink(uint32_t seed, int *keys, int total, const char *prop) {
    int i;
    int saved;
    int changed;
    int n = replay(seed, keys, total, prop) + 1;

    for (i = n; i < total; i++) keys[i] = KEY_NONE;
    do {
        changed = 0;
        for (i = n - 1; i >= 0; i--) {
            if (keys[i] == KEY_NONE) continue;
            saved = keys[i];
            keys[i] = KEY_NONE;
            if (replay(seed, keys, total, prop) < 0) {
                keys[i] = saved;
            } else {
                changed = 1;
            }
        }
    } while (changed);
    return replay(seed, keys, total, prop) + 1;
}

static void print_example(uint32_t seed, const int *keys, int n) {
    int t;
    printf("    counterexample: seed=%lu, ticks=%d, keys:", (unsigned long)seed, n);
    for (t = 0; t < n; t++) {
        if (keys[t] != KEY_NONE) printf(" %d:%s", t, key_label(keys[t]));
    }
    printf("\n");
}

static int check_property(const char *prop, int runs, int verbose) {
    static int keys[STEPS];
    int r;
    int t;
    int n;
    int presses;
    int failed;

    for (r = 0; r < runs; r++) {
        uint32_t seed = (uint32_t)r + 1U;
        Engine *e = make_game(seed);
        rng_state = seed * 2654435761U;

        for (failed = 0, t = 0; t < STEPS && !failed; t++) {
            keys[t] = (t == 0) ? KEY_ENTER : generate_key();
            engine_push_key(e, keys[t]);
            engine_tick(e);
            failed = (val(e, prop) != 1);
        }
        engine_free(e);
        if (!failed) continue;

        for (; t < STEPS; t++) keys[t] = KEY_NONE;
        n = shrink(seed, keys, STEPS, prop);
        if (verbose) print_example(seed, keys, n);
        memcpy(ex_keys, keys, sizeof(keys[0]) * (size_t)n);
        ex_len = n;
        ex_seed = seed;
        for (presses = 0, t = 0; t < n; t++) {
            if (keys[t] != KEY_NONE) presses++;
        }
        return presses;
    }
    return -1;
}

static void test_invariants_hold(int runs) {
    int found = check_property("check_invariants()", runs, 1);
    if (found >= 0) {
        Engine *e = make_game(ex_seed);
        int t;
        for (t = 0; t < ex_len; t++) {
            ticks(e, ex_keys[t], 1);
            val(e, "check_invariants()");
        }
        lua_exec(e, "print('    violated: ' .. tostring(INV_ERR))");
        engine_free(e);
    }
    printf("    %d runs x %d ticks = %ld invariant checks\n",
           runs, STEPS, (long)runs * STEPS);
    CHECK(found < 0);
}

/* Свойство обратимости: любой ход + undo возвращает идентичный экран. */
static void test_undo_roundtrip_property(int runs) {
    static const int dirs[4] = {KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT};
    int r;
    int t;
    int roundtrips = 0;
    int ok = 1;

    for (r = 0; r < runs && ok; r++) {
        Engine *e = make_game((uint32_t)r + 100U);
        rng_state = ((uint32_t)r + 100U) * 2654435761U;
        ticks(e, KEY_ENTER, 1);
        if (r % 5 != 0) {
            int k;
            for (k = 0; k < r % 5; k++) ticks(e, KEY_NEXT, 1);
        }

        for (t = 0; t < 60 && ok; t++) {
            int dir = dirs[next_rand(4)];
            uint32_t before = screen_hash(engine_screen(e));
            long moves_before = val(e, "G.moves");

            ticks(e, dir, 1);
            if (val(e, "G.state == 'play'") == 1 && val(e, "G.moves") == moves_before + 1) {
                ticks(e, KEY_UNDO, 1);
                roundtrips++;
                if (screen_hash(engine_screen(e)) != before) {
                    printf("    undo mismatch at run=%d step=%d\n", r, t);
                    ok = 0;
                } else {
                    ticks(e, dir, 1); /* продвигаем состояние дальше */
                }
            }
        }
        engine_free(e);
    }
    printf("    verified %d move+undo exact screen roundtrips\n", roundtrips);
    CHECK(ok == 1 && roundtrips > 0);
}

/* Проверка самого shrinking на заведомо ложном свойстве (G.moves < 3). */
static void test_shrinking_finds_minimal_example(void) {
    int presses = check_property("G.moves < 3", 50, 1);
    CHECK(presses >= 4 && presses <= 6);
}

void suite_properties(int runs) {
    printf("  test_invariants_hold\n");
    test_invariants_hold(runs);
    printf("  test_undo_roundtrip_property\n");
    test_undo_roundtrip_property(runs);
    RUN(test_shrinking_finds_minimal_example);
}
