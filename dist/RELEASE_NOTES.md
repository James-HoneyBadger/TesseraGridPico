# TesseraGrid Pico 0.1.0-rc1 — release notes

**Release candidate for maintainer review. Not a final release; no
publication or hardware flashing has been performed or authorized.**

## What it is

TesseraGrid Pico is a native Pico/OS `.mapp` cellular-automaton
laboratory and ambient visualizer for the Clockwork PicoCalc, derived
conceptually from desktop TesseraGrid. One Thumb binary serves
Raspberry Pi Pico (RP2040), Pico 2 and Pico 2 W (RP2350).

## Highlights

- 80×80 bit-packed engine: Life B3/S23, HighLife B36/S23, Seeds B2/S and
  arbitrary B/S masks; finite or toroidal boundaries; deterministic
  seeded soups; saturating generation and exact population counters.
- Adaptive display: 240×240 (3 px/cell) with automatic 160×160 fallback;
  dirty-row + dirty-rect rendering; zero redraw work when idle.
- 10 built-in patterns up to the Gosper glider gun.
- Bounded standard-RLE interchange with desktop TesseraGrid / Golly /
  LifeWiki (documented subset); SD save/load with graceful no-SD
  behaviour; malformed files rejected without touching the grid.
- Ambient mode with counted, never-silent interventions; laboratory mode
  is never auto-modified.
- 16 KiB arena use: 13,444 B (82 %); no heap, no floats, no recursion.

## Artifacts

| File | Purpose |
| --- | --- |
| `TesseraGrid-0.1.0-rc1.mapp` | the application (copy to `/apps/`) |
| `PicoOS-2.9.1-<board>-baseline.uf2` | unmodified baseline firmware builds used for qualification (reproducible; not part of this project's deliverable) |
| `SHA256SUMS` | checksums of everything above |

## Toolchain of record

- Pico/OS 2.9.1 at `645e30ada1564fb937b5708fa1b2e0ad899b4058`
- Pico SDK 2.3.1 at `079c6f39023649b154152db30f1d781e884879bc`
- arm-none-eabi-gcc 15.2.0 (Fedora 15.2.0-4.fc44), binutils 2.45
- Host: Fedora 44 aarch64, gcc 16.2.1, cmake 4.3.0

Reproducible build commands: `docs/FEDORA_BUILD_ENVIRONMENT.md`.

## Qualification summary

See `docs/TESSERAGRID_PICO_QUALIFICATION.md` for the full
PASS / FAIL / NOT TESTED / NOT APPLICABLE matrix. In one line:
all host and simulator qualification items PASS; every physical-hardware
item is **NOT TESTED** pending maintainer authorization.

## Known limitations

- Hardware arrow keys may not reach applications (`kbd_getc` filters
  codes > 0x7E); WASD is the guaranteed movement path.
- Save files are limited to 3,072 bytes of RLE (dense soups refuse to
  save with "TOO DENSE").
- The simulator's single-virtual-key input model cannot exercise
  interactive typing; interaction coverage comes from the scripted
  self-test binary.
