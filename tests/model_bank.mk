# Exercise the real cartridge loader, including DMA and in-place expansion.
include Makefile
N64_TOOLFLAGS := --toc --title "IslandWalker Models"
build/verify_bank.o: tests/model_bank.c src/monsters.c build/monsters.o
	@$(CC) -c $(CFLAGS) -o $@ $<
Models.z64: build/field.dfs
build/Models.elf: build/verify_bank.o $(filter-out build/main.o build/monsters.o,$(OBJ))
