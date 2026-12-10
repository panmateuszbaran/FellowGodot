#!/usr/bin/env python3
"""The agent toolkit's self-test (milestone 51): every command of fellow_agent.py on test_project/, with what each
must report. Prints one line per check and a JSON summary; exits 1 if any failed.

  python tools/fellow_agent/selftest.py --godot <an editor build> --out <new directory> [--size 640x360]
"""

import argparse
import json
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TOOL = os.path.join(HERE, "fellow_agent.py")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--godot", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--size", default="640x360")
    ap.add_argument("--no-import", action="store_true", help="the project is already imported (or the build cannot)")
    a = ap.parse_args()
    out = os.path.abspath(a.out)
    project = os.path.join(out, "test_project")
    if os.path.exists(project):
        print(f"{project} exists: give a new --out", file=sys.stderr)
        return 2
    shutil.copytree(os.path.join(HERE, "test_project"), project)
    results = []

    def tool(name, *args):
        cmd = [sys.executable, TOOL, name] + list(args)
        if name not in ("compare", "api", "init"):
            cmd += ["--godot", a.godot]
        p = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        text = p.stdout.decode("utf-8", errors="replace")
        try:
            data = json.loads(text)
        except ValueError:
            data = {"text": text}
        return p.returncode, data

    def expect(what, ok, detail=""):
        results.append({"check": what, "ok": bool(ok), "detail": detail})
        print(("PASS " if ok else "FAIL ") + what + (f"  ({detail})" if detail else ""), flush=True)

    def report(d):
        path = d.get("report")
        if path and os.path.exists(path):
            with open(path, encoding="utf-8") as f:
                return json.load(f)
        return d

    if not a.no_import:
        rc, d = tool("import", "--project", project)
        expect("import", rc in (0, 1) and d.get("imported_files", 0) >= 0, f"rc {rc}, {d.get('imported_files')} files")

    # check: the good scenes and scripts pass, each planted fault is reported where it is.
    rc, d = tool("check", "--project", project, "--out", os.path.join(out, "check"))
    r = report(d)
    by_path = {x["path"]: x for x in r.get("scenes", []) + r.get("scripts", [])}
    expect("check: exits 1 (faults planted)", rc == 1, f"rc {rc}")
    for good in ("res://scenes/fellow_3d.tscn", "res://scenes/with_camera.tscn", "res://scenes/ui.tscn", "res://scenes/spinning.tscn", "res://scenes/lights.tscn", "res://scripts/spinner.gd", "res://scenes/counter.tscn"):
        expect(f"check: {good} ok", by_path.get(good, {}).get("ok"), json.dumps(by_path.get(good, {}).get("errors", []))[:200])
    parse = by_path.get("res://scripts/does_not_parse.gd", {})
    expect("check: the parse error found", parse and not parse.get("ok") and any("does_not_parse.gd" in (e.get("file", "") + e.get("message", "")) for e in parse.get("errors", [])),
           json.dumps(parse.get("errors", []))[:300])
    rt = by_path.get("res://scenes/runtime_error.tscn", {})
    rt_loc = [e.get("script_location", "") for e in rt.get("errors", [])]
    expect("check: the runtime error found, with its line", rt and not rt.get("ok") and any(l.endswith("fails_at_ready.gd:7") for l in rt_loc), str(rt_loc))
    md = by_path.get("res://scenes/missing_dependency.tscn", {})
    expect("check: the missing dependency found", md and not md.get("ok") and "res://scenes/gone.tscn" in md.get("missing_dependencies", []), str(md.get("missing_dependencies")))
    # Configuration warnings (milestone 52): an emitter beside its volume, not in it — reported, not a failure.
    me = by_path.get("res://scenes/misplaced_emitter.tscn", {})
    me_w = me.get("configuration_warnings", [])
    expect("check: the misplaced emitter's warning, on its node", me.get("ok") and any(w.get("node") == "Emitter" and "FellowGasVolume3D" in w.get("warning", "") for w in me_w), json.dumps(me_w)[:300])
    expect("check: the volume nothing fills warned too", any(w.get("node") == "Volume" for w in me_w), json.dumps(me_w)[:300])

    # capture: framed views of a scene without a camera or light.
    rc, d = tool("capture", "--project", project, "--scene", "res://scenes/fellow_3d.tscn", "--views", "iso,top,front", "--size", a.size, "--out", os.path.join(out, "views"))
    r = report(d)
    views = r.get("views", [])
    expect("capture views: exit 0", rc == 0, f"rc {rc} {r.get('error', '')}")
    expect("capture views: three pictures and a sheet", len(views) == 3 and all(v.get("image") and os.path.exists(v["image"]) for v in views) and os.path.exists(r.get("sheet", "")))
    expect("capture views: none blank", views and all(not v.get("stats", {}).get("blank", True) for v in views), str([v.get("stats", {}).get("luma_spread") for v in views]))
    expect("capture views: the scene seen in every view (coverage over 5 %)", views and all(v.get("scene_coverage", 0) > 0.05 for v in views), str([v.get("scene_coverage") for v in views]))
    expect("capture views: preview lighting added", r.get("preview_lighting_added") == ["sun", "environment"], str(r.get("preview_lighting_added")))
    # capture: the scene's camera, twice — the same picture.
    shots = []
    for i in range(2):
        rc, d = tool("capture", "--project", project, "--scene", "res://scenes/with_camera.tscn", "--size", a.size, "--out", os.path.join(out, f"camera{i}"))
        r = report(d)
        v = (r.get("views") or [{}])[0]
        shots.append(v.get("image", ""))
        if i == 0:
            expect("capture camera: the scene's camera used", v.get("view") == "camera" and v.get("camera", {}).get("path") == "Camera" and not r.get("preview_lighting_added"), str(v.get("camera")))
    # capture: framed on the geometry, not on the sun's bounds (a scene with a directional light).
    rc, d = tool("capture", "--project", project, "--scene", "res://scenes/with_camera.tscn", "--views", "iso", "--size", a.size, "--out", os.path.join(out, "camera_iso"))
    r = report(d)
    size = r.get("bounds", {}).get("size", "")
    expect("capture iso: framed on the geometry (10 m), not the sun", size == "Vector3(10, 1, 10)", size)
    rc, d = tool("compare", shots[0], shots[1])
    expect("compare: two captures identical (deterministic)", rc == 0 and d.get("identical"), f"max diff {d.get('max_diff')}")
    rc, d = tool("compare", views[0]["image"] if views else "", views[2]["image"] if len(views) > 2 else "", "--out", os.path.join(out, "diff.png"))
    expect("compare: different views differ", rc == 1 and not d.get("ok") and os.path.exists(os.path.join(out, "diff.png")), f"over {d.get('pixels_over_threshold')}")
    # capture: positional lights (the light clusters' passes) — no error in a debug build (milestone 51's fix).
    rc, d = tool("capture", "--project", project, "--scene", "res://scenes/lights.tscn", "--size", a.size, "--out", os.path.join(out, "lights"))
    r = report(d)
    errs = [e for e in r.get("errors", []) if e.get("type") != "warning"]
    v = (r.get("views") or [{}])[0]
    expect("capture lights: no error, lit", rc == 0 and not errs and not v.get("stats", {}).get("blank", True),
           (errs[0].get("message", "")[:160] if errs else str(v.get("stats", {}).get("luma_mean"))))
    # capture: a 2D scene.
    rc, d = tool("capture", "--project", project, "--scene", "res://scenes/ui.tscn", "--size", a.size, "--out", os.path.join(out, "ui"))
    r = report(d)
    v = (r.get("views") or [{}])[0]
    expect("capture 2D: the screen, not blank", rc == 0 and v.get("view") == "screen" and not v.get("stats", {}).get("blank", True), str(v.get("stats")))

    # describe
    rc, d = tool("describe", "--project", project, "--scene", "res://scenes/fellow_3d.tscn", "--out", os.path.join(out, "describe"))
    r = report(d)
    kids = {k["name"]: k for k in r.get("tree", {}).get("children", [])}
    expect("describe: the tree with FellowEngine's nodes and their properties", rc == 0 and kids.get("Pond", {}).get("class") == "FellowWater3D"
           and kids.get("Pond", {}).get("properties", {}).get("extent") == "Vector2(4, 2)" and kids.get("Crate", {}).get("position") == "Vector3(-1.5, 0.5, 0)",
           json.dumps(kids.get("Pond"))[:200])

    # run
    rc, d = tool("run", "--project", project, "--scene", "res://scenes/spinning.tscn", "--seconds", "2", "--size", a.size, "--out", os.path.join(out, "run"))
    r = report(d)
    expect("run: frames measured, a last frame", rc == 0 and r.get("frames", 0) > 10 and r.get("frame_ms", {}).get("p50", 0) > 0 and os.path.exists(r.get("image", "")),
           f"{r.get('frames')} frames, {r.get('frame_ms')}")
    rc, d = tool("run", "--project", project, "--scene", "res://scenes/spinning.tscn", "--seconds", "2", "--size", a.size, "--passes", "--no-picture", "--out", os.path.join(out, "run_passes"))
    r = report(d)
    rows = r.get("gpu_passes", [])
    expect("run --passes: the GPU's passes, longest first", rc == 0 and len(rows) > 3 and r.get("gpu_passes_frames", 0) > 10
           and all(rows[i]["ms"] >= rows[i + 1]["ms"] for i in range(len(rows) - 1)), json.dumps(rows[:4]))

    # api and init
    p = subprocess.run([sys.executable, TOOL, "api", "FellowWater3D"], stdout=subprocess.PIPE)
    text = p.stdout.decode("utf-8", errors="replace")
    expect("api: FellowWater3D's reference", p.returncode == 0 and "extent" in text and "Members:" in text)
    rc, d = tool("init", "--project", project)
    agents = os.path.join(project, "AGENTS.md")
    expect("init: AGENTS.md written", rc == 0 and os.path.exists(agents) and "fellow_agent.py" in open(agents, encoding="utf-8").read())

    # live (milestone 337): a stepped game driven command by command.
    def live_cmd(*args, name="selftest"):
        p = subprocess.run([sys.executable, TOOL, "live", "--name", name] + list(args), stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        text = p.stdout.decode("utf-8", errors="replace")
        try:
            return p.returncode, json.loads(text)
        except ValueError:
            return p.returncode, {"text": text}

    rc, d = live_cmd("start", "--project", project, "--scene", "res://scenes/counter.tscn", "--headless", "--godot", a.godot)
    expect("live start: a headless stepped game", rc == 0 and d.get("stepped") and d.get("port"), json.dumps(d)[:300])
    rc, d = live_cmd("eval", "scene.count")
    expect("live eval: an expression's value", rc == 0 and d.get("result") == 0, json.dumps(d)[:200])
    rc, d = live_cmd("key", "Space")
    rc2, d2 = live_cmd("eval", "scene.count")
    expect("live key: a tap reaches the game", rc == 0 and d2.get("result") == 1, json.dumps(d2)[:200])
    rc, d = live_cmd("eval", "scene.elapsed")
    t0 = d.get("result", 0)
    rc, d = live_cmd("eval", "scene.elapsed")
    expect("live: stepped, the game stands still between commands", d.get("result") == t0, f"{t0} then {d.get('result')}")
    live_cmd("wait", "0.5")
    rc, d = live_cmd("eval", "scene.elapsed")
    expect("live wait: half a second of game time", abs(d.get("result", 0) - t0 - 0.5) < 0.02, f"{t0} -> {d.get('result')}")
    rc, d = live_cmd("action", "jump", "--hold", "0.25")
    rc2, d2 = live_cmd("eval", "scene.jump_ticks")
    expect("live action: held for 0.25 s (15 ticks at 60 Hz)", rc == 0 and abs(d2.get("result", 0) - 15) <= 1, json.dumps(d2)[:200])
    rc, d = live_cmd("action", "fly")
    expect("live action: an unknown action named, the project's listed", rc == 1 and "jump" in d.get("error", ""), d.get("error", "")[:200])
    rc, d = live_cmd("eval", "var n = scene.add(5)\nprint('added ', n)\nreturn n")
    expect("live eval: statements, a return value and printed lines", rc == 0 and d.get("result") == 6 and "added 6" in d.get("prints", []), json.dumps(d)[:300])
    rc, d = live_cmd("eval", "scene.no_such_method()")
    errs = d.get("errors", [])
    expect("live eval: an error with its line in the code sent", rc == 1 and not d.get("ok") and any(e.get("script_location") == "<eval>:1" for e in errs), json.dumps(errs)[:300])
    rc, d = live_cmd("set", "Label", "text", "\"Changed\"")
    rc2, d2 = live_cmd("tree", "--depth", "1")
    labels = [c for c in d2.get("tree", {}).get("children", []) if isinstance(c, dict) and c.get("class") == "Label"]
    expect("live set and tree: a node's property changed, the tree shows it", rc == 0 and labels and labels[0].get("text") == "Changed", json.dumps(labels)[:200])
    rc, d = live_cmd("call", "", "add", "2")
    expect("live call: a method with arguments", rc == 0 and d.get("result") == 8, json.dumps(d)[:200])
    counter = os.path.join(project, "scripts", "counter.gd")
    with open(counter, encoding="utf-8") as f:
        src = f.read()
    with open(counter, "w", encoding="utf-8") as f:
        f.write(src.replace("count += 1\n", "count += 10\n"))
    rc, d = live_cmd("reload")
    live_cmd("key", "Space")
    rc2, d2 = live_cmd("eval", "scene.count")
    expect("live reload: an edited script recompiled, the scene new", rc == 0 and "res://scripts/counter.gd" in d.get("scripts_reloaded", []) and d2.get("result") == 10,
           json.dumps(d)[:200] + " " + json.dumps(d2)[:100])
    with open(counter, "w", encoding="utf-8") as f:
        f.write(src)
    rc, d = live_cmd("shot")
    expect("live shot: refused without a renderer", rc == 1 and "headless" in d.get("error", ""), d.get("error", ""))
    live_cmd("stop")
    rc, d = live_cmd("eval", "1")
    expect("live stop: the game is gone", rc == 2, json.dumps(d)[:200])
    # With a renderer: only screenshots draw, in a draft.
    rc, d = live_cmd("start", "--project", project, "--scene", "res://scenes/fellow_3d.tscn", "--draft", "--size", a.size, "--godot", a.godot)
    rc, d = live_cmd("shot")
    expect("live shot: a 3D scene without a camera, said so", d.get("blank") and "Camera3D" in d.get("hint", ""), json.dumps(d)[:300])
    rc, d = live_cmd("start", "--project", project, "--scene", "res://scenes/with_camera.tscn", "--draft", "--size", a.size, "--godot", a.godot)
    rc, d = live_cmd("shot", os.path.join(out, "live_shot.png"))
    expect("live shot: a picture of a rendered game", rc == 0 and not d.get("blank") and os.path.exists(os.path.join(out, "live_shot.png")), json.dumps(d)[:300])
    live_cmd("stop")

    # play (milestone 337): a list of steps.
    steps = [{"key": "Space"}, {"key": "Space"}, {"assert": "scene.count == 2"}, {"action": "jump", "hold": 0.1},
             {"wait": 0.25}, {"eval": "scene.count", "expect": 2}, {"shot": "end"}]
    with open(os.path.join(out, "steps.json"), "w", encoding="utf-8") as f:
        json.dump(steps, f)
    rc, d = tool("play", "--project", project, "--scene", "res://scenes/counter.tscn", "--steps", os.path.join(out, "steps.json"), "--headless", "--out", os.path.join(out, "play"))
    expect("play: the steps pass (headless: the screenshot skipped)", rc == 0 and d.get("ok") and d["steps"][-1].get("skipped") == "headless", json.dumps(d.get("steps", [])[-2:])[:300])
    steps.append({"assert": "scene.count == 3"})
    with open(os.path.join(out, "steps_bad.json"), "w", encoding="utf-8") as f:
        json.dump(steps, f)
    rc, d = tool("play", "--project", project, "--scene", "res://scenes/counter.tscn", "--steps", os.path.join(out, "steps_bad.json"), "--headless", "--quiet", "--out", os.path.join(out, "play_bad"))
    expect("play: a failing assert reported, exit 1", rc == 1 and d.get("problems") == 1 and "assert failed" in json.dumps(d.get("steps")), json.dumps(d.get("steps"))[:300])

    # The MCP server (milestone 337): initialize, the tools, a game driven through them.
    env = dict(os.environ, FELLOW_GODOT=a.godot)
    mcp = subprocess.Popen([sys.executable, os.path.join(HERE, "fellow_mcp.py")], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, env=env)

    def rpc(i, method, params):
        mcp.stdin.write(json.dumps({"jsonrpc": "2.0", "id": i, "method": method, "params": params}) + "\n")
        mcp.stdin.flush()
        return json.loads(mcp.stdout.readline())

    r = rpc(1, "initialize", {"protocolVersion": "2025-06-18", "capabilities": {}, "clientInfo": {"name": "selftest", "version": "1"}})
    names = [t["name"] for t in rpc(2, "tools/list", {}).get("result", {}).get("tools", [])]
    expect("mcp: initialize and the tools", r.get("result", {}).get("serverInfo", {}).get("name") == "fellow" and {"game_start", "game_eval", "game_screenshot"} <= set(names), str(names))
    r = rpc(3, "tools/call", {"name": "game_start", "arguments": {"project": project, "scene": "res://scenes/counter.tscn", "headless": True}})
    r = rpc(4, "tools/call", {"name": "game_input", "arguments": {"key": "Space"}})
    r = rpc(5, "tools/call", {"name": "game_eval", "arguments": {"code": "scene.count"}})
    text = r.get("result", {}).get("content", [{}])[0].get("text", "")
    expect("mcp: a key and an eval through the tools", '"result": 1' in text and not r["result"]["isError"], text[:200])
    rpc(6, "tools/call", {"name": "game_stop", "arguments": {}})
    mcp.stdin.close()
    mcp.wait(timeout=30)

    rc, d = tool("init", "--project", project, "--force", "--mcp")
    mcp_json = os.path.join(project, ".mcp.json")
    cfg = json.load(open(mcp_json, encoding="utf-8")) if os.path.exists(mcp_json) else {}
    expect("init --mcp: .mcp.json with the fellow server", rc == 0 and cfg.get("mcpServers", {}).get("fellow", {}).get("args", [""])[0].endswith("fellow_mcp.py"), json.dumps(cfg)[:300])

    # The prototyping kit (milestone 342): copied into its example game, which is checked and played.
    example = os.path.join(out, "proto_example")
    shutil.copytree(os.path.join(HERE, "proto_example"), example, ignore=shutil.ignore_patterns(".godot", "proto", "AGENTS.md", "*.uid"))
    rc, d = tool("init", "--project", example, "--proto")
    kit = sorted(os.path.basename(x) for x in d.get("written", []) if os.sep + "proto" + os.sep in x)
    expect("init --proto: the kit in res://proto/", rc == 0 and kit == ["car.gd", "character.gd", "enemy.gd", "feet.gd", "first_person_camera.gd", "follow_camera.gd", "game.gd", "lean.gd", "platformer.gd", "proto.gd", "proto2d.gd", "sfx.gd", "walker.gd"], json.dumps(d)[:300])
    rc, d = tool("init", "--project", example, "--proto")
    expect("init --proto again: the same files left alone", rc == 0 and not [x for x in d.get("written", []) if x.endswith(".gd")] and not d.get("kept"), json.dumps(d)[:300])
    rc, d = tool("check", "--project", example)
    expect("the kit's example: every script and scene loads and runs", rc == 0 and d.get("summary", {}).get("scripts_failed") == 0 and d.get("summary", {}).get("scenes_failed") == 0, json.dumps(d.get("summary"))[:300])
    rc, d = tool("play", "--project", example, "--steps", os.path.join(example, "tests", "play.json"), "--headless", "--quiet", "--out", os.path.join(out, "play_proto"))
    expect("the kit's example played: title, walk, pause, collect, win, restart, lose", rc == 0 and d.get("ok") and d.get("problems") == 0, json.dumps(d.get("steps"))[:400])
    # Milestone 345: the second example (the top-down, follow and first-person cameras, enemies).
    arena = os.path.join(out, "proto_arena")
    shutil.copytree(os.path.join(HERE, "proto_arena"), arena, ignore=shutil.ignore_patterns(".godot", "proto", "AGENTS.md", "*.uid"))
    rc, d = tool("init", "--project", arena, "--proto")
    rc2, d2 = tool("check", "--project", arena)
    expect("the arena example: the kit copied, every script and scene loads and runs", rc == 0 and rc2 == 0 and d2.get("summary", {}).get("scripts_failed") == 0 and d2.get("summary", {}).get("scenes_failed") == 0, json.dumps(d2.get("summary"))[:300])
    rc, d = tool("play", "--project", arena, "--steps", os.path.join(arena, "tests", "play.json"), "--headless", "--quiet", "--out", os.path.join(out, "play_arena"))
    expect("the arena played: three views, mouse look, a sound, a step up, crates pushed, a guard's chase, hit, round a wall and home, win, caught", rc == 0 and d.get("ok") and d.get("problems") == 0, json.dumps(d.get("steps"))[:400])

    # Milestone 355: the square (a crowd shoved aside, boulders knocking whoever they meet: FellowEngine's bodies).
    square = os.path.join(out, "proto_square")
    shutil.copytree(os.path.join(HERE, "proto_square"), square, ignore=shutil.ignore_patterns(".godot", "proto", "AGENTS.md", "*.uid"))
    rc, d = tool("init", "--project", square, "--proto")
    rc2, d2 = tool("check", "--project", square)
    expect("the square example: every script and scene loads and runs", rc == 0 and rc2 == 0 and d2.get("summary", {}).get("scripts_failed") == 0 and d2.get("summary", {}).get("scenes_failed") == 0, json.dumps(d2.get("summary"))[:300])
    rc, d = tool("play", "--project", square, "--steps", os.path.join(square, "tests", "play.json"), "--headless", "--quiet", "--out", os.path.join(out, "play_square"))
    expect("the square played: boulders down the ramp, a passer-by shoved, one knocked by a boulder, the player knocked and hurt, win, flattened", rc == 0 and d.get("ok") and d.get("problems") == 0, json.dumps(d.get("steps"))[:400])

    # Milestone 360: the racing example (P.car: FellowEngine's vehicle; P.path, P.road; a chasing camera).
    race = os.path.join(out, "proto_racing")
    shutil.copytree(os.path.join(HERE, "proto_racing"), race, ignore=shutil.ignore_patterns(".godot", "proto", "AGENTS.md", "*.uid"))
    rc, d = tool("init", "--project", race, "--proto")
    rc2, d2 = tool("check", "--project", race)
    expect("the racing example: every script and scene loads and runs", rc == 0 and rc2 == 0 and d2.get("summary", {}).get("scripts_failed") == 0 and d2.get("summary", {}).get("scenes_failed") == 0, json.dumps(d2.get("summary"))[:300])
    rc, d = tool("play", "--project", race, "--steps", os.path.join(race, "tests", "play.json"), "--headless", "--quiet", "--out", os.path.join(out, "play_racing"))
    expect("the racing example played: off the line past 25 km/h, three laps through the gates, win, restart, put back on its wheels", rc == 0 and d.get("ok") and d.get("problems") == 0, json.dumps(d.get("steps"))[:400])

    # Milestone 387: the weather and fire example (P.weather raised into a storm, P.fire on each beacon lit).
    beacons = os.path.join(out, "proto_beacons")
    shutil.copytree(os.path.join(HERE, "proto_beacons"), beacons, ignore=shutil.ignore_patterns(".godot", "proto", "AGENTS.md", "*.uid"))
    rc, d = tool("init", "--project", beacons, "--proto")
    rc2, d2 = tool("check", "--project", beacons)
    expect("the beacons example: every script and scene loads and runs", rc == 0 and rc2 == 0 and d2.get("summary", {}).get("scripts_failed") == 0 and d2.get("summary", {}).get("scenes_failed") == 0, json.dumps(d2.get("summary"))[:300])
    rc, d = tool("play", "--project", beacons, "--steps", os.path.join(beacons, "tests", "play.json"), "--headless", "--quiet", "--out", os.path.join(out, "play_beacons"))
    expect("the beacons example played: a beacon lit from beside it (none from afar), the storm grown, all five lit, restart, the storm breaking", rc == 0 and d.get("ok") and d.get("problems") == 0, json.dumps(d.get("steps"))[:400])

    # Milestone 349: the 2D example (a platformer level from text, its character and walkers).
    hop = os.path.join(out, "proto_platformer")
    shutil.copytree(os.path.join(HERE, "proto_platformer"), hop, ignore=shutil.ignore_patterns(".godot", "proto", "AGENTS.md", "*.uid"))
    rc, d = tool("init", "--project", hop, "--proto")
    rc2, d2 = tool("check", "--project", hop)
    expect("the 2D example: every script and scene loads and runs", rc == 0 and rc2 == 0 and d2.get("summary", {}).get("scripts_failed") == 0 and d2.get("summary", {}).get("scenes_failed") == 0, json.dumps(d2.get("summary"))[:300])
    rc, d = tool("play", "--project", hop, "--steps", os.path.join(hop, "tests", "play.json"), "--headless", "--quiet", "--out", os.path.join(out, "play_platformer"))
    expect("the 2D example played: jumps and hops, a platform, coyote time, a stomp, hurts, a pit, restart, the flag", rc == 0 and d.get("ok") and d.get("problems") == 0, json.dumps(d.get("steps"))[:400])

    # Milestone 348: a play recorded as a video (Movie Maker's frames and sound, encoded with ffmpeg).
    rec_steps = os.path.join(out, "record_steps.json")
    with open(rec_steps, "w", encoding="utf-8") as f:
        json.dump([{"key": "Enter"}, {"key": "W", "hold": 1.0}, {"eval": "scene.sparks.restart()\nawait wait(0.3)"}], f)
    video = os.path.join(out, "record.mp4")
    rc, d = tool("play", "--project", example, "--steps", rec_steps, "--draft", "--size", "320x180", "--fps", "30",
                 "--record", video, "--quiet", "--out", os.path.join(out, "play_record"))
    v = d.get("video") or {}
    if shutil.which("ffmpeg"):
        made = os.path.exists(video) and os.path.getsize(video) > 1000
        expect("play --record: a video of every frame, with its sound", rc == 0 and v.get("frames", 0) >= 40 and bool(v.get("sound")) and made, json.dumps(v)[:300])
    else:
        expect("play --record without ffmpeg: the frames kept, and said so", v.get("frames", 0) >= 40 and "ffmpeg" in v.get("error", ""), json.dumps(v)[:300])

    # Milestone 370: the same steps on two renderers, their screenshots side by side.
    rc, d = tool("play", "--project", project, "--scene", "res://scenes/counter.tscn", "--steps", os.path.join(out, "steps.json"),
                 "--renderers", "forward_plus,gl_compatibility", "--draft", "--size", "320x180", "--quiet", "--out", os.path.join(out, "play_renderers"))
    expect("play --renderers: the steps pass on Forward+ and Compatibility, the sheet written",
           rc == 0 and d.get("ok") and d.get("problems") == {"forward_plus": 0, "gl_compatibility": 0} and d.get("sheet") and os.path.exists(d["sheet"]), json.dumps(d)[:300])

    failed = [x for x in results if not x["ok"]]
    summary = {"checks": len(results), "failed": len(failed), "failures": failed, "out": out}
    with open(os.path.join(out, "selftest.json"), "w", encoding="utf-8") as f:
        json.dump({"summary": summary, "results": results}, f, indent=1)
    print(json.dumps(summary, indent=1))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
