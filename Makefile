.DEFAULT_GOAL := all
BUILD_DIR := build
SOURCE_DIR := src
N64_INST ?= $(CURDIR)/.sdk/cross/opt/libdragon
export N64_INST
T3D_INST ?= $(CURDIR)/.sdk/tiny3d-main
include $(N64_INST)/include/n64.mk
include $(T3D_INST)/t3d.mk

N64_ROM_TITLE := "IslandWalker 64"
N64_ROM_REGION := E
N64_ROM_RTC := 1
N64_ROM_SAVETYPE := flashram
N64_ROM_CONTROLLER1 := n64
# n64tool excludes its 4096-byte IPL3 header from --size.
N64_TOOLFLAGS += --size 67104768
N64_LDFLAGS += --wrap rspq_highpri_begin --wrap rspq_highpri_end --wrap rspq_highpri_sync
N64_LDFLAGS += --wrap sys_hw_memset --wrap sys_hw_memset16 --wrap sys_hw_memset32 --wrap sys_hw_memset64
N64_CFLAGS += -std=gnu2x -O2 -Wall -Wextra
# SDK paths also appear in inline assertions and on-cartridge backtraces.
# Keep those paths stable when a checkout shares an external toolchain.
N64_CFLAGS += -ffile-prefix-map="$(N64_INST)"=libdragon -ffile-prefix-map="$(T3D_INST)"=tiny3d
OBJ := $(addprefix build/, main.o save.o save_menu.o cartridge.o display_fill.o world.o island_time.o sector.o overworld.o terrain.o light.o atlas.o houses.o scene.o actors.o hud.o sound.o sequence.o monsters.o party.o battle_data.o battle.o bag.o mart.o trials.o challengers.o island_text.o pack.o story_text.o duel.o forms.o cries.o indoors.o departure.o story.o adventure.o ball_colors.o move_fx.o trainers.o practice.o growth.o boxes.o care.o encounter.o rewards.o records.o progression.o info.o)

.PHONY: all check music music-test terrain lighting buildings
all: IslandWalker64.z64
	@python3 tools/check_rom.py $<

$(BUILD_DIR)/IslandWalker64.elf: $(OBJ)
IslandWalker64.z64: Makefile build/field.dfs
TRACKS := $(shell awk -F'"' '/^CUE/{print $$2}' src/scores.def)
MUSIC := $(addprefix filesystem/,$(addsuffix .mid,$(TRACKS))) filesystem/IslandWalker64.sf64
filesystem/motion.bin: art/motion.bin
	cp $< $@
filesystem/indoors.ci4: art/indoors.ci4
	cp $< $@
filesystem/moves.bin: art/moves.bin tools/move_fx.py tools/monster_codec.py tools/pack_ground.py
	python3 -B tools/move_fx.py --compact
filesystem/effects.bin: tools/effects.py tools/mega_rescore.py tools/sound_blocks.py tools/monster_compact.py src/effects.def $(wildcard art/sounds/iw/*.wav)
	python3 tools/effects.py
build/field.dfs: Makefile filesystem/scenery.bin filesystem/sight.bin filesystem/routes.bin filesystem/shores.bin filesystem/island.bin filesystem/houses.bin filesystem/chart.bin filesystem/info.bin filesystem/bag.notes filesystem/effects.bin filesystem/indoors.ci4 filesystem/people.bin filesystem/coaches.bin filesystem/versus.bin filesystem/cries.bin filesystem/motion.bin filesystem/monsters.bin filesystem/monster.icons filesystem/party.ci4 filesystem/moves.bin filesystem/actions.bin filesystem/move.sfx filesystem/mega.bin filesystem/forms.bin filesystem/pbr.bin filesystem/pbrfx.bin filesystem/bag.icons filesystem/field.bin filesystem/horizon.ci8 $(MUSIC)
# Authoring target. The packed assets are included for ordinary builds.
terrain:
	python3 tools/pack_ground.py
lighting:
	python3 tools/lighting.py
# WSL can use the Windows Python environment and the local Downloads
# archives. A native build can set MUSIC_PYTHON and MUSIC_INPUTS directly.
MUSIC_PYTHON ?= $(shell if command -v python.exe >/dev/null 2>&1 && grep -qi microsoft /proc/sys/kernel/osrelease 2>/dev/null; then echo python.exe; else echo python3; fi)
MUSIC_STAGE ?= build/islesound/music
MUSIC_INPUTS ?=
music:
	$(MUSIC_PYTHON) -B -X utf8 tools/ensemble.py $(MUSIC_INPUTS) --out "$(MUSIC_STAGE)"
	$(N64_AUDIOCONV) -o "$(MUSIC_STAGE)/cart" --sf-compress 1 "$(MUSIC_STAGE)/IslandWalker64.sf2"
	$(MUSIC_PYTHON) -B -X utf8 tests/ensemble_assets.py --out "$(MUSIC_STAGE)"
	@set -e; for name in $(notdir $(MUSIC)); do \
		cmp -s "$(MUSIC_STAGE)/cart/$$name" "filesystem/$$name" || cp "$(MUSIC_STAGE)/cart/$$name" "filesystem/$$name"; \
	done
	@cmp -s "$(MUSIC_STAGE)/score_expectations.inc" tests/score_expectations.inc || cp "$(MUSIC_STAGE)/score_expectations.inc" tests/score_expectations.inc
	$(MAKE) music-test
music-test:
	@mkdir -p build
	cc -std=c11 -Wall -Wextra -Werror -O2 -Isrc tests/score.c src/sequence.c -o build/score
	./build/score
build/sound.o: src/rustle.h
build/sound.o build/sequence.o: src/sequence.h
build/hud.o build/hw_hud.o: src/mart_view.inc src/chart_view.inc src/trials_view.inc
build/scene.o: CFLAGS += -O2 -fno-ipa-cp-clone
build/scenery: tools/scenery.c src/scenery.h src/overworld.h src/world.c src/world.h src/maps.h src/shore.h src/shore.inc src/shore_data.inc src/island_time.c src/terrain.c
	@mkdir -p build
	cc -std=c11 -Wall -Wextra -Werror -O2 -Isrc tools/scenery.c src/island_time.c src/terrain.c -lm -o $@
filesystem/scenery.bin: build/scenery filesystem/shores.bin
	./build/scenery > build/scenery.bin && mv build/scenery.bin $@
filesystem/sight.bin: tools/shore_views.py filesystem/scenery.bin filesystem/shores.bin build/tile_rows.inc
	python3 -B tools/shore_views.py
filesystem/routes.bin: tools/air_routes.py src/border.inc src/airways.h src/world.h filesystem/scenery.bin filesystem/shores.bin filesystem/horizon.ci8 src/world.c src/shore_data.inc
	python3 -B tools/air_routes.py
build/scene.o: src/intercoast.inc src/resident_outfits.inc src/scenery.inc src/scenery.h src/shore_motion.inc src/shore_actors.inc src/reef_strip.inc src/reef_cache.inc
build/world.o: CFLAGS += -DIW_PACKED_SHORES
build/world.o: src/reef_profile.inc src/shore.h src/shore.inc src/shore_data.inc build/tile_rows.inc
build/tile_rows: tools/tile_rows.c src/world.c src/world.h src/maps.h src/shore.h src/shore.inc src/shore_data.inc src/island_time.c src/tile_rows.h
	@mkdir -p build
	cc -std=c11 -Wall -Wextra -Werror -O2 -Isrc tools/tile_rows.c src/island_time.c -lm -o $@
build/tile_rows.inc: build/tile_rows
	./build/tile_rows > $@.tmp && mv $@.tmp $@
build/houses.o build/sound.o build/cries.o build/actors.o build/monsters.o: CFLAGS += -O3
# Leave heap room for the soundfont, a full PC and four live opponents
# on a 4 MiB console. The 3D and sound mixers still use -O3.
$(addprefix build/, save.o save_menu.o cartridge.o battle.o battle_data.o bag.o party.o pack.o story_text.o duel.o forms.o adventure.o trainers.o practice.o growth.o boxes.o care.o encounter.o rewards.o records.o progression.o info.o move_fx.o story.o hud.o hw_hud.o indoors.o world.o): CFLAGS += -Os
buildings: build/buildings
	./build/buildings
build/buildings: tests/buildings.c src/house_mesh.c src/house_mesh.h src/ivy_lab.inc src/hangar.inc src/world.c src/world.h src/island_time.c src/island_time.h src/maps.h
	@mkdir -p build
	cc -std=c11 -Wall -Wextra -Werror -O2 -Isrc tests/buildings.c src/house_mesh.c src/world.c src/island_time.c -lm -o $@
RPG_DATA := src/battle.c src/battle_data.c src/party.c src/bag.c src/mart.c src/trials.c src/challengers.c src/island_text.c src/ball_colors.c src/care.c src/encounter.c
RPG := $(RPG_DATA) src/save.c src/save_menu.c src/move_fx.c src/trainers.c src/practice.c src/growth.c src/boxes.c src/rewards.c src/records.c src/progression.c src/info.c src/pack.c src/duel.c src/forms.c src/world.c src/island_time.c src/adventure.c src/departure.c src/story.c src/indoors.c src/story_text.c
.PHONY: rules
RULES := save shells island_text island_tasks rock_climb journey shore_walk tangelo_walk rides mart trials challengers party battle_data battle battle_full safari bag ball_colors story_text story cues trainers move_fx practice presentation growth boxes care encounter starfall rewards progression records info
HOST_RPG := $(patsubst src/%.c,build/host/%.o,$(RPG))
HOST_FLAGS := -std=c11 -Wall -Wextra -Werror -O2 -Isrc -DBATTLE_TEST_TRAINERS -MMD -MP
# Every host test links the same rules. Build the real game sources once,
# and track generated tables in dependency files just like the ROM build.
build/expedition: tests/expedition.c tests/journey.c tests/fixture_cart.h $(HOST_RPG) Makefile
	@cc $(HOST_FLAGS) $< $(HOST_RPG) -lm -o $@
build/host/%.o: src/%.c Makefile
	@mkdir -p build/host
	@cc $(HOST_FLAGS) -c $< -o $@
$(addprefix build/test_,$(RULES)): build/test_%: tests/%.c $(HOST_RPG) Makefile
	@cc $(HOST_FLAGS) $< $(HOST_RPG) -lm -o $@
# The damage probe includes battle.c for access to intermediate results.
DAMAGE_DEPS := $(addprefix build/host/,battle_data.o party.o bag.o care.o)
build/test_damage: tests/damage_cases.c $(DAMAGE_DEPS) Makefile
	@cc $(HOST_FLAGS) $< $(DAMAGE_DEPS) -lm -o $@
-include $(wildcard build/host/*.d build/test_*.d)
rules: $(addprefix build/test_,$(RULES)) build/test_damage
	@set -e; for name in $(RULES); do ./build/test_$$name; done
	@python3 -B tests/save_dump.py
	@python3 tests/damage_compare.py
	@python3 tests/damage_compare.py --balls
check: all buildings rules music-test
	cc -std=c11 -Wall -Wextra -Werror -O2 -Isrc tests/pose_stream.c -o build/test_pose_stream
	python3 tests/pose_stream.py
	python3 -B tests/move_analogs.py
	python3 -B tests/move_labels.py
	python3 -B tools/conch.py --check
	python3 -B tools/lapras_partner.py --check
	python3 -B tools/reef_tiles.py --check
	python3 -B tools/shore_views.py --check
	python3 -B tools/air_routes.py --check
	python3 tools/effects.py --check
	python3 tools/lighting.py --check
	python3 tools/check_assets.py IslandWalker64.z64 build/IslandWalker64.elf
	cc -std=c11 -Wall -Wextra -Werror -O2 tests/display_fill.c src/display_fill.c -o build/test_display_fill
	./build/test_display_fill
	cc -std=c11 -Wall -Wextra -Werror -O2 -Isrc tests/walk.c src/world.c src/island_time.c -lm -o build/walk
	./build/walk
	cc -std=c11 -Wall -Wextra -Werror -O2 -Isrc tests/crossings.c src/world.c src/island_time.c -lm -o build/test_crossings
	./build/test_crossings
	cc -std=c11 -Wall -Wextra -Werror -O2 -Isrc tests/terrain.c src/terrain.c src/world.c src/island_time.c -lm -o build/test_terrain
	./build/test_terrain
	cc -std=c11 -Wall -Wextra -Werror -O2 -Isrc tests/stick.c src/world.c src/island_time.c -lm -o build/stick
	./build/stick
	cc -std=c11 -Wall -Wextra -Werror -O2 -Isrc tests/clock.c src/world.c src/island_time.c -lm -o build/clock
	./build/clock
	cc -std=c11 -Wall -Wextra -Werror -O2 -Isrc tests/weather.c src/world.c src/island_time.c -lm -o build/test_weather
	./build/test_weather
	cc -std=c11 -Wall -Wextra -Werror -O2 -Isrc tests/sectors.c src/sector.c -lm -o build/sectors
	./build/sectors

-include $(wildcard build/*.d)
build/title.ci4: tools/title_mark.py reference/title/logo.2bpp reference/title/orangetitle.tilemap reference/title/orangetitle.attrmap
	python3 tools/title_mark.py
build/hud.o build/hw_hud.o: art/dialogue.bin art/mega.fx build/title.ci4 src/pack_view.inc src/type_view.inc src/type_symbols.inc src/party_view.inc src/duel_view.inc src/versus.inc src/duel_tiles.inc src/duel_glass.inc src/mega_prompt.inc src/field_badges.inc src/command_art.inc src/mega_view.inc src/mega_badge.inc src/practice_view.inc src/records_view.inc src/growth_view.inc src/story_view.inc src/wake_view.inc
build/duel.o: src/duel_camera.inc src/duel_travel.inc src/duel_size.inc src/battle_sizes.inc src/duel_trainers.inc
build/move_fx.o: src/move_times.inc
build/monsters.o: src/lapras_face.inc src/young_lapras.inc src/flight_pose.inc src/coin_stance.inc
build/scene.o build/layer_scene.o: src/ride_stage.inc src/airways.h src/reef.h src/sky_harness.inc src/air_land.inc src/hideaways.inc src/dive_reef.inc src/reef_garden.inc art/reef_tiles.i4
build/adventure.o: src/ride.inc src/expeditions.inc src/airways.h
build/main.o build/hw_main.o: src/passage.inc
build/hud.o build/hw_hud.o: src/expedition_view.inc src/airways.h
build/actors.o: src/held_breath.inc src/riding.inc src/cissy_pose.inc
build/monsters.o: src/party_icons.inc src/pose_stream.h src/motion_tables.inc src/attack_points.inc art/mega_fire.i4 src/mega_fire.inc
build/field-atlas.bin: tools/field_atlas.py art/island.rgba16 art/border.rgba16 art/ivy.rgba16 art/hangar.rgba16 art/hero.rgba16 art/bamboo.rgba16
	python3 tools/field_atlas.py
build/atlas.o: build/field-atlas.bin src/atlas.h
build/scene.o build/layer_scene.o build/actors.o build/houses.o: src/atlas.h
build/house_bank: tools/house_bank.c src/house_mesh.c src/house_mesh.h src/island_facades.inc src/ivy_lab.inc src/hangar.inc
	mkdir -p build
	cc -std=c11 -Wall -Wextra -Werror -O2 -Isrc tools/house_bank.c src/house_mesh.c -lm -o $@

.PHONY: facades
facades: build/house_bank
	build/house_bank art/island_facades.ci4 filesystem/houses.bin
build/light.o: art/light.rgba16 src/light_data.h
build/scene.o build/layer_scene.o: src/towns.inc src/town_art.inc src/reef_cache.inc src/cavern.inc src/cavern_art.inc src/shore_actors.inc src/saddle.inc src/tandem.inc src/intercoast.inc src/border.inc art/plants.bin src/plants_data.h src/plants.inc src/pickup.inc src/preview.inc src/gallery.inc src/gallery_ruler.h src/gallery_fit.inc src/wild_intro.inc src/stage.inc src/versus_stage.inc src/rival_view.inc src/stage_mega.inc src/stage_land.inc src/stage_trainers.inc src/stage_safari.inc src/stage_substitute.inc src/stage_moves.inc src/stage_shapes.inc src/stage_particles.inc src/stage_pages.inc src/stage_gestures.inc src/stage_props.inc src/stage_trails.inc src/stage_motifs.inc src/stage_water.inc src/stage_contact.inc src/stage_stone.inc src/stage_energy.inc src/stage_nature.inc src/stage_weather.inc src/growth_stage.inc src/rooms.inc src/island_rooms.inc src/terminal.inc src/sky_weather.inc src/conch.inc src/conch_mesh.inc src/furniture.inc src/house_stairs.h src/window.inc src/classroom.inc src/bedroom.inc
build/terrain.bin: art/ground.ci8 tools/terrain_pages.py
	python3 tools/terrain_pages.py
build/overworld.o: build/terrain.bin
build/actors.o: src/coaches.inc src/versus_pose.inc src/rig_data.h src/people_data.h src/ivy_hand.inc art/hero.mesh art/hero_close.mesh art/hero_far.mesh art/hero_wide.mesh
