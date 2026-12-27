# Same 64 MiB game with an on-console status line.
include Makefile
IslandWalker64-Hardware.z64: N64_ROM_TITLE := "IW64 Hardware"
build/hw_main.o: src/main.c
	@$(CC) -c $(CFLAGS) -DIW_HARDWARE -o $@ $<
build/hw_hud.o: src/hud.c
	@$(CC) -c $(CFLAGS) -DIW_HARDWARE -o $@ $<
IslandWalker64-Hardware.z64: Makefile tests/hardware.mk build/field.dfs
build/IslandWalker64-Hardware.elf: Makefile tests/hardware.mk build/hw_main.o build/hw_hud.o $(filter-out build/main.o build/hud.o,$(OBJ))
