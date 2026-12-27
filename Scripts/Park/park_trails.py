# Ridge Drop bike park: turns the layout into ridable trail centrelines (position, height, bank, width, surface).
import math
import numpy as np
import park_terrain as T

DS = 0.25  # spacing of trail samples, metres


def catmull_rom(pts, ds=DS):
    """Smooth curve through the control points, resampled at even spacing ds."""
    p = np.array(pts, dtype=float)
    p = np.vstack([2 * p[0] - p[1], p, 2 * p[-1] - p[-2]])
    dense = []
    for i in range(1, len(p) - 2):
        p0, p1, p2, p3 = p[i - 1], p[i], p[i + 1], p[i + 2]
        # Centripetal parameterisation avoids loops and cusps.
        def tj(ti, a, b):
            return ti + max(np.linalg.norm(b - a), 1e-6) ** 0.5
        t0 = 0.0
        t1 = tj(t0, p0, p1)
        t2 = tj(t1, p1, p2)
        t3 = tj(t2, p2, p3)
        n = max(8, int(np.linalg.norm(p2 - p1) / 0.1))
        for t in np.linspace(t1, t2, n, endpoint=False):
            a1 = (t1 - t) / (t1 - t0) * p0 + (t - t0) / (t1 - t0) * p1
            a2 = (t2 - t) / (t2 - t1) * p1 + (t - t1) / (t2 - t1) * p2
            a3 = (t3 - t) / (t3 - t2) * p2 + (t - t2) / (t3 - t2) * p3
            b1 = (t2 - t) / (t2 - t0) * a1 + (t - t0) / (t2 - t0) * a2
            b2 = (t3 - t) / (t3 - t1) * a2 + (t - t1) / (t3 - t1) * a3
            dense.append((t2 - t) / (t2 - t1) * b1 + (t - t1) / (t2 - t1) * b2)
    dense.append(p[-2])
    dense = np.array(dense)
    seg = np.hypot(*np.diff(dense, axis=0).T)
    s = np.concatenate([[0], np.cumsum(seg)])
    L = s[-1]
    ss = np.arange(0, L, ds)
    ss = np.append(ss, L)
    x = np.interp(ss, s, dense[:, 0])
    y = np.interp(ss, s, dense[:, 1])
    return ss, x, y


def gsmooth(a, sigma_m, ds=DS):
    """Gaussian smoothing along the trail, sigma in metres; the ends are held."""
    if sigma_m <= 0:
        return a.copy()
    r = int(3 * sigma_m / ds)
    k = np.exp(-0.5 * (np.arange(-r, r + 1) * ds / sigma_m) ** 2)
    k /= k.sum()
    pad = np.concatenate([np.full(r, a[0]), a, np.full(r, a[-1])])
    return np.convolve(pad, k, mode="valid")


def heading_and_curvature(x, y):
    dx, dy = np.gradient(x, DS), np.gradient(y, DS)
    hd = np.unwrap(np.arctan2(dy, dx))
    k = np.gradient(hd, DS)  # + = turning left
    return hd, k


def fit_profile(zt, gmin, gmax, sigma, iters=60):
    """Height along the trail: close to the ground, smoothed, with the grade kept in [gmin, gmax]."""
    z = gsmooth(zt, sigma)
    lo, hi = gmin * DS, gmax * DS
    for _ in range(iters):
        f = z.copy()
        for i in range(1, len(f)):
            f[i] = min(max(f[i], f[i - 1] + lo), f[i - 1] + hi)
        b = z.copy()
        for i in range(len(b) - 2, -1, -1):
            b[i] = min(max(b[i], b[i + 1] - hi), b[i + 1] - lo)
        z = 0.5 * (f + b)
        z = 0.85 * z + 0.15 * gsmooth(zt, sigma)
    # Final strict pass so the limits really hold.
    for i in range(1, len(z)):
        z[i] = min(max(z[i], z[i - 1] + lo), z[i - 1] + hi)
    return gsmooth(z, 1.0)


def stats(name, s, z, zt):
    g = np.gradient(z, DS)
    d = z - zt
    return (f"{name:12s} len {s[-1]:6.0f} m  drop {z[0]-z[-1]:6.1f} m  grade min {g.min()*100:5.1f}% max {g.max()*100:5.1f}% "
            f"avg {(z[-1]-z[0])/s[-1]*100:5.1f}%  fill max {d.max():4.1f} cut max {-d.min():4.1f} m")


def relax_tight_turns(x, y, rmin=4.0, iters=200):
    """Opens up any turn tighter than rmin metres by easing the line locally (the rest stays where it is)."""
    x, y = x.copy(), y.copy()
    for _ in range(iters):
        hd, k = heading_and_curvature(x, y)
        k = gsmooth(k, 1.0)
        bad = np.abs(k) > 1.0 / rmin
        if not bad.any():
            break
        m = np.convolve(bad.astype(float), np.ones(25), mode="same") > 0
        m[:3] = False
        m[-3:] = False
        xs = gsmooth(x, 1.5)
        ys = gsmooth(y, 1.5)
        x = np.where(m, 0.5 * x + 0.5 * xs, x)
        y = np.where(m, 0.5 * y + 0.5 * ys, y)
    # Re-space evenly.
    seg = np.hypot(np.diff(x), np.diff(y))
    s = np.concatenate([[0], np.cumsum(seg)])
    ss = np.append(np.arange(0, s[-1], DS), s[-1])
    return ss, np.interp(ss, s, x), np.interp(ss, s, y)
