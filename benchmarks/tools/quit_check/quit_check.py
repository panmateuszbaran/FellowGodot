#!/usr/bin/env python3
"""FellowEngine milestone 468 (decision 0622): how long a game takes to end while its worker threads still have work.

    xvfb-run -a python3 quit_check.py --godot <editor build> [--cases pool,first_start,draw] [--runs 3] [--limit 60]

Each run is cold (an empty user data folder; Mesa's shader cache off). Prints the seconds from the game's last print to
the process's end; a run that does not end within the limit is ended and fails the check, as one with an error does. An
editor build prints as it goes; a release template's output comes when it ends, so its time reads 0. Python 3, no
packages. The project is copied to a temporary folder first."""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile
import threading
import time


def run(godot, case, limit):
    work = tempfile.mkdtemp(prefix="quit_check_")
    try:
        project = os.path.join(work, "project")
        shutil.copytree(os.path.join(os.path.dirname(os.path.abspath(__file__)), "project"), project,
                        ignore=shutil.ignore_patterns(".godot"))
        data = os.path.join(work, "data")
        os.makedirs(data)
        env = dict(os.environ, XDG_DATA_HOME=data, APPDATA=data, MESA_SHADER_CACHE_DISABLE="true",
                   __GL_SHADER_DISK_CACHE_PATH=data)
        cmd = [godot, "--path", project, "--resolution", "320x180", "--audio-driver", "Dummy"]
        if case == "pool":
            cmd.append("--headless")
        process = subprocess.Popen(cmd + ["--", "--case=" + case], env=env, stdout=subprocess.PIPE,
                                   stderr=subprocess.STDOUT, text=True, errors="replace")
        lines = []
        quit_at = [None]

        def read():
            for line in process.stdout:
                lines.append(line.rstrip())
                if line.startswith("QUIT"):
                    quit_at[0] = time.time()

        reader = threading.Thread(target=read, daemon=True)
        reader.start()
        start = time.time()
        while process.poll() is None:
            if quit_at[0] is not None and time.time() - quit_at[0] > limit or time.time() - start > 600 + limit:
                if os.name == "nt":  # the console wrapper's child too
                    subprocess.run(["taskkill", "/T", "/F", "/PID", str(process.pid)], capture_output=True)
                process.kill()
                process.wait()
                return None, lines
            time.sleep(0.05)
        end = time.time()
        reader.join(5)
        return end - (quit_at[0] or end), lines
    finally:
        shutil.rmtree(work, ignore_errors=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--godot", required=True)
    parser.add_argument("--cases", default="pool,first_start,draw")
    parser.add_argument("--runs", type=int, default=3)
    parser.add_argument("--limit", type=float, default=60)
    args = parser.parse_args()
    failed = 0
    for case in args.cases.split(","):
        for i in range(args.runs):
            seconds, lines = run(os.path.abspath(args.godot), case, args.limit)
            said = " ".join(line for line in lines if line.startswith(("QUIT", "DRAWN")))
            errors = [line for line in lines if "ERROR" in line]
            bad = seconds is None or bool(errors) or "QUIT" not in said
            bad = bad or (case == "draw" and ("DRAWN" not in said or said.endswith("lit=0")))
            failed += bad
            print("%-12s run %d: %s  %s%s" % (case, i + 1, "did not end" if seconds is None else "%.1f s" % seconds, said,
                                              "  FAILED " + "; ".join(errors[:3]) if bad else ""), flush=True)
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
