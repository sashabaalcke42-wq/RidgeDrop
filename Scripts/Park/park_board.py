# Draws the trail map picture for the big board at the trailhead (fictional park, our own trail names).
import json, sys, os
import numpy as np
from PIL import Image, ImageDraw, ImageFont
SRC = sys.argv[1]
H = np.load(os.path.join(SRC, "terrain.npy"))[::2, ::2]
meta = json.load(open(os.path.join(SRC, "trails.json")))
X0, Y0, CELL = meta["x0"], meta["y0"], 1.0
h, w = H.shape
gy, gx = np.gradient(H, CELL)
n = np.sqrt(gx * gx + gy * gy + 1)
shade = np.clip((gx * 0.5 - gy * -0.5 + 0.7) / n / 0.9, 0, 1)
shade = np.clip((-gx * -0.5 - gy * 0.5 + 0.7) / n / 0.9, 0, 1)
zn = (H - H.min()) / (H.max() - H.min())
img = np.stack([(170 + 50 * zn) * (0.55 + 0.45 * shade), (160 + 40 * zn) * (0.55 + 0.45 * shade), (110 + 30 * zn) * (0.55 + 0.45 * shade)], -1)
c = np.floor(H / 10.0)
edge = (np.abs(np.diff(c, axis=0, prepend=c[:1])) + np.abs(np.diff(c, axis=1, prepend=c[:, :1]))) > 0
img[edge] *= 0.75
img = np.flipud(img)
S = 2
mapim = Image.fromarray(img.clip(0, 255).astype(np.uint8)).resize((w * S, h * S))
W, Hh = 2400, 1600
board = Image.new("RGB", (W, Hh), (236, 226, 200))
ox, oy = 40, 130
board.paste(mapim.resize((int(w * S * 0.98), int(h * S * 0.98))), (ox, oy))
sc = S * 0.98
d = ImageDraw.Draw(board)
def font(sz):
    for f in ("arialbd.ttf", "arial.ttf", "DejaVuSans-Bold.ttf"):
        try:
            return ImageFont.truetype(f, sz)
        except Exception:
            pass
    return ImageFont.load_default()
cols = {"green": (30, 140, 50), "blue": (30, 70, 200), "black": (15, 15, 15)}
toimg = lambda x, y: (ox + (x - X0) * sc, oy + (320 - y) * sc)
legend = []
for key, t in meta["trails"].items():
    if t["kind"] == "hubpath":
        col = (150, 120, 80); wdt = 4
    elif t["kind"] in ("road", "path"):
        col = (200, 150, 60); wdt = 7
    else:
        col = cols[t["grade"]]; wdt = 7
    pts = [toimg(x, y) for x, y in zip(t["x"][::8], t["y"][::8])]
    d.line(pts, fill=(255, 255, 255), width=wdt + 4)
    d.line(pts, fill=col, width=wdt)
    if t["kind"] != "hubpath":
        legend.append((t["name"], t["grade"], t["kind"], t["s"][-1], t["z"][0] - t["z"][-1]))
        m = len(pts) // 2
        d.text((pts[m][0] + 8, pts[m][1] - 14), t["name"], fill=(20, 20, 20), font=font(22))
# You are here.
hx, hy = toimg(0, -207)
d.ellipse([hx - 14, hy - 14, hx + 14, hy + 14], fill=(220, 30, 20), outline=(255, 255, 255), width=3)
d.text((hx + 18, hy - 12), "YOU ARE HERE", fill=(200, 20, 10), font=font(24))
d.text((40, 30), "RIDGE DROP BIKE PARK", fill=(60, 40, 20), font=font(72))
d.text((W - 820, 50), "Gumtree Valley, South Australia (fictional)", fill=(90, 70, 50), font=font(26))
lx, ly = ox + w * sc + 40, 160
d.text((lx, ly), "TRAILS", fill=(60, 40, 20), font=font(44)); ly += 70
kinds = dict(jump="Jump line", flow="Flow", dh="Downhill", xc="Cross-country loop", tech="Technical", road="Climb road", path="Climb track")
for name, grade, kind, L, drop in legend:
    col = cols.get(grade, (0, 0, 0)) if kind not in ("road", "path") else (200, 150, 60)
    if grade == "black":
        d.polygon([(lx + 18, ly), (lx + 36, ly + 18), (lx + 18, ly + 36), (lx, ly + 18)], fill=col)
    elif grade == "blue":
        d.rectangle([lx + 2, ly + 2, lx + 34, ly + 34], fill=col)
    else:
        d.ellipse([lx, ly, lx + 36, ly + 36], fill=col)
    d.text((lx + 50, ly - 2), name, fill=(20, 20, 20), font=font(30))
    d.text((lx + 50, ly + 32), f"{kinds.get(kind, kind)} - {L/1000:.1f} km, {abs(drop):.0f} m {'down' if drop > 0 else 'up'}", fill=(70, 60, 50), font=font(22))
    ly += 82
ly += 20
d.text((lx, ly), "Green circle = easy   Blue square = intermediate   Black diamond = difficult", fill=(60, 40, 20), font=font(18))
d.text((lx, ly + 30), "Ride within your ability. Trails are one-way except climbs.", fill=(60, 40, 20), font=font(18))
board.save(os.path.join(SRC, "trail_map_board.png"))
print("board ok")
