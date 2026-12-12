# CEMPLAY - CosmosEx Media Player : programme (.PRG) et accessoire (.ACC)
# Chaine : m68k-atari-mint-gcc (Vincent Riviere) + gemlib
CC      = m68k-atari-mint-gcc
STRIP   = m68k-atari-mint-strip
FLAGS   = m68k-atari-mint-flags
CFLAGS  = -m68000 -Os -fomit-frame-pointer -Wall -Wno-multichar -Wno-pointer-sign
LDLIBS  = -lgem
COMMON  = build/hw.o build/ce.o build/engine.o build/playlist.o build/lang.o build/tags.o build/charset.o build/vis.o build/ymirq.o

$(shell mkdir -p build)

all: build/CEMPLAY.PRG build/CEMPLAY.ACC

build/vis.o: src/vis.c src/vis.h src/vistab.inc
	$(CC) -m68000 -O2 -fomit-frame-pointer -Wall -c $< -o $@

build/%.o: src/%.c src/*.h
	$(CC) $(CFLAGS) -c $< -o $@

build/main_acc.o: src/main.c src/*.h
	$(CC) $(CFLAGS) -DCEMP_ACC -c $< -o $@

build/ymirq.o: src/ymirq.S src/ymtab.inc
	$(CC) -m68000 -Wa,-Isrc -c $< -o $@

build/CEMPLAY.PRG: build/main.o $(COMMON)
	$(CC) $(CFLAGS) -o $@ $^ $(LDLIBS)
	$(STRIP) $@
	# tout en ST-RAM : le DMA (disque et son) ne voit pas la TT-RAM
	$(FLAGS) --mno-fastram --mno-fastalloc --mfastload $@

build/CEMPLAY.ACC: build/main_acc.o $(COMMON)
	$(CC) $(CFLAGS) -o $@ $^ $(LDLIBS)
	$(STRIP) $@
	$(FLAGS) --mno-fastram --mno-fastalloc --mfastload $@

clean:
	rm -f build/*.o build/CEMPLAY.PRG build/CEMPLAY.ACC
