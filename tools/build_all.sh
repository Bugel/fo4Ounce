#!/bin/sh
# build_all.sh: from f4_decomp, your Fallout4.exe and this repository to switch/fo4.nro. Finished steps are skipped when it is started again.
# JOBS=n: how many compile at once. F4_CLANG=<path>: a clang made by clang/build.sh earlier.
set -e; cd "$(dirname "$0")/.."; J=${JOBS:-$(nproc)}; mkdir -p out/s out/x86 out/elf out/clang; say() { echo "== $*"; }
python3 tools/exe_check.py ../game/Fallout4.exe
[ -n "$F4_CLANG" ] || [ -x out/clang/clang-f4x ] || { say "the compiler"; sh clang/build.sh; }
[ -d shim/case ] || python3 tools/case_links.py
[ -d out/tree/src ] || { say "a copy of the source, with the changes clang needs"; python3 tools/patch.py; }
if [ ! -s gen/readable.json ]; then
  say "what the exe tells about its functions"
  objdump -d -M intel --no-show-raw-insn ../game/Fallout4.exe > out/s/exe.dis; ln -sf ../s/exe.dis out/x86/0.s
  python3 tools/imports.py; python3 tools/regs.py; python3 tools/stack.py; python3 tools/vtables.py
fi
say "the game, for ARM"; python3 tools/build.py --jobs "$J"
if [ ! -e out/fixed ]; then
  say "corrected functions"; rm -rf out/fix_o; mkdir -p out/fix_o
  (cd fix; ls *.cpp | sed 's/\.cpp//') | F4_ELF=$PWD/out/fix_o xargs -P "$J" -n 1 python3 tools/fix.py
  for f in out/fix_o/z*; do cp "$f" "out/elf/0w$(basename "$f" | cut -c2-)"; done   # first in the order of the link: they win
  python3 tools/aligned.py out/elf; python3 tools/offsets.py out/elf; : > out/fixed
fi
say "Microsoft's stream classes, names and tables"; python3 tools/msvcp.py out/elf; F4_ELF=$PWD/out/elf python3 tools/names.py; F4_ELF=$PWD/out/elf python3 tools/gen.py
[ -d dxvk/src ] || { say "DXVK's source"; sh tools/get_dxvk.sh; }
say "DXVK"; sh tools/dxvk.sh
if [ ! -s out/ouncevk/libouncevk.a ]; then
  mkdir -p out/ouncevk; podman run --rm -v "$PWD:/src" -w /src fo4-ounce sh -c '/opt/devkitpro/devkitA64/bin/aarch64-none-elf-objcopy --globalize-symbol=nvk_CmdWriteBufferMarker2AMD /opt/devkitpro/portlibs/switch2/lib/libouncevk.a out/ouncevk/libouncevk.a'
fi
say "the app"; sh tools/nro.sh; ls -l switch/fo4.nro
