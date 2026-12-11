/* Общий главный цикл игры для всех платформ (Linux, Windows, DOS, Web). */
#include <stdio.h>
#include <stdlib.h>

#include "engine.h"
#include "platform.h"
#include "game_lua.h" /* генерируется bin2c из game/sokoban.lua */

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

#define CATCHUP_LIMIT_MS 1000U
#define LOOP_SLEEP_MS 5
#define INIT_ERR_SIZE 512

static Engine *game;
static uint32_t next_tick;

#ifndef __EMSCRIPTEN__
static int running = 1;
#endif

static void stop_loop(void) {
#ifdef __EMSCRIPTEN__
    emscripten_cancel_main_loop();
#else
    running = 0;
#endif
}

static void fail(const char *msg) {
    plat_quit();
    fprintf(stderr, "Error: %s\n", msg);
    exit(1);
}

static void frame(void) {
    int key;
    uint32_t now;

    while ((key = plat_key()) != KEY_NONE) {
        if (key == KEY_QUIT) {
            stop_loop();
            return;
        }
        engine_push_key(game, key);
    }

    now = plat_ticks();
    if ((int32_t)(now - next_tick) > (int32_t)CATCHUP_LIMIT_MS)
        next_tick = now;

    while ((int32_t)(now - next_tick) >= 0) {
        if (!engine_tick(game)) fail(engine_error(game));
        if (engine_quit_requested(game)) {
            stop_loop();
            return;
        }
        next_tick += TICK_MS;
    }

    plat_present(engine_screen(game));
}

int main(void) {
    char err[INIT_ERR_SIZE];

    if (plat_init() != 0) {
        fprintf(stderr, "Error: platform init failed\n");
        return 1;
    }

    game = engine_new((const char *)game_lua, sizeof(game_lua), "sokoban.lua",
                      plat_ticks(), err, sizeof(err));
    if (!game) fail(err);

    next_tick = plat_ticks();

#ifdef __EMSCRIPTEN__
    emscripten_set_main_loop(frame, 0, 1);
#else
    while (running) {
        frame();
        plat_sleep(LOOP_SLEEP_MS);
    }
#endif

    engine_free(game);
    plat_quit();
    return 0;
}
