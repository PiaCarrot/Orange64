include Makefile
N64_TOOLFLAGS := --toc --title "IslandWalker Shores"
build/shores.o: tests/shores.c
	@$(CC) -c $(CFLAGS) -Os -o $@ $<
Shores.z64: build/field.dfs
build/Shores.elf: build/shores.o $(filter-out build/main.o,$(OBJ))
