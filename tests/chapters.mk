# Inspect a scene in isolation using the same render loop as the release.
include Makefile
N64_TOOLFLAGS := --toc --title "IW64 Story Scenes"
build/chapters.o: tests/chapters.c tests/story.c src/main.c
	@$(CC) -c $(CFLAGS) -Isrc -o $@ $<
Chapters.z64: build/field.dfs
build/Chapters.elf: build/chapters.o $(filter-out build/main.o,$(OBJ))
