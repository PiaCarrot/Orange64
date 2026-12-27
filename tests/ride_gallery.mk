include Makefile
RideGallery.z64: N64_ROM_TITLE := "Orange 64 Rides"
RideGallery.z64: N64_ROM_SAVETYPE := none
RideGallery.z64: N64_ROM_RTC :=
build/ride_gallery.o: tests/ride_gallery.c tests/ride_roster.h src/adventure.c src/ride.inc src/adventure.h src/world.h build/adventure.o tests/ride_gallery.mk
	@$(CC) -c $(CFLAGS) -o $@ $<
RideGallery.z64: build/field.dfs tests/ride_gallery.mk
build/ride_lens.o: tests/ride_lens.c src/scene.c src/saddle.inc build/scene.o tests/ride_gallery.mk
	@$(CC) -c $(CFLAGS) -O2 -fno-ipa-cp-clone -o $@ $<
build/RideGallery.elf: build/ride_gallery.o build/ride_lens.o $(filter-out build/main.o build/adventure.o build/scene.o,$(OBJ))

build/ride_roster: tests/ride_roster.c tests/ride_roster.h $(HOST_RPG) tests/ride_gallery.mk
	@cc $(HOST_FLAGS) $< $(HOST_RPG) -lm -o $@
build/ride_roster.tsv: build/ride_roster
	@$< > $@
RIDE_FRAMES ?= build/ride-frames
RIDE_ALBUM ?= build/ride-gallery
.PHONY: ride-gallery
ride-gallery: RideGallery.z64 build/ride_roster.tsv
	@IW_REPLAY_DIR="$(RIDE_FRAMES)" IW_ROM=$< IW_DRAM=8 /usr/bin/python3 -B tests/ride_gallery.py
	@python3 -B tests/ride_album.py build/ride_roster.tsv "$(RIDE_FRAMES)" "$(RIDE_ALBUM)" --zip
