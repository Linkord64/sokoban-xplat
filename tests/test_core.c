/* Модульные тесты ядра (src/engine.c) отдельно от игровой логики. */
#include <string.h>

#include "test.h"

static Engine *make_script(const char *src, char *err, size_t errsize) {
    return engine_new(src, strlen(src), "test_script.lua", 1U, err, errsize);
}

static void test_screen_clear(void) {
    Screen s;
    screen_clear(&s, 0x2F);
    CHECK(s.ch[0][0] == ' ');
    CHECK(s.ch[SCREEN_H - 1][SCREEN_W - 1] == ' ');
    CHECK(s.attr[0][0] == 0x2F);
    CHECK(s.attr[12][40] == 0x2F);
}

static void test_text_clipping(void) {
    Screen s;
    screen_clear(&s, C_LGRAY);
    screen_text(&s, 78, 0, "abcd", 0x1E);
    CHECK(s.ch[0][78] == 'a' && s.ch[0][79] == 'b');
    CHECK(s.ch[1][0] == ' ');
    CHECK(s.attr[0][78] == 0x1E);

    screen_text(&s, -2, 3, "xyz", C_WHITE);
    CHECK(s.ch[3][0] == 'z' && s.ch[3][1] == ' ');

    screen_text(&s, 0, -1, "out", C_RED);
    screen_text(&s, 0, SCREEN_H, "out", C_RED);
    CHECK(s.ch[0][0] == ' ');
}

static void test_fill_clipping(void) {
    Screen s;
    screen_clear(&s, C_LGRAY);
    screen_fill(&s, -1, -1, 3, 3, '#', 0x4E);
    CHECK(s.ch[0][0] == '#' && s.ch[1][1] == '#');
    CHECK(s.ch[2][2] == ' ');
    CHECK(s.attr[0][0] == 0x4E);
}

static void test_screen_hash_sensitivity(void) {
    Screen a;
    Screen b;
    screen_clear(&a, C_LGRAY);
    screen_clear(&b, C_LGRAY);
    CHECK(screen_hash(&a) == screen_hash(&b));
    screen_text(&b, 10, 5, "X", C_YELLOW);
    CHECK(screen_hash(&a) != screen_hash(&b));
}

static void test_lua_drawing_api(void) {
    char err[256];
    Engine *e = make_script(
        "function init() end\n"
        "function update() end\n"
        "function draw()\n"
        "  cls(1)\n"
        "  fill(2, 2, 3, 2, 14, 4, '#')\n"
        "  text(10, 5, 'OK', 15, 2)\n"
        "end\n", err, sizeof(err));
    if (!e) { CHECK(0); return; }
    CHECK(engine_tick(e) == 1);
    CHECK(engine_screen(e)->attr[0][0] == ((1 << 4) | C_LGRAY));
    CHECK(engine_screen(e)->ch[2][2] == '#');
    CHECK(engine_screen(e)->attr[2][2] == ((4 << 4) | 14));
    CHECK(engine_screen(e)->ch[5][10] == 'O' && engine_screen(e)->ch[5][11] == 'K');
    CHECK(engine_screen(e)->attr[5][10] == ((2 << 4) | 15));
    engine_free(e);
}

static void test_key_queue_order_and_overflow(void) {
    char err[256];
    int i;
    Engine *e = make_script(
        "log = {}\n"
        "function init() end\n"
        "function update(k) if k then log[#log + 1] = k end end\n"
        "function draw() end\n", err, sizeof(err));
    if (!e) { CHECK(0); return; }

    /* Заталкиваем больше, чем размер очереди (KEY_QUEUE_SIZE = 8). */
    engine_push_key(e, KEY_UP);
    engine_push_key(e, KEY_UNDO);
    engine_push_key(e, KEY_RESTART);
    for (i = 0; i < 12; i++) engine_push_key(e, KEY_NEXT);

    for (i = 0; i < 10; i++) CHECK(engine_tick(e) == 1);
    CHECK(val(e, "#log") == KEY_QUEUE_SIZE);
    CHECK(val(e, "log[1] == 'up'"));
    CHECK(val(e, "log[2] == 'undo'"));
    CHECK(val(e, "log[3] == 'restart'"));
    CHECK(val(e, "log[8] == 'next'"));
    engine_free(e);
}

static void test_quit_request(void) {
    char err[256];
    Engine *e = make_script(
        "function init() end\n"
        "function update(k) if k == 'help' then quit() end end\n"
        "function draw() end\n", err, sizeof(err));
    if (!e) { CHECK(0); return; }
    CHECK(engine_quit_requested(e) == 0);
    ticks(e, KEY_UP, 1);
    CHECK(engine_quit_requested(e) == 0);
    ticks(e, KEY_HELP, 1);
    CHECK(engine_quit_requested(e) == 1);
    engine_free(e);
}

static void test_lua_syntax_error(void) {
    char err[256] = "";
    Engine *e = make_script("function init( broken", err, sizeof(err));
    CHECK(e == NULL);
    CHECK(strlen(err) > 0);
}

static void test_missing_callback_error(void) {
    char err[256] = "";
    Engine *e = make_script("function init() end\n", err, sizeof(err));
    if (!e) { CHECK(0); return; }
    CHECK(engine_tick(e) == 0);
    CHECK(strstr(engine_error(e), "update") != NULL);
    engine_free(e);
}

static void test_runtime_error_caught(void) {
    char err[256] = "";
    Engine *e = make_script(
        "function init() end\n"
        "function update() local x = nil; return x + 1 end\n"
        "function draw() end\n", err, sizeof(err));
    if (!e) { CHECK(0); return; }
    CHECK(engine_tick(e) == 0);
    CHECK(strlen(engine_error(e)) > 0);
    engine_free(e);
}

static void test_sandbox_disables_unsafe_libs(void) {
    char err[256] = "";
    Engine *e = make_script(
        "function init() end\n"
        "function update() end\n"
        "function draw() end\n", err, sizeof(err));
    if (!e) { CHECK(0); return; }
    CHECK(val(e, "io == nil") == 1);
    CHECK(val(e, "os == nil") == 1);
    CHECK(val(e, "package == nil") == 1);
    CHECK(val(e, "debug == nil") == 1);
    CHECK(val(e, "math ~= nil and string ~= nil and table ~= nil") == 1);
    engine_free(e);
}

void suite_core(void) {
    RUN(test_screen_clear);
    RUN(test_text_clipping);
    RUN(test_fill_clipping);
    RUN(test_screen_hash_sensitivity);
    RUN(test_lua_drawing_api);
    RUN(test_key_queue_order_and_overflow);
    RUN(test_quit_request);
    RUN(test_lua_syntax_error);
    RUN(test_missing_callback_error);
    RUN(test_runtime_error_caught);
    RUN(test_sandbox_disables_unsafe_libs);
}
