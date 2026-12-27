# The program and fixture together are small. Only the in-memory image
# given to the emulator contains the 64 or 128 MiB address range.
include Makefile
.DEFAULT_GOAL := CartWindow.z64
CartWindow.z64 CartWindowRMG.z64: N64_TOOLFLAGS := --toc --title "IW Address QA" --region E
CartWindow.z64 CartWindowRMG.z64: N64_ED64ROMCONFIGFLAGS :=
build/window.dfs: N64_MKDFS_ROOT := build/window-fixture
build/window-fixture/stamp.bin: tests/rom_window.mk
	@mkdir -p build/window-fixture
	@printf 'IslandWalker64QA' >$@
build/window.dfs: build/window-fixture/stamp.bin
build/window.o: tests/rom_window.c tests/rom_window.mk
	@$(CC) -c $(CFLAGS) -o $@ $<
build/CartWindow.elf build/CartWindowRMG.elf: build/window.o build/display_fill.o
build/CartWindowRMG.elf: build/rmg_irq.o build/rmg_runtime.o
CartWindow.z64 CartWindowRMG.z64: build/window.dfs
