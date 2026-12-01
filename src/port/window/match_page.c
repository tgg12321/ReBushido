/* The native port's window: the match rules laid over the game's picture
 * (window.h; include/port_match.h; docs/PLAYING.md, "Match rules"). On
 * the select screen, before the first grid, the rule's page; while a
 * crew is picked, a strip of the crews at the foot. Over a fight of a
 * match, light: each side's lives (Stock), wins (First to N) or crew's
 * fighters left (Crew) as small pips by its label, where the game's own
 * count of wins stands. After a fight of a match, in place of the game's
 * menu, a card: the fight's outcome and the score (the crews in full, and
 * the wounds a winner takes on), or the match's winner. Drawn
 * at the window's own resolution in the port's typeface, as the stage
 * pages' panel is (stage_page.c), none of it in the game's video memory;
 * everything it shows it reads of the game's state (src/port/match.c),
 * which the game's step alone writes. */
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "menu.h"
#include "port_match.h"
#include "port_cpu.h"
#include "port_duo.h"
#include "port_weapons.h"
#include "sdl_window.h"
#include "ui_draw.h"
#include "ui_style.h"

/* The game's screen, whose places these are given in: 640 by 240, shown
 * 4:3, so that a unit across is half a unit down. */
#define GAME_W 640
#define GAME_H 240
/* versus the CPU (FightMode's FIGHT_MODE_VSCPU), whose second side is the
 * CPU */
#define MODE_VSCPU 1

/* The colours, 0xAARRGGBB, the stage pages' own. */
#define COLOR_PANEL 0xE80E121EU
#define COLOR_STRIP 0xB00E121EU
#define COLOR_EDGE 0xFF6A5530U
#define COLOR_GOLD 0xFFE6C877U
#define COLOR_TEXT 0xFFEDEDF2U
#define COLOR_DIM 0xFF8E96AAU
#define COLOR_LOST 0xFF4A5268U
/* a Crew's fallen fighter, and the line through his name */
#define COLOR_OUT 0xFF6A7288U
#define COLOR_STRUCK 0xFFB04A40U
/* each side's colour: the first's warm, the second's cool */
#define COLOR_SIDE_1 0xFFE8A05AU
#define COLOR_SIDE_2 0xFF7AB4F0U

/* The card after a fight: in the middle of the screen. */
#define CARD_X 150
#define CARD_Y 66
#define CARD_W 340
#define CARD_H 100
#define CARD_TITLE 87
#define CARD_SCORE 129
#define CARD_NAMES 110
#define CARD_PIPS 145
#define CARD_LINE 160
#define CARD_PIP 16
#define CARD_PIP_R 3
#define CARD_SIDE 90 /* each side's name and score from the middle */

#define SIZE_HUD 9
#define SIZE_TITLE 14
#define SIZE_SCORE 22
#define SIZE_NAME 10
#define SIZE_LINE 10

/* What a look is drawn into: its pixels, where they go in the area, and
 * what they were drawn for. */
typedef struct {
    s32 drawn;
    s32 area_w;
    s32 area_h;
    s32 key; /* what the pixels were drawn for (port_MatchKey) */
    u32 *pixels;
    u32 room;
    PortRect box;
    s32 font_ok;
} MatchCanvas;

/* The match's own looks; two on two's tags and band have canvases of
 * their own (below), drawn by the same hand through `g_canvas`. */
static MatchCanvas g_match_page;
static MatchCanvas *g_canvas = &g_match_page;

/* The match as the step last left it (port_MatchPageTake): the strip
 * drawn beside a running step is one frame's, not half of two. */
static PortMatch g_seen_match;

/* ... and each side's fighter, from the game's state then too */
static s32 g_seen_roster[2];

void port_MatchPageTake(void) {
    PortGameState state;

    g_seen_match = g_port_match;
    port_ReadGameState(&state);
    g_seen_roster[0] = state.roster[0];
    g_seen_roster[1] = state.roster[1];
}

void port_MatchRuleName(char *out, s32 room, s32 rule, s32 count) {
    if (rule == PORT_MATCH_STOCK) {
        snprintf(out, (size_t)room, "Stock %d", (int)count);
    } else if (rule == PORT_MATCH_FIRST_TO) {
        snprintf(out, (size_t)room, "First to %d", (int)count);
    } else if (rule == PORT_MATCH_CREW) {
        snprintf(out, (size_t)room, "Crew %d", (int)count);
    } else {
        snprintf(out, (size_t)room, "Single fight");
    }
}

/* ---- places and shapes ---- */

static s32 port_MatchX(s32 x) {
    return x * g_canvas->area_w / GAME_W - g_canvas->box.x;
}

static s32 port_MatchY(s32 y) {
    return y * g_canvas->area_h / GAME_H - g_canvas->box.y;
}

static s32 port_MatchSize(s32 lines) {
    s32 size = lines * g_canvas->area_h / GAME_H;

    return size < 6 ? 6 : size;
}

static void port_MatchRect(s32 x, s32 y, s32 w, s32 h, u32 color) {
    s32 x0 = port_MatchX(x);
    s32 y0 = port_MatchY(y);

    port_FillRect(g_canvas->pixels, g_canvas->box.w, g_canvas->box.h, x0, y0,
                  port_MatchX(x + w) - x0, port_MatchY(y + h) - y0, color);
}

static void port_MatchFrame(s32 x, s32 y, s32 w, s32 h, u32 color) {
    s32 x0 = port_MatchX(x);
    s32 y0 = port_MatchY(y);
    s32 x1 = port_MatchX(x + w);
    s32 y1 = port_MatchY(y + h);
    s32 line = g_canvas->area_h >= 960 ? 2 : 1;
    u32 *p = g_canvas->pixels;
    s32 bw = g_canvas->box.w;
    s32 bh = g_canvas->box.h;

    port_FillRect(p, bw, bh, x0, y0, x1 - x0, line, color);
    port_FillRect(p, bw, bh, x0, y1 - line, x1 - x0, line, color);
    port_FillRect(p, bw, bh, x0, y0, line, y1 - y0, color);
    port_FillRect(p, bw, bh, x1 - line, y0, line, y1 - y0, color);
}

static void port_MatchStyle(
    PortTextStyle *style, s32 lines, s32 face, u32 color) {
    memset(style, 0, sizeof(*style));
    style->face = face;
    style->size = port_MatchSize(lines);
    style->color = color;
    style->shadow = 0xC0000000U;
    style->shadow_px = style->size >= 24 ? 2 : 1;
}

/* A text centred on `x` (or from it, or ending at it), its baseline at
 * `y`, in the game's places. */
static void port_MatchText(
    s32 x, s32 y, s32 lines, s32 face, const char *text, u32 color, s32 align) {
    PortTextStyle style;
    s32 px = port_MatchX(x);

    port_MatchStyle(&style, lines, face, color);
    if (align == 0) {
        px -= port_TextMeasure(text, &style) / 2;
    } else if (align > 0) {
        px -= port_TextMeasure(text, &style);
    }
    port_TextDraw(g_canvas->pixels, g_canvas->box.w, g_canvas->box.h, px,
                  port_MatchY(y), text, &style);
}

/* ---- the two looks ---- */

/* What each side has to show: its lives, or its wins. */
static s32 port_MatchHas(const PortMatch *match, s32 side) {
    return match->rule == PORT_MATCH_STOCK || match->rule == PORT_MATCH_CREW
               ? match->lives[side]
               : match->wins[side];
}

/* Over a fight of a match, light (the owner, 2026-11-20: "keep the gui
 * very light for actually in battle"): each side's lives, wins or crew's
 * fighters left as small pips by its label, where the game's own count
 * of wins stands (hud.c, COUNTER_LEFT_X and COUNTER_RIGHT_X), no names
 * and no rule; under the game's count of opponents versus the CPU. The
 * cards between fights say the rest. */
#define LIGHT_Y 24
#define LIGHT_Y_CPU 44
#define LIGHT_H 11
#define LIGHT_LEFT 72
#define LIGHT_RIGHT 568
#define LIGHT_LABEL 18 /* the label's room before the pips */
#define LIGHT_PIP 9
#define LIGHT_PIP_R 2
#define LIGHT_AREA_X (LIGHT_LEFT - 4)
#define LIGHT_AREA_W (LIGHT_RIGHT - LIGHT_LEFT + 8)
#define COLOR_LIGHT 0x700E121EU

/* The wounds a fight's winner takes into the next, in a few words, or
 * nothing ("" when he is unhurt). */
static void port_MatchWoundWords(
    char *out, s32 room, const PortMatch *match, s32 side) {
    const s8 *wounds = match->wounds[side];
    const char *parts[PORT_WOUNDS];
    s32 n = 0;
    s32 i;

    out[0] = 0;
    if (!match->wounds_kept[side]) {
        return;
    }
    if (wounds[PORT_WOUND_LEGS] > 0) {
        parts[n++] = "leg";
    }
    if (wounds[PORT_WOUND_ARM] > 0) {
        parts[n++] = "sword arm";
    }
    if (!wounds[PORT_WOUND_OFF_ARM_OK]) {
        parts[n++] = "off arm";
    }
    if (wounds[PORT_WOUND_BODY] > 0) {
        parts[n++] = "body";
    }
    for (i = 0; i < n; i++) {
        size_t used = strlen(out);

        snprintf(out + used, (size_t)room - used, "%s%s", i == 0 ? "" : ", ",
                 parts[i]);
    }
}

/* ---- Crew: the crews' names ---- */

/* A text cut to `width` of the game's places, a dot where it was cut. */
static void port_MatchFit(
    char *out, s32 room, const char *text, s32 lines, s32 face, s32 width) {
    PortTextStyle style;
    s32 most = port_MatchX(width) - port_MatchX(0);
    s32 length;

    port_MatchStyle(&style, lines, face, 0);
    snprintf(out, (size_t)room, "%s", text);
    length = (s32)strlen(out);
    while (length > 1 && port_TextMeasure(out, &style) > most) {
        length--;
        out[length - 1] = '.';
        out[length] = 0;
    }
}

/* A place of a crew and how it stands: out (its fighter has fallen), in
 * play, or waiting. */
enum { CREW_OUT, CREW_IN_PLAY, CREW_WAITING };

static s32 port_MatchCrewStand(const PortMatch *match, s32 side, s32 place) {
    s32 lost = match->count - match->lives[side];

    return place < lost    ? CREW_OUT
           : place == lost ? CREW_IN_PLAY
                           : CREW_WAITING;
}

/* A crew's place as a name in a slot `width` wide: left from `x`, or
 * right to it (`align` 1); a fallen one dimmed and struck through, the
 * one in play in the side's colour. */
static void port_MatchCrewSlot(const PortMatch *match, s32 side, s32 place,
                               s32 x, s32 y, s32 width, s32 lines, s32 align) {
    char name[24];
    s32 stand = port_MatchCrewStand(match, side, place);
    u32 side_color = side == 0 ? COLOR_SIDE_1 : COLOR_SIDE_2;
    u32 color = stand == CREW_OUT       ? COLOR_OUT
                : stand == CREW_IN_PLAY ? side_color
                                        : COLOR_TEXT;
    s32 face = stand == CREW_IN_PLAY ? PORT_FACE_BOLD : PORT_FACE_TEXT;
    PortTextStyle style;
    s32 w;

    port_MatchFit(name, sizeof(name),
                  port_MatchCrewName(match->crew[side][place].fighter), lines,
                  face, width);
    port_MatchText(x, y, lines, face, name, color, align < 0 ? -1 : align);
    if (stand == CREW_OUT) {
        port_MatchStyle(&style, lines, face, color);
        w = port_TextMeasure(name, &style) * GAME_W / g_canvas->area_w;
        port_MatchRect(
            align > 0 ? x - w : x, y - (lines + 2) / 4, w, 1, COLOR_STRUCK);
    }
}

/* The strip over the select screen's foot and the pick's rows: names to
 * a row, two rows for a crew of more than five. */
#define CREW_HUD_X 16
#define CREW_HUD_W 608
#define CREW_HUD_SIDE 280 /* each side's names, from its end inwards */
#define CREW_SIZE_NAME 7

static s32 port_MatchCrewRows(s32 count) { return count > 5 ? 2 : 1; }

/* The card after a fight of a Crew match: each crew as a column of its
 * places, fallen, in play or waiting, and what the fight came to. */
#define CREW_CARD_X 120
#define CREW_CARD_W 400
#define CREW_CARD_Y 28
#define CREW_CARD_TITLE 21 /* from the card's top */
#define CREW_CARD_NAMES 38
#define CREW_CARD_FIRST 52
#define CREW_CARD_ROW 12
#define CREW_CARD_SIDE 100 /* each column's middle from the screen's */

static s32 port_MatchCrewCardH(const PortMatch *match) {
    return CREW_CARD_FIRST + (match->count - 1) * CREW_CARD_ROW + 42;
}

static void port_MatchCrewCard(const PortMatch *match) {
    char rule[24];
    char line[96];
    char name[48];
    s32 is_cpu = match->mode == MODE_VSCPU;
    const char *names[2] = {"Player 1", is_cpu ? "CPU" : "Player 2"};
    s32 h = port_MatchCrewCardH(match);
    s32 bottom = CREW_CARD_Y + h - 10;
    s32 side;
    s32 place;

    {
        /* the panel in the one look (docs/UI.md, "Panels") */
        PortUiFrame ui;
        PortUiCanvas canvas;
        PortRect box;

        port_UiFrameNow(&ui);
        canvas.pixels = g_canvas->pixels;
        canvas.w = g_canvas->box.w;
        canvas.h = g_canvas->box.h;
        canvas.ui = &ui;
        canvas.frame = PORT_UI_PAGE;
        box.x = port_MatchX(CREW_CARD_X);
        box.y = port_MatchY(CREW_CARD_Y);
        box.w = port_MatchX(CREW_CARD_X + CREW_CARD_W) - box.x;
        box.h = port_MatchY(CREW_CARD_Y + h) - box.y;
        port_UiPanel(&canvas, &box, PORT_UI_PANEL_CARD);
    }
    port_MatchRuleName(rule, sizeof(rule), match->rule, match->count);
    if (match->card == PORT_MATCH_CARD_RESULT) {
        snprintf(line, sizeof(line), "%s: the match", rule);
    } else {
        snprintf(line, sizeof(line), "%s: fight %d", rule, (int)match->fights);
    }
    port_MatchText(GAME_W / 2, CREW_CARD_Y + CREW_CARD_TITLE, SIZE_TITLE,
                   PORT_FACE_TITLE, line, COLOR_GOLD, 0);
    port_MatchRect(CREW_CARD_X + 20, CREW_CARD_Y + CREW_CARD_TITLE + 5,
                   CREW_CARD_W - 40, 1, PORT_UI_GOLD_LINE);
    for (side = 0; side < 2; side++) {
        s32 x = GAME_W / 2 + (side == 0 ? -CREW_CARD_SIDE : CREW_CARD_SIDE);
        u32 color = side == 0 ? COLOR_SIDE_1 : COLOR_SIDE_2;

        snprintf(line, sizeof(line), "%s  %d left", names[side],
                 (int)match->lives[side]);
        port_MatchText(x, CREW_CARD_Y + CREW_CARD_NAMES, SIZE_NAME,
                       PORT_FACE_BOLD, line, color, 0);
        for (place = 0; place < match->count; place++) {
            s32 y = CREW_CARD_Y + CREW_CARD_FIRST + place * CREW_CARD_ROW;
            s32 stand = port_MatchCrewStand(match, side, place);

            port_MatchCrewSlot(
                match, side, place, x - 80, y, 90, SIZE_LINE, -1);
            port_MatchFit(name, sizeof(name),
                          port_NameWeapon(match->crew[side][place].weapon),
                          SIZE_LINE - 1, PORT_FACE_TEXT, 60);
            port_MatchText(x + 80, y, SIZE_LINE - 1, PORT_FACE_TEXT, name,
                           stand == CREW_OUT ? COLOR_LOST : COLOR_DIM, 1);
        }
    }
    if (match->card == PORT_MATCH_CARD_RESULT) {
        if (match->winner == PORT_MATCH_DRAWN) {
            snprintf(line, sizeof(line), "Both crews are out: a drawn match");
        } else {
            snprintf(line, sizeof(line), "%s's crew wins the match",
                     names[match->winner != 0]);
        }
        port_MatchText(GAME_W / 2, bottom, SIZE_LINE + 2, PORT_FACE_BOLD, line,
                       match->winner == PORT_MATCH_DRAWN ? COLOR_TEXT
                       : match->winner == 0              ? COLOR_SIDE_1
                                                         : COLOR_SIDE_2,
                       0);
        return;
    }
    if (match->last == PORT_MATCH_DRAW) {
        snprintf(line, sizeof(line), "Both fell: a fighter from each crew");
    } else {
        s32 loser = match->last == PORT_MATCH_WON_P1;
        s32 next = match->count - match->lives[loser];

        char wounds[48];

        snprintf(
            line, sizeof(line), "%s takes the fight. %s comes in",
            names[!loser],
            port_MatchCrewName(
                match->crew[loser][next < match->count ? next : 0].fighter));
        port_MatchWoundWords(wounds, sizeof(wounds), match, !loser);
        if (wounds[0] != 0) {
            char stays[96];

            snprintf(
                stays, sizeof(stays), "%s stays, wounded: %s",
                port_MatchCrewName(
                    match->crew[!loser][match->count - match->lives[!loser]]
                        .fighter),
                wounds);
            port_MatchText(GAME_W / 2, bottom - 12, SIZE_LINE - 1,
                           PORT_FACE_TEXT, stays, COLOR_STRUCK, 0);
        }
    }
    port_MatchText(
        GAME_W / 2, bottom, SIZE_LINE, PORT_FACE_TEXT, line, COLOR_TEXT, 0);
}

/* The strip over the select screen while a Crew match's later places are
 * picked: each crew so far, the place being picked marked. */
#define CREW_PICK_Y 202
#define CREW_PICK_H 36
/* And over the grid, a name a crew already has, greyed and tagged with
 * its side: the grid's names (select.c, GRID_COL_X, GRID_ROW_PITCH and
 * PANEL_Y) stand from these places, measured on the screen. */
#define PICK_AREA_Y 120
#define GRID_NAME_X 98
#define GRID_NAME_Y 128
#define GRID_NAME_W 80
#define GRID_NAME_H 12
#define GRID_NAME_PITCH 16
#define GRID_NAME_COLS 4
#define GRID_NAME_ROWS 5
#define COLOR_GREYED 0xC8D6CFC2U

static s32 port_MatchGridX(s32 col) { return col * 116 + (col >> 1) * 20; }

static void port_MatchCrewGrid(void) {
    s32 row;
    s32 col;

    for (row = 0; row < GRID_NAME_ROWS; row++) {
        for (col = 0; col < GRID_NAME_COLS; col++) {
            s32 marks = port_MatchCrewMarks(row, col);
            s32 x = GRID_NAME_X + port_MatchGridX(col);
            s32 y = GRID_NAME_Y + row * GRID_NAME_PITCH;
            s32 side;

            if (marks == 0) {
                continue;
            }
            port_MatchRect(x, y, GRID_NAME_W, GRID_NAME_H, COLOR_GREYED);
            for (side = 0; side < 2; side++) {
                if (marks & (1 << side)) {
                    port_MatchText(
                        x + GRID_NAME_W - 14 + side * 12, y + GRID_NAME_H - 2,
                        SIZE_HUD - 2, PORT_FACE_BOLD, side == 0 ? "1P" : "2P",
                        side == 0 ? COLOR_SIDE_1 : COLOR_SIDE_2, 1);
                }
            }
        }
    }
}

static void port_MatchCrewPick(const PortMatch *match) {
    char line[48];
    char name[32];
    s32 count = match->crew_size;
    s32 rows = port_MatchCrewRows(count);
    s32 per_row = count > 0 ? (count + rows - 1) / rows : 1;
    s32 slot = CREW_HUD_SIDE / per_row;
    s32 right = CREW_HUD_X + CREW_HUD_W - 6;
    s32 side;
    s32 place;

    port_MatchCrewGrid();
    port_MatchRect(
        CREW_HUD_X, CREW_PICK_Y, CREW_HUD_W, CREW_PICK_H, COLOR_PANEL);
    port_MatchFrame(
        CREW_HUD_X, CREW_PICK_Y, CREW_HUD_W, CREW_PICK_H, COLOR_EDGE);
    /* two on two's teams (port_duo.h): each side's first, then his
     * partner, whom the third and fourth pads pick where they play */
    s32 teams = match->page_rule != PORT_MATCH_CREW;
    s32 pads = teams && match->page_teams == PORT_TEAMS_TWO_PADS &&
               match->crew_picked > 0;

    if (teams) {
        snprintf(
            line, sizeof(line), "Two on two: %s",
            match->crew_picked == 0 ? "pick the fighter" : "pick the partner");
    } else {
        snprintf(line, sizeof(line), "Crew %d: pick %d of %d", (int)count,
                 (int)match->crew_picked + 1, (int)count);
    }
    port_MatchText(GAME_W / 2, CREW_PICK_Y + 11, SIZE_HUD, PORT_FACE_BOLD, line,
                   COLOR_GOLD, 0);
    port_MatchText(CREW_HUD_X + 6, CREW_PICK_Y + 11, SIZE_HUD - 1,
                   PORT_FACE_BOLD, pads ? "3P" : "1P", COLOR_SIDE_1, -1);
    port_MatchText(
        right, CREW_PICK_Y + 11, SIZE_HUD - 1, PORT_FACE_BOLD,
        match->crew_sides > 1 ? (pads ? "4P" : "2P") : "CPU", COLOR_SIDE_2, 1);
    if (match->crew_sides < 2) {
        port_MatchText(
            right - 30, CREW_PICK_Y + 11, SIZE_HUD - 1, PORT_FACE_TEXT,
            teams ? "its partner drawn at random"
                  : "drawn at random, led by the opponent",
            COLOR_DIM, 1);
    }
    for (side = 0; side < match->crew_sides && side < 2; side++) {
        u32 color = side == 0 ? COLOR_SIDE_1 : COLOR_SIDE_2;
        s32 align = side == 0 ? -1 : 1;

        for (place = 0; place < count; place++) {
            s32 col = place % per_row;
            s32 x =
                side == 0 ? CREW_HUD_X + 6 + col * slot : right - col * slot;
            /* a row of names, the weapons under them; a crew of more
             * than five two rows of names alone */
            s32 y = CREW_PICK_Y + 23 + (place / per_row) * 9;

            if (place < match->crew_picked) {
                port_MatchFit(
                    name, sizeof(name),
                    port_MatchCrewName(match->crew[side][place].fighter),
                    CREW_SIZE_NAME + 1, PORT_FACE_BOLD, slot - 4);
                port_MatchText(x, y, CREW_SIZE_NAME + 1, PORT_FACE_BOLD, name,
                               color, align);
                if (rows > 1) {
                    continue;
                }
                port_MatchFit(name, sizeof(name),
                              port_NameWeapon(match->crew[side][place].weapon),
                              CREW_SIZE_NAME, PORT_FACE_TEXT, slot - 4);
                port_MatchText(x, CREW_PICK_Y + 32, CREW_SIZE_NAME,
                               PORT_FACE_TEXT, name, COLOR_DIM, align);
            } else {
                snprintf(name, sizeof(name), "%d", (int)place + 1);
                port_MatchText(
                    x, y, CREW_SIZE_NAME + 1, PORT_FACE_BOLD, name,
                    place == match->crew_picked ? COLOR_GOLD : COLOR_LOST,
                    align);
            }
        }
    }
}

/* ---- the rule's page, before the first select ---- */

/* in reference pixels of the page frame (docs/UI.md, 7.10): the panel's
 * width at most and its margin, a row's pitch and the gap under its band,
 * the gap over the words and their lines' pitch, the title's room over the
 * panel and its baseline over it, the prompts' room under it and their
 * gap */
#define RULE_UI_W 1100
#define RULE_UI_PAD 40
#define RULE_UI_PITCH 56
#define RULE_UI_ROW_GAP 8
#define RULE_UI_WORDS_GAP 28
#define RULE_UI_LINE 40
#define RULE_UI_TITLE_ROOM 100
#define RULE_UI_TITLE_UP 22
#define RULE_UI_BAR_ROOM 64
#define RULE_UI_BAR_GAP 12
/* the words' lines under the rows: two of the rule's or the CPU's, one of
 * two on two's, one of the host's */
#define RULE_UI_LINES 4

static const char * const g_match_rule_words[PORT_MATCH_RULES][2] = {
    {"One fight, as the original game plays it.", ""},
    {"Each side has a number of lives; a fight lost takes one.",
     "The winner keeps his wounds into the next fight."},
    {"Fights until a side has won the number.", "Every fight starts unhurt."},
    {"Each side picks a crew of different fighters: its lives.",
     "The winner stays, wounds and all; the loser's next comes in."},
};

/* The CPU's levels (port_cpu.h, PORT_CPU_...): their names on the page,
 * and two lines of each. */
static const char * const g_match_cpu_words[PORT_CPU_LEVELS + 1][3] = {
    {"Original", "The original game's CPU, as it plays.",
     "It sees an attack the frame it begins and knows its guard."},
    {"Novice", "Sees what a player sees, and answers slowly.",
     "Unsure of the distance; often guesses its guard wrong."},
    {"Adept", "Sees what a player sees; keeps its distance better.",
     "Learns which of its attacks land, and punishes misses."},
    {"Veteran", "Sees what a player sees; quick, sure of its guards.",
     "Reads how readily you strike, and comes in on the patient."},
    {"Master", "Sees what a player sees, a quick player's reaction.",
     "Draws a hasty opponent out and punishes every opening."},
};

/* ---- what the window asks ---- */

/* What is shown, as one number: the look and everything it draws. */
static s32 port_MatchKey(s32 shown, const PortMatch *match) {
    s32 key = shown | match->rule << 2 | match->count << 4 |
              port_MatchHas(match, 0) << 8 | port_MatchHas(match, 1) << 12 |
              match->card << 16 | match->last << 18 | match->winner << 20 |
              (match->fights & 0x1F) << 21 | (match->mode == MODE_VSCPU) << 26;
    u32 crew = 2166136261U;
    const u8 *byte = &match->crew[0][0].fighter;
    s32 i;

    if (shown == PORT_MATCH_SHOWN_RULE) {
        return shown | match->page_rule << 3 | match->rule_row << 6 |
               match->page_count << 8 | match->page_crew << 12 |
               port_SessionIsOn() << 16 | match->page_teams << 17 |
               match->page_cpu << 20 | match->cpu_row << 23 |
               match->rule_first << 24;
    }
    if (shown == PORT_MATCH_SHOWN_HUD) {
        return key;
    }
    for (i = 0; i < 2; i++) {
        key ^= (s32)((u32)(match->wounds_kept[i] * 0x10 |
                           match->wounds[i][PORT_WOUND_LEGS] * 0x3 |
                           match->wounds[i][PORT_WOUND_ARM] * 0x5 |
                           match->wounds[i][PORT_WOUND_BODY] * 0x7 |
                           match->wounds[i][PORT_WOUND_OFF_ARM_OK])
                     << (27 + i * 2));
    }
    if (match->rule != PORT_MATCH_CREW && shown != PORT_MATCH_SHOWN_PICK) {
        return key;
    }
    key ^= match->page_teams << 3;
    /* a Crew's names and the picks so far, folded in */
    for (i = 0; i < (s32)sizeof(match->crew); i++) {
        crew = (crew ^ byte[i]) * 16777619U;
    }
    crew = (crew ^ match->crew_picked) * 16777619U;
    crew = (crew ^ match->crew_size) * 16777619U;
    crew = (crew ^ match->crew_sides) * 16777619U;
    return key ^ (s32)(crew << 27) ^ (s32)(crew >> 5 << 28);
}

/* Where a look is, in the game's places. */
static void port_MatchArea(
    s32 shown, const PortMatch *match, s32 *x, s32 *y, s32 *w, s32 *h) {
    if (shown == PORT_MATCH_SHOWN_RULE) {
        *x = 0;
        *y = 0;
        *w = GAME_W;
        *h = GAME_H;
    } else if (shown == PORT_MATCH_SHOWN_PICK) {
        /* the strip, and the grid's names over it */
        *x = CREW_HUD_X;
        *y = PICK_AREA_Y;
        *w = CREW_HUD_W;
        *h = CREW_PICK_Y + CREW_PICK_H - PICK_AREA_Y;
    } else {
        /* a Crew's card (the others' are in the interface's frames) */
        *x = CREW_CARD_X;
        *y = CREW_CARD_Y;
        *w = CREW_CARD_W;
        *h = port_MatchCrewCardH(match);
    }
}

/* ---- the fight's marks and the card, in the interface's frames
 * (ui_layout.h; docs/UI.md, 7.1 and 7.3) ----
 *
 * Over a fight of a match, each side's marks at its own corner of the hud
 * frame, under the game's count of wins where it stands: its tag ("1P",
 * "2P" or "CPU") in its colour and its fighter's name, and under them the
 * match as pips (lives, wins, or a crew's fighters left), hollow once
 * lost. After a fight, the card: one panel above the middle of the hud
 * frame. Each drawn at the window's own size, again only when what it
 * shows, the frames or the scale change. */

/* Versus the CPU the game's count of opponents ends this many of its
 * lines down: the marks go under it. */
#define HUD_UNDER_GAME_CPU 60
/* in reference pixels: the gap after a tag, the pips' row under the
 * names, a pip and the step to the next, the room under the row */
#define HUD_TAG_GAP 10
#define HUD_PIPS_BELOW 12
#define HUD_PIP 18
#define HUD_PIP_STEP 26
#define HUD_BELOW 6
/* at most this many pips in a row: a longer match's step is shortened */
#define HUD_PIPS_ROW 10
/* the card: its size, its margin inside, the line under its title */
#define CARD_UI_W 760
#define CARD_UI_H 340
#define CARD_UI_PAD 40
#define CARD_UI_SHADOW 24
#define CARD_UI_ABOVE 42 /* its middle this many hundredths down the hud */
#define CARD_UI_PROMPT 56
#define PER_CENT 100
/* a fighter's name, at most */
#define NAME_BYTES 32

static MatchCanvas g_match_hud;
static MatchCanvas g_match_card;
static MatchCanvas g_match_rule;

/* The canvas of the interface's frames made ready, `w` by `h` window
 * pixels for what `key` says: TRUE in `fresh` where it is to be drawn
 * again. FALSE with nothing to draw into. */
static s32 port_MatchUiCanvas(
    MatchCanvas *canvas, s32 w, s32 h, s32 key, s32 *fresh) {
    u32 need = (u32)(w > 0 ? w : 0) * (u32)(h > 0 ? h : 0);

    *fresh = FALSE;
    if (!canvas->font_ok) {
        canvas->font_ok = port_FontStart();
        if (!canvas->font_ok) {
            return FALSE;
        }
    }
    if (canvas->drawn && canvas->key == key && canvas->box.w == w &&
        canvas->box.h == h) {
        return TRUE;
    }
    if (need > canvas->room) {
        free(canvas->pixels);
        canvas->pixels = malloc((size_t)need * sizeof(u32));
        canvas->room = canvas->pixels != NULL ? need : 0;
    }
    if (canvas->pixels == NULL || need == 0) {
        canvas->drawn = FALSE;
        return FALSE;
    }
    memset(canvas->pixels, 0, (size_t)need * sizeof(u32));
    canvas->key = key;
    canvas->box.w = w;
    canvas->box.h = h;
    canvas->drawn = TRUE;
    *fresh = TRUE;
    return TRUE;
}

/* A side's fighter's name, as the roster has it but for a story's mark. */
static void port_MatchFighterName(char *out, s32 room, s32 side) {
    const char *name = port_NameRoster(g_seen_roster[side]);
    const char *cut = name != NULL ? strstr(name, " (") : NULL;
    s32 length;

    if (name == NULL) {
        out[0] = 0;
        return;
    }
    length = cut != NULL ? (s32)(cut - name) : (s32)strlen(name);
    length = length < room - 1 ? length : room - 1;
    memcpy(out, name, (size_t)length);
    out[length] = 0;
}

static const char *port_MatchTag(const PortMatch *match, s32 side) {
    return side == 0 ? "1P" : match->mode == MODE_VSCPU ? "CPU" : "2P";
}

static u32 port_MatchSideColor(s32 side) {
    return side == 0 ? PORT_UI_SIDE_1 : PORT_UI_SIDE_2;
}

/* The top of the marks in window pixels: under the game's count. */
static s32 port_MatchHudTop(const PortUiFrame *ui, s32 mode) {
    const PortRect *console = &ui->frame[PORT_UI_CONSOLE];
    s32 top;

    if (mode != MODE_VSCPU) {
        /* a match keeps no count of wins of the game's: the corner */
        return ui->frame[PORT_UI_HUD].y;
    }
    top = console->y + HUD_UNDER_GAME_CPU * console->h / GAME_H;
    return top > ui->frame[PORT_UI_HUD].y ? top : ui->frame[PORT_UI_HUD].y;
}

/* The marks' height: a line of names and a row of pips. */
static s32 port_MatchHudHeight(const PortUiCanvas *canvas) {
    return port_UiTextAscent(canvas, PORT_UI_TYPE_HUD) +
           port_UiCanvasPx(canvas, HUD_PIPS_BELOW + HUD_PIP + HUD_BELOW);
}

/* A side's pips from `x` towards `toward` (1 or -1), the middle of the
 * row at `y`. */
static void port_MatchUiPips(PortUiCanvas *canvas, const PortMatch *match,
                             s32 side, s32 x, s32 y, s32 toward) {
    s32 count = match->count;
    s32 size = port_UiCanvasPx(canvas, HUD_PIP);
    s32 step = port_UiCanvasPx(
        canvas, count > HUD_PIPS_ROW ? HUD_PIP_STEP * HUD_PIPS_ROW / count
                                     : HUD_PIP_STEP);
    s32 has = port_MatchHas(match, side);
    s32 i;

    for (i = 0; i < count; i++) {
        port_UiPip(canvas, x + toward * (size / 2 + i * step), y, size,
                   i < has ? port_MatchSideColor(side) : PORT_UI_DIM, i < has);
    }
}

/* A side's marks: its tag and fighter at the top, the pips under. */
static void port_MatchUiSide(
    PortUiCanvas *canvas, const PortMatch *match, s32 side) {
    char name[NAME_BYTES];
    s32 baseline = port_UiTextAscent(canvas, PORT_UI_TYPE_HUD);
    s32 gap = port_UiCanvasPx(canvas, HUD_TAG_GAP);
    s32 pips = baseline + port_UiCanvasPx(canvas, HUD_PIPS_BELOW + HUD_PIP / 2);
    const char *tag = port_MatchTag(match, side);
    s32 tag_w = port_UiTextWidth(canvas, tag, PORT_UI_TYPE_HUD);

    port_MatchFighterName(name, sizeof(name), side);
    if (side == 0) {
        port_UiText(canvas, 0, baseline, tag, PORT_UI_TYPE_HUD,
                    port_MatchSideColor(side));
        port_UiText(canvas, tag_w + gap, baseline, name, PORT_UI_TYPE_HUD,
                    PORT_UI_WHITE);
        port_MatchUiPips(canvas, match, side, 0, pips, 1);
    } else {
        s32 name_w = port_UiTextWidth(canvas, name, PORT_UI_TYPE_HUD);

        port_UiText(canvas, canvas->w - tag_w, baseline, tag, PORT_UI_TYPE_HUD,
                    port_MatchSideColor(side));
        port_UiText(canvas, canvas->w - tag_w - gap - name_w, baseline, name,
                    PORT_UI_TYPE_HUD, PORT_UI_WHITE);
        port_MatchUiPips(canvas, match, side, canvas->w, pips, -1);
    }
}

/* A canvas's box from window pixels to the console frame's corner, as
 * port_DrawOverlay places every overlay. */
static void port_MatchUiBox(
    const PortUiFrame *ui, s32 x, s32 y, s32 w, s32 h, PortRect *box) {
    box->x = x - ui->frame[PORT_UI_CONSOLE].x;
    box->y = y - ui->frame[PORT_UI_CONSOLE].y;
    box->w = w;
    box->h = h;
}

/* A row of the rule's page: its name and its value now. */
static const char *port_MatchRuleRow(
    const PortMatch *match, s32 row, char *value, u32 room) {
    s32 rule = match->page_rule < PORT_MATCH_RULES ? match->page_rule : 0;
    s32 cpu = match->page_cpu <= PORT_CPU_LEVELS ? match->page_cpu : 0;

    if (row == PORT_MATCH_ROW_CPU) {
        snprintf(value, room, "%s", g_match_cpu_words[cpu][0]);
        return "CPU";
    }
    if (row == PORT_MATCH_ROW_TEAMS) {
        static const char * const teams[PORT_TEAMS_CHOICES] = {
            "One on one", "Two on two, CPU partners",
            "Two on two, four players"};

        snprintf(
            value, room, "%s",
            teams[match->page_teams < PORT_TEAMS_CHOICES ? match->page_teams
                                                         : 0]);
        return "Fighters";
    }
    if (row == PORT_MATCH_ROW_RULE) {
        port_MatchRuleName(value, room, rule, 0);
        if (rule != PORT_MATCH_SINGLE) {
            /* the name alone: the number is the next row's */
            char *space = strrchr(value, ' ');

            if (space != NULL) {
                *space = 0;
            }
        }
        return "Rule";
    }
    snprintf(
        value, room, "%d",
        (int)(rule == PORT_MATCH_CREW ? match->page_crew : match->page_count));
    return rule == PORT_MATCH_STOCK      ? "Lives"
           : rule == PORT_MATCH_FIRST_TO ? "Wins"
                                         : "Crew size";
}

/* The rule's page in the one look (docs/UI.md, 7.10), into a canvas of
 * the window's size: the select screen under it darkened; the title over
 * a panel sized to its rows, in the page frame's middle; the rows, the
 * cursor's with the focus's band and its value between pointers; the
 * words about the rule or the CPU under them; the prompts under the
 * panel. Its presses sound as the game's menus' do, played by the game
 * (match.c, port_MatchRulePageStep). */
static void port_MatchUiRule(
    PortUiCanvas *canvas, const PortRect *page, const PortMatch *match) {
    static const PortUiPrompt g_prompts[] = {
        {PORT_UI_ACT_CONFIRM, "Character select", NULL},
        {PORT_UI_ACT_BACK, "Back", NULL}};
    static const PortUiPrompt g_prompts_cpu[] = {
        {PORT_UI_ACT_CONFIRM, "Choose", NULL},
        {PORT_UI_ACT_BACK, "Back", NULL}};
    const char *lines[RULE_UI_LINES];
    u32 colors[RULE_UI_LINES];
    char value[48];
    s32 rule = match->page_rule < PORT_MATCH_RULES ? match->page_rule : 0;
    s32 cpu = match->page_cpu <= PORT_CPU_LEVELS ? match->page_cpu : 0;
    /* the CPU's row's words while it has the cursor, or alone on the page */
    s32 cpu_words = match->rule_row == PORT_MATCH_ROW_CPU || !match->rule_first;
    s32 pad = port_UiCanvasPx(canvas, RULE_UI_PAD);
    s32 pitch = port_UiCanvasPx(canvas, RULE_UI_PITCH);
    s32 line = port_UiCanvasPx(canvas, RULE_UI_LINE);
    s32 count = 0;
    s32 rows = 0;
    s32 row;
    s32 i;
    s32 y;
    PortRect panel;
    PortRect band;
    PortRect bar;

    port_UiFill(canvas, 0, 0, canvas->w, canvas->h, PORT_UI_INK_DARKEN);
    port_UiFill(canvas, 0, 0, canvas->w, canvas->h, PORT_UI_INK_DARKEN);
    for (row = 0; row < PORT_MATCH_ROWS; row++) {
        rows += port_MatchRuleHasRow(match, row) ? 1 : 0;
    }
    lines[count] =
        cpu_words ? g_match_cpu_words[cpu][1] : g_match_rule_words[rule][0];
    colors[count++] = PORT_UI_GRAY;
    lines[count] =
        cpu_words ? g_match_cpu_words[cpu][2]
        : match->page_teams != PORT_TEAMS_ONE && rule != PORT_MATCH_CREW
            ? "Two on two: each side two of its fighter, all unhurt."
            : g_match_rule_words[rule][1];
    colors[count] = PORT_UI_GRAY;
    /* (a rule of one line has no second) */
    count += lines[count][0] != 0 ? 1 : 0;
    if (!cpu_words && match->page_teams != PORT_TEAMS_ONE &&
        rule != PORT_MATCH_CREW) {
        lines[count] = "R2 turns to the other enemy.";
        colors[count++] = PORT_UI_GRAY;
    }
    if (port_SessionIsOn()) {
        lines[count] = "Player 1, the host, chooses";
        colors[count++] = PORT_UI_SIDE_1;
    }
    panel.w = port_UiCanvasPx(canvas, RULE_UI_W);
    panel.w = panel.w < page->w ? panel.w : page->w;
    panel.h = 2 * pad + rows * pitch +
              port_UiCanvasPx(canvas, RULE_UI_WORDS_GAP) + count * line;
    panel.x = page->x + (page->w - panel.w) / 2;
    panel.y = page->y +
              (page->h - port_UiCanvasPx(canvas, RULE_UI_TITLE_ROOM) - panel.h -
               port_UiCanvasPx(canvas, RULE_UI_BAR_ROOM)) /
                  2 +
              port_UiCanvasPx(canvas, RULE_UI_TITLE_ROOM);
    port_UiText(
        canvas, panel.x, panel.y - port_UiCanvasPx(canvas, RULE_UI_TITLE_UP),
        match->rule_first ? "Battle type" : "Opponent", PORT_UI_TYPE_DISPLAY,
        PORT_UI_WHITE);
    port_UiPanel(canvas, &panel, PORT_UI_PANEL_PAGE);
    band.x = panel.x + pad / 2;
    band.w = panel.w - pad;
    band.h = pitch - port_UiCanvasPx(canvas, RULE_UI_ROW_GAP);
    band.y = panel.y + pad;
    for (row = 0; row < PORT_MATCH_ROWS; row++) {
        s32 is_on = match->rule_row == row;
        const char *label;

        if (!port_MatchRuleHasRow(match, row)) {
            continue;
        }
        label = port_MatchRuleRow(match, row, value, sizeof(value));
        port_UiRow(canvas, &band, label, value, is_on,
                   is_on ? PORT_UI_CURSOR : PORT_UI_ROW, PORT_UI_WHITE);
        band.y += pitch;
    }
    y = band.y + port_UiCanvasPx(canvas, RULE_UI_WORDS_GAP);
    port_UiRule(canvas, panel.x + pad, panel.x + panel.w - pad,
                y - port_UiCanvasPx(canvas, RULE_UI_WORDS_GAP) / 2);
    for (i = 0; i < count; i++) {
        char text[96];

        snprintf(text, sizeof(text), "%s", lines[i]);
        port_UiFit(canvas, text, PORT_UI_TYPE_TEXT, panel.w - 2 * pad);
        port_UiText(
            canvas, panel.x + pad,
            y + port_UiTextAscent(canvas, PORT_UI_TYPE_TEXT) + i * line, text,
            colors[i] == PORT_UI_SIDE_1 ? PORT_UI_TYPE_BODY : PORT_UI_TYPE_TEXT,
            colors[i]);
    }
    bar.x = panel.x;
    bar.y = panel.y + panel.h + port_UiCanvasPx(canvas, RULE_UI_BAR_GAP);
    bar.w = panel.w;
    bar.h = port_UiCanvasPx(canvas, RULE_UI_BAR_ROOM - RULE_UI_BAR_GAP);
    port_UiPrompts(canvas, &bar, match->rule_first ? g_prompts : g_prompts_cpu,
                   2, port_UiPromptSetNow());
}

/* The rule's page's pixels: the window's size, the page laid in its page
 * frame, drawn again only when the page, the window, the scale or the
 * buttons shown change. */
static s32 port_MatchRulePixels(
    const PortMatch *match, const u32 **pixels, PortRect *box) {
    PortUiFrame ui;
    PortUiCanvas canvas;
    const PortRect *window;
    PortRect page;
    s32 fresh;
    s32 key;

    port_UiFrameNow(&ui);
    window = &ui.frame[PORT_UI_WINDOW];
    canvas.ui = &ui;
    canvas.frame = PORT_UI_PAGE;
    key = port_MatchKey(PORT_MATCH_SHOWN_RULE, match) ^ ui.page_scale ^
          (port_UiPromptSetNow() << 29);
    if (!port_MatchUiCanvas(&g_match_rule, window->w, window->h, key, &fresh)) {
        return FALSE;
    }
    if (fresh) {
        canvas.pixels = g_match_rule.pixels;
        canvas.w = window->w;
        canvas.h = window->h;
        page = ui.frame[PORT_UI_PAGE];
        page.x -= window->x;
        page.y -= window->y;
        port_MatchUiRule(&canvas, &page, match);
        g_port_match_page_drawn++;
    }
    *pixels = g_match_rule.pixels;
    port_MatchUiBox(&ui, window->x, window->y, window->w, window->h, box);
    return TRUE;
}

/* The marks over a fight of a match, at the hud frame's two corners. */
static s32 port_MatchHudPixels(
    const PortMatch *match, const u32 **pixels, PortRect *box) {
    PortUiFrame ui;
    PortUiCanvas canvas;
    const PortRect *hud;
    s32 fresh;
    s32 key;
    s32 h;

    if (!g_port_settings.is_hud) {
        return FALSE;
    }
    port_UiFrameNow(&ui);
    hud = &ui.frame[PORT_UI_HUD];
    canvas.ui = &ui;
    canvas.frame = PORT_UI_HUD;
    h = port_MatchHudHeight(&canvas);
    key = port_MatchKey(PORT_MATCH_SHOWN_HUD, match) ^ (g_seen_roster[0] << 3) ^
          (g_seen_roster[1] << 11) ^ ui.hud_scale;
    if (!port_MatchUiCanvas(&g_match_hud, hud->w, h, key, &fresh)) {
        return FALSE;
    }
    if (fresh) {
        canvas.pixels = g_match_hud.pixels;
        canvas.w = hud->w;
        canvas.h = h;
        port_MatchUiSide(&canvas, match, 0);
        port_MatchUiSide(&canvas, match, 1);
        g_port_match_page_drawn++;
    }
    *pixels = g_match_hud.pixels;
    port_MatchUiBox(
        &ui, hud->x, port_MatchHudTop(&ui, match->mode), hud->w, h, box);
    return TRUE;
}

/* The card's words: what the fight came to, or the match. */
static void port_MatchCardTitle(char *out, s32 room, const PortMatch *match) {
    char name[NAME_BYTES];

    if (match->card == PORT_MATCH_CARD_RESULT) {
        port_MatchFighterName(name, sizeof(name), match->winner != 0);
        snprintf(out, (size_t)room, "%s wins the match",
                 name[0] != 0         ? name
                 : match->winner == 0 ? "1P"
                                      : "2P");
    } else if (match->last == PORT_MATCH_DRAW) {
        snprintf(out, (size_t)room, "Both fell: a draw");
    } else {
        s32 side = match->last == PORT_MATCH_WON_P2;

        port_MatchFighterName(name, sizeof(name), side);
        snprintf(out, (size_t)room, "%s takes the fight",
                 name[0] != 0 ? name : port_MatchTag(match, side));
    }
}

/* The card after a fight: the rule, what it came to, each side. */
static void port_MatchUiCard(PortUiCanvas *canvas, const PortMatch *match) {
    static const PortUiPrompt g_next[] = {
        {PORT_UI_ACT_CONFIRM, "Next fight", NULL}};
    static const PortUiPrompt g_done[] = {
        {PORT_UI_ACT_CONFIRM, "Continue", NULL}};
    static const PortUiPrompt g_choices[] = {
        {PORT_UI_ACT_CONFIRM, "Rematch", NULL},
        {PORT_UI_ACT_ALTERNATE, "Character select", NULL},
        {PORT_UI_ACT_BACK, "Main menu", NULL}};
    char rule[24];
    char line[96];
    char name[NAME_BYTES];
    PortRect panel;
    PortRect bar;
    s32 pad = port_UiCanvasPx(canvas, CARD_UI_PAD);
    s32 shadow = port_UiCanvasPx(canvas, CARD_UI_SHADOW);
    s32 y;
    s32 side;

    panel.x = 0;
    panel.y = 0;
    panel.w = canvas->w - shadow;
    panel.h = canvas->h - shadow;
    port_UiPanel(canvas, &panel, PORT_UI_PANEL_CARD);
    port_MatchRuleName(rule, sizeof(rule), match->rule, match->count);
    if (match->card == PORT_MATCH_CARD_RESULT) {
        snprintf(line, sizeof(line), "%s \xB7 the match", rule);
    } else {
        snprintf(
            line, sizeof(line), "%s \xB7 fight %d", rule, (int)match->fights);
    }
    y = pad + port_UiTextAscent(canvas, PORT_UI_TYPE_SMALL);
    port_UiText(canvas, pad, y, line, PORT_UI_TYPE_SMALL, PORT_UI_GRAY);
    port_MatchCardTitle(line, sizeof(line), match);
    y += port_UiTextAscent(canvas, PORT_UI_TYPE_TITLE) +
         port_UiCanvasPx(canvas, HUD_PIPS_BELOW);
    port_UiText(canvas, pad, y, line, PORT_UI_TYPE_TITLE, PORT_UI_WHITE);
    y += port_UiCanvasPx(canvas, HUD_PIPS_BELOW);
    port_UiRule(canvas, pad, panel.w - pad, y);
    y += port_UiTextAscent(canvas, PORT_UI_TYPE_HEADING) +
         port_UiCanvasPx(canvas, HUD_PIPS_BELOW * 2);
    for (side = 0; side < 2; side++) {
        s32 x = side == 0 ? pad : panel.w / 2 + pad / 2;
        s32 tag_w =
            port_UiText(canvas, x, y, port_MatchTag(match, side),
                        PORT_UI_TYPE_HEADING, port_MatchSideColor(side));

        port_MatchFighterName(name, sizeof(name), side);
        port_UiText(canvas, x + tag_w + port_UiCanvasPx(canvas, HUD_TAG_GAP), y,
                    name, PORT_UI_TYPE_HEADING, PORT_UI_WHITE);
        port_MatchUiPips(canvas, match, side, x,
                         y + port_UiCanvasPx(canvas, HUD_PIPS_BELOW * 2), 1);
    }
    if (match->card != PORT_MATCH_CARD_RESULT &&
        match->last != PORT_MATCH_DRAW) {
        char wounds[48];

        port_MatchWoundWords(
            wounds, sizeof(wounds), match, match->last == PORT_MATCH_WON_P2);
        if (wounds[0] != 0) {
            snprintf(line, sizeof(line), "Wounded: %s", wounds);
            port_UiText(canvas, pad,
                        y + port_UiCanvasPx(canvas, HUD_PIPS_BELOW * 2) +
                            port_UiTextAscent(canvas, PORT_UI_TYPE_TEXT) * 2,
                        line, PORT_UI_TYPE_TEXT, PORT_UI_GRAY);
        }
    }
    bar.x = pad;
    bar.w = panel.w - 2 * pad;
    bar.h = port_UiCanvasPx(canvas, CARD_UI_PROMPT);
    bar.y = panel.h - bar.h - pad / 2;
    if (port_MatchHasChoices(match)) {
        port_UiPrompts(canvas, &bar, g_choices, 3, port_UiPromptSetNow());
    } else {
        port_UiPrompts(canvas, &bar,
                       match->card == PORT_MATCH_CARD_RESULT ? g_done : g_next,
                       1, port_UiPromptSetNow());
    }
}

/* The card's pixels, above the middle of the hud frame. */
static s32 port_MatchCardPixels(
    const PortMatch *match, const u32 **pixels, PortRect *box) {
    PortUiFrame ui;
    PortUiCanvas canvas;
    const PortRect *hud;
    s32 fresh;
    s32 key;
    s32 w;
    s32 h;

    port_UiFrameNow(&ui);
    hud = &ui.frame[PORT_UI_HUD];
    canvas.ui = &ui;
    canvas.frame = PORT_UI_HUD;
    w = port_UiCanvasPx(&canvas, CARD_UI_W + CARD_UI_SHADOW);
    h = port_UiCanvasPx(&canvas, CARD_UI_H + CARD_UI_SHADOW);
    key = port_MatchKey(PORT_MATCH_SHOWN_CARD, match) ^
          (g_seen_roster[0] << 3) ^ (g_seen_roster[1] << 11) ^ ui.hud_scale ^
          (port_UiPromptSetNow() << 29);
    if (!port_MatchUiCanvas(&g_match_card, w, h, key, &fresh)) {
        return FALSE;
    }
    if (fresh) {
        canvas.pixels = g_match_card.pixels;
        canvas.w = w;
        canvas.h = h;
        port_MatchUiCard(&canvas, match);
        g_port_match_page_drawn++;
    }
    *pixels = g_match_card.pixels;
    port_MatchUiBox(
        &ui, hud->x + (hud->w - w) / 2,
        hud->y + hud->h * CARD_UI_ABOVE / PER_CENT - h / 2, w, h, box);
    return TRUE;
}

/* A card of a made-up match into a canvas of the interface's (the test
 * page, --ui-test-page): Stock 3, the first fight, the first side's,
 * the second a life down. Its width and height in `w` and `h`. */
void port_MatchDrawSampleCard(PortUiCanvas *canvas, s32 x, s32 y) {
    PortMatch match;
    PortUiCanvas card = *canvas;
    s32 kept[2];

    memset(&match, 0, sizeof(match));
    match.rule = PORT_MATCH_STOCK;
    match.count = 3;
    match.lives[0] = 3;
    match.lives[1] = 2;
    match.fights = 1;
    match.last = PORT_MATCH_WON_P1;
    match.card = PORT_MATCH_CARD_SCORE;
    kept[0] = g_seen_roster[0];
    kept[1] = g_seen_roster[1];
    g_seen_roster[0] = 3; /* Kannuki */
    g_seen_roster[1] = 5; /* Mikado */
    card.w = port_UiCanvasPx(canvas, CARD_UI_W + CARD_UI_SHADOW);
    card.h = port_UiCanvasPx(canvas, CARD_UI_H + CARD_UI_SHADOW);
    if (x >= 0 && y >= 0 && x + card.w <= canvas->w &&
        y + card.h <= canvas->h) {
        /* drawn into a canvas of the card's own size over the page's */
        u32 *pixels = malloc((size_t)card.w * (size_t)card.h * sizeof(u32));
        s32 j;

        if (pixels != NULL) {
            memset(pixels, 0, (size_t)card.w * (size_t)card.h * sizeof(u32));
            card.pixels = pixels;
            port_MatchUiCard(&card, &match);
            for (j = 0; j < card.h; j++) {
                s32 i;

                for (i = 0; i < card.w; i++) {
                    u32 top = pixels[j * card.w + i];

                    if (top >> 24 != 0) {
                        canvas->pixels[(y + j) * canvas->w + x + i] = top;
                    }
                }
            }
            free(pixels);
        }
    }
    g_seen_roster[0] = kept[0];
    g_seen_roster[1] = kept[1];
}

u32 g_port_match_page_drawn;

/* the frame of the last box port_MatchPixels made */
static s32 g_match_frame = PORT_UI_CONSOLE;

s32 port_MatchPageFrame(void) { return g_match_frame; }

s32 port_MatchPixels(
    s32 area_w, s32 area_h, const u32 **pixels, PortRect *box) {
    const PortMatch *match = &g_seen_match;
    s32 shown = port_MatchShown();
    s32 key;
    u32 need;
    s32 x;
    s32 y;
    s32 w;
    s32 h;

    if (shown == PORT_MATCH_SHOWN_NONE || area_w <= 0 || area_h <= 0) {
        return FALSE;
    }
    g_match_frame = PORT_UI_HUD;
    if (shown == PORT_MATCH_SHOWN_HUD) {
        return port_MatchHudPixels(match, pixels, box);
    }
    if (shown == PORT_MATCH_SHOWN_CARD && match->rule != PORT_MATCH_CREW) {
        return port_MatchCardPixels(match, pixels, box);
    }
    if (shown == PORT_MATCH_SHOWN_RULE) {
        g_match_frame = PORT_UI_WINDOW;
        return port_MatchRulePixels(match, pixels, box);
    }
    g_match_frame = PORT_UI_CONSOLE;
    if (!g_canvas->font_ok) {
        g_canvas->font_ok = port_FontStart();
        if (!g_canvas->font_ok) {
            return FALSE;
        }
    }
    key = port_MatchKey(shown, match);
    if (!g_canvas->drawn || g_canvas->area_w != area_w ||
        g_canvas->area_h != area_h || g_canvas->key != key) {
        g_canvas->key = key;
        g_canvas->area_w = area_w;
        g_canvas->area_h = area_h;
        port_MatchArea(shown, match, &x, &y, &w, &h);
        g_canvas->box.x = x * area_w / GAME_W;
        g_canvas->box.y = y * area_h / GAME_H;
        g_canvas->box.w = (x + w) * area_w / GAME_W - g_canvas->box.x;
        g_canvas->box.h = (y + h) * area_h / GAME_H - g_canvas->box.y;
        need = (u32)(g_canvas->box.w * g_canvas->box.h);
        if (need > g_canvas->room) {
            free(g_canvas->pixels);
            g_canvas->pixels = malloc((size_t)need * sizeof(u32));
            g_canvas->room = g_canvas->pixels != NULL ? need : 0;
        }
        if (g_canvas->pixels == NULL || need == 0) {
            g_canvas->drawn = FALSE;
            return FALSE;
        }
        memset(g_canvas->pixels, 0, (size_t)need * sizeof(u32));
        if (shown == PORT_MATCH_SHOWN_PICK) {
            port_MatchCrewPick(match);
        } else {
            port_MatchCrewCard(match);
        }
        g_canvas->drawn = TRUE;
        g_port_match_page_drawn++;
    }
    *pixels = g_canvas->pixels;
    *box = g_canvas->box;
    return TRUE;
}

/* ---- two on two (include/port_duo.h) ----
 *
 * Over a fight of two on two, as light as the match's strip: a band
 * under the game's count of wins (or the match's strip), each team's
 * fighters by their pad's number (or CPU) with a pip that is filled
 * while he stands; and over each standing fighter's head a small tag of
 * the same, in his team's colour, with under it the numbers of the
 * players who have him as their target. The tags move with the fighters:
 * each is a small canvas of its own, drawn again only when what it says
 * changes, and laid where his head is on the screen (port_DuoShown). */
#define DUO_BAND_Y 38
#define DUO_BAND_Y_CPU 58
#define DUO_BAND_H 11
#define DUO_NAME_W 20 /* a fighter's name's room before his pip */
#define DUO_STEP 34   /* from one fighter of a team to the other */
#define DUO_BAND_W (2 * DUO_STEP + 4)
/* a tag over a head, in reference pixels: its size, its name's room
 * under its baseline, a target's chevron */
#define DUO_TAG_UI_W 150
/* a fighter's number's bits, folded into the band's key */
#define DUO_ROSTER_BITS 5
#define DUO_TAG_UI_H 70
#define DUO_TAG_UI_BELOW 8
#define DUO_TAG_UI_MARK 18
#define DUO_TAGS PORT_DUO_FIGHTERS

static MatchCanvas g_duo_band;
static MatchCanvas g_duo_tags[DUO_TAGS];
static s32 g_duo_tag_now;

/* A fighter's name on the band and his tag: his pad's number, or CPU. */
static const char *port_DuoName(const PortDuoShown *shown, s32 who) {
    static const char * const names[PORT_DUO_FIGHTERS] = {
        "1P", "2P", "3P", "4P"};

    return shown->is_cpu[who] ? "CPU" : names[who];
}

static u32 port_DuoColor(s32 who) {
    return PORT_DUO_SLOT(who) == 0 ? COLOR_SIDE_1 : COLOR_SIDE_2;
}

/* The canvas made ready for an area and a box: its pixels cleared when
 * what it shows (`key`) or the area changed, TRUE then (it is to be
 * drawn). FALSE with nothing to draw into. */
static s32 port_DuoCanvas(MatchCanvas *canvas, s32 area_w, s32 area_h, s32 key,
                          s32 w, s32 h, s32 *fresh) {
    u32 need;

    *fresh = FALSE;
    if (!canvas->font_ok) {
        canvas->font_ok = port_FontStart();
        if (!canvas->font_ok) {
            return FALSE;
        }
    }
    if (canvas->drawn && canvas->area_w == area_w && canvas->area_h == area_h &&
        canvas->key == key) {
        return TRUE;
    }
    canvas->key = key;
    canvas->area_w = area_w;
    canvas->area_h = area_h;
    canvas->box.x = 0;
    canvas->box.y = 0;
    canvas->box.w = w * area_w / GAME_W;
    canvas->box.h = h * area_h / GAME_H;
    need = (u32)(canvas->box.w * canvas->box.h);
    if (need > canvas->room) {
        free(canvas->pixels);
        canvas->pixels = malloc((size_t)need * sizeof(u32));
        canvas->room = canvas->pixels != NULL ? need : 0;
    }
    if (canvas->pixels == NULL || need == 0) {
        canvas->drawn = FALSE;
        return FALSE;
    }
    memset(canvas->pixels, 0, (size_t)need * sizeof(u32));
    canvas->drawn = TRUE;
    *fresh = TRUE;
    return TRUE;
}

/* Two on two's band (window.h): each team's fighters under the marks. */
s32 port_DuoBandPixels(
    s32 area_w, s32 area_h, const u32 **pixels, PortRect *box) {
    PortDuoShown shown;
    PortUiFrame ui;
    PortUiCanvas canvas;
    const PortRect *hud;
    s32 key = 0;
    s32 fresh;
    s32 who;
    s32 line;
    s32 h;
    s32 top;
    s32 first;

    port_DuoShown(&shown);
    if (!shown.on || area_w <= 0 || area_h <= 0 || !g_port_settings.is_hud) {
        return FALSE;
    }
    port_UiFrameNow(&ui);
    hud = &ui.frame[PORT_UI_HUD];
    canvas.ui = &ui;
    canvas.frame = PORT_UI_HUD;
    line = port_UiTextAscent(&canvas, PORT_UI_TYPE_HUD) +
           port_UiCanvasPx(&canvas, HUD_PIPS_BELOW);
    /* under the match's marks, which name each team's first, the partners
     * alone; with no match both of each team */
    first = port_MatchShown() == PORT_MATCH_SHOWN_HUD ? 1 : 0;
    h = (2 - first) * line + port_UiCanvasPx(&canvas, HUD_BELOW);
    for (who = 0; who < PORT_DUO_FIGHTERS; who++) {
        key = key * 4 + shown.alive[who] * 2 + shown.is_cpu[who];
        key ^= shown.roster[who] << (who * DUO_ROSTER_BITS + 2);
    }
    key ^= (ui.hud_scale << 8) ^ (first << 30);
    if (!port_MatchUiCanvas(&g_duo_band, hud->w, h, key, &fresh)) {
        return FALSE;
    }
    if (fresh) {
        s32 side;
        s32 i;

        canvas.pixels = g_duo_band.pixels;
        canvas.w = hud->w;
        canvas.h = h;
        /* each team's two, its first above, a fallen one dimmed */
        for (side = 0; side < PORT_DUO_TEAMS; side++) {
            for (i = first; i < 2; i++) {
                s32 fighter = side + 2 * i;
                const char *tag = port_DuoName(&shown, fighter);
                const char *name = port_NameRoster(shown.roster[fighter]);
                s32 tag_w = port_UiTextWidth(&canvas, tag, PORT_UI_TYPE_HUD);
                s32 name_w =
                    name != NULL
                        ? port_UiTextWidth(&canvas, name, PORT_UI_TYPE_HUD)
                        : 0;
                s32 size = port_UiCanvasPx(&canvas, HUD_PIP);
                s32 gap = port_UiCanvasPx(&canvas, HUD_TAG_GAP);
                s32 baseline = (i - first) * line +
                               port_UiTextAscent(&canvas, PORT_UI_TYPE_HUD);
                s32 middle =
                    baseline - port_UiTextAscent(&canvas, PORT_UI_TYPE_HUD) / 2;
                u32 color =
                    shown.alive[fighter] ? port_DuoColor(fighter) : PORT_UI_DIM;
                s32 x = side == 0 ? 0 : canvas.w - tag_w;
                /* his name after his tag, then his pip: mirrored on the
                 * second side */
                s32 name_x = side == 0 ? tag_w + gap : x - gap - name_w;
                s32 pip_x = side == 0 ? name_x + name_w + gap + size / 2
                                      : name_x - gap - size / 2;

                port_UiText(&canvas, x, baseline, tag, PORT_UI_TYPE_HUD, color);
                if (name != NULL) {
                    port_UiText(
                        &canvas, name_x, baseline, name, PORT_UI_TYPE_HUD,
                        shown.alive[fighter] ? PORT_UI_WHITE : PORT_UI_DIM);
                }
                port_UiPip(
                    &canvas, pip_x, middle, size, color, shown.alive[fighter]);
            }
        }
    }
    top = port_MatchHudTop(&ui, g_seen_match.mode);
    if (port_MatchShown() == PORT_MATCH_SHOWN_HUD) {
        /* under the match's marks */
        top += port_MatchHudHeight(&canvas);
    }
    *pixels = g_duo_band.pixels;
    port_MatchUiBox(&ui, hud->x, top, hud->w, h, box);
    return TRUE;
}

void port_DuoTagChoose(s32 who) { g_duo_tag_now = who; }

/* A tag's words over a head (docs/UI.md, 7.2): whole for DUO_TAG_SHOW_MS
 * from the fight's start, and for DUO_TAG_AGAIN_MS whenever the players'
 * targets change, then faded out over DUO_TAG_FADE_MS; the chevrons
 * stay. In steps of the fade (DUO_TAG_STEPS whole, 0 gone), by SDL's
 * clock: nothing of it is the game's. */
#define DUO_TAG_SHOW_MS 2000
#define DUO_TAG_AGAIN_MS 1000
#define DUO_TAG_FADE_MS 300
#define DUO_TAG_STEPS 8
/* each player's target, as bits of one number */
#define DUO_TARGET_BITS 4

static struct {
    s32 was_on;
    u32 marks; /* every player's target, as last seen */
    u32 until; /* SDL's ticks the words stay whole to */
} g_duo_fade;

/* The tag's words' step of their fade now, the targets' changes noted. */
static s32 port_DuoTagStep(const PortDuoShown *shown) {
    u32 now = SDL_GetTicks();
    u32 marks = 0;
    s32 who;

    for (who = 0; who < PORT_DUO_FIGHTERS; who++) {
        marks = marks << DUO_TARGET_BITS |
                (u32)(shown->target[who] & ((1U << DUO_TARGET_BITS) - 1));
    }
    if (!g_duo_fade.was_on) {
        g_duo_fade.until = now + DUO_TAG_SHOW_MS;
    } else if (marks != g_duo_fade.marks &&
               (s32)(g_duo_fade.until - now) < DUO_TAG_AGAIN_MS) {
        g_duo_fade.until = now + DUO_TAG_AGAIN_MS;
    }
    g_duo_fade.was_on = TRUE;
    g_duo_fade.marks = marks;
    if ((s32)(now - g_duo_fade.until) <= 0) {
        return DUO_TAG_STEPS;
    }
    if (now - g_duo_fade.until >= DUO_TAG_FADE_MS) {
        return 0;
    }
    return DUO_TAG_STEPS -
           (s32)((now - g_duo_fade.until) * DUO_TAG_STEPS / DUO_TAG_FADE_MS);
}

static void port_DuoTagsOff(void) { g_duo_fade.was_on = FALSE; }

/* A tag over a head, with the chevrons of those who have him (window.h). */
s32 port_DuoTagPixels(
    s32 area_w, s32 area_h, const u32 **pixels, PortRect *box) {
    PortDuoShown shown;
    PortUiFrame ui;
    PortUiCanvas canvas;
    MatchCanvas *tag_canvas;
    s32 who = g_duo_tag_now;
    s32 key;
    s32 fresh;
    s32 other;
    s32 step;
    s32 marks = 0;
    s32 w;
    s32 h;
    s32 head_x;
    s32 head_y;
    s32 x;
    s32 y;
    const PortRect *window;

    if (who < 0 || who >= DUO_TAGS) {
        return FALSE;
    }
    port_DuoShown(&shown);
    if (!shown.on) {
        port_DuoTagsOff();
    }
    if (!shown.on || !shown.alive[who] || !shown.tag[who].seen || area_w <= 0 ||
        area_h <= 0 || !g_port_settings.is_hud) {
        return FALSE;
    }
    step = port_DuoTagStep(&shown);
    tag_canvas = &g_duo_tags[who];
    /* the players who have him as their target */
    for (other = 0; other < PORT_DUO_FIGHTERS; other++) {
        if (!shown.is_cpu[other] && shown.alive[other] &&
            shown.target[other] == who) {
            marks |= 1 << other;
        }
    }
    port_UiFrameNow(&ui);
    canvas.ui = &ui;
    canvas.frame = PORT_UI_HUD;
    w = port_UiCanvasPx(&canvas, DUO_TAG_UI_W);
    h = port_UiCanvasPx(&canvas, DUO_TAG_UI_H);
    if (step == 0 && marks == 0) {
        /* faded, and no one's target */
        return FALSE;
    }
    key = (marks * 2 + shown.is_cpu[who]) ^ (ui.hud_scale << 6) ^ (step << 20);
    if (!port_MatchUiCanvas(tag_canvas, w, h, key, &fresh)) {
        return FALSE;
    }
    if (fresh) {
        const char *tag = port_DuoName(&shown, who);
        s32 baseline = h - port_UiCanvasPx(&canvas, DUO_TAG_UI_BELOW);
        s32 size = port_UiCanvasPx(&canvas, DUO_TAG_UI_MARK);
        s32 count = 0;
        s32 at = 0;

        canvas.pixels = tag_canvas->pixels;
        canvas.w = w;
        canvas.h = h;
        if (step > 0) {
            /* the words, as far as they have faded */
            PortUiCanvas words = canvas;

            port_UiText(
                &words,
                (w - port_UiTextWidth(&canvas, tag, PORT_UI_TYPE_HUD)) / 2,
                baseline, tag, PORT_UI_TYPE_HUD, port_DuoColor(who));
            port_UiFade(&words, step, DUO_TAG_STEPS);
        }
        for (other = 0; other < PORT_DUO_FIGHTERS; other++) {
            count += (marks >> other) & 1;
        }
        /* a chevron for each who has him, in his own colour, above */
        for (other = 0; other < PORT_DUO_FIGHTERS; other++) {
            if (marks & (1 << other)) {
                s32 cx = w / 2 + (2 * at - (count - 1)) * size * 3 / 4;

                port_UiChevron(
                    &canvas, cx,
                    baseline - port_UiTextAscent(&canvas, PORT_UI_TYPE_HUD) -
                        size / 2,
                    size, port_DuoColor(other));
                at++;
            }
        }
    }
    *pixels = tag_canvas->pixels;
    /* over his head, wherever on the picture it is: the bands of a wide
     * one too */
    port_UiFromGame(&ui, shown.tag[who].x, shown.tag[who].y, &head_x, &head_y);
    window = &ui.frame[PORT_UI_WINDOW];
    x = head_x - w / 2;
    y = head_y - h;
    x = x < 0 ? 0 : x > window->w - w ? window->w - w : x;
    y = y < 0 ? 0 : y > window->h - h ? window->h - h : y;
    port_MatchUiBox(&ui, x, y, w, h, box);
    return TRUE;
}

/* ---- the mods' weapons on the weapon select (port_weapons.h) ---- */

#define PICK_W 170
#define PICK_H 16
#define PICK_Y 214
#define PICK_X_SIDE 180
#define PICK_X_FIRST 145

static MatchCanvas g_weapon_picks[PORT_WEAPON_SIDES];
static s32 g_weapon_pick_now;

void port_WeaponPickChoose(s32 side) { g_weapon_pick_now = side; }

/* A side's line under the weapon row, where the weapon under its cursor
 * has mods' weapons on it: the mod's weapon it shows (gold), or the
 * number of the mods' weapons there are to go round with L1 and R1. */
s32 port_WeaponPickPixels(
    s32 area_w, s32 area_h, const u32 **pixels, PortRect *box) {
    s32 side = g_weapon_pick_now;
    MatchCanvas *canvas;
    const char *name;
    char line[96];
    s32 count;
    s32 fresh;
    s32 key;

    if (side < 0 || side >= PORT_WEAPON_SIDES || area_w <= 0 || area_h <= 0) {
        return FALSE;
    }
    name = port_WeaponPickShown(side, &count);
    if (count == 0) {
        return FALSE;
    }
    /* what it shows: the variant's place, and whether it is picked */
    key = (s32)g_port_weapon_pick.variant[side] * 256 +
          (s32)g_port_weapon_pick.picked[side] * 2 +
          (g_port_weapon_pick.cursor_weapon[side] & 1) + count * 65536;
    canvas = &g_weapon_picks[side];
    if (!port_DuoCanvas(canvas, area_w, area_h, key, PICK_W, PICK_H, &fresh)) {
        return FALSE;
    }
    if (fresh) {
        g_canvas = canvas;
        port_MatchRect(0, 0, PICK_W, PICK_H, COLOR_STRIP);
        if (name != NULL) {
            snprintf(line, sizeof(line), "L1  %s  R1", name);
        } else {
            snprintf(line, sizeof(line), "L1 R1: %d more weapon%s", (int)count,
                     count == 1 ? "" : "s");
        }
        port_MatchText(PICK_W / 2, PICK_H - 4, SIZE_LINE, PORT_FACE_BOLD, line,
                       name != NULL ? COLOR_GOLD : COLOR_DIM, 0);
        g_canvas = &g_match_page;
    }
    *pixels = canvas->pixels;
    *box = canvas->box;
    box->x = (PICK_X_FIRST + side * PICK_X_SIDE) * area_w / GAME_W;
    box->y = PICK_Y * area_h / GAME_H;
    return TRUE;
}
