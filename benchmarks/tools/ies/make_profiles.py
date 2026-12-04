#!/usr/bin/env python3
# FellowEngine's IES profile lab (milestone 315, decision 0467): writes the lab's synthetic IESNA LM-63 profiles (each
# from a formula, so a picture can be checked against it) into profiles/, and the regression suite's into
# tools/fellow_regression/project/ies/.
#   python3 benchmarks/tools/ies/make_profiles.py
#   python3 benchmarks/tools/ies/make_profiles.py --check <name> <dump>: ies_check.gd --dump=1's values of the profile
#   <name> (downlight, asym_full, bilateral, quadrant) against its formula (max error as a share of the peak)
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", "..", ".."))


def taper(g, a, b):
    # 1 below a degrees, 0 above b, a cosine between.
    if g <= a:
        return 1.0
    if g >= b:
        return 0.0
    return 0.5 + 0.5 * math.cos(math.pi * (g - a) / (b - a))


def downlight(g, c):
    return 1000.0 * taper(g, 25.0, 35.0) + 40.0 * taper(g, 55.0, 70.0)


def asym_full(g, c):
    return (500.0 + 400.0 * math.cos(math.radians(g))) * (0.55 + 0.45 * math.sin(math.radians(c)))


def bilateral(g, c):
    return 1000.0 * max(0.0, math.cos(math.radians(g))) ** 0.5 * (0.5 + 0.5 * math.cos(math.radians(c))) * taper(g, 70.0, 89.0)


def quadrant(g, c):
    return 1000.0 * (0.3 + 0.7 * math.cos(math.radians(c)) ** 2) * taper(g, 40.0, 75.0)


def scallop(g, c):
    down = 200.0 * taper(g, 30.0, 44.0) + 1800.0 * math.exp(-(((g - 26.0) / 8.0) ** 2)) * taper(g, 36.0, 44.0)
    up = 60.0 * taper(180.0 - g, 50.0, 85.0)
    return down + up


def wallwash(g, c):
    # An asymmetric wall-washer: thrown towards C0 (its +X), little behind it; the asymmetry growing from none at the
    # nadir (one direction, one intensity: the planes meet there).
    toward = 0.5 + 0.5 * math.cos(math.radians(c))
    s = math.sin(math.radians(min(g, 90.0)))
    asym = 1.0 + (0.15 + 0.85 * toward ** 3 - 1.0) * s
    return 1500.0 * taper(g, 50.0, 80.0) * asym * (0.4 + 0.6 * s ** 0.7)


def write(path, fn, vertical, horizontal, header="IESNA:LM-63-2002", tilt=None, commas=False, multiplier=1.0, lines_of=10):
    out = [header, "[TEST] FellowEngine synthetic profile", "[MANUFAC] FellowEngine", "[LUMINAIRE] %s" % os.path.basename(path)]
    if tilt:
        out.append("TILT=INCLUDE")
        out.extend(tilt)
    else:
        out.append("TILT=NONE")
    out.append("1 1000 %g %d %d 1 2 0.1 0.1 0.05" % (multiplier, len(vertical), len(horizontal)))
    out.append("1.0 1.0 20")
    sep = ", " if commas else " "

    def rows(values):
        for i in range(0, len(values), lines_of):
            out.append(sep.join("%g" % v for v in values[i:i + lines_of]))

    rows(vertical)
    rows(horizontal)
    for c in horizontal:
        rows([round(fn(g, c) / multiplier, 3) for g in vertical])
    with open(path, "w") as f:
        f.write("\r\n".join(out) + "\r\n")


def frange(a, b, step):
    n = int(round((b - a) / step))
    return [a + i * step for i in range(n + 1)]


def main():
    lab = os.path.join(HERE, "profiles")
    reg = os.path.join(ROOT, "tools", "fellow_regression", "project", "ies")
    os.makedirs(lab, exist_ok=True)
    os.makedirs(reg, exist_ok=True)
    write(os.path.join(lab, "downlight.ies"), downlight, frange(0, 90, 2.5), [0.0])
    write(os.path.join(lab, "asym_full.ies"), asym_full, frange(0, 180, 5), frange(0, 360, 15))
    write(os.path.join(lab, "bilateral.ies"), bilateral, frange(0, 90, 5), frange(0, 180, 10), header="IESNA:LM-63-1995", commas=True, multiplier=2.0)
    write(os.path.join(lab, "quadrant.ies"), quadrant, frange(0, 90, 5), frange(0, 90, 10), header="IESNA91", tilt=["1", "3", "0 45 90", "1.0 0.95 0.9"])
    write(os.path.join(reg, "scallop.ies"), scallop, frange(0, 180, 2), [0.0])
    write(os.path.join(reg, "wallwash.ies"), wallwash, frange(0, 90, 2.5), frange(0, 180, 10))


def check(name, dump):
    fn = {"downlight": downlight, "asym_full": asym_full, "bilateral": bilateral, "quadrant": quadrant}[name]
    rows = []
    with open(dump) as f:
        for line in f:
            if line.startswith("DUMP "):
                g, c, v = (float(x) for x in line.split()[1:4])
                rows.append((g, c, v))
    peak = max(fn(g, c) for g, c, _ in rows)
    vmax_ok = 90.0 if name in ("downlight", "bilateral", "quadrant") else 180.0
    worst = 0.0
    for g, c, v in rows:
        want = fn(g, c) if g <= vmax_ok else 0.0
        worst = max(worst, abs(v - want) / peak)
    print("CHECK %s values=%d worst=%.4f of the peak" % (name, len(rows), worst))


if __name__ == "__main__":
    if len(sys.argv) == 4 and sys.argv[1] == "--check":
        check(sys.argv[2], sys.argv[3])
    else:
        main()
