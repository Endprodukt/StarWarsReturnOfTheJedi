"""fit_music.py - bring a music piece to an exact length without changing its
pitch (WSOLA time stretch), fade out its end, write it as Ogg Vorbis.

    py -3.10 tools/fit_music.py SRC.wav DST.ogg SECONDS [FADE_SECONDS [SPEED [SKIP FADE_IN]]]

With SPEED the piece is played SPEED times as fast and then cut at SECONDS
(the fade ends there) instead of being squeezed to SECONDS as a whole.
SKIP drops that many seconds from the start, FADE_IN fades the new start in
(for a crossfade with the music before it).

Used for PMDSX (the owner's "Death Star destroyed"): it runs from the Death
Star's explosion to the next level's start, 12.85 s (lvl_core.c: 5.25 s to
the level's end, then ST_FINISH 2.6 s and ST_CLEAR 5.0 s in main.c;
measured with `test_level=3`, which prints when the Death Star goes).
"""
import sys

import numpy as np
import soundfile as sf

QUALITY = 0.6       # as convert_music.py


def wsola(x, ratio, frame=2048, tol=512):
    """x: (n, ch) float; ratio: output length / input length."""
    hs = frame // 2                         # output hop (50 % overlap, Hann sums to 1)
    ha = hs / ratio                         # input hop
    win = np.hanning(frame + 1)[:frame].astype(np.float32)
    n_out = int(len(x) * ratio)
    out = np.zeros((n_out + frame, x.shape[1]), np.float32)
    norm = np.zeros(n_out + frame, np.float32)
    mono = x.mean(axis=1)
    pad = np.pad(x, ((tol, frame + tol + int(ha) + 2), (0, 0)))
    mpad = np.pad(mono, (tol, frame + tol + int(ha) + 2))
    prev = 0                                # input position of the last frame taken
    k = 0
    while k * hs < n_out:
        nominal = int(round(k * ha))
        if k == 0:
            pos = 0
        else:
            # the frame that best continues what was laid down last
            want = mpad[tol + prev + hs: tol + prev + hs + frame]
            lo = nominal - tol
            seg = mpad[tol + lo: tol + lo + frame + 2 * tol]
            c = np.correlate(seg, want, mode="valid")
            pos = lo + int(np.argmax(c))
            pos = max(0, pos)
        o = k * hs
        out[o:o + frame] += pad[tol + pos: tol + pos + frame] * win[:, None]
        norm[o:o + frame] += win
        prev = pos
        k += 1
    norm[norm < 1e-3] = 1.0
    return (out / norm[:, None])[:n_out]


def main():
    src, dst, secs = sys.argv[1], sys.argv[2], float(sys.argv[3])
    fade = float(sys.argv[4]) if len(sys.argv) > 4 else 2.0
    x, rate = sf.read(src, dtype="float32", always_2d=True)
    skip = float(sys.argv[6]) if len(sys.argv) > 6 else 0.0
    fade_in = float(sys.argv[7]) if len(sys.argv) > 7 else 0.0
    x = x[int(skip * rate):]
    speed = float(sys.argv[5]) if len(sys.argv) > 5 else len(x) / (secs * rate)
    y = wsola(x, 1.0 / speed)
    n = int(secs * rate)
    y = y[:n] if len(y) >= n else np.pad(y, ((0, n - len(y)), (0, 0)))
    f = int(fade * rate)
    y[-f:] *= (np.linspace(1, 0, f, dtype=np.float32) ** 2)[:, None]
    fi = int(fade_in * rate)
    if fi > 0:
        y[:fi] *= np.sin(np.linspace(0, np.pi / 2, fi, dtype=np.float32))[:, None]
    pk = np.abs(y).max()
    if pk > 0.999:
        y *= 0.999 / pk
    with sf.SoundFile(dst, "w", rate, y.shape[1], format="OGG", subtype="VORBIS",
                      compression_level=1.0 - QUALITY) as o:
        for i in range(0, len(y), 16384):
            o.write(y[i:i + 16384])
    print(f"{dst}: skip {skip:.1f} s, fade in {fade_in:.1f} s, {len(x) / rate:.2f} s -> {len(y) / rate:.2f} s (x{len(y) / len(x):.3f}), fade {fade:.1f} s")


if __name__ == "__main__":
    main()
