/*
 * tessera_engine.h — portable cellular automata engine for TesseraGrid Pico.
 *
 * Freestanding C11: depends only on <stdint.h> and <stddef.h>. No heap, no
 * floating point, no recursion, no libc calls. All state lives in a
 * caller-provided tg_engine_t; the step path performs no allocation.
 *
 * Copyright (c) 2026 Honey Badger Universe LLC. GPLv3; see LICENSE.
 * Rule-mask representation follows desktop TesseraGrid (MIT), reimplemented.
 */
#ifndef TESSERA_ENGINE_H
#define TESSERA_ENGINE_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Grid dimensions. 80x80 divides the PicoCalc 320x320 panel at 4/3/2 px per
 * cell and bit-packs to 800 bytes per buffer. */
#define TG_GRID_W 80u
#define TG_GRID_H 80u
#define TG_ROW_BYTES ((TG_GRID_W + 7u) / 8u) /* 10 */
#define TG_CELL_COUNT (TG_GRID_W * TG_GRID_H) /* 6400 */

/* A rule is a pair of neighbour-count bitmasks: bit n set in `birth` means a
 * dead cell with exactly n live neighbours becomes alive; bit n set in
 * `survival` means a live cell with n neighbours stays alive. Only bits 0..8
 * are meaningful; constructors mask out the rest. */
typedef struct {
    uint16_t birth;
    uint16_t survival;
} tg_rule_t;

#define TG_RULE_MASK_VALID 0x01FFu /* neighbour counts 0..8 */

/* Built-in rules. */
#define TG_RULE_LIFE ((tg_rule_t){ (uint16_t)(1u << 3), (uint16_t)((1u << 2) | (1u << 3)) })
#define TG_RULE_HIGHLIFE ((tg_rule_t){ (uint16_t)((1u << 3) | (1u << 6)), (uint16_t)((1u << 2) | (1u << 3)) })
#define TG_RULE_SEEDS ((tg_rule_t){ (uint16_t)(1u << 2), 0u })

typedef enum {
    TG_BOUNDARY_FINITE = 0, /* cells beyond the edge are permanently dead */
    TG_BOUNDARY_TORUS = 1   /* edges wrap to the opposite side */
} tg_boundary_t;

typedef struct {
    uint8_t cells[2][TG_GRID_H][TG_ROW_BYTES]; /* double buffer, 1 bit/cell */
    uint8_t active;                            /* buffer currently visible */
    tg_rule_t rule;
    uint8_t boundary;                          /* tg_boundary_t */
    uint32_t generation;                       /* saturates at UINT32_MAX */
    uint32_t population;                       /* live cells, <= 6400 */
    uint32_t rng;                              /* xorshift32 state, never 0 */
    uint8_t row_changed[(TG_GRID_H + 7u) / 8u]; /* rows touched since clear */
} tg_engine_t;

/* Initialize to an empty grid with the given rule and boundary. Invalid rule
 * bits are masked; an empty birth+survival rule is accepted (everything
 * dies). */
void tg_init(tg_engine_t *e, tg_rule_t rule, tg_boundary_t boundary);

/* Replace the rule (bits above 8 masked out). Returns 0, or -1 if e is NULL. */
int tg_set_rule(tg_engine_t *e, tg_rule_t rule);
tg_rule_t tg_get_rule(const tg_engine_t *e);

int tg_set_boundary(tg_engine_t *e, tg_boundary_t boundary);
tg_boundary_t tg_get_boundary(const tg_engine_t *e);

/* Kill every cell and reset generation to 0. Keeps rule/boundary/RNG. */
void tg_clear(tg_engine_t *e);

/* Cell operations. x in [0, TG_GRID_W), y in [0, TG_GRID_H). Out-of-bounds
 * coordinates are rejected: setters return -1 and change nothing, tg_cell_get
 * returns 0. */
int tg_cell_set(tg_engine_t *e, uint32_t x, uint32_t y, int alive);
int tg_cell_toggle(tg_engine_t *e, uint32_t x, uint32_t y);
int tg_cell_get(const tg_engine_t *e, uint32_t x, uint32_t y);

/* Deterministic random fill: identical (seed, density) always produces the
 * identical grid. density_pct is clamped to [0, 100]. Resets generation. */
void tg_randomize(tg_engine_t *e, uint32_t seed, uint32_t density_pct);

/* Advance one generation. No allocation, no floating point; bounded stack
 * (~200 bytes). Updates population and the changed-row bitmap. */
void tg_step(tg_engine_t *e);

uint32_t tg_generation(const tg_engine_t *e);
uint32_t tg_population(const tg_engine_t *e);

/* Changed-row tracking for dirty rendering: tg_row_changed reports whether
 * row y changed since the last tg_changed_reset (edits and steps both mark
 * rows). Out-of-range y reports 1 so a buggy caller over-draws instead of
 * under-drawing. */
int tg_row_changed(const tg_engine_t *e, uint32_t y);
void tg_changed_reset(tg_engine_t *e);

/* FNV-1a hash of the live grid, for reproducibility tests and stagnation
 * detection. */
uint32_t tg_hash(const tg_engine_t *e);

#ifdef __cplusplus
}
#endif

#endif /* TESSERA_ENGINE_H */
