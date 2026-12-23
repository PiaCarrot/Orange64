include Makefile
N64_TOOLFLAGS := --toc --title "IslandWalker Sight"
N64_LDFLAGS += --wrap actor_draw_step
build/room_sight.o: tests/room_sight.c tests/room_fixture.h src/world.h
	@$(CC) -c $(CFLAGS) -o $@ $<
Sight.z64: tests/room_sight.mk build/field.dfs
build/Sight.elf: build/room_sight.o $(filter-out build/main.o,$(OBJ))
