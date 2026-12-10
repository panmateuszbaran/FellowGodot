#!/usr/bin/env python3
"""What FellowEngine's effects cost on the Mobile renderer (milestone 380): the regression project's scenes run on a
GPU with the effects on and off, on Mobile and on Forward+, through tools/fellow_agent's `run` (the viewport's
measured GPU time, the frame times, and with --passes the GPU's time by render pass).

Milestones 375-379 drew the gas, the rainbow, the sky atmosphere, the clouds and the post effects on Mobile; most of
them take it out of its merged subpasses. Their price on a tiler needs a phone; on a desktop GPU this measures the
passes themselves.

    python benchmarks/tools/mobile_cost/mobile_cost.py --godot <build> --out <dir> [--size 1920x1080]
        [--seconds 8] [--rounds 2] [--passes] [--only sky_mobile_plain,...]

The variants run in one order in odd rounds and the reverse in even ones (thermal drift cancels). Writes
<out>/results.json and <out>/results.md.
"""

import argparse
import json
import os
import statistics
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
sys.path.insert(0, os.path.join(ROOT, "tools", "fellow_regression"))
import regression as R  # noqa: E402

AGENT = os.path.join(ROOT, "tools", "fellow_agent", "fellow_agent.py")

SKY = {
    "rendering/fellow/post/atmosphere/enabled": True,
    "rendering/fellow/post/clouds/enabled": True,
}
POST = dict(SKY)
POST.update({
    "rendering/fellow/post/bloom/enabled": True,
    "rendering/fellow/post/light_shafts/intensity": 0.5,
    "rendering/fellow/post/lens/vignette": 0.3,
    "rendering/fellow/post/local_exposure/enabled": True,
})

# name: (scene, renderer, settings)
VARIANTS = {
    "sky_mobile_plain": ("sky", "mobile", {}),
    "sky_mobile_vignette": ("sky", "mobile", {"rendering/fellow/post/lens/vignette": 0.3}),
    "sky_mobile_bloom": ("sky", "mobile", {"rendering/fellow/post/bloom/enabled": True}),
    "sky_mobile_sky": ("sky", "mobile", SKY),
    "sky_mobile_post": ("sky", "mobile", POST),
    "sky_forward_plain": ("sky", "forward_plus", {}),
    "sky_forward_post": ("sky", "forward_plus", POST),
    "fire_mobile_off": ("fire", "mobile", {"rendering/fellow/fluid/enabled": False}),
    "fire_mobile_on": ("fire", "mobile", {}),
    "fire_forward_off": ("fire", "forward_plus", {"rendering/fellow/fluid/enabled": False}),
    "fire_forward_on": ("fire", "forward_plus", {}),
}


def run_variant(godot, project, scene, renderer, out, size, seconds, passes, timeout):
    cmd = [sys.executable, AGENT, "run", "--project", project, "--godot", godot, "--scene", f"res://scenes/{scene}.tscn",
           "--renderer", renderer, "--size", size, "--seconds", str(seconds), "--warmup", "120", "--no-picture",
           "--out", out, "--quiet", "--timeout", str(timeout)]
    if passes:
        cmd.append("--passes")
    subprocess.run(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=timeout + 60)
    try:
        with open(os.path.join(out, "report.json"), encoding="utf-8") as f:
            return json.load(f)
    except (OSError, ValueError):
        return {"error": "no report"}


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--godot", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--size", default="1920x1080")
    ap.add_argument("--seconds", type=float, default=8.0)
    ap.add_argument("--rounds", type=int, default=2)
    ap.add_argument("--passes", action="store_true", help="also one run per variant with the GPU's time by pass")
    ap.add_argument("--only", default="")
    ap.add_argument("--timeout", type=float, default=300.0)
    a = ap.parse_args()

    godot = os.path.abspath(a.godot)
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
    names = [n for n in VARIANTS if not a.only or n in a.only.split(",")]
    projects = {}
    for n in names:
        scene, renderer, settings = VARIANTS[n]
        s = dict(settings)
        s["rendering/renderer/rendering_method"] = renderer
        projects[n] = R.project_copy("cost_" + n, s, out)

    runs = {n: [] for n in names}
    t0 = time.time()
    for rnd in range(a.rounds):
        order = names if rnd % 2 == 0 else list(reversed(names))
        for n in order:
            scene, renderer, _ = VARIANTS[n]
            rep = run_variant(godot, projects[n], scene, renderer, os.path.join(out, n, f"r{rnd}"), a.size, a.seconds, False,
                              a.timeout)
            runs[n].append({"gpu_ms_mean": rep.get("gpu_ms_mean"), "frame_ms": rep.get("frame_ms"), "error": rep.get("error")})
            print(f"[mobile_cost] round {rnd} {n}: gpu {rep.get('gpu_ms_mean')} ms, frame p50 {rep.get('frame_ms', {}).get('p50')} ms",
                  flush=True)
    passes = {}
    if a.passes:
        for n in names:
            scene, renderer, _ = VARIANTS[n]
            rep = run_variant(godot, projects[n], scene, renderer, os.path.join(out, n, "passes"), a.size, a.seconds, True,
                              a.timeout)
            passes[n] = rep.get("gpu_passes", [])

    rows = []
    for n in names:
        g = [r["gpu_ms_mean"] for r in runs[n] if isinstance(r.get("gpu_ms_mean"), (int, float))]
        f = [r["frame_ms"]["p50"] for r in runs[n] if r.get("frame_ms")]
        rows.append({"variant": n, "scene": VARIANTS[n][0], "renderer": VARIANTS[n][1], "gpu_ms": g, "frame_p50_ms": f,
                     "gpu_ms_median": round(statistics.median(g), 3) if g else None,
                     "frame_p50_median": round(statistics.median(f), 3) if f else None,
                     "passes": passes.get(n, [])[:12]})
    result = {"godot": godot, "size": a.size, "seconds": a.seconds, "rounds": a.rounds, "minutes": round((time.time() - t0) / 60, 1),
              "variants": rows}
    with open(os.path.join(out, "results.json"), "w", encoding="utf-8") as f:
        json.dump(result, f, indent=1)
    with open(os.path.join(out, "results.md"), "w", encoding="utf-8") as f:
        f.write(f"| variant | GPU ms (median of {a.rounds}) | frame p50 ms | runs (GPU ms) |\n|---|---|---|---|\n")
        for r in rows:
            f.write(f"| {r['variant']} | {r['gpu_ms_median']} | {r['frame_p50_median']} | {', '.join(str(x) for x in r['gpu_ms'])} |\n")
    print(json.dumps({"ok": all(r["gpu_ms"] for r in rows), "out": out, "minutes": result["minutes"]}))


if __name__ == "__main__":
    main()
