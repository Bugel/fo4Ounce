#!/bin/sh
# get_dxvk.sh: DXVK 3.2.1 from its own repository into dxvk/, with this port's changes (dxvk/f4.patch). DXVK_SRC=<folder>: a copy of 3.2.1 you have already (with its submodules)
set -e; cd "$(dirname "$0")/.."; S=${DXVK_SRC:-out/dxvk_src}
[ -d "$S/src" ] || git clone --depth 1 --branch v3.2.1 --recurse-submodules --shallow-submodules https://github.com/doitsujin/dxvk "$S"
rm -rf dxvk/src dxvk/include dxvk/subprojects; cp -r "$S/src" "$S/include" "$S/subprojects" dxvk/; patch -s -p1 -d dxvk < dxvk/f4.patch; mkdir -p dxvk/gen; cp dxvk/fsr/*.h dxvk/gen/; python3 tools/dxvk.py shaders
