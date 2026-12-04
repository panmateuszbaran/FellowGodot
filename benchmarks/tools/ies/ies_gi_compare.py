#!/usr/bin/env python3
# FellowEngine's IES profile lab (milestone 317, decision 0469): ies_gi.gd's pictures against the one without the
# profile. The profile is half its peak under the light's plane, where every surface is: a picture whose GI follows the
# profile is half the one without it everywhere (0.503 in 8-bit sRGB); one whose GI does not (stock's) is half where the
# light is direct and more where the bounces are.
#   python3 benchmarks/tools/ies/ies_gi_compare.py <none.png> <off.png> <on.png>
import sys

from PIL import Image


def linear(c):
    c /= 255.0
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def load(path):
    im = Image.open(path).convert("RGB")
    lut = [linear(float(i)) for i in range(256)]
    data = im.get_flattened_data() if hasattr(im, "get_flattened_data") else im.getdata()
    return im.size, [lut[p[1]] for p in data]  # (green)


def stats(base, other):
    peak = max(base)
    ratios = sorted(o / b for b, o in zip(base, other) if b >= 0.02 * peak and b < 0.98)
    n = len(ratios)
    if n == 0:
        return "no pixels"
    mean = sum(ratios) / n
    return "pixels=%d mean=%.4f p5=%.4f p50=%.4f p95=%.4f" % (n, mean, ratios[int(n * 0.05)], ratios[n // 2], ratios[int(n * 0.95)])


def main():
    if len(sys.argv) != 4:
        print(__doc__ if __doc__ else "usage: ies_gi_compare.py <none.png> <off.png> <on.png>")
        sys.exit(1)
    _, none = load(sys.argv[1])
    _, off = load(sys.argv[2])
    _, on = load(sys.argv[3])
    print("peak without the profile %.3f" % max(none))
    print("off / none: " + stats(none, off))
    print("on / none:  " + stats(none, on))


if __name__ == "__main__":
    main()
