/* Netplay in the native port's window (sdl_window.h; docs/NETPLAY.md,
 * section 13; docs/PLAYING.md, "Playing online"): what the window hangs
 * on netplay (port_net.h) and the line it draws over the picture. Only
 * the build with a window has this file. Nothing here changes what the
 * game computes:
 *
 *   - the line: who this player is, the round trip, the longest rollback
 *     of the last seconds and the delay; or what is being waited for; or
 *     that the other player has gone. It is drawn in the settings menu's
 *     font at the window's own resolution, as crisp in 4K as at 960 by
 *     720, and none of it is in the game's video memory;
 *   - the waits: while netplay waits on the other program the window's
 *     events are read (closing the window ends the program) and its picture is
 *     shown again with the line saying so; before the game starts, while
 *     the session is set up, a panel says how far it has got;
 *   - time sync: where this program is ahead of the other, the window's
 *     blanks are held back (pace.c, port_PaceHold);
 *   - a rollback's sound: what the queue holds of the blanks run again
 *     and has not played is taken back and the corrected sound queued in
 *     its place (sdl_window.c, port_SoundRerunBegins), so that a rollback
 *     neither repeats a sound nor drops one that is still to come. */
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "menu.h"
#include "port_net.h"
#include "portmap.h"
#include "port_spu.h"
#include "shared.h"
#include "sdl_window.h"
#include "ui_draw.h"
#include "ui_style.h"

#define LINE_BYTES 400
/* A failure's panel: the least time it is shown before a key closes it,
 * and the most. */
#define FAIL_LEAST_MS 600
#define FAIL_MOST_MS 600000
#define PANEL_LINES_MAX 8
/* The line's height against the window's, its letters against the line,
 * and the least it is. */
#define LINE_PART 34
#define LINE_LEAST 16
#define LETTER_PERCENT 66
#define PERCENT 100
/* The waits are drawn about this often; the line says the other has gone
 * for this long. */
#define WAIT_DRAW_MS 16
#define ALONE_SHOWN_MS 8000
/* A resync's "back in step" is shown this long; the game's frames a
 * second, for the seconds until one by itself. */
#define RESYNCED_SHOWN_MS 4000
#define FRAMES_A_SECOND 60
#define MS_PER_SECOND 1000
/* Colours, 0xAARRGGBB: the box under the line, its letters, and a wait's. */
#define COLOR_BOX 0xB0000000U
#define COLOR_TEXT 0xFFEDEDF2U
#define COLOR_WAIT 0xFFF0A848U
#define COLOR_PANEL 0xF60E121EU
#define COLOR_EDGE 0xFF6A5530U
#define COLOR_TITLE 0xFFE6C877U
#define COLOR_DIM 0xFF8E96AAU

static struct {
    u32 *pixels;
    u32 room;
    s32 font_ok;
    s32 font_tried;
    u32 drawn_at; /* SDL's ticks at the last wait drawn */
    char status[LINE_BYTES];
} g_net;

/* Room for `w` by `h` pixels: FALSE if there is none. */
static s32 port_NetRoom(s32 w, s32 h) {
    if (g_net.room < (u32)(w * h)) {
        free(g_net.pixels);
        g_net.room = (u32)(w * h);
        g_net.pixels = malloc((size_t)g_net.room * sizeof(u32));
        if (g_net.pixels == NULL) {
            g_net.room = 0;
            return FALSE;
        }
    }
    return TRUE;
}

static s32 port_NetFont(void) {
    if (!g_net.font_tried) {
        g_net.font_tried = TRUE;
        g_net.font_ok = port_FontStart();
    }
    return g_net.font_ok;
}

/* The line's words now: "" where there is nothing to say. */
static u32 port_NetWords(char *out, u32 room) {
    PortNetplayStats stats;

    port_GetNetplayStats(&stats);
    out[0] = 0;
    if (!stats.is_on) {
        /* a replay's line, where one plays (sdl_replay.c) */
        return port_ReplayWords(out, room);
    }
    if (stats.leave_ms != 0) {
        /* the leave asked once: the second leaves (port_online.h) */
        snprintf(out, room, "%s",
                 stats.watching ? "Press F1 or Escape again to stop watching"
                 : stats.cpu_on_leave
                     ? "Press F1 or Escape again to leave the fight: the "
                       "CPU plays your fighter on"
                 : stats.pads > 2 ? "Press F1 or Escape again to leave the "
                                    "fight: the other team wins it"
                                  : "Press F1 or Escape again to leave the "
                                    "fight: the other player wins it");
        return COLOR_WAIT;
    }
    if (stats.cpu_pad >= 0 && stats.cpu_ms < ALONE_SHOWN_MS &&
        stats.state == PORT_NETPLAY_PLAYING) {
        /* a player of four has left: the CPU plays his fighter on
         * (docs/NETPLAY.md, section 19) */
        snprintf(out, room, "Player %d has left: the CPU plays his fighter",
                 stats.cpu_pad + 1);
        return COLOR_WAIT;
    }
    if (stats.state == PORT_NETPLAY_RESYNCING) {
        /* the host's state going to every machine (docs/NETPLAY.md,
         * section 21) */
        if (stats.watching) {
            snprintf(out, room,
                     "Watching: the game fell out of step with the "
                     "players'; waiting for their resync");
        } else if (stats.local_mask & 1U) {
            snprintf(out, room,
                     "Resyncing: your game goes to the other "
                     "player%s   %u%%",
                     stats.pads > 2 ? "s" : "", stats.resync_percent);
        } else {
            snprintf(out, room, "Resyncing: the host's game is coming   %u%%",
                     stats.resync_percent);
        }
        return COLOR_WAIT;
    }
    if (stats.parted) {
        /* parted, and no resync yet: what puts it right */
        const char *whose = stats.pads > 2 ? "players'" : "player's";

        if (stats.watching) {
            snprintf(out, room,
                     "Watching: the game fell out of step with the "
                     "players'; waiting for their resync");
        } else if (stats.resync_asked) {
            snprintf(out, room,
                     "The game fell out of step with the other %s   |   "
                     "resync asked: the host's game comes in a moment",
                     whose);
        } else if (stats.resync_in != 0) {
            snprintf(out, room,
                     "The game fell out of step with the other %s   |   "
                     "F5 or hold Select: resync now   |   by itself in %u s",
                     whose,
                     (stats.resync_in + FRAMES_A_SECOND - 1) / FRAMES_A_SECOND);
        } else {
            snprintf(out, room,
                     "The game fell out of step with the other %s   |   "
                     "F5 or hold Select: resync (the host's game on "
                     "every machine)",
                     whose);
        }
        return COLOR_WAIT;
    }
    if (stats.resynced_ms != 0 && stats.resynced_ms < RESYNCED_SHOWN_MS &&
        stats.state == PORT_NETPLAY_PLAYING) {
        snprintf(out, room,
                 "Back in step: the host's game was put in (resync %u)",
                 stats.resyncs);
        return COLOR_WAIT;
    }
    if (stats.watching) {
        snprintf(out, room,
                 "Watching   |   %u frames behind the players   |   F1 twice: "
                 "stop",
                 stats.behind);
        return stats.state == PORT_NETPLAY_WAITING ? COLOR_WAIT : COLOR_TEXT;
    }
    if (stats.state == PORT_NETPLAY_ALONE) {
        if (stats.alone_ms < ALONE_SHOWN_MS) {
            snprintf(out, room,
                     "The other player has left: you play on "
                     "alone");
        }
        return COLOR_WAIT;
    }
    if (stats.state == PORT_NETPLAY_WAITING ||
        stats.state == PORT_NETPLAY_LOADING) {
        snprintf(out, room, "%s%s   %u.%u s",
                 stats.state == PORT_NETPLAY_LOADING
                     ? "Loading: waiting for the other player"
                     : "Waiting for the other player",
                 stats.pads > 2 ? "s" : "", stats.waited_ms / MS_PER_SECOND,
                 stats.waited_ms % MS_PER_SECOND / (MS_PER_SECOND / 10));
        return COLOR_WAIT;
    }
    if (stats.pads > 2) {
        /* four players: this PC's, and the worst way's ping */
        snprintf(
            out, room,
            "Online: player %d%s of 4   |   %s   |   ping %u ms   |   "
            "rollback %u   |   delay %u",
            stats.pad + 1,
            stats.local_mask == 0x5U   ? " and 3"
            : stats.local_mask == 0xAU ? " and 4"
                                       : "",
            port_GetSessionPath(), stats.ping_ms, stats.rollback, stats.delay);
        return COLOR_TEXT;
    }
    snprintf(out, room,
             "Online: player %d   |   %s   |   ping %u ms   |   rollback %u   "
             "|   delay %u",
             stats.pad + 1, port_GetSessionPath(), stats.ping_ms,
             stats.rollback, stats.delay);
    return COLOR_TEXT;
}

/* The connection's mark at the top middle of the hud frame (docs/UI.md,
 * 7.7): in play, four bars of its quality, the player's tag and the
 * ping; a wait, a resync, a leaving or a replay's line, one line of
 * words in the same strip, until it clears. */
#define MARK_BARS 4
#define MARK_BAR_W 6 /* a bar's width and the gap after it, reference */
#define MARK_BAR_GAP 3
#define MARK_BAR_H 22 /* the tallest bar */
#define MARK_PAD_X 18 /* the strip's room inside its ends */
#define MARK_PAD_Y 10
#define MARK_GAP 14   /* between the bars, the tag and the ping */
#define MARK_WORDS 48 /* the tag's, the ping's and the details' words */
/* the ping a bar fewer is shown past, each, and the last's colour */
static const u32 g_mark_ping_steps[MARK_BARS - 1] = {60, 100, 160};

/* How many bars a ping is worth, of MARK_BARS (sdl_window.h). */
s32 port_NetBars(u32 ping_ms) {
    s32 bars = MARK_BARS;
    s32 i;

    for (i = 0; i < MARK_BARS - 1; i++) {
        bars -= ping_ms > g_mark_ping_steps[i];
    }
    return bars;
}

void port_DrawNetLine(void) {
    char words[LINE_BYTES];
    char ping[MARK_WORDS];
    char tag[MARK_WORDS];
    char details[MARK_WORDS];
    u32 color = port_NetWords(words, sizeof(words));
    PortNetplayStats stats;
    PortUiFrame ui;
    PortUiCanvas canvas;
    const PortRect *hud;
    s32 is_mark;
    s32 bars = 0;
    s32 pad_x;
    s32 pad_y;
    s32 gap;
    s32 text_w;
    s32 w;
    s32 h;
    s32 x;
    s32 i;

    /* the router's lease asked again when half of it has gone */
    port_PortMapTick(SDL_GetTicks());
    if (words[0] == 0 || !port_NetFont()) {
        return;
    }
    port_GetNetplayStats(&stats);
    port_UiFrameNow(&ui);
    hud = &ui.frame[PORT_UI_HUD];
    canvas.ui = &ui;
    canvas.frame = PORT_UI_HUD;
    /* in play and nothing to say: the mark alone */
    is_mark = stats.is_on && !stats.watching && color == COLOR_TEXT &&
              stats.state == PORT_NETPLAY_PLAYING;
    pad_x = port_UiCanvasPx(&canvas, MARK_PAD_X);
    pad_y = port_UiCanvasPx(&canvas, MARK_PAD_Y);
    gap = port_UiCanvasPx(&canvas, MARK_GAP);
    h = port_UiTextAscent(&canvas, PORT_UI_TYPE_SMALL) + 2 * pad_y +
        port_UiCanvasPx(&canvas, MARK_PAD_Y);
    if (is_mark) {
        bars = port_NetBars(stats.ping_ms);
        snprintf(tag, sizeof(tag), "%dP", stats.pad + 1);
        snprintf(ping, sizeof(ping), "%u ms", stats.ping_ms);
        details[0] = 0;
        if (g_port_settings.is_net_details ||
            (port_GetHeldButtons(&g_port_settings, 0) &
             port_FindPadButton("select")) != 0) {
            /* the delay and the rollback, while Select is held */
            snprintf(details, sizeof(details), "delay %u   rollback %u",
                     stats.delay, stats.rollback);
        }
        text_w =
            MARK_BARS * port_UiCanvasPx(&canvas, MARK_BAR_W + MARK_BAR_GAP) +
            gap + port_UiTextWidth(&canvas, tag, PORT_UI_TYPE_SMALL) + gap +
            port_UiTextWidth(&canvas, ping, PORT_UI_TYPE_SMALL);
        if (details[0] != 0) {
            text_w +=
                gap + port_UiTextWidth(&canvas, details, PORT_UI_TYPE_SMALL);
        }
    } else {
        text_w = port_UiTextWidth(&canvas, words, PORT_UI_TYPE_SMALL);
    }
    w = text_w + 2 * pad_x;
    w = w < hud->w ? w : hud->w;
    if (w <= 0 || h <= 0 || !port_NetRoom(w, h)) {
        return;
    }
    canvas.pixels = g_net.pixels;
    canvas.w = w;
    canvas.h = h;
    port_UiClear(&canvas);
    {
        PortRect strip = {0, 0, w, h};

        port_UiPanel(&canvas, &strip, PORT_UI_PANEL_STRIP);
    }
    x = pad_x;
    if (is_mark) {
        s32 baseline = (h + port_UiTextAscent(&canvas, PORT_UI_TYPE_SMALL)) / 2;
        s32 bar_w = port_UiCanvasPx(&canvas, MARK_BAR_W);
        s32 step = port_UiCanvasPx(&canvas, MARK_BAR_W + MARK_BAR_GAP);
        s32 tallest = port_UiCanvasPx(&canvas, MARK_BAR_H);
        u32 lit = bars >= 3   ? PORT_UI_GOOD
                  : bars == 2 ? PORT_UI_WARN
                              : PORT_UI_SEAL;

        for (i = 0; i < MARK_BARS; i++) {
            s32 bar_h = tallest * (i + 1) / MARK_BARS;

            port_UiFill(&canvas, x + i * step, baseline - bar_h, bar_w, bar_h,
                        i < bars ? lit : PORT_UI_DIM);
        }
        x += MARK_BARS * step + gap;
        x += port_UiText(&canvas, x, baseline, tag, PORT_UI_TYPE_SMALL,
                         stats.pad == 0 ? PORT_UI_SIDE_1 : PORT_UI_SIDE_2) +
             gap;
        x += port_UiText(
                 &canvas, x, baseline, ping, PORT_UI_TYPE_SMALL, PORT_UI_GRAY) +
             gap;
        if (details[0] != 0) {
            port_UiText(
                &canvas, x, baseline, details, PORT_UI_TYPE_SMALL, PORT_UI_DIM);
        }
    } else {
        port_UiText(&canvas, x,
                    (h + port_UiTextAscent(&canvas, PORT_UI_TYPE_SMALL)) / 2,
                    words, PORT_UI_TYPE_SMALL,
                    color == COLOR_TEXT ? PORT_UI_WHITE : PORT_UI_WARN);
    }
    port_LayPixels(g_net.pixels, w, h, hud->x + (hud->w - w) / 2, hud->y);
}

/* `text` drawn into the panel's pixels in lines no wider than `width`,
 * broken between words, from `y` down by `step`: the lines drawn, at
 * most `most`. With no `pixels`, only counted. */
static s32 port_NetDrawWrapped(
    u32 *pixels, s32 w, s32 h, s32 x, s32 y, s32 step, s32 width, s32 most,
    const char *text, u32 color) {
    char line[LINE_BYTES];
    s32 lines = 0;

    while (*text != 0 && lines < most) {
        s32 length = 0;
        s32 fits = 0;

        while (*text == ' ') {
            text++;
        }
        /* the most words that fit */
        for (;;) {
            s32 end = length;

            while (text[end] != 0 && text[end] != ' ' &&
                   end + 1 < (s32)sizeof(line)) {
                end++;
            }
            memcpy(line, text, (size_t)end);
            line[end] = 0;
            if (fits != 0 && port_FontMeasure(line) > width) {
                break;
            }
            fits = end;
            if (text[end] == 0 || end + 1 >= (s32)sizeof(line)) {
                break;
            }
            length = end + 1;
        }
        if (fits == 0) {
            break;
        }
        memcpy(line, text, (size_t)fits);
        line[fits] = 0;
        if (pixels != NULL) {
            port_FontDraw(pixels, w, h, x, y + lines * step + port_FontAscent(),
                          line, color);
        }
        lines++;
        text += fits;
    }
    return lines;
}

/* The panel of the session's set-up, before the game has a picture: a
 * title, what is being done (or what went wrong), and a last line. */
static void port_NetPanelOf(
    const char *title, const char *status, u32 status_color, const char *last) {
    PortTextStyle heading;
    PortRect place;
    s32 window_w = 0;
    s32 window_h = 0;
    s32 line;
    s32 small;
    s32 pad;
    s32 lines;
    s32 i;

    port_GetWindowSize(&window_w, &window_h);
    if (window_w <= 0 || window_h <= 0 || !port_NetFont()) {
        return;
    }
    line = window_h / LINE_PART * 2;
    if (line < LINE_LEAST) {
        line = LINE_LEAST;
    }
    pad = line / 2;
    small = line * 3 / 4;
    place.w = line * 26 < window_w - 2 * pad ? line * 26 : window_w - 2 * pad;
    if (place.w <= 2 * pad) {
        return;
    }
    port_FontSetSize(line * LETTER_PERCENT / PERCENT * 3 / 4);
    lines = port_NetDrawWrapped(NULL, 0, 0, 0, 0, small, place.w - 2 * pad,
                                PANEL_LINES_MAX, status, status_color);
    if (lines == 0) {
        lines = 1;
    }
    place.h = 2 * pad + line + lines * small + small + pad / 2;
    place.x = (window_w - place.w) / 2;
    place.y = (window_h - place.h) / 2;
    if (!port_NetRoom(place.w, place.h)) {
        return;
    }
    for (i = 0; i < place.w * place.h; i++) {
        g_net.pixels[i] = COLOR_PANEL;
    }
    port_FillRect(g_net.pixels, place.w, place.h, 0, 0, place.w, 2, COLOR_EDGE);
    port_FillRect(
        g_net.pixels, place.w, place.h, 0, place.h - 2, place.w, 2, COLOR_EDGE);
    memset(&heading, 0, sizeof(heading));
    heading.face = PORT_FACE_BOLD;
    heading.size = line * LETTER_PERCENT / PERCENT;
    heading.color = COLOR_TITLE;
    port_TextDraw(g_net.pixels, place.w, place.h, pad,
                  pad + port_TextAscent(&heading), title, &heading);
    port_FontSetSize(line * LETTER_PERCENT / PERCENT * 3 / 4);
    port_NetDrawWrapped(
        g_net.pixels, place.w, place.h, pad, pad + line, small,
        place.w - 2 * pad, PANEL_LINES_MAX, status, status_color);
    port_FontDraw(g_net.pixels, place.w, place.h, pad,
                  pad + line + lines * small + pad / 2 + port_FontAscent(),
                  last, COLOR_DIM);
    port_ShowMenu(port_GetBlankCount(), g_net.pixels, &place, NULL);
}

static void port_NetPanel(const char *status) {
    port_NetPanelOf("ReBushido: playing online", status, COLOR_TEXT,
                    "Close the window to give up");
}

/* The session could not be set up (port_net.h): what went wrong, on the
 * screen until a key says it has been read (or the window is closed);
 * then the program ends, as it does with no window. */
static void port_NetFail(const char *why) {
    u32 shown_at = SDL_GetTicks();

    port_Note("netplay: could not play online: %s", why);
    for (;;) {
        const Uint8 *keys;
        u32 now = SDL_GetTicks();

        port_PollWindow();
        port_NetPanelOf("Could not play online", why, COLOR_WAIT,
                        "Enter or Escape: close   (the log has it too)");
        keys = SDL_GetKeyboardState(NULL);
        if (now - shown_at > FAIL_LEAST_MS &&
            (keys[SDL_SCANCODE_RETURN] || keys[SDL_SCANCODE_ESCAPE] ||
             keys[SDL_SCANCODE_SPACE] || keys[SDL_SCANCODE_KP_ENTER])) {
            break;
        }
        if (now - shown_at > FAIL_MOST_MS) {
            break;
        }
        SDL_Delay(WAIT_DRAW_MS);
    }
}

/* Netplay waits on the network (port_net.h): the window's events read,
 * and its picture shown again with what is waited for, now and then. */
static void port_NetWait(const char *status) {
    PortNetplayStats stats;
    u32 now = SDL_GetTicks();

    /* (the first at once: SDL's ticks start with the window, which a
     * session begun from the command line opens here, before its meeting
     * at the lobby, relay.c) */
    if (g_net.drawn_at != 0 && now - g_net.drawn_at < WAIT_DRAW_MS) {
        return;
    }
    g_net.drawn_at = now;
    port_PollWindow();
    port_GetNetplayStats(&stats);
    if (stats.is_on) {
        port_ShowStill();
        return;
    }
    if (strcmp(status, g_net.status) != 0) {
        snprintf(g_net.status, sizeof(g_net.status), "%s", status);
        port_Note("netplay: %s", status);
    }
    port_NetPanel(status);
}

static void port_NetRerun(s32 begins, u32 blanks) {
    if (begins) {
        port_SoundRerunBegins(blanks);
    } else {
        port_SoundRerunEnds();
    }
}

void port_StartNetWindow(void) {
    g_port_net_hold_hook = port_HoldPace;
    g_port_net_wait_hook = port_NetWait;
    g_port_net_fail_hook = port_NetFail;
    g_port_net_rerun_hook = port_NetRerun;
    g_port_rerun_sound_hook = port_SoundRerun;
    /* a player whose partner goes is not thrown out of the game */
    port_SetNetplayGoesOnAlone(TRUE);
}
