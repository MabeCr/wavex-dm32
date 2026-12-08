# SPDX-License-Identifier: GPL-3.0-or-later
# WaveX for the Baofeng DM-32
#   make            firmware: build/wavex-dm32.bin (raw image for 0x0300C000) and build/wavex-dm32-baofeng.bin
#   make sim        the PC simulator: build/sim
#   make web-test   build the web emulator and run tests/web (Node 20+, clang with the wasm32 target)
#   make test       web-test, and the host test of the vote scan decisions
TC     ?= $(HOME)/tc/csky-elf/bin/csky-elf-
CC      = $(TC)gcc
OBJCOPY = $(TC)objcopy
SIZE    = $(TC)size
CFLAGS  = $(EXTRA) -mcpu=ck803s -Os -g -ffunction-sections -fdata-sections -Wall -Wextra -Wno-unused-parameter \
          -ffreestanding -fno-builtin -std=gnu11
LDFLAGS = -nostdlib -nostartfiles -Wl,--gc-sections -Wl,-Map=build/wavex-dm32.map -T src/link.ld
SRC     = src/start.S src/irq.S src/mini.c src/main.c src/boot.c src/board.c src/lcd.c src/keys.c src/gfx.c src/ui.c src/gps.c src/rf.c src/bcast.c src/radio.c src/vote.c src/heard.c src/chans.c src/track.c src/flash.c src/cal.c src/c7000.c src/settings.c src/repeaters.c src/aprs.c src/pocsag.c src/sats.c src/satpass.c src/satclk.c src/satloc.c src/satfollow.c src/satsig.c src/satarm.c src/satalert.c src/satset.c src/satsound.c src/sgp4.c src/fmath.c src/codec.c src/ambe.c src/dmr.c src/voice.c src/fsk4.c src/nxdn.c src/p25.c src/p25fec.c src/p25tx.c src/phy.c src/nxdnfec.c src/nxdntx.c src/analog.c src/dpmr.c src/ysf.c src/ysftx.c src/wxtext.c src/crypt.c src/iddb.c src/net.c src/port.c src/hotspot.c src/rf/dmrFec.c src/rf/dmr_lc.c src/rf/dmrDataFrame.c src/t3.c src/m17.c src/dstar.c src/c2/codec2_fixed_3200.c src/c2/codec2_hifi_3200_dec.c src/c2/pack.c src/mbe/mbe2400.c src/mbe/mbe2400_frame.c src/mbe/mbe2400_tab.c src/mbe/mbe_dsp.c src/mbe/mbe_est.c src/mbe/mbe_q.c src/mbe/mbe_synth.c src/mbe/mbe_tab.c src/mbe/golay.c
IMBE    = $(wildcard src/imbe/*.c)

all: build/wavex-dm32.bin build/wavex-dm32-baofeng.bin

# the IMBE vocoder (third-party, GPL-3.0): its own object, warnings off
build/imbe.o: $(IMBE) src/imbe/*.h | build
	# one unit at -O2: the many small fixed-point helpers (basicop2.c) inline into the vocoder's loops
	cat $(IMBE) > build/imbe_all.c
	$(CC) -mcpu=ck803s -O2 -ffreestanding -std=gnu11 -w -Isrc/imbe -c -o $@ build/imbe_all.c

build/wavex-dm32.elf: $(SRC) build/imbe.o src/*.h | build
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(SRC) build/imbe.o -lgcc
	$(SIZE) $@

build/wavex-dm32.bin: build/wavex-dm32.elf
	$(OBJCOPY) -O binary $< $@

# The Baofeng firmware file layout: "BFUV32-V2", 0xFF to 0xFD, "END", then the image at 0x100
build/wavex-dm32-baofeng.bin: build/wavex-dm32.bin
	python3 -c "import sys; h=bytearray(b'\xff'*256); h[0:9]=b'BFUV32-V2'; h[0xFD:0x100]=b'END'; \
	open('$@','wb').write(bytes(h)+open('$<','rb').read())"

sim: | build
	gcc $(EXTRA) -O1 -Wall -Wextra -Wno-unused-parameter -o build/sim sim/sim.c sim/sim_hw.c src/gfx.c src/ui.c src/gps.c src/radio.c src/vote.c src/heard.c src/chans.c src/track.c src/settings.c src/repeaters.c src/aprs.c src/pocsag.c src/sats.c src/satpass.c src/satclk.c src/satloc.c src/satfollow.c src/satsig.c src/satarm.c src/satalert.c src/satset.c src/satsound.c src/sgp4.c src/fmath.c src/mini.c src/analog.c src/wxtext.c src/crypt.c src/t3.c src/boot.c src/iddb.c

test: web-test | build
	gcc -Wall -Wextra -o build/vote_test tests/vote_test.c src/vote.c && build/vote_test
	gcc -Wall -Wextra -o build/heard_test tests/heard_test.c src/heard.c && build/heard_test
	gcc -Wall -Wextra -o build/satset_test tests/satset_test.c src/satset.c && build/satset_test
	gcc -Wall -Wextra -o build/satsound_test tests/satsound_test.c src/satsound.c src/satset.c && build/satsound_test
	gcc -Wall -Wextra -Wno-unused-parameter -o build/sat_test tests/sat_test.c src/satclk.c src/satloc.c src/satfollow.c src/satsig.c src/satarm.c src/satalert.c src/satpass.c src/sgp4.c src/fmath.c -lm && build/sat_test

web-test: | build
	sh wasm/build.sh
	node --test 'tests/web/*.test.mjs'

build:
	mkdir -p build

clean:
	rm -rf build
.PHONY: all sim test web-test clean
