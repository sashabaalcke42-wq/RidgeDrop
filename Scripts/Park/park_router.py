# Lays out a switchback trail on the hillside: walks across the slope at a set grade and turns at the edges
# of a corridor, the way trail builders bench a climbing or descending trail into a hill.
import math
import numpy as np
import park_terrain as T


def grad(H, x, y, e=8.0):
    gx = (T.sample(H, x + e, y) - T.sample(H, x - e, y)) / (2 * e)
    gy = (T.sample(H, x, y + e) - T.sample(H, x, y - e)) / (2 * e)
    return float(gx), float(gy)


def switchback(H, start, grade, xmin, xmax, stop_z=None, stop_y=None, side=1, step=1.0, turn_r=5.0,
               max_len=3000.0, wobble=0.0, seed=1, stop_heading=0):
    """grade < 0 descends, > 0 climbs. side picks which way across the slope it sets off (+1 = east)."""
    x, y = start
    pts = [(x, y)]
    L = 0.0
    rng = np.random.default_rng(seed)
    phase = rng.uniform(0, 6.28)
    while L < max_len:
        z = float(T.sample(H, x, y))
        if stop_z is not None and ((grade < 0 and z <= stop_z) or (grade > 0 and z >= stop_z)):
            if stop_heading == 0 or side == stop_heading:
                break
        if stop_y is not None and ((grade < 0 and y <= stop_y) or (grade > 0 and y >= stop_y)):
            break
        gx, gy = grad(H, x, y)
        S = math.hypot(gx, gy)
        up = (gx / S, gy / S) if S > 1e-6 else (0.0, 1.0)
        # Contour direction that heads east (side=+1) or west (side=-1).
        c = (up[1], -up[0])
        if c[0] * side < 0:
            c = (-c[0], -c[1])
        g = grade + wobble * math.sin(L / 37.0 + phase) * abs(grade)
        if S <= abs(g) * 1.05:
            # Ground too gentle for this grade: head straight down (or up) the slope, but keep going the same way.
            d = (up[0] * math.copysign(1, g), up[1] * math.copysign(1, g))
            if abs(g) > 0 and S < 0.02:
                d = (0.0, -1.0) if g < 0 else (0.0, 1.0)
            if not (xmin <= x + d[0] * step <= xmax):
                d = c
        else:
            s = g / S
            cth = math.sqrt(1 - s * s)
            d = (c[0] * cth + up[0] * s, c[1] * cth + up[1] * s)
        nx, ny = x + d[0] * step, y + d[1] * step
        if ((side > 0 and nx > xmax and d[0] > 0) or (side < 0 and nx < xmin and d[0] < 0)) and len(pts) > 2:
            # Hairpin: half circle of radius turn_r, turning downhill/uphill as the trail goes.
            gdir = (up[0] * math.copysign(1, grade), up[1] * math.copysign(1, grade))
            cx, cy = x + gdir[0] * turn_r, y + gdir[1] * turn_r
            a0 = math.atan2(y - cy, x - cx)
            # Turn so we head back the other way.
            cross = d[0] * gdir[1] - d[1] * gdir[0]
            sgn = 1 if cross > 0 else -1
            n = max(6, int(math.pi * turn_r / step))
            for i in range(1, n + 1):
                a = a0 + sgn * math.pi * i / n
                pts.append((cx + turn_r * math.cos(a), cy + turn_r * math.sin(a)))
            x, y = pts[-1]
            L += math.pi * turn_r
            side = -side
            continue
        x, y = nx, ny
        pts.append((x, y))
        L += step
    return pts


def simplify(pts, every=6.0):
    """Keep a point every `every` metres (and all hairpin points closer together)."""
    out = [pts[0]]
    acc = 0.0
    for i in range(1, len(pts)):
        acc += math.hypot(pts[i][0] - pts[i - 1][0], pts[i][1] - pts[i - 1][1])
        if acc >= every:
            out.append(pts[i])
            acc = 0.0
    if out[-1] != pts[-1]:
        out.append(pts[-1])
    return [(round(p[0], 1), round(p[1], 1)) for p in out]
