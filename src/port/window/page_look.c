/* The native port's window: the look of the game's own menu pages, which
 * the settings menu (menu.c) and the online pages (online_pages.c) are
 * drawn in (menu.h; docs/PORT.md, "The window's pages in the game's
 * look").
 *
 * They are modelled on the game's Option Menu (menu_pages.c,
 * menu_DrawOptions): its title in white over a grey rule above the wide
 * panel of slate blue the game lays over its backdrop of night sky,
 * clouds and moon; its rows in a dull gold, the cursor's in yellow that
 * swells and fades as the game's cursor does (MENU_PULSE: once round in
 * 32 frames, 47 either side of the plain tint, from an eighth of a turn,
 * started again on each move); a value that is set in white, one that is
 * not in grey. Where the game's own menu page is up under them (ReBushido's
 * top menu, which draws its backdrop and the wide panel and nothing else
 * while a page of the window is over it: port_top_menu.h), the window
 * draws the text alone; anywhere else (over the fight's pause, a load,
 * the boot) it draws the panel too, over the picture darkened.
 *
 * Everything is placed in the game's own screen, 640 by 240 shown 4:3,
 * and drawn at the window's resolution in the port's typeface (font.c),
 * the same over the console's picture and the remastered one. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "menu.h"
#include "sdl_window.h"
#include "ui_draw.h"
#include "ui_style.h"

/* the game's MENU_PULSE (menu_pages.c): frames once round, the depth
 * either side of the plain tint, which is 0x80; and the sine of each of
 * the 32 frames, in thousandths, from an eighth of a turn round */
#define PULSE_FRAMES 32
#define PULSE_DEPTH 47
#define PULSE_PLAIN 128
#define PULSE_SINE_ONE 1000
static const s16 g_pulse_sine[PULSE_FRAMES] = {
    707,  831,  924,  981,  1000, 981,  924,  831,  707,  556,   383,
    195,  0,    -195, -383, -556, -707, -831, -924, -981, -1000, -981,
    -924, -831, -707, -556, -383, -195, 0,    195,  383,  556};
#define CHANNEL_MAX 255U
#define ALPHA_SHIFT 24
/* the shadow under the letters, down and right, in 14ths of their size */
#define SHADOW_SHARE 14
/* a title's baseline over the panel, in reference pixels */
#define LOOK_TITLE_UP 16
/* a line cut to fit (port_LookFit): what ends it, the longest line it
 * cuts, and how far back it goes to cut at a space rather than a word */
#define FIT_MORE "..."
#define FIT_BYTES 256
#define FIT_WORD 12

static s32 port_LookX(const PortLook *look, s32 x) {
    return x * look->area_w / PORT_LOOK_GAME_W;
}

static s32 port_LookY(const PortLook *look, s32 y) {
    return y * look->area_h / PORT_LOOK_GAME_H;
}

s32 port_LookBegin(PortLook *look, s32 area_w, s32 area_h) {
    u32 need = (u32)(area_w > 0 && area_h > 0 ? area_w * area_h : 0);

    if (need == 0) {
        return FALSE;
    }
    if (!look->font_ok) {
        look->font_ok = port_FontStart();
        if (!look->font_ok) {
            return FALSE;
        }
    }
    if (need > look->room) {
        free(look->pixels);
        look->pixels = malloc((size_t)need * sizeof(u32));
        look->room = look->pixels != NULL ? need : 0;
    }
    if (look->pixels == NULL) {
        return FALSE;
    }
    look->area_w = area_w;
    look->area_h = area_h;
    memset(look->pixels, 0, (size_t)need * sizeof(u32));
    return TRUE;
}

void port_LookBox(PortLook *look, s32 x, s32 y, s32 w, s32 h, u32 color) {
    s32 left = port_LookX(look, x);
    s32 top = port_LookY(look, y);

    port_FillRect(
        look->pixels, look->area_w, look->area_h, left, top,
        port_LookX(look, x + w) - left, port_LookY(look, y + h) - top, color);
}

/* A canvas of the interface's over a look's pixels, at the page frame's
 * scale (ui_draw.h). */
static void port_LookCanvas(
    PortLook *look, PortUiFrame *ui, PortUiCanvas *canvas) {
    port_UiFrameNow(ui);
    canvas->pixels = look->pixels;
    canvas->w = look->area_w;
    canvas->h = look->area_h;
    canvas->ui = ui;
    canvas->frame = PORT_UI_PAGE;
}

/* The panel in the one look (docs/UI.md, "Panels"), where the game's wide
 * panel was (PORT_LOOK_PANEL_...): over the top menu the game draws its
 * backdrop alone under a page (port_top_menu.h, covered), over the pause
 * the window darkens the picture (sdl_window.c). */
void port_LookPanel(PortLook *look, s32 is_own) {
    PortUiFrame ui;
    PortUiCanvas canvas;
    PortRect box;

    (void)is_own;
    port_LookCanvas(look, &ui, &canvas);
    box.x = port_LookX(look, PORT_LOOK_PANEL_X);
    box.y = port_LookY(look, PORT_LOOK_PANEL_Y);
    box.w = port_LookX(look, PORT_LOOK_PANEL_X + PORT_LOOK_PANEL_W) - box.x;
    box.h = port_LookY(look, PORT_LOOK_PANEL_Y + PORT_LOOK_PANEL_H) - box.y;
    port_UiPanel(&canvas, &box, PORT_UI_PANEL_PAGE);
}

/* A bar of prompts in a box of the game's places (ui_draw.h). */
void port_LookPrompts(PortLook *look, s32 x, s32 y, s32 w, s32 h,
                      const PortUiPrompt *prompts, s32 count) {
    PortUiFrame ui;
    PortUiCanvas canvas;
    PortRect box;

    port_LookCanvas(look, &ui, &canvas);
    box.x = port_LookX(look, x);
    box.y = port_LookY(look, y);
    box.w = port_LookX(look, x + w) - box.x;
    box.h = port_LookY(look, y + h) - box.y;
    port_UiPrompts(&canvas, &box, prompts, count, port_UiPromptSetNow());
}

void port_LookFocus(PortLook *look, s32 x, s32 y, s32 w, s32 h) {
    PortUiFrame ui;
    PortUiCanvas canvas;
    PortRect box;

    port_LookCanvas(look, &ui, &canvas);
    box.x = port_LookX(look, x);
    box.y = port_LookY(look, y);
    box.w = port_LookX(look, x + w) - box.x;
    box.h = port_LookY(look, y + h) - box.y;
    port_UiFocus(&canvas, &box);
}

s32 port_LookText(PortLook *look, s32 x, s32 y, s32 lines, s32 face,
                  const char *text, u32 color, s32 align) {
    PortTextStyle style;
    s32 size = lines * look->area_h / PORT_LOOK_GAME_H;
    s32 px;
    s32 width;

    if (size < 6) {
        size = 6;
    }
    memset(&style, 0, sizeof(style));
    style.face = face;
    style.size = size;
    style.color = color;
    style.shadow = PORT_LOOK_SHADOW;
    style.shadow_px = size / SHADOW_SHARE > 1 ? size / SHADOW_SHARE : 1;
    width = port_TextMeasure(text, &style);
    px = port_LookX(look, x);
    if (align == PORT_LOOK_CENTRE) {
        px -= width / 2;
    } else if (align == PORT_LOOK_RIGHT) {
        px -= width;
    }
    port_TextDraw(look->pixels, look->area_w, look->area_h, px,
                  port_LookY(look, y), text, &style);
    return width * PORT_LOOK_GAME_W / look->area_w;
}

s32 port_LookMeasure(
    const PortLook *look, s32 lines, s32 face, const char *text) {
    PortTextStyle style;
    s32 size = lines * look->area_h / PORT_LOOK_GAME_H;

    memset(&style, 0, sizeof(style));
    style.face = face;
    style.size = size < 6 ? 6 : size;
    style.shadow_px =
        style.size / SHADOW_SHARE > 1 ? style.size / SHADOW_SHARE : 1;
    return port_TextMeasure(text, &style) * PORT_LOOK_GAME_W / look->area_w;
}

/* `text`'s first `keep` letters, the spaces and commas at their end left
 * off, and "..." after them, into `out`. */
static void port_LookCut(const char *text, u32 keep, char *out) {
    while (keep > 0 && (text[keep - 1] == ' ' || text[keep - 1] == ',')) {
        keep--;
    }
    memcpy(out, text, keep);
    memcpy(out + keep, FIT_MORE, sizeof(FIT_MORE));
}

s32 port_LookFit(
    const PortLook *look, s32 lines, s32 face, char *text, s32 room) {
    char whole[FIT_BYTES];
    char cut[FIT_BYTES + sizeof(FIT_MORE)];
    s32 width = port_LookMeasure(look, lines, face, text);
    u32 length = (u32)strlen(text);
    u32 low = 0;
    u32 high;
    u32 keep;

    if (width <= room) {
        return width;
    }
    if (length >= FIT_BYTES) {
        length = FIT_BYTES - 1;
    }
    memcpy(whole, text, length);
    whole[length] = 0;
    /* the most letters that fit with "..." after them (the width grows
     * with the letters kept), then back to the word's start if it is near;
     * never longer than it was, so that it fits where it was */
    high = length > sizeof(FIT_MORE) - 1 ? length - (sizeof(FIT_MORE) - 1) : 0;
    while (low < high) {
        u32 mid = (low + high + 1) / 2;

        port_LookCut(whole, mid, cut);
        if (port_LookMeasure(look, lines, face, cut) <= room) {
            low = mid;
        } else {
            high = mid - 1;
        }
    }
    keep = low;
    while (keep > 0 && low - keep < FIT_WORD && whole[keep] != ' ') {
        keep--;
    }
    if (keep == 0 || whole[keep] != ' ') {
        keep = low;
    }
    port_LookCut(whole, keep, text);
    return port_LookMeasure(look, lines, face, text);
}

/* A page's title in the one look: at the panel's left over it, in the
 * display style of the ramp, cut to the panel's width. */
void port_LookTitle(PortLook *look, const char *title) {
    PortUiFrame ui;
    PortUiCanvas canvas;
    char shown[FIT_BYTES];
    s32 x = port_LookX(look, PORT_LOOK_PANEL_X);

    port_LookCanvas(look, &ui, &canvas);
    snprintf(shown, sizeof(shown), "%s", title);
    port_UiFit(&canvas, shown, PORT_UI_TYPE_DISPLAY,
               port_LookX(look, PORT_LOOK_PANEL_X + PORT_LOOK_PANEL_W) - x);
    port_UiText(&canvas, x,
                port_LookY(look, PORT_LOOK_PANEL_Y) -
                    port_UiCanvasPx(&canvas, LOOK_TITLE_UP),
                shown, PORT_UI_TYPE_DISPLAY, PORT_UI_WHITE);
}

u32 port_LookPulse(s32 frames) {
    s32 tint =
        PULSE_PLAIN +
        PULSE_DEPTH * g_pulse_sine[(frames < 0 ? 0 : frames) % PULSE_FRAMES] /
            PULSE_SINE_ONE;
    u32 out = PORT_LOOK_CURSOR & (CHANNEL_MAX << ALPHA_SHIFT);
    s32 shift;

    /* a sprite's tint over the plain one brightens it, as far as white */
    for (shift = 0; shift < ALPHA_SHIFT; shift += 8) {
        u32 channel = ((PORT_LOOK_CURSOR >> shift) & CHANNEL_MAX) * (u32)tint /
                      PULSE_PLAIN;

        out |= (channel > CHANNEL_MAX ? CHANNEL_MAX : channel) << shift;
    }
    return out;
}

void port_LookFade(PortLook *look, s32 shown, s32 of) {
    u32 count = (u32)(look->area_w * look->area_h);
    u32 i;

    if (shown >= of || of <= 0) {
        return;
    }
    if (shown < 0) {
        shown = 0;
    }
    for (i = 0; i < count; i++) {
        u32 alpha = (look->pixels[i] >> ALPHA_SHIFT) * (u32)shown / (u32)of;

        look->pixels[i] =
            (look->pixels[i] & 0x00FFFFFFU) | (alpha << ALPHA_SHIFT);
    }
}
