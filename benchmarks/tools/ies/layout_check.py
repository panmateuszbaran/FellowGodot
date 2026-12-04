#!/usr/bin/env python3
# FellowEngine's IES profile lab (milestone 315, decision 0467): FellowIESTexture's omni layout against the renderer's
# own path for an omni light's projector — the light shader's dual-paraboloid lookup (scene_forward_lights_inc.glsl,
# light_process_omni()) after the decal atlas's panorama-to-paraboloid copy (copy_to_fb.glsl, MODE_PANORAMA_TO_DP) —
# for random directions: the panorama texel the renderer reads for a direction against the one the texture bakes it
# into (fellow_ies_profile.cpp, texel_angles(): v = the angle from the light's -Y / 180, u = C / 360 - 0.25 with the
# plane C0 through +X and C90 through -Z). Prints the largest difference.
#   python3 benchmarks/tools/ies/layout_check.py
import math
import random


def lookup(d):
    # The light shader: the half by the sign of z, the paraboloid's coordinates, the half's place in the atlas rectangle.
    x, y, z = d
    half = 1 if z >= 0 else 0
    a = x / (1 + abs(z))
    b = y / (1 + abs(z))
    return a * 0.5 + 0.5, (half + b * 0.5 + 0.5) * 0.5


def copy(u, v):
    # The atlas's copy: the paraboloid's texel back to a direction, then to the panorama's coordinates.
    t = v * 2
    side_i = math.floor(t)
    fv = t - side_i
    side = side_i * 2 - 1
    nx, ny = u * 2 - 1, fv * 2 - 1
    nz = 0.5 - 0.5 * (nx * nx + ny * ny)
    nx, ny, nz = -side * nx, -side * ny, -side * nz
    n = math.sqrt(nx * nx + ny * ny + nz * nz)
    nx, ny, nz = nx / n, ny / n, nz / n
    sx = math.atan2(nx, nz)
    sy = math.acos(max(-1.0, min(1.0, ny)))
    if sx < 0:
        sx += 2 * math.pi
    pu, pv = sx / (2 * math.pi), sy / math.pi
    if side < 0:
        pu, pv = 1 - pu, 1 - pv
    return pu, pv


def baked(d):
    x, y, z = d
    vertical = math.degrees(math.acos(max(-1.0, min(1.0, -y))))
    horizontal = math.degrees(math.atan2(-z, x)) % 360.0  # the plane C through (cos C, 0, -sin C)
    return (horizontal / 360.0 - 0.25) % 1.0, vertical / 180.0


def main():
    random.seed(315)
    worst = 0.0
    for _ in range(100000):
        d = [random.gauss(0, 1) for _ in range(3)]
        n = math.sqrt(sum(c * c for c in d))
        d = [c / n for c in d]
        pu, pv = copy(*lookup(d))
        bu, bv = baked(d)
        du = min(abs(pu - bu), 1 - abs(pu - bu))
        if math.hypot(d[0], d[2]) > 0.05:  # (u means nothing at the poles)
            worst = max(worst, du)
        worst = max(worst, abs(pv - bv))
    print("LAYOUT omni: largest difference %.2e of the panorama" % worst)


if __name__ == "__main__":
    main()
