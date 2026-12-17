#!/usr/bin/env python3
"""Milestone 450 (decision 0608): the hair cards' fibre directions, as the showcase gives them to BaseMaterial3D.hair.

Two fields per hair mesh, at its vertices:
* the flow map's (milestone 244): the texture's direction across its strands (hair_<style>_flow.png) turned a quarter in
  the surface's frame (the tangent along u, the binormal along v, as Godot builds them from the UV map), as the material
  takes it;
* the traced strands' (FellowPerson._traced_fibres): the four nearest segments of <name>_hair.json's guides within 3 cm,
  weighted by the inverse square of their distance, averaged twice with the neighbours along the mesh's triangles'
  edges, in the surface.

It prints how many vertices disagree with their neighbours by more than 60 degrees in each, and the angle between the
two fields (as lines). The guides are generated (hair_guides.py, under Blender) and not in the repository.

    python3 tools/fellow_characters/fibre_field_check.py showcase/people/giulia.glb showcase/people/giulia_hair.json \
        showcase/people/hair_ponytail01_flow.png
"""

import io
import json
import struct
import sys

import numpy as np
from PIL import Image

REACH = 0.03
NEAREST = 4
SMOOTH = 2


def _glb(path):
    f = open(path, "rb").read()
    n = struct.unpack("<I", f[12:16])[0]
    j = json.loads(f[20 : 20 + n])
    off = 20 + n
    bn = struct.unpack("<I", f[off : off + 4])[0]
    binc = f[off + 8 : off + 8 + bn]
    ct = {5126: np.float32, 5123: np.uint16, 5125: np.uint32, 5121: np.uint8}
    nc = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}

    def acc(i):
        a = j["accessors"][i]
        bv = j["bufferViews"][a["bufferView"]]
        start = bv.get("byteOffset", 0) + a.get("byteOffset", 0)
        arr = np.frombuffer(binc, ct[a["componentType"]], a["count"] * nc[a["type"]], start)
        return arr.reshape(a["count"], nc[a["type"]]) if nc[a["type"]] > 1 else arr

    return j, acc


def _unit(v):
    n = np.linalg.norm(v, axis=-1, keepdims=True)
    return np.where(n > 1e-12, v / np.maximum(n, 1e-12), 0.0)


def main():
    glb, guides_json, flow_png = sys.argv[1], sys.argv[2], sys.argv[3]
    style = flow_png.split("hair_")[-1].replace("_flow.png", "")
    j, acc = _glb(glb)
    mesh = [m for m in j["meshes"] if m["name"].startswith(style)][0]
    pr = mesh["primitives"][0]
    P = acc(pr["attributes"]["POSITION"]).astype(np.float64)
    N = _unit(acc(pr["attributes"]["NORMAL"]).astype(np.float64))
    UV = acc(pr["attributes"]["TEXCOORD_0"]).astype(np.float64)
    I = acc(pr["indices"]).reshape(-1, 3)

    # The traced field.
    mids, dirs = [], []
    for g in json.load(open(guides_json))["guides"]:
        g = np.array(g)
        for k in range(len(g) - 1):
            v = g[k + 1] - g[k]
            if v @ v > 1e-12:
                mids.append((g[k] + g[k + 1]) / 2)
                dirs.append(v / np.linalg.norm(v))
    mids, dirs = np.array(mids), np.array(dirs)
    S = np.zeros_like(P)
    for i in range(len(P)):
        dist = np.linalg.norm(mids - P[i], axis=1)
        idx = np.argsort(dist)[:NEAREST]
        idx = idx[dist[idx] < REACH]
        if len(idx):
            S[i] = (dirs[idx] / ((dist[idx] + 0.002) ** 2)[:, None]).sum(0)
    S = _unit(S)
    traced = np.linalg.norm(S, axis=1) > 0
    for _ in range(SMOOTH):
        A = S.copy()
        for a, b, c in I:
            A[a] += S[b] + S[c]
            A[b] += S[c] + S[a]
            A[c] += S[a] + S[b]
        S = np.where(traced[:, None], _unit(A), 0.0)
    S = _unit(S - N * (N * S).sum(1, keepdims=True))

    # The flow map's field.
    T = np.zeros_like(P)
    B = np.zeros_like(P)
    for a, b, c in I:
        e1, e2 = P[b] - P[a], P[c] - P[a]
        t1, t2 = UV[b] - UV[a], UV[c] - UV[a]
        det = t1[0] * t2[1] - t2[0] * t1[1]
        if abs(det) < 1e-12:
            continue
        for x in (a, b, c):
            T[x] += (e1 * t2[1] - e2 * t1[1]) / det
            B[x] += (e2 * t1[0] - e1 * t2[0]) / det
    T = _unit(T - N * (N * T).sum(1, keepdims=True))
    B = _unit(B - N * (N * B).sum(1, keepdims=True) - T * (T * B).sum(1, keepdims=True))
    fl = np.asarray(Image.open(flow_png).convert("RGBA")).astype(np.float64) / 255.0
    h, w = fl.shape[:2]
    px = fl[np.clip((UV[:, 1] * h).astype(int), 0, h - 1), np.clip((UV[:, 0] * w).astype(int), 0, w - 1)]
    fx, fy = px[:, 0:1] * 2 - 1, px[:, 1:2] * 2 - 1
    F = _unit(np.where(px[:, 3:4] * 0.85 > 0.01, -fy * T + fx * B, B))

    # Neighbours by the triangles' edges.
    nb = [set() for _ in P]
    for a, b, c in I:
        nb[a] |= {b, c}
        nb[b] |= {c, a}
        nb[c] |= {a, b}

    def disagree(D):
        ok = np.linalg.norm(D, axis=1) > 0
        n = 0
        for i in range(len(P)):
            if not ok[i] or not nb[i]:
                continue
            m = sum(D[k] for k in nb[i] if ok[k])
            if np.linalg.norm(m) > 1e-9 and D[i] @ (m / np.linalg.norm(m)) < 0.5:
                n += 1
        return n

    both = (np.linalg.norm(F, axis=1) > 0) & (np.linalg.norm(S, axis=1) > 0)
    ang = np.degrees(np.arccos(np.clip(np.abs((F[both] * S[both]).sum(1)), 0, 1)))
    print(f"{glb}: {len(P)} vertices, {int(traced.sum())} near a guide")
    print(f"  disagreeing with their neighbours by > 60 deg: flow map {disagree(F)}, traced {disagree(S)}")
    print(f"  the flow map against the traced (as lines): median {np.median(ang):.0f} deg, over 45 deg {100 * (ang > 45).mean():.0f} %")


if __name__ == "__main__":
    main()
