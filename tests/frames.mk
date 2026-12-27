# The playable game loop including input, audio, streaming and the 30 Hz cap.
include Makefile
# Keep the release region and padding. Building both targets in one make
# invocation must never replace the playable cartridge's title or header.
Frames.z64: N64_ROM_TITLE := "IslandWalker Timing"
build/trace.o: src/main.c
	@$(CC) -c $(CFLAGS) -DIW_FRAME_TRACE -o $@ $<
Frames.z64: tests/frames.mk build/field.dfs
build/Frames.elf: build/trace.o $(filter-out build/main.o,$(OBJ))
