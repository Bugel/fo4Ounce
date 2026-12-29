#!/bin/sh
# dxvk.sh [ninja args]: DXVK for the Switch, out/dxvk_switch/libf4d3d11.a, in the toolchain container
set -e; cd "$(dirname "$0")/.."; [ -d dxvk/gen ] || python3 tools/dxvk.py shaders; python3 tools/dxvk.py switch
exec podman run --rm -v "$PWD:/src" -w /src/out/dxvk_switch fo4-ounce ninja "$@"
