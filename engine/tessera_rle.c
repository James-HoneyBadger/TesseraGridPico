/*
 * tessera_rle.c — bounded Life RLE interchange implementation.
 *
 * Copyright (c) 2026 Honey Badger Universe LLC. GPLv3; see LICENSE.
 */
#include "tessera_rle.h"

/* ---- Character helpers (no libc) ---------------------------------------- */

static int rle_is_space(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\v' || c == '\f';
}

static int rle_is_digit(char c) { return c >= '0' && c <= '9'; }

static char rle_lower(char c) {
    return (c >= 'A' && c <= 'Z') ? (char)(c + ('a' - 'A')) : c;
}

/* ---- Rule strings --------------------------------------------------------- */

tg_rle_status_t tg_rle_parse_rule(const char *s, uint32_t len, tg_rule_t *out) {
    if (!s || !out) return TG_RLE_E_RULE;
    uint32_t i = 0;
    uint16_t birth = 0, survival = 0;
    while (i < len && rle_is_space(s[i])) i++;
    if (i >= len || rle_lower(s[i]) != 'b') return TG_RLE_E_RULE;
    i++;
    while (i < len && rle_is_digit(s[i])) {
        uint32_t d = (uint32_t)(s[i] - '0');
        if (d > 8u) return TG_RLE_E_RULE;
        birth |= (uint16_t)(1u << d);
        i++;
    }
    if (i >= len || s[i] != '/') return TG_RLE_E_RULE;
    i++;
    if (i >= len || rle_lower(s[i]) != 's') return TG_RLE_E_RULE;
    i++;
    while (i < len && rle_is_digit(s[i])) {
        uint32_t d = (uint32_t)(s[i] - '0');
        if (d > 8u) return TG_RLE_E_RULE;
        survival |= (uint16_t)(1u << d);
        i++;
    }
    while (i < len && rle_is_space(s[i])) i++;
    if (i != len) return TG_RLE_E_RULE;
    out->birth = birth;
    out->survival = survival;
    return TG_RLE_OK;
}

/* ---- Parsing ----------------------------------------------------------------- */

typedef struct {
    uint32_t width, height;  /* declared extent, 0 when absent */
    int has_rule;
    tg_rule_t rule;
    uint32_t body;           /* offset where the body starts */
} rle_header_t;

/* Parse `#` comments and the optional `x = …` header line. */
static tg_rle_status_t rle_parse_header(const char *text, uint32_t len,
                                        rle_header_t *h) {
    uint32_t i = 0;
    h->width = 0;
    h->height = 0;
    h->has_rule = 0;
    for (;;) {
        while (i < len && rle_is_space(text[i])) i++;
        if (i < len && text[i] == '#') {
            while (i < len && text[i] != '\n') i++;
            continue;
        }
        break;
    }
    if (i < len && rle_lower(text[i]) == 'x') {
        /* Header line: x = W, y = H[, rule = ...] up to end of line. */
        uint32_t end = i;
        while (end < len && text[end] != '\n') end++;
        uint32_t j = i + 1u;
        while (j < end && rle_is_space(text[j])) j++;
        if (j >= end || text[j] != '=') return TG_RLE_E_SYNTAX;
        j++;
        while (j < end && rle_is_space(text[j])) j++;
        uint32_t w = 0, digits = 0;
        while (j < end && rle_is_digit(text[j])) {
            w = w * 10u + (uint32_t)(text[j] - '0');
            if (w > TG_CELL_COUNT) return TG_RLE_E_TOOBIG;
            digits++;
            j++;
        }
        if (!digits) return TG_RLE_E_SYNTAX;
        while (j < end && rle_is_space(text[j])) j++;
        if (j >= end || text[j] != ',') return TG_RLE_E_SYNTAX;
        j++;
        while (j < end && rle_is_space(text[j])) j++;
        if (j >= end || rle_lower(text[j]) != 'y') return TG_RLE_E_SYNTAX;
        j++;
        while (j < end && rle_is_space(text[j])) j++;
        if (j >= end || text[j] != '=') return TG_RLE_E_SYNTAX;
        j++;
        while (j < end && rle_is_space(text[j])) j++;
        uint32_t hh = 0;
        digits = 0;
        while (j < end && rle_is_digit(text[j])) {
            hh = hh * 10u + (uint32_t)(text[j] - '0');
            if (hh > TG_CELL_COUNT) return TG_RLE_E_TOOBIG;
            digits++;
            j++;
        }
        if (!digits) return TG_RLE_E_SYNTAX;
        if (w > TG_GRID_W || hh > TG_GRID_H) return TG_RLE_E_TOOBIG;
        h->width = w;
        h->height = hh;
        while (j < end && rle_is_space(text[j])) j++;
        if (j < end && text[j] == ',') {
            j++;
            while (j < end && rle_is_space(text[j])) j++;
            /* expect "rule" (case-insensitive) */
            static const char kw[4] = {'r', 'u', 'l', 'e'};
            for (uint32_t k = 0; k < 4u; k++) {
                if (j >= end || rle_lower(text[j]) != kw[k]) return TG_RLE_E_SYNTAX;
                j++;
            }
            while (j < end && rle_is_space(text[j])) j++;
            if (j >= end || text[j] != '=') return TG_RLE_E_SYNTAX;
            j++;
            while (j < end && rle_is_space(text[j])) j++;
            uint32_t rs = j;
            uint32_t re = end;
            while (re > rs && rle_is_space(text[re - 1u])) re--;
            if (tg_rle_parse_rule(text + rs, re - rs, &h->rule) != TG_RLE_OK)
                return TG_RLE_E_RULE;
            h->has_rule = 1;
        } else if (j < end) {
            return TG_RLE_E_SYNTAX;
        }
        i = end;
    }
    h->body = i;
    return TG_RLE_OK;
}

/* One body walk. When `apply` is nonzero the cells are written at
 * (ox, oy); otherwise only extent and syntax are checked and the maximum
 * extent is reported. */
static tg_rle_status_t rle_walk(const char *text, uint32_t len, uint32_t body,
                                tg_engine_t *e, int apply, uint32_t ox,
                                uint32_t oy, uint32_t *max_w, uint32_t *max_h) {
    uint32_t i = body;
    uint32_t x = 0, y = 0, w = 0, content_h = 0;
    int ended = 0;
    while (i < len) {
        char c = text[i];
        if (rle_is_space(c)) {
            i++;
            continue;
        }
        if (c == '#') { /* trailing comment lines are tolerated */
            while (i < len && text[i] != '\n') i++;
            continue;
        }
        if (c == '!') {
            ended = 1;
            break;
        }
        uint32_t run = 1;
        if (rle_is_digit(c)) {
            run = 0;
            uint32_t digits = 0;
            while (i < len && rle_is_digit(text[i])) {
                run = run * 10u + (uint32_t)(text[i] - '0');
                if (run > TG_RLE_MAX_RUN) return TG_RLE_E_RUN;
                digits++;
                i++;
            }
            if (!digits || run == 0) return TG_RLE_E_RUN;
            if (i >= len) return TG_RLE_E_TRUNCATED;
            c = text[i];
        }
        if (c == '$') {
            y += run;
            if (y > TG_GRID_H) return TG_RLE_E_TOOBIG;
            x = 0;
            i++;
            continue;
        }
        int alive;
        char lc = rle_lower(c);
        if (c == 'A') {
            alive = 1; /* multi-state state 1 == alive (desktop compat) */
        } else if (c >= 'B' && c <= 'X') {
            return TG_RLE_E_MULTISTATE;
        } else if (lc == 'b' || c == '.') {
            alive = 0;
        } else if (lc == 'o') {
            alive = 1;
        } else {
            return TG_RLE_E_SYNTAX;
        }
        if (x + run > TG_GRID_W || y >= TG_GRID_H) return TG_RLE_E_TOOBIG;
        if (apply && alive) {
            for (uint32_t k = 0; k < run; k++)
                tg_cell_set(e, ox + x + k, oy + y, 1);
        }
        x += run;
        if (x > w) w = x;
        content_h = y + 1u;
        i++;
    }
    if (!ended) return TG_RLE_E_TRUNCATED;
    if (max_w) *max_w = w;
    if (max_h) *max_h = content_h;
    return TG_RLE_OK;
}

tg_rle_status_t tg_rle_load(tg_engine_t *e, const char *text, uint32_t len) {
    if (!e || !text) return TG_RLE_E_ARGS;
    if (len > TG_RLE_MAX_INPUT) return TG_RLE_E_INPUT_LEN;

    rle_header_t h;
    tg_rle_status_t st = rle_parse_header(text, len, &h);
    if (st != TG_RLE_OK) return st;

    /* Pass 1: validate everything before touching the engine. */
    uint32_t w = 0, hh = 0;
    st = rle_walk(text, len, h.body, NULL, 0, 0, 0, &w, &hh);
    if (st != TG_RLE_OK) return st;
    if (h.width && w > h.width) {
        /* Content wider than the header claims: stay permissive like the
         * desktop parser as long as the grid itself can hold it. */
        if (w > TG_GRID_W) return TG_RLE_E_TOOBIG;
    }
    uint32_t use_w = (h.width > w) ? h.width : w;
    uint32_t use_h = (h.height > hh) ? h.height : hh;
    if (use_w > TG_GRID_W || use_h > TG_GRID_H) return TG_RLE_E_TOOBIG;

    /* Pass 2: apply. */
    tg_clear(e);
    if (h.has_rule) tg_set_rule(e, h.rule);
    uint32_t ox = (TG_GRID_W - use_w) >> 1;
    uint32_t oy = (TG_GRID_H - use_h) >> 1;
    (void)rle_walk(text, len, h.body, e, 1, ox, oy, NULL, NULL);
    return TG_RLE_OK;
}

/* ---- Encoding ------------------------------------------------------------------ */

/* Division-free unsigned decimal; returns characters written. */
static uint32_t rle_dec(uint32_t v, char *out) {
    static const uint32_t P10[10] = {1000000000u, 100000000u, 10000000u,
                                     1000000u,    100000u,    10000u,
                                     1000u,       100u,       10u,
                                     1u};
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
            out[n++] = (char)('0' + digit);
        }
    }
    return n;
}

typedef struct {
    char *out;
    uint32_t cap;
    uint32_t len;
    uint32_t line; /* characters on the current line */
    int overflow;
} rle_emit_t;

static void emit_raw(rle_emit_t *em, const char *s, uint32_t n) {
    if (em->overflow || em->len + n >= em->cap) {
        em->overflow = 1;
        return;
    }
    for (uint32_t i = 0; i < n; i++) em->out[em->len++] = s[i];
}

/* Emit one run token, wrapping body lines near 70 columns. */
static void emit_run(rle_emit_t *em, uint32_t run, char tag) {
    char buf[12];
    uint32_t n = 0;
    if (run > 1u) n = rle_dec(run, buf);
    buf[n++] = tag;
    if (em->line + n > 70u) {
        emit_raw(em, "\n", 1);
        em->line = 0;
    }
    emit_raw(em, buf, n);
    em->line += n;
}

static void emit_rule(rle_emit_t *em, tg_rule_t rule) {
    char buf[24];
    uint32_t n = 0;
    buf[n++] = 'B';
    for (uint32_t d = 0; d <= 8u; d++)
        if (rule.birth & (1u << d)) buf[n++] = (char)('0' + d);
    buf[n++] = '/';
    buf[n++] = 'S';
    for (uint32_t d = 0; d <= 8u; d++)
        if (rule.survival & (1u << d)) buf[n++] = (char)('0' + d);
    emit_raw(em, buf, n);
}

tg_rle_status_t tg_rle_save(const tg_engine_t *e, char *out, uint32_t capacity,
                            uint32_t *out_len) {
    if (!e || !out || capacity == 0 || !out_len) return TG_RLE_E_ARGS;

    /* Bounding box of live cells. */
    uint32_t min_x = TG_GRID_W, min_y = TG_GRID_H, max_x = 0, max_y = 0;
    int any = 0;
    for (uint32_t y = 0; y < TG_GRID_H; y++) {
        for (uint32_t x = 0; x < TG_GRID_W; x++) {
            if (!tg_cell_get(e, x, y)) continue;
            any = 1;
            if (x < min_x) min_x = x;
            if (x > max_x) max_x = x;
            if (y < min_y) min_y = y;
            if (y > max_y) max_y = y;
        }
    }

    rle_emit_t em = {out, capacity, 0, 0, 0};
    char num[12];

    emit_raw(&em, "x = ", 4);
    emit_raw(&em, num, any ? rle_dec(max_x - min_x + 1u, num) : rle_dec(0, num));
    emit_raw(&em, ", y = ", 6);
    emit_raw(&em, num, any ? rle_dec(max_y - min_y + 1u, num) : rle_dec(0, num));
    emit_raw(&em, ", rule = ", 9);
    emit_rule(&em, tg_get_rule(e));
    emit_raw(&em, "\n", 1);
    em.line = 0;

    if (any) {
        uint32_t pending_rows = 0; /* '$' runs waiting to be emitted */
        for (uint32_t y = min_y; y <= max_y; y++) {
            /* Live extent of this row (trailing dead cells are implicit). */
            uint32_t row_last = 0;
            int row_live = 0;
            for (uint32_t x = min_x; x <= max_x; x++) {
                if (tg_cell_get(e, x, y)) {
                    row_live = 1;
                    row_last = x;
                }
            }
            if (!row_live) {
                pending_rows++;
                continue;
            }
            if (y != min_y) pending_rows++;
            if (pending_rows) {
                emit_run(&em, pending_rows, '$');
                pending_rows = 0;
            }
            uint32_t run = 0;
            char tag = 0;
            for (uint32_t x = min_x; x <= row_last; x++) {
                char t = tg_cell_get(e, x, y) ? 'o' : 'b';
                if (t == tag) {
                    run++;
                } else {
                    if (tag) emit_run(&em, run, tag);
                    tag = t;
                    run = 1;
                }
            }
            if (tag) emit_run(&em, run, tag); /* trailing run is live */
        }
    }
    emit_raw(&em, "!", 1);
    if (em.overflow) return TG_RLE_E_NOMEM;
    out[em.len] = '\0';
    *out_len = em.len;
    return TG_RLE_OK;
}
