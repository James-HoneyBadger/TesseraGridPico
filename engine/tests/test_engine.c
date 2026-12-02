/*
 * test_engine.c — host test suite for the portable TesseraGrid engine.
 *
 * Native host (ARM64 Fedora) tests; results are engine correctness evidence
 * only, never Pico hardware validation.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tessera_engine.h"

static int g_failures;
static int g_checks;

#define CHECK(cond)                                                          \
    do {                                                                     \
        g_checks++;                                                          \
        if (!(cond)) {                                                       \
            g_failures++;                                                    \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);  \
        }                                                                    \
    } while (0)

static tg_engine_t E; /* large; keep off the stack */

static void place(const uint8_t (*pts)[2], size_t n, uint32_t ox, uint32_t oy) {
    for (size_t i = 0; i < n; i++)
        CHECK(tg_cell_set(&E, ox + pts[i][0], oy + pts[i][1], 1) == 0);
}

static uint32_t count_alive(void) {
    uint32_t n = 0;
    for (uint32_t y = 0; y < TG_GRID_H; y++)
        for (uint32_t x = 0; x < TG_GRID_W; x++) n += (uint32_t)tg_cell_get(&E, x, y);
    return n;
}

/* --- still life: block ---------------------------------------------------- */
static void test_block(void) {
    static const uint8_t block[][2] = {{0, 0}, {1, 0}, {0, 1}, {1, 1}};
    tg_init(&E, TG_RULE_LIFE, TG_BOUNDARY_FINITE);
    place(block, 4, 10, 10);
    uint32_t h0 = tg_hash(&E);
    for (int i = 0; i < 8; i++) tg_step(&E);
    CHECK(tg_hash(&E) == h0);
    CHECK(tg_population(&E) == 4);
    CHECK(tg_generation(&E) == 8);
}

/* --- oscillators: blinker, toad, beacon ----------------------------------- */
static void test_blinker(void) {
    static const uint8_t blinker[][2] = {{0, 1}, {1, 1}, {2, 1}};
    tg_init(&E, TG_RULE_LIFE, TG_BOUNDARY_FINITE);
    place(blinker, 3, 20, 20);
    uint32_t h0 = tg_hash(&E);
    tg_step(&E);
    uint32_t h1 = tg_hash(&E);
    CHECK(h1 != h0);
    /* vertical phase */
    CHECK(tg_cell_get(&E, 21, 20) && tg_cell_get(&E, 21, 21) && tg_cell_get(&E, 21, 22));
    tg_step(&E);
    CHECK(tg_hash(&E) == h0);
    CHECK(tg_population(&E) == 3);
}

static void test_toad(void) {
    static const uint8_t toad[][2] = {{1, 0}, {2, 0}, {3, 0}, {0, 1}, {1, 1}, {2, 1}};
    tg_init(&E, TG_RULE_LIFE, TG_BOUNDARY_FINITE);
    place(toad, 6, 30, 30);
    uint32_t h0 = tg_hash(&E);
    tg_step(&E);
    CHECK(tg_hash(&E) != h0);
    tg_step(&E);
    CHECK(tg_hash(&E) == h0);
    CHECK(tg_population(&E) == 6);
}

static void test_beacon(void) {
    static const uint8_t beacon[][2] = {{0, 0}, {1, 0}, {0, 1}, {3, 2}, {2, 3}, {3, 3}};
    tg_init(&E, TG_RULE_LIFE, TG_BOUNDARY_FINITE);
    place(beacon, 6, 40, 40);
    uint32_t h0 = tg_hash(&E);
    tg_step(&E);
    CHECK(tg_hash(&E) != h0);
    tg_step(&E);
    CHECK(tg_hash(&E) == h0);
}

/* --- glider translation ---------------------------------------------------- */
static const uint8_t GLIDER[][2] = {{1, 0}, {2, 1}, {0, 2}, {1, 2}, {2, 2}};

static void test_glider_translates(void) {
    tg_init(&E, TG_RULE_LIFE, TG_BOUNDARY_TORUS);
    place(GLIDER, 5, 10, 10);
    for (int i = 0; i < 4; i++) tg_step(&E);
    /* After 4 generations a glider moves (+1,+1). */
    tg_engine_t ref;
    tg_init(&ref, TG_RULE_LIFE, TG_BOUNDARY_TORUS);
    for (size_t i = 0; i < 5; i++)
        tg_cell_set(&ref, 11 + GLIDER[i][0], 11 + GLIDER[i][1], 1);
    CHECK(tg_hash(&E) == tg_hash(&ref));
    CHECK(tg_population(&E) == 5);
}

static void test_glider_wraps_torus(void) {
    tg_init(&E, TG_RULE_LIFE, TG_BOUNDARY_TORUS);
    place(GLIDER, 5, TG_GRID_W - 5, TG_GRID_H - 5);
    /* 4*TG_GRID_W generations translate the glider by (W, W) == identity on
     * the torus. */
    for (uint32_t i = 0; i < 4u * TG_GRID_W; i++) tg_step(&E);
    tg_engine_t ref;
    tg_init(&ref, TG_RULE_LIFE, TG_BOUNDARY_TORUS);
    for (size_t i = 0; i < 5; i++)
        tg_cell_set(&ref, TG_GRID_W - 5 + GLIDER[i][0], TG_GRID_H - 5 + GLIDER[i][1], 1);
    CHECK(tg_hash(&E) == tg_hash(&ref));
    CHECK(tg_population(&E) == 5);
}

static void test_glider_dies_finite(void) {
    tg_init(&E, TG_RULE_LIFE, TG_BOUNDARY_FINITE);
    place(GLIDER, 5, TG_GRID_W - 4, TG_GRID_H - 4);
    /* On a finite board the glider crashes into the corner and settles into
     * a small still life or dies; it must never leave the grid or wrap. */
    for (int i = 0; i < 40; i++) tg_step(&E);
    uint32_t h = tg_hash(&E);
    tg_step(&E);
    CHECK(tg_hash(&E) == h); /* settled (still life or empty) */
    CHECK(tg_population(&E) <= 8);
}

/* --- boundaries differ ------------------------------------------------------ */
static void test_boundary_modes_differ(void) {
    static const uint8_t edge_blinker[][2] = {{0, 0}, {0, 1}, {0, 2}};
    tg_init(&E, TG_RULE_LIFE, TG_BOUNDARY_FINITE);
    place(edge_blinker, 3, 0, 20);
    tg_step(&E);
    uint32_t finite_hash = tg_hash(&E);
    uint32_t finite_pop = tg_population(&E);

    tg_init(&E, TG_RULE_LIFE, TG_BOUNDARY_TORUS);
    place(edge_blinker, 3, 0, 20);
    tg_step(&E);
    CHECK(tg_hash(&E) != finite_hash);
    /* On the torus the horizontal phase wraps to column 79. */
    CHECK(tg_cell_get(&E, TG_GRID_W - 1, 21));
    CHECK(tg_population(&E) == 3);
    /* On the finite board the off-grid birth is lost. */
    CHECK(finite_pop == 2);
}

/* --- population and edit operations ---------------------------------------- */
static void test_population_tracking(void) {
    tg_init(&E, TG_RULE_LIFE, TG_BOUNDARY_FINITE);
    CHECK(tg_population(&E) == 0);
    CHECK(tg_cell_set(&E, 5, 5, 1) == 0 && tg_population(&E) == 1);
    CHECK(tg_cell_set(&E, 5, 5, 1) == 0 && tg_population(&E) == 1); /* idempotent */
    CHECK(tg_cell_toggle(&E, 5, 5) == 0 && tg_population(&E) == 0);
    CHECK(tg_cell_toggle(&E, 5, 5) == 0 && tg_population(&E) == 1);
    CHECK(tg_population(&E) == count_alive());
    tg_clear(&E);
    CHECK(tg_population(&E) == 0 && tg_generation(&E) == 0);
}

static void test_out_of_bounds_rejected(void) {
    tg_init(&E, TG_RULE_LIFE, TG_BOUNDARY_TORUS);
    CHECK(tg_cell_set(&E, TG_GRID_W, 0, 1) == -1);
    CHECK(tg_cell_set(&E, 0, TG_GRID_H, 1) == -1);
    CHECK(tg_cell_set(&E, 0xFFFFFFFFu, 0xFFFFFFFFu, 1) == -1);
    CHECK(tg_cell_toggle(&E, TG_GRID_W, TG_GRID_H) == -1);
    CHECK(tg_cell_get(&E, TG_GRID_W, 0) == 0);
    CHECK(tg_population(&E) == 0);
    CHECK(tg_cell_set(NULL, 0, 0, 1) == -1);
    CHECK(tg_cell_get(NULL, 0, 0) == 0);
    tg_step(NULL); /* must not crash */
}

/* --- reproducibility --------------------------------------------------------- */
static void test_reproducible_random(void) {
    tg_init(&E, TG_RULE_LIFE, TG_BOUNDARY_TORUS);
    tg_randomize(&E, 12345u, 35u);
    uint32_t pop0 = tg_population(&E);
    CHECK(pop0 > 0 && pop0 < TG_CELL_COUNT);
    CHECK(pop0 == count_alive());
    for (int i = 0; i < 50; i++) tg_step(&E);
    uint32_t h_run1 = tg_hash(&E);

    tg_randomize(&E, 12345u, 35u);
    CHECK(tg_population(&E) == pop0);
    for (int i = 0; i < 50; i++) tg_step(&E);
    CHECK(tg_hash(&E) == h_run1);

    tg_randomize(&E, 54321u, 35u);
    for (int i = 0; i < 50; i++) tg_step(&E);
    CHECK(tg_hash(&E) != h_run1);

    /* density extremes */
    tg_randomize(&E, 7u, 0u);
    CHECK(tg_population(&E) == 0);
    tg_randomize(&E, 7u, 100u);
    CHECK(tg_population(&E) == TG_CELL_COUNT);
    tg_randomize(&E, 7u, 1000u); /* clamped to 100 */
    CHECK(tg_population(&E) == TG_CELL_COUNT);
    tg_randomize(&E, 0u, 50u); /* zero seed accepted */
    CHECK(tg_population(&E) > 0);
}

/* --- extinction ----------------------------------------------------------------- */
static void test_extinction(void) {
    tg_init(&E, TG_RULE_LIFE, TG_BOUNDARY_FINITE);
    CHECK(tg_cell_set(&E, 40, 40, 1) == 0);
    tg_step(&E);
    CHECK(tg_population(&E) == 0);
    for (int i = 0; i < 10; i++) tg_step(&E);
    CHECK(tg_population(&E) == 0);
    CHECK(tg_generation(&E) == 11);
}

/* --- alternate rules --------------------------------------------------------------- */
static void test_highlife_b6_birth(void) {
    /* A dead centre cell with exactly 6 live neighbours: born in HighLife
     * (B36), not in Life (B3). */
    static const uint8_t six[][2] = {{0, 0}, {1, 0}, {2, 0}, {0, 1}, {2, 1}, {0, 2}};
    tg_init(&E, TG_RULE_LIFE, TG_BOUNDARY_FINITE);
    place(six, 6, 50, 50);
    tg_step(&E);
    CHECK(!tg_cell_get(&E, 51, 51));

    tg_init(&E, TG_RULE_HIGHLIFE, TG_BOUNDARY_FINITE);
    place(six, 6, 50, 50);
    tg_step(&E);
    CHECK(tg_cell_get(&E, 51, 51));
}

static void test_seeds(void) {
    /* Seeds (B2/S): every live cell dies each generation; births need
     * exactly two neighbours. Two adjacent cells explode predictably. */
    tg_init(&E, TG_RULE_SEEDS, TG_BOUNDARY_FINITE);
    CHECK(tg_cell_set(&E, 40, 40, 1) == 0);
    CHECK(tg_cell_set(&E, 41, 40, 1) == 0);
    tg_step(&E);
    /* Original pair dead (S empty). */
    CHECK(!tg_cell_get(&E, 40, 40) && !tg_cell_get(&E, 41, 40));
    /* Cells above/below the pair each had exactly 2 neighbours: born. */
    CHECK(tg_cell_get(&E, 40, 39) && tg_cell_get(&E, 41, 39));
    CHECK(tg_cell_get(&E, 40, 41) && tg_cell_get(&E, 41, 41));
    CHECK(tg_population(&E) == 4);
}

static void test_custom_mask(void) {
    /* B1/S012345678: ignites from one cell and nothing ever dies. */
    tg_rule_t rule = {(uint16_t)(1u << 1), TG_RULE_MASK_VALID};
    tg_init(&E, rule, TG_BOUNDARY_FINITE);
    CHECK(tg_cell_set(&E, 40, 40, 1) == 0);
    uint32_t prev = 1;
    for (int i = 0; i < 10; i++) {
        tg_step(&E);
        CHECK(tg_population(&E) > prev);
        prev = tg_population(&E);
    }
    CHECK(prev <= TG_CELL_COUNT);
    /* Rule bits above 8 are masked out. */
    tg_rule_t bogus = {0xFFFFu, 0xFFFFu};
    CHECK(tg_set_rule(&E, bogus) == 0);
    tg_rule_t got = tg_get_rule(&E);
    CHECK(got.birth == TG_RULE_MASK_VALID && got.survival == TG_RULE_MASK_VALID);
}

/* --- long run stability ------------------------------------------------------------- */
static void test_long_run(void) {
    static const uint8_t rpento[][2] = {{1, 0}, {2, 0}, {0, 1}, {1, 1}, {1, 2}};
    tg_init(&E, TG_RULE_LIFE, TG_BOUNDARY_TORUS);
    place(rpento, 5, 38, 38);
    for (int i = 0; i < 10000; i++) {
        tg_step(&E);
        uint32_t p = tg_population(&E);
        CHECK(p <= TG_CELL_COUNT);
        if (g_failures) return; /* don't spam 10k failures */
    }
    uint32_t h1 = tg_hash(&E);
    uint32_t p1 = tg_population(&E);
    CHECK(p1 == count_alive());

    /* Re-run: identical result (determinism over 10k generations). */
    tg_init(&E, TG_RULE_LIFE, TG_BOUNDARY_TORUS);
    place(rpento, 5, 38, 38);
    for (int i = 0; i < 10000; i++) tg_step(&E);
    CHECK(tg_hash(&E) == h1 && tg_population(&E) == p1);
    CHECK(tg_generation(&E) == 10000);
}

/* --- changed-row tracking -------------------------------------------------------------- */
static void test_changed_rows(void) {
    tg_init(&E, TG_RULE_LIFE, TG_BOUNDARY_FINITE);
    /* init marks everything changed */
    CHECK(tg_row_changed(&E, 0) && tg_row_changed(&E, TG_GRID_H - 1));
    tg_changed_reset(&E);
    CHECK(!tg_row_changed(&E, 20));
    CHECK(tg_cell_set(&E, 10, 20, 1) == 0);
    CHECK(tg_row_changed(&E, 20));
    CHECK(!tg_row_changed(&E, 21));
    /* A lone cell dying marks its row. */
    tg_changed_reset(&E);
    tg_step(&E);
    CHECK(tg_row_changed(&E, 20));
    CHECK(!tg_row_changed(&E, 60));
    /* Out-of-range y over-reports (safe for renderers). */
    CHECK(tg_row_changed(&E, TG_GRID_H) == 1);
}

int main(void) {
    test_block();
    test_blinker();
    test_toad();
    test_beacon();
    test_glider_translates();
    test_glider_wraps_torus();
    test_glider_dies_finite();
    test_boundary_modes_differ();
    test_population_tracking();
    test_out_of_bounds_rejected();
    test_reproducible_random();
    test_extinction();
    test_highlife_b6_birth();
    test_seeds();
    test_custom_mask();
    test_long_run();
    test_changed_rows();

    printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
