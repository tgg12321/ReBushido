/* The interface's drawing in the one look (ui_draw.h, ui_style.h;
 * docs/UI.md, "The visual language"). Shapes are drawn from their
 * distance to each pixel's middle, so their edges are smooth at any size
 * and every size is whole pixels of the window's own; letters are font.c's
 * at the ramp's size. */
#include <stdio.h>

#include "common.h"
#include "ui_draw.h"
#include "ui_style.h"
#include "menu.h"

#define BYTE_MAX 255
#define ALPHA_SHIFT 24
#define RED_SHIFT 16
#define GREEN_SHIFT 8
#define RGB_MASK 0xFFFFFFU
/* a coverage of a whole pixel */
#define COVER_ALL 256
#define COVER_SHIFT 8

/* The ramp: each style's face and size in reference pixels. */
static const struct {
    s32 face;
    s32 size;
} g_port_ui_ramp[PORT_UI_TYPES] = {
    {PORT_FACE_TITLE, 64}, {PORT_FACE_TITLE, 46}, {PORT_FACE_BOLD, 36},
    {PORT_FACE_BOLD, 30},  {PORT_FACE_TEXT, 30},  {PORT_FACE_TEXT, 26},
    {PORT_FACE_BOLD, 26}};

/* A button's measures, in parts of its height. */
#define GLYPH_STROKE 0.10f    /* a shape's line */
#define GLYPH_SHAPE 0.22f     /* a shape's reach from the middle */
#define GLYPH_LETTER 0.66f    /* the letters on a disc or a pill */
#define GLYPH_PILL_SIDE 0.38f /* a pill's room either side of its name */
#define GLYPH_KEY_ROUND 0.18f /* a keycap's corners */
#define GLYPH_RIM 0.06f       /* a disc's or a cap's rim */
/* The prompts' bar: a button's height, the gap after it and between two
 * prompts, in reference pixels. */
#define PROMPT_GLYPH 38
#define PROMPT_GAP 10
#define PROMPT_BETWEEN 28

/* ---- pixels ---- */

s32 port_UiCanvasPx(const PortUiCanvas *canvas, s32 ref) {
    return port_UiPx(canvas->ui, canvas->frame, ref);
}

void port_UiClear(PortUiCanvas *canvas) {
    s32 i;

    for (i = 0; i < canvas->w * canvas->h; i++) {
        canvas->pixels[i] = 0;
    }
}

/* `color` over a pixel, `cover` of it (COVER_ALL: the whole), its alpha
 * straight. */
static void port_UiBlend(u32 *pixel, u32 color, s32 cover) {
    u32 alpha = ((color >> ALPHA_SHIFT) * (u32)cover) >> COVER_SHIFT;
    u32 under = *pixel;
    u32 under_alpha = under >> ALPHA_SHIFT;
    u32 out_alpha;
    u32 out = 0;
    s32 shift;

    if (alpha == 0) {
        return;
    }
    if (under_alpha == 0 || alpha >= BYTE_MAX) {
        *pixel = (alpha << ALPHA_SHIFT) | (color & RGB_MASK);
        return;
    }
    under_alpha = under_alpha * (BYTE_MAX - alpha) / BYTE_MAX;
    out_alpha = alpha + under_alpha;
    for (shift = 0; shift <= RED_SHIFT; shift += GREEN_SHIFT) {
        u32 top = (color >> shift) & BYTE_MAX;
        u32 low = (under >> shift) & BYTE_MAX;

        out |= ((top * alpha + low * under_alpha) / out_alpha) << shift;
    }
    *pixel = (out_alpha << ALPHA_SHIFT) | out;
}

/* A rectangle of a colour over the pixels (ui_draw.h). */
void port_UiFill(PortUiCanvas *canvas, s32 x, s32 y, s32 w, s32 h, u32 color) {
    s32 x1 = x + w < canvas->w ? x + w : canvas->w;
    s32 y1 = y + h < canvas->h ? y + h : canvas->h;
    s32 i;
    s32 j;

    x = x > 0 ? x : 0;
    y = y > 0 ? y : 0;
    for (j = y; j < y1; j++) {
        for (i = x; i < x1; i++) {
            port_UiBlend(&canvas->pixels[j * canvas->w + i], color, COVER_ALL);
        }
    }
}

/* ---- the arithmetic of shapes, with no C library's (include/math.h is
 * the game's) ---- */

/* The square root's first guess, from the number's bits (its exponent
 * halved), and the steps that make it exact to a float. */
#define ROOT_GUESS 0x1FBD1DF5U
#define ROOT_STEPS 3

static float port_UiAbs(float value) { return value < 0.0f ? -value : value; }

/* The square root by Newton's steps from a guess within a few parts of
 * a hundred, whatever its size. */
static float port_UiRoot(float value) {
    union {
        float number;
        u32 bits;
    } guess_of;

    float guess;
    s32 i;

    if (value <= 0.0f) {
        return 0.0f;
    }
    guess_of.number = value;
    guess_of.bits = ROOT_GUESS + (guess_of.bits >> 1);
    guess = guess_of.number;
    for (i = 0; i < ROOT_STEPS; i++) {
        guess = 0.5f * (guess + value / guess);
    }
    return guess;
}

static float port_UiLength(float x, float y) {
    return port_UiRoot(x * x + y * y);
}

/* Down and up to a whole number. */
static s32 port_UiFloor(float value) {
    s32 whole = (s32)value;

    return (float)whole > value ? whole - 1 : whole;
}

static s32 port_UiCeil(float value) {
    s32 whole = (s32)value;

    return (float)whole < value ? whole + 1 : whole;
}

/* ---- shapes by their distance ---- */

/* How much of a pixel a shape whose edge is `distance` away covers: all
 * of it a half pixel inside, none a half outside. */
static s32 port_UiCover(float distance) {
    float cover = 0.5f - distance;

    if (cover <= 0.0f) {
        return 0;
    }
    return cover >= 1.0f ? COVER_ALL : (s32)(cover * COVER_ALL);
}

/* The distance to a box of half sizes half_w, half_h about (cx, cy),
 * its corners rounded by `round`; less than 0 inside. */
static float port_UiBoxDistance(float x, float y, float cx, float cy,
                                float half_w, float half_h, float round) {
    float qx = port_UiAbs(x - cx) - half_w + round;
    float qy = port_UiAbs(y - cy) - half_h + round;
    float ox = qx > 0.0f ? qx : 0.0f;
    float oy = qy > 0.0f ? qy : 0.0f;
    float inside = qx > qy ? qx : qy;

    return port_UiLength(ox, oy) + (inside < 0.0f ? inside : 0.0f) - round;
}

/* The distance to the segment from (ax, ay) to (bx, by). */
static float port_UiSegmentDistance(
    float x, float y, float ax, float ay, float bx, float by) {
    float px = x - ax;
    float py = y - ay;
    float dx = bx - ax;
    float dy = by - ay;
    float along = (px * dx + py * dy) / (dx * dx + dy * dy);

    along = along < 0.0f ? 0.0f : (along > 1.0f ? 1.0f : along);
    px -= dx * along;
    py -= dy * along;
    return port_UiLength(px, py);
}

/* The distance to the outline of an upright triangle of three equal
 * sides about (cx, cy), `reach` from its middle to a corner. */
static float port_UiTriangleDistance(
    float x, float y, float cx, float cy, float reach) {
    /* its corners: the top, the bottom right, the bottom left */
    float top_y = cy - reach;
    float low_y = cy + reach * 0.5f;
    float side = reach * 0.8660254f;
    float to_top = port_UiSegmentDistance(x, y, cx, top_y, cx + side, low_y);
    float to_low =
        port_UiSegmentDistance(x, y, cx + side, low_y, cx - side, low_y);
    float to_left = port_UiSegmentDistance(x, y, cx - side, low_y, cx, top_y);
    float least = to_top < to_low ? to_top : to_low;

    return least < to_left ? least : to_left;
}

/* The kinds of shape port_UiShape draws, by its measures `major`,
 * `minor`, `corner` and `line`. */
enum {
    SHAPE_DISC,     /* a filled disc of radius major */
    SHAPE_RING,     /* a ring of radius major, minor wide */
    SHAPE_BOX,      /* a filled box, half major by minor, its corners round */
    SHAPE_BOX_LINE, /* ... its outline, line wide */
    SHAPE_CROSS,    /* an X reaching major, minor wide */
    SHAPE_TRIANGLE  /* a triangle's outline reaching major, minor wide */
};

/* A shape about (cx, cy) in canvas pixels, of `color`. */
static void port_UiShape(
    PortUiCanvas *canvas, s32 kind, float cx, float cy, float major,
    float minor, float corner, float line, u32 color) {
    float reach = (major > minor ? major : minor) + line + 2.0f;
    s32 x0 = port_UiFloor(cx - reach);
    s32 y0 = port_UiFloor(cy - reach);
    s32 x1 = port_UiCeil(cx + reach);
    s32 y1 = port_UiCeil(cy + reach);
    s32 i;
    s32 j;

    x0 = x0 > 0 ? x0 : 0;
    y0 = y0 > 0 ? y0 : 0;
    x1 = x1 < canvas->w ? x1 : canvas->w;
    y1 = y1 < canvas->h ? y1 : canvas->h;
    for (j = y0; j < y1; j++) {
        for (i = x0; i < x1; i++) {
            float x = (float)i + 0.5f;
            float y = (float)j + 0.5f;
            float distance;
            s32 cover;

            switch (kind) {
            case SHAPE_DISC:
                distance = port_UiLength(x - cx, y - cy) - major;
                break;
            case SHAPE_RING:
                distance = port_UiAbs(port_UiLength(x - cx, y - cy) - major) -
                           minor * 0.5f;
                break;
            case SHAPE_BOX:
                distance =
                    port_UiBoxDistance(x, y, cx, cy, major, minor, corner);
                break;
            case SHAPE_BOX_LINE:
                distance = port_UiAbs(port_UiBoxDistance(
                               x, y, cx, cy, major, minor, corner)) -
                           line * 0.5f;
                break;
            case SHAPE_CROSS: {
                float one = port_UiSegmentDistance(
                    x, y, cx - major, cy - major, cx + major, cy + major);
                float two = port_UiSegmentDistance(
                    x, y, cx - major, cy + major, cx + major, cy - major);

                distance = (one < two ? one : two) - minor * 0.5f;
                break;
            }
            default:
                distance =
                    port_UiTriangleDistance(x, y, cx, cy, major) - minor * 0.5f;
                break;
            }
            cover = port_UiCover(distance);
            if (cover > 0) {
                port_UiBlend(&canvas->pixels[j * canvas->w + i], color, cover);
            }
        }
    }
}

/* ---- letters ---- */

/* A style of the ramp at the canvas's scale. */
static void port_UiStyle(
    const PortUiCanvas *canvas, s32 type, u32 color, PortTextStyle *style) {
    s32 size;

    if (type < 0 || type >= PORT_UI_TYPES) {
        type = PORT_UI_TYPE_TEXT;
    }
    size = port_UiCanvasPx(canvas, g_port_ui_ramp[type].size);
    if (size < PORT_UI_TYPE_LEAST_PX) {
        size = PORT_UI_TYPE_LEAST_PX;
    }
    style->face = g_port_ui_ramp[type].face;
    style->size = size;
    style->color = color;
    style->outline = 0;
    style->outline_px = 0;
    style->shadow = PORT_UI_TEXT_SHADOW;
    style->shadow_px =
        size / PORT_UI_SHADOW_PART > 1 ? size / PORT_UI_SHADOW_PART : 1;
    if (type == PORT_UI_TYPE_HUD) {
        /* over the scene with no box: an edge to read by */
        style->outline = PORT_UI_HUD_EDGE;
        style->outline_px =
            size / PORT_UI_EDGE_PART > 1 ? size / PORT_UI_EDGE_PART : 1;
    }
}

s32 port_UiText(PortUiCanvas *canvas, s32 x, s32 baseline, const char *text,
                s32 type, u32 color) {
    PortTextStyle style;

    port_UiStyle(canvas, type, color, &style);
    port_TextDraw(
        canvas->pixels, canvas->w, canvas->h, x, baseline, text, &style);
    return port_TextMeasure(text, &style);
}

s32 port_UiTextWidth(const PortUiCanvas *canvas, const char *text, s32 type) {
    PortTextStyle style;

    port_UiStyle(canvas, type, PORT_UI_WHITE, &style);
    return port_TextMeasure(text, &style);
}

s32 port_UiTextAscent(const PortUiCanvas *canvas, s32 type) {
    PortTextStyle style;

    port_UiStyle(canvas, type, PORT_UI_WHITE, &style);
    return port_TextAscent(&style);
}

/* Letters at `size` pixels tall in a face, their middle on (cx, cy). */
static void port_UiCenteredText(
    PortUiCanvas *canvas, float cx, float cy, s32 size, s32 face,
    const char *text, u32 color) {
    PortTextStyle style;
    s32 width;

    style.face = face;
    style.size =
        size > PORT_UI_TYPE_LEAST_PX / 2 ? size : PORT_UI_TYPE_LEAST_PX / 2;
    style.color = color;
    style.outline = 0;
    style.outline_px = 0;
    style.shadow = 0;
    style.shadow_px = 0;
    width = port_TextMeasure(text, &style);
    port_TextDraw(
        canvas->pixels, canvas->w, canvas->h,
        (s32)(cx - (float)width * 0.5f + 0.5f),
        (s32)(cy + (float)port_TextAscent(&style) * 0.5f + 0.5f), text, &style);
}

/* ---- the panel, the rule, the focus ---- */

void port_UiPanel(PortUiCanvas *canvas, const PortRect *box, s32 kind) {
    s32 inset = port_UiCanvasPx(canvas, PORT_UI_PANEL_HAIRLINE_IN);
    s32 line = port_UiCanvasPx(canvas, 1);
    s32 tick = port_UiCanvasPx(
        canvas, kind == PORT_UI_PANEL_TOAST ? PORT_UI_PANEL_TICK_TOAST
                                            : PORT_UI_PANEL_TICK);
    s32 tick_w = port_UiCanvasPx(canvas, PORT_UI_PANEL_TICK_WIDTH);
    s32 left = box->x + inset;
    s32 top = box->y + inset;
    s32 right = box->x + box->w - inset;
    s32 bottom = box->y + box->h - inset;

    if (kind != PORT_UI_PANEL_STRIP) {
        /* the soft shadow, down and right, outside the box alone */
        s32 shift_x = port_UiCanvasPx(canvas, PORT_UI_PANEL_SHADOW_X);
        s32 shift_y = port_UiCanvasPx(canvas, PORT_UI_PANEL_SHADOW_Y);
        s32 blur = port_UiCanvasPx(canvas, PORT_UI_PANEL_SHADOW_BLUR);
        float cx = (float)box->x + (float)box->w * 0.5f + (float)shift_x;
        float cy = (float)box->y + (float)box->h * 0.5f + (float)shift_y;
        s32 i;
        s32 j;

        for (j = box->y; j < box->y + box->h + shift_y + blur; j++) {
            for (i = box->x; i < box->x + box->w + shift_x + blur; i++) {
                float distance;
                float strength;

                if (i < 0 || j < 0 || i >= canvas->w || j >= canvas->h ||
                    (i < box->x + box->w && j < box->y + box->h)) {
                    continue;
                }
                distance = port_UiBoxDistance(
                    (float)i + 0.5f, (float)j + 0.5f, cx, cy,
                    (float)box->w * 0.5f, (float)box->h * 0.5f, 0.0f);
                strength = 0.5f - distance / (float)blur;
                if (strength > 0.0f) {
                    port_UiBlend(
                        &canvas->pixels[j * canvas->w + i], PORT_UI_SHADOW,
                        strength >= 1.0f ? COVER_ALL
                                         : (s32)(strength * COVER_ALL));
                }
            }
        }
    }
    port_UiFill(canvas, box->x, box->y, box->w, box->h,
                kind == PORT_UI_PANEL_STRIP        ? PORT_UI_STRIP
                : kind == PORT_UI_PANEL_LIGHT_PAGE ? PORT_UI_PANEL_LIGHT
                                                   : PORT_UI_PANEL);
    /* the gold hairline */
    port_UiFill(canvas, left, top, right - left, line, PORT_UI_GOLD_LINE);
    port_UiFill(
        canvas, left, bottom - line, right - left, line, PORT_UI_GOLD_LINE);
    port_UiFill(canvas, left, top + line, line, bottom - top - 2 * line,
                PORT_UI_GOLD_LINE);
    port_UiFill(canvas, right - line, top + line, line, bottom - top - 2 * line,
                PORT_UI_GOLD_LINE);
    /* the corners' ticks, as the game's pause panel has studs */
    port_UiFill(canvas, left, top, tick, tick_w, PORT_UI_GOLD);
    port_UiFill(
        canvas, left, top + tick_w, tick_w, tick - tick_w, PORT_UI_GOLD);
    port_UiFill(canvas, right - tick, top, tick, tick_w, PORT_UI_GOLD);
    port_UiFill(canvas, right - tick_w, top + tick_w, tick_w, tick - tick_w,
                PORT_UI_GOLD);
    port_UiFill(canvas, left, bottom - tick_w, tick, tick_w, PORT_UI_GOLD);
    port_UiFill(
        canvas, left, bottom - tick, tick_w, tick - tick_w, PORT_UI_GOLD);
    port_UiFill(
        canvas, right - tick, bottom - tick_w, tick, tick_w, PORT_UI_GOLD);
    port_UiFill(canvas, right - tick_w, bottom - tick, tick_w, tick - tick_w,
                PORT_UI_GOLD);
}

void port_UiRule(PortUiCanvas *canvas, s32 x0, s32 x1, s32 y) {
    port_UiFill(
        canvas, x0, y, x1 - x0, port_UiCanvasPx(canvas, 1), PORT_UI_GOLD_LINE);
}

void port_UiFocus(PortUiCanvas *canvas, const PortRect *box) {
    port_UiFill(canvas, box->x, box->y, box->w, box->h, PORT_UI_FOCUS_BAND);
    port_UiFill(
        canvas, box->x, box->y, port_UiCanvasPx(canvas, PORT_UI_FOCUS_BAR),
        box->h, PORT_UI_GOLD);
}

/* ---- the buttons ---- */

/* A key's own name a bar of prompts shows for the one being drawn
 * (PortUiPrompt's `key`), or NULL. */
static const char *g_port_ui_key;

/* The letters a glyph shows: its own, or for a key the binding's name. */
static const char *port_UiGlyphLabel(const PortUiGlyph *glyph) {
    if (glyph->shape == PORT_UI_SHAPE_KEYCAP && g_port_ui_key != NULL) {
        return g_port_ui_key;
    }
    if (glyph->shape == PORT_UI_SHAPE_KEYCAP) {
        const char *name = port_UiKeyFor(glyph->button);

        return name != NULL && name[0] != 0 ? name : "?";
    }
    return glyph->label;
}

static s32 port_UiGlyphLetters(s32 size) {
    return (s32)((float)size * GLYPH_LETTER + 0.5f);
}

/* A button's width at a size (ui_draw.h). */
s32 port_UiGlyphWidth(
    const PortUiCanvas *canvas, s32 size, s32 action, s32 set) {
    PortUiGlyph glyph;
    PortTextStyle style;
    s32 width;

    (void)canvas;
    port_UiGlyphOf(set, action, &glyph);
    if (glyph.shape != PORT_UI_SHAPE_PILL &&
        glyph.shape != PORT_UI_SHAPE_KEYCAP) {
        return size;
    }
    style.face = PORT_FACE_BOLD;
    style.size = port_UiGlyphLetters(size);
    style.color = PORT_UI_WHITE;
    style.outline = 0;
    style.outline_px = 0;
    style.shadow = 0;
    style.shadow_px = 0;
    width = port_TextMeasure(port_UiGlyphLabel(&glyph), &style) +
            (s32)((float)size * GLYPH_PILL_SIDE * 2.0f + 0.5f);
    return width > size ? width : size;
}

/* A face button's disc, its rim and its mark: a shape of PlayStation's
 * or letters, about (cx, cy) `size` across. */
static void port_UiFace(PortUiCanvas *canvas, float cx, float cy, s32 size,
                        s32 shape, const char *label, u32 color) {
    float half = (float)size * 0.5f;
    float stroke = (float)size * GLYPH_STROKE;
    float rim = (float)size * GLYPH_RIM;
    float reach = (float)size * GLYPH_SHAPE;

    stroke = stroke > 1.2f ? stroke : 1.2f;
    rim = rim > 1.0f ? rim : 1.0f;
    port_UiShape(
        canvas, SHAPE_DISC, cx, cy, half, 0.0f, 0.0f, 0.0f, PORT_UI_BADGE);
    port_UiShape(canvas, SHAPE_RING, cx, cy, half - rim * 0.5f, rim, 0.0f, 0.0f,
                 PORT_UI_BADGE_EDGE);
    switch (shape) {
    case PORT_UI_SHAPE_CROSS:
        port_UiShape(canvas, SHAPE_CROSS, cx, cy, reach * 0.85f, stroke, 0.0f,
                     0.0f, color);
        break;
    case PORT_UI_SHAPE_CIRCLE:
        port_UiShape(
            canvas, SHAPE_RING, cx, cy, reach, stroke, 0.0f, 0.0f, color);
        break;
    case PORT_UI_SHAPE_SQUARE:
        port_UiShape(canvas, SHAPE_BOX_LINE, cx, cy, reach * 0.85f,
                     reach * 0.85f, 0.0f, stroke, color);
        break;
    case PORT_UI_SHAPE_TRIANGLE:
        port_UiShape(canvas, SHAPE_TRIANGLE, cx, cy + reach * 0.15f,
                     reach * 1.1f, stroke, 0.0f, 0.0f, color);
        break;
    default:
        port_UiCenteredText(canvas, cx, cy, port_UiGlyphLetters(size),
                            PORT_FACE_BOLD, label, color);
        break;
    }
}

/* The face buttons of each set by place: bottom, right, left, top. */
static const struct {
    s32 shape;
    const char *label;
    u32 color;
} g_port_ui_faces[3][PORT_UI_FACES] = {
    {{PORT_UI_SHAPE_CROSS, "", PORT_UI_PS_CROSS},
     {PORT_UI_SHAPE_CIRCLE, "", PORT_UI_PS_CIRCLE},
     {PORT_UI_SHAPE_SQUARE, "", PORT_UI_PS_SQUARE},
     {PORT_UI_SHAPE_TRIANGLE, "", PORT_UI_PS_TRIANGLE}},
    {{PORT_UI_SHAPE_LETTER, "A", PORT_UI_XBOX_A},
     {PORT_UI_SHAPE_LETTER, "B", PORT_UI_XBOX_B},
     {PORT_UI_SHAPE_LETTER, "X", PORT_UI_XBOX_X},
     {PORT_UI_SHAPE_LETTER, "Y", PORT_UI_XBOX_Y}},
    {{PORT_UI_SHAPE_LETTER, "B", PORT_UI_NINTENDO},
     {PORT_UI_SHAPE_LETTER, "A", PORT_UI_NINTENDO},
     {PORT_UI_SHAPE_LETTER, "Y", PORT_UI_NINTENDO},
     {PORT_UI_SHAPE_LETTER, "X", PORT_UI_NINTENDO}},
};

void port_UiFaceButton(
    PortUiCanvas *canvas, s32 cx, s32 cy, s32 size, s32 set, s32 place) {
    s32 look = set == PORT_UI_PROMPTS_XBOX       ? 1
               : set == PORT_UI_PROMPTS_NINTENDO ? 2
                                                 : 0;

    place = place >= 0 && place < PORT_UI_FACES ? place : 0;
    port_UiFace(
        canvas, (float)cx, (float)cy, size, g_port_ui_faces[look][place].shape,
        g_port_ui_faces[look][place].label, g_port_ui_faces[look][place].color);
}

/* A button of a set, its disc or cap and its mark (ui_draw.h). */
s32 port_UiGlyph(
    PortUiCanvas *canvas, s32 x, s32 y, s32 size, s32 action, s32 set) {
    PortUiGlyph glyph;
    s32 width = port_UiGlyphWidth(canvas, size, action, set);
    float half = (float)size * 0.5f;
    float cx = (float)x + (float)width * 0.5f;
    float cy = (float)y;
    float rim = (float)size * GLYPH_RIM;

    rim = rim > 1.0f ? rim : 1.0f;
    port_UiGlyphOf(set, action, &glyph);
    switch (glyph.shape) {
    case PORT_UI_SHAPE_PILL:
    case PORT_UI_SHAPE_KEYCAP: {
        float round = glyph.shape == PORT_UI_SHAPE_PILL
                          ? half
                          : (float)size * GLYPH_KEY_ROUND;
        float half_w = (float)width * 0.5f;

        port_UiShape(
            canvas, SHAPE_BOX, cx, cy, half_w, half, round, 0.0f,
            glyph.shape == PORT_UI_SHAPE_PILL ? PORT_UI_BADGE : PORT_UI_INK);
        port_UiShape(canvas, SHAPE_BOX_LINE, cx, cy, half_w - rim * 0.5f,
                     half - rim * 0.5f, round, rim, PORT_UI_BADGE_EDGE);
        port_UiCenteredText(
            canvas, cx, cy, port_UiGlyphLetters(size), PORT_FACE_BOLD,
            port_UiGlyphLabel(&glyph),
            glyph.shape == PORT_UI_SHAPE_PILL ? PORT_UI_WHITE : glyph.color);
        break;
    }
    default:
        /* a face button: its disc, its rim, its mark */
        port_UiFace(
            canvas, cx, cy, size, glyph.shape, glyph.label, glyph.color);
        break;
    }
    return width;
}

/* A bar of prompts, right-aligned (ui_draw.h). */
s32 port_UiPrompts(PortUiCanvas *canvas, const PortRect *box,
                   const PortUiPrompt *prompts, s32 count, s32 set) {
    s32 size = port_UiCanvasPx(canvas, PROMPT_GLYPH);
    s32 gap = port_UiCanvasPx(canvas, PROMPT_GAP);
    s32 between = port_UiCanvasPx(canvas, PROMPT_BETWEEN);
    s32 middle = box->y + box->h / 2;
    s32 baseline = middle + port_UiTextAscent(canvas, PORT_UI_TYPE_SMALL) / 2;
    s32 total = 0;
    s32 x;
    s32 i;

    for (i = 0; i < count; i++) {
        g_port_ui_key = prompts[i].key;
        total += port_UiGlyphWidth(canvas, size, prompts[i].action, set) + gap;
        if (prompts[i].word[0] != 0) {
            total +=
                port_UiTextWidth(canvas, prompts[i].word, PORT_UI_TYPE_SMALL);
            total += i + 1 < count ? between : 0;
        }
    }
    x = box->x + box->w - total;
    for (i = 0; i < count; i++) {
        g_port_ui_key = prompts[i].key;
        x +=
            port_UiGlyph(canvas, x, middle, size, prompts[i].action, set) + gap;
        if (prompts[i].word[0] != 0) {
            x += port_UiText(canvas, x, baseline, prompts[i].word,
                             PORT_UI_TYPE_SMALL, PORT_UI_GRAY) +
                 between;
        }
    }
    g_port_ui_key = NULL;
    return total;
}

/* ---- the fight's marks ---- */

/* A pip (ui_draw.h): its ring a fifth of it wide, at least a pixel. */
void port_UiPip(
    PortUiCanvas *canvas, s32 cx, s32 cy, s32 size, u32 color, s32 is_filled) {
    float radius = (float)size * 0.5f;
    float ring = (float)size * 0.2f;

    ring = ring > 1.0f ? ring : 1.0f;
    if (is_filled) {
        port_UiShape(canvas, SHAPE_DISC, (float)cx, (float)cy, radius, 0.0f,
                     0.0f, 0.0f, color);
    } else {
        port_UiShape(canvas, SHAPE_RING, (float)cx, (float)cy,
                     radius - ring * 0.5f, ring, 0.0f, 0.0f, color);
    }
}

/* A target's chevron (ui_draw.h): two strokes meeting at its point, an
 * edge of ink under them to read over the scene. */
void port_UiChevron(PortUiCanvas *canvas, s32 cx, s32 cy, s32 size, u32 color) {
    float half = (float)size * 0.5f;
    float stroke = (float)size * 0.22f;
    float x = (float)cx;
    float y = (float)cy;
    s32 pass;

    stroke = stroke > 1.5f ? stroke : 1.5f;
    for (pass = 0; pass < 2; pass++) {
        float wide = pass == 0 ? stroke + 2.0f : stroke;
        u32 ink = pass == 0 ? PORT_UI_HUD_EDGE : color;
        s32 i;
        s32 j;
        s32 x0 = port_UiFloor(x - half - wide);
        s32 x1 = port_UiCeil(x + half + wide);
        s32 y0 = port_UiFloor(y - half - wide);
        s32 y1 = port_UiCeil(y + wide);

        x0 = x0 > 0 ? x0 : 0;
        y0 = y0 > 0 ? y0 : 0;
        x1 = x1 < canvas->w ? x1 : canvas->w;
        y1 = y1 < canvas->h ? y1 : canvas->h;
        for (j = y0; j < y1; j++) {
            for (i = x0; i < x1; i++) {
                float px = (float)i + 0.5f;
                float py = (float)j + 0.5f;
                float one =
                    port_UiSegmentDistance(px, py, x - half, y - half, x, y);
                float two =
                    port_UiSegmentDistance(px, py, x, y, x + half, y - half);
                s32 cover = port_UiCover((one < two ? one : two) - wide * 0.5f);

                if (cover > 0) {
                    port_UiBlend(
                        &canvas->pixels[j * canvas->w + i], ink, cover);
                }
            }
        }
    }
}

/* ---- a page's pieces ---- */

/* A pointer (ui_draw.h), as pointing right about its middle: its base
 * and its two slanted edges, the farthest of their distances its own. */
void port_UiPointer(
    PortUiCanvas *canvas, s32 cx, s32 cy, s32 size, u32 color, s32 is_left) {
    float half = (float)size * 0.5f;
    float deep = (float)size * 0.45f;
    /* the slanted edges' normal, (half, deep) made one long */
    float length = port_UiLength(half, deep);
    float nx = half / length;
    float ny = deep / length;
    s32 x0 = port_UiFloor((float)cx - deep) - 1;
    s32 x1 = port_UiCeil((float)cx + deep) + 1;
    s32 y0 = port_UiFloor((float)cy - half) - 1;
    s32 y1 = port_UiCeil((float)cy + half) + 1;
    s32 i;
    s32 j;

    x0 = x0 > 0 ? x0 : 0;
    y0 = y0 > 0 ? y0 : 0;
    x1 = x1 < canvas->w ? x1 : canvas->w;
    y1 = y1 < canvas->h ? y1 : canvas->h;
    for (j = y0; j < y1; j++) {
        for (i = x0; i < x1; i++) {
            float x = (float)i + 0.5f - (float)cx;
            float y = port_UiAbs((float)j + 0.5f - (float)cy);
            float base;
            float slant;
            s32 cover;

            x = is_left ? -x : x;
            base = -deep * 0.5f - x;
            slant = (x - deep * 0.5f) * nx + y * ny;
            cover = port_UiCover(base > slant ? base : slant);
            if (cover > 0) {
                port_UiBlend(&canvas->pixels[j * canvas->w + i], color, cover);
            }
        }
    }
}

/* A page's fade (ui_draw.h): each pixel's alpha `shown` of `of`. */
void port_UiFade(PortUiCanvas *canvas, s32 shown, s32 of) {
    s32 count = canvas->w * canvas->h;
    s32 i;

    if (shown >= of || of <= 0) {
        return;
    }
    shown = shown > 0 ? shown : 0;
    for (i = 0; i < count; i++) {
        u32 alpha = (canvas->pixels[i] >> ALPHA_SHIFT) * (u32)shown / (u32)of;

        canvas->pixels[i] =
            (canvas->pixels[i] & RGB_MASK) | (alpha << ALPHA_SHIFT);
    }
}

/* What marks a cut text, and the most of one that is measured. */
#define FIT_MORE "..."
#define FIT_MORE_BYTES 4
#define FIT_BYTES 320

/* A text cut to its room (ui_draw.h): shortened a letter at a time, its
 * spaces at the cut let go, until it and the mark fit. */
s32 port_UiFit(const PortUiCanvas *canvas, char *text, s32 type, s32 room) {
    char tried[FIT_BYTES];
    s32 more = port_UiTextWidth(canvas, FIT_MORE, type);
    s32 keep;
    s32 i;

    if (port_UiTextWidth(canvas, text, type) <= room) {
        return port_UiTextWidth(canvas, text, type);
    }
    for (keep = 0; text[keep] != 0 && keep < FIT_BYTES - FIT_MORE_BYTES;
         keep++) {
    }
    /* (the mark and its end in no more room than the text had) */
    keep = keep > FIT_MORE_BYTES - 2 ? keep - (FIT_MORE_BYTES - 2) : 0;
    /* the longest start that fits with the mark after it */
    while (keep > 0) {
        keep--;
        while (keep > 0 && text[keep - 1] == ' ') {
            keep--;
        }
        for (i = 0; i < keep; i++) {
            tried[i] = text[i];
        }
        tried[keep] = 0;
        if (port_UiTextWidth(canvas, tried, type) + more <= room) {
            break;
        }
    }
    for (i = 0; i < FIT_MORE_BYTES; i++) {
        text[keep + i] = FIT_MORE[i];
    }
    return port_UiTextWidth(canvas, text, type);
}

/* A row's measures, in reference pixels: the room inside its band either
 * side, a value's pointers and their gap, the least between the name and
 * the value; the most of the row a name keeps (per cent), and the most
 * of either that is measured. */
#define ROW_IN 20
#define ROW_POINTER 16
#define ROW_POINTER_GAP 12
#define ROW_GAP 28
#define ROW_LABEL_KEEPS 45
#define ROW_WHOLE 100
/* a pointer's middle over the baseline, per cent of the letters' height */
#define ROW_POINTER_UP 40
#define ROW_BYTES 160

/* A row (ui_draw.h): the value fitted first to what the name leaves it,
 * then the name to what the value leaves. */
void port_UiRow(
    PortUiCanvas *canvas, const PortRect *box, const char *label,
    const char *value, s32 is_cursor, u32 label_color, u32 value_color) {
    char name[ROW_BYTES];
    char shown[ROW_BYTES];
    s32 in = port_UiCanvasPx(canvas, ROW_IN);
    s32 pointer = port_UiCanvasPx(canvas, ROW_POINTER);
    s32 pointer_gap = port_UiCanvasPx(canvas, ROW_POINTER_GAP);
    s32 gap = port_UiCanvasPx(canvas, ROW_GAP);
    s32 room = box->w - 2 * in;
    s32 ascent = port_UiTextAscent(canvas, PORT_UI_TYPE_BODY);
    s32 baseline = box->y + (box->h + ascent) / 2;
    s32 middle = baseline - ascent * ROW_POINTER_UP / ROW_WHOLE;
    s32 right = box->x + box->w - in;
    s32 arrows = is_cursor && value[0] != 0 ? 2 * (pointer + pointer_gap) : 0;
    s32 keeps = room * ROW_LABEL_KEEPS / ROW_WHOLE;
    s32 label_w;
    s32 value_w = 0;

    snprintf(name, sizeof(name), "%s", label);
    snprintf(shown, sizeof(shown), "%s", value);
    if (is_cursor) {
        port_UiFocus(canvas, box);
    }
    label_w = port_UiTextWidth(canvas, name, PORT_UI_TYPE_BODY);
    if (shown[0] != 0) {
        s32 end = right - (arrows != 0 ? pointer + pointer_gap : 0);

        value_w = port_UiFit(
            canvas, shown, PORT_UI_TYPE_TEXT,
            room - gap - arrows - (label_w < keeps ? label_w : keeps));
        port_UiText(canvas, end - value_w, baseline, shown, PORT_UI_TYPE_TEXT,
                    value_color);
        if (arrows != 0) {
            port_UiPointer(canvas, end - value_w - pointer_gap - pointer / 2,
                           middle, pointer, label_color, TRUE);
            port_UiPointer(canvas, right - pointer / 2, middle, pointer,
                           label_color, FALSE);
        }
        value_w += arrows + gap;
    }
    port_UiFit(canvas, name, PORT_UI_TYPE_BODY, room - value_w);
    port_UiText(
        canvas, box->x + in, baseline, name, PORT_UI_TYPE_BODY, label_color);
}
