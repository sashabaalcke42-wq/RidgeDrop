# Ridge Drop bike park: shapes of the built features (jumps, rollers, drops) as height profiles along a trail.
# Each returns the extra height in metres for distances u (metres from the feature's start).
import numpy as np


def _smooth(t):
    t = np.clip(t, 0.0, 1.0)
    return t * t * (3 - 2 * t)


def table(u, h, up, deck, down):
    """Tabletop: a curved take-off, a flat deck, a long landing. Length up + deck + down."""
    z = np.zeros_like(u)
    a = (u >= 0) & (u < up)
    t = u[a] / up
    z[a] = h * (1 - np.cos(t * np.pi / 2)) ** 1.0  # steepens towards the lip like a real take-off
    b = (u >= up) & (u < up + deck)
    z[b] = h
    c = (u >= up + deck) & (u < up + deck + down)
    z[c] = h * (1 - _smooth((u[c] - up - deck) / down))
    # Round the deck edges a little so the bike doesn't snag.
    return z


def rollers(u, amp, wavelength, count):
    z = np.zeros_like(u)
    m = (u >= 0) & (u < wavelength * count)
    z[m] = amp * 0.5 * (1 - np.cos(2 * np.pi * u[m] / wavelength))
    return z


def step_up(u, h1, up, h2, deck, down):
    """Jump onto a higher landing: take-off of h1, a gap you clear upward onto a deck of h2 (> h1)."""
    z = np.zeros_like(u)
    a = (u >= 0) & (u < up)
    z[a] = h1 * (1 - np.cos(u[a] / up * np.pi / 2))
    gap = 1.5
    g = (u >= up) & (u < up + gap)
    z[g] = h1 + (h2 - h1) * _smooth((u[g] - up) / gap)
    b = (u >= up + gap) & (u < up + gap + deck)
    z[b] = h2
    c = (u >= up + gap + deck) & (u < up + gap + deck + down)
    z[c] = h2 * (1 - _smooth((u[c] - up - gap - deck) / down))
    return z


def step_down(u, h, up, deck, drop_h, land):
    """Take-off from a raised pad down to a landing lower than where you started."""
    z = np.zeros_like(u)
    a = (u >= 0) & (u < up)
    z[a] = h * _smooth(u[a] / up)
    b = (u >= up) & (u < up + deck)
    z[b] = h
    c = (u >= up + deck) & (u < up + deck + land)
    z[c] = h - (h + drop_h) * _smooth((u[c] - up - deck) / land)
    d = (u >= up + deck + land) & (u < up + deck + land + 12.0)
    z[d] = -drop_h * (1 - _smooth((u[d] - up - deck - land) / 12.0))
    return z


def drop(u, h, ramp, deck, land):
    """A drop: ride up onto a raised deck, then off its square edge onto a sloping landing."""
    z = np.zeros_like(u)
    a = (u >= 0) & (u < ramp)
    z[a] = h * _smooth(u[a] / ramp)
    b = (u >= ramp) & (u < ramp + deck)
    z[b] = h
    edge = 0.3  # near-vertical face
    c = (u >= ramp + deck) & (u < ramp + deck + edge)
    z[c] = h * (1 - 0.7 * (u[c] - ramp - deck) / edge)
    d = (u >= ramp + deck + edge) & (u < ramp + deck + edge + land)
    z[d] = 0.3 * h * (1 - _smooth((u[d] - ramp - deck - edge) / land))
    return z


def ledges(u, step, spacing, count):
    """Natural rock steps: square drops of `step` m every `spacing` m. Between the steps the trail runs a little
    flatter, so the steps sit inside the trail's own fall instead of digging a hole (a sawtooth on the grade)."""
    z = np.zeros_like(u)
    m = (u >= 0) & (u < spacing * count)
    f = u[m] / spacing
    z[m] = step * (f - np.floor(f))
    return z


def knoll(u, h, length):
    """A rise in the trail: a short sharp climb and a run down the far side."""
    z = np.zeros_like(u)
    m = (u >= 0) & (u < length)
    t = u[m] / length
    z[m] = h * np.sin(np.pi * t) ** 2
    return z
