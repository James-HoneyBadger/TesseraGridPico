/*
 * tessera_engine.c — portable cellular automata engine implementation.
 *
 * Copyright (c) 2026 Honey Badger Universe LLC. GPLv3; see LICENSE.
 */
#include "tessera_engine.h"

/* Freestanding: no libc. Tiny local helpers instead of memset/memcpy so the
 * object links with -nostdlib on the Cortex-M0+ target. */
static void tg_bytes_zero(uint8_t *dst, size_t n) {
    for (size_t i = 0; i < n; i++) dst[i] = 0;
}

/* Population count for one packed byte. */
static const uint8_t tg_popcount8[256] = {
#define B2(n) (n), (n) + 1, (n) + 1, (n) + 2
#define B4(n) B2(n), B2((n) + 1), B2((n) + 1), B2((n) + 2)
#define B6(n) B4(n), B4((n) + 1), B4((n) + 1), B4((n) + 2)
    B6(0), B6(1), B6(1), B6(2)
#undef B6
#undef B4
#undef B2
};

static uint32_t tg_row_pop(const uint8_t *row) {
    uint32_t pop = 0;
    for (uint32_t i = 0; i < TG_ROW_BYTES; i++) pop += tg_popcount8[row[i]];
    return pop;
}

static int tg_bit_get(const uint8_t *row, uint32_t x) {
    return (int)(((uint32_t)row[x >> 3] >> (x & 7u)) & 1u);
}

static void tg_bit_set(uint8_t *row, uint32_t x, int alive) {
    uint8_t mask = (uint8_t)(1u << (x & 7u));
    if (alive)
        row[x >> 3] |= mask;
    else
        row[x >> 3] &= (uint8_t)~mask;
}

static void tg_mark_row(tg_engine_t *e, uint32_t y) {
    e->row_changed[y >> 3] |= (uint8_t)(1u << (y & 7u));
}

static void tg_mark_all_rows(tg_engine_t *e) {
    for (size_t i = 0; i < sizeof e->row_changed; i++) e->row_changed[i] = 0xFFu;
}

void tg_init(tg_engine_t *e, tg_rule_t rule, tg_boundary_t boundary) {
    if (!e) return;
    tg_bytes_zero((uint8_t *)e, sizeof *e);
    e->rule.birth = rule.birth & TG_RULE_MASK_VALID;
    e->rule.survival = rule.survival & TG_RULE_MASK_VALID;
    e->boundary = (boundary == TG_BOUNDARY_TORUS) ? TG_BOUNDARY_TORUS : TG_BOUNDARY_FINITE;
    e->rng = 0x9E3779B9u; /* non-zero default; tg_randomize reseeds */
    tg_mark_all_rows(e);
}

int tg_set_rule(tg_engine_t *e, tg_rule_t rule) {
    if (!e) return -1;
    e->rule.birth = rule.birth & TG_RULE_MASK_VALID;
    e->rule.survival = rule.survival & TG_RULE_MASK_VALID;
    return 0;
}

tg_rule_t tg_get_rule(const tg_engine_t *e) {
    /* Field-wise copy: keeps freestanding -nostdlib builds free of the
     * compiler-emitted memcpy a conditional struct return can produce. */
    tg_rule_t r = {0, 0};
    if (e) {
        r.birth = e->rule.birth;
        r.survival = e->rule.survival;
    }
    return r;
}

int tg_set_boundary(tg_engine_t *e, tg_boundary_t boundary) {
    if (!e) return -1;
    if (boundary != TG_BOUNDARY_FINITE && boundary != TG_BOUNDARY_TORUS) return -1;
    e->boundary = (uint8_t)boundary;
    return 0;
}

tg_boundary_t tg_get_boundary(const tg_engine_t *e) {
    return (e && e->boundary == TG_BOUNDARY_TORUS) ? TG_BOUNDARY_TORUS : TG_BOUNDARY_FINITE;
}

void tg_clear(tg_engine_t *e) {
    if (!e) return;
    tg_bytes_zero(&e->cells[0][0][0], sizeof e->cells);
    e->generation = 0;
    e->population = 0;
    tg_mark_all_rows(e);
}

int tg_cell_set(tg_engine_t *e, uint32_t x, uint32_t y, int alive) {
    if (!e || x >= TG_GRID_W || y >= TG_GRID_H) return -1;
    uint8_t *row = e->cells[e->active][y];
    int was = tg_bit_get(row, x);
    int now = alive ? 1 : 0;
    if (was == now) return 0;
    tg_bit_set(row, x, now);
    if (now)
        e->population++;
    else
        e->population--;
    tg_mark_row(e, y);
    return 0;
}

int tg_cell_toggle(tg_engine_t *e, uint32_t x, uint32_t y) {
    if (!e || x >= TG_GRID_W || y >= TG_GRID_H) return -1;
    return tg_cell_set(e, x, y, !tg_bit_get(e->cells[e->active][y], x));
}

int tg_cell_get(const tg_engine_t *e, uint32_t x, uint32_t y) {
    if (!e || x >= TG_GRID_W || y >= TG_GRID_H) return 0;
    return tg_bit_get(e->cells[e->active][y], x);
}

/* xorshift32 (Marsaglia); state must never be zero. */
static uint32_t tg_rand(uint32_t *state) {
    uint32_t v = *state;
    v ^= v << 13;
    v ^= v >> 17;
    v ^= v << 5;
    *state = v;
    return v;
}

void tg_randomize(tg_engine_t *e, uint32_t seed, uint32_t density_pct) {
    if (!e) return;
    if (density_pct > 100u) density_pct = 100u;
    e->rng = seed ? seed : 0x9E3779B9u;
    tg_bytes_zero(&e->cells[0][0][0], sizeof e->cells);
    uint32_t pop = 0;
    /* Freestanding Cortex-M0+ has no divide and -nostdlib has no libgcc, so
     * use a division-free threshold compare instead of `% 100`:
     * 42949672 == floor(2^32 / 100); 100 * 42949672 < 2^32, no overflow. */
    uint32_t threshold = density_pct * 42949672u;
    int fill_all = density_pct >= 100u;
    for (uint32_t y = 0; y < TG_GRID_H; y++) {
        uint8_t *row = e->cells[e->active][y];
        for (uint32_t x = 0; x < TG_GRID_W; x++) {
            if (fill_all || tg_rand(&e->rng) < threshold) tg_bit_set(row, x, 1);
        }
        pop += tg_row_pop(row);
    }
    e->population = pop;
    e->generation = 0;
    tg_mark_all_rows(e);
}

/* Column sums of a vertical triple (above, self, below) for every x, then
 * neighbour count = colsum[x-1] + colsum[x] + colsum[x+1] - self. Bounded
 * stack: one 80-byte array plus scalars. */
void tg_step(tg_engine_t *e) {
    if (!e) return;
    const uint8_t(*src)[TG_ROW_BYTES] = e->cells[e->active];
    uint8_t(*dst)[TG_ROW_BYTES] = e->cells[e->active ^ 1u];
    const int torus = (e->boundary == TG_BOUNDARY_TORUS);
    uint8_t colsum[TG_GRID_W];
    uint32_t pop = 0;

    for (uint32_t y = 0; y < TG_GRID_H; y++) {
        const uint8_t *mid = src[y];
        const uint8_t *top = (y > 0) ? src[y - 1] : (torus ? src[TG_GRID_H - 1] : NULL);
        const uint8_t *bot = (y + 1 < TG_GRID_H) ? src[y + 1] : (torus ? src[0] : NULL);

        for (uint32_t x = 0; x < TG_GRID_W; x++) {
            uint8_t s = (uint8_t)tg_bit_get(mid, x);
            if (top) s = (uint8_t)(s + tg_bit_get(top, x));
            if (bot) s = (uint8_t)(s + tg_bit_get(bot, x));
            colsum[x] = s;
        }

        uint8_t *out = dst[y];
        uint8_t changed = 0;
        for (uint32_t b = 0; b < TG_ROW_BYTES; b++) out[b] = 0;
        for (uint32_t x = 0; x < TG_GRID_W; x++) {
            uint8_t left = (x > 0) ? colsum[x - 1]
                                   : (torus ? colsum[TG_GRID_W - 1] : 0u);
            uint8_t right = (x + 1 < TG_GRID_W) ? colsum[x + 1]
                                                : (torus ? colsum[0] : 0u);
            uint8_t self = (uint8_t)tg_bit_get(mid, x);
            uint8_t n = (uint8_t)(left + colsum[x] + right - self); /* 0..8 */
            uint16_t mask = self ? e->rule.survival : e->rule.birth;
            uint8_t next = (uint8_t)((uint32_t)(mask >> n) & 1u);
            if (next) {
                tg_bit_set(out, x, 1);
                pop++;
            }
            changed |= (uint8_t)(next ^ self);
        }
        if (changed) tg_mark_row(e, y);
    }

    e->active ^= 1u;
    e->population = pop;
    if (e->generation != UINT32_MAX) e->generation++;
}

uint32_t tg_generation(const tg_engine_t *e) { return e ? e->generation : 0; }
uint32_t tg_population(const tg_engine_t *e) { return e ? e->population : 0; }

int tg_row_changed(const tg_engine_t *e, uint32_t y) {
    if (!e || y >= TG_GRID_H) return 1;
    return (int)((uint32_t)(e->row_changed[y >> 3] >> (y & 7u)) & 1u);
}

void tg_changed_reset(tg_engine_t *e) {
    if (!e) return;
    tg_bytes_zero(e->row_changed, sizeof e->row_changed);
}

uint32_t tg_hash(const tg_engine_t *e) {
    if (!e) return 0;
    uint32_t h = 2166136261u; /* FNV offset basis */
    const uint8_t(*rows)[TG_ROW_BYTES] = e->cells[e->active];
    for (uint32_t y = 0; y < TG_GRID_H; y++) {
        for (uint32_t b = 0; b < TG_ROW_BYTES; b++) {
            h ^= rows[y][b];
            h *= 16777619u; /* FNV prime */
        }
    }
    return h;
}
