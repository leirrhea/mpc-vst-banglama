#!/usr/bin/env bash
# Build Baglama+ for Gen2 MPC (aarch64: MPC Live III / XL / One+ Gen2 / Key 37 Gen2) using Zig.
# Needs a sibling checkout of open-mpc/mpc-vst-plugins (tools/ + wrapper/), or MPC_VST=<path>.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
MPC_VST="${MPC_VST:-$here/../mpc-vst-plugins}"
[ -f "$MPC_VST/tools/gen_vst.py" ] || { echo "need open-mpc/mpc-vst-plugins checkout: set MPC_VST=... (requires tools/gen_vst.py and wrapper/)" >&2; exit 1; }
cd "$here"
OUT="$here/build"
A64="$OUT/aarch64"
mkdir -p "$A64"
[ -f "$OUT/params.h" ] || python3 "$MPC_VST/tools/gen_vst.py" "$here/vst.json" --params-h
zig cc -target aarch64-linux-gnu.2.31 \
  -O2 -Wall -Wextra -Wno-unused-parameter -fPIC -shared -fvisibility=hidden -std=gnu11 -s \
  -I"$OUT" -I"$here/src" -I"$MPC_VST/wrapper" \
  "$here/src/engine.c" "$MPC_VST/wrapper/vst2_wrap.c" \
  -lm -lpthread -ldl -Wl,--no-undefined \
  -o "$A64/baglama.so"
echo "built $A64/baglama.so ($(wc -c < "$A64/baglama.so") bytes)"
# plugin.json + portable folder (with both file32 and file64 when the aarch64 build exists)
if [ -f "$OUT/skin/OpenMPC - VST - Baglama+/version.xml" ]; then
  python3 "$here/post_skin.py"
  python3 "$here/stage_portable.py"
else
  echo "skin not generated yet: run gen_vst.py, then: python3 $here/stage_portable.py"
fi
