# Instrumented ROM for measuring renderer cost, independent of game code.
include tests/views.mk
build/layers.o: tests/views.c
	@$(CC) -c $(CFLAGS) -DMEASURE_LAYER -o $@ $<
build/layer_scene.o: src/scene.c art/island.rgba16
	@$(CC) -c $(CFLAGS) -DMEASURE_LAYER -o $@ $<
Layers.z64: build/field.dfs
build/Layers.elf: build/layers.o build/display_fill.o build/world.o build/island_time.o build/sector.o build/overworld.o build/terrain.o build/light.o build/houses.o build/house_mesh.o build/layer_scene.o build/actors.o build/hud.o
