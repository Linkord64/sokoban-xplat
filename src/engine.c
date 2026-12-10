/* Реализация ядра на C99 со встроенным интерпретатором Lua 5.4. */
#include "engine.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lauxlib.h"
#include "lua.h"
#include "lualib.h"

#define ENGINE_ERR_SIZE 512
#define FNV_OFFSET_BASIS 2166136261U
#define FNV_PRIME 16777619U
#define COLOR_MASK 15
#define BG_SHIFT 4

struct Engine {
    lua_State *L;
    Screen screen;
    int queue[KEY_QUEUE_SIZE];
    int qhead;
    int qlen;
    int quit;
    char error[ENGINE_ERR_SIZE];
};

/* ---------- Операции с экранным буфером ---------- */

void screen_clear(Screen *s, int attr) {
    memset(s->ch, ' ', sizeof(s->ch));
    memset(s->attr, attr & 0xFF, sizeof(s->attr));
}

void screen_text(Screen *s, int x, int y, const char *str, int attr) {
    if (y < 0 || y >= SCREEN_H || !str) return;
    for (; *str; str++, x++) {
        if (x < 0) continue;
        if (x >= SCREEN_W) break;
        s->ch[y][x] = (uint8_t)*str;
        s->attr[y][x] = (uint8_t)attr;
    }
}

void screen_fill(Screen *s, int x, int y, int w, int h, int ch, int attr) {
    int i;
    int j;
    for (j = y; j < y + h; j++) {
        if (j < 0 || j >= SCREEN_H) continue;
        for (i = x; i < x + w; i++) {
            if (i < 0 || i >= SCREEN_W) continue;
            s->ch[j][i] = (uint8_t)ch;
            s->attr[j][i] = (uint8_t)attr;
        }
    }
}

/* Побайтовый 32-битный FNV-1a: идентичен на 32/64 битах и LE/BE. */
uint32_t screen_hash(const Screen *s) {
    uint32_t h = FNV_OFFSET_BASIS;
    int x;
    int y;
    for (y = 0; y < SCREEN_H; y++) {
        for (x = 0; x < SCREEN_W; x++) {
            h = (h ^ s->ch[y][x]) * FNV_PRIME;
            h = (h ^ s->attr[y][x]) * FNV_PRIME;
        }
    }
    return h;
}

/* ---------- API, доступное Lua-скрипту ---------- */

static Engine *engine_from_lua(lua_State *L) {
    return (Engine *)lua_touserdata(L, lua_upvalueindex(1));
}

static int pack_attr(lua_State *L, int fg_idx, int bg_idx) {
    int fg = (int)luaL_optinteger(L, fg_idx, C_LGRAY) & COLOR_MASK;
    int bg = (int)luaL_optinteger(L, bg_idx, C_BLACK) & COLOR_MASK;
    return (bg << BG_SHIFT) | fg;
}

static int l_cls(lua_State *L) {
    int bg = (int)luaL_optinteger(L, 1, C_BLACK) & COLOR_MASK;
    screen_clear(&engine_from_lua(L)->screen, (bg << BG_SHIFT) | C_LGRAY);
    return 0;
}

static int l_text(lua_State *L) {
    int x = (int)luaL_checkinteger(L, 1);
    int y = (int)luaL_checkinteger(L, 2);
    const char *str = luaL_checkstring(L, 3);
    screen_text(&engine_from_lua(L)->screen, x, y, str, pack_attr(L, 4, 5));
    return 0;
}

static int l_fill(lua_State *L) {
    int x = (int)luaL_checkinteger(L, 1);
    int y = (int)luaL_checkinteger(L, 2);
    int w = (int)luaL_checkinteger(L, 3);
    int h = (int)luaL_checkinteger(L, 4);
    int attr = pack_attr(L, 5, 6);
    const char *ch = luaL_optstring(L, 7, " ");
    screen_fill(&engine_from_lua(L)->screen, x, y, w, h,
                ch[0] ? (uint8_t)ch[0] : ' ', attr);
    return 0;
}

static int l_quit(lua_State *L) {
    engine_from_lua(L)->quit = 1;
    return 0;
}

/* ---------- Защищённый вызов Lua и песочница ---------- */

static int lua_err_traceback(lua_State *L) {
    luaL_traceback(L, L, lua_tostring(L, 1), 1);
    return 1;
}

static int protected_call(Engine *e, int nargs) {
    lua_State *L = e->L;
    int base = lua_gettop(L) - nargs;
    int rc;
    lua_pushcfunction(L, lua_err_traceback);
    lua_insert(L, base);
    rc = lua_pcall(L, nargs, 0, base);
    lua_remove(L, base);
    if (rc != LUA_OK) {
        snprintf(e->error, sizeof(e->error), "%s", lua_tostring(L, -1));
        lua_pop(L, 1);
        return 0;
    }
    return 1;
}

static int call_global_fn(Engine *e, const char *name, const char *arg) {
    if (lua_getglobal(e->L, name) != LUA_TFUNCTION) {
        lua_pop(e->L, 1);
        snprintf(e->error, sizeof(e->error), "missing Lua function %s()", name);
        return 0;
    }
    if (arg) lua_pushstring(e->L, arg);
    else lua_pushnil(e->L);
    return protected_call(e, 1);
}

static void open_safe_libs(lua_State *L) {
    static const luaL_Reg libs[] = {
        {LUA_GNAME, luaopen_base},
        {LUA_COLIBNAME, luaopen_coroutine},
        {LUA_MATHLIBNAME, luaopen_math},
        {LUA_STRLIBNAME, luaopen_string},
        {LUA_TABLIBNAME, luaopen_table},
        {LUA_UTF8LIBNAME, luaopen_utf8},
        {NULL, NULL}
    };
    const luaL_Reg *lib;
    for (lib = libs; lib->func; lib++) {
        luaL_requiref(L, lib->name, lib->func, 1);
        lua_pop(L, 1);
    }
}

static void register_engine_api(Engine *e) {
    static const luaL_Reg api[] = {
        {"cls", l_cls},
        {"text", l_text},
        {"fill", l_fill},
        {"quit", l_quit},
        {NULL, NULL}
    };
    lua_pushglobaltable(e->L);
    lua_pushlightuserdata(e->L, e);
    luaL_setfuncs(e->L, api, 1);
    lua_pop(e->L, 1);
}

static void seed_lua_rng(lua_State *L, uint32_t seed) {
    lua_getglobal(L, "math");
    lua_getfield(L, -1, "randomseed");
    lua_pushinteger(L, (lua_Integer)seed);
    lua_call(L, 1, 0);
    lua_pop(L, 1);
}

/* ---------- Жизненный цикл и такт ядра ---------- */

Engine *engine_new(const char *code, size_t len, const char *name,
                   uint32_t seed, char *err, size_t errsize) {
    Engine *e = (Engine *)calloc(1, sizeof(*e));
    if (!e) return NULL;
    e->L = luaL_newstate();
    if (!e->L) {
        free(e);
        return NULL;
    }
    open_safe_libs(e->L);
    register_engine_api(e);
    screen_clear(&e->screen, C_LGRAY);
    seed_lua_rng(e->L, seed);

    if (!engine_run(e, code, len, name) || !call_global_fn(e, "init", NULL)) {
        if (err && errsize > 0) snprintf(err, errsize, "%s", e->error);
        engine_free(e);
        return NULL;
    }
    return e;
}

void engine_free(Engine *e) {
    if (!e) return;
    lua_close(e->L);
    free(e);
}

void engine_push_key(Engine *e, int key) {
    if (key <= KEY_NONE || key >= KEY_COUNT || e->qlen == KEY_QUEUE_SIZE) return;
    e->queue[(e->qhead + e->qlen) % KEY_QUEUE_SIZE] = key;
    e->qlen++;
}

static int pop_key(Engine *e) {
    int key;
    if (e->qlen == 0) return KEY_NONE;
    key = e->queue[e->qhead];
    e->qhead = (e->qhead + 1) % KEY_QUEUE_SIZE;
    e->qlen--;
    return key;
}

int engine_tick(Engine *e) {
    static const char *const names[KEY_COUNT] = {
        NULL, "up", "down", "left", "right", "enter",
        "undo", "restart", "next", "prev", "help", NULL
    };
    int key = pop_key(e);
    const char *kname = (key >= 0 && key < KEY_COUNT) ? names[key] : NULL;
    return call_global_fn(e, "update", kname) && call_global_fn(e, "draw", NULL);
}

const Screen *engine_screen(const Engine *e) {
    return &e->screen;
}

int engine_quit_requested(const Engine *e) {
    return e->quit;
}

const char *engine_error(const Engine *e) {
    return e->error;
}

int engine_run(Engine *e, const char *code, size_t len, const char *name) {
    if (luaL_loadbufferx(e->L, code, len, name, "t") != LUA_OK) {
        snprintf(e->error, sizeof(e->error), "%s", lua_tostring(e->L, -1));
        lua_pop(e->L, 1);
        return 0;
    }
    return protected_call(e, 0);
}

long engine_eval_int(Engine *e, const char *expr) {
    lua_State *L = e->L;
    long result = EVAL_ERROR;
    lua_pushstring(L, "return ");
    lua_pushstring(L, expr);
    lua_concat(L, 2);
    if (luaL_loadstring(L, lua_tostring(L, -1)) == LUA_OK &&
        lua_pcall(L, 0, 1, 0) == LUA_OK) {
        if (lua_isboolean(L, -1) || lua_isnil(L, -1))
            result = lua_toboolean(L, -1);
        else if (lua_isinteger(L, -1))
            result = (long)lua_tointeger(L, -1);
    } else {
        snprintf(e->error, sizeof(e->error), "%s", lua_tostring(L, -1));
    }
    lua_pop(L, 2);
    return result;
}
