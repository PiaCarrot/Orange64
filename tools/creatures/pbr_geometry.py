"""Read the original GX meshes and GSmodel skinning records in a local SDR.

No simplification, skeleton reduction, reorientation, or texture baking here.
The decoder keeps native model, material, joint and UV indices for the authoring
pipeline. See docs/pbr-motion.md for conventions and validation.
"""
from __future__ import annotations

from dataclasses import dataclass
from struct import unpack_from

import numpy as np

from .pbr_poses import JOINT, PoseDecoder, _concat
from .pbr_textures import TextureDecoder

MODEL = 3


def _u(data, at):
    return unpack_from(">I", data, at)[0]


def _h(data, at):
    return unpack_from(">H", data, at)[0]


def _weights(data, node, at, n, kinds):
    """Expand single runs, pair runs, and per-vertex residual influences."""
    joints = np.zeros((n, 4), np.int32)
    weights = np.zeros((n, 4), np.float32)
    if not at:
        # Rigid mesh positions are local to their GSmodel node. skin() gives
        # a root-relative draw matrix at this same node index.
        joints[:, 0] = node
        weights[:, 0] = 1
        return joints, weights
    ns, singles, npair, pairs, pair_weights, nx, extra = unpack_from(">HxxIHxxIIHxxI", data, at)
    start = 0
    for j in range(ns):
        count, joint = unpack_from(">HH", data, singles+j*4)
        end = start+count
        joints[start:end, 0] = joint
        weights[start:end, 0] = 1
        start = end
    for j in range(npair):
        count, a, b = unpack_from(">HHH", data, pairs+j*6)
        end = start+count
        # GSmodel sets GQR3 to unsigned 16-bit with 16 fractional bits.
        value = np.frombuffer(data, ">u2", count, pair_weights).astype(np.float32) / 65536.0
        joints[start:end, :2] = a, b
        weights[start:end, 0] = value
        weights[start:end, 1] = 1-value
        pair_weights += 2*count
        start = end
    if start != n:
        raise ValueError(f"skin runs at 0x{at:x} cover {start} of {n} vertices")
    if nx:
        rows = np.frombuffer(data, ">u2", nx*5, extra).reshape(nx, 5)
        ids = rows[:, 0]
        if np.max(ids) >= n or len(np.unique(ids)) != nx:
            raise ValueError(f"invalid supplementary skin entries at 0x{extra:x}")
        more = rows[:, 3:].astype(np.float32) / 65536.0
        joints[ids, 2:] = np.where(more > 0, rows[:, 1:3], 0)
        weights[ids, :2] *= 1-more.sum(axis=1, keepdims=True)
        weights[ids, 2:] = more
    used = np.unique(joints[weights != 0])
    if np.any(weights < 0) or any(j >= len(kinds) or kinds[j] != JOINT for j in used):
        raise ValueError(f"invalid GSjoint references at 0x{at:x}")
    return joints, weights


def _draw(data, mesh, nsets, stride):
    """Decode GX display list into corner indices and outward-facing triangles."""
    fmt, ptr, size = unpack_from(">III", data, mesh+0x10)
    # Every supplied SDR uses indexed float position, normal or NBT, plus
    # zero or more indexed float ST pairs. Validate the actual declaration.
    attributes = []
    for i in range(23):
        at = fmt+8*i
        if data[at] == 255:
            break
        attributes.append(tuple(data[at:at+6]))
    count = len(attributes)-2
    expected = [(9, 1, 4, 0, 3, stride),
                (10, 0, 4, 0, 3, 24) if stride == 24 else (25, 1, 4, 0, 3, 48)]
    expected += [(13+i, 1, 4, 0, 3, 8) for i in range(count)]
    if attributes != expected or count > nsets:
        raise ValueError(f"unknown GX vertex declaration {attributes} at 0x{fmt:x}")
    end = ptr+size
    indices, triangles = [], []
    start = 0
    for _ in range(_h(data, mesh+12)):
        op, n = unpack_from(">BH", data, ptr)
        ptr += 3
        indices.append(np.frombuffer(data, ">u2", n*len(attributes), ptr).reshape(n, -1))
        ptr += 2*n*len(attributes)
        if op == 0x98 and n >= 3:  # strip, alternating winding
            for i in range(n-2):
                j = start+i
                triangles.append((j, j+1, j+2) if i & 1 else (j, j+2, j+1))
        elif op == 0x90 and not n % 3:
            triangles.extend((j+2, j+1, j) for j in range(start, start+n, 3))
        elif op == 0x80 and not n % 4:  # shared diagonal 0..2
            for j in range(start, start+n, 4):
                triangles.extend(((j+2, j+1, j), (j+3, j+2, j)))
        else:
            raise ValueError(f"unsupported GX primitive 0x{op:x} ({n}) at 0x{mesh:x}")
        start += n
    if ptr > end or any(data[ptr:end]) or not triangles:
        raise ValueError(f"invalid display list at 0x{mesh:x}")
    # Split at real source attribute seams. Keep the different material draws
    # distinct, even if two materials reference one geometric position.
    corners, unique = np.unique(np.concatenate(indices), axis=0, return_inverse=True)
    faces = unique.reshape(-1)[np.asarray(triangles, np.int32)]
    # Repeated indices bridge multiple strips in a single GX primitive. These
    # never draw a pixel. Preserve coincident but independently skinned points.
    actual = np.all(faces != np.roll(faces, 1, axis=1), axis=1)
    return corners, faces[actual]


@dataclass
class Mesh:
    positions: np.ndarray        # [vertex, 3] bind coordinates, rigid shapes use node-local
    normals: np.ndarray          # [vertex, 3]
    uvs: np.ndarray              # [vertex, uv set, 2] native normalized GX ST
    joints: np.ndarray           # [vertex, 4] GSnodeData.mIndex
    weights: np.ndarray          # [vertex, 4]
    vertex_nodes: np.ndarray     # [vertex] GSmodel node
    source_indices: np.ndarray   # [vertex] original position index within GSmodel
    faces: np.ndarray            # [triangle, 3] right-handed winding
    materials: np.ndarray        # [triangle] GSmaterialData offset
    nodes: np.ndarray            # [triangle] GSmodel node index
    cull: np.ndarray             # [triangle] GX cull mode (0 none, 2 back)
    poses: PoseDecoder
    textures: TextureDecoder
    post: dict                   # GSmodel node -> additional local draw matrix

    def visibility(self, clip, fps=30):
        """Effective per-face visibility including all ancestors [frame, triangle]."""
        mask = self.poses.visibility(clip, fps)
        for i, parent in enumerate(self.poses.parents):
            if parent >= 0:
                mask[:, i] &= mask[:, parent]
        return mask[:, self.nodes]

    def deform(self, matrices, normals=False):
        """Apply one or more PoseDecoder.skin() frames. Return xyz or transformed normals."""
        skin = np.asarray(matrices, np.float32)
        if skin.shape[-3:] != (len(self.poses.nodes), 3, 4):
            raise ValueError("expected [..., node, 3, 4] skin matrices")
        source = self.normals if normals else self.positions
        out = np.zeros(skin.shape[:-3] + source.shape, np.float32)
        for k in range(self.weights.shape[1]):
            use = np.flatnonzero(self.weights[:, k])
            if not len(use):
                continue
            x = skin[..., self.joints[use, k], :, :]
            v = np.einsum("...nij,nj->...ni", x[..., :3], source[use])
            if not normals:
                v += x[..., 3]
            out[..., use, :] += v * self.weights[use, k, None]
        # Skinned positions are drawn through the model transform after the
        # weighted sum. Rigid attachments have already used this as their bone.
        for node, correction in self.post.items():
            draw = _concat(skin[..., node, :, :], correction)
            if np.max(np.abs(draw - np.eye(3, 4))) < 1e-7:
                continue
            use = np.flatnonzero(self.vertex_nodes == node)
            v = out[..., use, :] @ draw[..., :3].swapaxes(-2, -1)
            if not normals:
                v += draw[..., None, :, 3]
            out[..., use, :] = v
        if normals:
            out /= np.maximum(1e-8, np.linalg.norm(out, axis=-1, keepdims=True))
        return out

    def posed(self, clip, fps=30, normals=False):
        """Animated coordinates [frame, vertex, 3], with the source root removed."""
        return self.deform(self.poses.skin(clip, fps), normals)


def decode(data: bytes, poses=None, textures=None, include_hidden=False) -> Mesh:
    """Read full-resolution drawable meshes. include_hidden also retains collision proxies."""
    if poses is None:
        poses = textures.poses if textures is not None else PoseDecoder(data)
    if textures is None:
        textures = TextureDecoder(data, poses=poses)
    models = {}
    static = []
    for i, p in enumerate(poses.nodes):
        parent = poses.parents[i]
        shown = bool(poses.flags[i] & 16) or any(
            (i, 3, -1) in channels for channels in poses._channels)
        static.append(shown and (parent < 0 or static[parent]))
        if poses.kinds[i] == MODEL and (include_hidden or static[i]):
            m = _u(data, p+0x30)
            if m and _u(data, m+24):
                models[i] = m
    if not models:
        raise ValueError("no drawable GSmodel nodes")
    maxsets = max(1, max(_h(data, m+6) for m in models.values()))
    arrays = [[] for _ in range(11)]
    post = {}
    first = 0
    for node, m in models.items():
        flags, n, _, sets, vertex_at, weight_at, _, table, mesh = unpack_from(">4H5I", data, m)
        stride = 48 if flags & 32 else 24
        vertices = np.frombuffer(data, ">f4", n*(stride//4), vertex_at).reshape(n, -1)
        uv_arrays = []
        for i in range(sets):
            ptr, length = unpack_from(">IH", data, table+8*i)
            uv_arrays.append(np.frombuffer(data, ">f4", length*2, ptr).reshape(length, 2))
        joints, weights = _weights(data, node, weight_at, n, poses.kinds)
        extra = _u(data, poses.nodes[node]+0x34)
        if weight_at:
            post[node] = (np.frombuffer(data, ">f4", 12, extra).astype(np.float32).reshape(3, 4)
                          if extra else np.eye(3, 4, dtype=np.float32))
        elif extra:
            raise ValueError("unexpected rigid model correction")
        visited = set()
        while mesh:
            if mesh in visited:
                raise ValueError(f"cyclic GSmeshData at 0x{mesh:x}")
            visited.add(mesh)
            render_type, settings, material = unpack_from(">III", data, mesh)
            cull = data[settings+15] if render_type == 0 else 2
            corners, faces = _draw(data, mesh, sets, stride)
            pos, nrm = corners[:, 0], corners[:, 1]
            if np.any(pos != nrm):
                raise ValueError("normal index needs independent skin weights")
            uv = np.zeros((len(corners), maxsets, 2), np.float32)
            for i in range(corners.shape[1]-2):
                uv[:, i] = uv_arrays[i][corners[:, i+2]]
            for layer in textures.materials[material].layers:
                if layer.texture and layer.channel >= corners.shape[1]-2:
                    raise ValueError(f"missing UV set {layer.channel} on mesh 0x{mesh:x}")
            values = (vertices[pos, :3], vertices[nrm, 3:6], uv, joints[pos], weights[pos],
                      np.full(len(pos), node), pos, faces+first, np.full(len(faces), material),
                      np.full(len(faces), node), np.full(len(faces), cull))
            for dest, src in zip(arrays, values):
                dest.append(src)
            first += len(corners)
            mesh = _u(data, mesh+28)
    types = (np.float32, np.float32, np.float32, np.int32, np.float32,
             np.int32, np.int32, np.int32, np.int32, np.int32, np.uint8)
    result = [np.ascontiguousarray(np.concatenate(a), t) for a, t in zip(arrays, types)]
    return Mesh(*result, poses, textures, post)
