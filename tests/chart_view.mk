include Makefile
N64_TOOLFLAGS := --toc --title "IslandWalker Sea Map"
build/chart_view.o: tests/chart_view.c src/world.h
	@$(CC) -c $(CFLAGS) -o $@ $<
ChartView.z64: build/field.dfs
build/field.dfs: filesystem/chart.bin
build/ChartView.elf: build/chart_view.o $(filter-out build/main.o build/house_mesh.o,$(OBJ))
