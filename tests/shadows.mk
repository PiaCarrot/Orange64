include Makefile
N64_TOOLFLAGS := --toc --title "IslandWalker Shadows"
build/shadows.o: tests/shadows.c
	@$(CC) -c $(CFLAGS) -o $@ $<
Shadows.z64: build/field.dfs
build/Shadows.elf: build/shadows.o $(filter-out build/main.o,$(OBJ))
