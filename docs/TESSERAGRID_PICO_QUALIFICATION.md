# TesseraGrid Pico 0.1.0-rc1 — release qualification report

Independent QA sweep, 2026-12-02, Honey-Badger-Fedora (Fedora 44
aarch64). Classification: **PASS / FAIL / NOT TESTED / NOT APPLICABLE**,
with the evidence tier for every PASS: *(host)* native host tests,
*(sim)* Pico/OS host simulator with the real gfx core, *(compile)*
cross-compilation only, *(hw)* physical hardware. **No `(hw)` evidence
exists in this report**; nothing here claims hardware validation.

## 1. Test matrix

| # | Item | Result | Evidence |
| --- | --- | --- | --- |
| 1 | Engine unit suite, Debug + ASan/UBSan | **PASS** (host) | clean rebuild: 2/2 ctest suites, 10,145 + 90 checks, 0 failures, no sanitizer findings |
| 2 | Engine unit suite, Release -O2 | **PASS** (host) | same suites, 0 failures |
| 3 | Deterministic 10k-generation long run | **PASS** (host) | R-pentomino torus, hash-identical across runs |
| 4 | Engine benchmark | **PASS** (host) | 91–105k gens/s (HOST ONLY; see PERFORMANCE doc) |
| 5 | RLE desktop interchange vectors | **PASS** (host) | canonical glider/multi-state/gun vectors; round trips hash-identical both directions; empty-grid encoding equals desktop |
| 6 | RLE malformed/oversized rejection | **PASS** (host) | 13 cases + 4,000-doc fuzz under sanitizers; engine untouched on every reject |
| 7 | `.mapp` packaging and header contract | **PASS** (compile) | format v2, ABI v3, Thumb, image 8,248 + bss 5,196 = 13,444 B ≤ 16,384; 102 relocations; exact file-length check |
| 8 | Cortex-M0+ (RP2040) application build | **PASS** (compile) | SDK build, `-mcpu=cortex-m0plus`, 0 warnings (-Werror) |
| 9 | Cortex-M33 (RP2350) application compile proof | **PASS** (compile) | object builds clean; same ABI; binary compat per ABI §8 |
| 10 | Baseline firmware build, pico | **PASS** (compile) | text 392,896 / bss 181,996; UF2 produced |
| 11 | Baseline firmware build, pico2 | **PASS** (compile) | text 378,524 / bss 352,616; UF2 produced |
| 12 | Baseline firmware build, pico2_w | **PASS** (compile) | text 993,212 / bss 434,196; UF2 produced |
| 13 | Upstream Pico/OS host regression (incl. shell/filesystem parser suites) | **PASS** (host) | 1,689 checks, 0 failures in isolated clone; firmware sources untouched |
| 14 | Simulator scripted interaction self-test | **PASS** (sim) | 14 checkpoints: step/clear/toggle/rule/speed/pattern/run, SD save→clear→load round trip, gun fires, ambient reseed, lab restore |
| 15 | Repeated entry/exit | **PASS** (sim) | 10 consecutive launches, all exit 0 |
| 16 | Extended operation | **PASS** (sim) | 60 s lab run + 4-minute unattended ambient soak (≥2 autonomous interventions), clean exits, ~3.5 % CPU |
| 17 | Display-idle efficiency | **PASS** (sim+review) | paused/unchanged frames present nothing (dirty-row + dirty-rect gating) |
| 18 | Missing/unmounted SD behaviour | **PASS** (host-review) / **NOT TESTED** (hw) | capability+pointer gating with `NO SD` message; sim always provides FILES, so only the `NO FILES`/round-trip paths ran (sim) |
| 19 | Emulator coverage beyond tools/sim | **NOT APPLICABLE** | no rp2040js/Renode/QEMU PicoCalc machine model exists (Phase 01 survey) |
| 20 | SYSINFO / filesystem commands on device | **NOT TESTED** (hw) | firmware unmodified; host parser suites pass (#13) |
| 21 | Physical PicoCalc execution — pico | **NOT TESTED** | no maintainer authorization; no device access this session |
| 22 | Physical PicoCalc execution — pico2 | **NOT TESTED** | as above |
| 23 | Physical PicoCalc execution — pico2_w | **NOT TESTED** | as above |
| 24 | Wi-Fi independence | **PASS** (review) | NETWORK capability never required nor referenced by the app |

## 2. Defect-class investigation

| Concern | Finding |
| --- | --- |
| Reboots / watchdog | `yield()` called every frame when provided; longest loop between yields is one frame (≤ ~10 ms + step). No hardware evidence either way (NOT TESTED on device). |
| Splash/launcher instability | Application never touches firmware state; exits by returning from `mapp_main`; loader reclaims arena/surfaces (ABI §9). Sim: 10 entry/exit cycles clean. |
| Stack exhaustion | No recursion anywhere; step path ≤ ~200 B locals; largest app frame is the 48-byte status line builder. Static analysis of sources; no device high-water measurement (NOT TESTED). |
| Heap corruption | Application performs zero allocation; only loader-owned surfaces are used and destroyed exactly once (code review + ASan suites on shared engine code). |
| Display corruption | All drawing clipped by `core/gfx.c` (upstream-tested); surfaces presented at fixed origins; palette-only changes use `gfx_invalidate` as documented. Sim screenshots structurally valid PNGs at expected sizes. |
| SD errors | All file results checked; read loop bounded at 3,072 B with explicit over-length probe; malformed content cannot partially load (two-pass parse). |
| Input handling | Non-blocking drain of ≤ 8 keys/frame; unknown keys ignored; arrow-code duality documented. |
| Shell restoration | `display_clear()` on every exit path after surface destruction. Sim: console output clean after exit. |
| Architecture assumptions | No unaligned word access to packed data; bit operations byte-based; no division/64-bit mult/jump tables (link-proven absence of libgcc imports); little-endian per both targets. |

## 3. Artifacts

`dist/` — `TesseraGrid-0.1.0-rc1.mapp`, three clearly named baseline
firmware UF2s (environment record, reproducible, excluded from git),
`SHA256SUMS`, `RELEASE_NOTES.md`, `INSTALL.md`. Checksums:
see `dist/SHA256SUMS` (mapp: `4b893d9b…d69d30`).

## 4. Licensing and attribution review

- First-party sources carry GPLv3 headers; repository LICENSE is GPLv3.
- `mapp.h` (GPLv3, Pico/OS) is the only upstream code compiled in —
  license-compatible; PicoOS checkout and clone untouched upstream.
- Desktop TesseraGrid (MIT): concepts and formats only; attribution in
  NOTICE-HB.md, design doc and source headers. No Rust code translated.
- No third-party assets, no credentials, no Continuum data.

## 5. HBSS tier-2 review notes

Pattern imports bounded and two-pass validated; memory bounds
loader-enforced plus in-app caps; SD writes single-path and size-capped;
firmware integrity untouched (standalone app, transport checksums
provided); dependency provenance pinned (SDK commit, toolchain versions
recorded); ABI contract verified against `mapp.h` compile-time asserts.
Unresolved risks: absence of hardware evidence (tracked above), and
native `.mapp` execution is unsandboxed by platform design (ABI §13) —
users must install from trusted sources; checksums provided.

## 6. Verdict

**Release candidate ready for maintainer review.** All host, simulator
and compilation gates pass with zero known in-scope defects. Final
release, publication, or any hardware flashing requires explicit
maintainer approval and a physical qualification pass for items 20–23.
