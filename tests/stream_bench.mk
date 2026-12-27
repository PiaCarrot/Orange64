BUILD_DIR := build
include tests/qa_temp.mk
N64_INST ?= $(CURDIR)/.sdk/cross/opt/libdragon
N64_MKDFS_ROOT := build/stream-fixture
include $(N64_INST)/include/n64.mk
N64_CFLAGS += -std=gnu2x -O3 -Wall -Wextra -Isrc
N64_ROM_TITLE := "IW Streaming QA"
build/stream.dfs: build/stream-fixture/raw.bin
build/stream_bench.o: tests/stream_bench.c tests/bench_display.h src/actor_keys.h src/pose_dma.h src/menu_pages.h src/block_lz4.h src/cast_stream.h src/people_data.h src/packet_dma.h src/atlas_stream.h src/word_archive.h src/collision_rows.h src/tile_rows.h src/world.h build/tile_rows.inc
	@$(CC) -c $(CFLAGS) -o $@ $<
build/stream_words.o: src/word_archive.c src/word_archive.h src/pose_dma.h
	@mkdir -p build
	@$(CC) -c $(CFLAGS) -O2 -o $@ $<
build/StreamBench.elf: build/stream_bench.o build/stream_words.o
StreamBench.z64: build/stream.dfs

# Include the actual cartridge packets, and keep the original assets as references.
ATLAS := build/collision.bin build/indoors.atl build/yambera.atl build/words.bin
ORIGINAL := filesystem/indoors.ci4 filesystem/yambera.bin filesystem/bag.notes filesystem/island.bin filesystem/info.bin
build/stream-fixture/raw.bin: $(ATLAS) $(ORIGINAL) filesystem/motion.bin art/motion.bin tests/stream_bench.mk filesystem/bag.icons filesystem/chart.bin tools/menu_pages.py tools/formats/monster_compact.py tools/people_codec.py filesystem/people.bin src/people_data.h
	@mkdir -p build/stream-fixture
	cp $(ATLAS) $(ORIGINAL) filesystem/motion.bin build/stream-fixture/
	python3 -B tools/menu_pages.py --expand --output build/stream-source
	cp build/stream-source/chart.bin build/stream-fixture/chart.raw
	cp build/stream-source/bag.icons build/stream-fixture/bag.raw
	cp filesystem/chart.bin filesystem/bag.icons build/stream-fixture/
	python3 -B tools/people_codec.py --expand filesystem/people.bin build/stream-fixture/people.raw
	cp filesystem/people.bin build/stream-fixture/
	cp art/motion.bin $@
