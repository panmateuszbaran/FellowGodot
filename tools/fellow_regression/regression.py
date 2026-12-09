#!/usr/bin/env python3
"""FellowEngine's image regression suite (milestone 54).

Renders the scenes of tools/fellow_regression/project — FellowEngine's features, one group of settings at a time
(suite.json) — from their cameras with tools/fellow_agent (fixed frame rate, fixed random seed), and checks:

* each picture against its golden image (goldens/<group>/<scene>.png);
* no engine error while it rendered;
* with --template: the release template's picture against the editor build's (debug builds check what release builds
  do not: milestone 51 found positional lights missing in every debug build this way, too late);
* groups with "same_as": their pictures against another group's (FellowEngine off against on: the exact options must
  leave the frame stock's).

On lavapipe (Mesa's CPU Vulkan driver) the pictures are the same every run of one build, so a difference is a change.
Another Mesa or LLVM version renders slightly differently: compare with --tolerance there, or bless goldens of its own.

    python tools/fellow_regression/regression.py run --godot bin/godot.linuxbsd.editor.x86_64 \\
        [--template bin/godot.linuxbsd.template_release.x86_64] [--only group/scene,...] [--out DIR]
    python tools/fellow_regression/regression.py bless --godot bin/godot.linuxbsd.editor.x86_64 [--only ...]
    python tools/fellow_regression/regression.py bless|run --godot ... --goldens DIR     # another GPU: its own goldens
        [--wait-pipelines]   # draws wait for their pipelines: pictures independent of how fast the GPU compiles
        [--sync-log]         # the Vulkan driver's record of its queue operations on: what it finds wrong is an error
    python tools/fellow_regression/regression.py far --godot <build> [--offset 100000,0,100000] [--only ...]
        [--importer <an editor build, when --godot is a release template>]

far (milestone 103): each scene rendered where it is and again moved far from the origin (the scene instanced under a
node at --offset, its camera with it), the two pictures compared — what single precision loses far out, and what a
double-precision build (precision=double) keeps. No goldens; with --tolerance a far picture outside it fails.

    python tools/fellow_regression/regression.py renderers --godot <build> [--renderers mobile,gl_compatibility]
        [--only scene,...] [--half-precision]

renderers (milestone 369): the base group's scenes on the other renderers — each rendered with its renderer chosen in
the project's settings, its engine errors checked (those suite.json's "renderer_known_errors" lists for the scene: the
renderer's own limits, reported only), and renderers_sheet.png: Forward+'s golden beside each renderer's picture,
scene by scene. No goldens: the renderers draw differently. Mobile in full precision unless --half-precision
(rendering/fellow/debug/mobile_full_precision: lavapipe's half precision loses the sun in some materials, decision 0524).

Prints one JSON report (also report.json in --out) and exits 0 (every check passed), 1 (a check failed) or 2 (it
could not run). On Linux without a display, run it under xvfb-run.
"""

import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
AGENT = os.path.join(HERE, "..", "fellow_agent", "fellow_agent.py")
GOLDENS = os.path.join(HERE, "goldens")


def load_png(path):
    """(width, height, bytes of RGB) — through Pillow when there is one, else the standard library's zlib."""
    try:
        from PIL import Image  # noqa: PLC0415

        im = Image.open(path).convert("RGB")
        return im.width, im.height, im.tobytes()
    except ImportError:
        pass
    import struct  # noqa: PLC0415
    import zlib  # noqa: PLC0415

    with open(path, "rb") as f:
        data = f.read()
    pos, chunks, w, h, ct = 8, b"", 0, 0, 0
    while pos < len(data):
        n = struct.unpack(">I", data[pos:pos + 4])[0]
        kind = data[pos + 4:pos + 8]
        body = data[pos + 8:pos + 8 + n]
        if kind == b"IHDR":
            w, h, _, ct = struct.unpack(">IIBB", body[:10])
        elif kind == b"IDAT":
            chunks += body
        pos += 12 + n
    bpp = {2: 3, 6: 4}[ct]
    raw = zlib.decompress(chunks)
    out = bytearray()
    prev = bytearray(w * bpp)
    i = 0
    for _ in range(h):
        ft = raw[i]
        line = bytearray(raw[i + 1:i + 1 + w * bpp])
        i += 1 + w * bpp
        for x in range(len(line)):
            a = line[x - bpp] if x >= bpp else 0
            b = prev[x]
            c = prev[x - bpp] if x >= bpp else 0
            if ft == 1:
                line[x] = (line[x] + a) & 255
            elif ft == 2:
                line[x] = (line[x] + b) & 255
            elif ft == 3:
                line[x] = (line[x] + (a + b) // 2) & 255
            elif ft == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                line[x] = (line[x] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        prev = line
        for x in range(w):
            out += line[x * bpp:x * bpp + 3]
    return w, h, bytes(out)


def compare(a_path, b_path, threshold=8):
    """Largest difference of a channel, the share of pixels differing at all and by more than threshold levels."""
    wa, ha, a = load_png(a_path)
    wb, hb, b = load_png(b_path)
    if (wa, ha) != (wb, hb):
        return {"size_mismatch": [wa, ha, wb, hb], "identical": False, "max_diff": 255, "share_over": 1.0}
    try:
        import numpy as np  # noqa: PLC0415

        d = np.abs(np.frombuffer(a, np.uint8).astype(np.int16) - np.frombuffer(b, np.uint8).astype(np.int16)).reshape(-1, 3).max(axis=1)
        max_diff = int(d.max())
        share_any = float((d > 0).mean())
        share_over = float((d > threshold).mean())
    except ImportError:
        n = wa * ha
        max_diff = 0
        any_n = over_n = 0
        for i in range(n):
            m = max(abs(a[3 * i] - b[3 * i]), abs(a[3 * i + 1] - b[3 * i + 1]), abs(a[3 * i + 2] - b[3 * i + 2]))
            if m:
                any_n += 1
                max_diff = max(max_diff, m)
                if m > threshold:
                    over_n += 1
        share_any, share_over = any_n / n, over_n / n
    return {"identical": max_diff == 0, "max_diff": max_diff, "share_differing": round(share_any, 6),
            "share_over": round(share_over, 6)}


def within(cmp, tol):
    # share_over 0 means not used: the default tolerance (0, 0) passes only identical pictures.
    return bool(cmp.get("identical") or cmp.get("max_diff", 255) <= tol["max_diff"]
                or (tol["share_over"] > 0 and cmp.get("share_over", 1.0) <= tol["share_over"]))


def capture(godot, project, scene, suite, out_dir, timeout):
    """One scene's picture through fellow_agent; (png path or None, the agent's report)."""
    cmd = [sys.executable, AGENT, "capture", "--godot", godot, "--project", project, "--scene", scene,
           "--views", "camera", "--size", suite["size"], "--frames", str(suite["frames"]), "--fps", str(suite["fps"]),
           "--preview-lighting", "off", "--out", out_dir, "--quiet", "--timeout", str(timeout)]
    try:
        subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=timeout + 60)
    except subprocess.TimeoutExpired:
        return None, {"error": "timeout"}
    report_path = os.path.join(out_dir, "report.json")
    if not os.path.exists(report_path):
        return None, {"error": "no report"}
    with open(report_path, encoding="utf-8") as f:
        report = json.load(f)
    png = os.path.join(out_dir, "view_camera.png")
    return (png if os.path.exists(png) else None), report


def errors_of(report):
    errs = []
    for e in report.get("errors", []) or []:
        if isinstance(e, dict) and e.get("type") == "warning":
            continue
        errs.append(e if isinstance(e, str) else f"{e.get('type', '')} {e.get('message', '')} ({e.get('function', '')})")
    for e in report.get("log_lines", []) or []:
        line = e.get("line", "") if isinstance(e, dict) else str(e)
        if line.startswith("ERROR") or line.startswith("SCRIPT ERROR"):
            errs.append(line)
    # Environmental: the audio driver under xvfb.
    return [e for e in errs if "ERR_CANT_OPEN" not in e and "ALSA" not in e]


def group_settings(spec, args):
    settings = dict(spec.get("settings", {}))
    if getattr(args, "wait_pipelines", False):
        settings["rendering/fellow/debug/wait_pipelines"] = True
    if getattr(args, "sync_log", False):
        settings["rendering/fellow/debug/sync_log"] = True
    return settings


def project_copy(group, settings, root, editor=None):
    dst = os.path.join(root, "project_" + group)
    if not os.path.exists(dst):
        shutil.copytree(os.path.join(HERE, "project"), dst, ignore=shutil.ignore_patterns(".godot"))
        if settings:
            lines = {}
            for key, value in settings.items():
                section, name = key.split("/", 1)
                lines.setdefault(section, []).append(f"{name}={json.dumps(value) if isinstance(value, str) else str(value).lower() if isinstance(value, bool) else value}")
            with open(os.path.join(dst, "override.cfg"), "w", encoding="utf-8") as f:
                for section, entries in lines.items():
                    f.write(f"[{section}]\n\n" + "\n".join(entries) + "\n\n")
        if editor:
            # Imported as a game's project is before it runs on a template (the global script class cache: without it
            # a release template prints "Could not load global script cache").
            subprocess.run([editor, "--headless", "--path", dst, "--import"], stdout=subprocess.DEVNULL,
                           stderr=subprocess.DEVNULL, timeout=600)
    return dst


FAR_SCENE = """[gd_scene load_steps=2 format=3]

[ext_resource type="PackedScene" path="res://scenes/{scene}.tscn" id="1"]

[node name="Far" type="Node3D"]
transform = Transform3D(1, 0, 0, 0, 1, 0, 0, 0, 1, {x}, {y}, {z})

[node name="{root}" parent="." instance=ExtResource("1")]
"""


def far(args) -> int:
    """Each scene where it is and moved to --offset, by one build; the far picture against the near one."""
    with open(os.path.join(HERE, "suite.json"), encoding="utf-8") as f:
        suite = json.load(f)
    x, y, z = (float(v) for v in args.offset.split(","))
    out = os.path.abspath(args.out) if args.out else tempfile.mkdtemp(prefix="fellow_far_")
    os.makedirs(out, exist_ok=True)
    only = [o for o in args.only.split(",") if o]
    godot = os.path.abspath(args.godot)
    tol = None
    if args.tolerance:
        a, b = args.tolerance.split(",")
        tol = {"max_diff": int(a), "share_over": float(b)}
    results, failures = [], []
    t0 = time.time()
    done = set()
    for group, spec in suite["groups"].items():
        if spec.get("same_as"):
            continue  # the same scenes as another group
        scenes = [s for s in spec["scenes"] if not only or group in only or f"{group}/{s}" in only]
        if not scenes:
            continue
        project = project_copy(group, group_settings(spec, args), out, os.path.abspath(args.importer) if args.importer else None)
        for scene in scenes:
            if scene in done and group == "base":
                continue
            src = os.path.join(project, "scenes", f"{scene}.tscn")
            root = "Root"
            with open(src, encoding="utf-8") as f:
                for line in f:
                    if line.startswith("[node name="):
                        root = line.split('"')[1]
                        break
            with open(os.path.join(project, "scenes", f"{scene}__far.tscn"), "w", encoding="utf-8") as f:
                f.write(FAR_SCENE.format(scene=scene, root=root, x=repr(x), y=repr(y), z=repr(z)))
            r = {"group": group, "scene": scene}
            pngs = {}
            for where, path in (("near", f"res://scenes/{scene}.tscn"), ("far", f"res://scenes/{scene}__far.tscn")):
                d = os.path.join(out, group, scene, where)
                os.makedirs(d, exist_ok=True)
                t = time.time()
                png, report = capture(godot, project, path, suite, d, args.timeout)
                r[where] = {"seconds": round(time.time() - t, 1), "picture": png, "errors": errors_of(report)}
                if png is None:
                    failures.append(f"{group}/{scene} ({where}): no picture ({report.get('error', 'see ' + d)})")
                elif r[where]["errors"]:
                    failures.append(f"{group}/{scene} ({where}): {len(r[where]['errors'])} errors, the first: {r[where]['errors'][0]}")
                pngs[where] = png
            if pngs.get("near") and pngs.get("far"):
                r["far_vs_near"] = compare(pngs["far"], pngs["near"])
                if tol and not within(r["far_vs_near"], tol):
                    failures.append(f"{group}/{scene}: far from the near picture (max {r['far_vs_near']['max_diff']}, {r['far_vs_near']['share_over'] * 100:.3f} % of pixels over 8 levels)")
            results.append(r)
            done.add(scene)
    summary = {"ok": not failures, "command": "far", "offset": [x, y, z], "out": out, "seconds": round(time.time() - t0, 1),
               "scenes": len(results), "failures": failures, "results": results, "tolerance": tol}
    with open(os.path.join(out, "report.json"), "w", encoding="utf-8") as f:
        json.dump(summary, f, indent=1)
    print(json.dumps(summary, indent=1))
    return 0 if not failures else 1


def save_png(path, w, h, rgb):
    """An RGB PNG (filter 0) with the standard library."""
    import struct  # noqa: PLC0415
    import zlib  # noqa: PLC0415

    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body) & 0xFFFFFFFF)

    raw = b"".join(b"\x00" + bytes(rgb[y * w * 3:(y + 1) * w * 3]) for y in range(h))
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw, 6)) + chunk(b"IEND", b""))


def contact_sheet(path, rows, labels, tw=256, th=144):
    """rows: lists of PNG paths (None: an empty cell), each picture scaled to tw x th (nearest); a row's label above it
    with Pillow, when there is one."""
    cols = max(len(r) for r in rows)
    lh = 14
    w, h = cols * tw, len(rows) * (th + lh)
    sheet = bytearray(b"\xff" * (w * h * 3))
    for ri, row in enumerate(rows):
        for ci, p in enumerate(row):
            if not p or not os.path.exists(p):
                continue
            pw, ph, px = load_png(p)
            for y in range(th):
                sy = y * ph // th
                dst = ((ri * (th + lh) + lh + y) * w + ci * tw) * 3
                for x in range(tw):
                    src = (sy * pw + x * pw // tw) * 3
                    sheet[dst + x * 3:dst + x * 3 + 3] = px[src:src + 3]
    try:
        from PIL import Image, ImageDraw  # noqa: PLC0415

        im = Image.frombytes("RGB", (w, h), bytes(sheet))
        d = ImageDraw.Draw(im)
        for ri, label in enumerate(labels):
            d.text((4, ri * (th + lh) + 1), label, fill=(0, 0, 0))
        im.save(path)
    except ImportError:
        save_png(path, w, h, sheet)


def renderers(args) -> int:
    """The base group's scenes on other renderers: engine errors, and a sheet beside Forward+'s goldens."""
    with open(os.path.join(HERE, "suite.json"), encoding="utf-8") as f:
        suite = json.load(f)
    out = os.path.abspath(args.out) if args.out else tempfile.mkdtemp(prefix="fellow_renderers_")
    os.makedirs(out, exist_ok=True)
    only = [o for o in args.only.split(",") if o]
    scenes = [s for s in suite["groups"]["base"]["scenes"] if not only or s in only]
    known = suite.get("renderer_known_errors", {})
    godot = os.path.abspath(args.godot)
    names = [r for r in args.renderers.split(",") if r]
    results, failures = [], []
    t0 = time.time()
    pictures = {}
    for renderer in names:
        settings = {"rendering/renderer/rendering_method": renderer}
        if renderer == "mobile" and not args.half_precision:
            settings["rendering/fellow/debug/mobile_full_precision"] = True
        project = project_copy("renderer_" + renderer, settings, out)
        for scene in scenes:
            d = os.path.join(out, renderer, scene)
            os.makedirs(d, exist_ok=True)
            t = time.time()
            png, report = capture(godot, project, f"res://scenes/{scene}.tscn", suite, d, args.timeout)
            errors = errors_of(report)
            expected = known.get(renderer, {}).get(scene, "")
            unknown = [e for e in errors if not expected or expected not in e]
            r = {"renderer": renderer, "scene": scene, "seconds": round(time.time() - t, 1), "picture": png,
                 "errors": unknown, "known_errors": len(errors) - len(unknown)}
            if png is None:
                failures.append(f"{renderer}/{scene}: no picture ({report.get('error', 'see ' + d)})")
            elif unknown:
                failures.append(f"{renderer}/{scene}: {len(unknown)} errors, the first: {unknown[0]}")
            pictures[(renderer, scene)] = png
            results.append(r)
    sheet = os.path.join(out, "renderers_sheet.png")
    contact_sheet(sheet, [[os.path.join(GOLDENS, "base", f"{s}.png")] + [pictures.get((r, s)) for r in names] for s in scenes],
                  [f"{s}: forward_plus (golden) | " + " | ".join(names) for s in scenes])
    summary = {"ok": not failures, "command": "renderers", "renderers": names, "out": out, "sheet": sheet,
               "seconds": round(time.time() - t0, 1), "scenes": len(results), "failures": failures, "results": results}
    with open(os.path.join(out, "report.json"), "w", encoding="utf-8") as f:
        json.dump(summary, f, indent=1)
    print(json.dumps(summary, indent=1))
    return 0 if not failures else 1


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("command", choices=["run", "bless", "far", "renderers"])
    ap.add_argument("--godot", required=True, help="an editor build (debug checks on): the goldens' build")
    ap.add_argument("--template", default="", help="a release template (disable_path_overrides=no) to check against the editor build")
    ap.add_argument("--only", default="", help="group/scene or group entries, comma-separated")
    ap.add_argument("--out", default="", help="a directory for the pictures and report.json (default: a new temporary one)")
    ap.add_argument("--timeout", type=float, default=240.0, help="seconds per capture")
    ap.add_argument("--tolerance", default="", help="max_diff,share_over: a picture passes within either (default: suite.json's)")
    ap.add_argument("--goldens", default="", help="a directory of goldens instead of the repository's (another GPU or driver: bless into it, then run against it)")
    ap.add_argument("--offset", default="100000,0,100000", help="far: where the scenes are moved (metres)")
    ap.add_argument("--importer", default="", help="far: an editor build to import the project with first (when --godot is a release template)")
    ap.add_argument("--renderers", default="mobile,gl_compatibility", help="renderers: the renderers to draw the base scenes with")
    ap.add_argument("--half-precision", action="store_true", help="renderers: Mobile's half-precision shaders, as a device that has them picks (lavapipe: decision 0524)")
    ap.add_argument("--sync-log", action="store_true", help="every group with rendering/fellow/debug/sync_log (milestone 146, decision 0270): the Vulkan driver checks each semaphore wait against the signals before it and each fence wait against the submissions; what it finds is printed as an error, so a scene fails on it (the pictures are the same)")
    ap.add_argument("--wait-pipelines", action="store_true", help="every group with rendering/fellow/debug/wait_pipelines: draws wait for their pipelines instead of the ubershader (milestone 136: on a GPU that compiles slowly the pictures otherwise depend on the compile threads' timing)")
    args = ap.parse_args()
    if args.command == "far":
        return far(args)
    if args.command == "renderers":
        return renderers(args)

    with open(os.path.join(HERE, "suite.json"), encoding="utf-8") as f:
        suite = json.load(f)
    tol = dict(suite["tolerance"])
    if args.tolerance:
        a, b = args.tolerance.split(",")
        tol = {"max_diff": int(a), "share_over": float(b)}
    if not os.path.exists(args.godot):
        print(json.dumps({"ok": False, "error": f"no binary {args.godot}"}))
        return 2
    goldens = os.path.abspath(args.goldens) if args.goldens else GOLDENS
    out = os.path.abspath(args.out) if args.out else tempfile.mkdtemp(prefix="fellow_regression_")
    os.makedirs(out, exist_ok=True)
    only = [o for o in args.only.split(",") if o]

    def tol_for(scene):
        # A scene's own tolerance (suite.json "scene_tolerance"): the larger of it and the run's, field by field.
        own = suite.get("scene_tolerance", {}).get(scene, {})
        return {k: max(tol[k], own.get(k, tol[k])) for k in tol}

    def wanted(group, scene):
        return not only or group in only or f"{group}/{scene}" in only

    builds = [("debug", os.path.abspath(args.godot))]
    if args.template and args.command == "run":
        builds.append(("release", os.path.abspath(args.template)))
    results, failures = [], []
    t0 = time.time()
    pictures = {}
    for group, spec in suite["groups"].items():
        scenes = [s for s in spec["scenes"] if wanted(group, s)]
        if not scenes:
            continue
        project = project_copy(group, group_settings(spec, args), out, builds[0][1] if len(builds) > 1 else None)
        for scene in scenes:
            r = {"group": group, "scene": scene}
            for build, binary in builds:
                d = os.path.join(out, group, scene, build)
                os.makedirs(d, exist_ok=True)
                t = time.time()
                png, report = capture(binary, project, f"res://scenes/{scene}.tscn", suite, d, args.timeout)
                r[build] = {"seconds": round(time.time() - t, 1), "picture": png, "errors": errors_of(report)}
                if report.get("error"):
                    r[build]["error"] = report["error"]
                if png is None:
                    failures.append(f"{group}/{scene} ({build}): no picture ({report.get('error', 'see ' + d)})")
                    continue
                pictures[(group, scene, build)] = png
                if r[build]["errors"]:
                    failures.append(f"{group}/{scene} ({build}): {len(r[build]['errors'])} errors, the first: {r[build]['errors'][0]}")
            png = pictures.get((group, scene, "debug"))
            golden = os.path.join(goldens, group, f"{scene}.png")
            if args.command == "bless":
                if png:
                    os.makedirs(os.path.dirname(golden), exist_ok=True)
                    shutil.copyfile(png, golden)
                    r["blessed"] = golden
            elif png:
                if os.path.exists(golden):
                    r["golden"] = compare(png, golden)
                    if not within(r["golden"], tol_for(scene)):
                        failures.append(f"{group}/{scene}: differs from its golden (max {r['golden']['max_diff']}, {r['golden']['share_over'] * 100:.3f} % of pixels over 8 levels)")
                else:
                    r["golden"] = {"missing": True}
                    failures.append(f"{group}/{scene}: no golden (bless it)")
                rel = pictures.get((group, scene, "release"))
                if rel:
                    r["release_vs_debug"] = compare(rel, png)
                    if not within(r["release_vs_debug"], tol_for(scene)):
                        failures.append(f"{group}/{scene}: the release template's picture differs from the editor build's (max {r['release_vs_debug']['max_diff']})")
            results.append(r)
    # Groups that must render like another (FellowEngine off against on).
    for group, spec in suite["groups"].items():
        other = spec.get("same_as")
        if not other:
            continue
        for scene in spec["scenes"]:
            a = pictures.get((group, scene, "debug"))
            b = pictures.get((other, scene, "debug"))
            if a and b:
                c = compare(a, b)
                for r in results:
                    if r["group"] == group and r["scene"] == scene:
                        r[f"vs_{other}"] = c
                if not c["identical"] and spec.get("same_exactly", True):
                    failures.append(f"{group}/{scene}: differs from {other}/{scene} (max {c['max_diff']}, {c['share_differing'] * 100:.3f} % of pixels)")
    summary = {"ok": not failures, "command": args.command, "out": out, "goldens": goldens, "seconds": round(time.time() - t0, 1),
               "scenes": len(results), "failures": failures, "results": results, "tolerance": tol}
    with open(os.path.join(out, "report.json"), "w", encoding="utf-8") as f:
        json.dump(summary, f, indent=1)
    print(json.dumps(summary, indent=1))
    return 0 if not failures else 1


if __name__ == "__main__":
    sys.exit(main())
