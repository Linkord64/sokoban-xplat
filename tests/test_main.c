/* Точка входа автотестов: модульные, интеграционные и тестирование свойств. */
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#endif

#include "test.h"
#include "game_lua.h"
#include "invariants_lua.h"

int tests_failed = 0;
int checks_total = 0;

Engine *make_game(uint32_t seed) {
    char err[512];
    Engine *e = engine_new((const char *)game_lua, sizeof(game_lua),
                           "sokoban.lua", seed, err, sizeof(err));
    if (!e) {
        printf("Failed to load game: %s\n", err);
        exit(1);
    }
    if (!engine_run(e, (const char *)invariants_lua,
                    sizeof(invariants_lua), "invariants.lua")) {
        printf("Failed to load invariants: %s\n", engine_error(e));
        exit(1);
    }
    return e;
}

void lua_exec(Engine *e, const char *code) {
    if (!engine_run(e, code, strlen(code), "test")) {
        printf("    Lua error: %s\n", engine_error(e));
        tests_failed++;
    }
}

long val(Engine *e, const char *expr) {
    return engine_eval_int(e, expr);
}

void ticks(Engine *e, int key, int n) {
    int i;
    engine_push_key(e, key);
    for (i = 0; i < n; i++) engine_tick(e);
}

static const char *byte_order(void) {
    uint32_t one = 1U;
    return *(const uint8_t *)&one ? "little-endian" : "big-endian";
}

int main(int argc, char **argv) {
    int runs = (argc > 1) ? atoi(argv[1]) : 200;
#ifdef _WIN32
    SetConsoleOutputCP(65001);
#endif

    printf("Platform: %d-bit pointers, %s\n",
           (int)(sizeof(void *) * 8), byte_order());

    printf("Core unit tests:\n");
    suite_core();
    printf("Game logic unit tests:\n");
    suite_logic();
    printf("Integration tests:\n");
    suite_integration();
    printf("Property-based tests:\n");
    suite_properties(runs);

    printf("\nChecks: %d, failures: %d -- %s\n",
           checks_total, tests_failed,
           tests_failed ? "FAILED" : "ALL TESTS PASSED");
    return tests_failed ? 1 : 0;
}
