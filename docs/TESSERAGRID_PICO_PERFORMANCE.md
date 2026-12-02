# TesseraGrid Pico — performance and resource assessment

Status: Phase 05, measured 2026-12-02. Every number below is labelled
**HOST** (Fedora ARM64 VM, native or simulator) or **TARGET** (Pico
hardware). All TARGET rows are analytical expectations or NOT TESTED —
no physical-device measurements exist yet.

## Simulation throughput

| Measurement | Value | Source |
| --- | --- | --- |
| Engine step, 35 % soup, torus (HOST, -O2) | 18.3 µs/gen (54,654 gens/s) | `bench_engine` |
| Engine step, empty grid (HOST) | 11.4 µs/gen | `bench_engine` |
| Engine step (TARGET, RP2040 133 MHz) | NOT TESTED; scaling the ~2.4k instruction/gen host profile to the M0+ suggests low single-digit ms/gen, comfortably above the 33 gen/s maximum UI rate | analysis only |

The UI never requests more than one generation per frame; the fastest
speed setting is frame-limited, so engine throughput is not the
bottleneck at any speed.

## Display

- Dirty tracking is two-level: the engine marks changed rows; only those
  rows are redrawn into the surface, and `gfx_present` transfers only the
  changed rectangle (verified `core/gfx.c` behaviour).
- When paused with no edits, **zero** redraws and zero presents occur
  (verified by code path: `redraw_dirty` no-ops, status presents only on
  `status_dirty`).
- Worst-case panel transfer (TARGET): full 240×240 dirty box = 57.6 KiB
  per present over SPI; the SDK documents full-panel traffic as the
  practical frame-rate bound. NOT TESTED on hardware; the upstream
  `gfxbench` app is the measurement tool once authorized.

## Input latency

- Main loop polls `keyboard_try_read` every iteration; iteration period
  is ≤ 10 ms (paused/throttled) or ~1 ms + frame work (unthrottled), so
  application-side sampling adds at most ~10 ms.
- TARGET: `kbd_getc` performs an I2C transaction with a documented ~16 ms
  co-processor delay per poll; hardware end-to-end latency is therefore
  dominated by firmware, roughly 16–30 ms. NOT TESTED.

## Memory

| Item | Value | Source |
| --- | --- | --- |
| `.mapp` arena use (image + BSS) | 13,444 B of 16,384 (82 %) | packer header |
| Engine state | 1,696 B, zero heap | `sizeof(tg_engine_t)` |
| Step-path stack bound | ~200 B (80-byte colsum + scalars; no recursion anywhere) | code analysis |
| Heap allocation by the app | none (loader owns arena and surfaces) | code review |
| Simulator process peak RSS (HOST) | 1,868 KiB over a 4-minute soak | `/usr/bin/time -v` |
| TARGET stack high-water | NOT TESTED (no on-device instrumentation) | — |

## Stability evidence (HOST simulator, real gfx core)

- 10 consecutive entry/exit cycles: all clean (Phase 03).
- 60 s lab-mode run: clean exit, 45 ms CPU (Phase 03).
- 4-minute unattended ambient soak at full speed: PASS; ≥ 2 autonomous
  interventions (extinction + stagnation reseeds) verified by scripted
  checkpoints; 8.28 s CPU over 240 s (~3.5 %); exit clean.
- Scripted interaction self-test: 14 checkpoints PASS, including storage
  round trip and Gosper-gun firing.

## Power posture

- Paused or throttled, the loop sleeps 10 ms per iteration and performs
  no redraw work when nothing changed; `yield()` is called every frame.
- Ambient mode is an application mode, not a system screensaver: no
  idle/wake integration is claimed or implemented.

## Defects found and fixed in Phase 05

- Script-mode harness could neither exit after script exhaustion nor
  fail on unevaluated checkpoints (false-pass risk). Fixed: fall through
  to the real keyboard and return `-100` (`SELFTEST INCOMPLETE`) when
  events remain unconsumed; regression covered by the ambient soak which
  previously hung.
