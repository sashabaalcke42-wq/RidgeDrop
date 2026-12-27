# Draws a top-down map of the park: hillshade, contours, trails and labels. Used to check the layout.
import sys, json
import numpy as np
from PIL import Image, ImageDraw
import park_terrain as T


def render(H, path, trails=None, scale=2, labels=None):
    h, w = H.shape
    gy, gx = np.gradient(H, T.CELL)
    # Sun from the north-west.
    lx, ly, lz = -0.5, 0.5, 0.7
    n = np.sqrt(gx * gx + gy * gy + 1)
    shade = np.clip((-gx * lx - gy * ly + lz) / n / 0.9, 0, 1)
    zn = (H - H.min()) / (H.max() - H.min())
    r = (110 + 90 * zn) * (0.45 + 0.55 * shade)
    g = (120 + 60 * zn) * (0.45 + 0.55 * shade)
    b = (70 + 40 * zn) * (0.45 + 0.55 * shade)
    img = np.stack([r, g, b], -1)
    # Contours every 5 m.
    c = np.floor(H / 5.0)
    edge = (np.abs(np.diff(c, axis=0, prepend=c[:1])) + np.abs(np.diff(c, axis=1, prepend=c[:, :1]))) > 0
    img[edge] *= 0.6
    img = np.flipud(img)  # north up
    im = Image.fromarray(img.clip(0, 255).astype(np.uint8)).resize((w * scale, h * scale))
    d = ImageDraw.Draw(im)
    toimg = lambda x, y: ((x - T.X0) / T.CELL * scale, (T.Y1 - y) / T.CELL * scale)
    if trails:
        for t in trails:
            pts = [toimg(p[0], p[1]) for p in t["pts"]]
            d.line(pts, fill=tuple(t.get("color", (255, 255, 255))), width=max(2, int(t.get("w", 1.5) * scale)))
    if labels:
        for (x, y, s) in labels:
            px, py = toimg(x, y)
            d.text((px + 4, py - 6), s, fill=(255, 255, 255))
    im.save(path)


if __name__ == "__main__":
    xs, ys, gx, gy = T.grid()
    H = T.natural_height(gx, gy)
    print("height range", H.min(), H.max(), "hub", T.sample(H, *T.HUB), "summit", T.sample(H, *T.SUMMIT))
    labels = [(x, y, f"{T.sample(H, x, y):.0f}") for x in range(-320, 361, 80) for y in range(-280, 321, 80)]
    render(H, sys.argv[1], labels=labels)
