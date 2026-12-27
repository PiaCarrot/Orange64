BUILD_DIR := build
N64_INST ?= $(CURDIR)/.sdk/cross/opt/libdragon
export N64_INST
include tests/qa_temp.mk
N64_MKDFS_ROOT := build/page-fixture
T3D_INST ?= $(CURDIR)/.sdk/tiny3d-main
include $(N64_INST)/include/n64.mk
include $(T3D_INST)/t3d.mk
N64_CFLAGS += -std=gnu2x -O2 -Wall -Wextra
N64_ROM_TITLE := "IW Texture QA"
build/pages.dfs: build/page-fixture/pages.bin
build/page_test.o: tests/texture_pages.c src/actor_mesh.h src/rig_data.h src/coach_stream.h src/mesh_strip.h src/mesh_pairs.inc src/texture_page.h src/texture_delta.h src/texture_steps.inc src/packet_dma.h src/pose_dma.h src/block_lz4.h
	@$(CC) -c $(CFLAGS) -o $@ $<
build/TexturePages.elf: build/page_test.o
TexturePages.z64: build/pages.dfs
