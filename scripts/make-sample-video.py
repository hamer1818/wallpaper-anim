#!/usr/bin/env python3
"""Generates assets/sample.mp4, the wallpaper shown on first run.

The scene (northern lights over a mountain lake) is computed entirely by this script, so the
file carries no third-party material. It has no audio track and loops without a visible seam:
everything that moves goes through a whole number of cycles over the length of the video.

Needs numpy and an ffmpeg with libx264.

    python3 scripts/make-sample-video.py [output.mp4]
    python3 scripts/make-sample-video.py --still SECONDS output.png
"""
import subprocess
import sys
from multiprocessing import Pool
from pathlib import Path

import numpy as np

W, H, FPS, SECONDS = 1920, 1080, 30, 24
FRAMES = FPS * SECONDS
HORIZON = 800           # y of the shoreline
AW, AH = W // 4, H // 4  # the aurora is soft, so it is computed small and scaled up
TAU = 2 * np.pi


def smoothstep(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def ridge(rng, base, height, octaves, start):
    """A mountain outline: y for every x."""
    x = np.arange(W)
    y = np.zeros(W)
    for o in range(octaves):
        n = start * 2 ** o + 2
        y += np.interp(x, np.linspace(0, W, n), rng.uniform(-1, 1, n)) * 0.5 ** o
    return base - height * (y - y.min()) / (y.max() - y.min())


def tree_line(rng, base):
    """Outline of a conifer forest."""
    x = np.arange(W)
    y = base + 6 * np.sin(x / 170.0) + 4 * np.sin(x / 61.0)
    ground = y.copy()
    for _ in range(330):
        cx = rng.uniform(-10, W + 10)
        # Taller towards the sides, so the middle of the lake stays open.
        side = abs(cx / W - 0.5) * 2
        h = rng.uniform(16, 34) + 78 * side ** 3 * rng.uniform(0.5, 1)
        half = h * 0.2
        d = np.abs(x - cx)
        jag = 1 + 0.35 * np.abs(((d / half * 4) % 1) - 0.5)
        shape = np.clip(1 - d / half * jag, 0, 1) * h
        y = np.minimum(y, ground - shape)
    return y


def cover(outline):
    """Anti-aliased mask of everything below an outline."""
    return np.clip(np.arange(H)[:, None] - outline[None, :] + 0.5, 0, 1).astype(np.float32)


def build_scene():
    rng = np.random.default_rng(7)
    s = {}
    v = (np.arange(H) / HORIZON)[:, None, None]
    stops = np.array([[4, 7, 22], [8, 18, 44], [16, 42, 74], [38, 84, 108]], np.float32)
    pos = [0, 0.45, 0.8, 1.0]
    s["sky"] = np.stack([np.interp(v[:, 0, 0], pos, stops[:, c]) for c in range(3)], -1)[:, None, :].astype(np.float32)

    n = 900
    s["star_x"] = rng.integers(1, W - 1, n)
    s["star_y"] = (rng.random(n) ** 1.3 * (HORIZON - 150)).astype(int) + 1
    s["star_b"] = (rng.pareto(2.2, n) * 38 + 22).clip(0, 230).astype(np.float32)
    s["star_n"] = rng.integers(2, 9, n)
    s["star_p"] = rng.uniform(0, TAU, n)
    s["star_c"] = np.array([[0.8, 0.9, 1.0], [1.0, 0.95, 0.85], [1.0, 1.0, 1.0]], np.float32)[rng.integers(0, 3, n)]

    layers = []
    for base, height, octaves, start, colour, haze in (
        (HORIZON - 70, 250, 8, 5, (27, 55, 82), (44, 92, 112)),
        (HORIZON - 25, 165, 8, 7, (15, 34, 56), (30, 68, 88)),
    ):
        outline = ridge(rng, base, height, octaves, start)
        depth = np.clip((np.arange(H)[:, None] - outline[None, :]) / 260, 0, 1)[..., None]
        fill = np.array(colour, np.float32) * (1 - depth) + np.array(haze, np.float32) * depth
        layers.append((cover(outline)[..., None], fill.astype(np.float32)))
    trees = tree_line(rng, HORIZON - 14)
    layers.append((cover(trees)[..., None], np.full((1, 1, 3), (4, 10, 18), np.float32)))
    s["layers"] = layers
    # Static grain: hides banding in the gradients and, not moving, costs almost no bitrate.
    s["grain"] = (rng.random((H, W, 1)) + rng.random((H, W, 1)) - 1).astype(np.float32) * 1.1
    return s


CURTAINS = (
    # base y, wave amplitude, height, strength, phase, direction
    (0.50, 0.060, 0.30, 1.00, 0.0, 1),
    (0.38, 0.075, 0.26, 0.70, 2.1, -1),
    (0.60, 0.040, 0.18, 0.55, 4.4, 1),
)


def aurora(t):
    """Light of the northern lights at loop position t (0..1), as (AH, AW, 3)."""
    x = np.linspace(0, 1, AW, dtype=np.float32)[None, :]
    y = np.linspace(0, H / HORIZON, AH, dtype=np.float32)[:, None]
    out = np.zeros((AH, AW, 3), np.float32)
    green, teal, violet = (np.array(c, np.float32) for c in ((60, 235, 150), (40, 170, 190), (130, 70, 200)))
    for base, amp, height, strength, ph, d in CURTAINS:
        a = TAU * t * d
        line = base + amp * (np.sin(TAU * 0.9 * x + a + ph) + 0.5 * np.sin(TAU * 2.1 * x - a + ph * 2)
                             + 0.22 * np.sin(TAU * 4.7 * x + 2 * a + ph * 3))
        # Vertical rays, drifting along the curtain.
        warp = x + 0.03 * np.sin(TAU * 1.7 * x + a + ph)
        rays = (0.62 + 0.20 * np.sin(TAU * 13 * warp + 2 * a + ph) + 0.12 * np.sin(TAU * 29 * warp - 3 * a + ph * 5)
                + 0.08 * np.sin(TAU * 53 * warp + 4 * a + ph * 7))
        patches = 0.55 + 0.45 * np.sin(TAU * 0.8 * x - a + ph * 1.7)
        up = (line - y) / (height * (0.75 + 0.5 * rays))
        glow = np.where(up > 0, np.exp(-2.6 * np.maximum(up, 0)), np.exp(np.minimum(up, 0) * 14))
        light = (strength * glow * rays * patches)[..., None]
        k = np.clip(up, 0, 1)[..., None]
        out += light * (green * (1 - k) ** 2 + teal * 2 * k * (1 - k) + violet * k ** 2 * 1.6)
    return out * smoothstep(-0.05, 0.25, y)[..., None]


def upscale(img):
    """Bilinear 4x."""
    def axis(n, m):
        p = (np.arange(n, dtype=np.float32) + 0.5) * m / n - 0.5
        p = p.clip(0, m - 1.001)
        i = p.astype(int)
        return i, (p - i).astype(np.float32)
    iy, fy = axis(H, AH)
    ix, fx = axis(W, AW)
    rows = img[iy] * (1 - fy)[:, None, None] + img[iy + 1] * fy[:, None, None]
    return rows[:, ix] * (1 - fx)[None, :, None] + rows[:, ix + 1] * fx[None, :, None]


SCENE = None


def render(frame):
    global SCENE
    if SCENE is None:
        SCENE = build_scene()
    s, t = SCENE, frame / FRAMES
    small = aurora(t)
    img = s["sky"] + upscale(small)

    twinkle = s["star_b"] * (0.72 + 0.28 * np.sin(TAU * s["star_n"] * t + s["star_p"]))
    for dy, dx, k in ((0, 0, 1.0), (0, 1, 0.3), (0, -1, 0.3), (1, 0, 0.3), (-1, 0, 0.3)):
        big = 1.0 if k == 1.0 else (s["star_b"] > 70)
        np.add.at(img, (s["star_y"] + dy, s["star_x"] + dx), (twinkle * k * big)[:, None] * s["star_c"])

    # The aurora also tints the slopes a little.
    tint = small.mean(axis=(0, 1)) * 0.22
    for i, (mask, fill) in enumerate(s["layers"]):
        img = img * (1 - mask) + (fill + tint * (1.0, 0.6, 0.12)[i]) * mask

    # Lake: the upper picture mirrored, squeezed, and broken up by ripples.
    n = H - HORIZON
    d = np.arange(n, dtype=np.float32)
    near = d / n
    src = HORIZON - 1 - d * 2.3 + (0.5 + 5 * near) * np.sin(TAU * (6 * t) + 60 / (near + 0.12))
    src = src.clip(0, HORIZON - 1).astype(int)
    shift = (0.5 + 7 * near) * (np.sin(TAU * 4 * t + 95 / (near + 0.16)) + 0.6 * np.sin(-TAU * 7 * t + 190 / (near + 0.2)))
    cols = (np.arange(W)[None, :] + np.rint(shift)[:, None]).astype(int).clip(0, W - 1)
    lake = img[src[:, None], cols]
    # Soften along x: water smears what it reflects.
    wide = np.pad(lake, ((0, 0), (5, 5), (0, 0)), mode="edge")
    lake = sum(wide[:, 5 + o:5 + o + W] for o in (-5, -2, 0, 2, 5)) / 5
    img[HORIZON:] = lake * (0.74 - 0.34 * near)[:, None, None] + np.array([2, 6, 12], np.float32)

    # Roll the highlights off, then add the grain.
    img = 255 * (1 - np.exp(-img / 190))
    return (img + s["grain"] + 0.5).clip(0, 255).astype(np.uint8).tobytes()


def main():
    if len(sys.argv) == 4 and sys.argv[1] == "--still":
        data = render(int(float(sys.argv[2]) * FPS) % FRAMES)
        out = ["-frames:v", "1", sys.argv[3]]
        subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{W}x{H}",
                        "-i", "-", *out], input=data, check=True)
        return

    target = sys.argv[1] if len(sys.argv) > 1 else str(Path(__file__).resolve().parent.parent / "assets" / "sample.mp4")
    # High profile, 8-bit 4:2:0: what Media Foundation decodes in hardware on every Windows 10.
    # A single keyframe: each further one makes the grain in the dark sky jump visibly, and the
    # player only ever seeks back to the start.
    enc = subprocess.Popen(
        ["ffmpeg", "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{W}x{H}", "-r", str(FPS), "-i", "-",
         "-vf", "scale=out_color_matrix=bt709:out_range=tv,format=yuv420p", "-an",
         "-c:v", "libx264", "-profile:v", "high", "-level", "4.1", "-preset", "medium", "-crf", "19",
         "-g", str(FRAMES), "-sc_threshold", "0", "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709",
         "-movflags", "+faststart", target], stdin=subprocess.PIPE)
    with Pool() as pool:
        for data in pool.imap(render, range(FRAMES), chunksize=4):
            enc.stdin.write(data)
    enc.stdin.close()
    if enc.wait():
        sys.exit("ffmpeg failed")


if __name__ == "__main__":
    main()
