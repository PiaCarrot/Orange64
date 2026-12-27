# Standalone harbor camera checks. No story, save chip or field edits.
include Makefile
.DEFAULT_GOAL := Showboat.z64
N64_TOOLFLAGS := --toc --title "Kinnow Showboat" --region E
N64_ROM_SAVETYPE :=
N64_ROM_RTC :=
build/showboat_view.o: tests/showboat_view.c src/showboat.inc src/air_kinnow.inc build/scene.o
	@$(CC) -c $(CFLAGS) -o $@ $<
Showboat.z64: build/field.dfs
build/Showboat.elf: build/showboat_view.o $(filter-out build/main.o build/scene.o build/save.o build/save_menu.o build/cartridge.o,$(OBJ))
-include build/showboat_view.d
