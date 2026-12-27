BUILD_DIR := build
include tests/qa_temp.mk
N64_INST ?= $(CURDIR)/.sdk/cross/opt/libdragon
N64_MKDFS_ROOT := build/mesh-fixture
T3D_INST ?= $(CURDIR)/.sdk/tiny3d-main
include $(N64_INST)/include/n64.mk
include $(T3D_INST)/t3d.mk
N64_CFLAGS += -std=gnu2x -O3 -Wall -Wextra -Isrc
N64_ROM_TITLE := "IW Mesh QA"
build/meshes.dfs: build/mesh-fixture/meshes.bin
build/mesh_bench.o: tests/mesh_bench.c tests/bench_display.h src/block_lz4.h src/mesh_stream.h src/mesh_strip.h src/mesh_pairs.inc src/mesh_batch.h
	@$(CC) -c $(CFLAGS) -o $@ $<
build/MeshBench.elf: build/mesh_bench.o
MeshBench.z64: build/meshes.dfs

build/mesh-fixture/meshes.bin: tests/mesh_bench.py tools/monster_mesh.py tools/formats/monster_compact.py filesystem/monsters.bin filesystem/pbr.bin filesystem/forms.bin filesystem/mega.bin
	python3 -B tests/mesh_bench.py
