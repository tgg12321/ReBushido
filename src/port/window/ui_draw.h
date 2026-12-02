#ifndef UI_DRAW_H
#define UI_DRAW_H
/* The interface's drawing, every element in the one look of ui_style.h
 * (docs/UI.md, "Drawing"): into pixels of the window's own resolution, at
 * a frame's scale (ui_layout.h), each size snapped to whole pixels and
 * every letter drawn at its own size by font.c, never a picture scaled. */
#include "common.h"
#include "ui_layout.h"

/* Pixels of 0xAARRGGBB, w by h, a row after a row, and the frame whose
 * scale every reference size drawn into them is taken at. */
typedef struct PortUiCanvas {
    u32 *pixels;
    s32 w;
    s32 h;
    const PortUiFrame *ui;
    s32 frame; /* PORT_UI_... */
} PortUiCanvas;

/* A prompt of a bar: the action's button and its word ("" for the
 * first of a pair, L1 of L1 R1, whose word is the second's), and where
 * the keyboard's set is shown the key's own name when it is not the
 * pad's binding (the window's pages' keys: Enter, Esc), or NULL. */
typedef struct {
    s32 action; /* PORT_UI_ACT_... */
    const char *word;
    const char *key;
} PortUiPrompt;

/* Reference pixels at the canvas's scale (port_UiPx). */
extern s32 port_UiCanvasPx(const PortUiCanvas *canvas, s32 ref);

/* The canvas cleared to nothing. */
extern void port_UiClear(PortUiCanvas *canvas);

/* A rectangle of a colour laid over the pixels (canvas pixels). */
extern void port_UiFill(
    PortUiCanvas *canvas, s32 x, s32 y, s32 w, s32 h, u32 color);

/* Text in a style of the ramp (PORT_UI_TYPE_...): `x` its left, `baseline`
 * its baseline, in canvas pixels; its width. Every letter has its shadow,
 * a HUD letter its edge. */
extern s32 port_UiText(PortUiCanvas *canvas, s32 x, s32 baseline,
                       const char *text, s32 type, u32 color);
/* ... its width and the height from its top to its baseline, drawn not. */
extern s32 port_UiTextWidth(
    const PortUiCanvas *canvas, const char *text, s32 type);
extern s32 port_UiTextAscent(const PortUiCanvas *canvas, s32 type);

/* The one panel in `box` (canvas pixels): PORT_UI_PANEL_.... Its shadow
 * falls past the box, down and right, as far as the canvas goes. */
extern void port_UiPanel(PortUiCanvas *canvas, const PortRect *box, s32 kind);

/* The game's title rule: a gold hairline from x0 to x1 at y. */
extern void port_UiRule(PortUiCanvas *canvas, s32 x0, s32 x1, s32 y);

/* The band and gold bar behind the row under the cursor, in `box`. */
extern void port_UiFocus(PortUiCanvas *canvas, const PortRect *box);

/* An action's button of a set (PORT_UI_PROMPTS_..., not auto), `size`
 * canvas pixels tall, its left at x and its middle at y; its width. */
extern s32 port_UiGlyph(
    PortUiCanvas *canvas, s32 x, s32 y, s32 size, s32 action, s32 set);
/* ... its width, drawn not. */
extern s32 port_UiGlyphWidth(
    const PortUiCanvas *canvas, s32 size, s32 action, s32 set);

/* A bar of prompts, right-aligned in `box`, its middle on the box's:
 * glyph then word, a gap between each. Its width. */
/* A bar of prompts right-aligned in a box of a 4:3 page's places
 * (page_look.c, the game's look's pages). */
struct PortLook;
extern void port_LookPrompts(struct PortLook *look, s32 x, s32 y, s32 w, s32 h,
                             const PortUiPrompt *prompts, s32 count);
extern s32 port_UiPrompts(PortUiCanvas *canvas, const PortRect *box,
                          const PortUiPrompt *prompts, s32 count, s32 set);

/* A filled pointer, `size` canvas pixels tall, its middle on (cx, cy),
 * pointing left (`is_left`) or right: a value's arrows. */
extern void port_UiPointer(
    PortUiCanvas *canvas, s32 cx, s32 cy, s32 size, u32 color, s32 is_left);

/* A face button of the pad by its place (PORT_UI_FACE_...), `size`
 * canvas pixels across about (cx, cy), in the look of a set of buttons:
 * PlayStation's shapes, Xbox's letters in their colours, Nintendo's by
 * place (the keyboard's are PlayStation's, the game's own). Needs no
 * frame of the canvas's. */
enum {
    PORT_UI_FACE_BOTTOM = 0, /* Cross */
    PORT_UI_FACE_RIGHT = 1,  /* Circle */
    PORT_UI_FACE_LEFT = 2,   /* Square */
    PORT_UI_FACE_TOP = 3,    /* Triangle */
    PORT_UI_FACES = 4
};

extern void port_UiFaceButton(
    PortUiCanvas *canvas, s32 cx, s32 cy, s32 size, s32 set, s32 place);

/* A row of a list in `box` (its band): where `is_cursor` the focus's
 * band and bar and the value between pointers, in `color`; the name at
 * the box's left, the value at its right, each cut to its room. */
extern void port_UiRow(
    PortUiCanvas *canvas, const PortRect *box, const char *label,
    const char *value, s32 is_cursor, u32 label_color, u32 value_color);

/* Everything drawn so far laid `shown` of `of` over what is under: a
 * page's fade. */
extern void port_UiFade(PortUiCanvas *canvas, s32 shown, s32 of);

/* `text` cut where it is wider than `room` canvas pixels in a style,
 * with "..." after it: its width then. */
extern s32 port_UiFit(
    const PortUiCanvas *canvas, char *text, s32 type, s32 room);

/* A pip of a match's marks, `size` canvas pixels across about (cx, cy):
 * filled, or a ring. */
extern void port_UiPip(
    PortUiCanvas *canvas, s32 cx, s32 cy, s32 size, u32 color, s32 is_filled);

/* A chevron pointing down, `size` canvas pixels wide, its point at
 * (cx, cy): the mark of a target. */
extern void port_UiChevron(
    PortUiCanvas *canvas, s32 cx, s32 cy, s32 size, u32 color);

/* For the test page (--ui-test-page): a made-up match's card at x, y of
 * the canvas (match_page.c). */
extern void port_MatchDrawSampleCard(PortUiCanvas *canvas, s32 x, s32 y);

/* The name of the key bound to a pad's button on the first pad (window.h,
 * port_FindBinding), as the keyboard's prompts show it (sdl_window.c). */
extern const char *port_UiKeyFor(u32 button);

#endif /* UI_DRAW_H */
