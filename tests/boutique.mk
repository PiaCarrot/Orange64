# Standalone fitting room. No save chip, campaign entry point or title menu.
# make -f tests/boutique.mk boutique-test
# make -f tests/boutique.mk boutique-check
ifeq ($(MAKECMDGOALS),boutique-test)
.PHONY: boutique-test
boutique-test:
	@mkdir -p build
	cc -std=c11 -Wall -Wextra -Werror -O2 -Isrc tests/boutique.c src/boutique.c -o build/test_boutique
	@build/test_boutique
else
include Makefile
.DEFAULT_GOAL := Boutique.z64
# Inherit the normal 64 MiB layout. Only this target disables saves and RTC.
Boutique.z64: N64_ROM_TITLE := "IW64 Citrus Boutique"
Boutique.z64: N64_ROM_SAVETYPE := none
Boutique.z64: N64_ROM_RTC :=

build/boutique_main.o: tests/boutique_main.c src/boutique.inc src/boutique.h build/hud.o
	@mkdir -p build
	@$(CC) -c $(CFLAGS) -o $@ $<
Boutique.z64: Makefile tests/boutique.mk build/field.dfs
build/Boutique.elf: build/boutique_main.o $(filter-out build/main.o build/hud.o build/cartridge.o build/save.o build/save_menu.o,$(OBJ))
.PHONY: boutique-check
boutique-check: Boutique.z64
	@python3 -B tools/check_rom.py $<
-include build/boutique_main.d
endif
