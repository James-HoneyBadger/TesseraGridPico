# TesseraGrid Pico

*Honey Badger Universe LLC*

A native cellular automata application for PicoCalc running Pico/OS,
inspired by [Tessera Grid](https://github.com/James-HoneyBadger/TesseraGrid).

**Status: implemented as a standalone `.mapp` and validated in the Pico/OS
host simulator with host-tested engine code. Physical PicoCalc hardware
testing: NOT TESTED (pending maintainer authorization).**

The first independently maintained Honey Badger application project targeting
Pico/OS. Targets: Raspberry Pi Pico (RP2040), Pico 2 (RP2350),
and Pico 2 W (RP2350) — one Thumb binary serves all three. Bounded memory
(16 KiB application arena, 82 % used), offline operation and responsive
controls. Wi-Fi is never required.

## Quick start

Copy `tessera.mapp` to `/apps/` on the FAT32 microSD card and launch
**TesseraGrid** from the Pico/OS launcher. `H` shows help; `Esc` exits.
Full controls, ambient mode and pattern-file support:
[user guide](docs/TESSERAGRID_PICO_USER_GUIDE.md).

Build it yourself (see
[build environment](docs/FEDORA_BUILD_ENVIRONMENT.md)):

```sh
make -C <picoos>/tools/sdk APP=tessera APP_NAME="TesseraGrid" \
     APP_SRC=<this repo>/app/tessera.c BUILD_DIR=<this repo>/build/mapp \
     APP_CFLAGS="-fno-jump-tables"
```

Host engine tests: `cmake -S engine -B build/host && cmake --build
build/host && ctest --test-dir build/host`. Simulator runs:
`tools/simbuild.sh --run`.

## Documentation

- [Design and ABI decisions](docs/TESSERAGRID_PICO_DESIGN.md)
- [Memory budget](docs/TESSERAGRID_PICO_MEMORY_BUDGET.md)
- [RLE pattern interchange subset](docs/TESSERAGRID_PICO_RLE.md)
- [User guide](docs/TESSERAGRID_PICO_USER_GUIDE.md)
- [Performance assessment](docs/TESSERAGRID_PICO_PERFORMANCE.md)
- [Progress and test evidence](PROGRESS.md)

## Development

Fedora 44 ARM64 is the current development host (Slackware AMD64 remains an alternate host). Start with the
[implementation kickoff](docs/ai-prompts/00-KICKOFF.md) and
[phased prompts](docs/ai-prompts/README.md). See [progress](PROGRESS.md).

## Related projects

- [Pico/OS](https://github.com/James-HoneyBadger/PicoOS)
- [Tessera Grid](https://github.com/James-HoneyBadger/TesseraGrid)
- [Honey Badger Universe LLC](https://github.com/James-HoneyBadger)

## License and standards

New first-party work is GPL-3.0-only; preserve applicable third-party
licenses and MIT attribution for reused desktop Tessera Grid code.
See [LICENSE](LICENSE), [HBSS](HBSS.md) and [community conduct](CODE_OF_CONDUCT.md).
