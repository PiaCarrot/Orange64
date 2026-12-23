include Makefile
N64_TOOLFLAGS := --toc --title "IslandWalker Weather"
build/weather_view.o: tests/weather_view.c src/world.h
	@$(CC) -c $(CFLAGS) -o $@ $<
WeatherView.z64: build/field.dfs
build/WeatherView.elf: build/weather_view.o $(filter-out build/main.o,$(OBJ))
