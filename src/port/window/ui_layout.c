/* The window's interface laid out in frames (ui_layout.h; docs/UI.md, "The
 * layout system"). Whole-number arithmetic, with no SDL in it:
 * tests/port/ui_layout.c holds it to the sizes the design works out by
 * hand. */
#include "common.h"
#include "ui_layout.h"
#include "ui_style.h"
#include "psxsdk/libetc.h"
#include "bb2.h"

/* 16.16 fixed point: a half, for rounding, and the shift. */
#define UI_HALF 32768
#define UI_SHIFT 16
#define PER_CENT 100
/* The HUD's frame is held to 16:9 on a picture more than 1% wider. */
#define HUD_ASPECT_W 16
#define HUD_ASPECT_H 9
#define HUD_WIDER_PER_CENT 101
/* An anchor's column and row, three of each. */
#define ANCHOR_SIDE 3
#define ANCHOR_MIDDLE 1
#define ANCHOR_FAR 2

static const char * const g_port_ui_frame_names[PORT_UI_FRAMES] = {
    "window", "picture", "console", "safe", "hud", "page"};

static const char * const g_port_ui_anchor_names[PORT_UI_ANCHORS] = {
    "top_left", "top",         "top_right", "left",        "center",
    "right",    "bottom_left", "bottom",    "bottom_right"};

/* A frame's scale: by its height against the reference's, unless it is
 * narrower than 4:3, then by its width; times ui_scale. */
static s32 port_UiScaleFor(s32 w, s32 h, s32 ui_scale) {
    u32 by_h;
    u32 by_w;

    if (w <= 0 || h <= 0) {
        return 0;
    }
    by_h = ((u32)h * PORT_UI_ONE + PORT_UI_REF_H / 2) / PORT_UI_REF_H;
    by_w =
        ((u32)w * PORT_UI_ONE + PORT_UI_REF_W_LEAST / 2) / PORT_UI_REF_W_LEAST;
    return (s32)(((by_h < by_w ? by_h : by_w) * (u32)ui_scale + PER_CENT / 2) /
                 PER_CENT);
}

/* `ref` at `scale`, rounded to a whole pixel. */
static s32 port_UiRound(s32 scale, s32 ref) {
    return (s32)(((s64)ref * scale + UI_HALF) >> UI_SHIFT);
}

static void port_UiSetRect(PortRect *out, s32 x, s32 y, s32 w, s32 h) {
    out->x = x;
    out->y = y;
    out->w = w > 0 ? w : 0;
    out->h = h > 0 ? h : 0;
}

/* The largest 4:3 box of the picture, in its middle: where the port has
 * laid its words over the game's own pages (port_GetLookArea). */
static void port_UiConsole(const PortRect *picture, PortRect *out) {
    s32 w = picture->h * 4 / 3;
    s32 h = picture->h;

    if (w > picture->w) {
        w = picture->w;
        h = picture->w * 3 / 4;
    }
    port_UiSetRect(out, picture->x + (picture->w - w) / 2,
                   picture->y + (picture->h - h) / 2, w, h);
}

/* The six frames and two scales of a window and its picture
 * (ui_layout.h). */
void port_UiFrameMake(s32 window_w, s32 window_h, const PortRect *picture,
                      const PortUiAsked *asked, PortUiFrame *out) {
    const PortRect *pic = &out->frame[PORT_UI_PICTURE];
    s32 margin;
    s32 page_margin;
    s32 margin_x;
    s32 margin_y;

    port_UiSetRect(&out->frame[PORT_UI_WINDOW], 0, 0, window_w, window_h);
    out->frame[PORT_UI_PICTURE] = *picture;
    port_UiConsole(picture, &out->frame[PORT_UI_CONSOLE]);
    out->hud_scale = port_UiScaleFor(picture->w, picture->h, asked->ui_scale);
    out->page_scale = port_UiScaleFor(window_w, window_h, asked->ui_scale);
    margin = port_UiRound(out->hud_scale, PORT_UI_MARGIN);
    margin_x = margin + (pic->w * asked->safe_area + PER_CENT / 2) / PER_CENT;
    margin_y = margin + (pic->h * asked->safe_area + PER_CENT / 2) / PER_CENT;
    port_UiSetRect(
        &out->frame[PORT_UI_SAFE], pic->x + margin_x, pic->y + margin_y,
        pic->w - 2 * margin_x, pic->h - 2 * margin_y);
    if (asked->hud_width == PORT_UI_HUD_16_9 &&
        pic->w * HUD_ASPECT_H * PER_CENT >
            pic->h * HUD_ASPECT_W * HUD_WIDER_PER_CENT) {
        /* a picture wider than 16:9: the HUD in its middle 16:9, where
         * the eyes are, inside the margin (a TV's crop is at the screen's
         * edges, not there) */
        s32 w = (pic->h * HUD_ASPECT_W + HUD_ASPECT_H / 2) / HUD_ASPECT_H;

        port_UiSetRect(
            &out->frame[PORT_UI_HUD], pic->x + (pic->w - w) / 2 + margin,
            pic->y + margin_y, w - 2 * margin, pic->h - 2 * margin_y);
    } else {
        out->frame[PORT_UI_HUD] = out->frame[PORT_UI_SAFE];
    }
    page_margin = port_UiRound(out->page_scale, PORT_UI_MARGIN);
    port_UiSetRect(&out->frame[PORT_UI_PAGE], page_margin, page_margin,
                   window_w - 2 * page_margin, window_h - 2 * page_margin);
}

s32 port_UiScaleOf(const PortUiFrame *ui, s32 frame) {
    return frame == PORT_UI_WINDOW || frame == PORT_UI_PAGE
               ? ui->page_scale
               : ui->hud_scale;
}

s32 port_UiPx(const PortUiFrame *ui, s32 frame, s32 ref) {
    s32 px = port_UiRound(port_UiScaleOf(ui, frame), ref);

    return ref > 0 && px < 1 ? 1 : px;
}

/* A box at an anchor of a frame, in window pixels (ui_layout.h). */
void port_UiPlace(const PortUiFrame *ui, s32 frame, s32 anchor, s32 dx, s32 dy,
                  s32 w, s32 h, PortRect *out) {
    const PortRect *place = &ui->frame[frame];
    s32 scale = port_UiScaleOf(ui, frame);
    s32 column = anchor % ANCHOR_SIDE;
    s32 row = anchor / ANCHOR_SIDE;
    s32 x;
    s32 y;

    w = port_UiPx(ui, frame, w);
    h = port_UiPx(ui, frame, h);
    dx = port_UiRound(scale, dx);
    dy = port_UiRound(scale, dy);
    x = column == 0               ? place->x + dx
        : column == ANCHOR_MIDDLE ? place->x + (place->w - w) / 2 + dx
                                  : place->x + place->w - w - dx;
    y = row == 0               ? place->y + dy
        : row == ANCHOR_MIDDLE ? place->y + (place->h - h) / 2 + dy
                               : place->y + place->h - h - dy;
    port_UiSetRect(out, x, y, w, h);
}

/* a / b rounded down, for a point left of or above the console frame */
static s32 port_UiFloorDiv(s32 numerator, s32 denominator) {
    s32 quotient = numerator / denominator;

    return (numerator % denominator != 0 &&
            (numerator < 0) != (denominator < 0))
               ? quotient - 1
               : quotient;
}

void port_UiFromGame(
    const PortUiFrame *ui, s32 game_x, s32 game_y, s32 *x, s32 *y) {
    const PortRect *console = &ui->frame[PORT_UI_CONSOLE];

    *x = console->x + port_UiFloorDiv(game_x * console->w, PORT_UI_GAME_W);
    *y = console->y + port_UiFloorDiv(game_y * console->h, PORT_UI_GAME_H);
}

const char *port_UiFrameName(s32 frame) {
    return frame >= 0 && frame < PORT_UI_FRAMES ? g_port_ui_frame_names[frame]
                                                : "?";
}

const char *port_UiAnchorName(s32 anchor) {
    return anchor >= 0 && anchor < PORT_UI_ANCHORS
               ? g_port_ui_anchor_names[anchor]
               : "?";
}

/* ---- the buttons a prompt shows (docs/UI.md, "Button prompts") ---- */

s32 port_UiPromptSet(s32 prompts, s32 device) {
    if (prompts != PORT_UI_PROMPTS_AUTO) {
        return prompts;
    }
    switch (device) {
    case PORT_UI_DEVICE_KEYBOARD:
        return PORT_UI_PROMPTS_KEYBOARD;
    case PORT_UI_DEVICE_PLAYSTATION:
        return PORT_UI_PROMPTS_PLAYSTATION;
    case PORT_UI_DEVICE_NINTENDO:
        return PORT_UI_PROMPTS_NINTENDO;
    default:
        return PORT_UI_PROMPTS_XBOX;
    }
}

/* Each set's button for each action, in PORT_UI_ACT_ order: the face
 * buttons by place (confirm the bottom one, the alternate the left), so
 * that Nintendo's confirm is its B. The game's back is Triangle; on the
 * others the right one, which the window's pages take as back too. */
typedef struct {
    u8 shape;
    const char *label;
    u32 color;
} PortUiGlyphRow;

static const PortUiGlyphRow
    g_port_ui_glyphs[PORT_UI_PROMPTS_KEYBOARD][PORT_UI_ACTIONS] = {
        /* (auto: never asked for) */
        {{0, "", 0}},
        {{PORT_UI_SHAPE_CROSS, "", PORT_UI_PS_CROSS},
         {PORT_UI_SHAPE_TRIANGLE, "", PORT_UI_PS_TRIANGLE},
         {PORT_UI_SHAPE_SQUARE, "", PORT_UI_PS_SQUARE},
         {PORT_UI_SHAPE_PILL, "Select", PORT_UI_GRAY},
         {PORT_UI_SHAPE_PILL, "Start", PORT_UI_GRAY},
         {PORT_UI_SHAPE_PILL, "L1", PORT_UI_GRAY},
         {PORT_UI_SHAPE_PILL, "R1", PORT_UI_GRAY},
         {PORT_UI_SHAPE_PILL, "L2", PORT_UI_GRAY},
         {PORT_UI_SHAPE_PILL, "R2", PORT_UI_GRAY},
         {PORT_UI_SHAPE_CIRCLE, "", PORT_UI_PS_CIRCLE},
         {PORT_UI_SHAPE_PILL, "L3", PORT_UI_GRAY},
         {PORT_UI_SHAPE_PILL, "R3", PORT_UI_GRAY}},
        {{PORT_UI_SHAPE_LETTER, "A", PORT_UI_XBOX_A},
         {PORT_UI_SHAPE_LETTER, "B", PORT_UI_XBOX_B},
         {PORT_UI_SHAPE_LETTER, "X", PORT_UI_XBOX_X},
         {PORT_UI_SHAPE_PILL, "View", PORT_UI_GRAY},
         {PORT_UI_SHAPE_PILL, "Menu", PORT_UI_GRAY},
         {PORT_UI_SHAPE_PILL, "LB", PORT_UI_GRAY},
         {PORT_UI_SHAPE_PILL, "RB", PORT_UI_GRAY},
         {PORT_UI_SHAPE_PILL, "LT", PORT_UI_GRAY},
         {PORT_UI_SHAPE_PILL, "RT", PORT_UI_GRAY},
         {PORT_UI_SHAPE_LETTER, "B", PORT_UI_XBOX_B},
         {PORT_UI_SHAPE_PILL, "LS", PORT_UI_GRAY},
         {PORT_UI_SHAPE_PILL, "RS", PORT_UI_GRAY}},
        {{PORT_UI_SHAPE_LETTER, "B", PORT_UI_NINTENDO},
         {PORT_UI_SHAPE_LETTER, "A", PORT_UI_NINTENDO},
         {PORT_UI_SHAPE_LETTER, "Y", PORT_UI_NINTENDO},
         {PORT_UI_SHAPE_PILL, "-", PORT_UI_GRAY},
         {PORT_UI_SHAPE_PILL, "+", PORT_UI_GRAY},
         {PORT_UI_SHAPE_PILL, "L", PORT_UI_GRAY},
         {PORT_UI_SHAPE_PILL, "R", PORT_UI_GRAY},
         {PORT_UI_SHAPE_PILL, "ZL", PORT_UI_GRAY},
         {PORT_UI_SHAPE_PILL, "ZR", PORT_UI_GRAY},
         {PORT_UI_SHAPE_LETTER, "A", PORT_UI_NINTENDO},
         {PORT_UI_SHAPE_PILL, "LS", PORT_UI_GRAY},
         {PORT_UI_SHAPE_PILL, "RS", PORT_UI_GRAY}},
};

/* The pad's button each action is, on PlayStation (a key's binding is
 * found by it), and on the others, where back is the right face button. */
static const u32 g_port_ui_buttons[PORT_UI_ACTIONS] = {
    PADRdown, PADRup, PADRleft, PADselect, PADstart, PADL1,
    PADR1,    PADL2,  PADR2,    PADRright, 0,        0};

/* An action's button in a set (ui_layout.h). */
void port_UiGlyphOf(s32 set, s32 action, PortUiGlyph *out) {
    if (action < 0 || action >= PORT_UI_ACTIONS) {
        action = PORT_UI_ACT_CONFIRM;
    }
    out->button = g_port_ui_buttons[action];
    if (set == PORT_UI_PROMPTS_KEYBOARD || set <= PORT_UI_PROMPTS_AUTO ||
        set > PORT_UI_PROMPTS_KEYBOARD) {
        /* a key: its name is the binding's (ui_draw.c) */
        out->shape = PORT_UI_SHAPE_KEYCAP;
        out->label = "";
        out->color = PORT_UI_WHITE;
        return;
    }
    out->shape = g_port_ui_glyphs[set][action].shape;
    out->label = g_port_ui_glyphs[set][action].label;
    out->color = g_port_ui_glyphs[set][action].color;
    if (set != PORT_UI_PROMPTS_PLAYSTATION && action == PORT_UI_ACT_BACK) {
        out->button = PADRright;
    }
}
