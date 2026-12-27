"""Export the locally supplied Battle Revolution collection as offline GLB references.

Run from the project with Python, NumPy and Pillow. The cartridge build has no
dependency on this script or its output. No original model is modified.
"""
from __future__ import annotations

import argparse
from collections import defaultdict
from io import BytesIO
import json
import math
from pathlib import Path
from library import library
import re
import shutil
import struct

import numpy as np
from PIL import Image

from cry_bank import SPECIES
from creatures.pbr_geometry import decode
from creatures.pbr_poses import JOINT, _concat, _track

ROOT = Path(__file__).resolve().parents[1]
SOURCE = library("build/model-sources/Battle-Revolution")
OUTPUT = library('reference/Full-Poly')/'Battle-Revolution/GLB'
FPS = 60
MAX_BYTES = 1_000_000_000
FREE_FLOOR = 8 * (1 << 30)
DTYPES = {5126: "<f4", 5123: "<u2", 5121: "u1"}
WIDTHS = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}
WRAPS = {0: 33071, 1: 10497, 2: 33648}


def _names():
    text = (ROOT/"src/battle_data_tables.inc").read_text(encoding="utf-8")
    roster = re.findall(r'^\s*\{"([^"]+)", BD_', text.split("};", 1)[0], re.M)
    return {dex: roster[iw-1] for iw, dex in SPECIES.items() if 252 <= dex <= 493}


def _label(path, names):
    dex, variant = map(int, path.stem.split("-"))
    name = names[dex]
    if variant >= 2:
        name += " Sunshine" if dex == 421 else " Female"
    elif dex == 421:
        name += " Overcast"
    if variant & 1:
        name += " Shiny"
    return f"{dex:03d} " + name


def _matrix4(m):
    result = np.zeros(m.shape[:-2] + (4, 4), np.float32)
    result[..., :3, :] = m
    result[..., 3, 3] = 1
    return result.swapaxes(-1, -2).reshape(m.shape[:-2] + (16,))


def _quat(r):
    """Convert rotation matrices to xyzw, choosing a stable component near pi."""
    x, y, z = r[..., 0, 0], r[..., 1, 1], r[..., 2, 2]
    parts = np.stack((1+x-y-z, 1-x+y-z, 1-x-y+z, 1+x+y+z), axis=-1)
    q = np.empty_like(parts)
    best = parts.argmax(axis=-1)
    for i in range(4):
        mask = best == i
        a = r[mask]
        selected = np.empty((len(a), 4), np.float32)
        selected[:, i] = parts[..., i][mask]
        if i == 3:
            for j in range(3):
                k, l = (j+1)%3, (j+2)%3
                selected[:, j] = a[:, l, k] - a[:, k, l]
        else:
            j, k = (i+1)%3, (i+2)%3
            selected[:, j] = a[:, j, i] + a[:, i, j]
            selected[:, k] = a[:, k, i] + a[:, i, k]
            selected[:, 3] = a[:, k, j] - a[:, j, k]
        q[mask] = selected
    q /= np.linalg.norm(q, axis=-1, keepdims=True)
    flip = (q[1:]*q[:-1]).sum(axis=-1) < 0
    q[1:] *= np.where(np.logical_xor.accumulate(flip, axis=0), -1, 1)[..., None]
    return q


class Glb:
    def __init__(self, name, source):
        self.doc = {
            "asset": {"version": "2.0", "generator": "IslandWalker 64 offline PBR reference exporter",
                      "extras": {"sdr": source, "sampleRate": FPS}},
            "scene": 0, "scenes": [{"name": name, "nodes": []}],
        }
        self.binary = bytearray()
        self.arrays = {}
        self.images = {}
        self.samplers = {}

    def add(self, section, item):
        table = self.doc.setdefault(section, [])
        table.append(item)
        return len(table)-1

    def view(self, data, target=None):
        assert data
        self.binary.extend(b"\0" * (-len(self.binary) % 4))
        item = {"buffer": 0, "byteOffset": len(self.binary), "byteLength": len(data)}
        if target:
            item["target"] = target
        self.binary.extend(data)
        return self.add("bufferViews", item)

    def array(self, values, kind, component=5126, target=None, bounds=False):
        data = np.asarray(values, dtype=DTYPES[component]).reshape(-1, WIDTHS[kind])
        raw = data.tobytes()
        signature = (raw, kind, component, target, bounds)
        if signature not in self.arrays:
            item = {"bufferView": self.view(raw, target), "count": len(data),
                    "componentType": component, "type": kind}
            if bounds:
                item.update(min=data.min(axis=0).tolist(), max=data.max(axis=0).tolist())
            self.arrays[signature] = self.add("accessors", item)
        return self.arrays[signature]

    def texture(self, image, wrap):
        if wrap not in self.samplers:
            sampler = {"magFilter": 9729, "minFilter": 9729,
                       "wrapS": WRAPS[wrap[0]], "wrapT": WRAPS[wrap[1]]}
            self.samplers[wrap] = self.add("samplers", sampler)
        key = (image.size, image.tobytes())
        if key not in self.images:
            png = BytesIO()
            image.save(png, "PNG")
            self.images[key] = self.add("images", {"mimeType": "image/png",
                                                     "bufferView": self.view(png.getvalue())})
        return self.add("textures", {"source": self.images[key], "sampler": self.samplers[wrap]})

    def finish(self):
        self.binary.extend(b"\0" * (-len(self.binary) % 4))
        self.doc["buffers"] = [{"byteLength": len(self.binary)}]
        text = json.dumps(self.doc, separators=(",", ":"), ensure_ascii=False, allow_nan=False).encode()
        text += b" " * (-len(text) % 4)
        total = 28+len(text)+len(self.binary)
        return (struct.pack("<4s4I", b"glTF", 2, total, len(text), 0x4e4f534a) + text
                + struct.pack("<II", len(self.binary), 0x004e4942) + self.binary)


def _atlas(material, coordinates):
    """Bake the small number of multi-UV TEV surfaces without losing geometry.

    Give each face an individual chart. Size each edge to the largest texel
    span it covers in any layer. A two-pixel gutter lets filtering continue
    the same affine sample at edges, even across an original wrap seam.
    """
    lengths = []
    for layer in material.layers:
        pixel = layer.apply(coordinates[:, :, layer.channel]) * layer.image.size
        lengths.append(np.linalg.norm(pixel[:, 1:] - pixel[:, :1], axis=-1))
    sizes = np.maximum(1, np.ceil(np.maximum.reduce(lengths)).astype(int))
    rects = sizes + 5
    width = max(32, int(np.max(rects[:, 0])), math.ceil(math.sqrt(np.prod(rects, axis=1).sum())))
    width = 1 << (width-1).bit_length()
    origins = np.zeros_like(rects)
    x = y = height = 0
    for i in np.argsort(-rects[:, 1], kind="stable"):
        w, h = rects[i]
        if x+w > width:
            x, y = 0, height
        origins[i] = x, y
        x += w
        height = max(height, y+h)
    if max(width, height) > 4096:
        raise ValueError(f"{material.name} exceeds the texture sheet limit")
    rgba = np.zeros((height, width, 4), np.uint8)
    uv = np.empty((len(rects), 3, 2), np.float32)
    for i, ((x, y), (w, h)) in enumerate(zip(origins, rects)):
        dy, dx = np.indices((h, w), dtype=np.float32)
        a, b, c = coordinates[i]
        coords = (a + ((dx-2)/(w-5))[..., None, None] * (b-a)
                  + ((dy-2)/(h-5))[..., None, None] * (c-a))
        rgba[y:y+h, x:x+w] = material.sample(coords)
        uv[i] = ((x+2.5, y+2.5), (x+w-2.5, y+2.5), (x+2.5, y+h-2.5))
    uv /= [width, height]
    return Image.fromarray(rgba), uv.reshape(-1, 2)


def _unlit(mesh, material, image):
    """Restore the ambient channel used by unlit surfaces and additive lights."""
    d, p = mesh.poses.data, material.offset
    if d[p+0x5d] & 1 or not d[p+0x5c]:
        return image, False, False
    ambient = np.asarray(list(d[p+0x60:p+0x64]), np.uint16)
    # The two antenna billboards on Manaphy use an animated emission color
    # and an additive GX blend. At zero emission they contribute no pixels.
    glow = not ambient[:3].any() and bool(d[p+0x5d] & 2) and d[p+0x6e] != 255
    if glow and not any(high for low, high in image.getextrema()[:3]):
        return mesh.textures.texture(material.layers[0].texture), True, True
    if not ambient[:3].any():
        return image, False, False
    pixels = np.asarray(mesh.textures.texture(material.layers[0].texture)).astype(np.uint16)
    stage = struct.unpack_from(">I", d, p+0x40)[0]
    swap = d[stage+3]
    if swap != 255:
        table = p+0x0c+4*swap
        pixels = pixels[..., list(d[table:table+4])]
    image = Image.fromarray(((pixels*ambient+127)//255).astype(np.uint8))
    return image, True, False


def _primitive(glb, mesh, selected, joint_map, animated_materials):
    offset = int(mesh.materials[selected[0]])
    m = mesh.textures.materials[offset]
    faces = mesh.faces[selected]
    if len(m.layers) > 1:
        image, uv = _atlas(m, mesh.uvs[faces])
        ids = faces.ravel()
        index = np.arange(len(ids))
        wrap = (0, 0)
    else:
        ids, index = np.unique(faces.ravel(), return_inverse=True)
        uv = m.apply(mesh.uvs[ids, m.channel])
        image, wrap = m.image, m.wrap
    image, unlit, glow = _unlit(mesh, m, image)
    mat = {"name": m.name, "doubleSided": int(mesh.cull[selected[0]]) == 0,
           "pbrMetallicRoughness": {"baseColorTexture": {"index": glb.texture(image, wrap)},
                                   "metallicFactor": 0, "roughnessFactor": 0.84},
           "extras": {"sdrMaterial": offset}}
    low, high = image.getextrema()[3]
    if unlit:
        glb.doc["extensionsUsed"] = ["KHR_materials_unlit"]
        mat["extensions"] = {"KHR_materials_unlit": {}}
    if glow:
        mat["pbrMetallicRoughness"]["baseColorFactor"] = [1, 1, 1, 0]
        mat["extras"]["additive"] = True
    if glow or high < 255 or (0 < low < 255):
        mat["alphaMode"] = "BLEND"
    elif not low:
        mat["alphaMode"] = "MASK"
    material = glb.add("materials", mat)
    if len(m.layers) == 1 and m.layers[0].texture:
        animated_materials[offset].append(material)
    w = mesh.weights[ids]
    order = np.argsort(-w, axis=1, kind="stable")
    w = np.take_along_axis(w, order, axis=1)
    joints = np.take_along_axis(joint_map[mesh.joints[ids]], order, axis=1)
    joints[w == 0] = 0
    if (joints < 0).any() or joints.max() > 65535 or len(ids) > 65535:
        raise ValueError("mesh index outside the available glTF palette")
    normals = mesh.normals[ids].copy()
    normals /= np.maximum(1e-8, np.linalg.norm(normals, axis=1, keepdims=True))
    attrs = {
        "POSITION": glb.array(mesh.positions[ids], "VEC3", target=34962, bounds=True),
        "NORMAL": glb.array(normals, "VEC3", target=34962),
        "TEXCOORD_0": glb.array(uv, "VEC2", target=34962),
        "JOINTS_0": glb.array(joints, "VEC4", 5123, 34962),
        "WEIGHTS_0": glb.array(w, "VEC4", target=34962),
    }
    return {"attributes": attrs, "indices": glb.array(index, "SCALAR", 5123, 34963),
            "material": material, "extras": {"model": int(mesh.nodes[selected[0]])}}


def _draw_groups(mesh):
    """Separate skeleton instances for the few models with visibility swaps."""
    pose = mesh.poses
    neutral = pose.skin(-1)[0]
    groups = {}
    for node in map(int, np.unique(mesh.nodes)):
        draw = (_concat(neutral[node], mesh.post[node]) if node in mesh.post
                else np.eye(3, 4, dtype=np.float32))
        toggle = node if any((node, 3, -1) in c for c in pose._channels) else None
        key = (toggle, tuple(np.rint(draw.ravel()*1e4).astype(int)))
        if key not in groups:
            groups[key] = (toggle, draw, [])
        groups[key][2].append(node)
    return groups.values()


def _components(pose, clip, times, helpers):
    t, r, scale = pose._components(clip, times)
    q = _quat(r)
    tracks = {}
    for i in range(len(pose.nodes)):
        if i in helpers:
            # GSjoint can compensate its parent's animated scale before local
            # rotation. An extra glTF node keeps this exactly representable in TRS.
            tracks[~i, "translation"] = t[:, i]
            tracks[~i, "scale"] = 1/scale[:, pose.parents[i]]
        else:
            tracks[i, "translation"] = t[:, i]
        tracks[i, "rotation"] = q[:, i]
        tracks[i, "scale"] = scale[:, i]
    return tracks


def _visibility(pose, i, clip, times):
    track = pose._channels[clip].get((i, 3, -1))
    if track:
        value = (_track(pose.data, *track, times) != 0).astype(np.float32)
    else:
        value = np.full(len(times), bool(pose.flags[i] & 16), dtype=np.float32)
    return np.repeat(value[:, None], 3, axis=1)


def _rig(glb, mesh, joints, primary, draws, targets, helpers, default, toggle, correction):
    pose = mesh.poses
    keep = set(joints)
    for i in joints:
        while pose.parents[i] >= 0:
            i = pose.parents[i]
            keep.add(i)
    indices = {}
    for i in sorted(keep):
        for source in ([~i, i] if i in helpers else [i]):
            name = pose.names[i] + (" - compensate" if source < 0 else "")
            desc = {"name": name, "extras": {"sdrNode": i}}
            node = glb.add("nodes", desc)
            for field in ("translation", "rotation", "scale"):
                key = source, field
                if key in default:
                    desc[field] = default[key][0].tolist()
                    targets[key].append(node)
            parent = ~i if source == i and i in helpers else pose.parents[i]
            if parent >= 0 or i in helpers and source == i:
                glb.doc["nodes"][indices[parent]].setdefault("children", []).append(node)
            indices[source] = node
    root = indices[0]
    if np.max(np.abs(correction-np.eye(3, 4))) > 1e-6:
        root = glb.add("nodes", {"name": "Draw transform", "matrix": _matrix4(correction).tolist(),
                                 "children": [root]})
    if toggle is not None:
        key = (toggle, "visibility")
        default[key] = _visibility(pose, toggle, primary, np.zeros(1, np.float32))
        root = glb.add("nodes", {"name": pose.names[toggle] + " - visibility", "children": [root],
                                 "scale": default[key][0].tolist()})
        targets[key].append(root)
    glb.doc["scenes"][0]["nodes"].append(root)
    inverse = pose.inverse_bind()[joints]
    skin = glb.add("skins", {"name": pose.name, "skeleton": root,
                             "joints": [indices[i] for i in joints],
                             "inverseBindMatrices": glb.array(_matrix4(inverse), "MAT4")})
    model = glb.add("meshes", {"name": pose.name, "primitives": draws})
    glb.doc["scenes"][0]["nodes"].append(glb.add("nodes", {"name": pose.name+" mesh",
                                                            "skin": skin, "mesh": model}))


def _uv_tracks(glb, mesh, materials, clip, times):
    """Preserve native sheet offsets for the offline player as optional metadata.

    Ordinary glTF viewers use the open, resting page already in TEXCOORD_0.
    Keeping this data in extras avoids requiring a material animation extension.
    """
    d = mesh.poses.data
    u = lambda at: struct.unpack_from(">I", d, at)[0]
    records, glows = [], []
    for p, ids in materials.items():
        a = u(p+0x84)
        if not a:
            continue
        mat = mesh.textures.materials[p]
        coord = d[u(p+0x40)+5] if d[p+0x5c] else d[p+0x6f]
        original = u(p+0x2c+4*coord)
        x, y, angle, sx, sy = struct.unpack_from(">5f", d, original+4)
        if angle or mat.uv[0, 0] == 0 or mat.uv[1, 1] == 0:
            continue
        values = np.tile(np.array([sx, sy, x, y], np.float32), (len(times), 1))
        glow = glb.doc["materials"][ids[0]]["extras"].get("additive")
        light = np.zeros((len(times), 3), np.float32)
        while a:
            anim, n, q = struct.unpack_from(">HHI", d, a)
            if anim == clip:
                for _ in range(n):
                    code, axis, slot = d[q+1:q+4]
                    if slot == coord and code in (0x14, 0x16):
                        index = axis-1 + (2 if code == 0x14 else 0)
                        values[:, index] = _track(d, q, u(q+8), times)
                    elif glow and code == 0x1b and 1 <= axis <= 3:
                        light[:, axis-1] = _track(d, q, u(q+8), times)/255
                    q += 16
            a = u(a+12)
        if light.any():
            for mat_id in ids:
                glows.append({"material": mat_id, "input": glb.array(times, "SCALAR", bounds=True),
                              "output": glb.array(light, "VEC3")})
        values[:, :2] /= mat.uv[[0, 1], [0, 1]]
        values[:, 2:] -= values[:, :2]*mat.uv[:, 2]
        if np.max(np.abs(values - [1, 1, 0, 0])) < 1e-7:
            continue
        for mat_id in ids:
            records.append({"material": mat_id, "input": glb.array(times, "SCALAR", bounds=True),
                            "output": glb.array(values, "VEC4")})
    return records, glows


def _action(glb, mesh, clip, targets, helpers, default, materials):
    pose = mesh.poses
    c = pose.clips[clip]
    times = np.arange(max(1, round(c.length*FPS))+1, dtype=np.float32) / FPS
    times[-1] = c.length
    keys = _components(pose, clip, times, helpers)
    channels, samplers = [], []
    for key, nodes in targets.items():
        source, field = key
        visibility = field == "visibility"
        if visibility:
            field = "scale"
            values = _visibility(pose, source, clip, times)
        else:
            values = keys[key]
        constant = np.max(np.abs(values-values[0])) < 1e-7
        if constant and np.max(np.abs(default[key][0]-values[0])) < 1e-7:
            continue
        use = [0, len(times)-1] if constant else slice(None)
        sampler = {"input": glb.array(times[use], "SCALAR", bounds=True),
                   "output": glb.array(values[use], "VEC4" if field == "rotation" else "VEC3"),
                   "interpolation": "STEP" if visibility else "LINEAR"}
        channels.extend({"sampler": len(samplers), "target": {"node": node, "path": field}}
                        for node in nodes)
        samplers.append(sampler)
    if not channels:
        # A sheet-only action still needs a nonempty glTF animation and duration.
        key = 0, "translation"
        samplers.append({"input": glb.array(times[[0, -1]], "SCALAR", bounds=True),
                         "output": glb.array(keys[key][[0, -1]], "VEC3")})
        channels.append({"sampler": 0, "target": {"node": targets[key][0], "path": key[1]}})
    meta = {"sdrClip": clip, "markers": [c.start, c.end], "duration": c.length}
    role = next((name for name, index in pose.roles.items() if index == clip), None)
    if role:
        meta["role"] = role
    uv, glows = _uv_tracks(glb, mesh, materials, clip, times)
    if uv:
        meta["uvTracks"] = uv
    if glows:
        meta["glowTracks"] = glows
    glb.add("animations", {"name": c.name, "samplers": samplers, "channels": channels,
                           "extras": meta})


def export(mesh, name, source):
    """Return a self-contained GLB with the original draw topology and actions."""
    glb = Glb(name, source)
    pose = mesh.poses
    primary = pose.roles["idle"]
    helpers = set()
    for i in pose._compensate:
        parent = pose.parents[i]
        if (np.any(pose._default[parent, 2] != 1)
                or any((parent, 2, axis) in tracks for tracks in pose._channels for axis in range(3))):
            helpers.add(i)
    default = _components(pose, primary, np.zeros(1, np.float32), helpers)
    targets = defaultdict(list)
    materials = defaultdict(list)
    joints = sorted(set(pose.joint_indices) | set(map(int, mesh.joints[mesh.weights > 0])))
    joint_map = np.full(len(pose.nodes), -1, np.int32)
    joint_map[joints] = np.arange(len(joints))
    for toggle, correction, nodes in _draw_groups(mesh):
        draws = []
        for node in nodes:
            on = mesh.nodes == node
            for offset in np.unique(mesh.materials[on]):
                selected = np.flatnonzero(on & (mesh.materials == offset))
                draws.append(_primitive(glb, mesh, selected, joint_map, materials))
        _rig(glb, mesh, joints, primary, draws, targets, helpers, default, toggle, correction)
    order = dict.fromkeys([*pose.roles.values(), *range(len(pose.clips))])
    for clip in order:
        _action(glb, mesh, clip, targets, helpers, default, materials)
    return glb.finish()


def _read(blob):
    """Independent readback. Check GLB structure, accessor ranges, and every PNG."""
    magic, version, total, length, tag = struct.unpack_from("<4s4I", blob)
    assert magic == b"glTF" and version == 2 and total == len(blob)
    assert tag == 0x4e4f534a and length % 4 == 0
    doc = json.loads(blob[20:20+length])
    n, tag = struct.unpack_from("<II", blob, 20+length)
    binary = memoryview(blob)[28+length:]
    assert tag == 0x004e4942 and n == len(binary) == doc["buffers"][0]["byteLength"]
    views, arrays = [], []
    for desc in doc["bufferViews"]:
        start, size = desc["byteOffset"], desc["byteLength"]
        assert start % 4 == 0 and 0 < size <= n-start and desc["buffer"] == 0
        views.append(binary[start:start+size])
    for image in doc["images"]:
        with Image.open(BytesIO(views[image["bufferView"]])) as decoded:
            assert decoded.mode == "RGBA" and decoded.format == "PNG"
            decoded.verify()
    for desc in doc["accessors"]:
        array = np.frombuffer(views[desc["bufferView"]], DTYPES[desc["componentType"]])
        array = array.reshape(desc["count"], WIDTHS[desc["type"]])
        assert np.isfinite(array).all() and len(array)
        if "min" in desc:
            assert array.min(axis=0).tolist() == desc["min"]
            assert array.max(axis=0).tolist() == desc["max"]
        arrays.append(array)
    return doc, arrays


def _world(doc, arrays, action, times):
    # Exercise the serialized glTF, including helper nodes and every actual
    # animation channel. Only exact sample times are requested for this test.
    count = len(times)
    controls = {}
    for key, default in (("translation", [0, 0, 0]), ("rotation", [0, 0, 0, 1]), ("scale", [1, 1, 1])):
        controls[key] = np.tile(np.array([n.get(key, default) for n in doc["nodes"]], float),
                                (count, 1, 1))
    if action:
        seen = set()
        for ch in action["channels"]:
            target = ch["target"]
            i, key = target["node"], target["path"]
            assert (i, key) not in seen
            seen.add((i, key))
            s = action["samplers"][ch["sampler"]]
            t, v = arrays[s["input"]].ravel(), arrays[s["output"]]
            assert len(t) == len(v) and t[0] == 0 and (np.diff(t) > 0).all()
            if key == "rotation":
                assert np.max(abs(np.linalg.norm(v, axis=1)-1)) < 1e-5
            controls[key][:, i] = v[np.searchsorted(t, times, side="right")-1]
    x, y, z, w = np.moveaxis(controls["rotation"], -1, 0)
    linear = np.stack((1-2*(y*y+z*z), 2*(x*y-w*z), 2*(x*z+w*y),
                       2*(x*y+w*z), 1-2*(x*x+z*z), 2*(y*z-w*x),
                       2*(x*z-w*y), 2*(y*z+w*x), 1-2*(x*x+y*y)), axis=-1)
    matrices = np.tile(np.eye(4), (count, len(doc["nodes"]), 1, 1))
    matrices[:, :, :3, :3] = linear.reshape(x.shape+(3, 3))*controls["scale"][:, :, None, :]
    matrices[:, :, :3, 3] = controls["translation"]
    visited = set()
    stack = [(i, None) for i in doc["scenes"][0]["nodes"]]
    while stack:
        i, parent = stack.pop()
        assert i not in visited
        visited.add(i)
        node = doc["nodes"][i]
        if "matrix" in node:
            matrices[:, i] = np.asarray(node["matrix"]).reshape(4, 4).T
        if parent is not None:
            matrices[:, i] = matrices[:, parent] @ matrices[:, i]
        stack.extend((child, i) for child in node.get("children", []))
    assert len(visited) == len(doc["nodes"])
    return matrices


def verify(blob, mesh):
    """Compare all triangles and three exact frames per clip against the source SDR."""
    doc, arrays = _read(blob)
    assert len(doc["animations"]) == len(mesh.poses.clips)
    checks, total = [], 0
    for node in doc["nodes"]:
        if "mesh" not in node:
            continue
        skin = doc["skins"][node["skin"]]
        joints = skin["joints"]
        inv = arrays[skin["inverseBindMatrices"]].reshape(-1, 4, 4).swapaxes(-1, -2)
        blocks = []
        for prim in doc["meshes"][node["mesh"]]["primitives"]:
            attrs = {k: arrays[i] for k, i in prim["attributes"].items()}
            pos, normal = attrs["POSITION"], attrs["NORMAL"]
            w, j = attrs["WEIGHTS_0"], attrs["JOINTS_0"]
            assert len({len(v) for v in attrs.values()}) == 1
            assert np.max(abs(np.linalg.norm(normal, axis=1)-1)) < 1e-5
            assert j.max() < len(joints) and w.min() >= 0 and np.allclose(w.sum(axis=1), 1)
            ind = arrays[prim["indices"]].ravel()
            model = prim["extras"]["model"]
            offset = doc["materials"][prim["material"]]["extras"]["sdrMaterial"]
            source = mesh.faces[(mesh.materials == offset) & (mesh.nodes == model)].ravel()
            assert np.array_equal(pos[ind], mesh.positions[source])
            total += len(ind)//3
            first = np.unique(ind, return_index=True)[1]
            blocks.append((source[first], pos[ind[first]], w[ind[first]], j[ind[first]]))
        checks.append((joints, inv, *[np.concatenate(v) for v in zip(*blocks)]))
    assert total == len(mesh.faces)
    worst = 0
    for action in [None, *doc["animations"]]:
        if action:
            clip = action["extras"]["sdrClip"]
            length = action["extras"]["duration"]
            times = np.array([0, (round(length*FPS)//2)/FPS, length], dtype=np.float32)
        else:
            clip = mesh.poses.roles["idle"]
            times = np.zeros(1, np.float32)
        raw = mesh.poses.sample_times(clip, times)
        expected = mesh.deform(mesh.poses.skin_matrices(raw))
        for model in map(int, np.unique(mesh.nodes)):
            if (model, 3, -1) in mesh.poses._channels[clip]:
                mask = _visibility(mesh.poses, model, clip, times)[:, :1]
                expected[:, mesh.vertex_nodes == model] *= mask[..., None]
        matrices = _world(doc, arrays, action, times)
        for joints, inv, source, pos, w, j in checks:
            palette = (matrices[:, joints] @ inv)[:, :, :3, :]
            xyz = np.zeros((len(times), len(source), 3))
            for k in range(4):
                selected = palette[:, j[:, k]]
                xyz += (np.einsum("fnij,nj->fni", selected[..., :3], pos)
                        + selected[..., 3])*w[:, k, None]
            error = float(np.max(abs(expected[:, source] - xyz)))
            if error > 0.002:
                raise AssertionError(f"GLB pose differs from SDR in clip {clip} by {error}")
            worst = max(worst, error)
    return worst


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--source", type=Path, default=SOURCE)
    cli.add_argument("--out", type=Path, default=OUTPUT)
    cli.add_argument("--only", type=int, nargs="+", help="National numbers to export")
    cli.add_argument("--variant", type=int, nargs="+", help="0 default, 1 shiny, 2 alternate, 3 alternate shiny")
    cli.add_argument("--verify-only", action="store_true", help="Check existing GLBs against their source SDRs")
    args = cli.parse_args()
    if not __debug__:
        cli.error("run with assertions enabled for verification")
    names = _names()
    args.out.mkdir(parents=True, exist_ok=True)
    used = sum(p.stat().st_size for p in args.out.iterdir() if p.is_file())
    count = size = faces = clips = 0
    worst = 0
    for path in sorted(args.source.glob("???-?.sdr")):
        dex, variant = map(int, path.stem.split("-"))
        if args.only and dex not in args.only or args.variant and variant not in args.variant:
            continue
        label = _label(path, names)
        dest = args.out/(label.replace(" ", "-")+".glb")
        mesh = decode(path.read_bytes())
        blob = dest.read_bytes() if args.verify_only else export(mesh, label, path.name)
        error = verify(blob, mesh)
        if not args.verify_only:
            used += len(blob) - (dest.stat().st_size if dest.exists() else 0)
            if used > MAX_BYTES or shutil.disk_usage(args.out).free - len(blob) < FREE_FLOOR:
                raise RuntimeError("reference export would cross the disk space limit")
            if not dest.exists() or dest.read_bytes() != blob:
                tmp = dest.with_suffix(".glb.tmp")
                tmp.write_bytes(blob)
                tmp.replace(dest)
        count += 1
        size += len(blob)
        faces += len(mesh.faces)
        clips += len(mesh.poses.clips)
        worst = max(error, worst)
        print(f"{count:3d}  {dest.name}  {len(mesh.faces)} triangles  {len(blob):,} bytes", flush=True)
    if not count:
        cli.error("no matching SDRs")
    print(f"Verified {count} files, {faces:,} triangles, {clips:,} clips, {size:,} bytes. "
          f"Maximum position delta {worst:.7g} source units.")


if __name__ == "__main__":
    main()
