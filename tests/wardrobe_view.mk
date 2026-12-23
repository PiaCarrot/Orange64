# Native test. Exercise the actual actor cache, page DMA and both meshes.
include Makefile
N64_TOOLFLAGS := --toc --title "IslandWalker Cast"
build/wardrobe_view.o: tests/wardrobe_view.c src/scene.c build/scene.o
	@$(CC) -c $(CFLAGS) -o $@ $<
build/wardrobe_bank.o: tests/wardrobe_bank.c src/actors.c build/actors.o
	@$(CC) -c $(CFLAGS) -o $@ $<
Wardrobe.z64: build/field.dfs
build/Wardrobe.elf: build/wardrobe_view.o build/wardrobe_bank.o $(filter-out build/main.o build/actors.o build/scene.o,$(OBJ))
