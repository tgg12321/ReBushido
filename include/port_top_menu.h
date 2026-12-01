#ifndef PORT_TOP_MENU_H
#define PORT_TOP_MENU_H

/* ReBushido's top menu on the native port (docs/PLAYING.md, "The main
 * menu"; docs/PORT.md, "ReBushido's main menu"): the window's `menu =
 * rebushido`, which a player's program has unless the settings say
 * `original`. With it:
 *
 * - the options page of ReBushido's disc (rb_options.h) is not shown at
 *   boot: its settings are the window's (`bugfixes`), and the game goes
 *   straight to its opening;
 * - the game's top menu has three rows in place of its eight:
 *   Singleplayer, a page of its own with Story, Vs. CPU, Training (a
 *   page of its own again: training against a dummy, port_training.h,
 *   the game's own training as Classic Training, and the settings
 *   menu's Training page), Slash and Group Battle; Multiplayer, a page
 *   of its own with Versus, Online Play (the settings menu's Play online
 *   page) and Tournament (the window's page of a local tournament,
 *   port_tournament.h); and Options, the settings menu, in place of the
 *   game's own options page and its memory card and key configuration.
 *   Back and triangle go to the page above; back from a mode (its own
 *   page left, the pause's Return to Main Menu, a fight's end) the menu
 *   comes up on the page the mode was chosen on;
 * - the view is always the side view: no row offers the first person's
 *   (POV), and no fight is played in it;
 * - the game's options (Difficulty, Music, Monitor) are the window's
 *   settings, written into the game's own record each frame of the menu;
 * - a save on the memory card is loaded at boot without asking.
 *
 * The game draws the page as its own (the panel, the title, the lines
 * under the rows, the picture and the caption of the mode under the
 * cursor); the rows' names, and the captions of the rows the game has no
 * words for, are laid over the picture by the window
 * (src/port/window/top_page.c). Where the switch is off -- the program
 * without a window, every run of a play test's plan, `menu = original`
 * -- the game is the original's, the options page included.
 *
 * What the run asks for is kept outside the state (play_switches.c); the
 * game takes it in at boot into g_port_top_menu, which is the game's
 * state (src/port/top_menu.c), as are the page and the cursor. In a
 * session of netplay the host's switches hold. The PlayStation builds
 * never see this header. */

#include "common.h"

/* The pages, and what a row of one does. */
enum {
    PORT_TOP_PAGE_TOP = 0,
    PORT_TOP_PAGE_SINGLE = 1,   /* Singleplayer */
    PORT_TOP_PAGE_TRAINING = 2, /* Training, under Singleplayer */
    PORT_TOP_PAGE_MULTI = 3,    /* Multiplayer */
    PORT_TOP_PAGES = 4,
};

enum {
    PORT_TOP_MODE = 0,     /* a mode: the game's own row `row` is chosen */
    PORT_TOP_SINGLE = 1,   /* on to the Singleplayer page */
    PORT_TOP_BACK = 2,     /* back to the page above */
    PORT_TOP_ONLINE = 3,   /* the window's online pages */
    PORT_TOP_OPTIONS = 4,  /* the settings menu */
    PORT_TOP_TRAINING = 5, /* on to the Training page */
    /* training against a dummy: the game's row `row` (Versus) is chosen,
     * with training on (port_training.h) */
    PORT_TOP_TRAIN = 6,
    PORT_TOP_TRAINING_OPTIONS = 7, /* the settings menu's Training page */
    PORT_TOP_EMPTY = 8,            /* no row: nothing drawn, never lit */
    /* a local tournament: the window's page of it, or its bracket where
     * one is on (port_tournament.h) */
    PORT_TOP_TOURNAMENT = 9,
    PORT_TOP_MULTI = 10, /* on to the Multiplayer page */
};

/* Rows a page: five in the places of the game's first five, and the last
 * in the place of the game's last (its options). */
#define PORT_TOP_ROWS 6
#define PORT_TOP_LAST_ROW 5

/* A row: its name, what it does, the game's row whose picture and caption
 * it shows (and which a mode chooses), the views drawn beside it (the
 * game's MENU_VIEW_SIDE, or none), and, for a row the game has no caption
 * for, the two lines the window shows in place of one. */
typedef struct {
    const char *name;
    const char *caption[2];
    u8 kind;
    u8 row;
    u8 views;
} PortTopRow;

extern const PortTopRow g_port_top_rows[PORT_TOP_PAGES][PORT_TOP_ROWS];

/* The game's lines of other pages that ReBushido's menus name anew. */
enum {
    PORT_TOP_LINE_TRAINING = 0, /* the training page's Return to Top Menu */
    PORT_TOP_LINE_GROUP = 1,    /* the group battle page's */
    PORT_TOP_LINES = 2,
};

/* What the settings menu is asked to open on. */
enum {
    PORT_TOP_ASK_OPTIONS = 0,
    PORT_TOP_ASK_ONLINE = 1,
    PORT_TOP_ASK_TRAINING = 2,
    PORT_TOP_ASK_TOURNAMENT = 3, /* the tournament's page, to begin one */
    PORT_TOP_ASK_BRACKET = 4,    /* the bracket of the one on */
};

typedef struct {
    u8 is_on; /* the run's switch, as the game took it in at boot */
    u8 page;
    u8 cursor[PORT_TOP_PAGES];
    /* the settings menu asked for: a count that only goes forward, which
     * the window follows, and the page it is to open on */
    u8 asks;
    u8 ask_page;
    /* the game's rows that can be chosen as the step last drew the page,
     * for the window to read */
    u8 rows_on;
    /* a session's (session.c, port_SessionInput): the game has been at
     * the select screen, and the frame and one where it came back to its
     * top menu after that, which ends a session whose rule says so (0:
     * not yet). In the state, so that a rollback takes it back. */
    u8 session_away;
    /* a room's match (PORT_SESSION_RULE_ONE_MATCH): who won it, 1 or 2
     * for the first or second pad, 3 for nobody; 0 while it goes on */
    u8 session_result;
    /* a page of the window's (the settings menu, the online pages) is up
     * over the menu or the fight's pause (PORT_TOP_COVER_...): the game
     * draws the menu's backdrop alone, and its wide panel under a page
     * with none of its own, takes no press and does not count the time to
     * its movie; under a page with a panel of its own it draws no pause
     * panel (port_TopMenuSetCovered) */
    u8 covered;
    u32 session_left;
    /* The pause's and the menu after a fight's two last rows, which
     * ReBushido's menus name "Return to Character Select" and "Return to
     * Main Menu" where the game's lettering says "Return to Sub Menu" and
     * "Return to Top Menu": the game leaves them out (hud.c) and the
     * window letters them (top_page.c). The frame they were last drawn
     * in (g_disp_frame_count), the panel's kind (HUD_PANEL_...), the row
     * under the cursor and the screen's y of the top of each row. */
    u32 panel_frame;
    u8 panel_kind;
    u8 panel_cursor;
    s16 panel_y[2];
    /* ... and the training page's and the group battle page's "Return to
     * Top Menu", which they name "Return to Main Menu" the same way
     * (PORT_TOP_LINE_...): the frame each was last drawn in, its place
     * (the left, the top and the width of the game's sheet) and whether
     * it is lit. */
    u32 line_frame[PORT_TOP_LINES];
    s16 line_place[PORT_TOP_LINES][3];
    u8 line_lit[PORT_TOP_LINES];
} PortTopMenu;

extern PortTopMenu g_port_top_menu;

/* ---- what the game calls (under RB_PORT) ---- */

/* At boot, before the options page would come up: the switch taken in.
 * TRUE if the page is not to be shown, its settings set from the run's
 * (main.c). */
extern s32 port_TopMenuBoot(void);
extern s32 port_TopMenuIsOn(void);
/* The top page again, its cursor where it was: the menu left for the
 * opening's movie. (Back from a mode the menu comes up on the page the
 * mode was chosen on, which is still the page.) */
extern void port_TopMenuReset(void);
/* The row under the cursor. */
extern const PortTopRow *port_TopMenuRow(void);
extern s32 port_TopMenuCursor(void);
/* The cursor a row on (`step` 1 or -1), round at the ends, over the rows
 * whose game row has its bit in `rows_on` (the game's g_menu_top). */
extern void port_TopMenuMove(s32 step, u32 rows_on);
/* Whether a row of the page is lit: one that can be chosen. */
extern s32 port_TopMenuRowIsOn(s32 row, u32 rows_on);
/* ... of any page, for the window, which reads the state the step left */
extern s32 port_TopRowIsLit(const PortTopRow *of, u32 rows_on);
/* The page changed: `page`, its cursor where it was. */
extern void port_TopMenuOpenPage(s32 page);
/* The page above the one up (the top page's is itself). */
extern s32 port_TopMenuParent(void);
/* The press of a session's own on this menu (session.c): on to
 * Multiplayer and its Versus, back from any other page. */
extern u16 port_TopMenuPilot(void);
/* The cursor of the page on its row of the kind `kind` (PORT_TOP_...). */
extern void port_TopMenuCursorOn(s32 kind);
/* The settings menu asked for (PORT_TOP_ASK_...). */
extern void port_TopMenuAsk(s32 page);
/* The game's options as the run's settings have them, into the menus'
 * record and the save's flags (menu_screen.c, menu_pages.c). */
extern void port_TopMenuTakeOptions(void);

/* What covers the top menu or the pause (`covered`): nothing, a page of
 * the window's in the game's 4:3 that the game's wide panel is drawn
 * under (the online pages, the tournament's bracket), or one with a panel
 * of its own (the settings menu, docs/UI.md, 7.5 and 7.6). */
enum {
    PORT_TOP_COVER_NONE = 0,
    PORT_TOP_COVER_GAME_PANEL = 1,
    PORT_TOP_COVER_OWN_PANEL = 2
};

/* Whether a page of the window's is up over the menu (`covered`): its
 * PORT_TOP_COVER_..., and whether it has a panel of its own. */
extern s32 port_TopMenuIsCovered(void);
extern s32 port_TopMenuPageHasPanel(void);
/* A row of the pause's or the after-fight menu's that the window letters
 * (`row` 0, back to character select, or 1, to the main menu), drawn at
 * the screen's `y` this frame. */
extern void port_TopMenuNotePanelRow(s32 row, s32 y, s32 panel, s32 cursor);
/* A line of another page's (PORT_TOP_LINE_...) left out for the window to
 * letter: its sheet, drawn at (`x`, `y`) this frame, lit or not. */
extern void port_TopMenuNoteLine(
    s32 line, const void *sheet, s32 x, s32 y, s32 is_lit);

/* ---- the game's menu sounds, for the window's pages ---- */

/* The three sounds the game's menus make (menu_pages.c): the cursor
 * moved, a row taken, a way back. The window's pages (the settings
 * menu, the online pages) ask for them as the game's menus would play
 * them. */
enum {
    PORT_TOP_SOUND_CURSOR = 0,
    PORT_TOP_SOUND_CONFIRM = 1,
    PORT_TOP_SOUND_CANCEL = 2,
    PORT_TOP_SOUNDS = 3,
};

/* One played, as the game's menus play it (snd_Play: it sounds at the
 * frame's flush of the queue). */
extern void port_TopMenuPlaySound(s32 sound);
/* The sounds the window asked for since the game last took its input:
 * asked outside the state (play_switches.c), and played by the game as
 * it takes its next input (pad.c, port_TakeInput), so that a replay
 * keeps them with that input (port_replay.h). -1 when there are none
 * left. */
extern void port_AskMenuSound(s32 sound);
extern s32 port_TakeMenuSound(void);
/* What covers the top menu (`covered`, PORT_TOP_COVER_...), asked
 * likewise and taken in as the game takes its next input, which a
 * replay keeps it with: -1 before the window asks. */
extern void port_AskTopMenuCover(s32 on);
extern s32 port_AskedTopMenuCover(void);
/* The game's own Bug fixes (g_rb_settings.bugfixes) as the settings menu
 * sets it: asked likewise, and taken in as the game takes its next input
 * (pad.c), never in the middle of a step, so that a replay's lead-in
 * keeps it with that input (port_replay.h, port_ReplayTookBugfixes).
 * port_AskedBugfixes is the take at input `input`: the value asked (and
 * no longer asked), -1 for none; a step run again takes what its first
 * run took. port_PendingBugfixes: the one asked and not taken yet, or
 * -1. */
extern void port_AskBugfixes(s32 on);
extern s32 port_AskedBugfixes(u32 input);
extern s32 port_PendingBugfixes(void);

/* ---- the run's switches, outside the state (play_switches.c) ---- */

/* The window's `menu`, `bugfixes` and the game's three options (the
 * save's SAVE_FLAG_... bits); `--menu` on the command line. */
extern void port_SetTopMenuSwitch(s32 on);
extern s32 port_GetTopMenuSwitch(void);
extern void port_SetBugfixesSwitch(s32 on);
extern s32 port_GetBugfixesSwitch(void);
extern void port_SetGameOptions(u32 flags);
extern u32 port_GetGameOptions(void);

#endif /* PORT_TOP_MENU_H */
