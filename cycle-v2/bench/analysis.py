"""Host-only analysis of planar stereo float32 captures."""
import math
import numpy as np


def anomalies(audio):
    magnitude = np.abs(audio)
    return dict(nan=int(np.isnan(audio).sum()), infinite=int(np.isinf(audio).sum()),
                subnormal=int(((magnitude > 0) & (magnitude < np.finfo(np.float32).tiny)).sum()))


def errors(candidate, reference):
    if candidate.shape != reference.shape:
        raise ValueError("Mismatched captures")
    if not (np.isfinite(candidate).all() and np.isfinite(reference).all()):
        return None
    a, b = candidate.astype(float), reference.astype(float)
    residual = a - b
    rms = float(np.sqrt(np.mean(residual ** 2)))
    # Compare per-window magnitudes, so opposite errors cannot cancel over a long note.
    def spectrum(audio):
        return np.abs(np.fft.rfft(audio.reshape(-1, 1024) * np.hanning(1024))) / 512

    def stereo_correlation(audio):
        left, right = audio
        scale = np.sqrt(np.sum(left ** 2) * np.sum(right ** 2))
        return float(np.sum(left * right) / scale) if scale else None

    return dict(candidateStereoCorrelation=stereo_correlation(a),
                referenceStereoCorrelation=stereo_correlation(b),
                peak=np.abs(residual).max(axis=1).tolist(), rms=rms,
                nullDbFS=20 * math.log10(rms) if rms else None,
                spectralPeak=float(np.max(np.abs(spectrum(a) - spectrum(b)))),
                stereoDifferencePeak=float(np.abs(residual[0] - residual[1]).max()))


def timing(times, block):
    median, p95 = np.percentile(times, [50, 95])
    return dict(batchNsPerBlock=times, medianUs=median / 1000, p95Us=p95 / 1000,
                nsPerSample=median / block)


def compare_times(candidate, reference):
    # Exact one-sided paired sign test. Require practical as well as statistical impact.
    pairs = np.asarray(candidate) - np.asarray(reference)
    n, slower = int(np.count_nonzero(pairs)), int((pairs > 0).sum())
    p = sum(math.comb(n, k) for k in range(slower, n + 1)) / 2**n
    speedup = float(np.median(reference) / np.median(candidate))
    return dict(speedup=speedup, slowdownP=p, warning=p < 0.01 and speedup < 1 / 1.05)
