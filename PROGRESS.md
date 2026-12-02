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

## Phase 04 — patterns and interoperability — 2026-12-02

- Branch `feature/phase-04-patterns`.
- New `engine/tessera_rle.{h,c}`: bounded 2-state RLE interchange
  (documented subset in docs/TESSERAGRID_PICO_RLE.md). Two-pass parse —
  full validation before any cell write, so malformed input never leaves
  a partial grid. Freestanding, division-free. Caps: 3,072 B input,
  80×80 extent, run ≤ 6,400; multi-state `B`–`X` rejected explicitly.
  Encoder emits the desktop dialect (`x = W, y = H, rule = B…/S…`,
  70-column wrap, `N$` blank-row runs, empty grid identical to desktop).
- Host tests `engine/tests/test_rle.c` (ASan/UBSan + Release): canonical
  desktop vectors (glider with comments, multi-state `.`/`A` subset),
  headerless input, rule parsing (valid/invalid), Acorn and Gosper-gun
  round trips (hash-identical both directions), Seeds rule metadata
  round trip, empty-grid save equality with desktop, 13 malformed cases
  each leaving the engine hash-untouched, exact 80×80 acceptance and
  81-cell rejection, bounded save buffer (checkerboard refused without
  overflow), 4,000-document deterministic fuzz. **90 checks, 0 failures.**
- Application: 10 flash-resident patterns (block, blinker, toad, beacon,
  glider, LWSS, R-pentomino, Diehard, Acorn, Gosper gun) stored as RLE
  strings and placed through the same tested parser; `P` cycles with
  transient name display; patterns preserve the active rule. Storage:
  `F` saves `/tessera/saved.rle`, `O` cycles up to 12 `.rle` files;
  graceful `NO SD`/`NO FILES`/`TOO BIG`/`BAD FILE`/`TOO DENSE` messages;
  app fully functional without SD.
- Simulator validation (sandboxed FILES): extended scripted self-test
  PASS — block save → clear → load round trip on disk (file content
  verified: `x = 2, y = 2, rule = B2/S\n2o$2o!`), rule metadata
  restored, Gosper gun placed (pop 36) and fired (pop > 36 at gen ≥ 100,
  full speed). Missing-SD path NOT TESTABLE in sim (FILES always
  present); covered by unit-level capability checks and reported NOT
  TESTED on hardware.
- Packed `.mapp`: image 7,532 B + bss 5,152 B = 12,684 B (77 % of
  arena, 3.7 KiB reserve); 90 relocations; file-length check passes.
  Cortex-M33 object compile proof repeated. Compilation only — NOT
  hardware validation. Firmware regressions: firmware unchanged;
  upstream host suite unchanged (1,689 checks passed in Phase 03 run).
- Blockers: none.

Next: Phase 05, ambient and refinement.

## Phase 05 — ambient and refinement — 2026-12-02

- Branch `feature/phase-05-ambient`.
- Ambient mode (`V`): minimal UI (status bar blanked), muted palette,
  adjustable speed (`+`/`-`) and reseed density (`[`/`]`, 10–60 %),
  autonomous interventions after extinction (8 empty generations) or
  stagnation (hash seen in an 8-entry ring for 180 generations):
  reseed soup, every fourth intervention injects a glider/LWSS instead.
  Interventions are counted, reported on exit (`AMBIENT END*`), and are
  structurally impossible in laboratory mode (gated on the ambient
  flag). Any non-control key returns to the lab immediately; Esc/Q exit
  the app. Explicitly not a system screensaver (documented).
- Defect found by the ambient soak and fixed: the script harness could
  neither exit after script exhaustion (virtual key never polled —
  process hang) nor fail on unevaluated checkpoints (false-pass risk).
  Now falls through to the real keyboard and returns -100
  "SELFTEST INCOMPLETE" when events remain unconsumed.
- Validation (HOST simulator, real gfx core): interaction self-test PASS
  (now 14 checkpoints incl. ambient reseed and lab restore);
  4-minute unattended ambient soak PASS — ≥ 2 autonomous interventions,
  8.28 s CPU / 240 s (~3.5 %), peak RSS 1,868 KiB, clean exit. Engine +
  RLE host suites re-run: 10,145 + 90 checks, 0 failures (ASan/UBSan).
- Performance assessment delivered
  (docs/TESSERAGRID_PICO_PERFORMANCE.md) with HOST/TARGET labelling;
  paused/unchanged frames verified to present nothing; all TARGET
  numbers marked NOT TESTED or analytical.
- Docs: user guide + quick start
  (docs/TESSERAGRID_PICO_USER_GUIDE.md), README status updated from
  "planning" to simulator-validated with honest hardware status.
- Packed `.mapp`: image 8,248 B + bss 5,196 B = 13,444 B (82 % arena,
  2,940 B reserve ≥ 2 KiB gate). Cortex-M33 compile proof repeated.
  Compilation only — NOT hardware validation.
- Review pass: no heap use, no recursion, bounded buffers throughout;
  GPLv3 headers on first-party sources; MIT attribution for desktop
  concepts retained; no temporary artifacts tracked (build/ ignored).
- Blockers: none.

Next: Phase 06, release qualification.

## Phase 06 — release qualification — 2026-12-02

- Branch `feature/phase-06-release`. Independent-QA sweep with clean
  rebuilds (host-san and host-rel deleted and reconfigured; sim rebuilt
  from scratch).
- Results: engine+RLE suites 2/2 ctest PASS in Debug+ASan/UBSan and
  Release (10,145 + 90 checks, 0 failures); benchmark re-run; sim
  self-test PASS (14 checkpoints); 10 fresh entry/exit cycles clean;
  screenshot dimensions verified; upstream PicoOS host regression
  re-run: 1,689 checks, 0 failures.
- Artifacts in dist/: TesseraGrid-0.1.0-rc1.mapp (8,784 B,
  sha256 4b893d9b…d69d30), three clearly named baseline firmware UF2s
  (environment record, reproducible, git-ignored), SHA256SUMS,
  RELEASE_NOTES.md, INSTALL.md (install + recovery).
- docs/TESSERAGRID_PICO_QUALIFICATION.md: full 24-item
  PASS/FAIL/NOT TESTED/NOT APPLICABLE matrix with evidence tiers
  (host/sim/compile/hw), defect-class investigation (reboots, splash,
  stack, heap, display, SD, input, shell restore, architecture),
  licensing/attribution review, HBSS tier-2 notes.
- Verdict: release candidate ready for maintainer review. Every
  physical-hardware item is NOT TESTED — no flashing, publication or
  release without explicit maintainer approval.
- Blockers: hardware qualification awaits authorization; nothing else.
