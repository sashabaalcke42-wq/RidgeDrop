# Ridge Drop bike park designer. Run with plain Python 3 (needs numpy and Pillow):
#     python park_design.py <output folder>
# Writes: terrain.npy (carved ground, 0.5 m grid), trails.json (every trail every 0.25 m), props.json (rocks,
# roots, signs, bridges...), park_map.png (top-down check map) and report.txt (grades and checks per trail).
import json, math, os, sys
import numpy as np
import park_terrain as T
import park_trails as P
import park_router as R
import park_features as F

OUT = sys.argv[1] if len(sys.argv) > 1 else "out"
os.makedirs(OUT, exist_ok=True)
rng = np.random.default_rng(42)
report = []

# Surface types (vertex colour on the trail mesh, and physical surface later).
DIRT, GRAVEL, ROCK, ROOTS, WOOD, LOOSE, HARDPACK = 0, 1, 2, 3, 4, 5, 6

# ---------------------------------------------------------------- ground and routes
xs1, ys1, gx1, gy1 = T.grid()
H1 = T.natural_height(gx1, gy1)  # 1 m grid, used for routing


def route_switchbacks():
    xc_up = R.switchback(H1, (-150, -208), 0.075, -270, -160, stop_z=56, side=-1, turn_r=6.5, wobble=0.4, seed=5)
    road_a = R.switchback(H1, (300, -214), 0.10, 295, 345, stop_z=58, side=1, turn_r=10)
    # Above the flow trail's start the road spirals once round the summit cone, climbing all the way.
    C = (123.0, 166.0)
    sx, sy = road_a[-1]
    r0, a0 = math.hypot(sx - C[0], sy - C[1]), math.atan2(sy - C[1], sx - C[0])
    a = a0 + np.linspace(0, 2 * math.pi, 140)
    r = np.linspace(r0, 16.0, 140)
    road_b = [(float(C[0] + rr * math.cos(aa)), float(C[1] + rr * math.sin(aa))) for rr, aa in zip(r, a)]
    # The flow trail leaves the road just below its top hairpin and heads west, downhill, so it never rides
    # over the road's hairpin (an earlier start at the hairpin's top put the trail 1.6 m above the road).
    fx, fy = 286.0, 48.6
    flow = [(fx, fy), (fx - 6.0, fy - 3.0)] + R.switchback(H1, (fx - 11.0, fy - 6.5), -0.075, 205, 276, stop_y=-92,
                                                          side=-1, turn_r=7, wobble=0.5, seed=7)
    xc_down = R.switchback(H1, (150, 44), -0.07, 95, 175, stop_y=-118, side=1, turn_r=6.5, wobble=0.4, seed=9)
    return dict(xc_up=xc_up, road_a=road_a, road_b=road_b, flow=flow, xc_down=xc_down)


RT = {k: R.simplify(v, 6.0) for k, v in route_switchbacks().items()}
# The XC climb must leave heading east (towards the traverse): cut it back to the last eastbound leg.
_u = RT["xc_up"]
_last = max(i for i in range(1, len(_u)) if _u[i][0] - _u[i - 1][0] > 1.0)
RT["xc_up"] = _u[:_last + 1]

TRAILS = {}

# From the top of the road's switchbacks along the east ridge to the summit, in short steps that keep to the
# highest ground nearby (so it runs along the crest instead of cutting across the slope).
def ridge_path(start, goal, step=8.0):
    pts, p = [], np.array(start, float)
    goal = np.array(goal, float)
    while np.linalg.norm(goal - p) > step * 1.5:
        d = (goal - p) / np.linalg.norm(goal - p)
        nrm = np.array([-d[1], d[0]])
        cands = [p + d * step + nrm * o for o in np.linspace(-6, 6, 7)]
        zs = [float(T.sample(H1, c[0], c[1])) for c in cands]
        p = cands[int(np.argmax(zs))] * 0.5 + (p + d * step) * 0.5
        pts.append((round(float(p[0]), 1), round(float(p[1]), 1)))
    pts.append(tuple(goal))
    return pts


def meander(pts, amp=7.0, wavelength=55.0, seed=3):
    """Adds gentle left-right swings between control points so a contouring trail doesn't run dead straight."""
    r = np.random.default_rng(seed)
    out = [pts[0]]
    for a, b in zip(pts[:-1], pts[1:]):
        a, b = np.array(a, float), np.array(b, float)
        L = np.linalg.norm(b - a)
        n = max(1, int(L / (wavelength / 2)))
        d = (b - a) / L
        nrm = np.array([-d[1], d[0]])
        for i in range(1, n + 1):
            q = a + (b - a) * i / n
            if i < n:
                q = q + nrm * amp * (1 if i % 2 else -1) * r.uniform(0.5, 1.0)
            out.append((round(float(q[0]), 1), round(float(q[1]), 1)))
    return out


def trail(key, **kw):
    TRAILS[key] = kw


SUMMIT_PAD = (116.0, 166.0)
RIDGE_TO_SUMMIT = [SUMMIT_PAD]
JUMP_START = (200.0, -102.0)

trail("road", name="Ridge Road", grade="green", kind="road", width=3.6, speed=4.0, max_bank=4, smooth=10.0,
      grade_range=(-0.13, 0.13), surface=GRAVEL,
      pts=[(70, -232), (110, -246), (160, -252), (210, -250), (255, -241), (285, -226)] + RT["road_a"] + RT["road_b"][1:]
      + RIDGE_TO_SUMMIT)
trail("dh", name="Red Gum Drop", grade="black", kind="dh", width=1.6, speed=8.5, max_bank=40, smooth=4.0,
      grade_range=(-0.36, 0.04), surface=DIRT,
      pts=[SUMMIT_PAD, (110, 172), (86, 176), (60, 178), (30, 172), (-5, 160), (-40, 140), (-70, 118), (-45, 100), (-5, 92), (25, 80), (5, 62),
           (-35, 50), (-75, 40), (-100, 22), (-70, 6), (-30, -3), (5, -15), (-15, -38), (-55, -48), (-88, -62),
           (-75, -88), (-45, -100), (-15, -115), (-35, -140), (-45, -165), (-35, -186)])
trail("flow", name="Billabong Flow", grade="blue", kind="flow", width=2.4, speed=8.0, max_bank=45, smooth=8.0,
      grade_range=(-0.11, 0.02), surface=HARDPACK,
      pts=RT["flow"] + [JUMP_START])
trail("xc", name="Stringybark Loop", grade="blue", kind="xc", width=1.1, speed=5.0, max_bank=14, smooth=5.0,
      grade_range=(-0.15, 0.14), surface=DIRT,
      pts=[(-62, -213), (-100, -216)] + RT["xc_up"] + meander([RT["xc_up"][-1], (-120, 52), (-85, 58), (-50, 64),
                                                                (-28, 66)])[1:]
      # Crosses Red Gum Drop once, nearly square on (it used to climb 40 m up the downhill's own line).
      + [(-15, 54), (-8, 40)] + meander([(-8, 40), (20, 38), (50, 44), (80, 46), (138, 44)])[1:]
      + RT["xc_down"] + [(100, -138), (78, -162), (52, -184), (30, -196)])
trail("tech", name="Ironbark Tech", grade="black", kind="tech", width=1.0, speed=3.5, max_bank=10, smooth=3.0,
      grade_range=(-0.32, 0.20), surface=ROCK,
      pts=[(-142, 66), (-132, 48), (-150, 26), (-134, 4), (-150, -20), (-130, -42), (-146, -66), (-124, -88),
           (-140, -112), (-118, -134), (-130, -158), (-110, -182), (-82, -204), (-66, -212)])
trail("jump_green", name="Wombat Line", grade="green", kind="jump", width=3.0, speed=6.5, max_bank=38, smooth=8.0,
      grade_range=(-0.10, 0.03), surface=HARDPACK,
      pts=[(186, -106), (168, -135), (152, -160), (160, -184), (140, -205), (112, -222)])
trail("jump_blue", name="Kookaburra Line", grade="blue", kind="jump", width=3.0, speed=7.5, max_bank=42, smooth=8.0,
      grade_range=(-0.10, 0.03), surface=HARDPACK,
      pts=[(200, -106), (186, -136), (174, -163), (186, -190), (162, -213), (124, -233)])
trail("jump_black", name="Wedge-tail Line", grade="black", kind="jump", width=3.2, speed=8.5, max_bank=45,
      smooth=8.0, grade_range=(-0.10, 0.03), surface=HARDPACK,
      pts=[(214, -106), (205, -138), (199, -166), (211, -196), (183, -224), (138, -246)])
trail("jump_climb", name="Jump Park Climb", grade="green", kind="path", width=1.8, speed=3.0, max_bank=3,
      smooth=6.0, grade_range=(-0.12, 0.12), surface=GRAVEL,
      pts=[(214, -250), (238, -228), (240, -180), (236, -140), (228, -112), (214, -100)])

# Hub paths and the access road from the main road to the car park (flat, gravel or packed dirt, no signs).
for key, pts, w, srf in (
    ("access_road", [(-28, -318), (-32, -292), (-36, -264)], 5.0, GRAVEL),
    ("path_carpark", [(-28, -240), (-14, -228), (0, -217)], 1.8, HARDPACK),
    ("path_west", [(0, -217), (-30, -213), (-58, -213)], 1.8, HARDPACK),
    ("path_dh", [(-35, -186), (-22, -200), (-4, -213)], 1.8, HARDPACK),
    ("path_xc_end", [(30, -196), (14, -208), (3, -215)], 1.8, HARDPACK),
    ("path_east", [(3, -217), (30, -223), (55, -228), (68, -232)], 1.8, HARDPACK),
    ("path_jumps", [(112, -222), (94, -228), (76, -233)], 1.8, HARDPACK),
):
    trail(key, name=key, grade="green", kind="hubpath", width=w, speed=3.0, max_bank=0, smooth=4.0,
          grade_range=(-0.08, 0.08), surface=srf, pts=pts, signs=False)

PRIORITY = ["road", "dh", "flow", "xc", "tech", "jump_climb", "jump_green", "jump_blue", "jump_black",
            "access_road", "path_carpark", "path_west", "path_dh", "path_xc_end", "path_east", "path_jumps"]

# ---------------------------------------------------------------- centrelines and base profiles
for key in PRIORITY:
    t = TRAILS[key]
    s, x, y = P.catmull_rom(t["pts"])
    s, x, y = P.relax_tight_turns(x, y, rmin=4.5 if t["kind"] in ("road", "flow", "jump", "path") else 3.8)
    t["s"], t["x"], t["y"] = s, x, y
    t["zt"] = T.sample(H1, x, y)
    hd, k = P.heading_and_curvature(x, y)
    t["heading"], t["curv"] = hd, P.gsmooth(k, 1.5)
    n = len(s)
    t["width_s"] = np.full(n, t["width"])
    t["surf"] = np.full(n, t["surface"], dtype=int)
    t["rough"] = np.zeros(n)
    t["bank_override"] = np.full(n, np.nan)
    t["feat"] = np.zeros(n)
    t["no_fill"] = np.zeros(n, dtype=bool)
    t["features"] = []
    t["z"] = P.fit_profile(t["zt"], *t["grade_range"], t["smooth"])


def straights(t, kmax=1 / 32.0, min_len=12.0, margin=2.0):
    """Stretches where the trail runs nearly straight, as (start, end) distances."""
    ok = np.abs(t["curv"]) < kmax
    out, i, n = [], 0, len(ok)
    while i < n:
        if ok[i]:
            j = i
            while j < n and ok[j]:
                j += 1
            a, b = t["s"][i] + margin, t["s"][j - 1] - margin
            if b - a >= min_len:
                out.append([a, b])
            i = j
        else:
            i += 1
    return out


def _place_once(spans, items, gap):
    placed, si = [], 0
    cur = spans[0][0] if spans else 0
    for length in items:
        while si < len(spans) and cur + length > spans[si][1]:
            si += 1
            if si < len(spans):
                cur = max(cur, spans[si][0])
        if si >= len(spans):
            placed.append(None)
            continue
        cur = max(cur, spans[si][0])
        placed.append(cur)
        cur += length + gap
    return placed


def place(t, items, gap=6.0, start=10.0, end_margin=10.0, kmax=1 / 32.0):
    """Puts features of the given lengths, in order, into stretches straight enough for them (turns tighter than
    1/kmax metres are left for berms). Spreads them out as evenly as the trail allows."""
    spans = [[max(a, start), min(b, t["s"][-1] - end_margin)] for a, b in straights(t, kmax=kmax, min_len=min(items))]
    spans = [sp for sp in spans if sp[1] > sp[0]]
    best = _place_once(spans, items, gap)
    for g in np.linspace(t["s"][-1] / max(len(items), 1), gap, 40):
        p = _place_once(spans, items, g)
        if sum(x is not None for x in p) >= sum(x is not None for x in best):
            best = p
            if all(x is not None for x in p):
                break
    return best


def add(t, s0, fn, *args, label="", length=0.0, surf=None, rough=None, width=None):
    if s0 is None:
        report.append(f"  ! {t['name']}: no room for {label}")
        return
    u = t["s"] - s0
    t["feat"] = t["feat"] + fn(u, *args)
    m = (u >= -1) & (u <= length + 1)
    if surf is not None:
        t["surf"][m] = surf
    if rough is not None:
        t["rough"][m] = np.maximum(t["rough"][m], rough)
    if width is not None:
        t["width_s"][m] = width
    t["features"].append(dict(type=label, s=float(s0), length=float(length)))


def zone(t, a, b, label, surf=None, rough=None, width=None, offcamber=False):
    """A stretch of trail with its own surface, roughness, width or off-camber lean (no height change)."""
    m = (t["s"] >= a) & (t["s"] <= b)
    if surf is not None:
        t["surf"][m] = surf
    if rough is not None:
        t["rough"][m] = np.maximum(t["rough"][m], rough)
    if width is not None:
        t["width_s"][m] = width
    if offcamber:
        t["bank_override"][m] = -1.0  # marker: follow the natural side slope
    t["features"].append(dict(type=label, s=float(a), length=float(b - a)))


# ---------------------------------------------------------------- features
J = TRAILS
# Jump lines. Tables are (height, take-off, deck, landing).
g = J["jump_green"]
seq = [("rollers", 16), ("table", 9.5), ("table", 9.5), ("rollers", 12), ("table", 10.5), ("table", 10.5),
       ("rollers", 12)]
for (kind, L), s0 in zip(seq, place(g, [L for _, L in seq], gap=5, start=10, kmax=1 / 20.0)):
    if kind == "rollers":
        add(g, s0, F.rollers, 0.35, L / 4, 4, label="rollers", length=L)
    else:
        add(g, s0, F.table, 0.6 if L < 10 else 0.75, 3.0, 2.5, L - 5.5, label="tabletop (small)", length=L)

b = J["jump_blue"]
seq = [("drop", 14), ("table", 13), ("table", 13), ("rollers", 12), ("stepup", 15), ("table", 14),
       ("stepdown", 22)]
for (kind, L), s0 in zip(seq, place(b, [L for _, L in seq], gap=6, start=8, kmax=1 / 20.0)):
    if kind == "drop":
        add(b, s0, F.drop, 0.8, 5.0, 2.5, 6.0, label="wooden drop 0.8 m", length=L, surf=WOOD)
    elif kind == "table":
        add(b, s0, F.table, 1.2, 3.5, 4.0, L - 7.5, label="tabletop (medium)", length=L)
    elif kind == "stepup":
        add(b, s0, F.step_up, 0.9, 3.5, 1.3, 3.0, 7.0, label="step-up", length=L)
    elif kind == "stepdown":
        add(b, s0, F.step_down, 1.0, 4.0, 2.0, 0.8, 6.0, label="step-down", length=L)
    else:
        add(b, s0, F.rollers, 0.45, L / 3, 3, label="rollers", length=L)

k = J["jump_black"]
seq = [("table", 18), ("table", 19), ("stepup", 18), ("table", 20), ("stepdown", 26)]
for (kind, L), s0 in zip(seq, place(k, [L for _, L in seq], gap=7, start=8, kmax=1 / 20.0)):
    if kind == "table":
        add(k, s0, F.table, 1.8, 4.5, 6.0, L - 10.5, label="tabletop (large)", length=L)
    elif kind == "stepup":
        add(k, s0, F.step_up, 1.4, 4.5, 2.0, 4.0, 8.0, label="step-up (large)", length=L)
    else:
        add(k, s0, F.step_down, 1.6, 5.0, 3.0, 1.0, 7.0, label="step-down (large)", length=L)

# Flow trail: rollers and tables in the straights, small drops, two-line section.
f = J["flow"]
seq = [("table", 11), ("rollers", 18), ("rollers", 15), ("drop", 9), ("table", 11), ("rollers", 18),
       ("table", 11), ("drop", 9), ("rollers", 15), ("table", 11), ("rollers", 15)]
for (kind, L), s0 in zip(seq, place(f, [L for _, L in seq], gap=6, start=20, kmax=1 / 16.0)):
    if kind == "rollers":
        add(f, s0, F.rollers, 0.4, L / 3, 3, label="rhythm rollers", length=L)
    elif kind == "table":
        add(f, s0, F.table, 0.8, 3.0, 3.0, L - 6.0, label="tabletop", length=L)
    else:
        add(f, s0, F.drop, 0.45, 3.0, 1.5, 4.5, label="small drop", length=L)

# Downhill: open fast top, forest singletrack, rock gardens, roots, drops, loose gravel, off-camber.
d = J["dh"]
L = d["s"][-1]
zone(d, 0, 120, "open fast ridge section", width=2.2)
zone(d, 120, 330, "narrow forest singletrack", width=1.1)
zone(d, 330, 420, "open fast section", width=2.0)
zone(d, 420, L, "forest singletrack", width=1.2)
want = [("rockgarden", 18), ("drop", 9), ("roots", 14), ("loose", 25), ("offcamber", 20), ("rockgarden", 22),
        ("drop", 11), ("roots", 12), ("offcamber", 18), ("rockgarden", 16), ("loose", 20), ("drop", 9)]
for (kind, Lf), s0 in zip(want, place(d, [l for _, l in want], gap=10, start=25, kmax=1 / 14.0)):
    if s0 is None:
        report.append(f"  ! Red Gum Drop: no room for {kind}")
        continue
    if kind == "rockgarden":
        zone(d, s0, s0 + Lf, "rock garden", surf=ROCK, rough=0.07)
    elif kind == "roots":
        zone(d, s0, s0 + Lf, "root section", surf=ROOTS, rough=0.03)
    elif kind == "loose":
        zone(d, s0, s0 + Lf, "loose gravel", surf=LOOSE, rough=0.02)
    elif kind == "offcamber":
        zone(d, s0, s0 + Lf, "off-camber", offcamber=True)
    else:
        h = 0.6 if Lf < 10 else 1.2
        add(d, s0, F.drop, h, 2.5, 1.5, Lf - 4.3, label=f"drop {h} m", length=Lf, surf=ROCK)

# XC: rock gardens, roots, short technical climbs, logs.
x = J["xc"]
want = [("roots", 12), ("rockgarden", 10), ("log", 3), ("roots", 10), ("rockgarden", 12), ("log", 3),
        ("roots", 14), ("rockgarden", 10), ("log", 3), ("roots", 10)]
for (kind, Lf), s0 in zip(want, place(x, [l for _, l in want], gap=40, start=60, kmax=1 / 12.0)):
    if s0 is None:
        continue
    if kind == "rockgarden":
        zone(x, s0, s0 + Lf, "small rock garden", surf=ROCK, rough=0.05)
    elif kind == "roots":
        zone(x, s0, s0 + Lf, "roots", surf=ROOTS, rough=0.02)
    else:
        zone(x, s0, s0 + Lf, "log crossing")

# Tech: slabs, ledges, roots, off-camber traverses, a rocky climb, narrow passages.
t_ = J["tech"]
want = [("slab", 14), ("ledges", 12), ("roots", 12), ("offcamber", 16), ("climb", 40), ("ledges", 15),
        ("slab", 16), ("roots", 10), ("offcamber", 14), ("ledges", 12), ("narrow", 12), ("slab", 12)]
for (kind, Lf), s0 in zip(want, place(t_, [l for _, l in want], gap=4, start=20, kmax=1 / 5.0)):
    if s0 is None:
        report.append(f"  ! Ironbark Tech: no room for {kind}")
        continue
    if kind == "slab":
        zone(t_, s0, s0 + Lf, "rock slab", surf=ROCK, rough=0.015)
    elif kind == "ledges":
        add(t_, s0, F.ledges, 0.22, 3.0, int(Lf // 3), label="rock ledges", length=Lf, surf=ROCK, rough=0.03)
    elif kind == "roots":
        zone(t_, s0, s0 + Lf, "root-covered section", surf=ROOTS, rough=0.03)
    elif kind == "offcamber":
        zone(t_, s0, s0 + Lf, "off-camber traverse", offcamber=True, surf=ROCK, rough=0.02)
    elif kind == "climb":
        add(t_, s0, F.knoll, 2.0, Lf, label="rocky climb", length=Lf, surf=ROCK, rough=0.04)
    else:
        zone(t_, s0, s0 + Lf, "narrow passage between trees", width=0.8)
t_["rough"] = np.maximum(t_["rough"], 0.025)

# ---------------------------------------------------------------- final heights, crossings, banks
for key in PRIORITY:
    t = TRAILS[key]
    t["z"] = t["z"] + t["feat"]

# Where trails cross, the lower-priority one meets the other's surface height. The XC loop goes before the
# downhill here: where they share a short stretch the downhill eases to the XC's grade (else the XC would have
# to climb the downhill's 25% rock garden).
HEIGHT_ORDER = PRIORITY
done = []
for key in HEIGHT_ORDER:
    t = TRAILS[key]
    for okey in done:
        o = TRAILS[okey]
        step = 4
        ox, oy, oz = o["x"][::step], o["y"][::step], o["z"][::step]
        hits = []
        for i in range(0, len(t["s"]), 4):
            dd = np.hypot(ox - t["x"][i], oy - t["y"][i])
            j = int(np.argmin(dd))
            if dd[j] < (o["width"] + t["width"]) * 0.5 + 0.5:
                hits.append((i, j, float(dd[j])))
        groups = []
        for h in hits:
            if groups and h[0] - groups[-1][-1][0] <= 40:
                groups[-1].append(h)
            else:
                groups.append([h])
        for grp in groups:
            i, j, _ = min(grp, key=lambda h: h[2])
            span = t["s"][grp[-1][0]] - t["s"][grp[0][0]]
            if span < 6.0:
                # A crossing: one smooth bump or dip so the two surfaces meet.
                dz = oz[j] - t["z"][i]
                sig = max(8.0, abs(dz) * 7.0)
                w = np.exp(-0.5 * ((t["s"] - t["s"][i]) / sig) ** 2)
                t["z"] = t["z"] + dz * w
                t["bank_override"][np.abs(t["s"] - t["s"][i]) < 8] = 0.0
                o["bank_override"][np.abs(o["s"] - o["s"][j * step]) < 8] = 0.0
            else:
                # The trails share a stretch: follow the other trail's surface all along it, easing in and out,
                # so neither trail ends in a ledge at the other's edge.
                S = np.array([t["s"][h[0]] for h in grp])
                Dz = np.array([oz[h[1]] - t["z"][h[0]] for h in grp])
                corr = np.interp(t["s"], S, Dz)
                sig = max(8.0, 7.0 * max(abs(Dz[0]), abs(Dz[-1])))
                w = np.where(t["s"] < S[0], np.exp(-0.5 * ((t["s"] - S[0]) / sig) ** 2),
                             np.where(t["s"] > S[-1], np.exp(-0.5 * ((t["s"] - S[-1]) / sig) ** 2), 1.0))
                t["z"] = t["z"] + corr * w
                t["bank_override"][(t["s"] > S[0] - 8) & (t["s"] < S[-1] + 8)] = 0.0
                for h in grp:
                    o["bank_override"][np.abs(o["s"] - o["s"][h[1] * step]) < 8] = 0.0
            t.setdefault("crossings", []).append((okey, float(t["s"][i])))
    done.append(key)

g_acc = 9.81
for key in PRIORITY:
    t = TRAILS[key]
    k = t["curv"]
    v = t["speed"]
    bank = np.degrees(np.arctan(v * v * np.abs(k) / g_acc)) * np.sign(k)
    bank = np.where(np.abs(k) < 1 / 60.0, 0.0, bank)
    bank = np.clip(bank, -t["max_bank"], t["max_bank"])
    # Natural side slope (positive = ground rises to the left of the direction of travel).
    hd = t["heading"]
    lx, ly = -np.sin(hd), np.cos(hd)
    e = 1.5
    side = (T.sample(H1, t["x"] + lx * e, t["y"] + ly * e) - T.sample(H1, t["x"] - lx * e, t["y"] - ly * e)) / (2 * e)
    off = np.degrees(np.arctan(side)) * 0.7
    ov = t["bank_override"]
    bank = np.where(ov == -1.0, np.clip(off, -12, 12), bank)
    bank = np.where(ov == 0.0, 0.0, bank)
    t["bank"] = P.gsmooth(bank, 2.0)
    # A left turn (k > 0) wants the right edge (outside) higher: bank > 0 tilts up to the right.
    # Stored convention: bank in degrees, positive = right side higher.

# Bridges: where the XC or tech trail rides more than 0.8 m above the natural ground over a gully.
props = dict(rocks=[], roots=[], logs=[], bridges=[], culverts=[], signs=[], markers=[], arrows=[])
for key in PRIORITY:
    t = TRAILS[key]
    fill = t["z"] - t["zt"]
    if t["kind"] in ("xc", "tech", "path"):
        # Only short, fairly straight gully crossings get a bridge (rails on a hairpin catch the bars, and a
        # 50 m bridge isn't how a trail crew would build it). Elsewhere the trail sits on a built-up bench.
        _, kk = P.heading_and_curvature(t["x"], t["y"])
        kk = P.gsmooth(np.abs(kk), 4)
        m = (fill > 1.5) & (t["feat"] == 0)
        i = 0
        while i < len(m):
            if m[i]:
                j = i
                while j < len(m) and m[j]:
                    j += 1
                span = t["s"][j - 1] - t["s"][i]
                a_, b_ = max(0, i - 8), min(len(m) - 1, j + 8)
                if 2.0 < span < 30.0 and kk[a_:b_].max() < 1 / 15.0:
                    a, b = max(0, i - 8), min(len(m) - 1, j + 8)
                    t["no_fill"][a:b] = True
                    t["surf"][a:b] = WOOD
                    # The deck reaches the rails all the way across, and the trail narrows back to its own width
                    # over 3 m of solid ground past each end (a rider cutting the line still lands on the deck).
                    n_ = len(t["s"])
                    ext = np.arange(max(0, a - 12), min(n_, b + 12))
                    dist = np.maximum(np.maximum(a - ext, ext - (b - 1)), 0) / 12.0
                    t["width_s"][ext] = np.maximum(t["width_s"][ext], t["width"] + 2.0 * (1.0 - np.minimum(dist, 1.0)))
                    props["bridges"].append(dict(trail=key, s0=float(t["s"][a]), s1=float(t["s"][b]),
                                                 # Rails 1 m past each trail edge, so the
                                                 # handlebars (about 0.8 m wide) clear them
                                                 # even when the rider takes a wide line.
                                                 width=float(t["width"] + 2.0)))
                i = j
            else:
                i += 1
    if t["kind"] == "road":
        # Culverts where the road fills across a drainage line.
        m = fill > 1.2
        idx = np.where(m)[0]
        if len(idx):
            groups = np.split(idx, np.where(np.diff(idx) > 40)[0] + 1)
            for grp in groups:
                c = grp[len(grp) // 2]
                props["culverts"].append(dict(trail=key, s=float(t["s"][c])))

# ---------------------------------------------------------------- terrain carving (0.5 m grid)
CELL2 = 0.5
xs = np.arange(T.X0, T.X1 + CELL2 * 0.5, CELL2)
ys = np.arange(T.Y0, T.Y1 + CELL2 * 0.5, CELL2)
gx, gy = np.meshgrid(xs, ys)
Hn = T.natural_height(gx, gy)
best = np.full(Hn.shape, 1e9)       # how far outside the trail's edge each cell is (metres)
target = Hn.copy()                  # height the trail wants at that cell
blendw = np.full(Hn.shape, 3.0)     # blend distance
nofill = np.zeros(Hn.shape, dtype=bool)

for key in reversed(PRIORITY):
    t = TRAILS[key]
    for i in range(0, len(t["s"]), 2):  # every 0.5 m
        cx, cy = t["x"][i], t["y"][i]
        hw = t["width_s"][i] * 0.5
        dz = abs(t["z"][i] - t["zt"][i])
        bw = max(3.0, 1.8 * dz + 1.5)
        rad = hw + 0.6 + bw
        i0 = int((cx - rad - T.X0) / CELL2); i1 = int((cx + rad - T.X0) / CELL2) + 2
        j0 = int((cy - rad - T.Y0) / CELL2); j1 = int((cy + rad - T.Y0) / CELL2) + 2
        i0, j0 = max(i0, 0), max(j0, 0)
        sub_x, sub_y = gx[j0:j1, i0:i1], gy[j0:j1, i0:i1]
        hd = t["heading"][i]
        lx, ly = -math.sin(hd), math.cos(hd)
        lat = (sub_x - cx) * lx + (sub_y - cy) * ly       # + = left of travel
        dist = np.hypot(sub_x - cx, sub_y - cy)
        edge = dist - (hw + 0.6)
        bsub = best[j0:j1, i0:i1]
        m = edge < bsub
        if not m.any():
            continue
        tb = math.tan(math.radians(t["bank"][i]))
        latc = np.clip(lat, -hw, hw)
        surf = t["z"][i] - latc * tb  # bank > 0: right side (lat < 0) higher
        tz = surf - 0.06
        bsub[m] = edge[m]
        target[j0:j1, i0:i1][m] = tz[m]
        blendw[j0:j1, i0:i1][m] = bw
        nofill[j0:j1, i0:i1][m] = t["no_fill"][i]

w = np.clip(best / blendw, 0.0, 1.0)
w = w * w * (3 - 2 * w)
Hc = np.where(best <= 0, target, target * (1 - w) + Hn * w)
# No fill under bridges: keep the gully.
Hc = np.where(nofill & (Hc > Hn), Hn, Hc)
np.save(os.path.join(OUT, "terrain.npy"), Hc.astype(np.float32))
np.save(os.path.join(OUT, "trail_dist.npy"), np.clip(best, -5, 60).astype(np.float32))
np.save(os.path.join(OUT, "natural.npy"), Hn.astype(np.float32))

# ---------------------------------------------------------------- props along trails


def at(t, s):
    i = int(np.clip(round(s / P.DS), 0, len(t["s"]) - 1))
    return i


def surface_z(t, i, lat):
    tb = math.tan(math.radians(t["bank"][i]))
    hw = t["width_s"][i] * 0.5
    return float(t["z"][i] - max(-hw, min(hw, lat)) * tb)


def point(t, i, lat):
    hd = t["heading"][i]
    lx, ly = -math.sin(hd), math.cos(hd)
    return float(t["x"][i] + lx * lat), float(t["y"][i] + ly * lat)


for key in PRIORITY:
    t = TRAILS[key]
    for ftr in t["features"]:
        a, Lf = ftr["s"], ftr["length"]
        typ = ftr["type"]
        if "rock garden" in typ or typ in ("rock slab", "rocky climb"):
            n = int(Lf * (1.6 if "garden" in typ else 0.5))
            for _ in range(n):
                s = a + rng.uniform(0, Lf)
                i = at(t, s)
                hw = t["width_s"][i] * 0.5
                j = min(i + 8, len(t["s"]) - 1)
                steep = abs(float(t["z"][j] - t["z"][i])) > 0.25 * float(t["s"][j] - t["s"][i])
                on = rng.random() < (0.3 if steep else 0.45)
                lat = rng.uniform(-hw * 0.9, hw * 0.9) if on else rng.choice([-1, 1]) * rng.uniform(hw + 0.3, hw + 2.5)
                px, py = point(t, i, lat)
                size = rng.uniform(0.25, 0.6) if on else rng.uniform(0.5, 1.6)
                pz = surface_z(t, i, lat) if on else float(T.sample(Hc_ := Hc, 0, 0) * 0) + 0.0
                if not on:
                    fx = (px - T.X0) / CELL2; fy = (py - T.Y0) / CELL2
                    pz = float(Hc[int(np.clip(fy, 0, Hc.shape[0] - 1)), int(np.clip(fx, 0, Hc.shape[1] - 1))])
                # On-trail rocks stick up 3-12 cm (3-7 cm and fewer of them where the trail is steeper than 25%,
                # so a rider can let the bike run): rideable. Side rocks sit bigger and deeper.
                up = rng.uniform(0.03, 0.07 if steep else 0.12) if on else size * rng.uniform(0.35, 0.6)
                props["rocks"].append(dict(x=px, y=py, z=pz + up - size * 0.5, size=size,
                                           yaw=float(rng.uniform(0, 360)), tilt=float(rng.uniform(-15, 15)),
                                           variant=int(rng.integers(0, 6)), on_trail=bool(on), trail=key))
        if "root" in typ or typ == "roots":
            s = a
            while s < a + Lf:
                i = at(t, s)
                hw = t["width_s"][i] * 0.5 + 0.8
                p0 = point(t, i, -hw); p1 = point(t, i, hw)
                # Roots 6-10 cm thick, within 15 degrees of square to the trail: a slanted root kicks the front
                # wheel sideways, and the bike has no rider to soak that up yet.
                r = rng.uniform(0.03, 0.05)
                ang = rng.uniform(-15, 15)
                props["roots"].append(dict(x=(p0[0] + p1[0]) / 2, y=(p0[1] + p1[1]) / 2,
                                           # A straight root on a banked trail: sit it at the lowest point
                                           # across, so it never floats over the low side (it sinks into the
                                           # high side instead, like a root going into the bank).
                                           z=min(surface_z(t, i, -hw), surface_z(t, i, 0), surface_z(t, i, hw))
                                           - r * 0.45, length=hw * 2, radius=r,
                                           yaw=float(math.degrees(t["heading"][i]) + 90 + ang), trail=key))
                s += rng.uniform(0.9, 2.0)
        if typ == "log crossing":
            i = at(t, a + 1.5)
            props["logs"].append(dict(x=float(t["x"][i]), y=float(t["y"][i]), z=surface_z(t, i, 0) - 0.06,
                                      length=float(t["width_s"][i] + 2.0), radius=0.14,
                                      yaw=float(math.degrees(t["heading"][i]) + 90 + rng.uniform(-10, 10)),
                                      trail=key))

# Signs at each trail's start and end, a marker post every 100 m, and arrows at junctions.
for key in PRIORITY:
    t = TRAILS[key]
    if not t.get("signs", True):
        continue
    for end, s in (("entrance", 4.0), ("exit", t["s"][-1] - 4.0)):
        i = at(t, s)
        hw = t["width_s"][i] * 0.5
        px, py = point(t, i, hw + 2.5)  # clear of a rider drifting wide at the trail end
        fx = (px - T.X0) / CELL2; fy = (py - T.Y0) / CELL2
        pz = float(Hc[int(np.clip(fy, 0, Hc.shape[0] - 1)), int(np.clip(fx, 0, Hc.shape[1] - 1))])
        props["signs"].append(dict(kind=end, trail=key, name=t["name"], grade=t["grade"], x=px, y=py, z=pz,
                                   yaw=float(math.degrees(t["heading"][i]) + (180 if end == "entrance" else 0))))
    for s in np.arange(100.0, t["s"][-1] - 50, 100.0):
        i = at(t, s)
        hw = t["width_s"][i] * 0.5
        px, py = point(t, i, -(hw + 0.9))
        fx = (px - T.X0) / CELL2; fy = (py - T.Y0) / CELL2
        pz = float(Hc[int(np.clip(fy, 0, Hc.shape[0] - 1)), int(np.clip(fx, 0, Hc.shape[1] - 1))])
        props["markers"].append(dict(trail=key, grade=t["grade"], x=px, y=py, z=pz,
                                     yaw=float(math.degrees(t["heading"][i])), s=float(s)))
    for okey, s in t.get("crossings", [])[::3]:
        i = at(t, max(0.0, s - 12))
        hw = t["width_s"][i] * 0.5
        px, py = point(t, i, hw + 1.0)
        fx = (px - T.X0) / CELL2; fy = (py - T.Y0) / CELL2
        pz = float(Hc[int(np.clip(fy, 0, Hc.shape[0] - 1)), int(np.clip(fx, 0, Hc.shape[1] - 1))])
        props["arrows"].append(dict(trail=key, other=okey, x=px, y=py, z=pz,
                                    yaw=float(math.degrees(t["heading"][i]))))

# ---------------------------------------------------------------- trailhead hub and other built things


def ground_z(px, py):
    fx = (px - T.X0) / CELL2
    fy = (py - T.Y0) / CELL2
    return float(Hc[int(np.clip(round(fy), 0, Hc.shape[0] - 1)), int(np.clip(round(fx), 0, Hc.shape[1] - 1))])


def free_spot(px, py, clear=4.0, search=30.0):
    """Nearest spot to (px, py) at least `clear` m outside every trail's edge."""
    bestp, bd = (px, py), 1e9
    for r in np.arange(0, search, 1.0):
        for a in np.linspace(0, 2 * math.pi, max(8, int(r * 6)), endpoint=False):
            qx, qy = px + r * math.cos(a), py + r * math.sin(a)
            fx = int(np.clip(round((qx - T.X0) / CELL2), 0, Hc.shape[1] - 1))
            fy = int(np.clip(round((qy - T.Y0) / CELL2), 0, Hc.shape[0] - 1))
            if best[fy, fx] >= clear:
                return qx, qy
    return bestp


hub = []


def put(kind, px, py, yaw=0.0, **kw):
    hub.append(dict(kind=kind, x=float(px), y=float(py), z=ground_z(px, py), yaw=float(yaw), **kw))


# Car park: 14 bays in two rows either side of an aisle, timber wheel stops, a few parked cars.
put("carpark", -40, -248, 0, sx=46.0, sy=24.0)
for row, (by, face) in enumerate(((-239.5, 90.0), (-256.5, -90.0))):
    for b in range(7):
        bx = -58.0 + b * 2.8
        put("wheelstop", bx, by + (1.2 if face > 0 else -1.2), 0.0)
        if (b * 3 + row * 5) % 4 != 1:
            put("car", bx, by - (1.5 if face > 0 else -1.5), face + rng.uniform(-3, 3), colour=int(rng.integers(0, 6)))
for i in range(12):
    put("fencepost", -64 + i * 4.2, -261.5, 0)
put("info_board", -20, -236, 200, title="Welcome to Ridge Drop Bike Park")
# Trailhead plaza.
put("trail_map", 0, -207, 180)
put("grade_legend", 7, -208, 190)
put("shelter", 22, -229, 180, sx=9.0, sy=5.0)
put("kiosk", 35, -229, 180, name="Gumtree Kiosk")
for (px, py, yaw) in ((5, -238, 5), (13, -245, -8), (-4, -246, 12), (22, -251, 3), (30, -242, -15)):
    put("picnic_table", px, py, yaw)
for (px, py, yaw) in ((-12, -221, 160), (12, -210, 180), (42, -241, 90), (-24, -226, 120)):
    put("bench", px, py, yaw)
put("water_fountain", 9, -220, 0)
put("toilets", -8, -263, 0)
put("bike_wash", 49, -215, 180)
put("repair_stand", 41, -207, 200)
put("bin", 14, -222, 0)
put("bin", -16, -240, 0)
put("bike_rack", -6, -232, 90)
put("maintenance_shed", 64, -253, 0)
put("tools", 69.5, -251, 0)
# Info boards at trail entries.
put("info_board", -56, -207, 90, title="Stringybark Loop and Ironbark Tech")
put("info_board", 78, -226, 120, title="Ridge Road climb, Billabong Flow, Red Gum Drop")
put("info_board", 106, -214, 140, title="Jump Park")
# Spectator area by the jump park, on clear ground.
sx_, sy_ = free_spot(172, -178, clear=5.0)
put("spectator_seats", sx_, sy_, 225)
sx_, sy_ = free_spot(150, -228, clear=4.0)
put("spectator_seats", sx_, sy_, 300)
# Lookout at the summit and a viewpoint bench along the XC.
put("lookout_sign", SUMMIT_PAD[0] + 3, SUMMIT_PAD[1] - 6, 200, title="Summit Lookout 120 m")
for dxy in ((-5, -7), (6, -8)):
    qx, qy = free_spot(SUMMIT_PAD[0] + dxy[0], SUMMIT_PAD[1] + dxy[1], clear=2.0)
    put("bench", qx, qy, 200)
xc = TRAILS["xc"]
ihigh = int(np.argmax(xc["z"][: len(xc["z"]) * 3 // 4]))
qx, qy = point(xc, ihigh, -(xc["width"] * 0.5 + 2.5))
put("bench", qx, qy, math.degrees(xc["heading"][ihigh]) + 180)

props["hub"] = hub

# ---------------------------------------------------------------- bike lift ("Sky Gum Lift")
# A straight lift line from beside the trailhead plaza up to the summit pad. Riders roll into the loading bay at the
# bottom station; the lift carries bike and rider hanging under the cable and sets them down at the top station.
# The carry path is where the bike's centre goes: on the ground at each station, LIFT_HANG below the cable between.
LIFT_HANG = 2.8        # bike centre below the cable, m
LIFT_STATION_CABLE = 4.2  # cable height above the ground at each station, m
LIFT_CLEAR = 4.0       # the hanging bike stays at least this high over the ground between stations, m
lb = free_spot(26.0, -194.0, clear=5.0)


def flattest_spot(cx, cy, radius=16.0, clear=4.5):
    """The flattest ground within `radius` of (cx, cy), at least `clear` m outside every trail: the top station sets
    the bike down there, and on a slope it would roll away."""
    bestp, bests = (cx, cy), 1e9
    for qx in np.arange(cx - radius, cx + radius + 0.1, 1.0):
        for qy in np.arange(cy - radius, cy + radius + 0.1, 1.0):
            if math.hypot(qx - cx, qy - cy) > radius or clear_of_trails(qx, qy) < clear:
                continue
            z0 = ground_z(qx, qy)
            rough = max(abs(ground_z(qx + 4 * math.cos(a), qy + 4 * math.sin(a)) - z0)
                        for a in np.linspace(0, 2 * math.pi, 8, endpoint=False))
            if rough < bests:
                bestp, bests = (float(qx), float(qy)), rough
    return bestp


def clear_of_trails(px, py):
    fx = int(np.clip(round((px - T.X0) / CELL2), 0, Hc.shape[1] - 1))
    fy = int(np.clip(round((py - T.Y0) / CELL2), 0, Hc.shape[0] - 1))
    return best[fy, fx]


lt = flattest_spot(110.0, 154.0)
lift_len = math.hypot(lt[0] - lb[0], lt[1] - lb[1])
ux, uy = (lt[0] - lb[0]) / lift_len, (lt[1] - lb[1]) / lift_len


# Towers every 45 m or less, nudged along the line until they stand at least 2.5 m outside every trail.
n_spans = int(math.ceil(lift_len / 45.0))
tower_d = []
for k in range(1, n_spans):
    d0 = lift_len * k / n_spans
    for nudge in (0, 2, -2, 4, -4, 6, -6, 8, -8, 10, -10):
        d = d0 + nudge
        if clear_of_trails(lb[0] + ux * d, lb[1] + uy * d) >= 2.5:
            break
    tower_d.append(d)
stations = [0.0] + tower_d + [lift_len]
gz = [ground_z(lb[0] + ux * d, lb[1] + uy * d) for d in stations]
cable = [g + (LIFT_STATION_CABLE if k in (0, len(stations) - 1) else 9.0) for k, g in enumerate(gz)]
for _ in range(60):  # raise towers until every span clears the ground
    raised = False
    for k in range(len(stations) - 1):
        for f in np.linspace(0, 1, 40):
            d = stations[k] + (stations[k + 1] - stations[k]) * f
            if d < 10.0 or d > lift_len - 10.0:
                continue  # loading and unloading ramps
            c = cable[k] + (cable[k + 1] - cable[k]) * f
            low = c - LIFT_HANG - ground_z(lb[0] + ux * d, lb[1] + uy * d)
            if low < LIFT_CLEAR:
                for j in (k, k + 1):
                    if 0 < j < len(stations) - 1:
                        cable[j] += 0.5
                raised = True
                break
    if not raised:
        break
# The carry path: start on the ground in the loading bay, lift off over 10 m, follow the cable, set down at the top.
path = [(lb[0], lb[1], gz[0] + 0.5)]
for d in np.arange(2.0, lift_len - 1.0, 2.0):
    k = max(j for j in range(len(stations) - 1) if stations[j] <= d)
    f = (d - stations[k]) / (stations[k + 1] - stations[k])
    c = cable[k] + (cable[k + 1] - cable[k]) * f
    hang = c - LIFT_HANG
    gnd = ground_z(lb[0] + ux * d, lb[1] + uy * d) + 0.5
    ramp = min(1.0, d / 10.0, (lift_len - d) / 10.0)
    path.append((lb[0] + ux * d, lb[1] + uy * d, float(gnd + (hang - gnd) * ramp)))
path.append((lt[0], lt[1], gz[-1] + 0.5))
# At the top the rider rolls off facing the start of Red Gum Drop.
dh0 = TRAILS["dh"]
drop_yaw = math.degrees(math.atan2(dh0["y"][0] - lt[1], dh0["x"][0] - lt[0]))
props["lift"] = dict(name="Sky Gum Lift", bottom=[lb[0], lb[1], gz[0]], top=[lt[0], lt[1], gz[-1]],
                     towers=[dict(x=lb[0] + ux * d, y=lb[1] + uy * d, z=g, top=c)
                             for d, g, c in zip(stations, gz, cable)],
                     path=[list(map(float, q)) for q in path], drop_yaw=float(drop_yaw), hang=LIFT_HANG,
                     yaw=float(math.degrees(math.atan2(uy, ux))))
report.append(f"Sky Gum Lift: {lift_len:.0f} m, {gz[-1] - gz[0]:.0f} m up, {len(tower_d)} towers "
              f"({min(c - g for c, g in zip(cable[1:-1], gz[1:-1])):.1f} to {max(c - g for c, g in zip(cable[1:-1], gz[1:-1])):.1f} m tall)")
# The rider starts at the summit, beside the top of Red Gum Drop, facing down it.
props["spawn"] = dict(x=float(dh0["x"][0]), y=float(dh0["y"][0]), z=float(dh0["z"][0]),
                      yaw=float(math.degrees(dh0["heading"][0])))

# ---------------------------------------------------------------- checks and output
report.insert(0, "Ridge Drop bike park: trail report")
for key in PRIORITY:
    t = TRAILS[key]
    gr = np.gradient(t["z"], P.DS)
    gs = P.gsmooth(gr, 1.0)
    fill = t["z"] - t["zt"]
    rmin = 1 / max(np.abs(t["curv"]).max(), 1e-6)
    report.append(f"{t['name']} ({t['grade']}, {t['kind']}): {t['s'][-1]:.0f} m, from {t['z'][0]:.1f} m to "
                  f"{t['z'][-1]:.1f} m, grade {gs.min()*100:.0f}% to {gs.max()*100:.0f}% (avg "
                  f"{(t['z'][-1]-t['z'][0])/t['s'][-1]*100:.1f}%), tightest turn {rmin:.1f} m, steepest bank "
                  f"{np.abs(t['bank']).max():.0f} deg, cut {max(0,-fill.min()):.1f} m, fill {max(0,fill.max()):.1f} m")
    for ftr in t["features"]:
        report.append(f"    {ftr['s']:6.0f} m  {ftr['type']} ({ftr['length']:.0f} m)")
    for okey, s in t.get("crossings", [])[:1]:
        pass
    if t.get("crossings"):
        report.append("    crosses: " + ", ".join(sorted(set(TRAILS[o]['name'] for o, _ in t["crossings"]))))
report.append(f"Props: {len(props['rocks'])} rocks, {len(props['roots'])} roots, {len(props['logs'])} logs, "
              f"{len(props['bridges'])} bridges, {len(props['culverts'])} culverts, {len(props['signs'])} signs, "
              f"{len(props['markers'])} markers, {len(props['arrows'])} junction arrows")
open(os.path.join(OUT, "report.txt"), "w").write("\n".join(report))
print("\n".join(report))

out = {}
for key in PRIORITY:
    t = TRAILS[key]
    out[key] = dict(name=t["name"], grade=t["grade"], kind=t["kind"], width=t["width"],
                    s=t["s"].round(3).tolist(), x=t["x"].round(3).tolist(), y=t["y"].round(3).tolist(),
                    z=t["z"].round(3).tolist(), bank=t["bank"].round(2).tolist(),
                    w=t["width_s"].round(2).tolist(), surf=t["surf"].tolist(), rough=t["rough"].round(3).tolist(),
                    features=t["features"])
json.dump(dict(cell=CELL2, x0=T.X0, y0=T.Y0, shape=list(Hc.shape), hub=T.HUB, hub_z=T.HUB_Z, trails=out),
          open(os.path.join(OUT, "trails.json"), "w"))
# Rocks meant to lie beside one trail must not end up on another trail that runs close by.
def _clear_of_trails(it, need):
    i = int(np.clip(round((it["x"] - T.X0) / CELL2), 0, best.shape[1] - 1))
    j = int(np.clip(round((it["y"] - T.Y0) / CELL2), 0, best.shape[0] - 1))
    return best[j, i] > need


n0 = len(props["rocks"])
props["rocks"] = [r for r in props["rocks"] if r.get("on_trail") or _clear_of_trails(r, 0.6 * r["size"] + 0.3)]
print(f"removed {n0 - len(props['rocks'])} trailside rocks that sat on a neighbouring trail")
json.dump(props, open(os.path.join(OUT, "props.json"), "w"))

# Map.
import park_map as M
cols = {"green": (60, 200, 80), "blue": (60, 120, 255), "black": (15, 15, 15)}
Hm = Hc[::2, ::2]
trl = []
for key in PRIORITY:
    t = TRAILS[key]
    c = (230, 200, 120) if t["kind"] in ("road", "path", "hubpath") else cols[t["grade"]]
    trl.append(dict(pts=list(zip(t["x"][::8], t["y"][::8])), color=c, w=max(1.5, t["width"] * 0.8)))
labels = [(TRAILS[k]["x"][len(TRAILS[k]["x"]) // 2], TRAILS[k]["y"][len(TRAILS[k]["y"]) // 2], TRAILS[k]["name"])
          for k in PRIORITY if TRAILS[k]["kind"] != "hubpath"]
M.render(Hm, os.path.join(OUT, "park_map.png"), trl, labels=labels)

# Waypoints for the automatic ride tests, in Unreal units (cm; Unreal's Y is park -Y), every 2 m.
wp = {}
for key in PRIORITY:
    t = TRAILS[key]
    if t["kind"] == "hubpath":
        continue
    idx = np.arange(0, len(t["s"]), 8)
    if idx[-1] != len(t["s"]) - 1:
        idx = np.append(idx, len(t["s"]) - 1)
    k = np.abs(t["curv"])
    # Speed the bike can carry here: our bike leans at most 32 degrees, so v = sqrt(r g tan 32), looking 12 m ahead.
    look = int(12 / P.DS)
    kmax = np.array([k[i:i + look].max() for i in range(len(k))])
    vmax = np.sqrt(9.81 * math.tan(math.radians(30)) / np.maximum(kmax, 1e-4))
    v = np.minimum(vmax, t["speed"])
    wp[key] = dict(name=t["name"], grade=t["grade"], kind=t["kind"],
                   points=[[round(float(t["x"][i]) * 100, 1), round(-float(t["y"][i]) * 100, 1),
                            round(float(t["z"][i]) * 100, 1), round(float(v[i]) * 100, 0)] for i in idx])
json.dump(wp, open(os.path.join(OUT, "waypoints.json"), "w"))
with open(os.path.join(OUT, "waypoints.csv"), "w") as fcsv:
    for key, v in wp.items():
        fcsv.write(f"#{key},{v['name']}\n")
        for p_ in v["points"]:
            fcsv.write(",".join(str(c) for c in p_) + "\n")
