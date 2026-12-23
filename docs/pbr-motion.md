# Battle Revolution model references

These tools read the supplied local Battle Revolution models for IslandWalker 64. All parsing, texture composition, rig sampling and GLB export run offline on the authoring machine. The game build does not load these GLBs or the original SDRs.

The 95 selected National Dex entries include 53 Hoenn species and 42 Sinnoh species. Together they have 224 SDR records. The first pair of records contains the base appearance and its shiny counterpart. Sixteen species include a second pair for a female model. The second Cherrim pair is its Sunshine form. Mamoswine explicitly labels all four records, and the other pairs match on geometry, textures or material inputs as appropriate. Some shiny models reuse the same texture pixels but modify the material's TEV channel mapping or tint.

## Rebuild and check

Python 3, NumPy and Pillow are the only conversion dependencies. Run from the repository root with the working copies in `build/model-sources/Battle-Revolution`. The preserved originals under `reference/Full-Poly/Battle-Revolution` can also be passed with `--source`.

```sh
python tools/pbr_glb.py --only 261 278
python tools/pbr_glb.py
python tools/pbr_glb.py --verify-only
```

The default output is `reference/Full-Poly/Battle-Revolution/GLB/` under the optional archive. Its local `index.html` accepts one or more files. To rebuild one default model, add `--only 278 --variant 0`. Use `--out` to select a scratch output directory.

## Decoding a model

This example assumes `tools` is on the Python module search path.

```python
from pathlib import Path
from pbr_geometry import decode

data = Path("build/model-sources/Battle-Revolution/278-0.sdr").read_bytes()
mesh = decode(data)
idle = mesh.posed("idle")                    # [frame, vertex, xyz] at 30 Hz
mask = mesh.visibility("idle")               # [frame, triangle]
faces = mesh.faces[mask[0]]
clip = mesh.poses.clips[mesh.poses.roles["attack"]]
world = mesh.poses.sample_times(clip.index, [0, clip.start, clip.end, clip.length])
vertices = mesh.deform(mesh.poses.skin_matrices(world))
for address in set(mesh.materials):
    mat = mesh.textures.materials[address]
    ids = mesh.faces[mesh.materials == address]
    corner_rgba = mat.sample(mesh.uvs[ids])
```

The big-endian scene layout follows `include/gs/GSsceneData.hpp` and `GStexture.hpp` in the supplied decompilation. The loader uses file offsets throughout except for texture mip pointers, which are relative to the individual `GStexture`.

### Animation

`PoseDecoder(data, object_index=0)` traverses the actual child and sibling lists. All arrays retain `GSnodeData.mIndex`, including nonjoint nodes needed to inherit placement or hold rigid geometry.

| Method | Output |
| --- | --- |
| `sample(clip, fps=30)` | Absolute world matrices, float32 `[frame, node, 3, 4]` |
| `neutral_pose()` or `sample(-1)[0]` | Node defaults before animation |
| `bind_pose()` | Inverted authored joint binds, with static local offsets for nonjoints |
| `inverse_bind()` | Native joint inverse binds and identity at nonjoints |
| `skin(clip, fps=30)` | Root-relative skin matrices for weighted joints and root-relative world transforms for rigid nodes |
| `visibility(clip, fps=30)` | Local draw flags. The mesh method also checks ancestors. |

Transforms use row-major 3×4 storage, column vectors, right-handed source coordinates, Y up and positive Z forward. Source distances are unchanged. The first two clip markers are exposed as `start` and `end`. The full playback range is zero through `length` in seconds. Regular sampling omits a repeated loop endpoint. The GLB exporter retains it to preserve exact action durations.

Source behavior comes from `80220DC4.cpp`, `GSsceneData.cpp`, `GSanimationPlayer.cpp`, `GSnull.cpp` and `GSjoint.cpp`. Raw tracks use their embedded sample rate. Keyed tracks support hold, linear and cubic Hermite interpolation, signed fixed-point values, float tangents, negative pre-roll times and the engine's fixed-point truncation. Channels run in file order, so the final write to an axis wins. Joint rotation uses the joint pre-rotation followed by Z, Y and X Euler matrices. A flagged joint removes its parent's local scale before rotating. Nonjoint pivots retain their separate scale and rotation offsets.

The native skin transform for a joint is `inverse(root_world) @ joint_world @ authored_inverse_bind`. The authored inverse bind at `GSjointData + 0x44` matters. Wingull's default skeleton is already airborne, more than 13 source units above its unposed mesh. Deriving inverse binds from the inactive node defaults would leave its wings and body at the wrong elevation.

The five IslandWalker presentation roles are an authoring choice. Native clip names and indices remain available. Idle usually means `wait`, with `kuchu_wait` for Wingull and Togekiss to match the starting positions of their battle actions. Attack selects a physical clip where available. Critical uses `kime`, hit uses `damage` or `damege`, and faint uses `down`. The exporter keeps every native action, including alternatives.

### Geometry

`pbr_geometry.decode` expands GX triangle lists, alternating strips and quads. Triangle winding faces outward in right-handed coordinates. Repeated-index strip connectors never draw and are omitted. All drawable faces retain their material file offsets, GSmodel node indices and cull modes. Only vertices split by distinct source attributes or material draws are duplicated. The hidden collision helpers on Flygon are excluded unless `include_hidden=True`.

* `positions`, `normals` and `uvs` retain native data. UVs have shape `[vertex, set, 2]` with zero-based GX texture sets and top-left origin.
* `joints` and `weights` have four columns. GSmodel's single-joint runs are followed by pair runs with unsigned weights divided by 65536. Up to two additional influences scale down the previous pair by the remaining weight.
* Weighted positions live in bind space. Rigid attachments keep node-local positions and name their model node as their only influence. `deform` applies `GSmodel`'s post-skin draw matrix including the optional correction at model node offset `0x34`. `posed` also accepts `normals=True`.
* `materials` and `nodes` index triangles. `vertex_nodes` and `source_indices` map each vertex back to the original model and its vertex number.
* Honchkrow and Rotom switch parts during playback. The GLB represents those groups with independent visibility transforms using stepped scale keys.

### Textures

`TextureDecoder` decodes the supplied GX I4, I8, IA8, RGB565, RGB5A3, RGBA8 and CMPR images into native-resolution RGBA. It follows `GSmaterial.cpp` for texture matrices, sheet offsets, TEV channel swaps, alpha overlays and emissive maps. The offline lighting approximation keeps texture hue and material tint and leaves overall brightness to the target renderer. Reflections, camera-driven effects and GX bump lighting are outside the diffuse bake.

`materials[offset]` and `by_index[index]` expose the same objects. The first layer has `image` (Pillow RGBA), `uv` (2×3), `channel` and `wrap` for clamp, repeat or mirror. `apply` accepts one raw UV set. `sample` accepts all sets together, including layers that use different coordinates, and returns RGBA pixels. To change expression, call `set_pose(clip, seconds)` and re-read the material table.

The GLB export combines the few multi-UV materials into per-triangle charts with borders sized from the largest span in source texels. For unlit surfaces it uses the ambient channel and the native texture, including Duskull's iris and Rotom's outline. A separate additive light track drives Manaphy's two antenna glows in the local viewer.

## Verification

The original collection exercised 1,756 texture slots, 1,552 materials, 18,864 scene nodes and 2,230 clips. Every pose was sampled at 30 Hz and checked for finite matrices. The largest bind-to-identity residual was below 0.000008. Across all 224 files the drawable meshes contain 355,278 triangles. Wingull's 686 triangles match the separately supplied COLLADA reference with the same UV layout and a maximum skin-weight difference below 0.000009.

The exporter checks GLB headers, buffer alignment, PNG integrity, numeric accessors, unit normals and quaternions, normalized weights, triangles and draw indices. It independently reconstructs the exported node matrices and weighted vertex positions at the default pose and the start, midpoint and end of every clip. Maximum position deviation for the collection was below 0.0001 source units. Verification covers the decoded source data. Wii hardware playback was outside this comparison.
