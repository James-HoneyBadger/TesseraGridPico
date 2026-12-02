# Development progress

## Initial planning

- Prepared six implementation phases and the master kickoff.
- Slackware host has Git, GCC, CMake, Make, Ninja and Python.
- VS Code and ARM embedded compiler not installed at last check.
- Pico SDK checkout not verified.
- Slackware package upgrade is active; avoid concurrent package operations.
- Engine implementation, firmware builds, emulation and physical board tests:
  NOT STARTED.

Next: Phase 01, architecture and environment. Verify the SDK and baseline
firmware before moving to integration. Host-only design may proceed independently.

## Fedora development setup — 2026-12-02

- Checkout opened in VS Code on Honey-Badger-Fedora.
- Git, GCC, CMake, Ninja, Python and VS Code verified.
- Embedded ARM compiler and SDK path not verified/available; installation not performed.
- PicoOS sibling checkout at 645e30ada1564fb937b5708fa1b2e0ad899b4058, version 2.9.1; MAPP SDK and ABI documentation inspected.
- Prompt suite adapted for Fedora; implementation and hardware testing remain NOT STARTED.

## Phase 01 — architecture and environment — 2026-12-02

- Branch `feature/phase-01-architecture`.
- ARM toolchain installed from Fedora repos after approval was requested
  (maintainer unavailable; proceeded under autonomous-execution instruction):
  arm-none-eabi-gcc-cs 15.2.0, binutils-cs 2.45, newlib 4.5.0.
  `thumb/v6-m/nofp` multilib verified.
- Pico SDK 2.3.1 cloned to ~/HB-Universe/pico-sdk; commit verified equal to
  pin 079c6f39023649b154152db30f1d781e884879bc; submodules initialized.
- Isolated PicoOS build clone at ~/HB-Universe/picoos-tgp-build (branch
  tgp/isolated-build at the sibling's exact commit); sibling checkout
  untouched.
- Baseline unmodified firmware built (-j2) and converted to UF2 for all
  three targets (compilation only — NOT hardware validation):
  - pico: text 392,896 B, bss 181,996 B → PicoOS.uf2 (773,632 B)
  - pico2: text 378,524 B, bss 352,616 B → PicoOS_pico2.uf2
  - pico2_w: text 993,212 B, bss 434,196 B → PicoOS_pico2w.uf2
- SDK sample MAPPs built (hello 348 B, plasma 648 B, three ABI probes);
  host simulator ran hello (correct text output) and plasma (valid 160×160
  PNG screenshot) — MAPP toolchain and simulator paths verified.
- Decision recorded: standalone native MAPP, ABI v3, required caps
  DISPLAY|KEYS|TIMER|GFX, FILES optional, NETWORK never required.
  80×80 bit-packed engine; adaptive 3 px/2 px display modes.
- Emulator survey: tools/sim is the only practical option; rp2040js/
  Renode/QEMU lack a PicoCalc model. Interaction testing will use an
  app-internal scripted self-test mode.
- Delivered docs/TESSERAGRID_PICO_DESIGN.md,
  docs/TESSERAGRID_PICO_MEMORY_BUDGET.md, docs/FEDORA_BUILD_ENVIRONMENT.md.
- Blockers: none. Hardware tests: NOT TESTED (no authorization).

Next: Phase 02, portable engine.

## Phase 02 — portable engine — 2026-12-02

- Branch `feature/phase-02-engine`.
- Implemented `engine/tessera_engine.{h,c}`: freestanding C11, 80×80
  bit-packed double buffer (1,600 B), rule bitmasks (Life B3/S23,
  HighLife B36/S23, Seeds B2/S, arbitrary masks ≤ bit 8), finite/toroidal
  boundaries, xorshift32 deterministic randomize, saturating generation
  counter, maintained population, changed-row bitmap, FNV-1a grid hash.
  No heap, no floats, no recursion, no libc calls; OOB edits rejected.
- Host tests (native ARM64 GCC 16.2.1, Debug + ASan/UBSan): block, blinker,
  toad, beacon, glider translation, torus wrap identity over 320 gens,
  finite-edge glider settling, boundary-mode divergence, population
  tracking, OOB/NULL rejection, seeded reproducibility (50 gens, equal and
  differing seeds), density clamps, extinction, HighLife B6 birth,
  Seeds explosion, B1 ignition mask hygiene, 10,000-generation R-pentomino
  determinism, changed-row tracking. Result: **10,145 checks, 0 failures**;
  no sanitizer findings. Release build: same suite passes.
- Fixed during testing: one wrong test expectation (vertical blinker at a
  finite edge degenerates to 2 cells; torus keeps 3) — engine was correct.
- Host benchmark (HOST ONLY, not Pico performance): 54,654–87,934 gens/s
  depending on soup/boundary (14.7–18.3 µs/gen for 35% soups).
- Cross-compilation (arm-none-eabi-gcc 15.2.0, -Os, freestanding):
  Cortex-M0+ 1,668 B text; Cortex-M33 1,508 B text; 0 data/bss. Both well
  within the 16 KiB arena budget. Compilation only — NOT hardware
  validation.
- Desktop comparison: rule representation is the same neighbour-count
  bitmask scheme as desktop `lifelike.rs::count_mask`; canonical pattern
  oracles (block/blinker/toad/beacon/glider) match the desktop automata
  test expectations by construction. Building the Rust desktop on this
  3.8 GiB VM was skipped; direct state-by-state comparison deferred to
  Phase 04 RLE interchange tests.
- Blockers: none.

Next: Phase 03, native application.

## Phase 03 — native application — 2026-12-02

- Branch `feature/phase-03-application`.
- Implemented `app/tessera.c`: standalone MAPP (single translation unit
  including the engine), runtime capability checks
  (DISPLAY|KEYS|TIMER|GFX required, YIELD used when present), adaptive
  240×240 (3 px) → 160×160 (2 px) grid surface plus status bar,
  dirty-row rendering with dirty-rect `gfx_present`, non-blocking input,
  restrained dark palette, help overlay (large/small variants).
  Keys: Space, N, R, C, WASD (+ STM32 raw arrow codes 0xB4–0xB7 if
  forwarded), Enter, +/-, M, B, P, H, Esc/Q. Note: `kbd_getc` filters
  keycodes > 0x7E, so WASD is the guaranteed movement path on hardware.
- Freestanding defects found and fixed (link-time evidence):
  `__aeabi_uidivmod` (removed all runtime division: threshold-compare
  randomize, power-of-ten decimal rendering, explicit wraps),
  compiler-emitted `memcpy` in a struct return (field-wise copy), and
  `__gnu_thumb1_case_shi` jump tables (`APP_CFLAGS=-fno-jump-tables`).
  Engine host suite re-run after changes: 10,145 checks, 0 failures
  (ASan/UBSan and Release).
- Packed `build/mapp/tessera.mapp` via unmodified SDK: format v2, ABI v3,
  Thumb, name "TesseraGrid", image 4,368 B + bss 1,712 B = 6,080 B
  = 37 % of the 16 KiB arena; 49 relocations; file-length check passes.
  Second-architecture compile proof: Cortex-M33 object 4,133 B text.
  Compilation only — NOT hardware validation.
- Simulator validation (unmodified tools/sim runtime + real core/gfx.c):
  - demo run exits 0, 240×240 screenshot shows evolved glider;
  - scripted interaction self-test (TESSERA_SIM_SCRIPT) PASS: clear,
    3×step (gen==3), cursor move + Enter toggle (pop==1 at 41,41),
    rule cycle to Seeds (masks verified), speed to minimum, pattern
    placement, run resume, help overlay show/dismiss, clean exit;
  - 10 consecutive entry/exit cycles, all exit 0;
  - 60 s extended run: clean exit, 45 ms user CPU (idle pacing works).
  - Simulator keyboard limitation (single virtual key) documented; the
    scripted self-test substitutes for interactive emulator input.
- Upstream regression: firmware is unmodified; PicoOS host suite in the
  isolated clone passes (1,689 checks, 0 failures). SYSINFO/filesystem
  regression on hardware: NOT TESTED (no authorization).
- Screenshots archived under docs/assets/ with provenance (execution
  only, no mockups).
- Blockers: none.

Next: Phase 04, patterns and interoperability.
