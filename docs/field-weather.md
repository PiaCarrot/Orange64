# Weather from Valencia through Moro

[Controls](../release/Playtest.txt) · [Field travel](field-travel.md)

A shower carries into the sky over the battle arena and into the flight view. On foot, look for stardust glints. The aurora and streaks above the fight are scenery. Misty Terrain has its own effect near the ground. Inside Altering Cave, cool violet fog hides the far wall and grows denser down long passages.

For a quick visit, press **Z** at the title and **Start → Sea Map → Down → Down → A** outside Orange’s house.
Go to the shallows on Route 49 North
and hold C-Up to look toward the horizon. Press Start, then C-Left to
open Island Time. Set the preview to Night, use C-Up to move from Auto
to Falling Stars and press A. The camera can look a little higher during
the shower. C-Left and C-Right still orbit around Orange.

C-Up and C-Down cycle local weather while the clock is open. A applies
both selections. B returns to the chart without applying changes and
Start returns to the field. The music follows the applied weather.
Return to Auto, travel or cross into another area to clear a local
selection. A shower also ends at dawn.

## Automatic and local weather

On Auto, **Route 49, Route 49 North, Routes 50–55, Tangelo Jungle, Route 68 South,
Millsweet Camp, Route 55 Cove, Pinkan Island, both halves of Route 56,
Fukuhara, Route 57, Ovale, Grapefruit Cluster, Route 58 and Route 59**
get one chance in twenty of Falling Stars when you enter at night or
when night begins at 20:00. A shower ends at 04:00. Crossing
midnight, turning the camera or opening the clock does not repeat the
roll. Both clock sources use this rule. Weather has its own random
stream and does not advance encounter or battle randomness.

**Altering Cave** starts foggy on Auto. Use **Party → Field → Defog** to clear the mist for the rest of that visit. The fog returns on re-entry.

Valencia, Blimp Hangar,
Tangelo Island, Mikan Island, Mikan Ranch, Mikan Thicket, Mandarin North,
Sunburst Island, Crystal Cave, Kinnow and Moro stay clear.
**Route 58 East and Navel Island** get snow. It stops at the cave mouth.
**Ancient Fukuhara** has thunderstorms. Taking the Old Amber changes the
light inside the cave and the nighttime sky over Fukuhara. The Blood Moon
can affect music and encounters independently of the weather menu.
The Mikan Thicket clip uses a local override. Island Time also offers
rain, thunderstorm, snow, sandstorm, hail, fog and sunlight. These
choices last until you travel, change areas or return to Auto.

The field uses the original small, medium, large and medium star pulse,
gold highlights and near-vertical paths as cues for a 3D shower. The
far trails and softly moving aurora follow fixed bearings. Nearby glints
and precipitation sit in world space and use the depth buffer. On normal
nights the original star patterns and two visible twinkles remain.
The effect shares the existing sky pages and vertex ring. The curtain,
comets, glint, mist, drops, rings and flakes fit in a single 4 KiB I4
texture. Weather tinting is scoped to the outdoor draw.

## Encounters and finds

A shower starts battles on Misty Terrain. A thunderstorm gives rain
plus Electric Terrain. The other six active skies set the corresponding
battle weather. These initial conditions last until replaced or cleared.
The field uses the committed choice, even during the fade from one sky
to the next. Surf and grass both use the original 20% replacement roll.
The replacement keeps the location level, the Falling Stars music and
a single opponent. Grass can give Cleffa, Clefairy or Clefable. Surf
gives Staryu or Starmie. Fishing and scripted shadows have their own
tables. See `tests/encounter.c` and `tests/starfall.c`.

A gold sparkle can appear once per second at 1 in 20 odds. Press A
nearby within ten seconds to receive Stardust (80%), a Star Piece
(15%) or a Comet Shard (5%). There can only be one at a time. Its
timer pauses during menus, scripted scenes, text and battles. A full
pocket leaves the original reward in place. Leaving its local window
or ending the shower clears it. Only items already placed in the Bag
go into the save file.

## Checks

Run the clock, all 27 destinations and music priority checks with the same host
compiler as the rest of the field tests.

```sh
python3 tools/weather_art.py --check
cc -std=c11 -O2 -Wall -Wextra -Werror -Isrc tests/weather.c src/world.c src/island_time.c -lm -o build/test_weather
./build/test_weather
```

With the N64 toolchain and local emulator configured, use the regular
cartridge for the two controller replays. The timing fixture uses its
own small cartridge with a telemetry row and no sound engine.

```sh
make -j6 IslandWalker64.z64
IW_DRAM=8 /usr/bin/python3 -B tests/sky.py
IW_DRAM=8 /usr/bin/python3 -B tests/weather_replay.py
make -j6 -f tests/weather_view.mk WeatherView.z64
IW_DRAM=8 /usr/bin/python3 -B tests/weather_view.py
```

`build/starfall/Falling-Stars.mp4` includes the game's own audio.
`build/weather-view/frames.csv` contains scene times for eight views
under each of nine skies. Use the last three ticks of each shot to
compare the cost of rendering after the terrain is resident. These
figures exclude the rest of the game loop.
