#!/bin/sh
# The web emulator (wavexradio.com/dm32/try): the UI and radio code for WebAssembly. No codeplug, no private zone.
cd "$(dirname "$0")/.." && clang --target=wasm32 -O2 -nostdlib -ffreestanding -DWASM -Iwasm/inc -Wl,--no-entry -Wl,--export-memory -Wl,-z,stack-size=262144 -Wl,--strip-all \
 -o build/wavex-dm32.wasm wasm/web.c wasm/demo.c sim/sim_hw.c src/gfx.c src/ui.c src/gps.c src/radio.c src/vote.c src/heard.c src/chans.c src/track.c src/settings.c src/repeaters.c src/aprs.c src/pocsag.c src/sats.c src/satpass.c src/satclk.c src/satloc.c src/satfollow.c src/satsig.c src/satarm.c src/satalert.c src/satset.c src/satsound.c src/sgp4.c src/fmath.c src/mini.c src/analog.c src/wxtext.c src/crypt.c src/t3.c src/boot.c src/iddb.c
