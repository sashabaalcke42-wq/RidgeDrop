# Places the bike park's vegetation and writes vegetation.json for make_bike_park.py.
# Run after park_design.py:  python park_vegetation.py <design folder>
#
# Rules:
# - Gullies (where the ground curves up on both sides) are wetter: denser, taller gums and ferns.
# - Ridges and the upper hill are drier: sparse gums, multi-stemmed mallee, more grass and wildflowers.
# - Steep rocky faces (over 35 degrees) get no trees.
# - Nothing grows on a riding line: every plant keeps its own distance from the nearest trail edge
#   (trees 2.5 m, shrubs 1.5 m, grass 0.5 m), and the hub buildings, car park and summit lookout stay clear.
import json, math, os, sys
import numpy as np

D = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), "..", "..", "SourceArt", "Park")
info = json.load(open(os.path.join(D, "trails.json")))
props = json.load(open(os.path.join(D, "props.json")))
H = np.load(os.path.join(D, "terrain.npy")).astype(np.float64)
HN = np.load(os.path.join(D, "natural.npy")).astype(np.float64)
TD = np.load(os.path.join(D, "trail_dist.npy")).astype(np.float64)
CELL, X0, Y0 = info["cell"], info["x0"], info["y0"]
NY, NX = H.shape
rng = np.random.default_rng(20261226)


def box_blur(a, r):
    """Mean over a (2r+1) square, edges clamped. Three passes approximate a Gaussian."""
    for _ in range(3):
        p = np.pad(a, r, mode="edge")
        c = p.cumsum(0).cumsum(1)
        c = np.pad(c, ((1, 0), (1, 0)))
        n = 2 * r + 1
        a = (c[n:, n:] - c[:-n, n:] - c[n:, :-n] + c[:-n, :-n]) / (n * n)
    return a


# Ground shape measures on the natural ground, smoothed over about 10 m.
S = box_blur(HN, 8)
gy, gx = np.gradient(H, CELL)
slope = np.degrees(np.arctan(np.hypot(gx, gy)))
lap = (np.roll(S, 1, 0) + np.roll(S, -1, 0) + np.roll(S, 1, 1) + np.roll(S, -1, 1) - 4 * S) / (CELL * CELL)
lap = box_blur(lap, 6)
k = 1.0 / max(1e-6, np.percentile(np.abs(lap), 95))
wet = np.clip(lap * k, 0, 1)  # gullies
dry = np.clip(-lap * k, 0, 1)  # ridges
elev = np.clip((H - H.min()) / (H.max() - H.min()), 0, 1)
dry = np.clip(dry + 0.5 * np.clip(elev - 0.6, 0, 1), 0, 1)

# Places nothing grows: hub buildings and gear, the car park, the summit lookout, the map edge.
blocked = np.zeros_like(H, dtype=bool)
yy, xx = np.mgrid[0:NY, 0:NX]
WX = X0 + xx * CELL
WY = Y0 + yy * CELL
RADIUS = dict(shelter=9, kiosk=7, toilets=6, maintenance_shed=8, carpark=0, trail_map=4, info_board=3, grade_legend=3,
              picnic_table=4, bench=3, water_fountain=3, bike_wash=5, repair_stand=4, bin=2, bike_rack=4, tools=4,
              spectator_seats=6, lookout_sign=4, car=0, wheelstop=0, fencepost=1.5)
for h in props["hub"]:
    r = RADIUS.get(h.get("kind"), 3)
    if r > 0:
        blocked |= (WX - h["x"]) ** 2 + (WY - h["y"]) ** 2 < r * r
blocked |= (WX > -68) & (WX < -14) & (WY > -264) & (WY < -232)  # car park and its fence
blocked |= (WX - 116) ** 2 + (WY - 166) ** 2 < 14 ** 2  # summit lookout pad
# The bike lift's line is cleared 7 m either side (no tree under the hanging bikes), and its stations 9 m round.
if "lift" in props:
    (ax, ay, _), (bx, by, _) = props["lift"]["bottom"], props["lift"]["top"]
    L2 = (bx - ax) ** 2 + (by - ay) ** 2
    f = np.clip(((WX - ax) * (bx - ax) + (WY - ay) * (by - ay)) / L2, 0.0, 1.0)
    dl2 = (WX - (ax + f * (bx - ax))) ** 2 + (WY - (ay + f * (by - ay))) ** 2
    blocked |= dl2 < 7.0 ** 2
    for (sx, sy) in ((ax, ay), (bx, by)):
        blocked |= (WX - sx) ** 2 + (WY - sy) ** 2 < 9.0 ** 2
hub = info["hub"]
in_hub = ((WX - hub[0]) / 100.0) ** 2 + ((WY - hub[1]) / 58.0) ** 2 < 1.0
edge = 3.0
blocked |= (WX < X0 + edge) | (WX > X0 + (NX - 1) * CELL - edge) | (WY < Y0 + edge) | (WY > Y0 + (NY - 1) * CELL - edge)


def sample(a, x, y):
    i = np.clip(((x - X0) / CELL).astype(int), 0, NX - 1)
    j = np.clip(((y - Y0) / CELL).astype(int), 0, NY - 1)
    return a[j, i]


def height(x, y):
    fx, fy = (x - X0) / CELL, (y - Y0) / CELL
    i0 = np.clip(np.floor(fx).astype(int), 0, NX - 2)
    j0 = np.clip(np.floor(fy).astype(int), 0, NY - 2)
    tx, ty = fx - i0, fy - j0
    return (H[j0, i0] * (1 - tx) * (1 - ty) + H[j0, i0 + 1] * tx * (1 - ty) + H[j0 + 1, i0] * (1 - tx) * ty
            + H[j0 + 1, i0 + 1] * tx * ty)


def scatter(per100, density, clear, max_slope, sink, scale, lean=0.0):
    """Jittered-grid scatter. per100 = most plants per 100 m2; density = 0..1 map of how many of those grow."""
    cell = 10.0 / math.sqrt(per100)
    xs = np.arange(X0 + edge, X0 + (NX - 1) * CELL - edge, cell)
    ys = np.arange(Y0 + edge, Y0 + (NY - 1) * CELL - edge, cell)
    gx_, gy_ = np.meshgrid(xs, ys)
    x = (gx_ + rng.uniform(0, cell, gx_.shape)).ravel()
    y = (gy_ + rng.uniform(0, cell, gy_.shape)).ravel()
    keep = rng.uniform(0, 1, x.shape) < sample(density, x, y)
    keep &= sample(TD, x, y) > clear
    keep &= sample(slope, x, y) < max_slope
    keep &= ~sample(blocked, x, y)
    x, y = x[keep], y[keep]
    z = height(x, y) - sink
    yaw = rng.uniform(0, 360, x.shape)
    s = rng.uniform(scale[0], scale[1], x.shape)
    tilt = rng.uniform(-lean, lean, x.shape) if lean else np.zeros_like(x)
    return np.stack([x, y, z, yaw, s, tilt], 1)


hubf = np.where(in_hub, 0.12, 1.0)  # a few shade trees around the hub, not a forest
woods = np.clip(0.35 + 0.9 * wet - 0.45 * dry, 0.05, 1.0) * hubf
out = {}
out["SM_Veg_GumRed"] = scatter(1.0, woods * np.clip(1.2 - elev, 0.2, 1.0), 2.5, 32, 0.3, (0.65, 1.25), lean=4)
out["SM_Veg_GumString"] = scatter(0.8, woods * np.clip(0.3 + elev, 0.3, 1.0), 2.5, 34, 0.3, (0.7, 1.2), lean=3)
out["SM_Veg_Mallee"] = scatter(0.8, np.clip(0.1 + 0.9 * dry, 0, 1) * hubf, 2.0, 36, 0.1, (0.7, 1.3))
out["SM_Veg_Wattle"] = scatter(1.6, np.clip(0.25 + 0.5 * wet, 0, 1) * hubf, 1.5, 38, 0.05, (0.6, 1.3))
out["SM_Veg_Tussock"] = scatter(14.0, np.clip(0.75 - 0.4 * wet + 0.2 * dry, 0, 1) * np.where(in_hub, 0.25, 1.0),
                                0.5, 45, 0.03, (0.7, 1.5))
out["SM_Veg_Fern"] = scatter(10.0, np.clip(wet * 1.4 - 0.25, 0, 1) * hubf, 0.6, 30, 0.03, (0.7, 1.4))
out["SM_Veg_Flowers"] = scatter(4.0, np.clip(0.6 - 0.8 * wet, 0, 1) * np.clip(1.0 - woods, 0.2, 1.0), 0.4, 35, 0.0,
                                (0.8, 1.4))
out["SM_Veg_Branch"] = scatter(0.25, woods, 1.5, 30, 0.05, (0.6, 1.4))
out["SM_Veg_Stump"] = scatter(0.08, woods, 2.0, 30, 0.05, (0.7, 1.3))

# Leaf litter and bark strips under the gums.
trees = np.concatenate([out["SM_Veg_GumRed"], out["SM_Veg_GumString"]])
lit = []
for t in trees:
    for _ in range(2):
        a, r = rng.uniform(0, 2 * math.pi), rng.uniform(0.8, 5.0)
        lit.append((t[0] + math.cos(a) * r, t[1] + math.sin(a) * r))
lit = np.array(lit)
keep = (sample(TD, lit[:, 0], lit[:, 1]) > 0.3) & ~sample(blocked, lit[:, 0], lit[:, 1])
lit = lit[keep]
out["SM_Veg_Litter"] = np.stack([lit[:, 0], lit[:, 1], height(lit[:, 0], lit[:, 1]) - 0.01,
                                 rng.uniform(0, 360, len(lit)), rng.uniform(0.7, 1.4, len(lit)), np.zeros(len(lit))], 1)

# How far each kind is drawn, in metres (small plants fade out sooner).
CULL = dict(SM_Veg_GumRed=0, SM_Veg_GumString=0, SM_Veg_Mallee=600, SM_Veg_Wattle=400, SM_Veg_Tussock=120,
            SM_Veg_Fern=150, SM_Veg_Flowers=90, SM_Veg_Branch=200, SM_Veg_Stump=200, SM_Veg_Litter=100)
res = {name: dict(cull=CULL[name], instances=np.round(a, 2).tolist()) for name, a in out.items()}
json.dump(res, open(os.path.join(D, "vegetation.json"), "w"))
for name, a in out.items():
    print(f"{name}: {len(a)}")
print("closest tree to a trail edge: %.1f m" % sample(TD, trees[:, 0], trees[:, 1]).min())
