BUILD_DIR := build
include tests/qa_temp.mk
N64_INST ?= $(CURDIR)/.sdk/cross/opt/libdragon
N64_MKDFS_ROOT := build/pose-fixture
include $(N64_INST)/include/n64.mk
N64_CFLAGS += -std=gnu2x -O2 -Wall -Wextra -Isrc
N64_ROM_TITLE := "IW Pose QA"
build/poses.dfs: build/pose-fixture/poses.bin
build/pose_bench.o: tests/pose_bench.c tests/bench_display.h src/pose_stream.h src/pose_dma.h src/motion_tables.inc
	@$(CC) -c $(CFLAGS) -o $@ $<
build/PoseBench.elf: build/pose_bench.o
PoseBench.z64: build/poses.dfs

build/pose-fixture/poses.bin: tests/pose_bench.py tools/monster_motion.py tools/formats/monster_compact.py filesystem/monsters.bin filesystem/pbr.bin filesystem/forms.bin filesystem/mega.bin
	python3 -B tests/pose_bench.py
