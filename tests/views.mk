# Fast development cartridge for deterministic comparison shots only.
include Makefile
N64_TOOLFLAGS := --toc --title "IslandWalker QA"
build/views.o: tests/views.c
	@$(CC) -c $(CFLAGS) -DIW_TEST_VIEW -o $@ $<
Views.z64: build/field.dfs
build/Views.elf: build/views.o $(filter-out build/main.o,$(OBJ))
