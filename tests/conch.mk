include Makefile
N64_TOOLFLAGS := --toc --title "IslandWalker shell"
build/conch.o: tests/conch.c
	@$(CC) -c $(CFLAGS) -DIW_TEST_VIEW -o $@ $<
Conch.z64: build/field.dfs
build/Conch.elf: build/conch.o $(filter-out build/main.o,$(OBJ))
