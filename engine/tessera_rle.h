/*
 * tessera_rle.h — bounded Life RLE interchange for TesseraGrid Pico.
 *
 * Implements a documented subset of the standard run-length-encoded
 * pattern format used by Golly, LifeWiki and desktop TesseraGrid:
 *
 *   - optional `#` comment lines;
 *   - optional header `x = W, y = H[, rule = Bmm/Snn]` (W, H <= 80);
 *   - body tokens: run counts, `b`/`.` (dead), `o`/`A` (alive, state 1),
 *     `$` (end of row), `!` (end of pattern); whitespace ignored;
 *   - multi-state RLE beyond state 1 (`B`..`X`) is rejected, not misread.
 *
 * Parsing is two-pass: a document is fully validated against the grid and
 * run bounds before a single cell is written, so a malformed file never
 * leaves the engine half-loaded. Freestanding C11, no libc, no division.
 *
 * Copyright (c) 2026 Honey Badger Universe LLC. GPLv3; see LICENSE.
 */
#ifndef TESSERA_RLE_H
#define TESSERA_RLE_H

#include "tessera_engine.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Hard caps, independent of caller buffer sizes. */
#define TG_RLE_MAX_INPUT 3072u  /* bytes of RLE text accepted           */
#define TG_RLE_MAX_RUN TG_CELL_COUNT /* largest single run count        */

typedef enum {
    TG_RLE_OK = 0,
    TG_RLE_E_ARGS = -1,      /* NULL pointers / zero capacity           */
    TG_RLE_E_INPUT_LEN = -2, /* input longer than TG_RLE_MAX_INPUT      */
    TG_RLE_E_SYNTAX = -3,    /* unexpected character or malformed header */
    TG_RLE_E_TRUNCATED = -4, /* no terminating '!'                      */
    TG_RLE_E_TOOBIG = -5,    /* pattern exceeds the 80x80 grid          */
    TG_RLE_E_RUN = -6,       /* run count zero or above TG_RLE_MAX_RUN  */
    TG_RLE_E_MULTISTATE = -7,/* states 2..24 are not supported          */
    TG_RLE_E_RULE = -8,      /* unparseable rule string                 */
    TG_RLE_E_NOMEM = -9      /* output buffer too small                 */
} tg_rle_status_t;

/* Parse `text[0..len)` and, when fully valid, clear the engine, centre the
 * pattern, apply the header rule if present, and reset generation. On any
 * error the engine is left exactly as it was. */
tg_rle_status_t tg_rle_load(tg_engine_t *e, const char *text, uint32_t len);

/* Encode the live cells (bounding box) plus the current rule into `out`.
 * Writes a NUL terminator. Returns the text length (excluding NUL) via
 * *out_len. Empty grids encode as `x = 0, y = 0, rule = ...\n!`. */
tg_rle_status_t tg_rle_save(const tg_engine_t *e, char *out, uint32_t capacity,
                            uint32_t *out_len);

/* Parse a `B../S..` rule string (case-insensitive) into masks.
 * Returns TG_RLE_OK or TG_RLE_E_RULE. */
tg_rle_status_t tg_rle_parse_rule(const char *s, uint32_t len, tg_rule_t *out);

#ifdef __cplusplus
}
#endif

#endif /* TESSERA_RLE_H */
