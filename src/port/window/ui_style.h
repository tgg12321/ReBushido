#ifndef UI_STYLE_H
#define UI_STYLE_H
/* The interface's one look (docs/UI.md, "The visual language"): the
 * game's colours named once, the type ramp, the panel's measures and
 * the buttons' colours, in reference pixels of a 1920 by 1080 window
 * (ui_layout.h scales them). Every page and mark of the window's own is
 * drawn from these (ui_draw.c), and a file's own copies of them go as
 * each is redrawn (docs/UI.md, "The plan"). */
#include "common.h"

/* ---- colours, 0xAARRGGBB ---- */

#define PORT_UI_INK 0xFF0A0C14U        /* shadows, the darkening under a page */
#define PORT_UI_INK_DARKEN 0xD00A0C14U /* ... under a page */
#define PORT_UI_PANEL                                                          \
    0xC4121422U                   /* a panel's wash: the game's slate, darker  \
                                   */
#define PORT_UI_STRIP 0x99121422U /* ... a HUD strip's, lighter */
/* a page's wash while a picture setting's change is seen through it
 * (45%), and the darkening under it then */
#define PORT_UI_PANEL_LIGHT 0x73121422U
#define PORT_UI_INK_LIGHT 0x400A0C14U
#define PORT_UI_GOLD_LINE                                                      \
    0x99D6BA70U                    /* a panel's hairline, its ticks, rules     \
                                    */
#define PORT_UI_GOLD 0xFFD6BA70U   /* the focus bar, the ticks */
#define PORT_UI_ROW 0xFFAEAE4AU    /* a row not under the cursor (the game's) */
#define PORT_UI_CURSOR 0xFFFFFF31U /* the row under the cursor (the game's) */
#define PORT_UI_WHITE 0xFFF6F4EEU  /* titles, chosen values, names */
#define PORT_UI_GRAY 0xFFACACB4U   /* help, prompts' words */
#define PORT_UI_DIM 0xFF787A8AU    /* what cannot be chosen, the built-in */
#define PORT_UI_SIDE_1 0xFFE8A05AU /* the first side */
#define PORT_UI_SIDE_2 0xFF7AB4F0U /* the second side */
#define PORT_UI_SEAL 0xFFB22E26U   /* the one accent: recording, a warning */
#define PORT_UI_GOOD 0xFF8CD88CU   /* a connection's bars, a plus frame */
#define PORT_UI_WARN 0xFFF0A848U   /* ... a minus frame */
#define PORT_UI_FOCUS_BAND                                                     \
    0x17FFFFFFU /* the band behind the row under the cursor */
#define PORT_UI_SHADOW 0x8C000000U /* a panel's soft shadow at its darkest */
#define PORT_UI_TEXT_SHADOW 0xB40A0C14U /* the shadow under every letter */
#define PORT_UI_HUD_EDGE                                                       \
    0x990A0C14U /* the edge round a HUD letter over the scene */

/* ---- the type ramp (docs/UI.md, "Type"): a style's face and its size,
 * the letter's full height in reference pixels ---- */

enum {
    PORT_UI_TYPE_DISPLAY = 0, /* ExtraBold 64: a page's title */
    PORT_UI_TYPE_TITLE = 1,   /* ExtraBold 46: a card's headline */
    PORT_UI_TYPE_HEADING = 2, /* Bold 36: a group's name, a header */
    PORT_UI_TYPE_BODY = 3,    /* Bold 30: a menu's rows */
    PORT_UI_TYPE_TEXT = 4,    /* Regular 30: a description */
    PORT_UI_TYPE_SMALL = 5,   /* Regular 26: prompts, notes, a toast */
    PORT_UI_TYPE_HUD = 6,     /* Bold 26 with an edge: the fight's marks */
    PORT_UI_TYPES = 7
};

/* Below a scale of a half the smallest sizes are held at this many real
 * pixels (docs/UI.md, "Scale"). */
#define PORT_UI_TYPE_LEAST_PX 13
/* A letter's shadow, down and right, is this part of its size; a HUD
 * letter's edge this part. */
#define PORT_UI_SHADOW_PART 14
#define PORT_UI_EDGE_PART 12

/* ---- the panel (docs/UI.md, "Panels") ---- */

enum {
    PORT_UI_PANEL_PAGE = 0,  /* a page: the wash, its shadow, hairline, ticks */
    PORT_UI_PANEL_CARD = 1,  /* a card over the fight: the same */
    PORT_UI_PANEL_STRIP = 2, /* a HUD strip: a lighter wash, no shadow */
    PORT_UI_PANEL_TOAST = 3, /* a toast: a page's, its ticks shorter */
    PORT_UI_PANEL_LIGHT_PAGE = 4 /* a page a picture setting is seen through */
};

#define PORT_UI_PANEL_SHADOW_X 6
#define PORT_UI_PANEL_SHADOW_Y 8
#define PORT_UI_PANEL_SHADOW_BLUR 10
#define PORT_UI_PANEL_HAIRLINE_IN 5
#define PORT_UI_PANEL_TICK 18
#define PORT_UI_PANEL_TICK_TOAST 10
#define PORT_UI_PANEL_TICK_WIDTH 3

/* ---- focus (docs/UI.md, "Focus") ---- */

#define PORT_UI_FOCUS_BAR 5

/* A stick pushed this far (of 32767) is a press, for the last device. */
#define PORT_UI_AXIS_PRESS 16000

/* ---- the buttons' own colours (docs/UI.md, "Button prompts") ---- */

#define PORT_UI_PS_CROSS 0xFF7FA8E0U
#define PORT_UI_PS_CIRCLE 0xFFF0605AU
#define PORT_UI_PS_SQUARE 0xFFD88AC8U
#define PORT_UI_PS_TRIANGLE 0xFF4DBFA0U
#define PORT_UI_XBOX_A 0xFF5DBB45U
#define PORT_UI_XBOX_B 0xFFE04A3FU
#define PORT_UI_XBOX_X 0xFF3F82E0U
#define PORT_UI_XBOX_Y 0xFFF0C030U
#define PORT_UI_BADGE 0xFF26283AU      /* the dark disc a face button is on */
#define PORT_UI_BADGE_EDGE 0xFF5A5C70U /* ... its rim, and a keycap's */
#define PORT_UI_NINTENDO 0xFFD8D8DCU   /* Nintendo's letters */

#endif /* UI_STYLE_H */
