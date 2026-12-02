# TesseraGrid Pico — installation and recovery

## Requirements

- Clockwork PicoCalc with Pico/OS **2.9.1 or later** (application ABI v3).
- FAT32 microSD card.

## Install

1. Verify the artifact:
   `sha256sum -c SHA256SUMS` (expects `TesseraGrid-0.1.0-rc1.mapp`).
2. Copy `TesseraGrid-0.1.0-rc1.mapp` to the card as
   `/apps/tessera.mapp` (any name ending in `.mapp` works; the launcher
   shows the embedded title "TesseraGrid").
3. Insert the card and open the Pico/OS launcher; select **TesseraGrid**.

No firmware modification is required or performed. The application
requires the loader capabilities DISPLAY, KEYS, TIMER and GFX and will
refuse to start with a clear message if any is missing. FILES (SD) is
optional; NETWORK is never used.

## Uninstall

Delete `/apps/tessera.mapp` from the card. The application stores data
only under `/tessera/` on the card (`saved.rle`); delete that directory
to remove all traces.

## Recovery

- The application always exits cleanly via `Esc`/`Q` and restores the
  console. If the device ever appears stuck inside any application,
  power-cycle the PicoCalc: `.mapp` programs are RAM-resident per launch
  and leave nothing running after reboot.
- If the launcher reports a load error (bad magic/version/architecture/
  memory), re-copy the file and re-verify `SHA256SUMS` — those messages
  indicate a corrupt or truncated file, which the loader rejects before
  executing a single byte.
- Baseline firmware recovery (unrelated to this app): hold BOOTSEL while
  connecting USB and copy the appropriate `PicoOS-2.9.1-*-baseline.uf2`
  per the Pico/OS installation guide. Only do this through the
  established, maintainer-approved hardware workflow.
