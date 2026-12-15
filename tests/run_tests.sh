#!/bin/sh
# Tranquility Bass: the host simulator's checks (fm1-base host/plat_host.c), then the native engine test.
set -e
here=$(cd "$(dirname "$0")/.." && pwd)
cd "$here"
python3 base/tools/build.py app --host
app/build/host/tqbass_host app/tests/basic.txt app/build/host
cd test && cc -O2 -w -o harness harness.c ../app/fw/engine.c ../app/fw/main.c ../app/fw/ui.c ../app/fw/clips_data.c -lm && ./harness 16 && rm -f harness *.ppm out.wav
