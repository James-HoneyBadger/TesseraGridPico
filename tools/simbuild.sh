#!/bin/sh
# Build TesseraGrid Pico against the unmodified Pico/OS host simulator
# (tools/sim/runtime.c + the real core/gfx.c + core/mixer.c).
#
# Usage: tools/simbuild.sh [--script] [--run]
#   --script  compile the deterministic interaction self-test (TESSERA_SIM_SCRIPT)
#   --run     run the produced binary (screenshots land in $MAPP_SHOTS_DIR
#             or ./shots relative to the cwd)
set -eu

REPO="$(cd "$(dirname "$0")/.." && pwd)"
PICOOS="${PICOOS_BUILD_CLONE:-$HOME/HB-Universe/picoos-tgp-build}"
SIM="$PICOOS/tools/sim"
OUT="$REPO/build/sim"
DEFS=""
# AUTOQUIT_MS is compile-time in the sim runtime; export AUTOQUIT_MS=60000
# before calling this script for longer unattended runs.
[ -n "${AUTOQUIT_MS:-}" ] && DEFS="-DMAPP_AUTOQUIT_MS=${AUTOQUIT_MS}"
NAME=tessera
RUN=0

for arg in "$@"; do
    case "$arg" in
        --script) DEFS="$DEFS -DTESSERA_SIM_SCRIPT"; NAME=tessera_selftest ;;
        --ambient) DEFS="$DEFS -DTESSERA_SIM_SCRIPT -DTESSERA_SIM_AMBIENT"; NAME=tessera_ambient ;;
        --run) RUN=1 ;;
        *) echo "unknown arg: $arg" >&2; exit 2 ;;
    esac
done

mkdir -p "$OUT"
cc -I"$PICOOS/picocalc/src" -I"$SIM" \
   -O2 -g -Wall -Wextra -Wshadow -Wundef -Werror ${DEFS:+$DEFS} \
   -o "$OUT/$NAME" \
   "$SIM/runtime.c" "$REPO/app/tessera.c" \
   "$PICOOS/picocalc/src/core/gfx.c" "$PICOOS/picocalc/src/core/mixer.c" \
   -lz
echo "built $OUT/$NAME"

if [ "$RUN" = 1 ]; then
    cd "$OUT"
    "./$NAME"
fi
