#ifndef UI_LAYOUT_H
#define UI_LAYOUT_H
/* The window's interface laid out in frames of the window (docs/UI.md,
 * "The layout system"): every element of the port's own is anchored to a
 * corner, an edge or the middle of one of six rectangles worked out once
 * a picture from the window's size, the picture's place and the settings
 * ui_scale, safe_area and hud_width, and sized in reference pixels of a
 * 1920 by 1080 window, scaled and snapped to whole pixels of this one.
 * Whole-number arithmetic with no SDL in it (ui_layout.c), held by
 * tests/port/ui_layout.c to the sizes docs/UI.md works out by hand. */
#include "common.h"
#include "window.h"

/* The size every reference pixel is given at: a window this tall is
 * scale 1; one narrower than 4:3 goes by this width instead. */
#define PORT_UI_REF_H 1080
#define PORT_UI_REF_W_LEAST 1440
/* The margin of the safe frame, and of a page, in reference pixels. */
#define PORT_UI_MARGIN 48
/* The game's screen, in its own units (port_UiFromGame). */
#define PORT_UI_GAME_W 640
#define PORT_UI_GAME_H 240

/* The frames (docs/UI.md, the table of "The frames"). */
enum {
    PORT_UI_WINDOW = 0,  /* the whole window */
    PORT_UI_PICTURE = 1, /* where the scene is (port_PicturePlace) */
    PORT_UI_CONSOLE = 2, /* the largest 4:3 box of the picture */
    PORT_UI_SAFE = 3,    /* the picture inside the margin and safe_area */
    PORT_UI_HUD = 4,     /* the safe frame, held to 16:9 (hud_width) */
    PORT_UI_PAGE = 5,    /* the window inside the margin */
    PORT_UI_FRAMES = 6
};

/* The nine anchors of a frame, its rows from the top. */
enum {
    PORT_UI_TOP_LEFT = 0,
    PORT_UI_TOP = 1,
    PORT_UI_TOP_RIGHT = 2,
    PORT_UI_LEFT = 3,
    PORT_UI_CENTER = 4,
    PORT_UI_RIGHT = 5,
    PORT_UI_BOTTOM_LEFT = 6,
    PORT_UI_BOTTOM = 7,
    PORT_UI_BOTTOM_RIGHT = 8,
    PORT_UI_ANCHORS = 9
};

/* hud_width, as settings_list.h reads its words. */
enum {
    PORT_UI_HUD_16_9 = 0, /* held to the middle 16:9 of a wider picture */
    PORT_UI_HUD_FULL = 1  /* all of the safe frame */
};

/* prompts, as settings_list.h reads its words: the buttons shown, the
 * pad's last pressed or one set (docs/UI.md, "Button prompts"). */
enum {
    PORT_UI_PROMPTS_AUTO = 0,
    PORT_UI_PROMPTS_PLAYSTATION = 1,
    PORT_UI_PROMPTS_XBOX = 2,
    PORT_UI_PROMPTS_NINTENDO = 3,
    PORT_UI_PROMPTS_KEYBOARD = 4
};

/* The settings the frames are made with (PortSettings' ui_scale,
 * safe_area and hud_width). */
typedef struct {
    s32 ui_scale;  /* per cent: 100 as built */
    s32 safe_area; /* per cent of each side a TV may crop: 0 as built */
    s32 hud_width; /* PORT_UI_HUD_... */
} PortUiAsked;

/* A picture's frames in window pixels, and the two scales: the HUD's,
 * of the picture (so it grows with the scene it marks), and the pages',
 * of the window (a page uses the letterbox's bands), each a 16.16 fixed
 * point number of window pixels a reference pixel. */
typedef struct {
    PortRect frame[PORT_UI_FRAMES];
    s32 hud_scale;
    s32 page_scale;
} PortUiFrame;

#define PORT_UI_ONE 65536

/* The frames of a window of window_w by window_h whose picture is at
 * `picture`. */
extern void port_UiFrameMake(
    s32 window_w, s32 window_h, const PortRect *picture,
    const PortUiAsked *asked, PortUiFrame *out);

/* The scale an element of `frame` is drawn at: the pages' for the window
 * and page frames, the HUD's for the rest. */
extern s32 port_UiScaleOf(const PortUiFrame *ui, s32 frame);

/* Reference pixels as whole window pixels at `frame`'s scale: rounded,
 * and at least 1 where `ref` is more than 0. */
extern s32 port_UiPx(const PortUiFrame *ui, s32 frame, s32 ref);

/* A box of w by h reference pixels at one of `frame`'s anchors, moved in
 * from the anchored edges by dx and dy reference pixels (towards the
 * middle; at a middle anchor, right and down), in window pixels. */
extern void port_UiPlace(const PortUiFrame *ui, s32 frame, s32 anchor, s32 dx,
                         s32 dy, s32 w, s32 h, PortRect *out);

/* A point of the game's screen (PORT_UI_GAME_W by PORT_UI_GAME_H units
 * over the console frame, and past it into a wide picture's bands) in
 * window pixels. */
extern void port_UiFromGame(
    const PortUiFrame *ui, s32 game_x, s32 game_y, s32 *x, s32 *y);

/* The frame's name, as --ui-boxes writes it. */
extern const char *port_UiFrameName(s32 frame);

/* The anchor's name, as --ui-boxes writes it. */
extern const char *port_UiAnchorName(s32 anchor);

#endif /* UI_LAYOUT_H */
