"""Sample native Battle Revolution SDR animation curves in model space.

This offline reader uses the data structures and transform order in the supplied
GSsceneData, GSanimationPlayer, GSnull, GSjoint and 80220DC4 sources. See
docs/pbr-motion.md for the two different rest poses and the skinning convention.
"""
from __future__ import annotations

import math
from dataclasses import dataclass
from struct import unpack_from

import numpy as np

JOINT = 2
_KEY = np.dtype([("mode", ">u2"), ("value", ">u2"), ("left", ">u2"),
                 ("right", ">u2"), ("time", ">f4")])
_SCALAR = {0: ">f4", 5: "u1", 6: "i1", 7: ">u2", 8: ">i2"}
# IslandWalker's five presentation roles. Keep the actual SDR names accessible
# as well. Some archives spell "damage" as "damege".
_ROLES = {
    "idle": ("wait", "kuchu_wait", "wait_a"),
    "attack": ("hikkaku", "punch", "kick", "tackle", "kime_phy", "kime_a", "kyukoka", "kime"),
    "critical": ("kime", "kyukoka", "kime_phy", "kime_a"),
    "hit": ("damage", "damege"),
    "faint": ("down", "kuchu_down"),
}


@dataclass(frozen=True)
class Clip:
    index: int
    name: str
    start: float       # Two authored markers inside the full animation.
    end: float
    length: float      # Playback spans 0..length, all times in seconds.


def _rotation(xyz):
    """Right-handed Rz @ Ry @ Rx, angles in radians."""
    cx, cy, cz = np.moveaxis(np.cos(xyz), -1, 0)
    sx, sy, sz = np.moveaxis(np.sin(xyz), -1, 0)
    return np.stack((cz*cy, cz*sy*sx - sz*cx, cz*sy*cx + sz*sx,
                     sz*cy, sz*sy*sx + cz*cx, sz*sy*cx - cz*sx,
                     -sy, cy*sx, cy*cx), axis=-1).reshape(xyz.shape + (3,))


def _concat(a, b):
    """Broadcast affine matrix products on native, row-major 3x4 arrays."""
    result = a[..., :3] @ b
    result[..., 3] += a[..., 3]
    return result


def _inverse(a):
    r = np.linalg.inv(a[..., :3])
    return np.concatenate((r, r @ -a[..., 3:4]), axis=-1)


def _track(data, q, t, times):
    """Evaluate one GSanimTrackData at arbitrary cursor times in seconds."""
    kind, exponent = data[q+6], data[q+7]
    values_at, controls_at, n, nc, _, keys_at, nk, rate = unpack_from(">IIHHfIHH", data, t)
    if not n or not values_at or kind not in _SCALAR or exponent > 30:
        raise ValueError(f"invalid SDR track at 0x{t:x} (type {kind}, count {n})")
    unit = np.float32(1 << exponent) if kind else np.float32(1)
    raw = np.frombuffer(data, _SCALAR[kind], n, values_at)
    if not keys_at:
        # A packed track is already sampled. The low byte of mCachedIndex
        # stores the original rate. Use nearest frame, ties rounding up.
        idx = (times * (rate & 255) + 0.5).astype(np.int32).clip(0, n-1)
        return raw[idx].astype(np.float32) / unit
    if not nk:
        raise ValueError(f"no keyframes at 0x{keys_at:x}")
    keys = np.frombuffer(data, _KEY, nk, keys_at)
    values = raw.astype(np.float32) / unit
    if nk == 1:
        return np.full_like(times, values[keys[0]["value"]])
    # At an interior boundary the original steps only while k2.time < cursor.
    # A few first keys have *negative* times, including cubic keys whose
    # interpolation has already begun by the first frame.
    i = (np.searchsorted(keys["time"], times, side="left") - 1).clip(0, nk-2)
    a, b = keys[i], keys[i+1]
    mode = a["mode"]
    y = values[a["value"]]
    if mode.any():
        if (mode > 2).any():
            raise ValueError(f"unknown interpolation at 0x{keys_at:x}")
        u = ((times - a["time"]) / (b["time"] - a["time"])).clip(0, 1)
        p1 = values[b["value"]]
        linear = mode == 1
        y[linear] = (1-u[linear])*y[linear] + u[linear]*p1[linear]
        cubic = mode == 2
        if cubic.any():
            # Controls are already in slope * interval units. Neither the
            # fixed-point factor nor another time delta applies to them.
            ctrl = np.frombuffer(data, ">f4", nc, controls_at)
            v = u[cubic]
            v2 = v*v
            v3 = v2*v
            h11 = v3 - v2
            h01 = v2 + v2 - v3 - h11
            h10 = v + (h11 - v2)
            y[cubic] = ((1-h01)*y[cubic] + h01*p1[cubic]
                        + h10*ctrl[a["right"][cubic]] + h11*ctrl[b["left"][cubic]])
        if kind:
            # GS caches the interpolated scalar back into its original integer
            # type before dividing by 2^mScaleExp at channel dispatch.
            y = (y * unit).astype(raw.dtype).astype(np.float32) / unit
    y[times >= keys["time"][-1]] = values[keys["value"][-1]]
    return y


class PoseDecoder:
    """Read one GSobjectData from a decompressed SDR. Arrays use GSnodeData.mIndex."""

    def __init__(self, data: bytes, object_index=0):
        self.data = data

        def u(p):
            return unpack_from(">I", data, p)[0]

        def h(p):
            return unpack_from(">H", data, p)[0]

        def name(p):
            at = u(p)
            if not at:
                return ""
            end = data.find(b"\0", at)
            if end < 0:
                raise ValueError(f"unterminated name at 0x{at:x}")
            return data[at:end].decode("cp932", errors="replace")

        if u(0) != 0x01000004 or not 0 <= object_index < h(0x18):
            raise ValueError("expected SDR version 0x01000004 and a valid object index")
        self.object = obj = u(u(8) + 4*object_index)
        self.name = name(obj)
        self.root = u(obj+0x10)
        count, nclips = h(obj+6), h(obj+8)
        first = u(obj+12)
        self.clips = tuple(Clip(i, name(p), *unpack_from(">fff", data, p+4))
                           for i in range(nclips) for p in [first + i*0x30])
        self.clip_names = {c.name: c.index for c in self.clips}
        self.roles = {}
        for role, options in _ROLES.items():
            for label in options:
                if label in self.clip_names:
                    self.roles[role] = self.clip_names[label]
                    break
        # Their ordinary wait is a separate resting-on-land animation. All
        # four of their battle actions begin at the airborne wait position.
        if self.name in ("camome", "togekiss") and "kuchu_wait" in self.clip_names:
            self.roles["idle"] = self.clip_names["kuchu_wait"]

        # In these SDRs the indices follow depth-first ordering. Walk explicit
        # links rather than assuming all the joints are laid out consecutively.
        self.nodes = []
        self.parents = []
        pending = [(self.root, -1)]
        while pending:
            p, parent = pending.pop()
            if not p:
                continue
            i = h(p+8)
            if i != len(self.nodes) or i >= count:
                raise ValueError(f"invalid SDR node order at 0x{p:x}")
            self.nodes.append(p)
            self.parents.append(parent)
            pending.extend(((u(p+0x28), parent), (u(p+0x24), i)))
        if len(self.nodes) != count or not count:
            raise ValueError("SDR node count mismatch")
        self.names = [name(p+4) for p in self.nodes]
        self.kinds = [u(p) for p in self.nodes]
        self.flags = [h(p+10) for p in self.nodes]
        self.joint_indices = [i for i, t in enumerate(self.kinds) if t == JOINT]
        self._default = np.zeros((count, 3, 3), np.float32)
        self._default[:, 2, :] = 1
        pre = np.zeros((count, 3), np.float32)
        self._pivots = {}
        self._compensate = []
        self._inverse = np.tile(np.eye(3, 4, dtype=np.float32), (count, 1, 1))
        self._channels = [dict() for _ in self.clips]
        for i, p in enumerate(self.nodes):
            parent = self.parents[i]
            for k in range(3):
                at = u(p+12+4*k)
                if at:
                    self._default[i, k] = unpack_from(">3f", data, at)
            if self.kinds[i] == JOINT:
                pre[i] = unpack_from(">3f", data, p+0x34)
                self._inverse[i] = np.frombuffer(data, ">f4", 12, p+0x44).reshape(3, 4)
                if (parent >= 0 and self.kinds[parent] == JOINT
                        and self.flags[i] & 8 and u(p+0x30) & 8):
                    self._compensate.append(i)
            elif u(p+0x18):
                self._pivots[i] = np.frombuffer(data, ">f4", 9, u(p+0x18)).reshape(3, 3)
            a = u(p+0x20)
            visited = set()
            while a:
                clip = h(a)
                if a in visited or clip >= nclips:
                    raise ValueError(f"bad SDR clip list at 0x{a:x}")
                visited.add(a)
                for j in range(h(a+2)):
                    q = u(a+4) + j*16
                    channel, component = data[q+1], data[q+2]
                    if not ((channel < 3 and 1 <= component <= 3)
                            or (channel == 3 and component == 0)):
                        raise ValueError(f"unsupported SDR channel at 0x{q:x}")
                    # Some animation lists write the same axis twice. The
                    # final callback wins, just as in updateChannels().
                    self._channels[clip][i, channel, component-1] = q, u(q+8)
                a = u(a+12)
        self._pre = _rotation(pre)

    def clip_id(self, clip: str | int) -> int:
        if isinstance(clip, str):
            return self.roles[clip] if clip in self.roles else self.clip_names[clip]
        if not -1 <= clip < len(self.clips):
            raise IndexError(clip)
        return clip

    def times(self, clip, fps=30):
        """Regular samples in [0,length), no extra repeated endpoint for loops."""
        i = self.clip_id(clip)
        if not math.isfinite(fps) or fps <= 0:
            raise ValueError("expected positive frame rate")
        # Some files round the length 1/100 of a 60 Hz tick upwards.
        duration = round(self.clips[i].length*60) / 60 if i >= 0 else 0
        n = max(1, math.ceil(duration*fps - 1e-6))
        return np.arange(n, dtype=np.float32) / np.float32(fps)

    def _components(self, clip, times):
        trs = np.broadcast_to(self._default, (len(times),) + self._default.shape).copy()
        if clip >= 0:
            for (i, channel, axis), (q, t) in self._channels[clip].items():
                if channel < 3:
                    trs[:, i, channel, axis] = _track(self.data, q, t, times)
        trans, euler, scale = np.moveaxis(trs, 2, 0)
        tiny = np.abs(scale) < 1e-5
        scale[tiny] = np.where(scale[tiny] < 0, -1e-5, 1e-5)
        r = self._pre @ _rotation(euler)
        for i, (pivot, to_rot, to_trans) in self._pivots.items():
            local = pivot * scale[:, i] + to_rot
            trans[:, i] += (r[:, i] @ local[..., None])[..., 0] + to_trans
        return trans, r, scale

    def _locals(self, clip, times):
        trans, r, scale = self._components(clip, times)
        linear = r * scale[..., None, :]
        for i in self._compensate:
            linear[:, i] /= scale[:, self.parents[i], :, None]
        return np.concatenate((linear, trans[..., None]), axis=-1)

    def _world(self, local, rest=False):
        for i, parent in enumerate(self.parents):
            if rest and self.kinds[i] == JOINT:
                local[:, i] = _inverse(self._inverse[i])
            elif parent >= 0 and self.flags[i] & 8:
                local[:, i] = _concat(local[:, parent], local[:, i])
        return local

    def sample_times(self, clip, times):
        """Absolute node matrices [frame, node, 3, 4] at specified seconds."""
        i = self.clip_id(clip)
        t = np.asarray(times, dtype=np.float32)
        if t.ndim != 1 or not np.isfinite(t).all():
            raise ValueError("expected a finite vector of times in seconds")
        t = t.clip(0, self.clips[i].length if i >= 0 else 0)
        return self._world(self._locals(i, t))

    def sample(self, clip: str | int, fps=30):
        """Use a role, native name, zero-based clip index or -1 for no animation."""
        return self.sample_times(clip, self.times(clip, fps))

    def visibility(self, clip, fps=30):
        """Local visibility flags, including animated shape switches [frame, node]."""
        i = self.clip_id(clip)
        times = self.times(i, fps)
        flags = np.asarray(self.flags) & 16 != 0
        visible = np.tile(flags, (len(times), 1))
        if i >= 0:
            for (node, channel, _), (q, t) in self._channels[i].items():
                if channel == 3:
                    visible[:, node] = _track(self.data, q, t, times) != 0
        return visible

    def neutral_pose(self):
        """Unanimated node defaults. These can differ from authored binds."""
        return self.sample(-1)[0]

    def bind_pose(self):
        """Inverse of each authored joint bind. Other nodes keep local defaults."""
        return self._world(self._locals(-1, [0]), rest=True)[0]

    def inverse_bind(self):
        """Native joint inverse binds, with identity for non-joints."""
        return self._inverse.copy()

    def skin_matrices(self, world):
        """Joint skin matrices and root-relative rigid matrices for other nodes."""
        world = np.asarray(world, dtype=np.float32)
        if world.ndim < 3 or world.shape[-3:] != self._inverse.shape:
            raise ValueError("expected [..., node, 3, 4] world matrices")
        return _concat(_inverse(world[..., :1, :, :]), _concat(world, self._inverse))

    def skin(self, clip: str | int, fps=30):
        return self.skin_matrices(self.sample(clip, fps))
