/* Модульные тесты игровой логики Sokoban (game/sokoban.lua). */
#include "test.h"

static Engine *playing(void) {
    Engine *e = make_game(1U);
    ticks(e, KEY_ENTER, 1); /* выход из intro на уровень 1 */
    return e;
}

static void test_intro_and_help(void) {
    Engine *e = make_game(1U);
    CHECK(val(e, "G.state == 'intro'") == 1);
    ticks(e, KEY_HELP, 1);
    CHECK(val(e, "G.state == 'help'") == 1);
    ticks(e, KEY_ENTER, 1);
    CHECK(val(e, "G.state == 'intro'") == 1);
    ticks(e, KEY_ENTER, 1);
    CHECK(val(e, "G.state == 'play'") == 1);
    ticks(e, KEY_HELP, 1);
    CHECK(val(e, "G.state == 'help'") == 1);
    ticks(e, KEY_UP, 1);
    CHECK(val(e, "G.state == 'play'") == 1);
    engine_free(e);
}

static void test_all_levels_valid(void) {
    Engine *e = playing();
    long count = val(e, "#LEVELS");
    int i;
    CHECK(count == 5);
    for (i = 1; i <= count; i++) {
        char cmd[64];
        snprintf(cmd, sizeof(cmd), "load_level(%d); reset_invariants()", i);
        lua_exec(e, cmd);
        CHECK(val(e, "check_invariants()") == 1);
        CHECK(val(e, "G.goal_count >= 3") == 1);
    }
    engine_free(e);
}

static void test_move_and_wall_collision(void) {
    Engine *e = playing();
    long x0 = val(e, "G.px");
    long y0 = val(e, "G.py");

    /* На уровне 1 снизу от (4,3) пусто (4,4), ещё ниже стена (4,5). */
    ticks(e, KEY_DOWN, 1);
    CHECK(val(e, "G.px") == x0 && val(e, "G.py") == y0 + 1);
    CHECK(val(e, "G.moves") == 1 && val(e, "G.pushes") == 0);

    ticks(e, KEY_DOWN, 1); /* удар о стену */
    CHECK(val(e, "G.px") == x0 && val(e, "G.py") == y0 + 1);
    CHECK(val(e, "G.moves") == 1 && val(e, "G.pushes") == 0);
    engine_free(e);
}

static void test_push_box_and_wall_block(void) {
    Engine *e = playing();
    /* На уровне 1 сверху от игрока (4,3) ящик (4,2), за ним цель (4,1), затем стена (4,0). */
    ticks(e, KEY_UP, 1);
    CHECK(val(e, "G.px") == 4 && val(e, "G.py") == 2);
    CHECK(val(e, "G.boxes[cell_key(4, 1)] == true") == 1);
    CHECK(val(e, "G.moves") == 1 && val(e, "G.pushes") == 1);
    CHECK(val(e, "count_placed()") == 1);

    /* Второй раз вверх нельзя — ящик упёрся в стену (4,0). */
    ticks(e, KEY_UP, 1);
    CHECK(val(e, "G.px") == 4 && val(e, "G.py") == 2);
    CHECK(val(e, "G.moves") == 1 && val(e, "G.pushes") == 1);
    engine_free(e);
}

static void test_cannot_push_two_boxes(void) {
    Engine *e = playing();
    /* Уровень 3 (Pillars): у игрока (5,3) справа стоят два ящика подряд (7,3) и (8,3). */
    lua_exec(e, "load_level(3)");
    ticks(e, KEY_RIGHT, 1); /* шаг на (6,3) */
    CHECK(val(e, "G.px") == 6 && val(e, "G.py") == 3);
    ticks(e, KEY_RIGHT, 1); /* попытка толкнуть два ящика сразу */
    CHECK(val(e, "G.px") == 6 && val(e, "G.py") == 3);
    CHECK(val(e, "G.pushes") == 0);
    engine_free(e);
}

static void test_undo_move_and_push(void) {
    Engine *e = playing();
    uint32_t h0;
    engine_tick(e);
    h0 = screen_hash(engine_screen(e));

    /* Отмена на пустой истории ничего не ломает. */
    ticks(e, KEY_UNDO, 1);
    CHECK(val(e, "G.moves") == 0 && val(e, "G.pushes") == 0);

    /* Толкаем ящик вверх, делаем шаг вниз, затем дважды отменяем. */
    ticks(e, KEY_UP, 1);
    ticks(e, KEY_DOWN, 1);
    CHECK(val(e, "G.moves") == 2 && val(e, "G.pushes") == 1);

    ticks(e, KEY_UNDO, 1);
    CHECK(val(e, "G.px") == 4 && val(e, "G.py") == 2);
    CHECK(val(e, "G.moves") == 1 && val(e, "G.pushes") == 1);

    ticks(e, KEY_UNDO, 1);
    CHECK(val(e, "G.px") == 4 && val(e, "G.py") == 3);
    CHECK(val(e, "G.boxes[cell_key(4, 2)] == true") == 1);
    CHECK(val(e, "G.moves") == 0 && val(e, "G.pushes") == 0);
    CHECK(screen_hash(engine_screen(e)) == h0);
    engine_free(e);
}

static void test_restart_and_level_switch(void) {
    Engine *e = playing();
    ticks(e, KEY_UP, 1);
    CHECK(val(e, "G.moves") == 1 && val(e, "G.pushes") == 1);

    ticks(e, KEY_RESTART, 1);
    CHECK(val(e, "G.moves") == 0 && val(e, "G.pushes") == 0);
    CHECK(val(e, "G.px") == 4 && val(e, "G.py") == 3);

    ticks(e, KEY_PREV, 1); /* с 1-го уровня оборачиваемся на 5-й */
    CHECK(val(e, "G.level") == 5);
    ticks(e, KEY_NEXT, 1); /* с 5-го обратно на 1-й */
    CHECK(val(e, "G.level") == 1);
    engine_free(e);
}

static void test_solve_level1_and_best_score(void) {
    Engine *e = playing();
    static const int sol[] = {
        KEY_UP, KEY_DOWN, KEY_LEFT, KEY_LEFT,
        KEY_RIGHT, KEY_RIGHT, KEY_RIGHT, KEY_RIGHT
    };
    int i;
    for (i = 0; i < 8; i++) ticks(e, sol[i], 1);

    CHECK(val(e, "G.state == 'clear'") == 1);
    CHECK(val(e, "G.moves") == 8);
    CHECK(val(e, "G.pushes") == 5);
    CHECK(val(e, "G.best[1]") == 8);

    /* Нажатие Enter переводит на уровень 2. */
    ticks(e, KEY_ENTER, 1);
    CHECK(val(e, "G.level") == 2 && val(e, "G.state == 'play'") == 1);

    /* Рекорд сохраняется и не ухудшается при худшем прохождении. */
    ticks(e, KEY_PREV, 1);
    ticks(e, KEY_DOWN, 1);
    ticks(e, KEY_UP, 1); /* 2 лишних хода */
    for (i = 0; i < 8; i++) ticks(e, sol[i], 1);
    CHECK(val(e, "G.moves") == 10);
    CHECK(val(e, "G.best[1]") == 8);
    engine_free(e);
}

static void test_final_level_win_state(void) {
    Engine *e = playing();
    /* Готовим последний уровень (5) за один шаг до победы. */
    lua_exec(e,
        "load_level(5)\n"
        "G.boxes = {}\n"
        "G.boxes[cell_key(4, 1)] = true\n"
        "G.boxes[cell_key(6, 1)] = true\n"
        "G.boxes[cell_key(4, 4)] = true\n"
        "G.boxes[cell_key(6, 4)] = true\n"
        "G.boxes[cell_key(5, 4)] = true\n"
        "G.px, G.py = 5, 5\n");
    ticks(e, KEY_UP, 1); /* заталкиваем последний ящик на (5,3) */
    CHECK(val(e, "G.state == 'win'") == 1);

    ticks(e, KEY_ENTER, 1);
    CHECK(val(e, "G.level") == 1 && val(e, "G.state == 'play'") == 1);
    engine_free(e);
}

static void test_sidebar_renders_stats(void) {
    Engine *e = playing();
    ticks(e, KEY_UP, 1);
    /* На боковой панели (столбец 58) печатается "S O K O B A N" и счётчики. */
    CHECK(engine_screen(e)->ch[1][58] == 'S');
    CHECK(engine_screen(e)->ch[8][58] == 'M'); /* Moves:  1 */
    CHECK(engine_screen(e)->ch[8][66] == '1');
    engine_free(e);
}

void suite_logic(void) {
    RUN(test_intro_and_help);
    RUN(test_all_levels_valid);
    RUN(test_move_and_wall_collision);
    RUN(test_push_box_and_wall_block);
    RUN(test_cannot_push_two_boxes);
    RUN(test_undo_move_and_push);
    RUN(test_restart_and_level_switch);
    RUN(test_solve_level1_and_best_score);
    RUN(test_final_level_win_state);
    RUN(test_sidebar_renders_stats);
}
