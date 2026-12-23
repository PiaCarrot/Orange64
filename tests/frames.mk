# The playable game loop including input, audio, streaming and the 30 Hz cap.
include Makefile
N64_TOOLFLAGS := --toc --title "IslandWalker Timing"
build/trace.o: src/main.c
	@$(CC) -c $(CFLAGS) -DIW_FRAME_TRACE -o $@ $<
Frames.z64: build/field.dfs
build/Frames.elf: build/trace.o $(filter-out build/main.o,$(OBJ))
