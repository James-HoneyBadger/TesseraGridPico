/*
 * tessera.c — TesseraGrid Pico: native cellular automata MAPP for PicoCalc.
 *
 * Standalone Pico/OS application (ABI v3, format v2). Requires DISPLAY,
 * KEYS, TIMER and GFX; uses YIELD when present; never requires NETWORK.
 *
 * Copyright (c) 2026 Honey Badger Universe LLC. GPLv3; see LICENSE.
 * Inspired by desktop TesseraGrid (MIT, Honey Badger Universe LLC).
 *
 * Build (cross, from the isolated PicoOS clone):
 *   make -C tools/sdk APP=tessera APP_NAME="TesseraGrid" \
 *        APP_SRC=.../TesseraGridPico/app/tessera.c BUILD_DIR=...
 * Host simulator build: see TesseraGridPico/tools/simbuild.sh
 */

#include "mapp.h"

/* Single translation unit: the SDK builds exactly one source file, so the
 * portable engine is included directly. */
#include "../engine/tessera_engine.c"

/* ---- UI geometry ------------------------------------------------------- */

#define PANEL_W 320
#define PANEL_H 320
#define STATUS_H 24

/* Palette indices (restrained Contemporary Classic palette). */
#define COL_BG 0      /* grid background            */
#define COL_FRAME 1   /* frame / gridlines          */
#define COL_CELL 2    /* live cell                  */
#define COL_CURSOR 3  /* cursor                     */
#define COL_TEXT 4    /* status text                */
#define COL_SBG 5     /* status background          */
#define COL_ACCENT 6  /* highlights / help headings */

/* Key codes. kbd_getc delivers ASCII <= 0x7E; the STM32 raw arrow codes are
 * also accepted in case a loader forwards them. */
#define KEY_ESC 0x1B
#define KEY_ENTER_A 0x0D
#define KEY_ENTER_B 0x0A
#define KEY_RAW_UP 0xB5
#define KEY_RAW_DOWN 0xB4
#define KEY_RAW_LEFT 0xB6
#define KEY_RAW_RIGHT 0xB7

/* Speed table: milliseconds per generation; 0 = unthrottled. */
static const uint16_t SPEED_MS[] = {500, 250, 120, 60, 30, 0};
#define SPEED_COUNT ((int)(sizeof SPEED_MS / sizeof SPEED_MS[0]))
#define SPEED_DEFAULT 2

typedef struct {
    const mapp_api_t *api;
    void *grid_surf;
    void *status_surf;
    int cell_px;   /* 3 (RP2350) or 2 (RP2040 fallback) */
    int grid_px;   /* TG_GRID_W * cell_px */
    int gx, gy;    /* grid surface panel origin */
    int sx, sy;    /* status surface panel origin */
    int running;
    int speed;     /* index into SPEED_MS */
    uint32_t cur_x, cur_y;
    int cursor_on; /* cursor visible (edit affordance) */
    uint32_t last_step_ms;
    uint32_t rule_idx; /* 0 Life, 1 HighLife, 2 Seeds */
    int want_exit;
    int status_dirty;
    uint32_t rng;      /* UI-level seed source mix-in */
} ui_t;

static tg_engine_t ENGINE;
static ui_t UI;

/* ---- Small helpers (freestanding: no libc) ------------------------------ */

static uint32_t u32_to_dec(uint32_t v, char *out, uint32_t width) {
    /* Right-aligned, space-padded, fixed width; truncates to '#' on
     * overflow of the field. Division-free (no libgcc on the target):
     * digits come from repeated subtraction of powers of ten. */
    static const uint32_t P10[10] = {1000000000u, 100000000u, 10000000u,
                                     1000000u,    100000u,    10000u,
                                     1000u,       100u,       10u,
                                     1u};
    char tmp[10];
    uint32_t n = 0;
    int started = 0;
    for (uint32_t i = 0; i < 10u; i++) {
        uint32_t p = P10[i];
        uint32_t digit = 0;
        while (v >= p) {
            v -= p;
            digit++;
        }
        if (digit || started || p == 1u) {
            started = 1;
            tmp[n++] = (char)('0' + digit);
        }
    }
    if (n > width) {
        for (uint32_t i = 0; i < width; i++) out[i] = '#';
        return width;
    }
    uint32_t pad = width - n;
    for (uint32_t i = 0; i < pad; i++) out[i] = ' ';
    for (uint32_t i = 0; i < n; i++) out[pad + i] = tmp[i];
    return width;
}

static void draw_text(void *surf, int x, int y, const char *s, uint8_t color) {
    const mapp_api_t *api = UI.api;
    for (; *s; s++) {
        api->gfx_char(surf, x, y, *s, color);
        x += 8;
    }
}

/* ---- Rules --------------------------------------------------------------- */

static const char *rule_short(uint32_t idx) {
    switch (idx) {
        case 0: return "LIFE";
        case 1: return "HILF";
        default: return "SEED";
    }
}

static tg_rule_t rule_by_index(uint32_t idx) {
    switch (idx) {
        case 0: return TG_RULE_LIFE;
        case 1: return TG_RULE_HIGHLIFE;
        default: return TG_RULE_SEEDS;
    }
}

/* ---- Built-in demo patterns (Phase 04 adds the full library) ------------- */

typedef struct {
    const char *name;
    const uint8_t (*pts)[2];
    uint8_t count;
} pattern_t;

static const uint8_t PAT_GLIDER[][2] = {{1, 0}, {2, 1}, {0, 2}, {1, 2}, {2, 2}};
static const uint8_t PAT_BLINKER[][2] = {{0, 0}, {1, 0}, {2, 0}};
static const uint8_t PAT_RPENTO[][2] = {{1, 0}, {2, 0}, {0, 1}, {1, 1}, {1, 2}};

static const pattern_t PATTERNS[] = {
    {"GLIDER", PAT_GLIDER, 5},
    {"BLINKER", PAT_BLINKER, 3},
    {"R-PENTOMINO", PAT_RPENTO, 5},
};
#define PATTERN_COUNT ((uint32_t)(sizeof PATTERNS / sizeof PATTERNS[0]))

static void place_pattern(uint32_t idx) {
    while (idx >= PATTERN_COUNT) idx -= PATTERN_COUNT; /* division-free */
    const pattern_t *p = &PATTERNS[idx];
    tg_clear(&ENGINE);
    uint32_t ox = TG_GRID_W / 2u - 2u;
    uint32_t oy = TG_GRID_H / 2u - 2u;
    for (uint8_t i = 0; i < p->count; i++)
        tg_cell_set(&ENGINE, ox + p->pts[i][0], oy + p->pts[i][1], 1);
    UI.status_dirty = 1;
}

/* ---- Rendering ------------------------------------------------------------ */

static void setup_palette(void) {
    const mapp_api_t *api = UI.api;
    api->gfx_palette(COL_BG, 0x101418);
    api->gfx_palette(COL_FRAME, 0x2A3038);
    api->gfx_palette(COL_CELL, 0xD8D0C0);
    api->gfx_palette(COL_CURSOR, 0xE0A030);
    api->gfx_palette(COL_TEXT, 0xC0C8D0);
    api->gfx_palette(COL_SBG, 0x181C22);
    api->gfx_palette(COL_ACCENT, 0x4078A0);
}

static void draw_cell(uint32_t x, uint32_t y) {
    const mapp_api_t *api = UI.api;
    int s = UI.cell_px;
    int px = (int)x * s;
    int py = (int)y * s;
    int alive = tg_cell_get(&ENGINE, x, y);
    /* 1px gutter keeps the lattice readable at both cell sizes. */
    api->gfx_fill_rect(UI.grid_surf, px, py, s, s, COL_BG);
    api->gfx_fill_rect(UI.grid_surf, px, py, s - 1, s - 1,
                       alive ? COL_CELL : COL_BG);
    if (UI.cursor_on && x == UI.cur_x && y == UI.cur_y)
        api->gfx_rect(UI.grid_surf, px, py, s, s, COL_CURSOR);
}

static void draw_row(uint32_t y) {
    for (uint32_t x = 0; x < TG_GRID_W; x++) draw_cell(x, y);
}

static void draw_grid_full(void) {
    for (uint32_t y = 0; y < TG_GRID_H; y++) draw_row(y);
    tg_changed_reset(&ENGINE);
}

static void draw_status(void) {
    const mapp_api_t *api = UI.api;
    int w = UI.grid_px;
    api->gfx_fill_rect(UI.status_surf, 0, 0, w, STATUS_H, COL_SBG);
    api->gfx_hline(UI.status_surf, 0, 0, w, COL_FRAME);

    /* Compact single line; 30 glyphs fit at 240 px, 20 at 160 px. */
    char line[48];
    uint32_t pos = 0;
    const char *rn = rule_short(UI.rule_idx);
    while (*rn) line[pos++] = *rn++;
    line[pos++] = ' ';
    line[pos++] = 'G';
    pos += u32_to_dec(tg_generation(&ENGINE), line + pos, 6);
    line[pos++] = ' ';
    line[pos++] = 'P';
    pos += u32_to_dec(tg_population(&ENGINE), line + pos, 4);
    if (w >= 240) {
        line[pos++] = ' ';
        line[pos++] = 'S';
        line[pos++] = (char)('1' + UI.speed);
        line[pos++] = ' ';
        line[pos++] = (char)(tg_get_boundary(&ENGINE) == TG_BOUNDARY_TORUS ? 'T' : 'F');
    }
    line[pos++] = ' ';
    line[pos++] = UI.running ? '>' : '=';
    line[pos] = '\0';
    draw_text(UI.status_surf, 2, 4, line, COL_TEXT);
    api->gfx_present(UI.status_surf, UI.sx, UI.sy);
    UI.status_dirty = 0;
}

static void present_grid(void) {
    UI.api->gfx_present(UI.grid_surf, UI.gx, UI.gy);
}

static void redraw_dirty(void) {
    int any = 0;
    for (uint32_t y = 0; y < TG_GRID_H; y++) {
        if (tg_row_changed(&ENGINE, y)) {
            draw_row(y);
            any = 1;
        }
    }
    if (any) {
        tg_changed_reset(&ENGINE);
        present_grid();
    }
}

/* Cursor moves without engine changes: repaint old and new cell rows.
 * Division-free wrap (no libgcc on the target). */
static void move_cursor(int dx, int dy) {
    uint32_t ox = UI.cur_x, oy = UI.cur_y;
    uint32_t nx = UI.cur_x, ny = UI.cur_y;
    if (dx < 0) nx = (nx == 0) ? TG_GRID_W - 1u : nx - 1u;
    if (dx > 0) nx = (nx + 1u >= TG_GRID_W) ? 0u : nx + 1u;
    if (dy < 0) ny = (ny == 0) ? TG_GRID_H - 1u : ny - 1u;
    if (dy > 0) ny = (ny + 1u >= TG_GRID_H) ? 0u : ny + 1u;
    UI.cur_x = nx;
    UI.cur_y = ny;
    UI.cursor_on = 1;
    draw_cell(ox, oy);
    draw_cell(nx, ny);
    present_grid();
}

/* ---- Help overlay ----------------------------------------------------------- */

static void show_help(void) {
    const mapp_api_t *api = UI.api;
    int w = UI.grid_px;
    int h = UI.grid_px;
    api->gfx_fill_rect(UI.grid_surf, 0, 0, w, h, COL_SBG);
    api->gfx_rect(UI.grid_surf, 2, 2, w - 4, h - 4, COL_ACCENT);

    /* 8x16 glyphs: large mode fits 11 lines of 28 chars, small mode a
     * 6-line digest of 18 chars. */
    static const char *large_lines[] = {
        "TESSERAGRID PICO",
        "",
        "SPACE run/pause  N step",
        "R random  C clear",
        "WASD/arrows cursor",
        "ENTER toggle cell",
        "+/- speed  M rule",
        "B boundary  P pattern",
        "H help  ESC/Q exit",
        "",
        "ANY KEY TO RETURN",
    };
    static const char *small_lines[] = {
        "TESSERAGRID",
        "SPC run N step",
        "R rand C clear",
        "M rule B bound",
        "WASD+ENTER edit",
        "+/- spd Q exit",
    };
    const char **lines = (w >= 240) ? large_lines : small_lines;
    uint32_t count = (w >= 240)
                         ? sizeof large_lines / sizeof large_lines[0]
                         : sizeof small_lines / sizeof small_lines[0];
    int y = 10;
    for (uint32_t i = 0; i < count; i++) {
        draw_text(UI.grid_surf, 10, y, lines[i], i == 0 ? COL_ACCENT : COL_TEXT);
        y += (w >= 240) ? 20 : 22;
    }
    present_grid();

    for (;;) {
        if (api->keyboard_try_read() >= 0) break;
        if (api->yield) api->yield();
        api->timer_sleep(20);
    }
    draw_grid_full();
    present_grid();
}

/* ---- Input ---------------------------------------------------------------------- */

static void apply_rule_cycle(void) {
    UI.rule_idx = (UI.rule_idx >= 2u) ? 0u : UI.rule_idx + 1u;
    tg_set_rule(&ENGINE, rule_by_index(UI.rule_idx));
    UI.status_dirty = 1;
}

static void handle_key(int32_t key) {
    switch (key) {
        case ' ':
            UI.running = !UI.running;
            UI.last_step_ms = UI.api->timer_millis();
            UI.status_dirty = 1;
            break;
        case 'n': case 'N':
            if (!UI.running) {
                tg_step(&ENGINE);
                UI.status_dirty = 1;
            }
            break;
        case 'r': case 'R':
            tg_randomize(&ENGINE, UI.api->timer_millis() ^ (UI.rng += 0x9E37u), 30u);
            UI.status_dirty = 1;
            break;
        case 'c': case 'C':
            tg_clear(&ENGINE);
            UI.running = 0;
            UI.status_dirty = 1;
            break;
        case 'w': case 'W': case KEY_RAW_UP:
            move_cursor(0, -1);
            break;
        case 's': case 'S': case KEY_RAW_DOWN:
            move_cursor(0, 1);
            break;
        case 'a': case 'A': case KEY_RAW_LEFT:
            move_cursor(-1, 0);
            break;
        case 'd': case 'D': case KEY_RAW_RIGHT:
            move_cursor(1, 0);
            break;
        case KEY_ENTER_A: case KEY_ENTER_B:
            UI.cursor_on = 1;
            tg_cell_toggle(&ENGINE, UI.cur_x, UI.cur_y);
            UI.status_dirty = 1;
            break;
        case '+': case '=':
            if (UI.speed + 1 < SPEED_COUNT) UI.speed++;
            UI.status_dirty = 1;
            break;
        case '-': case '_':
            if (UI.speed > 0) UI.speed--;
            UI.status_dirty = 1;
            break;
        case 'm': case 'M':
            apply_rule_cycle();
            break;
        case 'b': case 'B':
            tg_set_boundary(&ENGINE,
                            tg_get_boundary(&ENGINE) == TG_BOUNDARY_TORUS
                                ? TG_BOUNDARY_FINITE
                                : TG_BOUNDARY_TORUS);
            UI.status_dirty = 1;
            break;
        case 'p': case 'P': {
            static uint32_t pat = 0;
            place_pattern(pat++);
            UI.running = 0;
            break;
        }
        case 'h': case 'H':
            show_help();
            break;
        case KEY_ESC: case 0xB1: case 'q': case 'Q':
            UI.want_exit = 1;
            break;
        default:
            break;
    }
}

/* ---- Scripted self-test (simulator builds only) -------------------------------- */

#ifdef TESSERA_SIM_SCRIPT
typedef struct {
    uint16_t frame;
    int32_t key; /* -1 = checkpoint, see check_id */
    uint8_t check_id;
} script_ev_t;

/* Checkpoints verify externally observable state after scripted input. */
enum {
    CK_GEN3 = 1,
    CK_CLEARED,
    CK_TOGGLED,
    CK_RULE_SEEDS,
    CK_SPEED_MIN,
    CK_RUNNING,
};

static const script_ev_t SCRIPT[] = {
    {1, 'c', 0},  {2, -1, CK_CLEARED},
    {3, 'n', 0},  {4, 'n', 0},  {5, 'n', 0},  {6, -1, CK_GEN3},
    {7, 'd', 0},  {8, 's', 0},  {9, 0x0D, 0}, {10, -1, CK_TOGGLED},
    {11, 'm', 0}, {12, 'm', 0}, {13, -1, CK_RULE_SEEDS},
    {14, '-', 0}, {15, '-', 0}, {16, -1, CK_SPEED_MIN},
    {17, 'p', 0}, {18, ' ', 0}, {19, -1, CK_RUNNING},
    {40, 'h', 0}, /* help overlay; dismissed by the sim virtual key */
};
#define SCRIPT_LEN ((uint32_t)(sizeof SCRIPT / sizeof SCRIPT[0]))

static uint32_t script_pos;
static uint32_t script_frame;
static int32_t script_fail; /* 0 ok, else failed check id */

static int script_check(uint8_t id) {
    switch (id) {
        case CK_GEN3: return tg_generation(&ENGINE) == 3;
        case CK_CLEARED: return tg_population(&ENGINE) == 0;
        case CK_TOGGLED:
            return tg_population(&ENGINE) == 1 &&
                   tg_cell_get(&ENGINE, TG_GRID_W / 2u + 1u, TG_GRID_H / 2u + 1u);
        case CK_RULE_SEEDS: {
            tg_rule_t r = tg_get_rule(&ENGINE);
            return r.birth == (1u << 2) && r.survival == 0;
        }
        case CK_SPEED_MIN: return UI.speed == 0;
        case CK_RUNNING: return UI.running == 1;
        default: return 0;
    }
}

static int32_t script_next_key(void) {
    script_frame++;
    while (script_pos < SCRIPT_LEN && SCRIPT[script_pos].frame <= script_frame) {
        const script_ev_t *ev = &SCRIPT[script_pos++];
        if (ev->key >= 0) return ev->key;
        if (!script_check(ev->check_id) && !script_fail)
            script_fail = ev->check_id;
    }
    return -1;
}
#endif /* TESSERA_SIM_SCRIPT */

/* ---- Entry ------------------------------------------------------------------------- */

int32_t mapp_main(const mapp_api_t *api, int32_t argc, char **argv) {
    (void)argc;
    (void)argv;
    if (!api || api->version < MAPP_API_VERSION_MIN) return -1;
    if (api->size < sizeof(mapp_api_t)) return -1;
    if (!api->capabilities) return -1;
    uint32_t caps = api->capabilities();
    uint32_t need = MAPP_CAP_DISPLAY | MAPP_CAP_KEYS | MAPP_CAP_TIMER | MAPP_CAP_GFX;
    if ((caps & need) != need) {
        if (caps & MAPP_CAP_DISPLAY)
            api->display_print("TesseraGrid needs display, keys, timer and gfx.\n");
        return -1;
    }

    UI.api = api;
    UI.speed = SPEED_DEFAULT;
    UI.cur_x = TG_GRID_W / 2u;
    UI.cur_y = TG_GRID_H / 2u;
    UI.cursor_on = 0;
    UI.running = 1;
    UI.rule_idx = 0;
    UI.want_exit = 0;
    UI.rng = 1u;

    /* Adaptive display mode: 3 px cells when memory permits, else 2 px. */
    UI.cell_px = 3;
    UI.grid_px = (int)TG_GRID_W * UI.cell_px;
    UI.grid_surf = api->gfx_create((uint16_t)UI.grid_px, (uint16_t)UI.grid_px);
    if (!UI.grid_surf) {
        UI.cell_px = 2;
        UI.grid_px = (int)TG_GRID_W * UI.cell_px;
        UI.grid_surf = api->gfx_create((uint16_t)UI.grid_px, (uint16_t)UI.grid_px);
    }
    if (UI.grid_surf)
        UI.status_surf = api->gfx_create((uint16_t)UI.grid_px, STATUS_H);
    if (!UI.grid_surf || !UI.status_surf) {
        if (UI.grid_surf) api->gfx_destroy(UI.grid_surf);
        api->display_print("TesseraGrid: not enough graphics memory.\n");
        return -1;
    }

    int total_h = UI.grid_px + 2 + STATUS_H;
    UI.gx = (PANEL_W - UI.grid_px) / 2;
    UI.gy = (PANEL_H - total_h) / 2;
    UI.sx = UI.gx;
    UI.sy = UI.gy + UI.grid_px + 2;

    setup_palette();
    tg_init(&ENGINE, TG_RULE_LIFE, TG_BOUNDARY_TORUS);
    place_pattern(0); /* glider demo */
    UI.running = 1;

    api->display_clear();
    draw_grid_full();
    present_grid();
    draw_status();
    UI.last_step_ms = api->timer_millis();

    while (!UI.want_exit) {
        /* Input: drain pending keys without blocking. */
        for (int i = 0; i < 8; i++) {
            int32_t key;
#ifdef TESSERA_SIM_SCRIPT
            key = (i == 0) ? script_next_key() : api->keyboard_try_read();
#else
            key = api->keyboard_try_read();
#endif
            if (key < 0) break;
            handle_key(key);
            if (UI.want_exit) break;
        }
        if (UI.want_exit) break;

        /* Simulation pacing. */
        if (UI.running) {
            uint32_t now = api->timer_millis();
            uint32_t interval = SPEED_MS[UI.speed];
            if (interval == 0u || now - UI.last_step_ms >= interval) {
                tg_step(&ENGINE);
                UI.last_step_ms = now;
                UI.status_dirty = 1;
            }
        }

        redraw_dirty();
        if (UI.status_dirty) draw_status();

        if (api->yield) api->yield();
        /* Idle politely when paused or throttled. */
        api->timer_sleep(UI.running && SPEED_MS[UI.speed] == 0u ? 1u : 10u);
    }

    /* Present the grid last so the final frame (and the simulator
     * screenshot) shows the lattice, not the status bar. */
    present_grid();
    api->gfx_destroy(UI.status_surf);
    api->gfx_destroy(UI.grid_surf);
    api->display_clear();

#ifdef TESSERA_SIM_SCRIPT
    if (script_fail) {
        api->display_print("SELFTEST FAIL\n");
        return -(int32_t)script_fail;
    }
    api->display_print("SELFTEST PASS\n");
#endif
    return 0;
}
