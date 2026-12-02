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
