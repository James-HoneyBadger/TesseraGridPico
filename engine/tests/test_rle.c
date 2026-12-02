/*
 * test_rle.c — host tests for the bounded RLE interchange module.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tessera_rle.h"

static int g_failures;
static int g_checks;

#define CHECK(cond)                                                         \
    do {                                                                    \
        g_checks++;                                                         \
        if (!(cond)) {                                                      \
            g_failures++;                                                   \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        }                                                                   \
    } while (0)

static tg_engine_t E;
static char BUF[TG_RLE_MAX_INPUT + 64];

/* Canonical vectors taken from the desktop TesseraGrid test-suite format. */
static const char GLIDER_RLE[] =
    "#N Glider\nx = 3, y = 3, rule = B3/S23\nbo$2bo$3o!";
static const char DOTS_RLE[] = /* multi-state '.' and 'A' subset */
    "x = 4, y = 4, rule = B3/S23\n2$2.A$!";

static void test_parse_glider(void) {
    CHECK(tg_rle_load(&E, GLIDER_RLE, (uint32_t)strlen(GLIDER_RLE)) == TG_RLE_OK);
    CHECK(tg_population(&E) == 5);
    tg_rule_t r = tg_get_rule(&E);
    CHECK(r.birth == (1u << 3) && r.survival == ((1u << 2) | (1u << 3)));
    /* Centred at (38..40, 38..40): same shape as the engine test glider. */
    uint32_t ox = (TG_GRID_W - 3u) / 2u, oy = (TG_GRID_H - 3u) / 2u;
    CHECK(tg_cell_get(&E, ox + 1, oy + 0));
    CHECK(tg_cell_get(&E, ox + 2, oy + 1));
    CHECK(tg_cell_get(&E, ox + 0, oy + 2));
    CHECK(tg_cell_get(&E, ox + 1, oy + 2));
    CHECK(tg_cell_get(&E, ox + 2, oy + 2));
    /* It still behaves as a glider. */
    uint32_t h0 = tg_hash(&E);
    for (int i = 0; i < 4; i++) tg_step(&E);
    CHECK(tg_hash(&E) != h0);
    CHECK(tg_population(&E) == 5);
}

static void test_parse_no_header(void) {
    tg_init(&E, TG_RULE_HIGHLIFE, TG_BOUNDARY_FINITE);
    const char *src = "bo$2bo$3o!";
    CHECK(tg_rle_load(&E, src, (uint32_t)strlen(src)) == TG_RLE_OK);
    CHECK(tg_population(&E) == 5);
    /* No rule in the document: engine rule preserved. */
    tg_rule_t r = tg_get_rule(&E);
    CHECK(r.birth == ((1u << 3) | (1u << 6)));
}

static void test_parse_multistate_subset(void) {
    CHECK(tg_rle_load(&E, DOTS_RLE, (uint32_t)strlen(DOTS_RLE)) == TG_RLE_OK);
    CHECK(tg_population(&E) == 1);
    /* State >= 2 is rejected, not misread. */
    const char *bad = "x = 2, y = 1, rule = B3/S23\nBo!";
    uint32_t before = tg_hash(&E);
    CHECK(tg_rle_load(&E, bad, (uint32_t)strlen(bad)) == TG_RLE_E_MULTISTATE);
    CHECK(tg_hash(&E) == before); /* engine untouched on failure */
}

static void test_rule_parse(void) {
    tg_rule_t r;
    CHECK(tg_rle_parse_rule("B3/S23", 6, &r) == TG_RLE_OK);
    CHECK(r.birth == (1u << 3) && r.survival == ((1u << 2) | (1u << 3)));
    CHECK(tg_rle_parse_rule("b36/s23", 7, &r) == TG_RLE_OK);
    CHECK(r.birth == ((1u << 3) | (1u << 6)));
    CHECK(tg_rle_parse_rule("B2/S", 4, &r) == TG_RLE_OK);
    CHECK(r.birth == (1u << 2) && r.survival == 0);
    CHECK(tg_rle_parse_rule("B9/S23", 6, &r) == TG_RLE_E_RULE);
    CHECK(tg_rle_parse_rule("3/23", 4, &r) == TG_RLE_E_RULE);
    CHECK(tg_rle_parse_rule("B3S23", 5, &r) == TG_RLE_E_RULE);
    CHECK(tg_rle_parse_rule("", 0, &r) == TG_RLE_E_RULE);
}

static void test_round_trip(void) {
    /* Acorn: long-lived methuselah. */
    const char *acorn = "x = 7, y = 3, rule = B3/S23\nbo5b$3bo3b$2o2b3o!";
    CHECK(tg_rle_load(&E, acorn, (uint32_t)strlen(acorn)) == TG_RLE_OK);
    CHECK(tg_population(&E) == 7);
    uint32_t h0 = tg_hash(&E);

    uint32_t len = 0;
    CHECK(tg_rle_save(&E, BUF, sizeof BUF, &len) == TG_RLE_OK);
    CHECK(len > 0 && len == strlen(BUF));
    CHECK(strncmp(BUF, "x = 7, y = 3, rule = B3/S23\n", 28) == 0);

    tg_clear(&E);
    CHECK(tg_population(&E) == 0);
    CHECK(tg_rle_load(&E, BUF, len) == TG_RLE_OK);
    CHECK(tg_hash(&E) == h0);
    CHECK(tg_population(&E) == 7);
}

static void test_round_trip_rule_metadata(void) {
    tg_init(&E, TG_RULE_SEEDS, TG_BOUNDARY_TORUS);
    tg_cell_set(&E, 10, 10, 1);
    tg_cell_set(&E, 11, 10, 1);
    uint32_t len = 0;
    CHECK(tg_rle_save(&E, BUF, sizeof BUF, &len) == TG_RLE_OK);
    CHECK(strstr(BUF, "rule = B2/S\n") != NULL);
    tg_init(&E, TG_RULE_LIFE, TG_BOUNDARY_TORUS);
    CHECK(tg_rle_load(&E, BUF, len) == TG_RLE_OK);
    tg_rule_t r = tg_get_rule(&E);
    CHECK(r.birth == (1u << 2) && r.survival == 0); /* Seeds restored */
}

static void test_desktop_direction(void) {
    /* Emit, then re-parse what we emitted (both directions through the
     * shared dialect). Gosper gun from the canonical LifeWiki RLE. */
    const char *gun =
        "#N Gosper glider gun\n"
        "x = 36, y = 9, rule = B3/S23\n"
        "24bo$22bobo$12b2o6b2o12b2o$11bo3bo4b2o12b2o$2o8bo5bo3b2o$2o8bo3bob2o4"
        "bobo$10bo5bo7bo$11bo3bo$12b2o!";
    CHECK(tg_rle_load(&E, gun, (uint32_t)strlen(gun)) == TG_RLE_OK);
    CHECK(tg_population(&E) == 36);
    uint32_t h0 = tg_hash(&E);
    uint32_t len = 0;
    CHECK(tg_rle_save(&E, BUF, sizeof BUF, &len) == TG_RLE_OK);
    tg_clear(&E);
    CHECK(tg_rle_load(&E, BUF, len) == TG_RLE_OK);
    CHECK(tg_hash(&E) == h0);

    /* The gun actually fires: 30 generations grow the population. */
    for (int i = 0; i < 120; i++) tg_step(&E);
    CHECK(tg_population(&E) > 36);
}

static void test_empty_grid_save(void) {
    tg_init(&E, TG_RULE_LIFE, TG_BOUNDARY_TORUS);
    uint32_t len = 0;
    CHECK(tg_rle_save(&E, BUF, sizeof BUF, &len) == TG_RLE_OK);
    CHECK(strcmp(BUF, "x = 0, y = 0, rule = B3/S23\n!") == 0);
    CHECK(tg_rle_load(&E, BUF, len) == TG_RLE_OK);
    CHECK(tg_population(&E) == 0);
}

static void test_malformed_rejected(void) {
    tg_rle_load(&E, GLIDER_RLE, (uint32_t)strlen(GLIDER_RLE));
    uint32_t before = tg_hash(&E);

    static const struct {
        const char *src;
        tg_rle_status_t want;
    } cases[] = {
        {"x = 3, y = 3, rule = B3/S23\n2000000000o!", TG_RLE_E_RUN},
        {"x = 3, y = 3, rule = B3/S23\nbo$2bo$3o", TG_RLE_E_TRUNCATED},
        {"x = 300, y = 3, rule = B3/S23\n3o!", TG_RLE_E_TOOBIG},
        {"x = 3, y = 300, rule = B3/S23\n3o!", TG_RLE_E_TOOBIG},
        {"x = 3, y = 3, rule = B9/S23\n3o!", TG_RLE_E_RULE},
        {"x = 3, y = 3, rule = B3/S23\n3z!", TG_RLE_E_SYNTAX},
        {"x = 3, y = 3\n0o!", TG_RLE_E_RUN},
        {"x = , y = 3\n3o!", TG_RLE_E_SYNTAX},
        {"x = 3 y = 3\n3o!", TG_RLE_E_SYNTAX},
        {"81o!", TG_RLE_E_TOOBIG},
        {"81$!", TG_RLE_E_TOOBIG},
        {"", TG_RLE_E_TRUNCATED},
        {"# only a comment\n", TG_RLE_E_TRUNCATED},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        tg_rle_status_t got =
            tg_rle_load(&E, cases[i].src, (uint32_t)strlen(cases[i].src));
        if (got != cases[i].want) {
            fprintf(stderr, "case %zu: got %d want %d\n", i, got, cases[i].want);
        }
        CHECK(got == cases[i].want);
        CHECK(tg_hash(&E) == before); /* engine untouched by every reject */
    }

    /* Oversized input. */
    memset(BUF, 'b', sizeof BUF);
    CHECK(tg_rle_load(&E, BUF, TG_RLE_MAX_INPUT + 1u) == TG_RLE_E_INPUT_LEN);
    CHECK(tg_rle_load(NULL, "x!", 2) == TG_RLE_E_ARGS);
    CHECK(tg_rle_load(&E, NULL, 2) == TG_RLE_E_ARGS);
    CHECK(tg_hash(&E) == before);
}

static void test_bounds_exact(void) {
    /* Exactly 80x80 is accepted. */
    char doc[512];
    int n = snprintf(doc, sizeof doc, "x = 80, y = 80, rule = B3/S23\n");
    /* One live cell top-left, one bottom-right: o78b o at row 0? Simplest:
     * o! then 79$ then 79b o. */
    n += snprintf(doc + n, sizeof doc - (size_t)n, "o79$79bo!");
    CHECK(tg_rle_load(&E, doc, (uint32_t)n) == TG_RLE_OK);
    CHECK(tg_population(&E) == 2);
    CHECK(tg_cell_get(&E, 0, 0));
    CHECK(tg_cell_get(&E, 79, 79));

    /* 81 columns and 81 rows are rejected. */
    const char *wide = "x = 3, y = 1, rule = B3/S23\n80bo!";
    CHECK(tg_rle_load(&E, wide, (uint32_t)strlen(wide)) == TG_RLE_E_TOOBIG);
    const char *tall = "o80$o!";
    CHECK(tg_rle_load(&E, tall, (uint32_t)strlen(tall)) == TG_RLE_E_TOOBIG);
}

static void test_save_buffer_too_small(void) {
    tg_rle_load(&E, GLIDER_RLE, (uint32_t)strlen(GLIDER_RLE));
    uint32_t len = 0;
    CHECK(tg_rle_save(&E, BUF, 8, &len) == TG_RLE_E_NOMEM);
    CHECK(tg_rle_save(&E, NULL, 100, &len) == TG_RLE_E_ARGS);
    /* Dense checkerboard exceeds any small buffer but must not overflow. */
    tg_init(&E, TG_RULE_LIFE, TG_BOUNDARY_TORUS);
    for (uint32_t y = 0; y < TG_GRID_H; y++)
        for (uint32_t x = (y & 1u); x < TG_GRID_W; x += 2u)
            tg_cell_set(&E, x, y, 1);
    char small[256];
    CHECK(tg_rle_save(&E, small, sizeof small, &len) == TG_RLE_E_NOMEM);
}

static uint32_t fuzz_rng = 0xC0FFEEu;
static uint32_t fuzz_rand(void) {
    fuzz_rng ^= fuzz_rng << 13;
    fuzz_rng ^= fuzz_rng >> 17;
    fuzz_rng ^= fuzz_rng << 5;
    return fuzz_rng;
}

static void test_fuzz_never_crashes(void) {
    /* Deterministic byte soup: the parser must accept or reject without
     * memory errors (run under ASan/UBSan). Mix fully random bytes with
     * RLE-alphabet-biased documents for depth. */
    static const char alpha[] = "0123456789bo$!.A#xy=, \nB/S";
    char doc[600];
    int survived = 1;
    for (int iter = 0; iter < 4000; iter++) {
        uint32_t len = fuzz_rand() & 0x1FFu;
        int biased = iter & 1;
        for (uint32_t i = 0; i < len; i++) {
            uint32_t r = fuzz_rand();
            doc[i] = biased ? alpha[r % (sizeof alpha - 1)] : (char)r;
        }
        tg_rle_status_t st = tg_rle_load(&E, doc, len);
        if (st == TG_RLE_OK) {
            /* A valid random document must still leave a legal grid. */
            if (tg_population(&E) > TG_CELL_COUNT) survived = 0;
        }
    }
    CHECK(survived);
}

int main(void) {
    test_parse_glider();
    test_parse_no_header();
    test_parse_multistate_subset();
    test_rule_parse();
    test_round_trip();
    test_round_trip_rule_metadata();
    test_desktop_direction();
    test_empty_grid_save();
    test_malformed_rejected();
    test_bounds_exact();
    test_save_buffer_too_small();
    test_fuzz_never_crashes();

    printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
