#!/bin/bash
# Builds ../dist/vc-sandbox.server-patcher.geode (needs i686-w64-mingw32-gcc and python3)
set -e
cd "$(dirname "$(readlink -f "$0")")"
mkdir -p ../dist; t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
i686-w64-mingw32-gcc -Os -Wall -fno-builtin -mno-sse -shared -static-libgcc -s -o "$t/mod.dll" mod.c
python3 ../pack.py ../dist/vc-sandbox.server-patcher.geode mod.json "$t/mod.dll"
echo built dist/vc-sandbox.server-patcher.geode
