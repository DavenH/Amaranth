"""Offline continuous reference for docs/TDD/oscillator-sampling-research.md.

Requires NumPy. Only covers cyclic, full-resolution, unmodulated intercepts.
Inputs are phase, bipolar height and sharpness. No app or preset writes.
"""

import numpy as np

GAIN = 2 / np.pi
CASES = {
    "four": [(0, 0, 0), (.25, 1, 0), (.5, 0, 0), (.75, -1, 0)],
    "two": [(.25, 1, 0), (.75, -1, 0)],
    "ramp": [(.004, 1, 0), (.996, -1, 0)],
    "three": [(.004, 1, 0), (.5, 0, 0), (.996, -1, 0)],
    "rounded": [(.035, .08, .16), (.205, .94, .23), (.45, .34, .28),
                (.7, -.92, .18), (.875, -.52, .2)],
    "sharp": [(.032, -.82, .94), (.174, -.82, .99), (.182, .84, .99),
              (.39, .8, .87), (.618, -.56, .73), (.813, -.64, .64)],
}


def transfer(t):
    a = 2 * np.pi * t
    return t - .2180285*np.sin(a) + .0322599*np.sin(2*a) - .0018794*np.sin(3*a)


def curvelet(h, sharpness):
    """Distance from outer end toward centre, in the continuous curvelet."""
    s = int(127 * sharpness) / 128
    k = np.tan(np.pi / 2 * s * (2 - s))
    v = h * (2 - h) * (GAIN + k) / (1 + k)
    radius = GAIN + k * (1 - v)
    angle = np.arccos(np.clip(v / radius, 0, 1))
    return .5 * (1 - radius * angle / (1 + k / GAIN)), v


# Offline quadrature of the analytic slope. No fitted intermediate shapes.
NODES, WEIGHTS = np.polynomial.legendre.leggauss(96)


def quarter(h, r):
    """Unit initial slope, from sine at r=0 to the straight ramp at r=1."""
    if r == 0:
        return h * np.sinc(h / 2)
    if r == 1:
        return h
    phase = np.outer(h, (NODES + 1) * np.pi / 4)
    slopes = np.arctan2(2*r*np.cos(phase), 1-r*r) / (2*np.arctan(r))
    return h * (slopes @ WEIGHTS) / 2


def compensated(h, sharpness):
    """Invert smoothstep against the straight neighbour for every sharpness."""
    w = h*h*(3 - 2*h)
    v = h + (quarter(h, sharpness) - h) / np.where(h == 0, 1, w)
    return h / 2, v


def knots(points, count, *, legacy=False, correct=False, keep_transfer=False):
    """Blend the two adjacent triplets in both coordinates, before sampling."""
    t = np.arange(count) / count
    rise, fall = t, 1 - t
    if legacy:
        # Production's two inclusive half tables share neither a centre nor a clock.
        rise = 2 * np.arange(count) / (2 * count - .9999)
        fall = rise[::-1]
    weight = t*t*(3 - 2*t) if correct else transfer(t)
    if keep_transfer:
        assert correct and not legacy
        weight = transfer(t)
        # Invert cubic smoothstep so the original transfer drives the same blend.
        rise = .5 - np.sin(np.arcsin(1 - 2*weight) / 3)
        fall = 1 - rise
    basis = compensated if correct else curvelet
    p = np.array(points, dtype=float)
    extended = np.vstack((p[-1], p, p[:2]))
    extended[0, 0] -= 1
    extended[-2:, 0] += 1
    spans = []
    for i in range(len(p)):
        a, b, c, d = extended[i:i+4, :2]
        u, v = basis(fall, extended[i+1, 2])
        left = c + np.outer(u, a-c) + np.outer(v, b-(a+c)/2)
        u, v = basis(rise, extended[i+2, 2])
        right = b + np.outer(u, d-b) + np.outer(v, c-(b+d)/2)
        spans.append(left + weight[:, None] * (right-left))
    x, y = np.vstack(spans).T
    assert np.all(np.diff(np.r_[x, x[0]+1]) > 0)
    return x, y


def adaptive(x, y, count):
    """Redistribute a fixed budget using integrated squared chord error."""
    dx = np.diff(np.r_[x, x[0]+1])
    slope = np.diff(np.r_[y, y[0]]) / dx
    curvature = 2 * (slope - np.roll(slope, 1)) / (dx + np.roll(dx, 1))
    density = abs(curvature)**.4
    mass = np.cumsum(dx * (density + np.roll(density, -1)) / 2)
    phase = np.interp(np.arange(count) * mass[-1] / count, np.r_[0, mass], np.r_[x, x[0]+1])
    return phase, np.interp(phase, x, y, period=1)


def spectrum(pair, size=131072):
    samples = np.interp(np.arange(size) / size, *pair, period=1)
    return 2 * np.fft.rfft(samples) / size


def relative(error, fundamental):
    return 20 * np.log10(np.linalg.norm(error) / abs(fundamental))


def compare(name, points):
    dense = knots(points, 8192)
    ref = spectrum(dense)
    variants = [knots(points, 32, legacy=True), knots(points, 32),
                adaptive(*dense, 32 * len(points)), knots(points, 64)]
    errors = [relative((spectrum(pair)-ref)[1:-1], ref[1]) for pair in variants]
    print(f"{name:8} {relative(ref[2:-1], ref[1]):7.2f}", *(f"{e:8.2f}" for e in errors))


def sample(pair, size):
    """Independent point and centred box reads of the same periodic polygon."""
    x, y = pair
    order = np.argsort(x % 1)
    phase = x[order] % 1
    x = np.concatenate([phase-1, phase, phase+1])
    y = np.tile(y[order], 3)
    dx = np.diff(x)
    area = np.r_[0, np.cumsum(dx * (y[1:] + y[:-1]) / 2)]
    edges = (np.arange(size+1) - .5) / size
    left = np.searchsorted(x, edges, side="right") - 1
    integral = area[left] + (edges-x[left]) * (y[left] + np.interp(edges, x, y)) / 2
    return np.interp(np.arange(size) / size, x, y), np.diff(integral) * size


def sampler_errors(pair, size):
    """Complex error against the polygon, then against its filtered spectrum."""
    ref = spectrum(pair)[:size//2]
    point, box = (2 * np.fft.rfft(a)[:-1] / size for a in sample(pair, size))
    averaged = ref * np.sinc(np.arange(len(ref)) / size)
    return [relative(error[1:], ref[1]) for error in (point-ref, box-ref, box-averaged)]


def saw_harmonics(retention, gap, count):
    """Sine amplitudes for a descending ramp with a centred linear reset."""
    n = np.arange(1, count+1)
    return GAIN * np.sinc(n * gap) * retention**(n-1) / ((1-gap)*n)


def phase_corrected_ramp(r, count, gap=.008):
    """Offline two-control experiment. Keep the blended heights and remap phase."""
    points = [(gap/2, 1, r), (1-gap/2, -1, r)]
    _, y = knots(points, count, correct=True)
    v = np.clip(y.reshape(2, count) / y[0], -1, 1)
    angle = np.pi * r / 2
    ratio = v if r == 0 else np.sin(angle*v) / np.sin(angle)
    beta = np.arcsin(np.clip(ratio, -1, 1))
    beta[:, 0] = [np.pi/2, -np.pi/2]
    centres = np.array([[.5], [1.]])
    direction = np.array([[-1], [1]])
    x = centres + (direction*beta - (1-2*gap)*angle*v) / (2*np.pi)
    x = x.ravel()
    assert np.all(np.diff(np.r_[x, x[0]+1]) > 0)
    return x, y


def sweep_metrics(frames):
    """Soft to sharp. Exclude DC, the fundamental and Nyquist from the scan."""
    bins = np.fft.rfft(frames, axis=1)
    ratios = abs(bins[:, 2:-1] / bins[:, 1, None])
    db = 20 * np.log10(np.maximum(ratios, 1e-15))
    high = np.maximum.accumulate(db, axis=0)
    dips = ((high > -80) & (db < high-1)).any(axis=0)
    rises = ((db[:, 1:] > -80) & (db[:, 1:] > db[:, :-1]+1)).any(axis=0)
    return 20 * np.log10(np.linalg.norm(ratios[0])), dips.sum(), rises.sum()


def audit_ramp():
    print("Ramp knots/span, read, soft THD, dipping harmonics, adjacent rises")
    for count in [32, 64, 128]:
        frames = np.array([sample(phase_corrected_ramp(r, count), 256)
                           for r in np.linspace(0, 1, 509)])
        for name, block in zip(["point", "area"], frames.transpose(1, 0, 2)):
            thd, dips, rises = sweep_metrics(block)
            print(f"{count:3} {name:5} {thd:7.2f} {dips:3} {rises:3}")


def check_family():
    """Check the actual two-triplet blend against independent Fourier targets."""
    count = 256
    worst = 0.
    for r in np.r_[np.linspace(0, 1, 41), .99]:
        points = [(x, y, r) for x, y, _ in CASES["four"]]
        x, y = knots(points, count, correct=True)
        np.testing.assert_allclose(x, np.arange(len(x)) / len(x), atol=1e-14)
        if r == 1:
            np.testing.assert_allclose(y, 1 - 4*abs(x-.25 - np.floor(x+.25)), atol=1e-14)
            continue
        # Fold the target series onto the actual grid, including negative frequencies.
        n = np.arange(1, 8192, 2)
        gain = GAIN * r / np.arctan(r) if r else GAIN
        target = gain * (-1.)**(n//2) * r**(n-1) / n**2
        bins = np.zeros(len(x), dtype=complex)
        np.add.at(bins, n % len(x), -.5j * target)
        np.add.at(bins, -n % len(x), .5j * target)
        worst = max(worst, np.max(abs(y - np.fft.ifft(bins * len(x)).real)))
    print(f"Maximum blended knot error against triangle series {worst:.3g}")
    assert worst < 1e-10


if __name__ == "__main__":
    check_family()
    audit_ramp()
    print("Shape     THD     legacy   aligned  adaptive  aligned2x (dBc)")
    for name, points in CASES.items():
        compare(name, points)
    print("Shape       N    point      box  box vs filtered (dBc)")
    for name in ["four", "rounded", "sharp"]:
        for size in [64, 256, 1024]:
            errors = sampler_errors(knots(CASES[name], 32, legacy=True), size)
            print(f"{name:8} {size:4}", *(f"{e:8.2f}" for e in errors))
    x, y = knots(CASES["four"], 32, correct=True)
    np.testing.assert_allclose(y, GAIN * np.sin(2*np.pi*x), atol=1e-14)
    bins = spectrum((x, y))
    print("Compensated polygon THD", relative(bins[2:-1], bins[1]))
    for size in [64, 256, 1024]:
        for method, samples in zip(["point", "area"], sample((x, y), size)):
            c = np.fft.rfft(samples)
            print(f"Compensated {method} N={size}, THD {relative(c[2:-1], c[1]):.2f}")
    print("Largest spur", np.argmax(abs(bins[2:-1])) + 2)
    x, y = knots(CASES["four"], 32, correct=True, keep_transfer=True)
    np.testing.assert_allclose(y, GAIN * np.sin(2*np.pi*x), atol=1e-14)
    bins = spectrum((x, y))
    print("Compensated with original transfer, polygon THD", relative(bins[2:-1], bins[1]))
    for r in [1., .75, .5, .25, .1, 0.]:
        amplitudes = saw_harmonics(r, .008, 127)
        thd = relative(amplitudes[1:], amplitudes[0]) if r else -np.inf
        print(f"Ramp retention {r:.2f}, THD {thd:.2f}")
