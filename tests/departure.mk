include Makefile
N64_TOOLFLAGS := --toc --title "IslandWalker Flight"
build/depart.o: src/main.c
	@$(CC) -c $(CFLAGS) -DIW_DEPARTURE -o $@ $<
Departure.z64: build/field.dfs
build/Departure.elf: build/depart.o $(filter-out build/main.o,$(OBJ))
