#!/usr/bin/env python3
"""Runs a Godot command many times, arms interleaved, each run under a timeout, and sorts the runs into ok, lost (the
device lost or a crash report in its log), hung (killed at the timeout) or a non-zero exit — for a fault that comes in
some runs only (decision 0436: the brazier's rain view lost the GPU in about a third of its runs).

  repeat_runs.py --godot <editor or template> --out <dir> --runs 8 [--timeout 60] \
      --arm "sized=--chandelier_size=0.84" --arm "point=" -- <Godot arguments, the user arguments after their own -->

Each arm's arguments (split on spaces) are added at the end of the command, and --out=<dir>/<arm><n> after them (for
climb_look.gd and the other look tools). results.json in --out holds every run; the last line printed sums them up."""
import argparse, json, os, shlex, subprocess, sys, time

LOST = ("print_lost_device_info", "lost_device", "crash report", "CrashHandlerException")


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--godot", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--runs", type=int, default=6)
    ap.add_argument("--timeout", type=float, default=180.0)
    ap.add_argument("--pause", type=float, default=5.0, help="seconds between runs")
    ap.add_argument("--arm", action="append", default=[], help="name=extra arguments")
    ap.add_argument("rest", nargs=argparse.REMAINDER)
    a = ap.parse_args()
    rest = a.rest[1:] if a.rest[:1] == ["--"] else a.rest
    arms = {}
    for spec in a.arm or ["base="]:
        name, _, extra = spec.partition("=")
        arms[name] = shlex.split(extra)
    os.makedirs(a.out, exist_ok=True)
    results = []
    for r in range(a.runs):
        for name, extra in arms.items():
            tag = "%s%d" % (name, r)
            log = os.path.join(a.out, tag + ".log")
            t0 = time.time()
            with open(log, "w", encoding="utf-8", errors="replace") as f:
                p = subprocess.Popen([a.godot] + rest + extra + ["--out=" + os.path.join(a.out, tag)], stdout=f, stderr=subprocess.STDOUT)
                try:
                    rc = p.wait(timeout=a.timeout)
                    state = "ok" if rc == 0 else "rc%d" % rc
                except subprocess.TimeoutExpired:
                    p.kill()
                    p.wait()
                    state = "hung"
            text = open(log, encoding="utf-8", errors="replace").read()
            if any(s in text for s in LOST):
                state = "hung+lost" if state == "hung" else "lost"
            res = {"run": tag, "arm": name, "state": state, "seconds": round(time.time() - t0, 1)}
            results.append(res)
            print(json.dumps(res), flush=True)
            with open(os.path.join(a.out, "results.json"), "w") as f:
                json.dump(results, f, indent=1)
            time.sleep(a.pause)
    summary = {}
    for res in results:
        s = summary.setdefault(res["arm"], {})
        s[res["state"]] = s.get(res["state"], 0) + 1
    print("SUMMARY", json.dumps(summary), flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
