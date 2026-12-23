include Makefile
N64_TOOLFLAGS := --toc --title "IslandWalker Panels"
build/panels.o: tests/panels.c
	@$(CC) -c $(CFLAGS) -o $@ $<
Panels.z64: build/field.dfs
build/Panels.elf: build/panels.o $(filter-out build/main.o,$(OBJ))
