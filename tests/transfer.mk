# ONLY for isolated regression sessions. Never package with normal builds.
include Makefile
.DEFAULT_GOAL := TransferTest.z64
TransferTest.z64: N64_ROM_TITLE := "IW64 Link Fixture"
build/transfer_fixture.o: tests/transfer_fixture.c tests/gbc_cart.c
	@mkdir -p build
	@$(CC) -c $(CFLAGS) -Isrc -o $@ $<
TransferTest.z64: Makefile tests/transfer.mk build/field.dfs
build/TransferTest.elf: build/transfer_fixture.o $(filter-out build/transfer_device.o,$(OBJ))
-include build/transfer_fixture.d
