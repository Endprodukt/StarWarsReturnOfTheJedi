"""Builds the Return of the Jedi (Vector Edition) 4K 60 FPS trailer.

    python tools/make_trailer.py WORKDIR OUT.mp4 [--preview PREVIEW_DIR]

Structure (90.50 s total, synced to trailer.wav):
  0.00 -  5.00 s : Silent light-blue intro card ("A long time ago...")
  5.00 - 13.00 s : BOOM! trailer.wav starts; game vector logo slams in & recedes
  9.20 - 46.00 s : 3D perspective yellow Star Wars crawl over 16:9 starfield
 46.00 - 83.50 s : Curated 4K 60 FPS supersampled gameplay montage + subtle film SFX
 83.50 - 90.50 s : White closing card ("Coming to an arcade near you soon.")
                   fading out with the music.

Internal vector rendering runs at 5760x4320 (2x supersampled 4K 4:3 viewport ->
2880x2160 centered in 3840x2160) with sub-pixel anti-aliasing and subtle,
razor-sharp CRT phosphor glow. Game music is completely excluded; only film SFX
from sfx.csv are mixed cleanly underneath trailer.wav.
"""
import argparse
import concurrent.futures
import csv
import math
import os
import struct
import subprocess
import sys
import wave

import cv2
import imageio_ffmpeg
import numpy as np
from PIL import Image, ImageDraw, ImageFont

FPS = 60
W, H = 3840, 2160
VP_W, VP_H = 2880, 2160     # 4:3 game viewport centered inside 4K 16:9
VP_X0 = (W - VP_W) // 2     # 480
SS = 2                      # 2x internal supersampling -> 5760x4320!
SR = 44100

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, ".."))
MUSIC_WAV = os.path.join(ROOT, "trailer.wav")
SFX_DIR = os.path.join(ROOT, "build-pcw", "sounds", "sfx")

FONT_FRAMD = r"C:\Windows\Fonts\framd.ttf"
FONT_BOLD = r"C:\Windows\Fonts\arialbd.ttf"

SEG_DT = np.dtype([
    ("x0", "<i2"), ("y0", "<i2"), ("x1", "<i2"), ("y1", "<i2"),
    ("r", "u1"), ("g", "u1"), ("b", "u1"), ("pad", "u1"),
])

# Timeline milestones (seconds)
T_BOOM = 5.00           # trailer.wav starts here (0.00 s of music)
T_CRAWL_START = 9.20    # music 4.20 s: crawl emerges below receding logo
T_ACTION_START = 46.00  # music 41.00 s: massive orchestral reprise -> gameplay!
T_ENDCARD_START = 83.50 # music 78.50 s: music softens -> closing card
T_TOTAL = 90.50         # music 85.50 s: end of trailer.wav

# Hand-picked high-action cuts totaling exactly 37.50 s (2250 frames @ 60 fps):
# (folder, start_frame, duration_frames, label)
ACTION_CUTS = [
    ("fleet",  265, 192, "Rebel Fleet Hyperspace Jump"),        # 3.20 s (41.0-44.2)
    ("L0r1",   295, 132, "Endor Speeder Bike Chase"),           # 2.20 s (44.2-46.4)
    ("L0r1",  1915, 132, "Endor Forest Scout Takedown"),        # 2.20 s (46.4-48.6)
    ("L1r1",  1150, 150, "Battle of Endor TIE Interceptor"),    # 2.50 s (48.6-51.1)
    ("L1r2v2", 1845, 168, "Millennium Falcon Star Destroyer"),  # 2.80 s (51.1-53.9)
    ("L2r1",   990, 150, "AT-ST Cockpit Forest Assault"),       # 2.50 s (53.9-56.4)
    ("L2r1v2", 1340, 150, "AT-ST Exterior Forest March"),       # 2.50 s (56.4-58.9)
    ("L2r1v2", 2535, 150, "Shield Generator Bunker Destroyed"), # 2.50 s (58.9-61.4)
    ("L1r1",  1760, 150, "Star Destroyer Bridge Flyby"),        # 2.50 s (61.4-63.9)
    ("L1r2v2", 2580, 138, "Falcon Approach Death Star II"),     # 2.30 s (63.9-66.2)
    ("L3r1",    70, 138, "Diving into Death Star II"),          # 2.30 s (66.2-68.5)
    ("L3r1",  1320, 138, "Death Star II Core Shaft"),           # 2.30 s (68.5-70.8)
    ("L3r1",  2255, 162, "Main Reactor Core Destruction"),      # 2.70 s (70.8-73.5)
    ("L3r1",  2630, 300, "Death Star II Explosion & Escape"),   # 5.00 s (73.5-78.5)
]

CRAWL_PARAGRAPHS = [
    ("body", "Glowing phosphor lines in the dark. Razor-sharp vectors carved out the Death Star and the frozen plains of Hoth. Star Wars and The Empire Strikes Back defined an era."),
    ("body", "But when Return of the Jedi arrived in 1984, the electron beam had gone dark. Atari abandoned vectors for pixels and raster graphics\u2014believing it was the future."),
    ("body", "The trilogy was left unfinished. A missing chapter in pure light."),
    ("body", "For over four decades, we waited. For the hum of the deflection coils. For the forest moon of Endor, the shield generator bunker, and the final run into the second Death Star\u2014the way it was always meant to be."),
    ("center", "The wait is over."),
    ("center", "No raster. No compromises. Pure vector power."),
    ("title", "RETURN OF THE JEDI \u2013 THE VECTOR EDITION."),
]


# ---------------------------------------------------------------------------
# Vector loading & ultra-high-res supersampled CRT renderer
# ---------------------------------------------------------------------------

def load_vec_range(vec_path, start_idx, count):
    """Read frames [start_idx .. start_idx + count - 1] from binary frames.vec."""
    frames = []
    end_idx = start_idx + count
    with open(vec_path, "rb") as f:
        while len(frames) < count:
            hdr = f.read(8)
            if len(hdr) < 8:
                break
            idx, n = struct.unpack("<II", hdr)
            if start_idx <= idx < end_idx:
                frames.append(np.frombuffer(f.read(n * 12), dtype=SEG_DT).copy())
            else:
                f.seek(n * 12, 1)
    while len(frames) < count and frames:
        frames.append(frames[-1])
    return frames


def render_vec_viewport(segs, ss=SS, gain=1.18, b1_w=0.26, b2_w=0.12, fade=1.0):
    """Render 12-bit vector segments at (VP_W*ss x VP_H*ss) -> (VP_W x VP_H) RGB."""
    rw, rh = VP_W * ss, VP_H * ss
    canvas = np.zeros((rh, rw, 3), np.uint8)
    if len(segs) > 0:
        sx = (rw - 1) / 4095.0 * 16.0
        sy = (rh - 1) / 4095.0 * 16.0
        br = np.maximum(np.maximum(segs["r"], segs["g"]), segs["b"])
        order = np.argsort(br, kind="stable")
        x0 = np.rint(segs["x0"][order] * sx).astype(np.int32)
        y0 = np.rint((4095 - segs["y0"][order]) * sy).astype(np.int32)
        x1 = np.rint(segs["x1"][order] * sx).astype(np.int32)
        y1 = np.rint((4095 - segs["y1"][order]) * sy).astype(np.int32)
        rr = segs["r"][order]
        gg = segs["g"][order]
        bb = segs["b"][order]
        thick = max(2, ss + 1)
        # Render directly in RGB channel order so ffmpeg gets RGB24 cleanly
        for i in range(len(order)):
            cv2.line(
                canvas,
                (int(x0[i]), int(y0[i])),
                (int(x1[i]), int(y1[i])),
                (int(rr[i]), int(gg[i]), int(bb[i])),
                thick,
                cv2.LINE_AA,
                shift=4,
            )
    img = cv2.resize(canvas, (VP_W, VP_H), interpolation=cv2.INTER_AREA).astype(np.float32) * (1.0 / 255.0)
    # Subtle, tight CRT phosphor glow (far less bloom than v1!)
    h2 = cv2.resize(img, (VP_W // 2, VP_H // 2), interpolation=cv2.INTER_AREA)
    g1 = cv2.GaussianBlur(h2, (0, 0), 1.8)
    h4 = cv2.resize(h2, (VP_W // 4, VP_H // 4), interpolation=cv2.INTER_AREA)
    g2 = cv2.GaussianBlur(h4, (0, 0), 3.8)
    halo = (
        cv2.resize(g1, (VP_W, VP_H), interpolation=cv2.INTER_LINEAR) * b1_w
        + cv2.resize(g2, (VP_W, VP_H), interpolation=cv2.INTER_LINEAR) * b2_w
    )
    out = img * gain + halo
    if fade < 0.999:
        out *= max(0.0, fade)
    return np.clip(out * 255.0, 0.0, 255.0).astype(np.uint8)


def _worker_render_vec(args):
    segs, fade = args
    vp = render_vec_viewport(segs, ss=SS, fade=fade)
    frame = np.zeros((H, W, 3), np.uint8)
    frame[:, VP_X0:VP_X0 + VP_W] = vp
    return frame


# ---------------------------------------------------------------------------
# Intro Card, Widescreen Starfield, Receding Vector Logo, 3D Crawl, End Card
# ---------------------------------------------------------------------------

def smoothstep(x):
    x = max(0.0, min(1.0, x))
    return x * x * (3.0 - 2.0 * x)


def make_card_rgb(lines, color_rgb, font_size=108, line_h=140):
    img = Image.new("RGB", (W, H), (0, 0, 0))
    draw = ImageDraw.Draw(img)
    font = ImageFont.truetype(FONT_FRAMD, font_size)
    tot_h = line_h * (len(lines) - 1) + font_size
    y0 = (H - tot_h) // 2
    for i, ln in enumerate(lines):
        bb = draw.textbbox((0, 0), ln, font=font)
        tw = bb[2] - bb[0]
        draw.text(((W - tw) // 2, y0 + i * line_h - bb[1] // 2), ln, fill=color_rgb, font=font)
    return np.array(img, dtype=np.uint8)


def make_starfield_base():
    """Crisp 16:9 widescreen deep-space starfield matching the vector aesthetic."""
    rng = np.random.default_rng(19830525)
    n = 460
    xs = rng.uniform(0, W, n)
    ys = rng.uniform(0, H, n)
    br = rng.uniform(75, 240, n)
    rad = rng.choice([1, 1, 1, 1, 2, 2], n)
    stars = np.zeros((H, W, 3), np.uint8)
    for x, y, b, r in zip(xs, ys, br, rad):
        c = int(b)
        cv2.circle(stars, (int(x), int(y)), int(r), (min(255, int(c * 1.02)), c, c), -1, cv2.LINE_AA)
    return stars


def load_logo_geometry(work_dir):
    segs = load_vec_range(os.path.join(work_dir, "logo", "frames.vec"), 0, 1)[0]
    lx0 = (segs["x0"].astype(np.float32) - 2048.0) * (4.0 / 3.0)
    ly0 = 2048.0 - segs["y0"].astype(np.float32)
    lx1 = (segs["x1"].astype(np.float32) - 2048.0) * (4.0 / 3.0)
    ly1 = 2048.0 - segs["y1"].astype(np.float32)
    half_w = float(max(np.max(np.abs(lx0)), np.max(np.abs(lx1))))
    return lx0, ly0, lx1, ly1, segs["r"], segs["g"], segs["b"], half_w


def composite_logo(bg_rgb, logo_geom, scale_w_frac, cy_px, alpha):
    if alpha <= 0.004 or scale_w_frac <= 0.008:
        return bg_rgb
    lx0, ly0, lx1, ly1, rr, gg, bb, half_w = logo_geom
    canvas = np.zeros((H, W, 3), np.uint8)
    s = (W * scale_w_frac * 0.5) / half_w
    cx = W * 0.5
    thick = max(2, int(round(3.4 * min(1.35, max(0.55, scale_w_frac / 0.65)))))
    p0x = np.rint((cx + lx0 * s) * 16.0).astype(np.int32)
    p0y = np.rint((cy_px + ly0 * s) * 16.0).astype(np.int32)
    p1x = np.rint((cx + lx1 * s) * 16.0).astype(np.int32)
    p1y = np.rint((cy_px + ly1 * s) * 16.0).astype(np.int32)
    for i in range(len(rr)):
        cv2.line(
            canvas,
            (int(p0x[i]), int(p0y[i])),
            (int(p1x[i]), int(p1y[i])),
            (int(rr[i]), int(gg[i]), int(bb[i])),
            thick,
            cv2.LINE_AA,
            shift=4,
        )
    f = canvas.astype(np.float32) * (1.0 / 255.0)
    h2 = cv2.resize(f, (W // 2, H // 2), interpolation=cv2.INTER_AREA)
    g1 = cv2.GaussianBlur(h2, (0, 0), 2.0)
    h4 = cv2.resize(h2, (W // 4, H // 4), interpolation=cv2.INTER_AREA)
    g2 = cv2.GaussianBlur(h4, (0, 0), 4.2)
    halo = (
        cv2.resize(g1, (W, H), interpolation=cv2.INTER_LINEAR) * 0.26
        + cv2.resize(g2, (W, H), interpolation=cv2.INTER_LINEAR) * 0.12
    )
    out = bg_rgb.astype(np.float32) * (1.0 / 255.0) + (f * 1.16 + halo) * alpha
    return np.clip(out * 255.0, 0.0, 255.0).astype(np.uint8)


def build_crawl_assets():
    """Pre-render crisp high-res yellow crawl texture + alpha mask + horizon fade."""
    cw = 2400
    margin = 140
    max_w = cw - 2 * margin
    f_body = ImageFont.truetype(FONT_FRAMD, 96)
    f_title = ImageFont.truetype(FONT_BOLD, 88)
    yellow = (255, 232, 31)

    dummy = ImageDraw.Draw(Image.new("RGB", (10, 10)))

    def wrap_words(text, font):
        words = text.split(" ")
        lines_out, cur = [], []
        for w in words:
            cand = " ".join(cur + [w])
            if dummy.textlength(cand, font=font) <= max_w or not cur:
                cur.append(w)
            else:
                lines_out.append(cur)
                cur = [w]
        if cur:
            lines_out.append(cur)
        return lines_out

    layout = []
    y = 120
    for kind, txt in CRAWL_PARAGRAPHS:
        fnt = f_title if kind == "title" else f_body
        lh = 142 if kind == "title" else 132
        wlines = wrap_words(txt, fnt)
        for li, ws in enumerate(wlines):
            justify = (kind == "body" and li < len(wlines) - 1 and len(ws) > 1)
            layout.append((kind, y, ws, fnt, justify))
            y += lh
        y += 118 if kind == "body" else 88

    ch = y + 220
    tex_rgb = Image.new("RGB", (cw, ch), (0, 0, 0))
    tex_a = Image.new("L", (cw, ch), 0)
    dr_rgb = ImageDraw.Draw(tex_rgb)
    dr_a = ImageDraw.Draw(tex_a)

    for kind, ly, ws, fnt, justify in layout:
        sw = 2 if kind != "title" else 1
        if justify:
            widths = [dr_rgb.textlength(w, font=fnt) for w in ws]
            gap = (max_w - sum(widths)) / (len(ws) - 1)
            x = float(margin)
            for w, ww in zip(ws, widths):
                dr_rgb.text((x, ly), w, fill=yellow, font=fnt, stroke_width=sw, stroke_fill=yellow)
                dr_a.text((x, ly), w, fill=255, font=fnt, stroke_width=sw, stroke_fill=255)
                x += ww + gap
        else:
            s = " ".join(ws)
            tw = dr_rgb.textlength(s, font=fnt)
            x = (cw - tw) * 0.5 if kind in ("center", "title") else float(margin)
            dr_rgb.text((x, ly), s, fill=yellow, font=fnt, stroke_width=sw, stroke_fill=yellow)
            dr_a.text((x, ly), s, fill=255, font=fnt, stroke_width=sw, stroke_fill=255)

    rgb_np = np.array(tex_rgb, dtype=np.uint8)
    a_np = np.array(tex_a, dtype=np.uint8)
    # Soft pre-filtered versions for anti-aliased distant minification
    rgb_soft = cv2.GaussianBlur(rgb_np, (0, 0), 1.6)
    a_soft = cv2.GaussianBlur(a_np, (0, 0), 1.6)

    # Authentic 1977 Star Wars gentle perspective trapezoid (clean side margins!)
    dst_pts = np.float32([
        [W * 0.5 - W * 0.145, H * 0.14],   # top-left (vanishing horizon)
        [W * 0.5 + W * 0.145, H * 0.14],   # top-right
        [W * 0.5 + W * 0.455, H * 1.04],   # bottom-right (generous margins!)
        [W * 0.5 - W * 0.455, H * 1.04],   # bottom-left
    ])
    yy = np.linspace(0.0, 1.0, H, dtype=np.float32)[:, None]
    horizon_fade = (np.clip((yy - 0.16) / 0.25, 0.0, 1.0) ** 1.35)[:, :, None]
    sharp_mix = np.clip((yy - 0.18) / 0.36, 0.0, 1.0)[:, :, None]

    return {
        "cw": cw, "ch": ch, "vis_h": 3400.0,
        "rgb": rgb_np, "a": a_np,
        "rgb_soft": rgb_soft, "a_soft": a_soft,
        "dst_pts": dst_pts, "horizon_fade": horizon_fade, "sharp_mix": sharp_mix,
    }


def composite_crawl(bg_rgb, crawl, scroll_y, global_alpha=1.0):
    if global_alpha <= 0.004:
        return bg_rgb
    cw = crawl["cw"]
    vis_h = crawl["vis_h"]
    src_pts = np.float32([
        [0.0, scroll_y - vis_h],
        [float(cw), scroll_y - vis_h],
        [float(cw), scroll_y],
        [0.0, scroll_y],
    ])
    M = cv2.getPerspectiveTransform(src_pts, crawl["dst_pts"])
    w_rgb_s = cv2.warpPerspective(crawl["rgb"], M, (W, H), flags=cv2.INTER_CUBIC,
                                  borderMode=cv2.BORDER_CONSTANT, borderValue=(0, 0, 0))
    w_rgb_f = cv2.warpPerspective(crawl["rgb_soft"], M, (W, H), flags=cv2.INTER_LINEAR,
                                  borderMode=cv2.BORDER_CONSTANT, borderValue=(0, 0, 0))
    w_a_s = cv2.warpPerspective(crawl["a"], M, (W, H), flags=cv2.INTER_CUBIC,
                                borderMode=cv2.BORDER_CONSTANT, borderValue=0)
    w_a_f = cv2.warpPerspective(crawl["a_soft"], M, (W, H), flags=cv2.INTER_LINEAR,
                                borderMode=cv2.BORDER_CONSTANT, borderValue=0)
    sm = crawl["sharp_mix"]
    sm2 = sm[:, :, 0]
    rgb = w_rgb_s.astype(np.float32) * sm + w_rgb_f.astype(np.float32) * (1.0 - sm)
    alpha = (w_a_s.astype(np.float32) * sm2 + w_a_f.astype(np.float32) * (1.0 - sm2)) * (1.0 / 255.0)
    alpha = alpha[:, :, None] * crawl["horizon_fade"] * global_alpha
    # Opaque over stars (no star dots poking through yellow letters!), subtle warm phosphor lift
    out = bg_rgb.astype(np.float32) * (1.0 - alpha) + rgb * (crawl["horizon_fade"] * global_alpha)
    return np.clip(out, 0.0, 255.0).astype(np.uint8)


def render_intro_frame(t, stars, logo_geom, crawl, card1_rgb):
    """Render any frame t in [0.0, T_ACTION_START)."""
    if t < T_BOOM:
        # 0.00..0.65 fade in, 0.65..4.25 hold (~4s visible), 4.25..4.90 fade out, 4.90..5.00 black beat
        if t < 0.65:
            k = smoothstep(t / 0.65)
        elif t < 4.25:
            k = 1.0
        elif t < 4.90:
            k = 1.0 - smoothstep((t - 4.25) / 0.65)
        else:
            k = 0.0
        if k <= 0.001:
            return np.zeros((H, W, 3), np.uint8)
        if k >= 0.999:
            return card1_rgb
        return np.clip(card1_rgb.astype(np.float32) * k, 0, 255).astype(np.uint8)

    tm = t - T_BOOM  # time since BOOM (trailer.wav time)
    frame = stars.copy()

    # Receding vector logo: slams in HUGE at tm=0.0, holds briefly, recedes into deep space
    if tm < 8.5:
        if tm < 0.08:
            # Instant dramatic pop-in on the brass hit
            alpha_in = 0.45 + 0.55 * (tm / 0.08)
        else:
            alpha_in = 1.0
        t_rec = max(0.0, tm - 0.55)
        # True 3D perspective recession: 1 / (1 + v*t)
        depth_scale = 1.0 / (1.0 + 0.68 * t_rec + 0.06 * t_rec * t_rec)
        scale_w = 0.84 * depth_scale
        # Drift gently up toward the crawl's vanishing point as it recedes
        cy = H * (0.50 - 0.24 * (1.0 - depth_scale))
        alpha_out = 1.0 if tm < 6.0 else 1.0 - smoothstep((tm - 6.0) / 2.2)
        frame = composite_logo(frame, logo_geom, scale_w, cy, alpha_in * alpha_out)

    # Yellow 3D Perspective Crawl: tm in [4.20 .. 41.00]
    if t >= T_CRAWL_START:
        tc = t - T_CRAWL_START
        crawl_dur = T_ACTION_START - T_CRAWL_START  # 36.80 s
        u = tc / crawl_dur
        # Start just below bottom edge (scroll_y = 20), finish when title line fades into horizon
        scroll_start = 40.0
        scroll_end = float(crawl["ch"]) + crawl["vis_h"] * 0.56
        scroll_y = scroll_start + (scroll_end - scroll_start) * u
        fade_out = 1.0 if t < T_ACTION_START - 1.2 else 1.0 - smoothstep((t - (T_ACTION_START - 1.2)) / 1.1)
        frame = composite_crawl(frame, crawl, scroll_y, fade_out)

    # Smooth fade of stars right before action cut (last 0.35 s)
    if t > T_ACTION_START - 0.35:
        k = 1.0 - smoothstep((t - (T_ACTION_START - 0.35)) / 0.35)
        frame = np.clip(frame.astype(np.float32) * k, 0, 255).astype(np.uint8)

    return frame


def render_endcard_frame(t, card_end_rgb):
    te = t - T_ENDCARD_START  # 0.0 .. 7.0 s
    if te < 0.35:
        k = 0.0
    elif te < 1.45:
        k = smoothstep((te - 0.35) / 1.10)
    elif te < 5.30:
        k = 1.0
    elif te < 6.75:
        k = 1.0 - smoothstep((te - 5.30) / 1.45)
    else:
        k = 0.0
    if k <= 0.001:
        return np.zeros((H, W, 3), np.uint8)
    if k >= 0.999:
        return card_end_rgb
    return np.clip(card_end_rgb.astype(np.float32) * k, 0, 255).astype(np.uint8)


# ---------------------------------------------------------------------------
# Audio Mixer: trailer.wav foreground + frame-accurate film SFX (NO game music!)
# ---------------------------------------------------------------------------

_SFX_CACHE = {}


def load_sfx_pcm(filename, ff_exe):
    if filename in _SFX_CACHE:
        return _SFX_CACHE[filename]
    path = os.path.join(SFX_DIR, filename)
    if not os.path.exists(path):
        _SFX_CACHE[filename] = None
        return None
    cmd = [
        ff_exe, "-v", "error", "-i", path,
        "-f", "f32le", "-acodec", "pcm_f32le", "-ar", str(SR), "-ac", "2", "-"
    ]
    res = subprocess.run(cmd, capture_output=True)
    if res.returncode != 0 or not res.stdout:
        _SFX_CACHE[filename] = None
        return None
    arr = np.frombuffer(res.stdout, dtype=np.float32).reshape(-1, 2).copy()
    _SFX_CACHE[filename] = arr
    return arr


def resample_pitch(pcm, pitch):
    if abs(pitch - 1.0) < 0.005 or len(pcm) < 4:
        return pcm
    n_out = max(2, int(round(len(pcm) / pitch)))
    pos = np.linspace(0.0, len(pcm) - 1.0, n_out, dtype=np.float32)
    i0 = np.floor(pos).astype(np.int32)
    i1 = np.minimum(i0 + 1, len(pcm) - 1)
    frac = (pos - i0)[:, None]
    return pcm[i0] * (1.0 - frac) + pcm[i1] * frac


# Slight tasteful per-effect emphasis so iconic moments shine without ever overpowering music
SFX_WEIGHTS = {
    "hyper_in": 0.95,
    "hyper_out": 0.95,
    "ds_expl": 1.15,
    "falc_flyby": 0.95,
    "bunker_expl": 1.05,
    "reactor_expl": 1.00,
    "tie_flyby": 0.80,
    "tiei_flyby": 0.80,
    "xw_flyby": 0.75,
    "bike_flyby": 0.70,
    "bike_gun": 0.68,
    "falcon_gun": 0.68,
    "atst_gun": 0.72,
    "tie_expl": 0.80,
    "fighter_expl": 0.80,
    "large_expl": 0.85,
    "turret_expl": 0.78,
    "bike_crash": 0.80,
    "atst_step": 0.55,
    "alarm": 0.35,
    "r2_tick": 0.30,
    "r2_bonus": 0.40,
}


def sfx_weight_for(fname):
    stem = fname.rsplit("_", 1)[0] if "_" in fname else fname
    for k, v in SFX_WEIGHTS.items():
        if stem.startswith(k):
            return v
    return 0.65


def build_audio_mix(work_dir, out_wav_path):
    """Mix trailer.wav (foreground) + subtle frame-accurate game SFX (no game music)."""
    ff_exe = imageio_ffmpeg.get_ffmpeg_exe()
    with wave.open(MUSIC_WAV, "rb") as w:
        assert w.getframerate() == SR and w.getnchannels() == 2 and w.getsampwidth() == 2
        raw = w.readframes(w.getnframes())
    music_in = np.frombuffer(raw, dtype=np.int16).reshape(-1, 2).astype(np.float32) / 32768.0

    total_samples = int(round(T_TOTAL * SR))
    music_buf = np.zeros((total_samples, 2), dtype=np.float32)
    sfx_buf = np.zeros((total_samples, 2), dtype=np.float32)

    m_start = int(round(T_BOOM * SR))
    m_len = min(len(music_in), total_samples - m_start)
    # Music clearly in foreground at strong, rich level
    music_buf[m_start:m_start + m_len] = music_in[:m_len] * 0.90

    # Subtle overall SFX bus level: clearly heard on action, unmistakably below music!
    SFX_MASTER = 0.48
    LOOP_MASTER = 0.15

    t_cursor = T_ACTION_START
    fx_count = 0
    for folder, start_f, dur_f, label in ACTION_CUTS:
        clip_t0 = start_f / float(FPS)
        clip_dur = dur_f / float(FPS)
        clip_t1 = clip_t0 + clip_dur
        sfx_csv = os.path.join(work_dir, folder, "sfx.csv")
        clip_mix = np.zeros((int(round((clip_dur + 0.55) * SR)), 2), dtype=np.float32)

        if os.path.exists(sfx_csv):
            events = []
            with open(sfx_csv, "r", newline="") as f:
                for row in csv.reader(f):
                    if len(row) < 7:
                        continue
                    events.append((
                        float(row[0]), row[1], int(row[2]), row[3],
                        float(row[4]), float(row[5]), int(row[6]),
                    ))

            # Track active engine loops across clip_t0..clip_t1
            active_loops = {}
            for ev_t, kind, vid, fname, vol, pitch, is_voice in events:
                if ev_t > clip_t1:
                    break
                if kind == "loop_start":
                    active_loops[vid] = [fname, vol, pitch]
                elif kind == "loop_pitch" and vid in active_loops:
                    active_loops[vid][2] = pitch
                elif kind == "loop_stop":
                    active_loops.pop(vid, None)
                elif kind == "stop_all":
                    active_loops.clear()

            # Render subtle continuous engine ambience for active loops during this cut
            clip_n = int(round(clip_dur * SR))
            for vid, (fname, vol, pitch) in active_loops.items():
                pcm = load_sfx_pcm(fname, ff_exe)
                if pcm is None or len(pcm) < 64:
                    continue
                loop_pcm = resample_pitch(pcm, max(0.65, min(1.5, pitch)))
                reps = (clip_n // len(loop_pcm)) + 2
                tiled = np.tile(loop_pcm, (reps, 1))[:clip_n]
                clip_mix[:clip_n] += tiled * (vol * LOOP_MASTER)

            # Render one-shot SFX inside the cut window (exclude spoken voices!)
            for ev_t, kind, vid, fname, vol, pitch, is_voice in events:
                if kind != "fx" or is_voice != 0:
                    continue
                if ev_t < clip_t0 - 0.15 or ev_t >= clip_t1:
                    continue
                pcm = load_sfx_pcm(fname, ff_exe)
                if pcm is None or len(pcm) < 16:
                    continue
                snd = resample_pitch(pcm, max(0.75, min(1.3, pitch)))
                rel_t = ev_t - clip_t0
                if rel_t < 0:
                    skip = int(round(-rel_t * SR))
                    if skip >= len(snd):
                        continue
                    snd = snd[skip:]
                    off = 0
                else:
                    off = int(round(rel_t * SR))
                # Let huge explosions ring briefly (up to 0.45s tail), keep normal hits within cut
                max_tail = int(round((clip_dur + (0.45 if any(k in fname for k in ("expl", "hyper", "flyby")) else 0.12)) * SR))
                avail = min(len(snd), max(0, max_tail - off), len(clip_mix) - off)
                if avail <= 0:
                    continue
                seg = snd[:avail].copy()
                # Smooth tail fade if truncated
                if avail < len(snd):
                    ft = min(avail, int(0.10 * SR))
                    seg[-ft:] *= np.linspace(1.0, 0.0, ft, dtype=np.float32)[:, None]
                w_gain = vol * sfx_weight_for(fname) * SFX_MASTER
                clip_mix[off:off + avail] += seg * w_gain
                fx_count += 1

        # Smooth cut-in / cut-out edges so transitions never click
        fi = min(int(0.05 * SR), len(clip_mix))
        clip_mix[:fi] *= np.linspace(0.0, 1.0, fi, dtype=np.float32)[:, None]
        fo = min(int(0.12 * SR), len(clip_mix))
        clip_mix[-fo:] *= np.linspace(1.0, 0.0, fo, dtype=np.float32)[:, None]

        # On the final Death Star cut, fade SFX smoothly out before End Card
        if t_cursor + clip_dur >= T_ENDCARD_START - 0.05:
            end_n = int(round(clip_dur * SR))
            clip_mix[end_n:] = 0.0
            f_end = int(1.0 * SR)
            clip_mix[end_n - f_end:end_n] *= np.linspace(1.0, 0.0, f_end, dtype=np.float32)[:, None]

        dst0 = int(round(t_cursor * SR))
        put = min(len(clip_mix), total_samples - dst0)
        if put > 0:
            sfx_buf[dst0:dst0 + put] += clip_mix[:put]
        t_cursor += clip_dur

    # Gentle soft-limiter on SFX bus so stacked explosions stay clean & never fight music
    sfx_buf = np.tanh(sfx_buf * 1.15) / 1.15

    # Measure RMS during gameplay action (46.0s .. 83.5s) to verify music clearly dominates!
    a0, a1 = int(T_ACTION_START * SR), int(T_ENDCARD_START * SR)
    mus_rms = float(np.sqrt(np.mean(music_buf[a0:a1] ** 2)))
    sfx_rms = float(np.sqrt(np.mean(sfx_buf[a0:a1] ** 2)))
    mus_pk = float(np.max(np.abs(music_buf[a0:a1])))
    sfx_pk = float(np.max(np.abs(sfx_buf[a0:a1])))
    ratio_db = 20.0 * math.log10(max(sfx_rms, 1e-6) / max(mus_rms, 1e-6))
    print(
        f"Audio mix ({fx_count} SFX events): "
        f"Music RMS={mus_rms:.4f} peak={mus_pk:.3f} | "
        f"SFX RMS={sfx_rms:.4f} peak={sfx_pk:.3f} | "
        f"SFX relative to Music = {ratio_db:+.1f} dB"
    )

    mix = music_buf + sfx_buf
    # Gentle transparent master ceiling limiter (only engages above 0.94)
    mag = np.abs(mix)
    over = mag > 0.94
    if np.any(over):
        mix[over] = np.sign(mix[over]) * (0.94 + 0.055 * np.tanh((mag[over] - 0.94) / 0.055))
    pcm16 = np.clip(np.rint(mix * 32767.0), -32768, 32767).astype(np.int16)
    with wave.open(out_wav_path, "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(pcm16.tobytes())
    return out_wav_path


# ---------------------------------------------------------------------------
# Main: Preview Mode & Full 4K 60 FPS Render Pipeline
# ---------------------------------------------------------------------------

def run_preview(work_dir, preview_dir):
    os.makedirs(preview_dir, exist_ok=True)
    print("Building audio mix for level check...")
    build_audio_mix(work_dir, os.path.join(preview_dir, "mix_test.wav"))

    stars = make_starfield_base()
    logo_geom = load_logo_geometry(work_dir)
    crawl = build_crawl_assets()
    card1 = make_card_rgb(["A long time ago, in an arcade", "far, far away..."], (75, 213, 238), 108, 140)
    card_end = make_card_rgb(["Coming to an arcade near you soon."], (245, 248, 255), 104, 130)

    intro_samples = [
        ("01_card1.png", 2.5),
        ("02_logo_boom.png", 5.2),
        ("03_logo_and_crawl.png", 10.6),
        ("04_crawl_mid.png", 26.0),
        ("05_crawl_finale.png", 43.2),
    ]
    for fname, t in intro_samples:
        im = render_intro_frame(t, stars, logo_geom, crawl, card1)
        bgr = cv2.cvtColor(cv2.resize(im, (1920, 1080), interpolation=cv2.INTER_AREA), cv2.COLOR_RGB2BGR)
        cv2.imwrite(os.path.join(preview_dir, fname), bgr)

    im_end = render_endcard_frame(T_ENDCARD_START + 3.0, card_end)
    cv2.imwrite(
        os.path.join(preview_dir, "09_card_end.png"),
        cv2.cvtColor(cv2.resize(im_end, (1920, 1080), interpolation=cv2.INTER_AREA), cv2.COLOR_RGB2BGR),
    )

    # Sample 3 key gameplay cuts at full 4K supersampled quality
    for tag, folder, fidx in [
        ("06_action_falcon.png", "L1r2v2", 1910),
        ("07_action_bunker.png", "L2r1v2", 2635),
        ("08_action_deathstar.png", "L3r1", 2830),
    ]:
        segs = load_vec_range(os.path.join(work_dir, folder, "frames.vec"), fidx, 1)[0]
        vp = render_vec_viewport(segs, ss=SS)
        frame = np.zeros((H, W, 3), np.uint8)
        frame[:, VP_X0:VP_X0 + VP_W] = vp
        bgr = cv2.cvtColor(cv2.resize(frame, (1920, 1080), interpolation=cv2.INTER_AREA), cv2.COLOR_RGB2BGR)
        cv2.imwrite(os.path.join(preview_dir, tag), bgr)
    print(f"Previews saved to {preview_dir}")


def run_full_encode(work_dir, out_mp4):
    os.makedirs(os.path.dirname(os.path.abspath(out_mp4)), exist_ok=True)
    mix_wav = os.path.join(work_dir, "trailer_mix.wav")
    print("Step 1/3: Mixing trailer.wav + frame-accurate game SFX...")
    build_audio_mix(work_dir, mix_wav)

    print("Step 2/3: Preparing 4K starfield, vector logo, and 3D crawl assets...")
    stars = make_starfield_base()
    logo_geom = load_logo_geometry(work_dir)
    crawl = build_crawl_assets()
    card1 = make_card_rgb(["A long time ago, in an arcade", "far, far away..."], (75, 213, 238), 108, 140)
    card_end = make_card_rgb(["Coming to an arcade near you soon."], (245, 248, 255), 104, 130)

    ff = imageio_ffmpeg.get_ffmpeg_exe()
    cmd = [
        ff, "-y", "-loglevel", "warning",
        "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{W}x{H}", "-r", str(FPS), "-i", "-",
        "-i", mix_wav,
        "-map", "0:v:0", "-map", "1:a:0", "-shortest",
        "-c:v", "libx264", "-preset", "slow", "-crf", "14",
        "-profile:v", "high", "-level", "5.2", "-pix_fmt", "yuv420p",
        "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709",
        "-c:a", "aac", "-b:a", "320k", "-ar", str(SR),
        "-movflags", "+faststart",
        out_mp4,
    ]
    print(f"Step 3/3: Encoding 4K {W}x{H} @ {FPS} fps -> {out_mp4}")
    proc = subprocess.Popen(cmd, stdin=subprocess.PIPE)

    total_frames = int(round(T_TOTAL * FPS))
    intro_frames = int(round(T_ACTION_START * FPS))
    action_end_frame = int(round(T_ENDCARD_START * FPS))
    written = 0

    # Part A: Intro Card + BOOM Vector Logo + 3D Perspective Crawl (0 .. 46.00 s)
    def _render_intro_idx(fi):
        return render_intro_frame(fi / float(FPS), stars, logo_geom, crawl, card1)

    with concurrent.futures.ThreadPoolExecutor(max_workers=6) as tpool:
        batch = 48
        for f0 in range(0, intro_frames, batch):
            f1 = min(intro_frames, f0 + batch)
            frames = list(tpool.map(_render_intro_idx, range(f0, f1)))
            for fr in frames:
                proc.stdin.write(fr.tobytes())
                written += 1
            if f1 % 300 == 0 or f1 == intro_frames:
                print(f"  Intro/Crawl: {f1}/{intro_frames} frames ({f1 / FPS:.1f} s)", flush=True)

    # Part B: 4K 2x-Supersampled Gameplay Action Montage (46.00 .. 83.50 s)
    n_workers = max(2, min(8, (os.cpu_count() or 4)))
    with concurrent.futures.ProcessPoolExecutor(max_workers=n_workers) as ppool:
        for ci, (folder, start_f, dur_f, label) in enumerate(ACTION_CUTS):
            vec_path = os.path.join(work_dir, folder, "frames.vec")
            segs_list = load_vec_range(vec_path, start_f, dur_f)
            is_first = (ci == 0)
            is_last = (ci == len(ACTION_CUTS) - 1)
            tasks = []
            for i, segs in enumerate(segs_list):
                fade = 1.0
                if is_first and i < 15:
                    fade = smoothstep(i / 15.0)
                if is_last and i >= dur_f - 66:
                    fade = min(fade, 1.0 - smoothstep((i - (dur_f - 66)) / 66.0))
                tasks.append((segs, fade))
            # Stream in moderate chunks so RAM stays low
            chunk = 32
            for s0 in range(0, len(tasks), chunk):
                for fr in ppool.map(_worker_render_vec, tasks[s0:s0 + chunk]):
                    proc.stdin.write(fr.tobytes())
                    written += 1
            print(f"  Action cut {ci + 1:2d}/{len(ACTION_CUTS)} ({label}): {written}/{total_frames} frames", flush=True)

    # Part C: Closing Card (83.50 .. 90.50 s)
    for fi in range(action_end_frame, total_frames):
        fr = render_endcard_frame(fi / float(FPS), card_end)
        proc.stdin.write(fr.tobytes())
        written += 1

    proc.stdin.close()
    rc = proc.wait()
    if rc != 0:
        raise RuntimeError(f"ffmpeg exited with code {rc}")
    sz_mb = os.path.getsize(out_mp4) / (1024 * 1024)
    print(f"DONE! Wrote {out_mp4}: {written} frames ({written / FPS:.2f} s), {sz_mb:.1f} MB")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("workdir")
    ap.add_argument("out_mp4")
    ap.add_argument("--preview", default=None, help="Render preview PNGs + audio check into this dir")
    args = ap.parse_args()
    if args.preview:
        run_preview(args.workdir, args.preview)
    else:
        run_full_encode(args.workdir, args.out_mp4)


if __name__ == "__main__":
    main()
