#!/usr/bin/env bash
# Build Baglama+ for MPC (armv7, Gen1) using Zig's bundled C cross-compiler.
# Needs a sibling checkout of open-mpc/mpc-vst-plugins (tools/ + wrapper/), or MPC_VST=<path>.
# Run: bash build_armv7.sh   (from this repo root, or via w64devkit bash on Windows)
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
MPC_VST="${MPC_VST:-$here/../mpc-vst-plugins}"
[ -f "$MPC_VST/tools/gen_vst.py" ] || { echo "need open-mpc/mpc-vst-plugins checkout: set MPC_VST=... (requires tools/gen_vst.py and wrapper/)" >&2; exit 1; }
cd "$here"
OUT="$here/build"
mkdir -p "$OUT"
[ -f "$OUT/params.h" ] || python3 "$MPC_VST/tools/gen_vst.py" "$here/vst.json" --params-h
zig cc -target arm-linux-gnueabihf.2.31 \
  -O2 -Wall -Wextra -Wno-unused-parameter -fPIC -shared -fvisibility=hidden -std=gnu11 -s \
  -I"$OUT" -I"$here/src" -I"$MPC_VST/wrapper" \
  "$here/src/engine.c" "$MPC_VST/wrapper/vst2_wrap.c" \
  -lm -lpthread -ldl -Wl,--no-undefined \
  -o "$OUT/baglama.so"
echo "built $OUT/baglama.so ($(wc -c < "$OUT/baglama.so") bytes)"
# plugin.json + portable/<Manufacturer> - VST - <Name>/ for MPC OS 3.10.1+ (needs the skin from gen_vst.py)
if [ -f "$OUT/skin/OpenMPC - VST - Baglama+/version.xml" ]; then
  python3 "$here/post_skin.py"
  python3 "$here/stage_portable.py"
else
  echo "skin not generated yet: run gen_vst.py, then: python3 $here/stage_portable.py"
fi
