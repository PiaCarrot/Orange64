# Use the game's actual DMA loads, fade code and mixer.
include Makefile
N64_TOOLFLAGS := --toc --title "IslandWalker Sounds"
build/effect_bank.o: tests/effect_bank.c build/cries.o src/cries.c
	@$(CC) -c $(CFLAGS) -O3 -o $@ $<
Sounds.z64: build/field.dfs
build/Sounds.elf: build/effect_bank.o $(filter-out build/main.o build/cries.o,$(OBJ))
