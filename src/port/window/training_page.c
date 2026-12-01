/* The native port's window: what training lays over its fight
 * (include/port_training.h; docs/PLAYING.md, "Training"). The input
 * display: a column for each pad under its count of wins, the newest
 * press on top, each line the frames it was held, the direction (an
 * arrow) and the buttons (the PlayStation's four shapes in their colours,
 * the shoulder buttons by name), as the fighters were given them; and a
 * line at the foot of what training is doing (recording, playing back,
 * frozen, slow); and the hit areas over the fighters: each point of the
 * body a disc where a blade wounds, a darker one in it where a blade kills
 * (the head, the chest, the hips), and each weapon's blade from the hand
 * to the point (and an off hand's), lit while it is in its frames of
 * hitting, and what the hit test tested it by that frame: the triangles
 * between where each blade was the frame before and where it is
 * (fight_TestBladesOnBodies', a pole arm's shaft and an off hand's blade
 * among them, a paired move's blow too) and a shot's line
 * (fighter_TestShot's). Drawn at the
 * window's own resolution, as the match's strip is (match_page.c), from
 * training's state (src/port/training.c), which the game's step alone writes:
 * from a copy of it the window's thread takes while the step is still
 * (port_TrainingPageTake), as the step may run on its own thread beside
 * the pictures drawn.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "menu.h"
#include "sdl_window.h"
#include "ui_draw.h"
#include "ui_layout.h"
#include "ui_style.h"
#include "port_training.h"

/* The game's screen, whose places these are given in: 640 by 240, shown
 * 4:3, so that a unit across is half a unit down. */
#define GAME_W 640
#define GAME_H 240

/* Sony's pad bits (libetc.h), which a hosted file does not include. */
#define PAD_L2 0x0001
#define PAD_R2 0x0002
#define PAD_L1 0x0004
#define PAD_R1 0x0008
#define PAD_TRIANGLE 0x0010
#define PAD_CIRCLE 0x0020
#define PAD_CROSS 0x0040
#define PAD_SQUARE 0x0080
#define PAD_SELECT 0x0100
#define PAD_START 0x0800
#define PAD_UP 0x1000
#define PAD_RIGHT 0x2000
#define PAD_DOWN 0x4000
#define PAD_LEFT 0x8000

/* The columns: under each side's count of wins, a line a press. */
#define COLUMN_W 104
#define COLUMN_X_1 10
#define COLUMN_X_2 (GAME_W - COLUMN_W - 10)
#define COLUMN_Y 34
/* FNV-1a's start and prime, for a column's key */
#define FNV_START 2166136261U
#define FNV_PRIME 16777619U
#define LINE_H 11
#define LINES 12
#define FRAMES_W 22 /* the frames' digits, right-aligned in this */
#define ARROW_X 30  /* the arrow's middle */
#define BUTTONS_X 42
#define BUTTON_STEP 12
#define SHOULDER_STEP 14
/* The line of what training does, at the foot, in the middle. */
#define STATUS_W 220
#define STATUS_H 14
#define STATUS_Y (GAME_H - STATUS_H - 8)

/* The colours, 0xAARRGGBB, the match's strip's own and the shapes'. */
#define COLOR_STRIP 0x900E121EU
#define COLOR_TEXT 0xFFEDEDF2U
#define COLOR_DIM 0xFF8E96AAU
#define COLOR_ARROW 0xFFE6C877U
#define COLOR_TRIANGLE 0xFF3FD7A0U
#define COLOR_CIRCLE 0xFFF0605AU
#define COLOR_CROSS 0xFF7AA8F0U
#define COLOR_SQUARE 0xFFE58AD0U
#define COLOR_SIDE_1 0xFFE8A05AU
#define COLOR_SIDE_2 0xFF7AB4F0U
#define SIZE_LINE 8
#define SIZE_STATUS 10
/* The hit areas: a wound's disc by its group (the head, the chest and
 * hips, an arm, a leg), the core that kills, a blade's line by side, and
 * the line while it can hit. */
#define COLOR_AREA_HEAD 0x50F0D060U
#define COLOR_AREA_BODY 0x48F0C050U
#define COLOR_AREA_ARM 0x4060C0F0U
#define COLOR_AREA_LEG 0x4050E0A0U
#define COLOR_AREA_EDGE 0xC0FFFFFFU
#define COLOR_AREA_CORE 0x90F03030U
#define COLOR_BLADE_1 0xE0E8A05AU
#define COLOR_BLADE_2 0xE07AB4F0U
#define COLOR_BLADE_HITS 0xFFFF4040U
/* the sweep a blade was tested by this frame, by side, and while it can
 * hit */
#define COLOR_SWEEP_1 0x40E8A05AU
#define COLOR_SWEEP_2 0x407AB4F0U
#define COLOR_SWEEP_HITS 0x50FF4040U
/* ... a pole arm's shaft, which wounds and never kills, and an off hand's
 * blade (a sidearm's) */
#define COLOR_SWEEP_SHAFT 0x38C8C8C8U
#define COLOR_SWEEP_OFF_HAND 0x48C080F0U
#define COLOR_OFF_HAND 0xE0C080F0U
/* a shot's line */
#define COLOR_SHOT 0xF0FFE070U
/* a thing thrown's step, and where it is; a handful of dirt's reach, and
 * the point of the other's it is measured to */
#define COLOR_THROWN 0xF0F070E0U
#define COLOR_DIRT 0xD0E0B070U
#define COLOR_DIRT_FILL 0x28E0B070U
/* the room round the areas' box, in the game's places */
#define AREA_MARGIN 8
/* The hit areas are drawn at no more than this many lines of the window
 * and shown smoothed to the look area's size: a picture as tall as the
 * window's 1440 lines is four times the pixels to draw and to hand to the
 * card each frame of the fight, for soft discs and lines that look the
 * same (2026-11-30: 25 to 40 ms a blank at 2560 by 1440). */
#define AREAS_LINES_MOST 720
/* ... in a canvas whose sides are a whole number of these pixels */
#define AREAS_SIZE_STEP 128

typedef struct {
    s32 drawn;
    s32 area_w;
    s32 area_h;
    u32 key;
    u32 *pixels;
    u32 room;
    PortRect box;
    /* a column of the input display but for its newest line's count of
     * frames, which goes up each frame the press is held: what the column
     * is drawn from again while only that count changes */
    u32 *base;
    u32 base_key;
    s32 has_base;
    s32 base_w;
    s32 base_h;
    PortRect base_box;
} TrainingCanvas;

/* The two columns and the line of what training does. */
#define CANVASES PORT_TRAINING_CANVASES
#define CANVAS_STATUS PORT_TRAINING_CANVAS_STATUS
#define CANVAS_AREAS PORT_TRAINING_CANVAS_AREAS
static TrainingCanvas g_training_canvases[CANVASES];
static TrainingCanvas *g_canvas;
static s32 g_training_now;
static s32 g_training_font_ok;
/* the size of the pixels port_TrainingPixels last gave
 * (port_TrainingPixelsSize) */
static s32 g_training_pixels_w;
static s32 g_training_pixels_h;

/* What of a column is drawn: all of it, all but the newest line's count of
 * frames, or that count alone. */
enum { COLUMN_ALL, COLUMN_BASE, COLUMN_COUNT };

static s32 g_training_column_part;

/* A line's strength in the column, per cent: the newest whole, the older
 * fading (docs/UI.md, 7.4); and the buttons' look, the set the prompts
 * show (the pad in hand's). */
#define FADE_WHOLE 100
#define FADE_FROM 4   /* the lines from this one fade */
#define FADE_LEAST 30 /* ... to this at the last */
static s32 g_training_fade = FADE_WHOLE;
static s32 g_training_set = PORT_UI_PROMPTS_PLAYSTATION;

#define FADE_RGB 0xFFFFFFU
#define FADE_ALPHA_AT 24
/* a face button of the pad in hand across, in parts of a shape's reach
 * (drawn whole: its disc over the column's strip) */
#define FACE_ACROSS 2.6f

static u32 port_TrainingFaded(u32 color) {
    return (color & FADE_RGB) |
           ((color >> FADE_ALPHA_AT) * (u32)g_training_fade / FADE_WHOLE)
               << FADE_ALPHA_AT;
}

/* ---- places and shapes ---- */

static s32 port_TrainingX(s32 x) {
    return x * g_canvas->area_w / GAME_W - g_canvas->box.x;
}

static s32 port_TrainingY(s32 y) {
    return y * g_canvas->area_h / GAME_H - g_canvas->box.y;
}

/* The last pixel laid over another (port_TrainingDot): an area is one
 * colour over the few that are under it, so that most of its pixels are a
 * mix made before. */
static u32 g_training_mix_under;
static u32 g_training_mix_color;
static u32 g_training_mix_out;

/* A pixel's colour laid over what is there by `cover` (0 to 1), as
 * port_FillRect lays it. */
static void port_TrainingDot(s32 x, s32 y, u32 color, float cover) {
    u32 alpha = (u32)((float)(color >> 24) * cover);
    u32 *pixel;

    if (alpha == 0 || x < 0 || y < 0 || x >= g_canvas->box.w ||
        y >= g_canvas->box.h) {
        return;
    }
    color = (alpha << 24) | (color & 0xFFFFFFU);
    pixel = &g_canvas->pixels[y * g_canvas->box.w + x];
    if (*pixel == 0) {
        /* over nothing, the colour itself */
        *pixel = color;
        return;
    }
    if (*pixel == g_training_mix_under && color == g_training_mix_color) {
        *pixel = g_training_mix_out;
        return;
    }
    g_training_mix_under = *pixel;
    g_training_mix_color = color;
    port_FillRect(pixel, 1, 1, 0, 0, 1, 1, color);
    g_training_mix_out = *pixel;
}

/* Newton's steps of port_TrainingRoot */
#define ROOT_STEPS 10

/* The square root of `squared` (at least 1) as match_page.c takes its
 * own. */
static float port_TrainingRoot(float squared) {
    float d = squared > 1.0f ? squared : 1.0f;
    s32 k;

    for (k = 0; k < ROOT_STEPS; k++) {
        d = 0.5f * (d + squared / d);
    }
    return d;
}

/* A pixel of a line (port_TrainingLine): covered by how near its middle
 * is to the line. */
static void port_TrainingLinePixel(
    s32 x, s32 y, float x0, float y0, float dx, float dy, float length2,
    float half, u32 color) {
    float px = (float)x + 0.5f - x0;
    float py = (float)y + 0.5f - y0;
    float along = length2 > 0.0f ? (px * dx + py * dy) / length2 : 0.0f;
    float ex;
    float ey;
    float d2;
    float d;
    float cover;

    along = along < 0.0f ? 0.0f : along > 1.0f ? 1.0f : along;
    ex = px - along * dx;
    ey = py - along * dy;
    d2 = ex * ex + ey * ey;
    /* well outside, or well inside: no root to take */
    if (d2 >= (half + 0.5f) * (half + 0.5f) && d2 >= (half + 0.5f)) {
        return;
    }
    if (half >= 1.5f && d2 <= (half - 0.5f) * (half - 0.5f)) {
        port_TrainingDot(x, y, color, 1.0f);
        return;
    }
    d = d2 < 1.0f ? d2 : port_TrainingRoot(d2);
    cover = half + 0.5f - d;
    if (cover > 0.0f) {
        port_TrainingDot(x, y, color, cover > 1.0f ? 1.0f : cover);
    }
}

/* A line of the window's pixels from (x0, y0) to (x1, y1), `width` wide,
 * its edge smoothed by how near each pixel's middle is to it. */
static void port_TrainingLine(
    float x0, float y0, float x1, float y1, float width, u32 color) {
    float dx = x1 - x0;
    float dy = y1 - y0;
    float length2 = dx * dx + dy * dy;
    float half = width / 2.0f;
    float ax = dx < 0.0f ? -dx : dx;
    float ay = dy < 0.0f ? -dy : dy;
    /* the band about the line a row (or a column) of it crosses, as far
     * on either side of where the line crosses as a pixel can be covered */
    float band =
        (half + 1.5f) * (length2 > 0.0f ? port_TrainingRoot(length2) : 1.0f) /
        (ax > ay ? (ax > 0.0f ? ax : 1.0f) : (ay > 0.0f ? ay : 1.0f));
    s32 left = (s32)((x0 < x1 ? x0 : x1) - half - 1.0f);
    s32 right = (s32)((x0 > x1 ? x0 : x1) + half + 1.0f);
    s32 top = (s32)((y0 < y1 ? y0 : y1) - half - 1.0f);
    s32 bottom = (s32)((y0 > y1 ? y0 : y1) + half + 1.0f);
    s32 x;
    s32 y;

    /* the canvas's pixels alone */
    left = left < 0 ? 0 : left;
    top = top < 0 ? 0 : top;
    right = right >= g_canvas->box.w ? g_canvas->box.w - 1 : right;
    bottom = bottom >= g_canvas->box.h ? g_canvas->box.h - 1 : bottom;
    if (ay >= ax) {
        /* steep: each row's pixels near where the line crosses it */
        for (y = top; y <= bottom; y++) {
            float at = ay > 0.0f ? x0 + ((float)y + 0.5f - y0) * dx / dy : x0;
            s32 from = (s32)(at - band) - 1;
            s32 to = (s32)(at + band) + 1;

            for (x = from < left ? left : from; x <= to && x <= right; x++) {
                port_TrainingLinePixel(
                    x, y, x0, y0, dx, dy, length2, half, color);
            }
        }
        return;
    }
    /* shallow: each column's */
    for (x = left; x <= right; x++) {
        float at = y0 + ((float)x + 0.5f - x0) * dy / dx;
        s32 from = (s32)(at - band) - 1;
        s32 to = (s32)(at + band) + 1;

        for (y = from < top ? top : from; y <= to && y <= bottom; y++) {
            port_TrainingLinePixel(x, y, x0, y0, dx, dy, length2, half, color);
        }
    }
}

/* A ring round (cx, cy) of the window's pixels. */
static void port_TrainingRing(
    float cx, float cy, float r, float width, u32 color) {
    s32 reach = (s32)(r + width) + 2;
    float outer = r + width / 2.0f + 0.5f;
    float inner = r - width / 2.0f - 0.5f;
    s32 x;
    s32 y;

    for (y = -reach; y <= reach; y++) {
        for (x = -reach; x <= reach; x++) {
            float fx = (float)x + 0.5f + (cx - (float)(s32)cx);
            float fy = (float)y + 0.5f + (cy - (float)(s32)cy);
            float d2 = fx * fx + fy * fy;
            float d;
            float cover;

            /* well off the ring, in or out: no root to take */
            if (d2 >= outer * outer || (inner > 1.0f && d2 <= inner * inner)) {
                continue;
            }
            d = port_TrainingRoot(d2);
            cover = width / 2.0f + 0.5f - (d > r ? d - r : r - d);
            if (cover > 0.0f) {
                port_TrainingDot((s32)cx + x, (s32)cy + y, color,
                                 cover > 1.0f ? 1.0f : cover);
            }
        }
    }
}

static void port_TrainingText(
    s32 x, s32 y, s32 lines, const char *text, u32 color, s32 align) {
    PortTextStyle style;
    s32 px = port_TrainingX(x);

    memset(&style, 0, sizeof(style));
    style.face = PORT_FACE_BOLD;
    style.size = lines * g_canvas->area_h / GAME_H;
    if (style.size < 6) {
        style.size = 6;
    }
    style.color = color;
    style.shadow = 0xC0000000U;
    style.shadow_px = style.size >= 24 ? 2 : 1;
    if (align == 0) {
        px -= port_TextMeasure(text, &style) / 2;
    } else if (align > 0) {
        px -= port_TextMeasure(text, &style);
    }
    port_TextDraw(g_canvas->pixels, g_canvas->box.w, g_canvas->box.h, px,
                  port_TrainingY(y), text, &style);
}

static void port_TrainingRect(s32 x, s32 y, s32 w, s32 h, u32 color) {
    s32 x0 = port_TrainingX(x);
    s32 y0 = port_TrainingY(y);

    port_FillRect(
        g_canvas->pixels, g_canvas->box.w, g_canvas->box.h, x0, y0,
        port_TrainingX(x + w) - x0, port_TrainingY(y + h) - y0, color);
}

/* A triangle of the window's pixels, filled: each pixel whose middle is
 * inside it (on its edge counted once, by the top-left rule, so that two
 * triangles sharing an edge do not lay their colour there twice). */
static void port_TrainingTriangle(const float *x, const float *y, u32 color) {
    float area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
    float lo_x = x[0];
    float hi_x = x[0];
    float lo_y = y[0];
    float hi_y = y[0];
    s32 left;
    s32 right;
    s32 top;
    s32 bottom;
    s32 px;
    s32 py;
    s32 k;

    if (area == 0.0f) {
        return;
    }
    for (k = 1; k < 3; k++) {
        lo_x = x[k] < lo_x ? x[k] : lo_x;
        hi_x = x[k] > hi_x ? x[k] : hi_x;
        lo_y = y[k] < lo_y ? y[k] : lo_y;
        hi_y = y[k] > hi_y ? y[k] : hi_y;
    }
    left = lo_x < 0.0f ? 0 : (s32)lo_x;
    top = lo_y < 0.0f ? 0 : (s32)lo_y;
    right = hi_x >= (float)g_canvas->box.w ? g_canvas->box.w - 1 : (s32)hi_x;
    bottom = hi_y >= (float)g_canvas->box.h ? g_canvas->box.h - 1 : (s32)hi_y;
    for (py = top; py <= bottom; py++) {
        float cy = (float)py + 0.5f;
        float span_lo = hi_x;
        float span_hi = lo_x;
        s32 from;
        s32 to;

        /* where the row crosses the edges: the pixels between alone */
        for (k = 0; k < 3; k++) {
            s32 next = k == 2 ? 0 : k + 1;
            float at;

            if ((cy < y[k] && cy < y[next]) || (cy > y[k] && cy > y[next])) {
                continue;
            }
            at = y[next] != y[k]
                     ? x[k] + (cy - y[k]) * (x[next] - x[k]) / (y[next] - y[k])
                     : (x[k] < x[next] ? x[k] : x[next]);
            span_lo = at < span_lo ? at : span_lo;
            at = y[next] != y[k] ? at : (x[k] > x[next] ? x[k] : x[next]);
            span_hi = at > span_hi ? at : span_hi;
        }
        from = (s32)span_lo - 1;
        to = (s32)span_hi + 1;
        for (px = from < left ? left : from; px <= to && px <= right; px++) {
            float cx = (float)px + 0.5f;
            s32 inside = TRUE;

            for (k = 0; k < 3 && inside; k++) {
                s32 next = k == 2 ? 0 : k + 1;
                float ex = x[next] - x[k];
                float ey = y[next] - y[k];
                float side = (ex * (cy - y[k]) - ey * (cx - x[k])) *
                             (area > 0.0f ? 1.0f : -1.0f);
                /* an edge's own pixels belong to the triangle on its top
                 * or left side alone */
                s32 top_left =
                    area > 0.0f ? (ey < 0.0f || (ey == 0.0f && ex > 0.0f))
                                : (ey > 0.0f || (ey == 0.0f && ex < 0.0f));

                inside = side > 0.0f || (side == 0.0f && top_left);
            }
            if (inside) {
                port_TrainingDot(px, py, color, 1.0f);
            }
        }
    }
}

/* A disc round (cx, cy) of the window's pixels, filled and edged. */
static void port_TrainingDisc(float cx, float cy, float r, u32 fill, u32 edge) {
    s32 reach = (s32)r + 2;
    s32 x;
    s32 y;

    if (r < 0.5f) {
        return;
    }
    for (y = -reach; y <= reach; y++) {
        for (x = -reach; x <= reach; x++) {
            float fx = (float)((s32)cx + x) + 0.5f - cx;
            float fy = (float)((s32)cy + y) + 0.5f - cy;
            float d2 = fx * fx + fy * fy;
            float d;
            float inside;

            /* well outside, or well inside the edge: no root to take */
            if (d2 >= (r + 0.5f) * (r + 0.5f) && d2 >= r + 0.5f) {
                continue;
            }
            if (r >= 2.0f && d2 <= (r - 1.0f) * (r - 1.0f)) {
                port_TrainingDot((s32)cx + x, (s32)cy + y, fill, 1.0f);
                continue;
            }
            d = d2 < 1.0f ? d2 : port_TrainingRoot(d2);
            inside = r + 0.5f - d;
            if (inside <= 0.0f) {
                continue;
            }
            port_TrainingDot(
                (s32)cx + x, (s32)cy + y, fill, inside > 1.0f ? 1.0f : inside);
            if (edge != 0 && inside < 1.5f) {
                port_TrainingDot((s32)cx + x, (s32)cy + y, edge,
                                 inside > 1.0f ? 2.0f - inside : inside);
            }
        }
    }
}

/* ---- a press ---- */

/* The arrow of the direction held, round (x, y) of the game's places, as
 * the screen has it: right is right. */
static void port_TrainingArrow(s32 x, s32 y, u16 buttons) {
    float scale = (float)g_canvas->area_h / GAME_H;
    float cx = (float)port_TrainingX(x);
    float cy = (float)port_TrainingY(y);
    float dx =
        (float)(((buttons & PAD_RIGHT) != 0) - ((buttons & PAD_LEFT) != 0));
    float dy = (float)(((buttons & PAD_DOWN) != 0) - ((buttons & PAD_UP) != 0));
    float reach = 3.6f * scale;
    float unit;
    float tx;
    float ty;
    float width = scale * 0.9f;

    if (dx == 0.0f && dy == 0.0f) {
        port_TrainingRing(
            cx, cy, 0.9f * scale, width, port_TrainingFaded(COLOR_DIM));
        return;
    }
    /* across, a unit is half a unit down: the arrow's length in pixels */
    unit = dx != 0.0f && dy != 0.0f ? 0.7071f : 1.0f;
    tx = cx + dx * unit * reach;
    ty = cy + dy * unit * reach;
    port_TrainingLine(cx - dx * unit * reach, cy - dy * unit * reach, tx, ty,
                      width, port_TrainingFaded(COLOR_ARROW));
    /* the head: two strokes back from the point, a quarter turn apart */
    port_TrainingLine(tx, ty, tx - (dx - dy) * unit * reach * 0.55f,
                      ty - (dy + dx) * unit * reach * 0.55f, width,
                      port_TrainingFaded(COLOR_ARROW));
    port_TrainingLine(tx, ty, tx - (dx + dy) * unit * reach * 0.55f,
                      ty - (dy - dx) * unit * reach * 0.55f, width,
                      port_TrainingFaded(COLOR_ARROW));
}

/* One of the four shapes round (x, y) of the game's places. */
static void port_TrainingShape(s32 x, s32 y, u16 button) {
    float scale = (float)g_canvas->area_h / GAME_H;
    float cx = (float)port_TrainingX(x);
    float cy = (float)port_TrainingY(y);
    float r = 3.2f * scale;
    float width = scale * 0.85f;

    if (g_training_set == PORT_UI_PROMPTS_XBOX ||
        g_training_set == PORT_UI_PROMPTS_NINTENDO) {
        /* the pad in hand's letters, by the button's place */
        PortUiCanvas canvas;

        canvas.pixels = g_canvas->pixels;
        canvas.w = g_canvas->box.w;
        canvas.h = g_canvas->box.h;
        canvas.ui = NULL;
        canvas.frame = PORT_UI_HUD;
        port_UiFaceButton(
            &canvas, (s32)cx, (s32)cy, (s32)(r * FACE_ACROSS), g_training_set,
            button == PAD_CROSS    ? PORT_UI_FACE_BOTTOM
            : button == PAD_CIRCLE ? PORT_UI_FACE_RIGHT
            : button == PAD_SQUARE ? PORT_UI_FACE_LEFT
                                   : PORT_UI_FACE_TOP);
        return;
    }
    if (button == PAD_CIRCLE) {
        port_TrainingRing(
            cx, cy, r * 0.85f, width, port_TrainingFaded(COLOR_CIRCLE));
    } else if (button == PAD_CROSS) {
        u32 color = port_TrainingFaded(COLOR_CROSS);

        port_TrainingLine(cx - r * 0.7f, cy - r * 0.7f, cx + r * 0.7f,
                          cy + r * 0.7f, width, color);
        port_TrainingLine(cx - r * 0.7f, cy + r * 0.7f, cx + r * 0.7f,
                          cy - r * 0.7f, width, color);
    } else if (button == PAD_SQUARE) {
        float s = r * 0.72f;
        u32 color = port_TrainingFaded(COLOR_SQUARE);

        port_TrainingLine(cx - s, cy - s, cx + s, cy - s, width, color);
        port_TrainingLine(cx + s, cy - s, cx + s, cy + s, width, color);
        port_TrainingLine(cx + s, cy + s, cx - s, cy + s, width, color);
        port_TrainingLine(cx - s, cy + s, cx - s, cy - s, width, color);
    } else {
        float top = cy - r * 0.85f;
        float foot = cy + r * 0.6f;
        u32 color = port_TrainingFaded(COLOR_TRIANGLE);

        port_TrainingLine(cx, top, cx + r * 0.85f, foot, width, color);
        port_TrainingLine(
            cx + r * 0.85f, foot, cx - r * 0.85f, foot, width, color);
        port_TrainingLine(cx - r * 0.85f, foot, cx, top, width, color);
    }
}

/* A line of the display: the frames, the arrow, the buttons. */
static void port_TrainingPress(
    s32 x, s32 y, const PortTrainingPress *press, s32 is_newest) {
    static const u16 g_shapes[] = {
        PAD_TRIANGLE, PAD_CIRCLE, PAD_CROSS, PAD_SQUARE};

    static const struct {
        u16 bit;
        const char *name;
    } g_shoulders[] = {{PAD_L1, "L1"}, {PAD_R1, "R1"},    {PAD_L2, "L2"},
                       {PAD_R2, "R2"}, {PAD_START, "St"}, {PAD_SELECT, "Se"}};

    char frames[8];
    s32 at = x + BUTTONS_X;
    u32 i;

    snprintf(frames, sizeof(frames), "%u",
             (unsigned)(press->frames > 999 ? 999 : press->frames));
    if (g_training_column_part == COLUMN_ALL ||
        (g_training_column_part == COLUMN_COUNT) == is_newest) {
        port_TrainingText(
            x + FRAMES_W, y + LINE_H - 3, SIZE_LINE, frames,
            port_TrainingFaded(is_newest ? COLOR_TEXT : COLOR_DIM), 1);
    }
    if (g_training_column_part == COLUMN_COUNT) {
        return;
    }
    port_TrainingArrow(x + ARROW_X, y + LINE_H / 2, press->buttons);
    for (i = 0; i < sizeof(g_shapes) / sizeof(g_shapes[0]); i++) {
        if (press->buttons & g_shapes[i]) {
            port_TrainingShape(at, y + LINE_H / 2, g_shapes[i]);
            at += BUTTON_STEP;
        }
    }
    for (i = 0; i < sizeof(g_shoulders) / sizeof(g_shoulders[0]); i++) {
        if (press->buttons & g_shoulders[i].bit) {
            port_TrainingText(
                at - 4, y + LINE_H - 3, SIZE_LINE - 1, g_shoulders[i].name,
                port_TrainingFaded(COLOR_TEXT), -1);
            at += SHOULDER_STEP;
        }
    }
}

/* ---- what is shown ---- */

/* Training's state as the step last left it (port_TrainingPageTake): a
 * picture drawn beside a running step never has half of one frame's
 * hit areas and half of the next's. */
static PortTraining g_seen_training;
static PortTrainingAreas g_seen_areas;

void port_TrainingPageTake(void) {
    g_seen_training = g_port_training;
    g_seen_areas = g_port_training_areas;
}

static s32 port_TrainingShown(void) {
    return g_seen_training.is_on && !g_seen_training.in_pause &&
           port_IsFightScreen();
}

/* A key of what a canvas shows: drawn again when it changes. */
static u32 port_TrainingKey(s32 which) {
    const PortTraining *training = &g_seen_training;
    u32 key = FNV_START;
    s32 i;

    if (which == CANVAS_AREAS) {
        return g_seen_areas.frame;
    }
    if (which == CANVAS_STATUS) {
        key ^= (u32)training->recording | (u32)training->playing << 4 |
               (u32)training->frozen << 8 | (u32)training->slow << 12 |
               (u32)training->dummy << 16 | (u32)training->record_at << 20;
        return key;
    }
    for (i = 0; i < training->shown_count[which]; i++) {
        key = (key ^ training->shown[which][i].buttons) * FNV_PRIME;
        key = (key ^ training->shown[which][i].frames) * FNV_PRIME;
    }
    key = (key ^ (u32)port_UiPromptSetNow()) * FNV_PRIME;
    return key ^ (u32)training->shown_count[which];
}

/* A column's key but for its newest line's count of frames. */
static u32 port_TrainingBaseKey(s32 which) {
    const PortTraining *training = &g_port_training;
    u32 key = FNV_START;
    s32 i;

    for (i = 0; i < training->shown_count[which]; i++) {
        key = (key ^ training->shown[which][i].buttons) * FNV_PRIME;
        if (i > 0) {
            key = (key ^ training->shown[which][i].frames) * FNV_PRIME;
        }
    }
    key = (key ^ (u32)port_UiPromptSetNow()) * FNV_PRIME;
    return key ^ (u32)training->shown_count[which];
}

/* A pad's column of the buttons it held and for how many frames, drawn
 * again only from the first line that changed. */
static void port_TrainingColumn(s32 pad) {
    const PortTraining *training = &g_seen_training;
    s32 x = pad == 0 ? COLUMN_X_1 : COLUMN_X_2;
    s32 count =
        training->shown_count[pad] < LINES ? training->shown_count[pad] : LINES;
    s32 i;

    g_training_set = port_UiPromptSetNow();
    if (g_training_column_part == COLUMN_COUNT) {
        if (count > 0) {
            g_training_fade = FADE_WHOLE;
            port_TrainingPress(
                x, COLUMN_Y + 3 + LINE_H, &training->shown[pad][0], TRUE);
        }
        return;
    }
    port_TrainingRect(
        x, COLUMN_Y, COLUMN_W, 4 + LINE_H * (count + 1), COLOR_STRIP);
    port_TrainingRect(
        x, COLUMN_Y, COLUMN_W, 1, pad == 0 ? COLOR_SIDE_1 : COLOR_SIDE_2);
    port_TrainingText(
        x + 4, COLUMN_Y + LINE_H - 2, SIZE_LINE, pad == 0 ? "P1" : "Dummy",
        pad == 0 ? COLOR_SIDE_1 : COLOR_SIDE_2, -1);
    port_TrainingText(x + COLUMN_W - 4, COLUMN_Y + LINE_H - 2, SIZE_LINE - 1,
                      "frames", COLOR_DIM, 1);
    for (i = 0; i < count; i++) {
        /* older lines fainter, from FADE_FROM to FADE_LEAST at the last */
        g_training_fade =
            i < FADE_FROM
                ? FADE_WHOLE
                : FADE_WHOLE - (FADE_WHOLE - FADE_LEAST) * (i - FADE_FROM + 1) /
                                   (LINES - FADE_FROM);
        port_TrainingPress(x, COLUMN_Y + 3 + LINE_H * (i + 1),
                           &training->shown[pad][i], i == 0);
    }
    g_training_fade = FADE_WHOLE;
}

/* The hit areas, as the last frame of the fight noted them. */
static void port_TrainingAreas(void) {
    static const u32 g_fills[4] = {
        COLOR_AREA_HEAD, COLOR_AREA_BODY, COLOR_AREA_ARM, COLOR_AREA_LEG};
    const PortTrainingAreas *areas = &g_seen_areas;
    float per_unit = (float)g_canvas->area_w / GAME_W;
    s32 side;
    s32 i;

    for (side = 0; side < 2; side++) {
        /* the limbs first, the body over them, the cores last */
        s32 group;

        for (group = 3; group >= 0; group--) {
            for (i = 0; i < PORT_TRAINING_BODY_POINTS; i++) {
                const PortTrainingArea *area = &areas->body[side][i];

                if (!area->seen || area->group != group) {
                    continue;
                }
                port_TrainingDisc((float)port_TrainingX(area->x),
                                  (float)port_TrainingY(area->y),
                                  (float)area->radius * per_unit,
                                  g_fills[group], COLOR_AREA_EDGE);
            }
        }
        for (i = 0; i < PORT_TRAINING_BODY_POINTS; i++) {
            const PortTrainingArea *area = &areas->body[side][i];

            if (area->seen && area->core_radius > 0) {
                port_TrainingDisc(
                    (float)port_TrainingX(area->x),
                    (float)port_TrainingY(area->y),
                    (float)area->core_radius * per_unit, COLOR_AREA_CORE, 0);
            }
        }
    }
    for (side = 0; side < 2; side++) {
        u32 blade_fill = areas->blade_hits[side] ? COLOR_SWEEP_HITS
                         : side == 0             ? COLOR_SWEEP_1
                                                 : COLOR_SWEEP_2;
        float edge = 1.0f * (float)g_canvas->area_h / GAME_H;

        for (i = 0; i < areas->sweep_count[side]; i++) {
            const s16(*corner)[2] = areas->sweep[side][i];
            u32 fill =
                areas->sweep_kind[side][i] == PORT_TRAINING_SWEEP_SHAFT
                    ? COLOR_SWEEP_SHAFT
                : areas->sweep_kind[side][i] == PORT_TRAINING_SWEEP_OFF_HAND
                    ? COLOR_SWEEP_OFF_HAND
                    : blade_fill;
            float x[3];
            float y[3];
            s32 k;

            if (!areas->sweep_seen[side][i]) {
                continue;
            }
            for (k = 0; k < 3; k++) {
                x[k] = (float)port_TrainingX(corner[k][0]);
                y[k] = (float)port_TrainingY(corner[k][1]);
            }
            port_TrainingTriangle(x, y, fill);
            for (k = 0; k < 3; k++) {
                port_TrainingLine(
                    x[k], y[k], x[k == 2 ? 0 : k + 1], y[k == 2 ? 0 : k + 1],
                    edge, fill | 0x30000000U);
            }
        }
        for (i = 0; i < areas->shot_count[side]; i++) {
            const s16(*end)[2] = areas->shot[side][i];

            if (areas->shot_seen[side][i]) {
                port_TrainingLine(
                    (float)port_TrainingX(end[0][0]),
                    (float)port_TrainingY(end[0][1]),
                    (float)port_TrainingX(end[1][0]),
                    (float)port_TrainingY(end[1][1]), 2.0f * edge, COLOR_SHOT);
            }
        }
        /* what it threw: each thing's step, which strikes a body point's
         * sphere it passes through, and a handful of dirt's reach round
         * it, which catches the other where the point he stands by is in
         * it */
        for (i = 0; i < areas->thrown_count[side]; i++) {
            const s16(*end)[2] = areas->thrown[side][i];

            if (areas->thrown_seen[side][i]) {
                port_TrainingLine((float)port_TrainingX(end[0][0]),
                                  (float)port_TrainingY(end[0][1]),
                                  (float)port_TrainingX(end[1][0]),
                                  (float)port_TrainingY(end[1][1]), 2.4f * edge,
                                  COLOR_THROWN);
                port_TrainingDisc((float)port_TrainingX(end[1][0]),
                                  (float)port_TrainingY(end[1][1]), 2.4f * edge,
                                  COLOR_THROWN, 0);
            }
        }
        for (i = 0; i < areas->dirt_count[side]; i++) {
            const s16 *at = areas->dirt[side][i];

            if (areas->dirt_seen[side][i]) {
                port_TrainingDisc(
                    (float)port_TrainingX(at[0]), (float)port_TrainingY(at[1]),
                    (float)areas->dirt_radius[side][i] * per_unit,
                    COLOR_DIRT_FILL, COLOR_DIRT);
            }
        }
        if (areas->dirt_target_seen[side]) {
            port_TrainingDisc(
                (float)port_TrainingX(areas->dirt_target[side][0]),
                (float)port_TrainingY(areas->dirt_target[side][1]), 2.0f * edge,
                COLOR_DIRT, 0);
        }
    }
    for (side = 0; side < 2; side++) {
        u32 color = areas->blade_hits[side] ? COLOR_BLADE_HITS
                    : side == 0             ? COLOR_BLADE_1
                                            : COLOR_BLADE_2;
        float width = (areas->blade_hits[side] ? 2.6f : 1.6f) *
                      (float)g_canvas->area_h / GAME_H;

        if (!areas->blade_live[side]) {
            continue;
        }
        for (i = 0; i + 1 < areas->blade_points[side]; i++) {
            if (!areas->blade_seen[side][i] ||
                !areas->blade_seen[side][i + 1]) {
                continue;
            }
            port_TrainingLine(
                (float)port_TrainingX(areas->blade[side][i][0]),
                (float)port_TrainingY(areas->blade[side][i][1]),
                (float)port_TrainingX(areas->blade[side][i + 1][0]),
                (float)port_TrainingY(areas->blade[side][i + 1][1]), width,
                color);
        }
        for (i = 0; i < areas->blade_points[side]; i++) {
            if (areas->blade_seen[side][i]) {
                port_TrainingDisc(
                    (float)port_TrainingX(areas->blade[side][i][0]),
                    (float)port_TrainingY(areas->blade[side][i][1]),
                    width * 1.2f, color, 0);
            }
        }
        /* the off hand's blade, a sidearm's */
        if (areas->off_hand_live[side] && areas->off_hand_seen[side][0] &&
            areas->off_hand_seen[side][1]) {
            port_TrainingLine(
                (float)port_TrainingX(areas->off_hand[side][0][0]),
                (float)port_TrainingY(areas->off_hand[side][0][1]),
                (float)port_TrainingX(areas->off_hand[side][1][0]),
                (float)port_TrainingY(areas->off_hand[side][1][1]), width,
                areas->blade_hits[side] ? COLOR_BLADE_HITS : COLOR_OFF_HAND);
        }
    }
}

/* Where the hit areas are on the game's screen, with room round them. */
static void port_TrainingAreasBox(s32 *x, s32 *y, s32 *w, s32 *h) {
    const PortTrainingAreas *areas = &g_seen_areas;
    s32 left = 0x7FFF;
    s32 top = 0x7FFF;
    s32 right = -0x7FFF;
    s32 bottom = -0x7FFF;
    s32 side;
    s32 i;

    for (side = 0; side < 2; side++) {
        for (i = 0; i < PORT_TRAINING_BODY_POINTS; i++) {
            const PortTrainingArea *area = &areas->body[side][i];

            if (area->seen) {
                left = area->x - area->radius < left ? area->x - area->radius
                                                     : left;
                right = area->x + area->radius > right ? area->x + area->radius
                                                       : right;
                top = area->y - area->radius / 2 < top
                          ? area->y - area->radius / 2
                          : top;
                bottom = area->y + area->radius / 2 > bottom
                             ? area->y + area->radius / 2
                             : bottom;
            }
        }
        for (i = 0; i < areas->blade_points[side]; i++) {
            if (areas->blade_seen[side][i]) {
                const s16 *at = areas->blade[side][i];

                left = at[0] < left ? at[0] : left;
                right = at[0] > right ? at[0] : right;
                top = at[1] < top ? at[1] : top;
                bottom = at[1] > bottom ? at[1] : bottom;
            }
        }
        for (i = 0; i < areas->sweep_count[side]; i++) {
            s32 k;

            if (!areas->sweep_seen[side][i]) {
                continue;
            }
            for (k = 0; k < 3; k++) {
                const s16 *at = areas->sweep[side][i][k];

                left = at[0] < left ? at[0] : left;
                right = at[0] > right ? at[0] : right;
                top = at[1] < top ? at[1] : top;
                bottom = at[1] > bottom ? at[1] : bottom;
            }
        }
        for (i = 0; i < areas->shot_count[side]; i++) {
            s32 k;

            if (!areas->shot_seen[side][i]) {
                continue;
            }
            for (k = 0; k < 2; k++) {
                const s16 *at = areas->shot[side][i][k];

                left = at[0] < left ? at[0] : left;
                right = at[0] > right ? at[0] : right;
                top = at[1] < top ? at[1] : top;
                bottom = at[1] > bottom ? at[1] : bottom;
            }
        }
        for (i = 0; i < areas->thrown_count[side]; i++) {
            s32 k;

            if (!areas->thrown_seen[side][i]) {
                continue;
            }
            for (k = 0; k < 2; k++) {
                const s16 *at = areas->thrown[side][i][k];

                left = at[0] < left ? at[0] : left;
                right = at[0] > right ? at[0] : right;
                top = at[1] < top ? at[1] : top;
                bottom = at[1] > bottom ? at[1] : bottom;
            }
        }
        for (i = 0; i < areas->dirt_count[side]; i++) {
            const s16 *at = areas->dirt[side][i];
            s32 radius = areas->dirt_radius[side][i];

            if (!areas->dirt_seen[side][i]) {
                continue;
            }
            left = at[0] - radius < left ? at[0] - radius : left;
            right = at[0] + radius > right ? at[0] + radius : right;
            top = at[1] - radius / 2 < top ? at[1] - radius / 2 : top;
            bottom = at[1] + radius / 2 > bottom ? at[1] + radius / 2 : bottom;
        }
    }
    /* what the window can show: the screen's height, and across it as far
     * as a picture twice as wide as the console's goes */
    left = left < -GAME_W / 2 ? -GAME_W / 2 : left;
    right = right > GAME_W + GAME_W / 2 ? GAME_W + GAME_W / 2 : right;
    top = top < 0 ? 0 : top;
    bottom = bottom > GAME_H ? GAME_H : bottom;
    *x = left - AREA_MARGIN;
    *y = top - AREA_MARGIN;
    *w = right > left ? right - left + 2 * AREA_MARGIN : 0;
    *h = bottom > top ? bottom - top + 2 * AREA_MARGIN : 0;
}

/* Whether the strip has anything to say: a recording or its playing
 * back, a dummy that does more than stand, slow motion or a freeze. */
static s32 port_TrainingStatusOn(void) {
    const PortTraining *training = &g_seen_training;

    return training->recording || training->playing || training->frozen ||
           training->slow > 1 || training->dummy != 0;
}

/* The strip at the foot (docs/UI.md, 7.4): the seal-red dot and REC while
 * recording, PLAY while playing back, the slot and the time; else the
 * dummy's mode; and the speed. */
static void port_TrainingStatus(void) {
    static const char * const g_dummies[PORT_TRAINING_DUMMIES] = {
        "Dummy stands", "Dummy guards", "Dummy plays back"};
    const PortTraining *training = &g_seen_training;
    char line[96];
    u32 color = COLOR_TEXT;

    if (training->recording) {
        snprintf(line, sizeof(line), "REC   Slot %d   %d.%d s",
                 training->recording, training->record_at / 30,
                 training->record_at % 30 / 3);
        color = PORT_UI_SEAL;
    } else if (training->playing) {
        snprintf(line, sizeof(line), "PLAY   Slot %d", training->playing);
    } else {
        snprintf(
            line, sizeof(line), "%s",
            g_dummies[training->dummy < PORT_TRAINING_DUMMIES ? training->dummy
                                                              : 0]);
    }
    if (training->frozen) {
        snprintf(line + strlen(line), sizeof(line) - strlen(line), "   Frozen");
    } else if (training->slow > 1) {
        snprintf(line + strlen(line), sizeof(line) - strlen(line),
                 "   Slow 1/%d", training->slow);
    }
    port_TrainingRect(
        (GAME_W - STATUS_W) / 2, STATUS_Y, STATUS_W, STATUS_H, PORT_UI_STRIP);
    port_TrainingRect(
        (GAME_W - STATUS_W) / 2, STATUS_Y, STATUS_W, 1, PORT_UI_GOLD_LINE);
    if (training->recording) {
        port_TrainingDisc(
            (float)port_TrainingX((GAME_W - STATUS_W) / 2 + 10),
            (float)port_TrainingY(STATUS_Y + STATUS_H / 2),
            2.4f * g_canvas->area_h / GAME_H, PORT_UI_SEAL, PORT_UI_SEAL);
    }
    port_TrainingText(
        GAME_W / 2, STATUS_Y + STATUS_H - 4, SIZE_STATUS, line, color, 0);
}

/* A column of the input display into its canvas: from its base where only
 * the newest line's count of frames has changed since the base was drawn
 * (the count goes up each frame a press is held), else whole, the base
 * drawn again first. */
static void port_TrainingColumnDraw(
    s32 which, u32 need, s32 area_w, s32 area_h) {
    u32 base_key = port_TrainingBaseKey(which);
    u32 *pixels = g_canvas->pixels;

    if (g_canvas->base == NULL) {
        memset(pixels, 0, (size_t)need * sizeof(u32));
        port_TrainingColumn(which);
        return;
    }
    if (!g_canvas->has_base || g_canvas->base_key != base_key ||
        g_canvas->base_w != area_w || g_canvas->base_h != area_h ||
        memcmp(&g_canvas->base_box, &g_canvas->box, sizeof(PortRect)) != 0) {
        memset(g_canvas->base, 0, (size_t)need * sizeof(u32));
        g_canvas->pixels = g_canvas->base;
        g_training_column_part = COLUMN_BASE;
        port_TrainingColumn(which);
        g_canvas->pixels = pixels;
        g_canvas->has_base = TRUE;
        g_canvas->base_key = base_key;
        g_canvas->base_w = area_w;
        g_canvas->base_h = area_h;
        g_canvas->base_box = g_canvas->box;
    }
    memcpy(pixels, g_canvas->base, (size_t)need * sizeof(u32));
    g_training_column_part = COLUMN_COUNT;
    port_TrainingColumn(which);
    g_training_column_part = COLUMN_ALL;
}

void port_TrainingCanvasChoose(s32 which) { g_training_now = which; }

/* The input columns' top under the hud frame's, in reference pixels: under
 * the game's count of wins. */
#define COLUMNS_DOWN 110

/* Where the input columns and the line of what training does are shown
 * (docs/UI.md, 7.4): the columns at the hud frame's left and right edges,
 * under the marks' room, the line at its foot in the middle; each drawn
 * as before and only placed there. In window pixels from the console
 * frame's corner, as port_DrawOverlay lays a box. */
static void port_TrainingPlace(s32 which, PortRect *box) {
    PortUiFrame ui;
    const PortRect *hud;
    const PortRect *console;

    port_UiFrameNow(&ui);
    hud = &ui.frame[PORT_UI_HUD];
    console = &ui.frame[PORT_UI_CONSOLE];
    if (which == CANVAS_STATUS) {
        box->x = hud->x + (hud->w - box->w) / 2;
        box->y = hud->y + hud->h - box->h;
    } else {
        box->x = which == 0 ? hud->x : hud->x + hud->w - box->w;
        box->y = hud->y + port_UiPx(&ui, PORT_UI_HUD, COLUMNS_DOWN);
    }
    box->x -= console->x;
    box->y -= console->y;
}

void port_TrainingPixelsSize(s32 *w, s32 *h) {
    *w = g_training_pixels_w;
    *h = g_training_pixels_h;
}

s32 port_TrainingPixels(
    s32 shown_w, s32 shown_h, const u32 **pixels, PortRect *box) {
    s32 which = g_training_now;
    s32 area_w = shown_w;
    s32 area_h = shown_h;
    u32 key;
    u32 need;
    s32 x;
    s32 y;
    s32 w;
    s32 h;

    if (which < 0 || which >= CANVASES || !port_TrainingShown() ||
        area_w <= 0 || area_h <= 0) {
        return FALSE;
    }
    if (which < CANVAS_STATUS && g_seen_training.shown_count[which] == 0) {
        return FALSE;
    }
    if (which == CANVAS_AREAS && !g_seen_areas.on) {
        return FALSE;
    }
    if (which == CANVAS_STATUS && !port_TrainingStatusOn()) {
        /* nothing on: no strip */
        return FALSE;
    }
    if (!g_training_font_ok) {
        g_training_font_ok = port_FontStart();
        if (!g_training_font_ok) {
            return FALSE;
        }
    }
    if (which == CANVAS_AREAS && area_h > AREAS_LINES_MOST) {
        area_w = area_w * AREAS_LINES_MOST / area_h;
        area_h = AREAS_LINES_MOST;
    }
    g_canvas = &g_training_canvases[which];
    key = port_TrainingKey(which);
    if (!g_canvas->drawn || g_canvas->area_w != area_w ||
        g_canvas->area_h != area_h || g_canvas->key != key) {
        g_canvas->key = key;
        g_canvas->area_w = area_w;
        g_canvas->area_h = area_h;
        if (which == CANVAS_AREAS) {
            port_TrainingAreasBox(&x, &y, &w, &h);
        } else if (which == CANVAS_STATUS) {
            x = (GAME_W - STATUS_W) / 2;
            y = STATUS_Y;
            w = STATUS_W;
            h = STATUS_H;
        } else {
            x = which == 0 ? COLUMN_X_1 : COLUMN_X_2;
            y = COLUMN_Y;
            w = COLUMN_W;
            h = 4 + LINE_H * (LINES + 1);
        }
        g_canvas->box.x = x * area_w / GAME_W;
        g_canvas->box.y = y * area_h / GAME_H;
        g_canvas->box.w = (x + w) * area_w / GAME_W - g_canvas->box.x;
        g_canvas->box.h = (y + h) * area_h / GAME_H - g_canvas->box.y;
        if (which == CANVAS_AREAS) {
            /* a size of a few, not a new one each frame: the card's
             * texture for it is made again where its size changes */
            g_canvas->box.w = (g_canvas->box.w + AREAS_SIZE_STEP - 1) /
                              AREAS_SIZE_STEP * AREAS_SIZE_STEP;
            g_canvas->box.h = (g_canvas->box.h + AREAS_SIZE_STEP - 1) /
                              AREAS_SIZE_STEP * AREAS_SIZE_STEP;
        }
        need = (u32)(g_canvas->box.w * g_canvas->box.h);
        if (need > g_canvas->room) {
            free(g_canvas->pixels);
            free(g_canvas->base);
            g_canvas->has_base = FALSE;
            g_canvas->pixels = malloc((size_t)need * sizeof(u32));
            g_canvas->base = which < CANVAS_STATUS
                                 ? malloc((size_t)need * sizeof(u32))
                                 : NULL;
            g_canvas->room = g_canvas->pixels != NULL ? need : 0;
        }
        if (g_canvas->pixels == NULL || need == 0) {
            g_canvas->drawn = FALSE;
            return FALSE;
        }
        if (which < CANVAS_STATUS) {
            port_TrainingColumnDraw(which, need, area_w, area_h);
        } else {
            memset(g_canvas->pixels, 0, (size_t)need * sizeof(u32));
            if (which == CANVAS_AREAS) {
                port_TrainingAreas();
            } else {
                port_TrainingStatus();
            }
        }
        g_canvas->drawn = TRUE;
    }
    *pixels = g_canvas->pixels;
    *box = g_canvas->box;
    g_training_pixels_w = g_canvas->box.w;
    g_training_pixels_h = g_canvas->box.h;
    if (area_w != shown_w || area_h != shown_h) {
        /* drawn smaller: where it is shown in the look area */
        box->x = g_canvas->box.x * shown_w / area_w;
        box->y = g_canvas->box.y * shown_h / area_h;
        box->w =
            (g_canvas->box.x + g_canvas->box.w) * shown_w / area_w - box->x;
        box->h =
            (g_canvas->box.y + g_canvas->box.h) * shown_h / area_h - box->y;
    }
    if (which != CANVAS_AREAS) {
        /* anchored to the hud frame's edges, not floating in the 4:3 */
        port_TrainingPlace(which, box);
    }
    return TRUE;
}
