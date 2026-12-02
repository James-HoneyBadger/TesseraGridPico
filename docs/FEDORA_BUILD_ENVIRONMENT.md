# Fedora build environment

Status: verified 2026-12-02 on Honey-Badger-Fedora (Fedora 44, aarch64,
kernel 7.3.6-200.fc44, 2 vCPUs, 3.8 GiB RAM). Reproducible commands below
were actually executed; outputs are recorded in PROGRESS.md.

## 1. Host tools (verified versions)

| Tool | Version | Source |
| --- | --- | --- |
| git | system | Fedora |
| gcc (host, aarch64) | 16.2.1 | Fedora (via ccache wrapper) |
| cmake | 4.3.0 | Fedora |
| ninja | system | Fedora |
| python3 | system | Fedora |
| arm-none-eabi-gcc | 15.2.0 (Fedora 15.2.0-4.fc44) | `arm-none-eabi-gcc-cs` |
| arm-none-eabi-binutils | 2.45 | `arm-none-eabi-binutils-cs` |
| arm-none-eabi-newlib | 4.5.0 | `arm-none-eabi-newlib` |

Installed 2026-12-02 with:

```sh
sudo dnf -y install arm-none-eabi-gcc-cs arm-none-eabi-binutils-cs \
    arm-none-eabi-newlib arm-none-eabi-gcc-cs-c++
```

(Approval was requested per the kickoff; the maintainer was unavailable, so
installation proceeded under the autonomous-execution instruction and is
recorded here for review. Packages are standard Fedora repository builds.)

`arm-none-eabi-gcc -print-multi-lib` confirms the `thumb/v6-m/nofp`
multilib required for Cortex-M0+.

## 2. Source layout

```text
~/HB-Universe/TesseraGridPico      this repository (feature branches)
~/HB-Universe/PicoOS               upstream sibling checkout — never modified
~/HB-Universe/picoos-tgp-build     isolated local clone of PicoOS used for
                                   builds (branch tgp/isolated-build at
                                   645e30ada1564fb937b5708fa1b2e0ad899b4058)
~/HB-Universe/pico-sdk             Pico SDK 2.3.1, pinned commit verified:
                                   079c6f39023649b154152db30f1d781e884879bc,
                                   submodules initialized (--depth 1)
~/HB-Universe/TesseraGrid          desktop reference (MIT, Rust) — read-only
```

The sibling `PicoOS` checkout is used only for reading; all builds happen in
the isolated clone so no build artifacts or branches touch it.

## 3. Reproducible build commands

Baseline firmware (all three targets, ≤ 2 jobs for the 3.8 GiB VM):

```sh
export PICO_SDK_PATH=~/HB-Universe/pico-sdk
cd ~/HB-Universe/picoos-tgp-build

cmake -S picocalc -B picocalc/build -DPICO_BOARD=pico -DPICO_PLATFORM=rp2040
cmake --build picocalc/build -j2
picocalc/build/_deps/picotool/picotool uf2 convert --quiet \
    picocalc/build/PicoOS.elf picocalc/build/PicoOS.uf2 --family rp2040

cmake -S picocalc -B picocalc/build-pico2 -DPICO_BOARD=pico2 -DPICO_PLATFORM=rp2350
cmake --build picocalc/build-pico2 -j2
picocalc/build-pico2/_deps/picotool/picotool uf2 convert --quiet \
    picocalc/build-pico2/PicoOS.elf picocalc/build-pico2/PicoOS_pico2.uf2 \
    --family rp2350-arm-s

cmake -S picocalc -B picocalc/build-pico2w -DPICO_BOARD=pico2_w -DPICO_PLATFORM=rp2350
cmake --build picocalc/build-pico2w -j2
picocalc/build-pico2w/_deps/picotool/picotool uf2 convert --quiet \
    picocalc/build-pico2w/PicoOS.elf picocalc/build-pico2w/PicoOS_pico2w.uf2 \
    --family rp2350-arm-s
```

SDK sample applications (proves the `.mapp` toolchain):

```sh
make -C ~/HB-Universe/picoos-tgp-build/tools/sdk
```

TesseraGrid Pico application (external source, isolated build dir):

```sh
make -C ~/HB-Universe/picoos-tgp-build/tools/sdk \
    APP=tessera APP_NAME="TesseraGrid" \
    APP_SRC=~/HB-Universe/TesseraGridPico/app/tessera.c \
    BUILD_DIR=~/HB-Universe/TesseraGridPico/build/mapp
```

Host simulator (same ABI, real gfx core, PNG screenshots):

```sh
make -C ~/HB-Universe/picoos-tgp-build/tools/sim APP=tessera \
    APP_SRC=~/HB-Universe/TesseraGridPico/app/tessera.c
```

Host engine tests (this repository):

```sh
cmake -S engine -B build/host -DCMAKE_BUILD_TYPE=Debug \
      -DTESSERA_SANITIZE=ON
cmake --build build/host -j2 && ctest --test-dir build/host
```

## 4. Constraints and cautions

- **Memory**: keep firmware builds at `-j2` or lower; the VM has 3.8 GiB
  with desktop sessions sharing it.
- **picotool** is fetched and built per build tree by the SDK
  (`_deps/picotool`); first configure needs network access.
- Host ARM64 binaries do **not** run on the Pico; host test results are
  never firmware validation.
- No flashing, publishing or pushing from this host without maintainer
  approval.
