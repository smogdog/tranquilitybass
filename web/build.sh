#!/bin/sh
# Builds the browser preview: firmware C -> tqb.wasm
set -e
clang --target=wasm32 -O2 -nostdlib -ffreestanding -fno-builtin -DTQB_FREESTANDING -w \
  -Wl,--no-entry -Wl,--export=web_L -Wl,--export=web_R -Wl,--export=web_fb -Wl,--export=web_init \
  -Wl,--export=web_audio -Wl,--export=web_draw -Wl,--export=web_input -Wl,--export=web_state -Wl,--export=web_blob -Wl,--export=web_take_save -Wl,--export=web_load -Wl,--export=web_saved \
  -Wl,--initial-memory=2097152 -Wl,-z,stack-size=65536 \
  -o tqb.wasm web.c ../app/fw/engine.c ../app/fw/main.c ../app/fw/ui.c ../app/fw/clips_data.c
ls -l tqb.wasm
