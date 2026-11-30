#!/usr/bin/env python3
"""The brushed titles of the sharp menus (tools/port_ui.py; docs/MODS.md,
"The sharp menus"): 一本, 再戦 and 場外 across the screen, the group
battle's 弐 and 壱, and the small 弐, 壱 and 敵 of the fights, painted again stroke by stroke with a brush of this
project's own, sharp at any size.

    python tools/port_brush.py OUT.png [NAME...]   a sheet of them, on paper

No typeface on the machine is a brush one whose licence lets it be shipped,
so each character is a list of strokes (STROKES), drawn here by hand in the
texels of the game's piece, where the game's own title lies, and painted by
a round brush of many bristles: each point of a stroke says where the brush
is and how hard it is pressed (its radius), the path between them is a
Catmull-Rom curve, and each bristle carries ink that runs out toward the
stroke's end and where the brush is lifted, so a stroke dries into streaks
(kasure) as a brush's does. The streaks come from a random number generator
of a fixed seed (each stroke its own), so the pictures are the same bytes
every time.

Not a pixel of the game's is in them or read to make them: what was taken
from the game is where its titles lie (the strokes' places follow its
pictures' layout) and their colours (port_ui.py's table).

Needs numpy and Pillow.
"""
import math
import sys

import numpy as np
from PIL import Image, ImageFilter

# the distance between two of a curve's points, in pixels
STEP = 0.6
# the bristles across the brush
BRISTLES = 48
# how far a bristle's reach differs from the brush's, at most
EDGE = 0.09
# the brush's tip leans to the upper left: what it lays down is an ellipse
# this much narrower across that lean than along it
NIB = 0.8
# a stroke dries from this far along it
DRY_FROM = 0.45

# The strokes of each title: a name, the size of its piece's block in
# texels, the width of a texel on the screen for its height (the screen's
# mode: 2 for 640 by 240), and its strokes, each (how dry the brush runs,
# its points), a point (x, y, radius) in texels of the block; the radius is
# in texels high (on the screen, a texel's height).
STROKES = {
    # 一本: the group battle's point (HUD_CAPTION_IPPON)
    'ippon': ((159, 80), 1.0, [
        # 一
        (0.6, [(5, 39, 1.4), (9, 38.5, 3.2), (20, 37, 3.7), (35, 35, 3.9), (52, 33, 4.4), (62, 33.5, 5.1),
               (68, 36, 5.3), (70, 39, 4.6), (69, 42, 3.2)]),
        # 本: the bar, the post, the sweeps, the short bar
        (0.5, [(92, 30.5, 1.7), (95, 29.5, 3.2), (108, 25, 3.4), (122, 20, 3.7), (131, 17.5, 3.9),
               (135, 18.5, 3.7), (136, 20.5, 2.3)]),
        (0.7, [(114, 5.5, 2.1), (116, 8, 3.9), (117, 15, 4.0), (117, 35, 4.0), (117, 55, 3.9), (117, 68, 3.4),
               (117, 72, 2.8)]),
        (0.4, [(113, 27, 3.0), (110, 35, 3.6), (103, 44, 3.3), (95, 52, 2.3), (88, 59, 0.7)]),
        (0.6, [(121, 38, 2.8), (128, 40.5, 3.4), (138, 45, 4.1), (147, 50, 4.8), (151, 53, 4.1),
               (152, 54.5, 2.8)]),
        (0.4, [(106, 56, 1.8), (109, 55, 3.0), (118, 53.5, 3.4), (125, 51.5, 3.7), (127, 53, 2.5)]),
    ]),
    # 再戦: a fight begun again (HUD_CAPTION_REMATCH)
    'rematch': ((159, 80), 1.0, [
        # 再: the top bar, the frame's left and its right with the hook, the
        # post, the short bar, the long bar through it
        (0.5, [(19, 15.5, 1.4), (23, 14, 2.8), (38, 11.5, 3.0), (53, 10, 3.3), (57, 11, 3.0), (58, 13, 2.0)]),
        (0.6, [(21, 31, 1.6), (23, 33.5, 3.0), (23, 50, 3.0), (22, 64, 2.8), (22, 68, 2.0)]),
        (0.6, [(24, 31, 2.2), (40, 29, 2.8), (54, 27.5, 3.1), (58, 29.5, 3.2), (58, 50, 3.1), (57, 67, 3.0),
               (54, 71, 2.6), (49, 68, 0.8)]),
        (0.4, [(40, 13, 2.0), (40.5, 22, 2.8), (40.5, 34, 2.8), (40.5, 46, 2.6)]),
        (0.4, [(30, 40, 1.4), (33, 39.5, 2.4), (44, 38.5, 2.6), (50, 38, 2.4), (51, 39.5, 1.6)]),
        (0.7, [(4, 55, 1.2), (8, 54.5, 2.8), (30, 51, 3.1), (55, 48.5, 3.3), (69, 47, 3.8), (72, 49, 3.4),
               (71, 52, 2.2)]),
        # 戦: 単 (its three marks, its box and the two bars in it, the post,
        # the long bar) and 戈 (the bar, the long sweep with its hook, the
        # falling stroke across it, the mark)
        (0.3, [(90, 13, 1.4), (93, 16, 2.4), (96, 20, 2.2), (97, 22, 1.2)]),
        (0.3, [(101, 9, 1.4), (103, 12, 2.2), (104, 16, 2.0), (104, 18.5, 1.2)]),
        (0.4, [(116, 9, 1.6), (114, 12, 2.6), (111, 17, 2.2), (106, 22, 0.8)]),
        (0.4, [(92, 26, 1.4), (93, 29, 2.4), (93.5, 37, 2.4), (93.5, 45, 2.0)]),
        (0.5, [(94, 26, 2.0), (106, 25, 2.4), (112, 24.5, 2.6), (114, 27, 2.6), (113.5, 37, 2.4),
               (113, 44, 2.0)]),
        (0.3, [(95, 35.5, 1.6), (104, 35, 2.0), (112, 34.5, 1.6)]),
        (0.3, [(95, 44.5, 1.6), (104, 44, 2.0), (112, 43.5, 1.6)]),
        (0.7, [(103.5, 27, 2.0), (104, 40, 2.6), (104, 55, 2.8), (104, 68, 2.6), (104, 72, 2.0)]),
        (0.5, [(84, 58, 1.2), (88, 57, 2.6), (100, 55, 2.8), (112, 53, 2.8), (117, 52.5, 2.4), (118, 54, 1.6)]),
        (0.5, [(121, 31, 1.4), (125, 30, 2.6), (138, 26.5, 2.8), (146, 24.5, 3.0), (148, 26, 2.2)]),
        (0.8, [(124, 3, 1.6), (126, 6, 3.0), (127.5, 22, 3.1), (131, 40, 3.3), (138, 58, 3.4), (145, 70, 3.2),
               (150, 74, 2.8), (152.5, 69, 1.8), (153.5, 60, 0.5)]),
        (0.4, [(141, 36, 2.2), (137, 44, 2.6), (131, 51, 2.2), (124, 57, 0.6)]),
        (0.2, [(141, 7, 1.2), (144, 8.5, 2.6), (147, 11, 2.4), (148, 13, 1.2)]),
    ]),
    # 場外: out of bounds (HUD_CAPTION_OUT_OF_BOUNDS)
    'jogai': ((159, 80), 1.0, [
        # 場: 土 (its post, its bar, its rising stroke), 日 (left, top and
        # right, the bars in it), the long bar, 勿 (its hook and its three
        # falling strokes)
        (0.5, [(19, 6, 1.6), (20, 9, 3.0), (20, 25, 3.0), (19.5, 40, 2.8), (19, 43, 2.0)]),
        (0.4, [(5, 33.5, 1.2), (8, 32.5, 2.6), (20, 30, 2.8), (27, 28.5, 2.6), (28, 30, 1.6)]),
        (0.5, [(6, 53, 2.0), (9, 53, 3.0), (16, 47, 2.8), (24, 39, 1.6), (27, 36, 0.6)]),
        (0.3, [(39, 8, 1.6), (40, 11, 2.8), (40, 22, 2.8), (40, 32, 2.4)]),
        (0.5, [(41, 8.5, 2.0), (51, 6.5, 2.8), (56.5, 6, 3.0), (57.5, 9, 3.0), (57, 20, 2.8), (56.5, 30, 2.4)]),
        (0.2, [(42, 19.5, 1.4), (49, 19, 2.0), (55, 18.5, 1.4)]),
        (0.2, [(42, 30, 1.4), (49, 29.5, 2.0), (55, 29, 1.4)]),
        (0.5, [(30, 41, 1.2), (34, 40, 2.4), (50, 37, 2.6), (64, 34.5, 2.9), (68, 35, 2.4), (69, 37, 1.4)]),
        (0.6, [(45, 46.5, 1.6), (55, 45, 2.6), (63, 43.5, 2.9), (67, 46, 3.1), (66.5, 57, 2.9), (61, 67, 2.7),
               (55, 72, 2.2), (50, 69.5, 0.6)]),
        (0.4, [(40, 45, 2.4), (34, 52, 2.3), (27, 57.5, 1.6), (20, 61, 0.5)]),
        (0.4, [(49, 47, 2.4), (44, 55, 2.2), (39, 60, 1.6), (32, 65, 0.5)]),
        (0.5, [(57, 48, 2.5), (52, 58, 2.3), (45, 66, 1.6), (36, 72, 0.5)]),
        # 外: 夕 (the falling stroke, the turn and its long fall, the mark)
        # and 卜 (the post, the mark)
        (0.4, [(106, 11, 1.6), (108, 14, 3.0), (104, 22, 2.8), (99, 28, 2.0), (93, 33, 0.5)]),
        (0.6, [(107, 23, 1.6), (114, 20.5, 2.6), (122, 18, 3.0), (124.5, 20, 2.8), (121, 30, 2.9),
               (113, 44, 2.7), (105, 55, 2.0), (97, 64, 0.5)]),
        (0.3, [(103, 36, 1.6), (107, 37.5, 2.8), (111, 40.5, 2.6), (113, 42, 1.4)]),
        (0.7, [(131, 4, 1.8), (133, 7, 3.3), (133.5, 25, 3.3), (133.5, 50, 3.2), (133, 70, 2.8),
               (133, 74, 1.8)]),
        (0.5, [(138, 32, 1.8), (143, 36, 3.0), (149, 43, 3.4), (153, 48, 3.0), (154, 51, 1.8)]),
    ]),
    # 弐 and 壱: the group battle's sides, its second and its first
    'ni': ((64, 32), 2.0, [
        (0.4, [(8, 11, 0.9), (12, 10.5, 1.8), (30, 9.3, 2.0), (48, 8, 2.0), (52, 8.7, 1.3)]),
        (0.3, [(9, 17.5, 0.9), (12, 17, 1.7), (22, 16, 1.8), (27, 16.5, 1.2)]),
        (0.4, [(5, 26, 0.9), (9, 25.5, 2.0), (22, 23.5, 2.1), (30, 23.5, 1.3)]),
        (0.6, [(27, 1, 1.0), (30, 3, 1.8), (36, 11, 2.0), (44, 19.5, 2.0), (52, 26.5, 1.9), (57, 29.5, 1.7),
               (59.5, 25, 0.9), (60, 22, 0.4)]),
        (0.2, [(45, 2, 0.9), (49, 2.8, 1.6), (53, 4.6, 1.5), (55, 6, 0.8)]),
    ]),
    'ichi': ((64, 32), 2.0, [
        (0.3, [(30, 0.8, 1.0), (31, 2.2, 1.7), (31, 7, 1.7), (31, 10.5, 1.2)]),
        (0.3, [(16, 5.5, 0.9), (20, 5.2, 1.6), (36, 4.4, 1.7), (44, 4.6, 1.2)]),
        (0.3, [(19, 11, 0.9), (23, 10.7, 1.5), (36, 10.2, 1.6), (42, 10.4, 1.1)]),
        (0.3, [(9, 16, 1.2), (7, 19, 1.8), (5.5, 22, 1.5), (5, 24, 0.9)]),
        (0.5, [(15, 15.5, 0.9), (19, 15, 1.8), (40, 14.2, 2.0), (56, 14, 2.0), (60, 15.2, 1.7), (57, 18.5, 0.5)]),
        (0.3, [(42, 18.5, 0.9), (38, 19.5, 1.5), (32, 21.5, 1.4), (28, 23, 0.8)]),
        (0.5, [(26, 17.5, 1.0), (27, 20, 1.8), (27, 26, 1.8), (30, 28.5, 1.8), (42, 28.5, 1.9), (47, 27.5, 1.4),
               (49, 26, 0.8)]),
    ]),
}


# 敵: the training mode's opponent, small beside its name (below); its
# strokes drawn in a block of 64 by 32 as 弐 and 壱 are
STROKES['teki'] = ((64, 32), 2.0, [
    # 啇: the dot, the bar, its two marks, the frame, 古 in it
    (0.2, [(16, 0.6, 0.9), (17, 1.8, 1.5), (18, 3.2, 0.9)]),
    (0.3, [(5, 5.4, 0.9), (9, 5, 1.6), (25, 4.4, 1.6), (31, 4.6, 1.1)]),
    (0.2, [(9.5, 7, 0.9), (11.5, 8.5, 1.4), (13, 10.5, 0.9)]),
    (0.2, [(25, 7, 0.9), (23, 8.6, 1.4), (21, 10.5, 0.9)]),
    (0.4, [(7, 12, 1.0), (7.5, 14, 1.6), (7.5, 24, 1.6), (7.5, 30.5, 1.1)]),
    (0.5, [(8, 12, 1.3), (20, 11.6, 1.6), (28.5, 11.4, 1.7), (29.5, 14, 1.6), (29.5, 27, 1.5), (28.5, 30.5, 1.2),
           (26, 29, 0.5)]),
    (0.2, [(11, 17.8, 0.9), (18, 17.4, 1.4), (25.5, 17.2, 0.9)]),
    (0.2, [(18, 12.5, 0.9), (18.3, 15, 1.4), (18.3, 21.5, 1.0)]),
    (0.2, [(12, 21.5, 0.9), (12.3, 24, 1.3), (12.3, 28, 0.9)]),
    (0.3, [(12.5, 21.5, 1.0), (19, 21.2, 1.4), (24, 21, 1.4), (24.2, 24, 1.3), (24, 27.5, 0.9)]),
    (0.2, [(13, 27.6, 0.9), (18.5, 27.4, 1.2), (23.5, 27.2, 0.9)]),
    # 攵: its falling stroke, its bar, its long fall and its sweep
    (0.3, [(45, 0.5, 1.0), (44, 2.5, 1.6), (41, 7.5, 1.4), (37, 12, 0.5)]),
    (0.3, [(42, 6.4, 0.9), (46, 6, 1.6), (57, 5.2, 1.7), (62, 5.4, 1.1)]),
    (0.4, [(55, 6.5, 1.5), (53, 13, 1.7), (48, 21, 1.6), (42, 27, 1.0), (36, 31, 0.4)]),
    (0.4, [(42, 12, 1.2), (47, 17, 1.6), (53, 23, 1.8), (59, 28, 1.9), (62, 30, 1.3)]),
])


def scaled(name, size, thicker=1.0):
    """A title's strokes laid into a block of another size, the brush
    pressed `thicker` times as hard."""
    (w, h), aspect, strokes = STROKES[name]
    sx, sy = size[0] / float(w), size[1] / float(h)
    return (size, aspect, [(dry, [(x * sx, y * sy, r * sy * thicker) for x, y, r in points])
                           for dry, points in strokes])


# the small 弐, 壱 and 敵 beside the fighters' names: eleven texels high,
# their strokes a texel and more across, as the game's are
SMALL_THICKER = 1.5
STROKES['ni-small'] = scaled('ni', (23, 11), SMALL_THICKER)
STROKES['ichi-small'] = scaled('ichi', (23, 11), SMALL_THICKER)
STROKES['teki-small'] = scaled('teki', (23, 11), SMALL_THICKER)


def catmull(points, step):
    """The points of a Catmull-Rom curve through `points` [(x, y, r)], about
    `step` apart, each (x, y, r, length along it so far)."""
    p = [points[0]] + list(points) + [points[-1]]
    out = []
    for i in range(1, len(p) - 2):
        p0, p1, p2, p3 = (np.array(q, dtype=np.float64) for q in p[i - 1:i + 3])
        n = max(2, int(math.hypot(*(p2 - p1)[:2]) / step) + 1)
        for k in range(n):
            t = k / float(n)
            out.append(0.5 * (2 * p1 + (p2 - p0) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t +
                              (3 * p1 - p0 - 3 * p2 + p3) * t * t * t))
    out.append(np.array(points[-1], dtype=np.float64))
    pts = np.array(out)
    along = np.concatenate([[0.0], np.cumsum(np.hypot(np.diff(pts[:, 0]), np.diff(pts[:, 1])))])
    return np.column_stack([pts, along])


def smooth_noise(n, scale, rng):
    """n numbers from 0 to 1 that change over about `scale` of them."""
    k = max(2, int(n / scale) + 3)
    knots = rng.rand(k)
    x = np.linspace(0, k - 3, n) + 1
    i = np.floor(x).astype(int)
    f = x - i
    f = f * f * (3 - 2 * f)
    return knots[i] * (1 - f) + knots[np.minimum(i + 1, k - 1)] * f


def paint_stroke(canvas, points, dry, seed):
    """One stroke into `canvas` (ink from 0 to 1, the most of each)."""
    H, W = canvas.shape
    pts = catmull(points, STEP)
    n = len(pts)
    rng = np.random.RandomState(seed)
    # each bristle's ink along the stroke: long streaks and short ones
    streak = np.array([0.5 * smooth_noise(n, max(3, 0.08 * n), rng) + 0.5 * smooth_noise(n, max(3, 0.02 * n), rng)
                       for _ in range(BRISTLES)])
    across = np.abs(np.linspace(-1, 1, BRISTLES))
    along = pts[:, 3] / max(pts[-1, 3], 1e-6)
    # dry toward the end, and where the brush is lifted; the bristles at
    # the brush's sides first
    lifted = 1 - pts[:, 2] / pts[:, 2].max()
    dryness = dry * (np.clip((along - DRY_FROM) / (1 - DRY_FROM), 0, 1) ** 1.5 * 0.8 + 0.5 * lifted)
    inked = streak > dryness[None, :] * (0.7 + 0.6 * across[:, None])
    # each bristle's own reach, so that the edge is a brush's, not a line's
    reach = 1 + EDGE * (rng.rand(BRISTLES) - 0.5)
    ahead = np.gradient(pts[:, :2], axis=0)
    ahead /= np.maximum(np.hypot(ahead[:, 0], ahead[:, 1]), 1e-9)[:, None]
    for j in range(n):
        x, y, r = pts[j, 0], pts[j, 1], pts[j, 2]
        if r < 0.3:
            continue
        x0, x1 = int(max(0, x - r - 2)), int(min(W, x + r + 3))
        y0, y1 = int(max(0, y - r - 2)), int(min(H, y + r + 3))
        if x0 >= x1 or y0 >= y1:
            continue
        yy, xx = np.mgrid[y0:y1, x0:x1]
        dx, dy = xx + 0.5 - x, yy + 0.5 - y
        across_at = (dy * ahead[j, 0] - dx * ahead[j, 1]) / r
        b = np.clip(((across_at + 1) * 0.5 * BRISTLES).astype(int), 0, BRISTLES - 1)
        # the distance in the ellipse's own measure: along the lean (down
        # and to the right) as it is, across it NIB times as far
        u = (dx + dy) * 0.7071
        v = (dy - dx) * 0.7071 / NIB
        ink = np.clip(r * reach[b] - np.hypot(u, v) + 0.5, 0, 1) * inked[b, j]
        sub = canvas[y0:y1, x0:x1]
        np.maximum(sub, ink, out=sub)


def ink(name, scale):
    """The title's ink, `scale` pixels a texel: an 'L' picture of the
    block's size times `scale`."""
    (w, h), aspect, strokes = STROKES[name]
    # painted where a texel is as wide as it is high on the screen, then
    # made as wide as the block
    W = int(round(w * scale / aspect))
    canvas = np.zeros((h * scale, W), np.float32)
    for i, (dry, points) in enumerate(strokes):
        pts = [(x * scale / aspect, y * scale, r * scale) for x, y, r in points]
        paint_stroke(canvas, pts, dry, 1000 + 97 * i + sum(map(ord, name)))
    out = Image.fromarray(np.round(canvas * 255).astype(np.uint8), 'L')
    if W != w * scale:
        out = out.resize((w * scale, h * scale), Image.LANCZOS)
    return out


def grown(mask, pixels):
    """`mask` grown by `pixels` all round, its corners round: a pixel's
    ring at a time, the square's and the cross's in turn (an octagon)."""
    if pixels <= 0:
        return mask
    pad = int(pixels) + 1
    a = np.pad(np.asarray(mask, dtype=np.uint8), pad)
    for i in range(int(pixels)):
        rings = [np.roll(np.roll(a, dy, 0), dx, 1) for dy in (-1, 0, 1) for dx in (-1, 0, 1)
                 if dx == 0 or dy == 0 or i % 2 == 1]
        a = np.max(rings, axis=0)
    return Image.fromarray(a[pad:-pad, pad:-pad], 'L')


def picture(name, scale, top, bottom, core=None, rim=None, rim_pixels=0, shadow=None, shadow_step=(0, 0)):
    """The title in colour, `scale` pixels a texel (RGBA): its ink from
    `top` at the block's top to `bottom` at its foot, and, with `core`,
    that colour where the ink lies thickest; a rim of `rim` round it,
    `rim_pixels` wide; under it a shadow of `shadow`, `shadow_step`
    texels down and to the right."""
    mask = ink(name, scale)
    W, H = mask.size
    out = Image.new('RGBA', (W, H), (0, 0, 0, 0))
    if shadow is not None:
        dx, dy = (int(round(s * scale)) for s in shadow_step)
        moved = Image.new('L', (W, H), 0)
        moved.paste(mask, (dx, dy))
        out.paste(Image.new('RGBA', (W, H), tuple(shadow) + (255,)), (0, 0), moved)
    if rim is not None:
        out.paste(Image.new('RGBA', (W, H), tuple(rim) + (255,)), (0, 0), grown(mask, rim_pixels))
    t = np.linspace(0, 1, H, dtype=np.float32)[:, None, None]
    colour = (np.array(top, np.float32) * (1 - t) + np.array(bottom, np.float32) * t) * np.ones((1, W, 1), np.float32)
    if core is not None:
        # how deep in the ink: the ink smoothed over a texel and a half
        a = np.asarray(mask, dtype=np.float32) / 255.0
        depth = np.asarray(mask.filter(ImageFilter.BoxBlur(int(scale * 1.5))), dtype=np.float32) / 255.0
        depth = np.clip((depth - 0.55) / 0.4, 0, 1)[:, :, None] * (a[:, :, None] > 0)
        colour = colour * (1 - depth) + np.array(core, np.float32) * depth
    fill = Image.fromarray(np.round(colour).astype(np.uint8), 'RGB').convert('RGBA')
    out.paste(fill, (0, 0), mask)
    return out


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    names = sys.argv[2:] or list(STROKES)
    pictures = [ink(n, 8) for n in names]
    sheet = Image.new('RGB', (max(p.width for p in pictures), sum(p.height + 16 for p in pictures)), (236, 229, 211))
    y = 0
    for p in pictures:
        sheet.paste((18, 10, 8), (0, y), p)
        y += p.height + 16
    sheet.save(sys.argv[1])


if __name__ == '__main__':
    main()
