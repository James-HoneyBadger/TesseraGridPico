/*
 * bench_engine.c — host benchmark for the portable engine.
 *
 * HOST NUMBERS ONLY: this measures the development machine, never the Pico.
 * Firmware throughput is assessed separately on target in later phases.
 */
#include <stdio.h>
#include <time.h>

#include "tessera_engine.h"

static tg_engine_t E;

static double now_s(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

static void bench(const char *label, tg_boundary_t boundary, uint32_t density) {
    tg_init(&E, TG_RULE_LIFE, boundary);
    tg_randomize(&E, 2026u, density);
    const int generations = 20000;
    double t0 = now_s();
    for (int i = 0; i < generations; i++) tg_step(&E);
    double dt = now_s() - t0;
    printf("%-28s %6d gens in %6.3f s = %8.0f gens/s (%5.1f us/gen), pop %u\n",
           label, generations, dt, generations / dt, dt / generations * 1e6,
           tg_population(&E));
}

int main(void) {
    printf("TesseraGrid engine benchmark — HOST ONLY (not Pico performance)\n");
    printf("grid %ux%u, bit-packed, double-buffered\n", TG_GRID_W, TG_GRID_H);
    bench("torus, 35% soup", TG_BOUNDARY_TORUS, 35);
    bench("finite, 35% soup", TG_BOUNDARY_FINITE, 35);
    bench("torus, dense 70%", TG_BOUNDARY_TORUS, 70);
    bench("torus, empty", TG_BOUNDARY_TORUS, 0);
    return 0;
}
