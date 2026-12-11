/* Платформенный слой для Web (wasm32, Emscripten): canvas + клавиатура/touch. */
#include <emscripten.h>

#include "platform.h"

EM_JS(void, js_init, (int w, int h), {
    var canvas = document.getElementById('screen');
    var ctx = canvas.getContext('2d');
    var CW = 12, CH = 24;
    canvas.width = w * CW;
    canvas.height = h * CH;
    ctx.font = 'bold 19px "Courier New", monospace';
    ctx.textBaseline = 'middle';
    ctx.textAlign = 'center';
    Module.soko = { ctx: ctx, cw: CW, ch: CH, keys: [] };

    /* Соответствие enum KEY_* из src/engine.h:
     * 1 up, 2 down, 3 left, 4 right, 5 enter,
     * 6 undo, 7 restart, 8 next, 9 prev, 10 help */
    var push = function(k) { Module.soko.keys.push(k); };
    window.sokoKey = push;

    var map = {
        ArrowUp: 1, KeyW: 1,
        ArrowDown: 2, KeyS: 2,
        ArrowLeft: 3, KeyA: 3,
        ArrowRight: 4, KeyD: 4,
        Enter: 5, Space: 5,
        KeyU: 6, KeyZ: 6, Backspace: 6,
        KeyR: 7,
        KeyN: 8, Equal: 8, NumpadAdd: 8,
        KeyP: 9, Minus: 9, NumpadSubtract: 9,
        KeyH: 10
    };
    window.addEventListener('keydown', function(e) {
        if (map[e.code]) {
            push(map[e.code]);
            e.preventDefault();
        }
    });

    var sx = 0, sy = 0;
    canvas.addEventListener('touchstart', function(e) {
        sx = e.touches[0].clientX;
        sy = e.touches[0].clientY;
        e.preventDefault();
    }, { passive: false });
    canvas.addEventListener('touchend', function(e) {
        var dx = e.changedTouches[0].clientX - sx;
        var dy = e.changedTouches[0].clientY - sy;
        if (Math.abs(dx) < 20 && Math.abs(dy) < 20) push(5);
        else if (Math.abs(dx) > Math.abs(dy)) push(dx > 0 ? 4 : 3);
        else push(dy > 0 ? 2 : 1);
        e.preventDefault();
    }, { passive: false });
});

EM_JS(int, js_key, (void), {
    var k = Module.soko.keys;
    return k.length ? k.shift() : 0;
});

EM_JS(void, js_present, (const uint8_t *chars, const uint8_t *attrs, int w, int h), {
    var pal = [
        '#000000', '#0000aa', '#00aa00', '#00aaaa',
        '#aa0000', '#aa00aa', '#aa5500', '#aaaaaa',
        '#555555', '#5555ff', '#55ff55', '#55ffff',
        '#ff5555', '#ff55ff', '#ffff55', '#ffffff'
    ];
    var s = Module.soko, ctx = s.ctx;
    for (var y = 0; y < h; y++) {
        for (var x = 0; x < w; x++) {
            var i = y * w + x;
            var a = HEAPU8[attrs + i];
            var c = HEAPU8[chars + i];
            ctx.fillStyle = pal[a >> 4];
            ctx.fillRect(x * s.cw, y * s.ch, s.cw, s.ch);
            if (c !== 32) {
                ctx.fillStyle = pal[a & 15];
                ctx.fillText(String.fromCharCode(c),
                             x * s.cw + s.cw / 2, y * s.ch + s.ch / 2 + 1);
            }
        }
    }
});

int plat_init(void) {
    js_init(SCREEN_W, SCREEN_H);
    return 0;
}

void plat_quit(void) {}

int plat_key(void) {
    return js_key();
}

uint32_t plat_ticks(void) {
    return (uint32_t)emscripten_get_now();
}

void plat_sleep(int ms) {
    (void)ms;
}

void plat_present(const Screen *s) {
    js_present(&s->ch[0][0], &s->attr[0][0], SCREEN_W, SCREEN_H);
}
