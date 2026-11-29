#!/usr/bin/env python3
"""Milestone 286: a person's strand guides traced from its exported .glb, without Blender.

make_characters.py traces each person's MakeHuman hair into strand guides (hair_guides.py) while it exports the .glb,
from Blender's data. The showcase's .glb files hold everything the tracer needs — the hair's mesh and texture, the body's
vertices and normals, the head bone's rest pose — so the guides can be traced again from them alone:

    python3 tools/fellow_characters/hair_guides_glb.py showcase/people/giulia.glb [--hair ponytail01] [--out <json>]

writes <name>_hair.json beside the .glb (the guides in the .glb's model space, glTF's axes: what fellow_person.gd reads;
never committed, as the ones make_characters.py writes). The hair's mesh is the one named after the person's hair in
people.json (or --hair). It needs numpy, scipy and Pillow; without Blender's mathutils the tracer's mesh queries (the
nearest point, a ray) run on a k-d tree of the triangles here.
"""

import argparse
import io
import json
import os
import struct
import sys

import numpy as np

_COMPONENTS = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
_WIDTH = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


def _load_glb(p_path):
    data = open(p_path, "rb").read()
    magic, _version, _length = struct.unpack("<III", data[:12])
    if magic != 0x46546C67:
        raise RuntimeError(f"{p_path}: not a .glb")
    off = 12
    gltf, binary = None, b""
    while off < len(data):
        clen, ctype = struct.unpack("<II", data[off : off + 8])
        chunk = data[off + 8 : off + 8 + clen]
        if ctype == 0x4E4F534A:
            gltf = json.loads(chunk)
        elif ctype == 0x004E4942:
            binary = chunk
        off += 8 + clen
    return gltf, binary


def _accessor(p_gltf, p_bin, p_index):
    acc = p_gltf["accessors"][p_index]
    view = p_gltf["bufferViews"][acc["bufferView"]]
    dtype = np.dtype(_COMPONENTS[acc["componentType"]])
    width = _WIDTH[acc["type"]]
    count = acc["count"]
    start = view.get("byteOffset", 0) + acc.get("byteOffset", 0)
    stride = view.get("byteStride", 0) or dtype.itemsize * width
    raw = np.frombuffer(p_bin, np.uint8, count=stride * (count - 1) + dtype.itemsize * width, offset=start)
    rows = np.lib.stride_tricks.as_strided(raw, shape=(count, dtype.itemsize * width), strides=(stride, 1))
    out = np.frombuffer(rows.copy().tobytes(), dtype).reshape(count, width)
    if acc.get("normalized"):
        out = out.astype(np.float32) / float(np.iinfo(dtype).max)
    return out.astype(np.float64)


def _image(p_gltf, p_bin, p_material):
    from PIL import Image

    tex = p_gltf["materials"][p_material].get("pbrMetallicRoughness", {}).get("baseColorTexture")
    if tex is None:
        return None
    img = p_gltf["images"][p_gltf["textures"][tex["index"]]["source"]]
    view = p_gltf["bufferViews"][img["bufferView"]]
    start = view.get("byteOffset", 0)
    blob = p_bin[start : start + view["byteLength"]]
    return np.asarray(Image.open(io.BytesIO(blob)).convert("RGBA")).astype(np.float32) / 255.0


def _mesh(p_gltf, p_bin, p_prefix):
    for m in p_gltf["meshes"]:
        if m.get("name", "").startswith(p_prefix):
            return m
    return None


def _triangles(p_gltf, p_bin, p_mesh):
    tris, uvs, mats = [], [], []
    for prim in p_mesh["primitives"]:
        pos = _accessor(p_gltf, p_bin, prim["attributes"]["POSITION"])
        uv = _accessor(p_gltf, p_bin, prim["attributes"]["TEXCOORD_0"])
        idx = _accessor(p_gltf, p_bin, prim["indices"]).astype(np.int64).reshape(-1, 3)
        tris.append(pos[idx])
        # (glTF's texture coordinates have v down; the tracer's, Blender's, v up)
        uv = np.stack([uv[:, 0], 1.0 - uv[:, 1]], axis=-1)
        uvs.append(uv[idx])
        mats.append(prim.get("material"))
    return np.concatenate(tris), np.concatenate(uvs), mats


def _closest_on_triangles(p, a, b, c):
    """The closest points to p on triangles (a, b, c) (arrays of them): Ericson's region test, vectorised."""
    ab, ac, ap = b - a, c - a, p - a
    d1, d2 = np.einsum("ij,ij->i", ab, ap), np.einsum("ij,ij->i", ac, ap)
    bp = p - b
    d3, d4 = np.einsum("ij,ij->i", ab, bp), np.einsum("ij,ij->i", ac, bp)
    cp = p - c
    d5, d6 = np.einsum("ij,ij->i", ab, cp), np.einsum("ij,ij->i", ac, cp)
    va = d3 * d6 - d5 * d4
    vb = d5 * d2 - d1 * d6
    vc = d1 * d4 - d3 * d2
    den = np.where(np.abs(va + vb + vc) < 1e-30, 1e-30, va + vb + vc)
    v = vb / den
    w = vc / den
    out = a + ab * v[:, None] + ac * w[:, None]  # (inside the face)
    # The edges and vertices, in the order of the regions' precedence (last assignment wins: reversed).
    t_bc = (d4 - d3) / np.where(np.abs((d4 - d3) + (d5 - d6)) < 1e-30, 1e-30, (d4 - d3) + (d5 - d6))
    m = (va <= 0) & ((d4 - d3) >= 0) & ((d5 - d6) >= 0)
    out[m] = (b + (c - b) * t_bc[:, None])[m]
    t_ac = d2 / np.where(np.abs(d2 - d6) < 1e-30, 1e-30, d2 - d6)
    m = (vb <= 0) & (d2 >= 0) & (d6 <= 0)
    out[m] = (a + ac * t_ac[:, None])[m]
    t_ab = d1 / np.where(np.abs(d1 - d3) < 1e-30, 1e-30, d1 - d3)
    m = (vc <= 0) & (d1 >= 0) & (d3 <= 0)
    out[m] = (a + ab * t_ab[:, None])[m]
    m = (d6 >= 0) & (d5 <= d6)
    out[m] = c[m]
    m = (d3 >= 0) & (d4 <= d3)
    out[m] = b[m]
    m = (d1 <= 0) & (d2 <= 0)
    out[m] = a[m]
    return out


class _NumpyMesh:
    """hair_guides._Mesh's queries (nearest point, ray cast) without Blender's BVH: a k-d tree of the triangles'
    centroids, the exact tests on the triangles near enough."""

    def __init__(self, p_tris, p_uvs):
        from scipy.spatial import cKDTree

        self.tris = np.asarray(p_tris, np.float64)
        self.uvs = np.asarray(p_uvs, np.float64)
        self.centroids = self.tris.mean(axis=1)
        self.reach = float(np.linalg.norm(self.tris - self.centroids[:, None, :], axis=2).max())
        n = np.cross(self.tris[:, 1] - self.tris[:, 0], self.tris[:, 2] - self.tris[:, 0])
        self.normals = n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-30)
        self.kd = cKDTree(self.centroids)
        e1 = self.tris[:, 1] - self.tris[:, 0]
        e2 = self.tris[:, 2] - self.tris[:, 0]
        t1 = self.uvs[:, 1] - self.uvs[:, 0]
        t2 = self.uvs[:, 2] - self.uvs[:, 0]
        det = t1[:, 0] * t2[:, 1] - t2[:, 0] * t1[:, 1]
        det = np.where(np.abs(det) < 1e-12, 1e-12, det)
        self.dpdu = (e1 * t2[:, 1:2] - e2 * t1[:, 1:2]) / det[:, None]
        self.dpdv = (e2 * t1[:, 0:1] - e1 * t2[:, 0:1]) / det[:, None]

    def _best(self, p, cand):
        cand = np.asarray(cand, np.int64)
        t = self.tris[cand]
        q = _closest_on_triangles(np.broadcast_to(p, (len(cand), 3)), t[:, 0], t[:, 1], t[:, 2])
        d = np.linalg.norm(q - p, axis=1)
        k = int(np.argmin(d))
        return q[k], int(cand[k]), float(d[k])

    def nearest(self, p):
        p = np.asarray(p, np.float64)
        _, first = self.kd.query(p, k=min(16, len(self.centroids)))
        loc, idx, dist = self._best(p, np.atleast_1d(first))
        # (the nearest triangle's centroid is at most its reach farther than its nearest point)
        cand = self.kd.query_ball_point(p, dist + self.reach)
        if cand:
            loc, idx, dist = self._best(p, cand)
        return loc, self.normals[idx], idx, dist

    def ray(self, p, d, far):
        p = np.asarray(p, np.float64)
        d = np.asarray(d, np.float64)
        d = d / max(np.linalg.norm(d), 1e-30)
        cand = np.asarray(self.kd.query_ball_point(p + d * (far * 0.5), far * 0.5 + self.reach), np.int64)
        if len(cand) == 0:
            return None
        t = self.tris[cand]
        e1 = t[:, 1] - t[:, 0]
        e2 = t[:, 2] - t[:, 0]
        h = np.cross(np.broadcast_to(d, e2.shape), e2)
        a = np.einsum("ij,ij->i", e1, h)
        ok = np.abs(a) > 1e-14
        f = np.where(ok, 1.0 / np.where(ok, a, 1.0), 0.0)
        sv = p - t[:, 0]
        u = f * np.einsum("ij,ij->i", sv, h)
        q = np.cross(sv, e1)
        v = f * (q @ d)
        dist = f * np.einsum("ij,ij->i", e2, q)
        hit = ok & (u >= 0) & (v >= 0) & (u + v <= 1) & (dist >= 0) & (dist <= far)
        if not hit.any():
            return None
        k = int(np.argmin(np.where(hit, dist, np.inf)))
        idx = int(cand[k])
        return p + d * dist[k], self.normals[idx], idx, float(dist[k])

    def uv_at(self, idx, p):
        a, b, c = self.tris[idx]
        v0, v1, v2 = b - a, c - a, p - a
        d00, d01, d11 = v0 @ v0, v0 @ v1, v1 @ v1
        d20, d21 = v2 @ v0, v2 @ v1
        den = d00 * d11 - d01 * d01
        if abs(den) < 1e-18:
            return self.uvs[idx].mean(axis=0)
        w1 = (d11 * d20 - d01 * d21) / den
        w2 = (d00 * d21 - d01 * d20) / den
        w0 = 1.0 - w1 - w2
        return w0 * self.uvs[idx][0] + w1 * self.uvs[idx][1] + w2 * self.uvs[idx][2]


def trace_glb(p_glb, p_hair, p_out):
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import hair_guides

    try:
        from mathutils.bvhtree import BVHTree  # noqa: F401 (Blender's: the tracer's own)
    except ImportError:
        hair_guides._Mesh = _NumpyMesh  # (without Blender: the same queries in numpy)

    gltf, binary = _load_glb(p_glb)
    hair = _mesh(gltf, binary, p_hair)
    body = _mesh(gltf, binary, "base")
    if hair is None or body is None:
        raise RuntimeError(f"{p_glb}: no mesh named {p_hair}* or base*")
    tris, uvs, mats = _triangles(gltf, binary, hair)
    rgba = _image(gltf, binary, mats[0])
    if rgba is None:
        raise RuntimeError(f"{p_glb}: the hair's material has no texture")
    bprim = body["primitives"][0]
    bverts = _accessor(gltf, binary, bprim["attributes"]["POSITION"])
    bnorm = _accessor(gltf, binary, bprim["attributes"]["NORMAL"])
    bnorm /= np.maximum(np.linalg.norm(bnorm, axis=1, keepdims=True), 1e-12)
    # The head bone's rest pose: its inverse bind matrix's inverse (the skinned meshes are in the model's space).
    skin = gltf["skins"][0]
    names = [gltf["nodes"][j].get("name", "") for j in skin["joints"]]
    if "Head" not in names:
        raise RuntimeError(f"{p_glb}: no Head bone")
    ibm = _accessor(gltf, binary, skin["inverseBindMatrices"])[names.index("Head")].reshape(4, 4).T  # (column-major)
    rest = np.linalg.inv(ibm)
    h0 = rest[:3, 3]
    axis = rest[:3, 1] / np.linalg.norm(rest[:3, 1])  # (a bone's length along its Y axis)
    centre = h0 + axis * 0.085
    radius = 0.085
    guides, root_c, tip_c, (centre, radius) = hair_guides.trace(tris, uvs, rgba, bverts, bnorm, centre, radius,
                                                                up=(0.0, 1.0, 0.0))
    hair_guides.write_json(p_out, guides, root_c, tip_c, centre, radius, False)
    return len(guides)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("glb")
    ap.add_argument("--hair", default="", help="the hair mesh's name (default: the person's in people.json)")
    ap.add_argument("--out", default="", help="the JSON (default: <name>_hair.json beside the .glb)")
    a = ap.parse_args()
    name = os.path.splitext(os.path.basename(a.glb))[0]
    hair = a.hair
    if not hair:
        people = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "people.json")))["people"]
        hair = next((p.get("hair", "") for p in people if p.get("name") == name), "")
    if not hair:
        sys.exit(f"{name}: no hair in people.json (--hair)")
    out = a.out or os.path.splitext(a.glb)[0] + "_hair.json"
    n = trace_glb(a.glb, hair, out)
    print(f"{name}: {n} guides from {hair} -> {out}")


if __name__ == "__main__":
    main()
