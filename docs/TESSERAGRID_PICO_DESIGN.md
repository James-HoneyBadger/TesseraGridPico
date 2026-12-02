# TesseraGrid Pico — design

Status: Phase 01 decision record. Verified against Pico/OS 2.9.1
(`645e30ada1564fb937b5708fa1b2e0ad899b4058`) and Pico SDK 2.3.1
(`079c6f39023649b154152db30f1d781e884879bc`).

## 1. Delivery decision: standalone native MAPP

TesseraGrid Pico ships as a **separately installable native `.mapp`
application** built with the Pico/OS application SDK (`tools/sdk`), not as a
built-in firmware command. Rationale, from inspection of
`picocalc/src/mapp.h`, `docs/ABI.md` and the SDK:

- The ABI v3 import table provides everything the application needs:
  indexed-colour graphics surfaces with dirty-rectangle `gfx_present`
  (`MAPP_CAP_GFX`), non-blocking `keyboard_try_read` (`MAPP_CAP_KEYS`),
  `timer_millis`/`timer_sleep` (`MAPP_CAP_TIMER`), `yield`
  (`MAPP_CAP_YIELD`) and FAT file services (`MAPP_CAP_FILES`).
- A MAPP requires **no firmware modification**: no upstream branch to carry,
  no regression risk to SYSINFO/filesystem/shell, installation is a file copy
  to `/apps/` on the microSD card.
- One Thumb-1 binary serves RP2040 (Cortex-M0+) and RP2350 (Cortex-M33 in
  Thumb-compatible mode); the loader negotiates format v2 headers, ABI
  version, architecture, capabilities and arena size before execution.
- The verified `tools/sim` host simulator runs the identical application
  source against the real `core/gfx.c`, giving a hardware-free test loop.

Trade-offs accepted:

- **16 KiB image+BSS arena** (`MAPP_IMAGE_ARENA_MAX`, verified in `mapp.c`:
  `MAPP_ARENA_SIZE`): code, read-only data, data and BSS must all fit.
  Measured SDK samples (hello 348 B, plasma 648 B packed) show substantial
  headroom; the engine budget is in
  [TESSERAGRID_PICO_MEMORY_BUDGET.md](TESSERAGRID_PICO_MEMORY_BUDGET.md).
- Graphics surfaces come from a separate loader-owned budget
  (`MAPP_GFX_SURFACES` = 4, `MAPP_GFX_BYTES_MAX` = 128 KiB compile-time cap,
  bounded in practice by free heap, which differs between RP2040 and RP2350).
- No sandbox: the application must be defensive (bounds checks everywhere)
  because it runs with firmware privileges.

## 2. ABI constraints (verified)

- Entry: `int32_t mapp_main(const mapp_api_t *api, int32_t argc, char **argv)`;
  must return; a negative return reports an error.
- Target: freestanding C11, `-mcpu=cortex-m0plus -mthumb -mfloat-abi=soft
  -ffreestanding -nostdlib`; no libc, no floating point across the boundary
  (none used at all in this application), no variadics.
- Header declares `abi_version = 3`; the app checks
  `api->version >= MAPP_API_VERSION_MIN`, `api->size >= sizeof(mapp_api_t)`
  and tests `MAPP_CAP_*` bits **and** function pointers before optional
  calls.
- Required capabilities: `DISPLAY | KEYS | TIMER | GFX`. Optional: `FILES`
  (pattern load/save degrades gracefully without SD), `YIELD` (called every
  frame when present), `AUDIO` (not used initially). **`NETWORK` is never
  required** — the application is fully offline; Pico 2 W needs no Wi-Fi.
- Relocation: image linked at zero via `tools/sdk/app.ld`; packer emits
  `R_ARM_ABS32` relocations only; packed with `tools/sdk/mapp_pack.py`
  (format v2, 128-byte header). The packer does not expose
  `required_capabilities`, so headers declare none and the application
  enforces its requirements at run time (verified: `mapp_pack.py --help`).
- **No libgcc**: `-nostdlib` builds link no runtime helpers, so application
  and engine code must avoid integer division/modulo
  (`__aeabi_uidivmod`), 64-bit multiplication, compiler-emitted
  `memcpy`, and Thumb-1 switch jump tables (`__gnu_thumb1_case_*`,
  suppressed with `-fno-jump-tables` via `APP_CFLAGS`). Verified by link
  failures and fixes in Phase 03.
- Pointers must not outlive calls; surfaces/file handles are reclaimed on
  return.

## 3. Platform targets

| Target | Chip | RAM | Baseline firmware | App delivery |
| --- | --- | --- | --- | --- |
| pico | RP2040 (M0+) | 264 KiB | `PicoOS.uf2` | same `.mapp` |
| pico2 | RP2350 (M33) | 520 KiB | `PicoOS_pico2.uf2` | same `.mapp` |
| pico2_w | RP2350 (M33) | 520 KiB | `PicoOS_pico2w.uf2` | same `.mapp` |

The three firmware variants are qualified separately; the application binary
is one file but its runtime behaviour (surface sizes) adapts to available
memory via `gfx_create` failure fallback.

## 4. Engine architecture (Phase 02)

Portable, freestanding C11 module `tessera_engine` with zero OS dependency:

- **Grid**: 80×80 cells (fills the 320×320 panel at 4 px/cell; divides it
  exactly at 2 px/cell for the RP2040 fallback). Bit-packed rows:
  80 bits = 10 bytes/row, 800 bytes/buffer, double-buffered = 1,600 B.
- **Rules**: neighbour-count bitmask pairs (birth mask, survival mask), the
  same representation desktop TesseraGrid uses (`lifelike.rs::count_mask`).
  Built-ins: Life B3/S23, HighLife B36/S23, Seeds B2/S. Arbitrary masks
  accepted through the same mechanism.
- **Boundaries**: finite (dead border) and toroidal wrap, selectable, as in
  desktop `core/boundary.rs`.
- **Determinism**: xorshift32 seeded PRNG for random fills; identical seeds
  reproduce identical runs.
- **Counters**: 32-bit generation and population counters with overflow
  protection (generation saturates; population is recomputed, bounded by
  6,400).
- **No allocation, no floating point, no recursion** in the step path; all
  buffers static/caller-provided; all indices bounds-checked at the API
  boundary.

Host tests compile the same sources with the native ARM64 GCC plus
ASan/UBSan; host results are never represented as Pico performance.

## 5. Application architecture (Phase 03)

- Shell integration: a `.mapp` in `/apps/` appears in the Pico/OS launcher
  (verified SDK convention); no firmware `tessera` command is added.
- **Rendering**: one grid surface plus one status-bar surface
  (≤ 4-surface budget). Adaptive mode ladder, tried top-down until
  `gfx_create` succeeds: 240×240 grid at 3 px/cell (RP2350 boards) or
  160×160 at 2 px/cell (pico/RP2040 fallback), each centred on the
  320×320 panel with a status bar beneath; the full 80×80 grid is always
  visible, no scrolling. Dirty-cell tracking redraws only changed cells;
  `gfx_present` then transfers only the dirty rectangle (verified
  `core/gfx.c` behaviour).
- **Input**: `keyboard_try_read` polling, non-blocking main loop; Space
  run/pause, N step, R random, C clear, arrows cursor, Enter toggle, +/-
  speed, M rule, B boundary, P pattern, H help, Esc/Q exit.
- **Timing**: `timer_millis` scheduling with a speed table;
  `timer_sleep` for idle; `yield` every frame.
- **Exit**: restore console with `display_clear`, destroy surfaces, return 0.

## 6. Pattern interchange (Phase 04)

Desktop TesseraGrid reads/writes standard Life RLE (`rle.rs`, Golly/LifeWiki
2-state format with `b`/`o`/`.`/`$`/`!`, `x = …, y = …, rule = …` header,
`#` comments). TesseraGrid Pico implements a documented **2-state RLE
subset**: patterns up to 80×80, run counts bounded, rule string parsed for
B/S masks, malformed or oversized input rejected without allocation. Desktop
`.tessera`/JSON state files and multi-state RLE are out of scope on the
Pico. Load/save uses the `FILES` API; missing SD leaves the application
fully functional with built-in flash-resident patterns.

## 7. Emulation and testing strategy

Investigated options on the Fedora ARM64 host:

- **Pico/OS host simulator (`tools/sim`)** — primary. Same ABI table (v3),
  real `core/gfx.c`, PNG screenshots of presented frames, sandboxed FILES
  root (`build/simroot`). Limitations: single virtual key after
  `MAPP_AUTOQUIT_MS`, 5×7 `gfx_char` font instead of the panel's 8×16,
  real (not simulated) timing. Interaction tests therefore use an
  app-internal scripted self-test mode rather than simulator keys.
- **rp2040js / Wokwi** — emulates RP2040 core+peripherals but not the
  PicoCalc ILI9486 panel or the I2C keyboard MCU; no PicoCalc board model;
  not used.
- **Renode / QEMU** — no usable PicoCalc machine model as of this writing;
  RP2040 support is partial (Renode) or absent for this board (QEMU); not
  used.
- **Host unit tests** — engine correctness, sanitizers, benchmarks; OS-free.
- **Physical PicoCalc** — requires maintainer authorization and the
  established hardware workflow; reported **NOT TESTED** until then.

## 8. Licensing

- TesseraGrid Pico is **GPLv3** (repository LICENSE). It includes
  `picocalc/src/mapp.h` from GPLv3 Pico/OS — compatible.
- Desktop TesseraGrid is MIT; only concepts and formats (rule masks, RLE
  subset) are reused, with attribution retained in NOTICE-HB.md and this
  document. No Rust code is translated verbatim.
- No proprietary formats, no Continuum data, no credentials.

## 9. Phased plan

1. **01 architecture/environment** — this document, memory budget, Fedora
   environment, baseline firmware builds. DONE when all three UF2s build
   reproducibly.
2. **02 portable engine** — engine + host tests + sanitizers + benchmark +
   both-target cross-compilation size proof.
3. **03 native application** — MAPP UI, simulator screenshots, both-target
   builds, repeated entry/exit in simulator.
4. **04 patterns/interoperability** — built-in patterns, RLE subset,
   SD load/save, malformed-input hardening.
5. **05 ambient/refinement** — ambient mode, performance assessment,
   documentation.
6. **06 release qualification** — QA matrix, artifacts, checksums,
   PASS/FAIL/NOT TESTED classification, maintainer review.
