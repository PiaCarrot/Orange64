include Makefile
N64_TOOLFLAGS := --toc --title "IslandWalker QA"
build/features.o: tests/features.c tests/size_replay.inc tests/coach_replay.inc tests/capture_replay.inc
	@$(CC) -c $(CFLAGS) -o $@ $<
Features.z64: build/field.dfs
build/Features.elf: build/features.o $(filter-out build/main.o,$(OBJ))
