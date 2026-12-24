"""convert_music.py - package/sounds/music/*/*.wav -> .ogg (Ogg Vorbis, the SDK
streams it; about a tenth of the size). The .wav is removed once its .ogg is
written. Needs soundfile (libsndfile with Vorbis), as convert_sfx.py.

    py -3.10 tools/convert_music.py [package/sounds/music]
"""
import os
import sys

import soundfile as sf

QUALITY = 0.6       # Vorbis quality 0..1 (about 160 kbit/s stereo)


def main():
    root = sys.argv[1] if len(sys.argv) > 1 else os.path.join("package", "sounds", "music")
    for d, _, files in os.walk(root):
        for f in sorted(files):
            if not f.lower().endswith(".wav"):
                continue
            src = os.path.join(d, f)
            dst = os.path.splitext(src)[0] + ".ogg"
            x, rate = sf.read(src, dtype="float32", always_2d=True)
            # in blocks: libsndfile's Vorbis encoder dies on one big write (seen
            # 2026-12-04, PMBEN.wav: the process ended without a word)
            with sf.SoundFile(dst, "w", rate, x.shape[1], format="OGG", subtype="VORBIS",
                              compression_level=1.0 - QUALITY) as o:
                for i in range(0, len(x), 16384):
                    o.write(x[i:i + 16384])
            print(f"{dst}  ({len(x) / rate:.1f}s, {os.path.getsize(src) // 1024} -> {os.path.getsize(dst) // 1024} KiB)")
            os.remove(src)


if __name__ == "__main__":
    main()
