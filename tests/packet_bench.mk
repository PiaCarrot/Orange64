include Makefile
N64_TOOLFLAGS := --toc --title "IW Field Packets"
build/packet_bench.o: tests/packet_bench.c tests/bench_display.h build/houses.o src/packet_dma.h src/prop_stream.h src/stamp_cache.h
	@$(CC) -c $(CFLAGS) -o $@ $<
build/PacketBench.elf: build/packet_bench.o $(filter-out build/main.o build/houses.o,$(OBJ))
PacketBench.z64: build/packets.dfs
build/packets.dfs: N64_MKDFS_ROOT := build/packet-fixture
build/packets.dfs: build/packet-fixture/packets.bin
build/packet-fixture/packets.bin: tests/packet_bench.py tools/field_packets.py filesystem/houses.bin filesystem/scenery.bin filesystem/party.ci4
	python3 -B tests/packet_bench.py
