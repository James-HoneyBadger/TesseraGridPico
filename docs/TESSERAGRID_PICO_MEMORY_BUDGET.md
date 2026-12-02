# TesseraGrid Pico — memory budget

Status: Phase 01 baseline, measured 2026-12-02 on Honey-Badger-Fedora.
All firmware numbers are from `arm-none-eabi-size` on freshly built ELFs;
compilation figures are **not** hardware validation.

## 1. Baseline Pico/OS 2.9.1 firmware (unmodified, measured)

| Target | text (flash) | data | bss (static RAM) | Total RAM | Headroom* |
| --- | ---: | ---: | ---: | ---: | ---: |
| pico (RP2040, 264 KiB RAM) | 392,896 B | 0 | 181,996 B | 270,336 B | ~82 KiB |
| pico2 (RP2350, 520 KiB RAM) | 378,524 B | 0 | 352,616 B | 532,480 B | ~176 KiB |
| pico2_w (RP2350, 520 KiB RAM) | 993,212 B | 0 | 434,196 B | 532,480 B | ~96 KiB |

\* Headroom = physical RAM − bss; it funds stacks, heap (`malloc`), the
16 KiB MAPP arena and all graphics surfaces. Figures are static-link upper
bounds, not runtime high-water marks.

## 2. Application arena (hard limit)

The loader `malloc`s one **16 KiB arena** per launch
(`MAPP_ARENA_SIZE` / `MAPP_IMAGE_ARENA_MAX`, verified in
`picocalc/src/mapp.c` and `docs/ABI.md` §12). Image (code + rodata + data)
plus BSS must fit. Stack is the firmware's, not arena-resident.

Planned arena allocation:

| Component | Budget | Phase 05 measured | Notes |
| --- | ---: | ---: | --- |
| Cell buffers (2 × 80×80 bit-packed) | 1,600 B | 1,600 B | 10 B/row × 80 rows × 2 |
| Dirty-row bitmap + engine state | ~150 B | in `tg_engine_t` (1,696 B total) | |
| UI state | ~96 B | in BSS | |
| Pattern/RLE I/O buffer | 3,072 B | 3,072 B | `TG_RLE_MAX_INPUT` |
| Load-name list (12 × 29) | 348 B | 348 B | SD browse |
| Built-in patterns (rodata) | ≤ 512 B | ~340 B | RLE strings |
| Code + rodata | ≤ 10 KiB | 8,248 B image (Phase 05) | measured each phase |
| Reserve | ≥ 2 KiB | 2,940 B | must stay ≥ 0 |
| **Total (image + BSS)** | **≤ 16,384 B** | **13,444 B (82 %)** | loader-enforced |

Reference points (measured, packed `.mapp` size ≈ image + header + relocs):
`hello` 348 B, `plasma` 648 B, `abi_import_probe` 1,024 B.
Engine object measured 2026-12-02 (`-Os`, freestanding): **1,668 B** text on
Cortex-M0+, **1,508 B** on Cortex-M33, zero data/bss in the object (all
state is the caller's 1,696 B `tg_engine_t`).

## 3. Graphics surface budget (separate from arena)

`gfx_create` draws from a loader-owned budget: at most
`MAPP_GFX_SURFACES` = 4 surfaces and `MAPP_GFX_BYTES_MAX` = 128 KiB
(compile-time caps, verified in `mapp.c`), bounded in practice by free heap
after firmware bss — the binding constraint on RP2040.

| Mode | Cell | Surfaces | Bytes | Boards (expected) |
| --- | --- | --- | ---: | --- |
| Large: 240×240 grid + 240×24 status | 3 px | 2 | 57,600 + 5,760 = 63,360 B | pico2, pico2_w |
| Small: 160×160 grid + 160×24 status | 2 px | 2 | 25,600 + 3,840 = 29,440 B | all three |

The application attempts the large mode first and falls back automatically
when `gfx_create` returns `NULL`, so one binary adapts to every board. The
full 80×80 grid is always visible (240 = 80×3, 160 = 80×2 divide the
320×320 panel cleanly). Measured pico2_w headroom (~96 KiB) still admits
the 63 KiB large mode; the small mode is the expected pico (RP2040)
result. Actual runtime success on hardware is **NOT TESTED** until
authorized.

## 4. Engine working set (portable core)

- 80×80 grid, 1 bit/cell, two buffers: 1,600 B total — no per-step
  allocation, no floating point.
- Neighbour counting operates row-wise on packed bytes; temporaries are
  stack-resident and bounded (< 256 B stack per step call).
- Population bounded by 6,400; generation counter saturates at
  `UINT32_MAX`; all size arithmetic bounded by compile-time constants.

## 5. Host development budget

Fedora VM: 3.8 GiB RAM, 2 vCPUs. Firmware builds are capped at `-j2`
(verified sufficient; peak build memory well under available). Host tests
and the simulator are lightweight.

## 6. Phase gates

Each phase re-measures: packed `.mapp` size, arena fit
(image + bss ≤ 16,384), surface bytes per mode, and host-test RSS. Any
budget line exceeded blocks the phase until reduced.
