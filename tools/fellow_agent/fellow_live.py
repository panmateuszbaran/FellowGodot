"""FellowEngine's agent toolkit (milestone 337): a running game an agent drives — the Python half of
`fellow_agent.py live` and `fellow_agent.py play` and of the MCP server `fellow_mcp.py`.

`start` launches the engine with fellow_live.gd (a detached process, so it outlives the command that started it) and
records the session in a file; each later command connects to it over local TCP, sends one JSON request and prints
the answer. Stepped sessions (the default) advance the game only while a request asks for time.
"""

import argparse
import json
import os
import shutil
import signal
import socket
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
GD_LIVE = os.path.join(HERE, "fellow_live.gd")
STATE_DIR = os.path.join(tempfile.gettempdir(), "fellow_live")
WINDOWS = sys.platform.startswith("win")


class LiveError(Exception):
    pass


def _free_port():
    s = socket.socket()
    s.bind(("127.0.0.1", 0))
    port = s.getsockname()[1]
    s.close()
    return port


def session_path(name):
    return os.path.join(STATE_DIR, f"{name}.json")


def load_session(name):
    try:
        with open(session_path(name), encoding="utf-8") as f:
            return json.load(f)
    except (OSError, ValueError):
        return None


def list_sessions():
    out = []
    if os.path.isdir(STATE_DIR):
        for f in sorted(os.listdir(STATE_DIR)):
            if f.endswith(".json"):
                s = load_session(f[:-5])
                if s:
                    s["alive"] = _alive(s)
                    out.append(s)
    return out


def _alive(s):
    try:
        c = socket.create_connection(("127.0.0.1", s["port"]), timeout=1.0)
        c.close()
        return True
    except OSError:
        return False


def needs_xvfb():
    return sys.platform.startswith("linux") and not os.environ.get("DISPLAY") and not os.environ.get("WAYLAND_DISPLAY")


def start(godot, project, scene=None, name="default", stepped=True, draw=None, draft=False, size="1280x720",
          headless=False, renderer=None, driver=None, fps=60, idle_timeout=1800, timeout=180.0, movie=None):
    """Launches a session; returns its record (port, pid, log). Raises LiveError when the game does not come up.
    movie: a folder where Godot's Movie Maker writes every frame drawn (PNGs) and the game's sound (frame.wav)."""
    project = os.path.abspath(project)
    if not os.path.exists(os.path.join(project, "project.godot")):
        raise LiveError(f"no project.godot in {project}")
    if load_session(name):
        stop(name)
    out = os.path.join(STATE_DIR, name)
    os.makedirs(out, exist_ok=True)
    log = os.path.join(out, "engine.log")
    port = _free_port()
    cmd = [godot, "--audio-driver", "Dummy", "--path", project]
    if headless:
        cmd.append("--headless")
    else:
        cmd += ["--resolution", size]
    if stepped:
        cmd += ["--fixed-fps", str(fps)]
    if movie:
        # Milestone 348: Movie Maker records each frame the game draws and its sound mixed for exactly that frame; a
        # stepped game draws only while a step asks for time, so waits for the agent leave no frames.
        os.makedirs(movie, exist_ok=True)
        cmd += ["--write-movie", os.path.join(movie, "frame.png")]
        draw = "always"
    if renderer:
        cmd += ["--rendering-method", renderer]
    if driver:
        cmd += ["--rendering-driver", driver]
    if os.environ.get("FELLOW_GODOT_ARGS"):
        cmd += os.environ["FELLOW_GODOT_ARGS"].split()
    announce_file = os.path.join(out, "announce.json")
    if os.path.exists(announce_file):
        os.remove(announce_file)
    cmd += ["-s", GD_LIVE, "--", f"--port={port}", f"--out={out}", f"--idle_timeout={idle_timeout}", f"--announce={announce_file}"]
    if stepped:
        cmd.append("--stepped")
    if draw:
        cmd.append(f"--draw={draw}")
    if draft:
        cmd.append("--draft")
    if scene:
        cmd.append(f"--scene={scene}")
    if not headless and needs_xvfb():
        if not shutil.which("xvfb-run"):
            raise LiveError("no display and no xvfb-run: start with --headless, or install xvfb")
        w, h = size.split("x")
        cmd = ["xvfb-run", "-a", "-s", f"-screen 0 {int(w) + 64}x{int(h) + 64}x24"] + cmd
    logf = open(log, "w", encoding="utf-8")
    kw = {"stdout": logf, "stderr": subprocess.STDOUT, "stdin": subprocess.DEVNULL}
    if WINDOWS:
        kw["creationflags"] = subprocess.CREATE_NEW_PROCESS_GROUP | 0x00000008  # DETACHED_PROCESS
    else:
        kw["start_new_session"] = True
    proc = subprocess.Popen(cmd, **kw)
    logf.close()
    t0 = time.time()
    announce = None
    while time.time() - t0 < timeout:
        try:
            with open(announce_file, encoding="utf-8") as f:
                announce = json.loads(f.read())
        except (OSError, ValueError):
            announce = None
        if announce or proc.poll() is not None:
            break
        time.sleep(0.1)
    if not announce or not announce.get("ok"):
        if proc.poll() is None:
            _kill(proc.pid)
        with open(log, encoding="utf-8", errors="replace") as f:
            tail = f.read().splitlines()[-25:]
        why = announce.get("error") if announce else ("the engine exited" if proc.poll() is not None else "no answer in %d s" % timeout)
        raise LiveError(f"{why}; the log's end:\n" + "\n".join(tail))
    rec = {"name": name, "port": port, "pid": proc.pid, "engine_pid": announce.get("pid"), "project": project,
           "scene": announce.get("scene"), "stepped": stepped, "draw": announce.get("draw"), "draft": draft,
           "headless": headless, "log": log, "out": out, "started": time.strftime("%Y-%m-%d %H:%M:%S"),
           "startup_seconds": round(time.time() - t0, 2), "command": cmd}
    with open(session_path(name), "w", encoding="utf-8") as f:
        json.dump(rec, f, indent=1)
    return rec


def _pid_alive(pid):
    """Whether the process runs (not exited, not a zombie). Never os.kill(pid, 0) on Windows: that terminates it."""
    if not pid:
        return False
    if WINDOWS:
        r = subprocess.run(["tasklist", "/FI", f"PID eq {int(pid)}", "/NH"], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
        return str(int(pid)) in r.stdout.decode(errors="replace")
    try:
        with open(f"/proc/{int(pid)}/stat", encoding="utf-8") as f:
            return f.read().rsplit(")", 1)[1].split()[0] != "Z"
    except OSError:
        pass
    try:
        os.kill(int(pid), 0)
        return True
    except (OSError, ValueError):
        return False


def encode_movie(movie, path, fps, size=None):
    """The frames and sound Movie Maker wrote in `movie` as one video at `path` (H.264 and AAC in an MP4, or what the
    extension says), with ffmpeg; the frames deleted after. Returns a dict for the report."""
    frames = sorted(f for f in os.listdir(movie) if f.endswith(".png"))
    info = {"frames": len(frames), "seconds": round(len(frames) / float(fps), 2)}
    if not frames:
        info["error"] = "no frames were recorded"
        return info
    ffmpeg = shutil.which("ffmpeg")
    if not ffmpeg:
        info["error"] = "no ffmpeg: the frames and frame.wav are left in " + movie
        return info
    wav = os.path.join(movie, "frame.wav")
    cmd = [ffmpeg, "-y", "-loglevel", "error", "-framerate", str(fps), "-i", os.path.join(movie, "frame%08d.png")]
    if os.path.exists(wav):
        cmd += ["-i", wav]
    if size:
        # Movie Maker writes the project's viewport size (display/window/size/viewport_*), whatever the window's: the
        # frames back to the size they were drawn at.
        cmd += ["-vf", "scale=%s:%s:flags=area" % tuple(size.split("x"))]
    if path.lower().endswith(".mp4"):
        cmd += ["-c:v", "libx264", "-preset", "veryfast", "-crf", "22", "-pix_fmt", "yuv420p", "-movflags", "+faststart"]
        if os.path.exists(wav):
            cmd += ["-c:a", "aac", "-b:a", "128k"]
    cmd.append(path)
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if r.returncode != 0:
        info["error"] = "ffmpeg: " + r.stdout.decode("utf-8", errors="replace")[-400:]
        return info
    for f in frames:
        os.remove(os.path.join(movie, f))
    info["path"] = path
    info["bytes"] = os.path.getsize(path)
    info["sound"] = os.path.exists(wav)
    return info


def _kill(pid):
    try:
        if WINDOWS:
            subprocess.run(["taskkill", "/T", "/F", "/PID", str(pid)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        else:
            os.killpg(pid, signal.SIGTERM)
    except (OSError, ProcessLookupError):
        pass


class Client:
    """One connection to a session; request() sends a command and returns the answer (a dict)."""

    def __init__(self, port, timeout=None):
        try:
            self.sock = socket.create_connection(("127.0.0.1", port), timeout=10.0)
        except OSError as e:
            raise LiveError(f"no game answers on port {port} ({e}): start one with `live start`")
        self.sock.settimeout(timeout)
        self.f = self.sock.makefile("rw", encoding="utf-8", newline="\n")
        self.next_id = 1

    def request(self, **cmd):
        cmd["id"] = self.next_id
        self.next_id += 1
        t0 = time.time()
        try:
            self.f.write(json.dumps(cmd) + "\n")
            self.f.flush()
            line = self.f.readline()
        except (OSError, socket.timeout) as e:
            raise LiveError(f"the game did not answer ({e})")
        if not line:
            raise LiveError("the game closed the connection (it quit or crashed: see the session's log)")
        r = json.loads(line)
        r.pop("id", None)
        r["ms"] = round((time.time() - t0) * 1000.0, 1)
        return r

    def close(self):
        try:
            self.sock.close()
        except OSError:
            pass


def connect(name="default", timeout=None):
    s = load_session(name)
    if not s:
        raise LiveError(f"no session '{name}': start one with `fellow_agent.py live start --project <dir>`")
    return s, Client(s["port"], timeout)


def stop(name="default", wait=0.3):
    """Quits the game (and kills it after `wait` seconds if it has not exited: a movie's files are finished on exit)."""
    s = load_session(name)
    if not s:
        return False
    try:
        c = Client(s["port"], 5.0)
        c.request(cmd="quit")
        c.close()
        t0 = time.time()
        while time.time() - t0 < wait and _pid_alive(s.get("engine_pid")):
            time.sleep(0.1)
    except LiveError:
        pass
    _kill(s["pid"])
    try:
        os.remove(session_path(name))
    except OSError:
        pass
    return True


def failed(answer):
    """An answer that is not ok, or that reports errors (warnings do not count)."""
    if not answer.get("ok", False):
        return True
    return any(e.get("type") != "warning" for e in answer.get("errors", []))


# ------------------------------------------------------------------ play: a list of steps

STEP_KEYS = ("key", "action", "click", "move", "text", "wait", "frames", "eval", "assert", "shot", "resize", "tree",
             "set", "call", "reload", "note")


def _step_request(step, out_dir, index):
    """The bridge request for one step of a play file."""
    if "key" in step or "action" in step or "click" in step or "move" in step or "text" in step:
        r = {"cmd": "input"}
        for k in ("key", "action", "click", "move", "text", "hold", "down", "button", "strength"):
            if k in step:
                r[k] = step[k]
        return r
    if "wait" in step:
        return {"cmd": "wait", "seconds": float(step["wait"])}
    if "frames" in step:
        return {"cmd": "wait", "frames": int(step["frames"])}
    if "eval" in step:
        return {"cmd": "eval", "code": step["eval"]}
    if "assert" in step:
        return {"cmd": "eval", "code": step["assert"]}
    if "shot" in step:
        name = step["shot"] or f"shot_{index:02d}"
        r = {"cmd": "screenshot", "path": os.path.join(out_dir, name if name.endswith(".png") else name + ".png")}
        for k in ("settle", "max_width"):
            if k in step:
                r[k] = step[k]
        return r
    if "resize" in step:
        return {"cmd": "resize", "width": step["resize"][0], "height": step["resize"][1]}
    if "tree" in step:
        return {"cmd": "tree", "node": step["tree"] or "", "depth": step.get("depth", 3)}
    if "set" in step:
        n, p, v = step["set"]
        return {"cmd": "set", "node": n, "property": p, "value": v}
    if "call" in step:
        n, m = step["call"][0], step["call"][1]
        return {"cmd": "call", "node": n, "method": m, "args": step["call"][2:]}
    if "reload" in step:
        return {"cmd": "reload"}
    return None


def play(client, steps, out_dir, headless):
    """Runs the steps; returns (results, problems)."""
    results = []
    problems = 0
    for i, step in enumerate(steps):
        if not isinstance(step, dict) or not any(k in step for k in STEP_KEYS):
            results.append({"step": i, "ok": False, "error": f"not a step: {step!r} (keys: {', '.join(STEP_KEYS)})"})
            problems += 1
            continue
        if "note" in step and len(step) == 1:
            results.append({"step": i, "note": step["note"]})
            continue
        if "shot" in step and headless:
            results.append({"step": i, "shot": step["shot"], "skipped": "headless"})
            continue
        req = _step_request(step, out_dir, i)
        ans = client.request(**req)
        res = {"step": i, "do": {k: v for k, v in step.items() if k != "note"}, "ok": ans.get("ok", False), "time": ans.get("time")}
        for k in ("result", "error", "errors", "prints", "path", "blank", "value"):
            if k in ans:
                res[k] = ans[k]
        if "assert" in step and ans.get("ok") and not ans.get("result"):
            res["ok"] = False
            res["error"] = f"assert failed: {step['assert']} is {json.dumps(ans.get('result'))}"
        if "expect" in step and ans.get("ok") and ans.get("result") != step["expect"]:
            res["ok"] = False
            res["error"] = f"expected {json.dumps(step['expect'])}, got {json.dumps(ans.get('result'))}"
        if not res["ok"] or failed(ans):
            problems += 1
        results.append(res)
        if step.get("stop_on_failure") and not res["ok"]:
            break
    return results, problems


# ------------------------------------------------------------------ the CLI (fellow_agent.py live ...)

def add_cli(sub, engine_options):
    p = sub.add_parser("live", help="a running game an agent drives: start, eval, key, wait, shot, tree, stop",
                       description="A running game driven from the command line. `live start` launches it (stepped: the game "
                       "advances only while a command asks for time); the other commands connect to it, print the answer "
                       "as JSON (with the errors and printed lines since the previous command) and exit 0, or 1 when the "
                       "answer is not ok or reports errors.")
    p.add_argument("--name", default="default", help="the session (several games can run at once)")
    p.add_argument("--timeout", type=float, default=600.0, help="seconds to wait for an answer")
    ls = p.add_subparsers(dest="action", required=True)
    # --name and --timeout also after the action (`live eval "x" --name b`).
    common = argparse.ArgumentParser(add_help=False)
    common.add_argument("--name", default=argparse.SUPPRESS, help="the session")
    common.add_argument("--timeout", type=float, default=argparse.SUPPRESS, help="seconds to wait for an answer")
    _add = ls.add_parser
    ls.add_parser = lambda *x, **k: _add(*x, parents=[common], **k)
    s = ls.add_parser("start", help="launch the game")
    s.add_argument("--project", required=True)
    s.add_argument("--scene", help="res:// scene (default: the project's main scene)")
    s.add_argument("--godot")
    s.add_argument("--realtime", action="store_true", help="the game runs on its own (not stepped), every frame drawn")
    s.add_argument("--draw", choices=["shots", "always"], help="stepped: draw only screenshots' frames (default) or every frame")
    s.add_argument("--draft", action="store_true", help="draft pictures: SDFGI, volumetric fog, SSAO, SSIL, SSR, MSAA and TAA off (fast on a CPU renderer)")
    s.add_argument("--headless", action="store_true", help="no renderer at all (logic only, no screenshots)")
    s.add_argument("--size", default="1280x720")
    s.add_argument("--renderer", choices=["forward_plus", "mobile", "gl_compatibility"])
    s.add_argument("--driver")
    s.add_argument("--fps", type=int, default=60, help="stepped: the fixed frame rate (game time per frame)")
    s.add_argument("--idle-timeout", type=float, default=1800.0, help="the game quits after this many seconds without a command")
    e = ls.add_parser("eval", help="run GDScript in the game: an expression's value, or statements (`return x` for a value); "
                      "`scene`, `tree`, `root`, node(path), await wait(seconds), await frames(n)")
    e.add_argument("code", help="the code, or - to read it from stdin")
    k = ls.add_parser("key", help="press a key: a tap, --hold seconds, --down or --up")
    k.add_argument("key", help="as Godot names it: W, Space, Enter, Shift, Left, Escape, F1, Ctrl+S")
    for q in (k, ls.add_parser("action", help="an input action of the project: a tap, --hold, --down or --up")):
        q.add_argument("--hold", type=float)
        g = q.add_mutually_exclusive_group()
        g.add_argument("--down", action="store_true")
        g.add_argument("--up", action="store_true")
    ls.choices["action"].add_argument("action_name")
    c = ls.add_parser("click", help="a mouse click at window coordinates")
    c.add_argument("x", type=float)
    c.add_argument("y", type=float)
    c.add_argument("--button", default="left", choices=["left", "right", "middle"])
    t = ls.add_parser("type", help="type text (key events with characters)")
    t.add_argument("text")
    w = ls.add_parser("wait", help="advance the game: seconds of game time, or --frames")
    w.add_argument("seconds", type=float, nargs="?", default=1.0)
    w.add_argument("--frames", type=int)
    sh = ls.add_parser("shot", help="a screenshot (the game's time stands still while it settles)")
    sh.add_argument("path", nargs="?", help="the PNG (default: the session's folder)")
    sh.add_argument("--settle", type=int, help="frames drawn before the picture (default 6 when only screenshots draw)")
    sh.add_argument("--max-width", type=int, default=0)
    tr = ls.add_parser("tree", help="the scene's nodes: class, position or rect, visibility, text, script")
    tr.add_argument("node", nargs="?", default="")
    tr.add_argument("--depth", type=int, default=3)
    tr.add_argument("--max", type=int, default=200)
    g = ls.add_parser("get", help="a node's property (position, position:x)")
    g.add_argument("node")
    g.add_argument("property")
    st = ls.add_parser("set", help="set a node's property; the value as JSON ([1,2,3] for a Vector3) or Godot text (\"Vector3(1, 2, 3)\")")
    st.add_argument("node")
    st.add_argument("property")
    st.add_argument("value")
    cl = ls.add_parser("call", help="call a node's method; arguments as JSON")
    cl.add_argument("node")
    cl.add_argument("method")
    cl.add_argument("args", nargs="*")
    r = ls.add_parser("resize", help="the window's size (a phone: 390 844)")
    r.add_argument("width", type=int)
    r.add_argument("height", type=int)
    ls.add_parser("reload", help="the scene and its scripts read again from the disk")
    ls.add_parser("ping", help="the session's state")
    sd = ls.add_parser("send", help="a raw request: one JSON object")
    sd.add_argument("json")
    ls.add_parser("stop", help="quit the game")
    ls.add_parser("list", help="the sessions")

    p = sub.add_parser("play", help="play a game with a list of steps (keys, waits, evals, asserts, screenshots)",
                       description="Runs a scene stepped and plays a JSON list of steps, e.g. "
                       '[{"key": "Enter"}, {"key": "W", "hold": 1.5}, {"assert": "scene.got == 1"}, {"shot": "walk"}]. '
                       "Step keys: key/action/click/move/text (+ hold, down), wait (seconds), frames, eval (+ expect), "
                       "assert, shot, resize [w, h], tree, set [node, property, value], call [node, method, args...], "
                       "reload, note. Exit 1 when an assert or expect fails or a step reports errors.")
    engine_options(p)
    p.add_argument("--steps", required=True, help="a JSON file with the list of steps, or - for stdin")
    p.add_argument("--scene")
    p.add_argument("--headless", action="store_true", help="logic only: no renderer, screenshots skipped (fast)")
    p.add_argument("--draft", action="store_true", help="draft pictures (SDFGI, volumetric fog, SSAO, SSIL, SSR, MSAA, TAA off)")
    p.add_argument("--draw", choices=["shots", "always"], default="shots", help="draw only screenshots' frames (default) or every frame")
    p.add_argument("--fps", type=int, default=60)
    p.add_argument("--keep", action="store_true", help="leave the game running afterwards (session 'play')")
    p.add_argument("--record", metavar="VIDEO", help="a video of the play (every frame drawn, its sound): an .mp4 with "
                   "ffmpeg (milestone 348); --fps sets its frame rate (30 makes it twice as fast to draw as 60)")
    p.add_argument("--renderers", help="milestone 370: play once with each of these renderers (forward_plus,mobile,"
                   "gl_compatibility), each in <out>/<renderer>/, and renderers_sheet.png: the screenshots side by side, "
                   "one row a shot (Compatibility: the web's renderer)")
    p.add_argument("--mobile-full-precision", action="store_true", help="Mobile's shaders in full precision "
                   "(rendering/fellow/debug/mobile_full_precision through a temporary override.cfg): for lavapipe, whose "
                   "half precision loses the sun in some materials (decision 0524)")


def _print(obj):
    print(json.dumps(obj, indent=1, ensure_ascii=False))


def run_cli(a, find_godot, contact_sheet=None):
    if a.command == "play":
        if getattr(a, "renderers", None):
            return _run_play_renderers(a, find_godot, contact_sheet)
        return _run_play(a, find_godot)
    name = a.name
    try:
        if a.action == "start":
            godot = find_godot(a.godot)
            if not godot:
                _print({"ok": False, "error": "no engine binary: pass --godot or set FELLOW_GODOT"})
                return 2
            rec = start(godot, a.project, a.scene, name, stepped=not a.realtime, draw=a.draw, draft=a.draft,
                        size=a.size, headless=a.headless, renderer=a.renderer, driver=a.driver, fps=a.fps,
                        idle_timeout=a.idle_timeout)
            rec.pop("command", None)
            rec["ok"] = True
            _print(rec)
            return 0
        if a.action == "list":
            _print({"ok": True, "sessions": list_sessions()})
            return 0
        if a.action == "stop":
            _print({"ok": stop(name)})
            return 0
        req = _cli_request(a)
        _, client = connect(name, a.timeout)
        ans = client.request(**req)
        client.close()
        _print(ans)
        return 1 if failed(ans) else 0
    except LiveError as e:
        _print({"ok": False, "error": str(e)})
        return 2


def _cli_request(a):
    act = a.action
    if act == "eval":
        code = sys.stdin.read() if a.code == "-" else a.code
        return {"cmd": "eval", "code": code}
    if act in ("key", "action"):
        r = {"cmd": "input"}
        if act == "key":
            r["key"] = a.key
        else:
            r["action"] = a.action_name
        if a.hold is not None:
            r["hold"] = a.hold
        elif a.down:
            r["down"] = True
        elif a.up:
            r["down"] = False
        return r
    if act == "click":
        return {"cmd": "input", "click": [a.x, a.y], "button": a.button}
    if act == "type":
        return {"cmd": "input", "text": a.text}
    if act == "wait":
        return {"cmd": "wait", "frames": a.frames} if a.frames else {"cmd": "wait", "seconds": a.seconds}
    if act == "shot":
        r = {"cmd": "screenshot", "max_width": a.max_width}
        if a.path:
            r["path"] = os.path.abspath(a.path)
        if a.settle is not None:
            r["settle"] = a.settle
        return r
    if act == "tree":
        return {"cmd": "tree", "node": a.node, "depth": a.depth, "max": a.max}
    if act == "get":
        return {"cmd": "get", "node": a.node, "property": a.property}
    if act == "set":
        try:
            v = json.loads(a.value)
        except ValueError:
            v = a.value
        return {"cmd": "set", "node": a.node, "property": a.property, "value": v}
    if act == "call":
        args = []
        for x in a.args:
            try:
                args.append(json.loads(x))
            except ValueError:
                args.append(x)
        return {"cmd": "call", "node": a.node, "method": a.method, "args": args}
    if act == "resize":
        return {"cmd": "resize", "width": a.width, "height": a.height}
    if act == "send":
        return json.loads(a.json)
    return {"cmd": act}


def _run_play_renderers(a, find_godot, contact_sheet):
    """Milestone 370: the same steps played with each renderer, and their screenshots side by side."""
    import contextlib  # noqa: PLC0415
    import copy  # noqa: PLC0415
    import io  # noqa: PLC0415

    names = [r.strip() for r in a.renderers.split(",") if r.strip()]
    bad = [r for r in names if r not in ("forward_plus", "mobile", "gl_compatibility")]
    if bad or a.headless or a.keep or a.record:
        _print({"ok": False, "error": f"--renderers: unknown {bad}" if bad else "--renderers plays drawn, each once: not with --headless, --keep or --record"})
        return 2
    out_dir = os.path.abspath(a.out) if a.out else tempfile.mkdtemp(prefix="fellow_play_")
    os.makedirs(out_dir, exist_ok=True)
    override = os.path.join(os.path.abspath(a.project), "override.cfg")
    t0 = time.time()
    reports = {}
    for r in names:
        b = copy.copy(a)
        b.renderer = r
        b.driver = "opengl3" if r == "gl_compatibility" else (a.driver if a.driver and a.driver != "opengl3" else None)
        b.out = os.path.join(out_dir, r)
        wrote = False
        if r == "mobile" and a.mobile_full_precision:
            if os.path.exists(override):
                _print({"ok": False, "error": "--mobile-full-precision: the project has an override.cfg of its own"})
                return 2
            with open(override, "w", encoding="utf-8") as f:
                f.write("[rendering]\n\nfellow/debug/mobile_full_precision=true\n")
            wrote = True
        buf = io.StringIO()
        try:
            with contextlib.redirect_stdout(buf):
                _run_play(b, find_godot)
        finally:
            if wrote:
                os.remove(override)
        try:
            reports[r] = json.loads(buf.getvalue())
        except ValueError:
            reports[r] = {"ok": False, "error": buf.getvalue()[-500:]}
    # One row a shot (by its step's name), one column a renderer.
    shots = []
    for r in names:
        for p in reports[r].get("shots", []):
            n = os.path.basename(p)
            if n not in shots:
                shots.append(n)
    sheet = None
    if contact_sheet and shots:
        sheet = os.path.join(out_dir, "renderers_sheet.png")
        contact_sheet(sheet, [[os.path.join(out_dir, r, n) for r in names] for n in shots], [f"{n}: " + " | ".join(names) for n in shots])
    summary = {"command": "play", "ok": all(reports[r].get("ok") for r in names), "renderers": names,
               "problems": {r: reports[r].get("problems", reports[r].get("error")) for r in names},
               "failed_steps": {r: [s for s in reports[r].get("steps", []) if not s.get("ok", True) or s.get("errors")] for r in names},
               "sheet": sheet, "out": out_dir, "seconds": round(time.time() - t0, 2)}
    with open(os.path.join(out_dir, "report.json"), "w", encoding="utf-8") as f:
        json.dump(summary, f, indent=1, ensure_ascii=False)
    _print(summary)
    return 0 if summary["ok"] else 1


def _run_play(a, find_godot):
    godot = find_godot(a.godot)
    if not godot:
        _print({"ok": False, "error": "no engine binary: pass --godot or set FELLOW_GODOT"})
        return 2
    try:
        steps = json.load(sys.stdin if a.steps == "-" else open(a.steps, encoding="utf-8"))
    except (OSError, ValueError) as e:
        _print({"ok": False, "error": f"the steps: {e}"})
        return 2
    if isinstance(steps, dict):
        steps = steps.get("steps", [])
    out_dir = os.path.abspath(a.out) if a.out else tempfile.mkdtemp(prefix="fellow_play_")
    os.makedirs(out_dir, exist_ok=True)
    t0 = time.time()
    try:
        movie = os.path.join(out_dir, "movie") if a.record and not a.headless else None
        rec = start(godot, a.project, a.scene, "play", stepped=True, draw=a.draw, draft=a.draft,
                    size=getattr(a, "size", "1280x720"), headless=a.headless, renderer=getattr(a, "renderer", None),
                    driver=getattr(a, "driver", None), fps=a.fps, idle_timeout=600, movie=movie)
        _, client = connect("play", a.timeout)
        info = client.request(cmd="ping")
        results, problems = play(client, steps, out_dir, a.headless)
        client.close()
    except LiveError as e:
        _print({"ok": False, "error": str(e)})
        if not a.keep:
            stop("play")
        return 2
    video = None
    if movie and not a.keep:
        stop("play", wait=120.0)
        video = encode_movie(movie, os.path.abspath(a.record), a.fps, getattr(a, "size", None))
        if video.get("error"):
            problems += 1
    elif not a.keep:
        stop("play")
    shutil.copy(rec["log"], os.path.join(out_dir, "engine.log"))
    report = {"command": "play", "ok": problems == 0, "problems": problems, "steps": results,
              "shots": [r["path"] for r in results if r.get("path")], "seconds": round(time.time() - t0, 2),
              "startup_seconds": rec["startup_seconds"], "renderer": info.get("renderer"), "headless": a.headless,
              "draft": a.draft, "engine_log": os.path.join(out_dir, "engine.log")}
    if video is not None:
        report["video"] = video
    with open(os.path.join(out_dir, "report.json"), "w", encoding="utf-8") as f:
        json.dump(report, f, indent=1, ensure_ascii=False)
    report["report"] = os.path.join(out_dir, "report.json")
    if a.quiet:
        report["steps"] = [r for r in results if not r.get("ok", True) or r.get("errors")]
    _print(report)
    return 0 if problems == 0 else 1
