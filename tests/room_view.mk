include Makefile
N64_TOOLFLAGS := --toc --title "IslandWalker Rooms"
build/room_view.o: tests/room_view.c tests/room_fixture.h src/world.h
	@$(CC) -c $(CFLAGS) -o $@ $<
RoomView.z64: build/field.dfs
build/RoomView.elf: build/room_view.o $(filter-out build/main.o,$(OBJ))
build/scene.o: src/rooms.inc src/island_rooms.inc src/terminal.inc src/indoors.h
