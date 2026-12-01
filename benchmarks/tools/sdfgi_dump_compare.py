#!/usr/bin/env python3
"""FellowEngine decision 0440: SDFGI's state, dumped by rendering/fellow/debug/sdfgi_dump_frame, compared.

    sdfgi_dump_compare.py A.bin B.bin [--base BASE.bin] [--json out.json]

A and B: two dumps of the same scene at the same probe update (two GPUs or drivers; two settings). Per cascade it
reports, for B against A, in stops (log2 of B's sum over A's): the distance field (share of cells equal), the solid
cells (the same cells, their albedo), the cells' light (E5B9G9R9) and its anisotropy, the probes' newest history entry
(the rays of this update), their averages (SH, the first coefficient) and the octahedral irradiance the screen and the
cells read. With --base (the dump both A and B were loaded from, rendering/fellow/debug/sdfgi_load_frame), the cells
and probes either changed since the base are compared on their own: one update from the same data on both. --box
x0,y0,z0,x1,y1,z1 keeps the cells and probes in a world box. A dump's distance field is 8-bit, or 16-bit with
rendering/fellow/sdfgi/precise (both read as distances in 8-bit steps).

Milestone 296 found with it why lavapipe's SDFGI was darker than the RTX's (decision 0440): the same cells, albedo,
lights and facing, but sunlit walls unlit on lavapipe (its 8-bit distance field filtered to 8 bits: a shadow ray's
first sample beside the wall rounded to "hit") and unlit cells' anisotropy 1 instead of 0 (0 / 0 stored in UNORM).

Needs numpy.
"""

import argparse
import json
import struct
import sys

import numpy as np

MAGIC = 0x4644534C
HISTORY_BITS = 10


def read_dump(path):
    with open(path, "rb") as f:
        raw = f.read()
    off = 0

    def u32():
        nonlocal off
        v = struct.unpack_from("<I", raw, off)[0]
        off += 4
        return v

    def i32():
        nonlocal off
        v = struct.unpack_from("<i", raw, off)[0]
        off += 4
        return v

    def f32():
        nonlocal off
        v = struct.unpack_from("<f", raw, off)[0]
        off += 4
        return v

    def u64():
        nonlocal off
        v = struct.unpack_from("<Q", raw, off)[0]
        off += 8
        return v

    def blob(tag):
        nonlocal off
        t = raw[off:off + 4].decode("ascii")
        size = struct.unpack_from("<I", raw, off + 4)[0]
        off += 8
        if t != tag:
            raise ValueError(f"{path}: block {t} where {tag} was expected")
        data = raw[off:off + size]
        off += size
        return data

    if u32() != MAGIC:
        raise ValueError(f"{path}: not an SDFGI dump")
    version = u32()
    if version not in (1, 2):
        raise ValueError(f"{path}: dump version {version}")
    h = {
        "render_pass": u32(),
        "frame": u64(),
        "cascade_size": u32(),
        "probe_axis": u32(),
        "history": u32(),
        "cascades": u32(),
        "oct": u32(),
        "sh": u32(),
        "bounce_feedback": f32(),
        "energy": f32(),
        "y_mult": f32(),
        "occlusion": u32(),
        "capacity": u32(),
    }
    n = h["cascade_size"]
    axis = h["probe_axis"]
    sh = h["sh"]
    hist = h["history"]
    cascades = []
    for _ in range(h["cascades"]):
        c = {"position": (i32(), i32(), i32()), "cell_size": f32()}
        if version >= 2:
            c["baked_exposure"] = f32()
            c["light_count"] = u32()
        sdf = blob("SDF_")
        if len(sdf) == 2 * n * n * n:  # rendering/fellow/sdfgi/precise (decision 0440): R16_UNORM
            c["sdf"] = np.frombuffer(sdf, np.uint16).reshape(n, n, n).astype(np.float32) * np.float32(255.0 / 65535.0)
        else:
            c["sdf"] = np.frombuffer(sdf, np.uint8).reshape(n, n, n).astype(np.float32)
        # c["sdf"]: the stored distance in 8-bit steps (a cell's distance + 1; 0 inside)
        c["light"] = np.frombuffer(blob("LITE"), np.uint32).reshape(n, n, n)
        c["aniso0"] = np.frombuffer(blob("ANI0"), np.uint8).reshape(n, n, n, 4)
        c["aniso1"] = np.frombuffer(blob("ANI1"), np.uint8).reshape(n, n, n, 2)
        c["dispatch"] = np.frombuffer(blob("DISP"), np.uint32)
        c["cells"] = np.frombuffer(blob("CELL"), np.uint32).reshape(-1, 4)
        c["history"] = np.frombuffer(blob("HIST"), np.int16).reshape(hist, axis * sh, axis * axis, 4)
        c["average"] = np.frombuffer(blob("AVRG"), np.int32).reshape(axis * sh, axis * axis, 4)
        if version >= 2:
            # SDFGIShader::Light: color[3], energy, direction[3], has_shadow, position[3], attenuation, type, cos_spot_angle,
            # inv_spot_attenuation, radius, area_width[4], area_height[4], area_projector_rect[4] (112 bytes)
            lb = blob("LGHT")
            f = np.frombuffer(lb, np.float32).reshape(-1, 28)
            u = np.frombuffer(lb, np.uint32).reshape(-1, 28)
            c["lights"] = [{"type": int(u[k, 12]), "color": [round(float(x), 4) for x in f[k, 0:3]], "energy": float(f[k, 3]),
                            "direction": [round(float(x), 4) for x in f[k, 4:7]], "shadow": int(u[k, 7]), "radius": float(f[k, 15])}
                           for k in range(f.shape[0])]
        cascades.append(c)
    w = axis * axis * (h["oct"] + 2)
    hh = axis * (h["oct"] + 2)
    probes = np.frombuffer(blob("PROB"), np.uint32).reshape(h["cascades"] * 2, hh, w)
    occl = np.frombuffer(blob("OCCL"), np.uint16)
    return h, cascades, probes, occl


def rgb9e5(v):
    v = v.astype(np.uint64)
    r = (v & 0x1FF).astype(np.float64)
    g = ((v >> 9) & 0x1FF).astype(np.float64)
    b = ((v >> 18) & 0x1FF).astype(np.float64)
    e = ((v >> 27) & 0x1F).astype(np.float64)
    m = np.exp2(e - 15.0 - 9.0)
    return np.stack([r * m, g * m, b * m], axis=-1)


def luma(rgb):
    return rgb @ np.array([0.2126, 0.7152, 0.0722])


def stops(b, a):
    a = float(a)
    b = float(b)
    if a <= 0.0 and b <= 0.0:
        return 0.0
    if a <= 0.0 or b <= 0.0:
        return float("inf") if b > a else float("-inf")
    return float(np.log2(b / a))


def per_value(a, b, floor):
    """bias (B's sum against A's, stops), the median and 90th percentile of |log2(B/A)| where either exceeds floor."""
    sel = (a > floor) | (b > floor)
    if not np.any(sel):
        return {"n": 0}
    la = np.log2(np.maximum(a[sel], floor))
    lb = np.log2(np.maximum(b[sel], floor))
    d = lb - la
    return {
        "n": int(sel.sum()),
        "bias": round(stops(b[sel].sum(), a[sel].sum()), 4),
        "median": round(float(np.median(d)), 4),
        "abs_p50": round(float(np.median(np.abs(d))), 4),
        "abs_p90": round(float(np.percentile(np.abs(d), 90)), 4),
        "share_over_0.1": round(float((np.abs(d) > 0.1).mean()), 4),
    }


def cell_keys(cells):
    pos = cells[:, 0]
    return (pos & 0x1FFFFF).astype(np.int64)  # x, y, z: 7 bits each


def cell_xyz(keys):
    return (keys & 0x7F, (keys >> 7) & 0x7F, (keys >> 14) & 0x7F)


def cell_world(c, h, x, y, z):
    """cells' centres in world space (SDFGI's y is the world's times y_mult)"""
    n = h["cascade_size"]
    cs = c["cell_size"]
    off = (np.array(c["position"], np.float64) - n // 2) * cs
    wx = off[0] + (x + 0.5) * cs
    wy = (off[1] + (y + 0.5) * cs) / h["y_mult"]
    wz = off[2] + (z + 0.5) * cs
    return wx, wy, wz


def in_box(box, wx, wy, wz):
    if box is None:
        return np.ones(np.shape(wx), bool)
    return (wx >= box[0]) & (wx <= box[3]) & (wy >= box[1]) & (wy <= box[4]) & (wz >= box[2]) & (wz <= box[5])


def probe_mask(c, h, box):
    """the probes (rows: y; columns: x + z * axis) whose positions lie in the box"""
    axis = h["probe_axis"]
    n = h["cascade_size"]
    spacing = n / (axis - 1) * c["cell_size"]
    off = (np.array(c["position"], np.float64) - n // 2) * c["cell_size"]
    py, col = np.meshgrid(np.arange(axis), np.arange(axis * axis), indexing="ij")
    px = col % axis
    pz = col // axis
    return in_box(box, off[0] + px * spacing, (off[1] + py * spacing) / h["y_mult"], off[2] + pz * spacing)


def compare(pa, pb, pbase=None, box=None):
    ha, ca, prob_a, occ_a = pa
    hb, cb, prob_b, occ_b = pb
    h = ha
    out = {"a": {k: v for k, v in ha.items()}, "b": {k: v for k, v in hb.items()}, "cascades": []}
    for k in ("cascade_size", "probe_axis", "history", "cascades", "oct", "sh"):
        if ha[k] != hb[k]:
            raise ValueError(f"the dumps differ in {k}: {ha[k]} / {hb[k]}")
    base = None
    if pbase is not None:
        base = pbase
    hist = ha["history"]
    newest_a = (ha["render_pass"] - 1) % hist
    newest_b = (hb["render_pass"] - 1) % hist
    axis = ha["probe_axis"]
    sh = ha["sh"]
    for i, (a, b) in enumerate(zip(ca, cb)):
        r = {"cascade": i, "cell_size": a["cell_size"], "position_a": a["position"], "position_b": b["position"]}
        for key in ("baked_exposure", "lights"):
            if key in a:
                r[key + "_a"] = a[key]
            if key in b:
                r[key + "_b"] = b[key]
        r["sdf_equal"] = round(float((np.abs(a["sdf"] - b["sdf"]) < 0.01).mean()), 5)
        r["sdf_mean_abs"] = round(float(np.abs(a["sdf"] - b["sdf"]).mean()), 5)
        ka = cell_keys(a["cells"])
        kb = cell_keys(b["cells"])
        common, ia, ib = np.intersect1d(ka, kb, return_indices=True)
        r["solid_a"] = int(len(ka))
        r["solid_b"] = int(len(kb))
        r["solid_common"] = int(len(common))
        if len(common):
            alb_a = a["cells"][ia, 1] & 0x7FFF
            alb_b = b["cells"][ib, 1] & 0x7FFF
            r["albedo_equal"] = round(float((alb_a == alb_b).mean()), 5)
            r["facing_equal"] = round(float(((a["cells"][ia, 1] >> 15) & 0x3F == (b["cells"][ib, 1] >> 15) & 0x3F).mean()), 5)
            r["static_light_equal"] = round(float(((a["cells"][ia, 2] & 0x3FFFFFFF) == (b["cells"][ib, 2] & 0x3FFFFFFF)).mean()), 5)
            x, y, z = cell_xyz(common)
            sel = in_box(box, *cell_world(a, ha, x, y, z))
            ia, ib, common = ia[sel], ib[sel], common[sel]
            x, y, z = x[sel], y[sel], z[sel]
            r["cells_in_box"] = int(sel.sum())
            la = luma(rgb9e5(a["light"][z, y, x]))
            lb = luma(rgb9e5(b["light"][z, y, x]))
            r["cell_light"] = per_value(la, lb, 1e-4)
            an_a = np.concatenate([a["aniso0"][z, y, x], a["aniso1"][z, y, x]], axis=1).astype(np.int32)
            an_b = np.concatenate([b["aniso0"][z, y, x], b["aniso1"][z, y, x]], axis=1).astype(np.int32)
            r["aniso_mean_abs"] = round(float(np.abs(an_a - an_b).mean() / 255.0), 5)
            if base is not None:
                cbase = base[1][i]
                xb = cbase["light"][z, y, x]
                changed_a = a["light"][z, y, x] != xb
                changed_b = b["light"][z, y, x] != xb
                r["cells_changed_a"] = int(changed_a.sum())
                r["cells_changed_b"] = int(changed_b.sum())
                both = changed_a | changed_b
                if np.any(both):
                    r["cell_light_step"] = per_value(la[both], lb[both], 1e-4)
                    lbase = luma(rgb9e5(xb[both]))
                    r["cell_light_step_a_vs_base"] = per_value(lbase, la[both], 1e-4)
                    r["cell_light_step_b_vs_base"] = per_value(lbase, lb[both], 1e-4)
        # the probes: the SH's first coefficient (rows: probe y * sh + coefficient; columns: probe x + z * axis)
        avg_a = a["average"].reshape(axis, sh, axis * axis, 4)[:, 0, :, :3].astype(np.float64) / hist / (1 << HISTORY_BITS)
        avg_b = b["average"].reshape(axis, sh, axis * axis, 4)[:, 0, :, :3].astype(np.float64) / hist / (1 << HISTORY_BITS)
        pm = probe_mask(a, ha, box)
        r["probes_in_box"] = int(pm.sum())
        avg_a, avg_b = avg_a[pm], avg_b[pm]
        r["probe_l0"] = per_value(luma(np.maximum(avg_a, 0)), luma(np.maximum(avg_b, 0)), 1e-4)
        new_a = a["history"][newest_a].reshape(axis, sh, axis * axis, 4)[:, 0, :, :3].astype(np.float64) / (1 << HISTORY_BITS)
        new_b = b["history"][newest_b].reshape(axis, sh, axis * axis, 4)[:, 0, :, :3].astype(np.float64) / (1 << HISTORY_BITS)
        new_a, new_b = new_a[pm], new_b[pm]
        r["probe_newest_l0"] = per_value(luma(np.maximum(new_a, 0)), luma(np.maximum(new_b, 0)), 1e-4)
        r["history_clamped_a"] = round(float((np.abs(a["history"].astype(np.int32)) >= 32767).mean()), 6)
        r["history_clamped_b"] = round(float((np.abs(b["history"].astype(np.int32)) >= 32767).mean()), 6)
        if base is not None:
            nb = base[1][i]["history"][newest_a].reshape(axis, sh, axis * axis, 4)[:, 0, :, :3].astype(np.float64) / (1 << HISTORY_BITS)
            nb = nb[pm]
            r["probe_newest_l0_a_vs_base_newest"] = per_value(luma(np.maximum(nb, 0)), luma(np.maximum(new_a, 0)), 1e-4)
        irr_a = luma(rgb9e5(prob_a[i]))
        irr_b = luma(rgb9e5(prob_b[i]))
        r["probe_irradiance"] = per_value(irr_a, irr_b, 1e-4)
        out["cascades"].append(r)
    out["occlusion_equal"] = round(float((occ_a == occ_b).mean()), 5) if occ_a.shape == occ_b.shape else None
    return out


def fmt(v):
    if not isinstance(v, dict) or v.get("n", 0) == 0:
        return "-"
    return f"{v['bias']:+.3f} (|d| p50 {v['abs_p50']:.3f}, p90 {v['abs_p90']:.3f}; n {v['n']})"


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("a")
    ap.add_argument("b")
    ap.add_argument("--base", help="the dump A and B were loaded from (one update from the same data)")
    ap.add_argument("--box", help="x0,y0,z0,x1,y1,z1: only the cells and probes in this world box (metres)")
    ap.add_argument("--json")
    args = ap.parse_args()
    pa = read_dump(args.a)
    pb = read_dump(args.b)
    pbase = read_dump(args.base) if args.base else None
    box = [float(v) for v in args.box.split(",")] if args.box else None
    out = compare(pa, pb, pbase, box)
    ha, hb = out["a"], out["b"]
    print(f"A: update {ha['render_pass']}, frame {ha['frame']}, feedback {ha['bounce_feedback']:.2f}, energy {ha['energy']:.2f}; "
          f"B: update {hb['render_pass']}, frame {hb['frame']}, feedback {hb['bounce_feedback']:.2f}, energy {hb['energy']:.2f}")
    print(f"occlusion equal: {out['occlusion_equal']}")
    for r in out["cascades"]:
        print(f"cascade {r['cascade']} (cell {r['cell_size']:.3g} m; A at {r['position_a']}, B at {r['position_b']})")
        if "baked_exposure_a" in r or "baked_exposure_b" in r:
            print(f"  baked exposure normalization A {r.get('baked_exposure_a')}, B {r.get('baked_exposure_b')}")
            for side in ("a", "b"):
                for lt in r.get("lights_" + side, []):
                    print(f"  {side.upper()}'s light: type {lt['type']} energy {lt['energy']:.6g} color {lt['color']} direction {lt['direction']} shadow {lt['shadow']}")
        print(f"  sdf equal {r['sdf_equal']:.4f} (mean |d| {r['sdf_mean_abs']:.4f}); solid cells A {r['solid_a']}, B {r['solid_b']}, common {r['solid_common']}"
              + (f"; in the box: {r.get('cells_in_box', 0)} cells, {r['probes_in_box']} probes" if box else ""))
        if "albedo_equal" in r:
            print(f"  albedo equal {r['albedo_equal']:.4f}, facing {r['facing_equal']:.4f}, static light {r['static_light_equal']:.4f}, aniso mean |d| {r['aniso_mean_abs']:.4f}")
            print(f"  cells' light, B against A: {fmt(r['cell_light'])}")
        if "cells_changed_a" in r:
            print(f"  cells changed since the base: A {r['cells_changed_a']}, B {r['cells_changed_b']}")
            print(f"    their light, B against A: {fmt(r.get('cell_light_step'))}")
            print(f"    A against the base: {fmt(r.get('cell_light_step_a_vs_base'))}; B against the base: {fmt(r.get('cell_light_step_b_vs_base'))}")
        print(f"  probes' newest rays (L0), B against A: {fmt(r['probe_newest_l0'])}")
        if "probe_newest_l0_a_vs_base_newest" in r:
            print(f"    A's newest against the base's newest: {fmt(r['probe_newest_l0_a_vs_base_newest'])}")
        print(f"  probes' averages (L0): {fmt(r['probe_l0'])}; history clamped A {r['history_clamped_a']}, B {r['history_clamped_b']}")
        print(f"  probes' irradiance (octahedral): {fmt(r['probe_irradiance'])}")
    if args.json:
        with open(args.json, "w") as f:
            json.dump(out, f, indent=1, default=lambda o: list(o) if isinstance(o, tuple) else str(o))


if __name__ == "__main__":
    sys.exit(main())
