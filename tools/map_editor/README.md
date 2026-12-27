# Orange 64 Map Editor

On Windows, double-click [Map Editor.cmd](../Map%20Editor.cmd). From the project root on Linux or WSL, run `python3 -B tools/map_editor/run.py`. The editor runs locally with Python 3.8 or newer and a browser with WebGL 2. Editing needs no ROM or emulator. The [baking guide](BAKING.md) covers the extra requirements to rebuild the terrain.

## How the 3D map is put together

Try Valencia Island. Right-drag to look across the coast. Press **C** and look at the four movement squares under a shoreline brush. A single brush can put sand on two squares and water on the other two. The colored overlay tells you which is which.

- **Terrain** edits the source blocks. A block describes a 2 × 2 patch of movement squares and selects terrain art. The game builds ground, collision and some scenery from it. Hover to see what painting would change. Alt-click to take a sample, or press **M** and drag to copy several blocks.
- **Variants** share the same four collision values. Their source IDs and art can differ. The number on a brush tells you how many variants it has. Selecting a specific ID matters for features such as Navel's climbing switches.
- **Height** edits the vertices under that terrain. A tree on a ledge gets its elevation from the ledge. Copying its terrain leaves the destination height intact. Locked vertices include shared boundaries and split cliff edges.
- **Events** shows markers such as actors, warp points, items and story triggers. Drag an editable marker or enter coordinates. Fixed markers can be inspected. Shift-click a door or warp to open its destination if available.

The preview uses the same 3D renderer for the brushes and the map. The brush shows a level sample. Its appearance on the map also depends on elevation, neighboring terrain and location. Buildings, furniture, bespoke cliffs and scripted behavior can have separate definitions. Painting over a Kinnow lot won't relocate its skyscraper or its entrance. Check the result in the game after rebuilding.

## Getting around

| Action | Controls |
| --- | --- |
| Orbit | Right drag or **O** |
| Pan | Space and drag, middle drag or **P** |
| Zoom | Wheel over the point of interest, or **+** and **−** |
| Fit the map or reset magnification | **F** or **1** |
| Show the grid or collision | **Q** or **C** |
| Paint, draw a rectangle or fill | **B**, **R** or **G** |
| Sample terrain or an area | **I** or **M** |
| Move markers or sculpt height | **E** or **H** |
| Sample a height or reverse raise/lower | Alt-click or hold Shift while sculpting |
| Cancel the current stroke | Escape |
| Undo or redo | Ctrl+Z or Ctrl+Y |
| Save the current map | Ctrl+S |

Click a faded neighboring map to open it. Each open tab keeps a separate camera and edit history. The Field and Rooms lists share the search box. Most rooms have fixed layouts and expose their markers. The radio tower's editable floors also expose terrain brushes for unlocked cells.

## From edits to a playable build

1. Choose **File → Check changes**. Review collision changes, coordinates, warnings and the affected source files.
2. Save each changed map. The editor checks for intervening disk changes and keeps backups under `build/map_editor/backups/`. To share edits before saving, use **File → Export edits**. Importing an `.orange64.json` patch requires the same map and source revision.
3. For field terrain or height edits, choose **File → Bake district**. All saved maps in that district are rebuilt together. Check **File → View bake log**. An event-only edit normally needs just a game build.
4. Build the ROM using the [project instructions](../../README.md). Play through changed doors, ledges, shorelines, trainer sight lines and scripted paths. Scripts may add movement rules beyond the raw collision overlay.

Run `python3 -B -m unittest discover -s tools/map_editor` for the backend tests. They work on disposable copies. See [Baking Orange 64 maps](BAKING.md) for the command-line baker, recovery and backup details.
