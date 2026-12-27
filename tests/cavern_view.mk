include Makefile
CavernView.z64: N64_ROM_TITLE := "IslandWalker Caves"
N64_LDFLAGS += --wrap actor_draw_field
build/cavern_view.o: tests/cavern_view.c src/scene.h src/world.h
	@$(CC) -c $(CFLAGS) -Os -o $@ $<
CavernView.z64: tests/cavern_view.mk build/field.dfs
build/CavernView.elf: build/cavern_view.o $(filter-out build/main.o,$(OBJ))
