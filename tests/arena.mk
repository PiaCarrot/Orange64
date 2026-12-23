include Makefile
N64_TOOLFLAGS := --toc --title "IslandWalker Arena"
build/arena.o: tests/arena.c tests/doll.inc
	@$(CC) -c $(CFLAGS) -o $@ $<
Arena.z64: build/field.dfs
build/Arena.elf: build/arena.o $(filter-out build/main.o,$(OBJ))
