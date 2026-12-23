include Makefile
N64_TOOLFLAGS := --toc --title "IslandWalker People"
build/people.o: tests/people.c
	@$(CC) -c $(CFLAGS) -o $@ $<
People.z64: build/field.dfs
build/People.elf: build/people.o $(filter-out build/main.o,$(OBJ))
