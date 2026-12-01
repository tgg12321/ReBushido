/* The window's notices (docs/UI.md, 7.8): one stack of short strips at the
 * bottom right of the safe frame, newest at the bottom, three at most,
 * each a line with a gold mark before it; one slides in from the right
 * over 150 ms, stays 3 seconds and fades out over 200 ms. F12's picture
 * and F9's report say where they went; a controller plugged in or pulled
 * out, the settings kept, an update ready say so, but not over a fight.
 * Nothing of it is the game's: SDL's clock times it, and the window lays
 * its pixels over everything else (sdl_window.c). Only the build with a
 * window has this file. */
#include "common.h"

#include <SDL.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "menu.h"
#include "sdl_window.h"
#include "ui_draw.h"
#include "ui_style.h"
#include "update.h"

#define TOASTS_MOST 3
#define TOAST_BYTES 160
/* in ms: shown whole, sliding in, fading out */
#define TOAST_MS 3000
#define TOAST_IN_MS 150
#define TOAST_OUT_MS 200
/* in reference pixels of the safe frame: a strip's height and its widest,
 * the gap between two, the slide, the room inside either end, the mark's
 * size and its gap to the words */
#define TOAST_H 56
#define TOAST_W_MOST 900
#define TOAST_GAP 10
#define TOAST_SLIDE 12
#define TOAST_IN 22
#define TOAST_MARK 12
#define TOAST_MARK_GAP 14
#define ALPHA_SHIFT 24
#define RGB_MASK 0xFFFFFFU

typedef struct {
    char text[TOAST_BYTES];
    u32 at; /* SDL's ticks when it was said */
} Toast;

static struct {
    Toast toast[TOASTS_MOST];
    s32 count;
    u32 *pixels;
    s32 room;
    s32 update_status; /* the updater's, as last seen */
} g_toasts;

/* A notice (sdl_window.h): the oldest let go where three are up. */
void port_ToastSay(s32 over_fight, const char *format, ...) {
    PortGameState now;
    va_list args;
    Toast *toast;

    port_ReadGameState(&now);
    if (now.in_fight && !over_fight) {
        return;
    }
    if (g_toasts.count == TOASTS_MOST) {
        /* the oldest goes */
        memmove(&g_toasts.toast[0], &g_toasts.toast[1],
                sizeof(Toast) * (TOASTS_MOST - 1));
        g_toasts.count--;
    }
    toast = &g_toasts.toast[g_toasts.count++];
    va_start(args, format);
    vsnprintf(toast->text, sizeof(toast->text), format, args);
    va_end(args);
    toast->at = SDL_GetTicks();
}

/* The updater's news as it comes (update.h): a version downloaded and
 * ready, or a try that failed, said once as the status turns to it. */
static void port_ToastWatchUpdate(void) {
    PortUpdateView view;

    port_UpdateGetView(&view);
    if (view.status == g_toasts.update_status) {
        return;
    }
    g_toasts.update_status = view.status;
    if (view.status == PORT_UPDATE_READY) {
        port_ToastSay(FALSE, "Version %s is ready: %s", view.version,
                      g_port_settings.updates == PORT_UPDATES_AUTO
                          ? "it is installed at the next start"
                          : "Options, Updates to restart");
    } else if (view.status == PORT_UPDATE_FAILED) {
        port_ToastSay(FALSE, "The update did not download");
    }
}

/* The toasts whose time is over let go. */
static void port_ToastsAge(u32 now) {
    s32 kept = 0;
    s32 i;

    for (i = 0; i < g_toasts.count; i++) {
        if (now - g_toasts.toast[i].at < TOAST_MS + TOAST_OUT_MS) {
            g_toasts.toast[kept++] = g_toasts.toast[i];
        }
    }
    g_toasts.count = kept;
}

/* A strip's pixels from row `y`, `h` high, laid `shown` of `of` over
 * what is under them: its fade. */
static void port_ToastFade(
    PortUiCanvas *canvas, s32 y, s32 h, s32 shown, s32 of) {
    s32 i;

    if (shown >= of) {
        return;
    }
    shown = shown > 0 ? shown : 0;
    for (i = y * canvas->w;
         i < (y + h) * canvas->w && i < canvas->w * canvas->h; i++) {
        u32 alpha = (canvas->pixels[i] >> ALPHA_SHIFT) * (u32)shown / (u32)of;

        canvas->pixels[i] =
            (canvas->pixels[i] & RGB_MASK) | (alpha << ALPHA_SHIFT);
    }
}

/* The notices' pixels (sdl_window.h): each strip as wide as its words,
 * right-aligned, sliding in and fading out by its age. */
s32 port_ToastPixels(
    s32 area_w, s32 area_h, const u32 **pixels, PortRect *box) {
    PortUiFrame ui;
    PortUiCanvas canvas;
    const PortRect *safe;
    u32 now = SDL_GetTicks();
    s32 strip_h;
    s32 gap;
    s32 i;

    (void)area_w;
    (void)area_h;
    port_ToastWatchUpdate();
    port_ToastsAge(now);
    if (g_toasts.count == 0 || !port_FontStart()) {
        return FALSE;
    }
    port_UiFrameNow(&ui);
    safe = &ui.frame[PORT_UI_SAFE];
    canvas.ui = &ui;
    canvas.frame = PORT_UI_SAFE;
    strip_h = port_UiCanvasPx(&canvas, TOAST_H);
    gap = port_UiCanvasPx(&canvas, TOAST_GAP);
    canvas.w = port_UiCanvasPx(&canvas, TOAST_W_MOST);
    canvas.w = canvas.w < safe->w ? canvas.w : safe->w;
    canvas.h = g_toasts.count * (strip_h + gap);
    if (canvas.w <= 0 || canvas.h > safe->h) {
        return FALSE;
    }
    if (canvas.w * canvas.h > g_toasts.room) {
        free(g_toasts.pixels);
        g_toasts.pixels =
            malloc((size_t)canvas.w * (size_t)canvas.h * sizeof(u32));
        g_toasts.room = g_toasts.pixels != NULL ? canvas.w * canvas.h : 0;
        if (g_toasts.pixels == NULL) {
            return FALSE;
        }
    }
    canvas.pixels = g_toasts.pixels;
    port_UiClear(&canvas);
    for (i = 0; i < g_toasts.count; i++) {
        const Toast *toast = &g_toasts.toast[i];
        u32 age = now - toast->at;
        char text[TOAST_BYTES];
        s32 in = port_UiCanvasPx(&canvas, TOAST_IN);
        s32 mark = port_UiCanvasPx(&canvas, TOAST_MARK);
        s32 slide = age < TOAST_IN_MS
                        ? port_UiCanvasPx(&canvas, TOAST_SLIDE) *
                              (s32)(TOAST_IN_MS - age) / TOAST_IN_MS
                        : 0;
        s32 room =
            canvas.w - 2 * in - mark - port_UiCanvasPx(&canvas, TOAST_MARK_GAP);
        PortRect strip;

        snprintf(text, sizeof(text), "%s", toast->text);
        port_UiFit(&canvas, text, PORT_UI_TYPE_SMALL, room);
        strip.w = 2 * in + mark + port_UiCanvasPx(&canvas, TOAST_MARK_GAP) +
                  port_UiTextWidth(&canvas, text, PORT_UI_TYPE_SMALL);
        strip.h = strip_h;
        strip.x = canvas.w - strip.w - slide;
        strip.y = i * (strip_h + gap);
        port_UiPanel(&canvas, &strip, PORT_UI_PANEL_TOAST);
        port_UiPip(&canvas, strip.x + in + mark / 2, strip.y + strip_h / 2,
                   mark, PORT_UI_GOLD, TRUE);
        port_UiText(
            &canvas,
            strip.x + in + mark + port_UiCanvasPx(&canvas, TOAST_MARK_GAP),
            strip.y +
                (strip_h + port_UiTextAscent(&canvas, PORT_UI_TYPE_SMALL)) / 2,
            text, PORT_UI_TYPE_SMALL, PORT_UI_WHITE);
        if (age < TOAST_IN_MS) {
            port_ToastFade(&canvas, strip.y, strip_h, (s32)age, TOAST_IN_MS);
        } else if (age > TOAST_MS) {
            port_ToastFade(&canvas, strip.y, strip_h,
                           (s32)(TOAST_MS + TOAST_OUT_MS - age), TOAST_OUT_MS);
        }
    }
    *pixels = g_toasts.pixels;
    box->x = safe->x + safe->w - canvas.w - ui.frame[PORT_UI_CONSOLE].x;
    box->y = safe->y + safe->h - canvas.h - ui.frame[PORT_UI_CONSOLE].y;
    box->w = canvas.w;
    box->h = canvas.h;
    return TRUE;
}
