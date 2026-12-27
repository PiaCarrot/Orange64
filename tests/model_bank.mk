# Exercise the real cartridge loader, including DMA and in-place expansion.
include Makefile
N64_TOOLFLAGS := --toc --title "IslandWalker Models"
build/verify_bank.o: tests/model_bank.c src/monsters.c build/monsters.o
	@$(CC) -c $(CFLAGS) -o $@ $<
# Only this loader audit needs both sets of icons. Preserve the game DFS.
build/models.dfs: Makefile tests/model_bank.mk tools/romfs.py $(CART_FILES) filesystem/monster.icons
	@python3 -B tools/romfs.py "$(N64_MKDFS)" $@ $(CART_FILES) filesystem/monster.icons
Models.z64: build/models.dfs
build/Models.elf: build/verify_bank.o $(filter-out build/main.o build/monsters.o,$(OBJ))
