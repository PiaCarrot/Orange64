"""Read GStexture images and the active, diffuse SDR material layers.

The input is a local decompressed SDR. Outputs keep the original normalized GX
UV convention, including the part of the sheet selected for the requested pose.
The data structures correspond to GStexture.hpp, GSsceneData.hpp and
GSmaterial.cpp from the supplied Battle Revolution sources.
"""
from __future__ import annotations

from dataclasses import dataclass
from math import cos, sin
from struct import unpack_from

import numpy as np
from PIL import Image

from .pbr_poses import PoseDecoder, _track


def _expand(n, bits):
    n = n.astype(np.uint16) & ((1 << bits) - 1)
    if bits == 3:
        return (n << 5) | (n << 2) | (n >> 1)
    return (n << (8-bits)) | (n >> (2*bits-8))


def _rgb565(words):
    return np.stack((_expand(words >> 11, 5), _expand(words >> 5, 6),
                     _expand(words, 5), np.full_like(words, 255)), axis=-1)


def _cmpr(data):
    # GX CMPR: each 8x8 tile contains TL, TR, BL and BR 4x4 blocks.
    # Endpoints and 2-bit indices are both in big-endian order.
    blocks = data.reshape(-1, 8)
    endpoints = blocks[:, :4].copy().view(">u2")
    c0, c1 = np.moveaxis(_rgb565(endpoints).astype(np.uint16), 1, 0)
    opaque = endpoints[:, 0] > endpoints[:, 1]
    mid = (c0 + c1) >> 1
    c2 = np.where(opaque[:, None], (5*c0 + 3*c1) >> 3, mid)
    c3 = np.where(opaque[:, None], (3*c0 + 5*c1) >> 3, mid)
    c3[~opaque, 3] = 0
    palette = np.stack((c0, c1, c2, c3), axis=1).astype(np.uint8)
    rows = blocks[:, 4:, None]
    idx = (rows >> np.array([6, 4, 2, 0], np.uint8)) & 3
    pixels = palette[np.arange(len(blocks))[:, None, None], idx]
    return pixels.reshape(-1, 2, 2, 4, 4, 4).transpose(0, 1, 3, 2, 4, 5).reshape(-1, 8, 8, 4)


def decode_texture(data, at):
    """Decode mip zero of a GStexture at a file offset to a PIL RGBA image."""
    w, h, fmt = unpack_from(">HH4xI", data, at)
    # mMipmaps is relative to the GStexture, not the start of the scene.
    start = at + unpack_from(">I", data, at+0x28)[0]
    size = unpack_from(">I", data, at+0x4c)[0]
    if fmt in (0x40, 0xb0):           # I4, CMPR
        tw, th, tile_bytes = 8, 8, 32
    elif fmt in (0x41, 0x42):         # IA4, I8
        tw, th, tile_bytes = 8, 4, 32
    elif fmt in (0x43, 0x44, 0x90):   # IA8, RGB565, RGB5A3
        tw, th, tile_bytes = 4, 4, 32
    elif fmt == 0x45:                 # RGBA8
        tw, th, tile_bytes = 4, 4, 64
    else:
        raise ValueError(f"unsupported GStexture format 0x{fmt:x} at 0x{at:x}")
    nx, ny = (w+tw-1)//tw, (h+th-1)//th
    need = nx*ny*tile_bytes
    if not w or not h or start <= at or need > size or start+size > len(data):
        raise ValueError(f"invalid {w}x{h} GStexture at 0x{at:x}")
    raw = np.frombuffer(data, np.uint8, need, start)
    if fmt == 0xb0:
        pixels = _cmpr(raw)
    elif fmt == 0x45:
        ar, gb = np.moveaxis(raw.reshape(-1, 2, 16, 2), 1, 0)
        pixels = np.stack((ar[..., 1], gb[..., 0], gb[..., 1], ar[..., 0]), axis=-1)
    elif fmt == 0x44:
        pixels = _rgb565(raw.view(">u2"))
    elif fmt == 0x90:
        words = raw.view(">u2")
        rgb5 = np.stack((_expand(words >> 10, 5), _expand(words >> 5, 5),
                         _expand(words, 5), np.full_like(words, 255)), axis=-1)
        a3rgb4 = np.stack((_expand(words >> 8, 4), _expand(words >> 4, 4),
                           _expand(words, 4), _expand(words >> 12, 3)), axis=-1)
        pixels = np.where((words & 0x8000)[:, None], rgb5, a3rgb4)
    else:
        # Plain intensity textures in the creature materials are opaque
        # grayscale art, including the black outlines on Wingull's eye sheet.
        if fmt == 0x43:
            alpha, intensity = raw[::2], raw[1::2]
        elif fmt == 0x41:
            alpha, intensity = _expand(raw >> 4, 4), _expand(raw, 4)
        elif fmt == 0x40:
            intensity = _expand(np.stack((raw >> 4, raw), axis=1).ravel(), 4)
            alpha = np.full_like(intensity, 255)
        else:
            intensity, alpha = raw, np.full_like(raw, 255)
        pixels = np.stack((intensity, intensity, intensity, alpha), axis=-1)
    rgba = pixels.astype(np.uint8, copy=False).reshape(ny, nx, th, tw, 4)
    rgba = rgba.transpose(0, 2, 1, 3, 4).reshape(ny*th, nx*tw, 4)
    return Image.fromarray(np.ascontiguousarray(rgba[:h, :w]))


def _texcoord(params):
    # GSmaterial::fn_801E9C74: scale, subtract 0.5, rotate, add 0.5 and offset.
    x, y, a, s, t = params
    c, r = cos(a), sin(a)
    return np.array(((s*c, -t*r, x + 0.5*(1-c+r)),
                     (s*r, t*c, y + 0.5*(1-c-r))), dtype=np.float32)


def _pixel(x, size, wrap):
    i = np.floor(x * size).astype(np.int32)
    if wrap == 1:
        return i % size
    if wrap == 2:
        i %= size*2
        return np.minimum(i, 2*size - 1 - i)
    return i.clip(0, size-1)


@dataclass
class Layer:
    image: Image.Image
    uv: np.ndarray
    wrap: tuple[int, int]
    channel: int
    texture: int                 # GStexture offset, 0 for a solid fill
    mode: str                    # base, over, add

    def apply(self, uv):
        """Transform raw [...,2] normalized coordinates, leaving wrapping to rasterization."""
        a = np.asarray(uv, dtype=np.float32)
        return a @ self.uv[:, :2].T + self.uv[:, 2]

    def sample(self, uv):
        """Nearest RGBA pixels for raw coordinates in this layer's UV set."""
        coords = self.apply(uv)
        x = _pixel(coords[..., 0], self.image.width, self.wrap[0])
        y = _pixel(coords[..., 1], self.image.height, self.wrap[1])
        return np.asarray(self.image)[y, x]


@dataclass
class Material:
    offset: int
    index: int
    name: str
    layers: tuple[Layer, ...]
    diffuse: tuple[int, ...]

    # The primary layer can be used directly for a single-texture bake.
    @property
    def image(self):
        return self.layers[0].image

    @property
    def uv(self):
        return self.layers[0].uv

    @property
    def wrap(self):
        return self.layers[0].wrap

    @property
    def channel(self):
        return self.layers[0].channel

    def apply(self, uv):
        return self.layers[0].apply(uv)

    def sample(self, uv_sets):
        """Sample all diffuse and emissive layers from raw [..., set, 2] UVs."""
        coords = np.asarray(uv_sets, np.float32)
        if coords.ndim < 2 or coords.shape[-1] != 2:
            raise ValueError("expected UVs with shape [..., set, 2]")
        for layer in self.layers:
            if not layer.texture:
                color = np.broadcast_to(np.asarray(layer.image)[0, 0], coords.shape[:-2] + (4,))
            else:
                color = layer.sample(coords[..., layer.channel, :])
            if layer.mode == "base":
                out = color
            else:
                out = _blend(out, color, layer.mode)
        return out


def _blend(rgba, color, mode):
    dst = rgba.astype(np.uint16)
    src = color.astype(np.uint16)
    if mode == "add":
        dst[..., :3] = np.minimum(255, dst[..., :3] + src[..., :3])
    elif mode == "over":
        a = src[..., 3:]
        dst[..., :3] = (dst[..., :3]*(255-a) + src[..., :3]*a + 127)//255
        dst[..., 3:] = a + (dst[..., 3:]*(255-a) + 127)//255
    return dst.astype(np.uint8)


class TextureDecoder:
    """Decode all materials by GSmaterialData file offset or table index."""

    def __init__(self, data: bytes, clip="idle", seconds=0.0, poses=None):
        self.data = data
        self.poses = poses if poses is not None else PoseDecoder(data)
        self._images = {}
        self.texture_offsets = self._table(0xc, 0x1a)
        self.material_offsets = self._table(0x14, 0x1e)
        self.set_pose(clip, seconds)

    def _u(self, at):
        return unpack_from(">I", self.data, at)[0]

    def _table(self, pointer, count):
        n = unpack_from(">H", self.data, count)[0]
        return unpack_from(f">{n}I", self.data, self._u(pointer))

    def texture(self, offset):
        """Raw decoded color pixels. Multiple slots may share a mip payload."""
        key = (self.data[offset:offset+12], offset + self._u(offset+0x28))
        if key not in self._images:
            self._images[key] = decode_texture(self.data, offset)
        return self._images[key]

    def set_pose(self, clip="idle", seconds=0.0):
        """Choose any native expression or action, rebuilding UV transforms and tints."""
        self.clip = self.poses.clip_id(clip)
        length = self.poses.clips[self.clip].length if self.clip >= 0 else 0
        self.time = np.array([np.clip(seconds, 0, length)], dtype=np.float32)
        self.materials = {p: self._material(p, i) for i, p in enumerate(self.material_offsets)}
        self.by_index = tuple(self.materials.values())

    def _animated(self, p, transforms, emission):
        data = self.data
        a = self._u(p+0x84)
        visited = set()
        while a:
            if a in visited:
                raise ValueError(f"cyclic GS material keys at 0x{a:x}")
            visited.add(a)
            clip, n, start = unpack_from(">HHI", data, a)
            if clip == self.clip:
                for j in range(n):
                    q = start+j*16
                    code, component, slot = data[q+1:q+4]
                    value = float(_track(data, q, self._u(q+8), self.time)[0])
                    if code == 0x14:
                        transforms[slot][component-1] = value
                    elif code == 0x15:
                        transforms[slot][2] = value
                    elif code == 0x16:
                        transforms[slot][component+2] = value
                    elif code == 0x1b:
                        emission[component-1] = value
                    else:
                        raise ValueError(f"unhandled material channel {code} at 0x{q:x}")
            a = self._u(a+12)

    def _material(self, p, index):
        data = self.data
        at = self._u(p)
        name = data[at:data.index(b"\0", at)].decode("cp932", errors="replace")
        diffuse = tuple(data[p+0x64:p+0x68])
        emission = np.array(list(data[p+0x70:p+0x74]), dtype=np.uint16)
        slots = [self._u(p+0x18+i*4) for i in range(data[p+0x5a])]
        generators = [self._u(p+0x2c+i*4) for i in range(data[p+0x5b])]
        transforms = [list(unpack_from(">5f", data, g+4)) for g in generators]
        self._animated(p, transforms, emission)

        def layer(slot, coord, mode, swap=255):
            t = slots[slot]
            gen = generators[coord]
            if data[gen+2] != 0 or not 4 <= data[gen+1] <= 11:
                raise ValueError(f"expected diffuse mesh UV source for {name}")
            color = self.texture(t)
            if swap != 255:
                # Many shiny variants reuse identical pixels and change only
                # this TEV channel order and/or their material tint.
                table = p+0x0c+4*swap
                order = list(data[table:table+4])
                color = Image.fromarray(np.asarray(color)[..., order])
            return Layer(color, _texcoord(transforms[coord]), unpack_from(">II", data, t+16),
                         data[gen+1]-4, t, mode)

        layers = []
        for j in range(data[p+0x5c]):
            stage = self._u(p+0x40+4*j)
            kind, op, _, swap, tex, coord, _ = data[stage:stage+7]
            if kind or op != (1 if j else 0):
                raise ValueError(f"unsupported TEV operation for {name} at 0x{stage:x}")
            layers.append(layer(tex, coord, "over" if op else "base", swap))

        # Use local N64 lighting for brightness. Keep the ratio between color
        # channels, including the shiny tints encoded in mMatData->_64.
        if layers:
            gain = max(diffuse[:3]) or 255
            for part in layers:
                factors = np.array(diffuse, np.uint16)
                divisor = np.array((gain, gain, gain, 255), np.uint16)
                if np.any(factors != divisor):
                    pixels = np.asarray(part.image).astype(np.uint16)
                    part.image = Image.fromarray(((pixels*factors + divisor//2)//divisor).astype(np.uint8))
        elif data[p+0x6e] == 255:
            layers.append(Layer(Image.new("RGBA", (1, 1), diffuse), np.eye(2, 3, dtype=np.float32),
                                (0, 0), 0, 0, "base"))

        # Solid glowing eyes and separate emission maps. Reflection and bump
        # stages rely on the original camera/lighting and are not diffuse art.
        if data[p+0x5d] & 2:
            slot, coord = data[p+0x6e:p+0x70]
            if slot == 255:
                if emission[:3].any():
                    pixels = _blend(np.asarray(layers[0].image), emission, "add")
                    layers[0].image = Image.fromarray(pixels)
            elif emission[:3].any() or not layers:
                glow = layer(slot, coord, "add" if layers else "base")
                if not (emission == 255).all():
                    pixels = np.asarray(glow.image).astype(np.uint16)
                    glow.image = Image.fromarray(((pixels*emission+127)//255).astype(np.uint8))
                if (len(layers) == 1 and glow.channel == layers[0].channel
                        and glow.wrap == layers[0].wrap and np.array_equal(glow.uv, layers[0].uv)):
                    base = layers[0]
                    image = glow.image.resize(base.image.size, Image.Resampling.NEAREST)
                    base.image = Image.fromarray(_blend(np.asarray(base.image), np.asarray(image), "add"))
                else:
                    layers.append(glow)
        if not layers:
            raise ValueError(f"empty material {name} at 0x{p:x}")
        return Material(p, index, name, tuple(layers), diffuse)
