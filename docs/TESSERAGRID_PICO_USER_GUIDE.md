# TesseraGrid Pico — user guide

TesseraGrid Pico is a cellular-automaton laboratory for the Clockwork
PicoCalc running Pico/OS (2.9.1 or later with ABI v3). It is a native
`.mapp` application: one binary serves Raspberry Pi Pico, Pico 2 and
Pico 2 W. No network is used, ever.

## Quick start

1. Copy `tessera.mapp` to the `/apps/` folder of the FAT32 microSD card.
2. Launch **TesseraGrid** from the Pico/OS launcher.
3. A glider starts running on an 80×80 toroidal Life grid. Press `H` for
   help, `Space` to pause, `Esc` or `Q` to return to the shell.

## Display

The 80×80 grid is drawn at 3 px per cell (240×240) when memory permits
and falls back automatically to 2 px (160×160) on the original Pico. The
status bar shows: rule, generation (`G`), population (`P`), speed
(`S1`–`S6`), boundary (`T`orus / `F`inite) and run state (`>` running,
`=` paused).

## Keys — laboratory mode

| Key | Action |
| --- | --- |
| `Space` | run / pause |
| `N` | single step (paused) |
| `R` | random 30 % soup (new seed each press) |
| `C` | clear and pause |
| `W A S D` (and arrows where delivered) | move cursor |
| `Enter` | toggle cell under cursor |
| `+` / `-` | faster / slower (500 ms → unthrottled) |
| `M` | cycle rule: Life B3/S23 → HighLife B36/S23 → Seeds B2/S |
| `B` | boundary: torus ↔ finite |
| `P` | cycle 10 built-in patterns (block, blinker, toad, beacon, glider, LWSS, R-pentomino, Diehard, Acorn, Gosper gun) |
| `F` | save grid to SD (`/tessera/saved.rle`) |
| `O` | load next `.rle` file from `/tessera` |
| `V` | enter ambient mode |
| `H` | help overlay |
| `Esc` / `Q` | exit to the Pico/OS shell |

Patterns keep the active rule. Loading a file applies the rule stored in
the file, if any. Without an SD card everything except `F`/`O` works;
those keys report `NO SD`.

## Ambient mode

`V` turns the laboratory into a quiet generative display: no status bar,
muted colours, automatic evolution. When the universe dies out or settles
into a repeating state, ambient mode **intervenes**: it reseeds a random
soup (or occasionally launches a spaceship). Interventions never happen
in laboratory mode — the mathematics on the lab bench is never silently
altered. On exit the status bar shows `AMBIENT END*` when interventions
occurred.

Ambient keys: `+`/`-` speed, `[`/`]` reseed density (10–60 %),
`Esc`/`Q` quit the app, **any other key** returns to the laboratory.

Ambient mode is an application mode, not a system screensaver: Pico/OS
idle/wake behaviour is unchanged.

## Pattern files

See [TESSERAGRID_PICO_RLE.md](TESSERAGRID_PICO_RLE.md) for the exact RLE
dialect. Files produced by desktop TesseraGrid, Golly or LifeWiki work
when they are 2-state, at most 80×80 and at most 3,072 bytes. Malformed
or oversized files are rejected with a status message and never corrupt
the running grid.

## Limits

- Grid: 80×80, two states, finite or toroidal.
- Rules: any B/S neighbour-count mask (counts 0–8); three presets.
- Save files: one slot (`saved.rle`); load browses up to 12 files.
- Hardware status: see PROGRESS.md — physical-device testing is reported
  honestly and separately from simulator results.
