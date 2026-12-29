#!/bin/sh
# nro.sh [make args]: build switch/fo4.nro in the Switch 2 toolchain container
set -e; cd "$(dirname "$0")/.."
exec podman run --rm -v "$PWD:/src" -w /src/switch -e DEVKITPRO=/opt/devkitpro fo4-ounce sh -c '. /opt/devkitpro/switch2vars.sh >/dev/null 2>&1; export PATH=/opt/devkitpro/tools/bin:$PATH; exec make "$@"' sh "$@"
