#!/usr/bin/env python3
"""FellowEngine's agent toolkit as an MCP server (milestone 337): the toolkit's commands as tools an MCP client
(Claude Code, Claude Desktop, other agents) calls directly. Standard library only; MCP over stdio (one JSON-RPC message
per line).

  game_start       launch a project's scene, stepped: the game advances only while a tool asks for time
  game_eval        run GDScript in the game (`scene` is the running scene; an expression's value, or statements)
  game_input       press keys and input actions, click, type (a tap, held for seconds, or down/up)
  game_wait        advance the game by seconds of game time or frames
  game_screenshot  a picture of the game, returned as an image
  game_tree        the scene's nodes: class, position or rect, visibility, text, script
  game_reload      the scene and its scripts read again from the disk, after editing them
  game_stop        quit the game
  project_check    every scene and script of a project loaded and run a few frames: errors with file and line
  scene_capture    a scene rendered from its camera or framed views, returned as images
  class_reference  a class's reference (members, methods, signals), or a search of the reference

Every game_* answer carries the errors and printed lines since the previous one. The engine: $FELLOW_GODOT or the
newest bin/godot.* of this repository. A client's configuration (`fellow_agent.py init --mcp` writes it into a game
project as .mcp.json):

  {"mcpServers": {"fellow": {"command": "python3", "args": ["<repo>/tools/fellow_agent/fellow_mcp.py"],
                             "env": {"FELLOW_GODOT": "<an editor build>"}}}}
"""

import base64
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import fellow_live  # noqa: E402
from fellow_agent import find_godot  # noqa: E402

PROTOCOL = "2025-06-18"
SESSION = f"mcp-{os.getpid()}"
TOOLKIT = os.path.join(HERE, "fellow_agent.py")

INSTRUCTIONS = """FellowEngine (a Godot 4.7 fork) games: start one with game_start, then drive it — game_eval reads and
changes anything in it (GDScript; `scene` is the running scene's root node, e.g. `scene.player.position`), game_input
presses keys, game_wait advances time, game_screenshot shows it. The game is stepped: it advances only during
game_wait, a held key, an `await wait(s)` in game_eval, so state does not change between calls. Every answer lists the
errors (file, line, message) and printed lines since the previous call. After editing the game's scripts or scenes,
game_reload. Without a GPU, game_start with draft: true for pictures 2-3x faster."""


def _schema(props, required=()):
    return {"type": "object", "properties": props, "required": list(required), "additionalProperties": False}


TOOLS = [
    {"name": "game_start", "description": "Launch a project's scene (default: its main scene) as a stepped game. Stops a game this server started before.",
     "inputSchema": _schema({
         "project": {"type": "string", "description": "the project's directory (with project.godot)"},
         "scene": {"type": "string", "description": "res:// scene; default: the project's main scene"},
         "draft": {"type": "boolean", "description": "draft pictures: SDFGI, volumetric fog, SSAO, SSIL, SSR, MSAA, TAA off (2-3x faster without a GPU)"},
         "headless": {"type": "boolean", "description": "no renderer: logic only, no screenshots, fastest"},
         "realtime": {"type": "boolean", "description": "the game runs on its own, every frame drawn (on a GPU, for watching)"},
         "size": {"type": "string", "description": "window size, default 1280x720"},
         "renderer": {"type": "string", "enum": ["forward_plus", "mobile", "gl_compatibility"]}}, ["project"])},
    {"name": "game_eval", "description": "Run GDScript in the game and return its value. A single expression returns its value (`scene.player.position`); statements run as a function body (`return x` for a value). Available: scene (the running scene's root), tree (SceneTree), root (the window), node(path), await wait(seconds), await frames(n).",
     "inputSchema": _schema({"code": {"type": "string"}}, ["code"])},
    {"name": "game_input", "description": "Input to the game: a key (Godot's names: W, Space, Enter, Shift, Left, Escape, F1, Ctrl+S), an input action of the project, a click at window coordinates, a mouse move, or typed text. A tap by default; hold (seconds) presses, advances the game, releases; down true/false presses or releases only.",
     "inputSchema": _schema({
         "key": {"type": "string"}, "action": {"type": "string"},
         "click": {"type": "array", "items": {"type": "number"}, "minItems": 2, "maxItems": 2},
         "button": {"type": "string", "enum": ["left", "right", "middle"]},
         "move": {"type": "array", "items": {"type": "number"}, "minItems": 2, "maxItems": 2},
         "text": {"type": "string"}, "hold": {"type": "number"}, "down": {"type": "boolean"}})},
    {"name": "game_wait", "description": "Advance the game: seconds of game time (default 1), or a number of frames.",
     "inputSchema": _schema({"seconds": {"type": "number"}, "frames": {"type": "integer"}})},
    {"name": "game_screenshot", "description": "A picture of the game as it is now (its time stands still while the picture settles).",
     "inputSchema": _schema({"max_width": {"type": "integer", "description": "scale down to this width (default 1024)"},
                             "settle": {"type": "integer", "description": "frames drawn before the picture (default 4, 1 in a draft)"},
                             "path": {"type": "string", "description": "also keep the PNG here"}})},
    {"name": "game_tree", "description": "The running scene's nodes (or a node's): name, class, position (3D, global) or rect (UI), visibility, text, script.",
     "inputSchema": _schema({"node": {"type": "string", "description": "a path from the scene's root; default the root"},
                             "depth": {"type": "integer"}, "max": {"type": "integer"}})},
    {"name": "game_reload", "description": "Read the scene and its scripts again from the disk (after editing them) and restart the scene.",
     "inputSchema": _schema({})},
    {"name": "game_stop", "description": "Quit the game.", "inputSchema": _schema({})},
    {"name": "project_check", "description": "Load every scene and script of a project, run each scene 5 frames: the errors with file, line and script backtrace, and the nodes' configuration warnings.",
     "inputSchema": _schema({"project": {"type": "string"}, "scenes": {"type": "string", "description": "comma-separated res:// scenes; default all"}}, ["project"])},
    {"name": "scene_capture", "description": "Render a scene (a fresh instance, not the running game) from its camera or from framed views (iso, front, back, left, right, top); returns the pictures.",
     "inputSchema": _schema({"project": {"type": "string"}, "scene": {"type": "string"},
                             "views": {"type": "string", "description": "auto (default), or e.g. iso,top,front"},
                             "draft": {"type": "boolean"}, "size": {"type": "string"}}, ["project", "scene"])},
    {"name": "class_reference", "description": "FellowEngine's and Godot's class reference: a class's members, methods, signals and constants, or a search of names.",
     "inputSchema": _schema({"class_name": {"type": "string"}, "search": {"type": "string"}})},
]


def _text(obj):
    return {"type": "text", "text": obj if isinstance(obj, str) else json.dumps(obj, ensure_ascii=False, indent=1)}


def _image(path):
    with open(path, "rb") as f:
        return {"type": "image", "data": base64.b64encode(f.read()).decode("ascii"), "mimeType": "image/png"}


def _game(req):
    _, client = fellow_live.connect(SESSION)
    try:
        return client.request(**req)
    finally:
        client.close()


def _toolkit(args, timeout=900):
    env = dict(os.environ)
    godot = find_godot(None)
    if godot:
        env["FELLOW_GODOT"] = godot
    p = subprocess.run([sys.executable, TOOLKIT] + args, stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=timeout, env=env)
    out = p.stdout.decode("utf-8", errors="replace")
    try:
        return json.loads(out), p.returncode
    except ValueError:
        return {"ok": p.returncode == 0, "output": out[-6000:], "stderr": p.stderr.decode("utf-8", errors="replace")[-2000:]}, p.returncode


def call_tool(name, a):
    """Returns (content, is_error)."""
    if name == "game_start":
        godot = find_godot(None)
        if not godot:
            return [_text("no engine binary: set FELLOW_GODOT in the server's environment")], True
        rec = fellow_live.start(godot, a["project"], a.get("scene"), SESSION, stepped=not a.get("realtime", False),
                                draft=a.get("draft", False), size=a.get("size", "1280x720"),
                                headless=a.get("headless", False), renderer=a.get("renderer"))
        info = _game({"cmd": "ping"})
        info["startup_seconds"] = rec["startup_seconds"]
        info["log"] = rec["log"]
        return [_text(info)], False
    if name == "game_eval":
        ans = _game({"cmd": "eval", "code": a["code"]})
        return [_text(ans)], fellow_live.failed(ans)
    if name == "game_input":
        req = {"cmd": "input"}
        req.update({k: v for k, v in a.items() if k in ("key", "action", "click", "button", "move", "text", "hold", "down")})
        ans = _game(req)
        return [_text(ans)], fellow_live.failed(ans)
    if name == "game_wait":
        ans = _game({"cmd": "wait", "frames": a["frames"]} if "frames" in a else {"cmd": "wait", "seconds": a.get("seconds", 1.0)})
        return [_text(ans)], fellow_live.failed(ans)
    if name == "game_screenshot":
        req = {"cmd": "screenshot", "max_width": a.get("max_width", 1024)}
        if a.get("settle") is not None:
            req["settle"] = a["settle"]
        if a.get("path"):
            req["path"] = os.path.abspath(a["path"])
        ans = _game(req)
        content = [_text(ans)]
        if ans.get("ok") and ans.get("path"):
            content.append(_image(ans["path"]))
        return content, fellow_live.failed(ans)
    if name == "game_tree":
        ans = _game({"cmd": "tree", "node": a.get("node", ""), "depth": a.get("depth", 3), "max": a.get("max", 200)})
        return [_text(ans)], fellow_live.failed(ans)
    if name == "game_reload":
        ans = _game({"cmd": "reload"})
        return [_text(ans)], fellow_live.failed(ans)
    if name == "game_stop":
        return [_text({"ok": fellow_live.stop(SESSION)})], False
    if name == "project_check":
        r, rc = _toolkit(["check", "--project", a["project"]] + (["--scenes", a["scenes"]] if a.get("scenes") else []))
        return [_text(r)], rc != 0
    if name == "scene_capture":
        args = ["capture", "--project", a["project"], "--scene", a["scene"], "--views", a.get("views", "auto"), "--quiet",
                "--size", a.get("size", "1280x720")] + (["--draft"] if a.get("draft") else [])
        r, rc = _toolkit(args)
        content = [_text(r)]
        imgs = r.get("images") or []
        if len(imgs) > 1:
            sheet = os.path.join(os.path.dirname(imgs[0]), "sheet.png")
            imgs = [sheet] if os.path.exists(sheet) else imgs[:4]
        for p in imgs:
            if p and os.path.exists(p):
                content.append(_image(p))
        return content, rc != 0
    if name == "class_reference":
        args = ["api", a["class_name"]] if a.get("class_name") else ["api", "--search", a.get("search", "")]
        p = subprocess.run([sys.executable, TOOLKIT] + args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=60)
        return [_text(p.stdout.decode("utf-8", errors="replace")[:30000])], p.returncode != 0
    return [_text(f"no tool {name}")], True


def _reply(mid, result=None, error=None):
    msg = {"jsonrpc": "2.0", "id": mid}
    if error is not None:
        msg["error"] = error
    else:
        msg["result"] = result
    sys.stdout.write(json.dumps(msg, ensure_ascii=False) + "\n")
    sys.stdout.flush()


def main():
    # MCP's messages are UTF-8, one per line: not the console's code page, no CRLF (Windows).
    sys.stdin.reconfigure(encoding="utf-8")
    sys.stdout.reconfigure(encoding="utf-8", newline="\n")
    for line in sys.stdin:
        line = line.strip()
        if not line:
            continue
        try:
            msg = json.loads(line)
        except ValueError:
            _reply(None, error={"code": -32700, "message": "parse error"})
            continue
        method = msg.get("method")
        mid = msg.get("id")
        if mid is None:
            continue  # a notification (notifications/initialized, cancelled): nothing to answer
        try:
            if method == "initialize":
                asked = (msg.get("params") or {}).get("protocolVersion", PROTOCOL)
                _reply(mid, {"protocolVersion": asked if asked in ("2024-11-05", "2025-03-26", "2025-06-18") else PROTOCOL,
                             "capabilities": {"tools": {"listChanged": False}},
                             "serverInfo": {"name": "fellow", "version": "337"}, "instructions": INSTRUCTIONS})
            elif method == "ping":
                _reply(mid, {})
            elif method == "tools/list":
                _reply(mid, {"tools": TOOLS})
            elif method == "tools/call":
                p = msg.get("params") or {}
                try:
                    content, is_error = call_tool(p.get("name"), p.get("arguments") or {})
                except fellow_live.LiveError as e:
                    content, is_error = [_text(str(e))], True
                except (KeyError, TypeError, ValueError) as e:
                    content, is_error = [_text(f"bad arguments: {e}")], True
                except subprocess.TimeoutExpired:
                    content, is_error = [_text("the toolkit timed out")], True
                _reply(mid, {"content": content, "isError": is_error})
            else:
                _reply(mid, error={"code": -32601, "message": f"no method {method}"})
        except Exception as e:  # keep serving: one failing call must not end the session
            _reply(mid, error={"code": -32603, "message": f"{type(e).__name__}: {e}"})
    fellow_live.stop(SESSION)


if __name__ == "__main__":
    main()
