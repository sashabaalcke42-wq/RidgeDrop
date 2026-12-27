# Ridge Drop bike park: the natural ground, before any trail is cut in.
# Park coordinates are metres: +X east, +Y north, +Z up. The park is 720 m x 640 m.
# Pure numpy so it runs anywhere (plain Python, Blender's Python, Unreal's Python).
import numpy as np

X0, X1 = -360.0, 360.0
Y0, Y1 = -320.0, 320.0
CELL = 1.0  # terrain grid spacing, metres

HUB = (0.0, -225.0)       # centre of the trailhead hub
HUB_Z = 4.0               # hub ground height
SUMMIT = (60.0, 185.0)    # top of the main hill


def _hash(ix, iy, seed):
    h = (ix * 374761393 + iy * 668265263 + seed * 2147483647) & 0xFFFFFFFF
    h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((h ^ (h >> 16)) & 0xFFFF) / 65535.0


def value_noise(x, y, scale, seed):
    """Smooth value noise in -1..1, with features about `scale` metres across."""
    u, v = x / scale, y / scale
    ix, iy = np.floor(u).astype(np.int64), np.floor(v).astype(np.int64)
    fx, fy = u - ix, v - iy
    sx, sy = fx * fx * fx * (fx * (fx * 6 - 15) + 10), fy * fy * fy * (fy * (fy * 6 - 15) + 10)
    a = _hash(ix, iy, seed)
    b = _hash(ix + 1, iy, seed)
    c = _hash(ix, iy + 1, seed)
    d = _hash(ix + 1, iy + 1, seed)
    return (a + (b - a) * sx + (c - a) * sy + (a - b - c + d) * sx * sy) * 2.0 - 1.0


def fbm(x, y, scale, octaves, seed, gain=0.5):
    total, amp, norm = 0.0, 1.0, 0.0
    for o in range(octaves):
        total = total + amp * value_noise(x, y, scale / (2 ** o), seed + o * 17)
        norm += amp
        amp *= gain
    return total / norm


def seg_dist(x, y, a, b):
    """Distance from points to the segment a-b, and how far along it (0..1)."""
    ax, ay = a
    bx, by = b
    dx, dy = bx - ax, by - ay
    t = np.clip(((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy), 0.0, 1.0)
    return np.hypot(x - (ax + t * dx), y - (ay + t * dy)), t


def poly_dist(x, y, pts):
    best = np.full(np.shape(x), 1e9)
    bt = np.zeros(np.shape(x))
    total = sum(np.hypot(pts[i + 1][0] - pts[i][0], pts[i + 1][1] - pts[i][1]) for i in range(len(pts) - 1))
    run = 0.0
    for i in range(len(pts) - 1):
        d, t = seg_dist(x, y, pts[i], pts[i + 1])
        L = np.hypot(pts[i + 1][0] - pts[i][0], pts[i + 1][1] - pts[i][1])
        m = d < best
        best = np.where(m, d, best)
        bt = np.where(m, (run + t * L) / total, bt)
        run += L
    return best, bt


def natural_height(x, y):
    """Height of the untouched ground at x, y (arrays), in metres."""
    # Domain warp so ridges and gullies wander instead of running dead straight.
    wx = x + 18.0 * fbm(x, y, 140.0, 3, 11)
    wy = y + 18.0 * fbm(x, y, 140.0, 3, 23)

    # Gentle fall of the whole block towards the south (the hub side).
    z = 0.02 * (wy - Y0) + 0.006 * (wx - X0)

    # The main hill: a broad cone with a rounded top and a long, even south face, slightly lopsided.
    dx, dy = wx - SUMMIT[0], wy - SUMMIT[1]
    sx = np.where(dx < 0, 1.0, 0.9)
    sy = np.where(dy < 0, 1.0, 0.75)
    r = np.sqrt((dx * sx) ** 2 + (dy * sy) ** 2 + 45.0 ** 2) - 45.0
    cone = np.clip(1.0 - r / 410.0, 0.0, 1.0)
    z = z + 100.0 * cone ** 1.45

    # Ridgelines running off the summit: west, east, and two low spurs.
    for pts, h, w in (
        ([(40, 165), (-90, 95), (-230, 20), (-340, -30)], 20.0, 40.0),
        ([(85, 170), (190, 130), (290, 75), (360, 40)], 22.0, 36.0),
        ([(-150, 40), (-140, -60), (-95, -140)], 7.0, 26.0),
        ([(250, 85), (285, -20), (300, -120)], 9.0, 24.0),
    ):
        d, t = poly_dist(wx, wy, pts)
        taper = np.clip(t / 0.12, 0.0, 1.0) * (1.0 - 0.7 * t)
        z = z + h * taper * np.exp(-(d / w) ** 2)

    # Gullies: drainage lines cut down the slopes, deeper where the ground is higher.
    base = z.copy()
    for pts, depth, w in (
        ([(135, 135), (150, 40), (160, -60), (140, -170), (120, -300)], 6.0, 11.0),
        ([(-40, 120), (-80, 20), (-110, -90), (-150, -230), (-170, -320)], 5.0, 10.0),
        ([(230, 40), (215, -50), (205, -130)], 3.0, 8.0),
        ([(-200, 0), (-240, -120), (-260, -260)], 3.0, 9.0),
    ):
        d, t = poly_dist(wx, wy, pts)
        z = z - depth * np.clip(base / 35.0, 0.25, 1.0) * np.exp(-(d / w) ** 2)

    # Rolling ground and small mounds.
    z = z + 3.2 * fbm(wx, wy, 90.0, 4, 101)
    z = z + 0.6 * fbm(x, y, 14.0, 3, 202)

    # Rocky outcrops: ridged noise that only shows on the upper slopes.
    rid = 1.0 - np.abs(fbm(x, y, 35.0, 3, 303))
    upper = np.clip((z - 35.0) / 40.0, 0.0, 1.0)
    z = z + 3.0 * upper * np.clip(rid - 0.72, 0.0, 1.0) / 0.28

    # Flat ground for the hub and car park, blended in.
    hd = np.hypot((x - HUB[0]) / 105.0, (y - HUB[1]) / 62.0)
    k = np.clip((hd - 0.7) / 0.9, 0.0, 1.0)
    k = k * k * (3 - 2 * k)
    z = HUB_Z + (z - HUB_Z) * k
    return z


def grid():
    xs = np.arange(X0, X1 + CELL * 0.5, CELL)
    ys = np.arange(Y0, Y1 + CELL * 0.5, CELL)
    gx, gy = np.meshgrid(xs, ys)  # [row = y, col = x]
    return xs, ys, gx, gy


def sample(H, x, y):
    """Bilinear lookup in a grid made by grid()."""
    fx = (np.asarray(x) - X0) / CELL
    fy = (np.asarray(y) - Y0) / CELL
    ix = np.clip(np.floor(fx).astype(int), 0, H.shape[1] - 2)
    iy = np.clip(np.floor(fy).astype(int), 0, H.shape[0] - 2)
    tx, ty = np.clip(fx - ix, 0, 1), np.clip(fy - iy, 0, 1)
    a = H[iy, ix]
    b = H[iy, ix + 1]
    c = H[iy + 1, ix]
    d = H[iy + 1, ix + 1]
    return a * (1 - tx) * (1 - ty) + b * tx * (1 - ty) + c * (1 - tx) * ty + d * tx * ty
