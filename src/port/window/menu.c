/* The native port's settings menu (menu.h; docs/PLAYING.md, "The settings
 * menu"): its pages, what a press does on each, the settings file kept in
 * step, and the menu drawn in the one look of the window's pages
 * (docs/UI.md, 7.6; ui_draw.c), the tournament's bracket in the look of
 * the game's own (page_look.c), which the window lays over the game's
 * picture. Only the
 * build with a window has this file; it holds nothing of the game's
 * state (sdl_menu.c: beside the running game, or with it stopped). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "menu.h"
#include "port_host.h"
#include "port_stats.h"
#include "port_tournament.h"
#include "shared.h"
#include "sdl_window.h"
#include "ui_draw.h"
#include "ui_style.h"
#include "update.h"

/* The settings file's text is read whole, with this much room beside it
 * to grow in, a line at a time, and never less room than TEXT_ROOM. */
#define TEXT_GROW 0x4000
#define TEXT_ROOM (0x10000 + TEXT_GROW)
/* a page's rows: the most is the Stats page's history, its fights and
 * Back */
#define ROWS_MAX 256
#define LABEL_BYTES 160
#define VALUE_BYTES 160
#define BUTTONS 14
/* the most settings whose values as the program started are kept */
#define CHOICES_KEPT 64

/* What marks the value built in, beside the cursor's setting. */
#define MENU_BUILT_IN "Built in"

enum {
    PAGE_MAIN,    /* the groups, Play online, back to the game, Quit */
    PAGE_GROUP,   /* one group's settings */
    PAGE_BUTTONS, /* one pad's */
    PAGE_ONLINE,  /* Play online: host or join a session of netplay */
    PAGE_UPDATE,  /* Updates: the newer release, its notes (update.h) */
    PAGE_REPLAYS, /* the replays kept, to watch (menu_replays.c) */
    PAGE_STATS,   /* the player's record (menu_stats.c): a view of it */
    /* a local tournament (tournament_page.c): the page it is begun from,
     * an entrant's, the bracket between matches */
    PAGE_TOURNAMENT,
    PAGE_ENTRANT,
    PAGE_BRACKET,
};

/* The settings of the picture, by name: a page over the game is seen
 * through while the cursor is on one (docs/UI.md, 7.6, "Live preview"). */
static const char * const g_menu_preview_settings[] = {
    "graphics",
    "image",
    "filter",
    "monitor",
    "resolution",
    "stage_mesh",
    "stage_props_mesh",
    "fighter_models",
    "joints",
    "shadows",
    "smooth_light",
    "lights",
    "reflections",
    "ambient_occlusion",
    "bloom",
    "tonemap",
    "effects",
    "sky",
    "see_through",
    "stage_lights",
    "effect_lights",
    "dressing",
    "stage_edge",
    "stage_kind",
    "time_of_day"};
#define PREVIEW_SETTINGS                                                       \
    ((s32)(sizeof(g_menu_preview_settings) /                                   \
           sizeof(g_menu_preview_settings[0])))

/* The tournament's page's own settings, by name, above its entrants. */
static const char * const g_menu_tournament_settings[] = {
    "tournament_entrants", "tournament_elimination", "tournament_seeding",
    "tournament_match"};
#define TOURNAMENT_SETTINGS 4
/* the menu's turns on the bracket before a test's picture of it */
#define BRACKET_SHOT_TURNS 12

/* What can be typed into a row of the Play online page. */
#define TYPED_BYTES PORT_NET_ADDRESS_BYTES

/* What a row of a page is. */
enum {
    ROW_GROUP,   /* a group's page: `index` the group */
    ROW_CHOICE,  /* a setting of port_FindChoice: `index` */
    ROW_BUTTONS, /* a pad's buttons: `index` the pad */
    ROW_CLOSE,
    ROW_BUTTON, /* a button of the pad: `index` into g_port_menu_buttons */
    ROW_RESET,  /* the pad's buttons back to the layout's */
    ROW_BACK,
    ROW_ONLINE,   /* the Play online page */
    ROW_NET_ITEM, /* the Play online page's: `index` its item (menu_online.c) */
    ROW_QUIT,     /* the program ended, the settings kept */
    ROW_UPDATES,  /* the Updates page */
    ROW_UPDATE_CHECK, /* ask the releases now */
    ROW_UPDATE_NOW,   /* download the newer one, or restart into it */
    ROW_UPDATE_LATER, /* its notice not shown again */
    ROW_UPDATE_NOTE,  /* a line of its notes: `index`, -1 their heading */
    ROW_REPLAYS,      /* the Replays page */
    ROW_REPLAY,       /* a replay of it: `index` its row (menu_replays.c) */
    ROW_FILM,         /* the film being made of one, or the last one's end */
    ROW_STATS,        /* the Stats page */
    ROW_STATS_VIEW,   /* a list of it: `index` the view (menu.h) */
    ROW_STAT_LINE,    /* a line of a view: `index` (menu_stats.c) */
    ROW_STAT_FIGHT,   /* a fight of the history: `index` its row */
    ROW_TOUR_ITEM,    /* a tournament page's: `index` its item */
};

typedef struct {
    s32 kind;
    s32 index;
} MenuRow;

/* The pads' buttons in the order the page shows them, and their names in
 * the file (window.h, port_FindPadButton) and on the page. */
static const char * const g_port_menu_buttons[BUTTONS][2] = {
    {"up", "Up"},         {"down", "Down"},
    {"left", "Left"},     {"right", "Right"},
    {"cross", "Cross"},   {"circle", "Circle"},
    {"square", "Square"}, {"triangle", "Triangle"},
    {"l1", "L1"},         {"r1", "R1"},
    {"l2", "L2"},         {"r2", "R2"},
    {"start", "Start"},   {"select", "Select"},
};

static struct {
    s32 is_open;
    s32 page;
    s32 group; /* PAGE_GROUP's */
    s32 pad;   /* PAGE_BUTTONS's */
    MenuRow rows[ROWS_MAX];
    s32 row_count;
    s32 cursor;
    s32 main_cursor;  /* where the cursor was on the first page */
    s32 group_cursor; /* ... and on the group's page */
    /* the page the next opening is on, and this one's (PORT_MENU_OPEN_...) */
    s32 open_on;
    s32 opened_on;
    s32 first;      /* the first row in view */
    s32 side_first; /* ... of the first page's column beside a page */
    s32 is_capturing;
    /* a row of the Play online page being typed into, and what is typed */
    s32 is_typing;
    char typed[TYPED_BYTES];
    s32 changed; /* the file's text was changed since it was read */
    char note[LABEL_BYTES];
    char path[1024];
    char *text;
    size_t text_room; /* what `text` has room for, its zero too */
    /* each choice's value as the program started, for what waits on a
     * restart */
    s32 has_start;
    s32 start[CHOICES_KEPT];
    s32 font_ok;
    /* the updater's view the Updates page was built for */
    s32 update_generation;
    /* whether the Replays page was built with its row of the film */
    s32 film_shown;
    /* the Stats page's view, where its totals' cursor was, and the
     * record's count of changes it was built for */
    s32 stats_view;
    s32 stats_cursor;
    u32 stats_generation;
    /* the tournament's pages: the bracket's count of changes the page was
     * built for, where the setup page's cursor was, the bracket's turns
     * since it came up and whether a test's picture of it was taken */
    u32 tour_generation;
    s32 tour_cursor;
    s32 bracket_turns;
    s32 bracket_shot;
    /* frames since the cursor last moved (its glow), and of the page's
     * fade in */
    s32 pulse;
    s32 fade;
} g_menu;

/* Defined further down. */
static void port_MenuClose(void);

/* ---- the pages ---- */

static void port_MenuBuild(s32 page, s32 cursor);

/* The Replays page built again where its row of the film comes or goes,
 * the cursor kept on the row it was on. */
static void port_MenuFollowFilm(void) {
    s32 shown = port_ReplaysFilmShown();

    if (g_menu.page != PAGE_REPLAYS || shown == g_menu.film_shown) {
        return;
    }
    port_MenuBuild(PAGE_REPLAYS, g_menu.cursor + (shown               ? 1
                                                  : g_menu.cursor > 0 ? -1
                                                                      : 0));
}

static void port_MenuAddRow(s32 kind, s32 index) {
    if (g_menu.row_count < ROWS_MAX) {
        g_menu.rows[g_menu.row_count].kind = kind;
        g_menu.rows[g_menu.row_count].index = index;
        g_menu.row_count++;
    }
}

/* A row put in a list of `most`, after `count` of them: the count. */
static s32 port_MenuListRow(
    MenuRow *rows, s32 count, s32 most, s32 kind, s32 index) {
    if (count < most) {
        rows[count].kind = kind;
        rows[count].index = index;
        count++;
    }
    return count;
}

/* The first page's rows: the groups, then the other pages and the ways
 * out. Their count. */
static s32 port_MenuMainRows(MenuRow *rows, s32 most) {
    s32 count = 0;
    s32 group;

    for (group = 0; group < PORT_CHOICE_GROUPS; group++) {
        if (port_FindChoiceGroup(group)->count > 0 ||
            group == PORT_MENU_CONTROLS - 1) {
            count = port_MenuListRow(rows, count, most, ROW_GROUP, group);
        }
    }
    /* Replays above Play online: Play online stays the third row up
     * from the first, where the tests reach it (tools/port_net.py) */
    count = port_MenuListRow(rows, count, most, ROW_REPLAYS, 0);
    count = port_MenuListRow(rows, count, most, ROW_STATS, 0);
    count = port_MenuListRow(rows, count, most, ROW_ONLINE, 0);
    count = port_MenuListRow(rows, count, most, ROW_UPDATES, 0);
    count = port_MenuListRow(rows, count, most, ROW_CLOSE, 0);
    return port_MenuListRow(rows, count, most, ROW_QUIT, 0);
}

/* A group's rows: its settings, a pad's buttons for Controls, and Back. */
static s32 port_MenuGroupRows(s32 group, MenuRow *rows, s32 most) {
    const PortChoiceGroup *of = port_FindChoiceGroup(group);
    s32 count = 0;
    s32 i;

    for (i = 0; i < of->count; i++) {
        count = port_MenuListRow(rows, count, most, ROW_CHOICE, of->first + i);
    }
    if (group == PORT_MENU_CONTROLS - 1) {
        for (i = 0; i < PORT_WINDOW_PADS; i++) {
            count = port_MenuListRow(rows, count, most, ROW_BUTTONS, i);
        }
    }
    return port_MenuListRow(rows, count, most, ROW_BACK, 0);
}

static void port_MenuBuild(s32 page, s32 cursor) {
    s32 i;

    /* nothing of the updater's while Play online is up (update.h) */
    if (page == PAGE_ONLINE || g_menu.page == PAGE_ONLINE) {
        port_UpdateSetOnline(page == PAGE_ONLINE);
    }
    if (page != g_menu.page) {
        /* another page fades in, as the game's pages come up */
        g_menu.fade = 0;
        g_menu.bracket_turns = 0;
        g_menu.bracket_shot = FALSE;
    }
    g_menu.page = page;
    g_menu.pulse = 0;
    g_menu.row_count = 0;
    if (page == PAGE_MAIN) {
        g_menu.row_count = port_MenuMainRows(g_menu.rows, ROWS_MAX);
    } else if (page == PAGE_GROUP) {
        g_menu.row_count =
            port_MenuGroupRows(g_menu.group, g_menu.rows, ROWS_MAX);
    } else if (page == PAGE_UPDATE) {
        PortUpdateView view;

        port_UpdateGetView(&view);
        g_menu.update_generation = view.generation;
        port_MenuAddRow(ROW_UPDATE_CHECK, 0);
        if (view.status == PORT_UPDATE_AVAILABLE ||
            view.status == PORT_UPDATE_DOWNLOADING ||
            view.status == PORT_UPDATE_READY ||
            (view.status == PORT_UPDATE_FAILED && view.version[0] != 0 &&
             port_UpdateCompareVersions(view.version, view.own) > 0)) {
            port_MenuAddRow(ROW_UPDATE_NOW, 0);
        }
        if (view.status == PORT_UPDATE_AVAILABLE ||
            view.status == PORT_UPDATE_TOO_NEW) {
            port_MenuAddRow(ROW_UPDATE_LATER, 0);
        }
        if (view.version[0] != 0 && view.note_count > 0 &&
            port_UpdateCompareVersions(view.version, view.own) > 0) {
            port_MenuAddRow(ROW_UPDATE_NOTE, -1);
            for (i = 0; i < view.note_count; i++) {
                port_MenuAddRow(ROW_UPDATE_NOTE, i);
            }
        }
        port_MenuAddRow(ROW_BACK, 0);
    } else if (page == PAGE_ONLINE) {
        s32 items[PORT_ONLINE_ITEMS_MAX];
        s32 count = port_OnlineItems(items, PORT_ONLINE_ITEMS_MAX);

        for (i = 0; i < count; i++) {
            port_MenuAddRow(ROW_NET_ITEM, items[i]);
        }
        port_MenuAddRow(ROW_BACK, 0);
    } else if (page == PAGE_REPLAYS) {
        s32 count = port_ReplaysItems();
        s32 setting;

        /* the film being made, above the replays; its two settings below
         * them */
        g_menu.film_shown = port_ReplaysFilmShown();
        if (g_menu.film_shown) {
            port_MenuAddRow(ROW_FILM, 0);
        }
        for (i = 0; i < count && i < ROWS_MAX - 2 - PORT_REPLAYS_FILM_SETTINGS;
             i++) {
            port_MenuAddRow(ROW_REPLAY, i);
        }
        if (count == 0) {
            port_MenuAddRow(ROW_REPLAY, -1);
        }
        for (setting = 0; setting < PORT_REPLAYS_FILM_SETTINGS; setting++) {
            for (i = 0; i < port_CountChoices(); i++) {
                if (strcmp(port_FindChoice(i)->name,
                           g_port_replays_film_settings[setting]) == 0) {
                    port_MenuAddRow(ROW_CHOICE, i);
                }
            }
        }
        port_MenuAddRow(ROW_BACK, 0);
    } else if (page == PAGE_STATS) {
        s32 count = port_StatsPageItems(g_menu.stats_view);
        /* the totals' last lines open the lists */
        s32 lists = g_menu.stats_view == PORT_STATS_VIEW_TOTALS
                        ? PORT_STATS_VIEWS - 1
                        : 0;

        g_menu.stats_generation = port_StatsGeneration();
        for (i = 0; i < count && i < ROWS_MAX - 1; i++) {
            if (g_menu.stats_view == PORT_STATS_VIEW_HISTORY) {
                port_MenuAddRow(ROW_STAT_FIGHT, i);
            } else if (i >= count - lists) {
                port_MenuAddRow(ROW_STATS_VIEW,
                                PORT_STATS_VIEW_FIGHTERS + i - (count - lists));
            } else {
                port_MenuAddRow(ROW_STAT_LINE, i);
            }
        }
        if (count == 0) {
            port_MenuAddRow(g_menu.stats_view == PORT_STATS_VIEW_HISTORY
                                ? ROW_STAT_FIGHT
                                : ROW_STAT_LINE,
                            -1);
        }
        port_MenuAddRow(ROW_BACK, 0);
    } else if (page == PAGE_TOURNAMENT || page == PAGE_ENTRANT ||
               page == PAGE_BRACKET) {
        s32 items[PORT_TOUR_ITEMS_MAX];
        s32 count = port_TournamentPageItems(
            page == PAGE_TOURNAMENT ? PORT_TOUR_PAGE_SETUP
            : page == PAGE_ENTRANT  ? PORT_TOUR_PAGE_ENTRANT
                                    : PORT_TOUR_PAGE_BRACKET,
            items, PORT_TOUR_ITEMS_MAX);
        s32 setting;

        g_menu.tour_generation = port_TournamentPageGeneration();
        if (page == PAGE_TOURNAMENT) {
            for (setting = 0; setting < TOURNAMENT_SETTINGS; setting++) {
                for (i = 0; i < port_CountChoices(); i++) {
                    if (strcmp(port_FindChoice(i)->name,
                               g_menu_tournament_settings[setting]) == 0) {
                        port_MenuAddRow(ROW_CHOICE, i);
                    }
                }
            }
        }
        for (i = 0; i < count; i++) {
            port_MenuAddRow(ROW_TOUR_ITEM, items[i]);
        }
        if (page != PAGE_BRACKET || count == 0) {
            /* (the bracket's page before the game has begun it: Back
             * alone) */
            port_MenuAddRow(ROW_BACK, 0);
        }
    } else {
        for (i = 0; i < BUTTONS; i++) {
            port_MenuAddRow(ROW_BUTTON, i);
        }
        port_MenuAddRow(ROW_RESET, 0);
        port_MenuAddRow(ROW_BACK, 0);
    }
    g_menu.cursor = cursor;
    if (g_menu.cursor >= g_menu.row_count) {
        g_menu.cursor = g_menu.row_count - 1;
    }
    g_menu.first = 0;
}

/* ---- the settings file ---- */

/* The file read whole, however long: what is not read would be lost as
 * the menu writes the file again. */
static void port_MenuReadFile(void) {
    FILE *file = fopen(g_menu.path, "rb");
    s64 length = 0;
    size_t room;
    size_t got = 0;

    if (file != NULL && fseek(file, 0, SEEK_END) == 0) {
        length = ftell(file);
        if (length < 0 || fseek(file, 0, SEEK_SET) != 0) {
            length = 0;
        }
    }
    room = (size_t)length + TEXT_GROW;
    if (room < TEXT_ROOM) {
        room = TEXT_ROOM;
    }
    if (g_menu.text == NULL || g_menu.text_room < room) {
        free(g_menu.text);
        g_menu.text = malloc(room);
        g_menu.text_room = g_menu.text != NULL ? room : 0;
    }
    if (g_menu.text == NULL) {
        /* no text: nothing is written over the file either */
        if (file != NULL) {
            fclose(file);
        }
        return;
    }
    if (file != NULL) {
        got = fread(g_menu.text, 1, (size_t)length, file);
        fclose(file);
    }
    g_menu.text[got] = 0;
    g_menu.changed = FALSE;
}

/* what the file is written as before it takes the file's place */
#define NEW_SUFFIX ".new"

/* The text written beside the file and put in its place whole: a
 * program stopped while it writes leaves the file as it was. */
static void port_MenuWriteFile(void) {
    char part[sizeof(g_menu.path) + sizeof(NEW_SUFFIX)];
    FILE *file;
    size_t size;
    s32 ok;

    if (!g_menu.changed || g_menu.text == NULL) {
        return;
    }
    size = strlen(g_menu.text);
    snprintf(part, sizeof(part), "%s" NEW_SUFFIX, g_menu.path);
    file = fopen(part, "wb");
    ok = file != NULL && fwrite(g_menu.text, 1, size, file) == size;
    if (file != NULL && fclose(file) != 0) {
        ok = FALSE;
    }
    if (!ok || !port_HostRename(part, g_menu.path)) {
        port_Say("settings menu: %s cannot be written", g_menu.path);
        if (file != NULL) {
            port_HostRemove(part);
        }
        return;
    }
    g_menu.changed = FALSE;
    port_Say("settings menu: the settings are kept in %s", g_menu.path);
    port_ToastSay(FALSE, "Settings kept");
}

/* A line of the file changed; the note says so where it cannot be. */
void port_MenuSetLine(const char *name, const char *value) {
    if (g_menu.text == NULL ||
        !port_SetSettingText(g_menu.text, (u32)g_menu.text_room, name, value)) {
        snprintf(g_menu.note, sizeof(g_menu.note),
                 "The settings file is full: %s is not kept", name);
        return;
    }
    g_menu.changed = TRUE;
}

/* The bindings of the settings, made again from the file's text: the
 * layout, then the file's own lines, as the program read them as it
 * started. The rest of the settings are left as they are. */
static void port_MenuReadBindings(void) {
    static PortSettings g_read;
    size_t length = strlen(g_menu.text) + 1;
    char *copy = malloc(length);
    s32 i;

    if (copy == NULL) {
        return;
    }
    port_SetDefaultSettings(&g_read, port_LookUpName);
    memcpy(copy, g_menu.text, length);
    port_ReadSettings(&g_read, copy, port_LookUpName, NULL);
    free(copy);
    for (i = 0; i < g_read.count; i++) {
        g_port_settings.bindings[i] = g_read.bindings[i];
    }
    g_port_settings.count = g_read.count;
    g_port_settings.layout = g_read.layout;
    g_port_settings.own_controls = g_read.own_controls;
}

/* ---- what a row shows ---- */

static s32 port_MenuChoiceValue(s32 choice) {
    if (strcmp(port_FindChoice(choice)->name, "graphics") == 0) {
        return port_WindowIsRemastered() ? 1 : 0;
    }
    if (strcmp(port_FindChoice(choice)->name, "bugfixes") == 0) {
        /* the game's own, which the options page at boot may have set */
        return port_GetBugfixes() ? 1 : 0;
    }
    return port_GetChoice(&g_port_settings, choice);
}

/* What presses a pad's button, by kind: the keys (`keys` 1) or the
 * controller's, joined by commas; "nothing" for none. */
static void port_MenuBindingsOf(
    s32 pad, u32 button, s32 keys, char *out, u32 room) {
    char value[VALUE_BYTES];
    u32 used = 0;
    s32 i;

    out[0] = 0;
    for (i = 0; i < g_port_settings.count; i++) {
        const PortBinding *binding = &g_port_settings.bindings[i];
        const char *shown;

        if (binding->pad != pad || binding->button != button ||
            (binding->source == PORT_SOURCE_KEY) != keys) {
            continue;
        }
        port_DescribeBinding(binding, value, sizeof(value));
        /* `key Z` is Z; `pad a` is Pad a */
        shown = strncmp(value, "key ", 4) == 0 ? value + 4 : value;
        if (strncmp(value, "pad ", 4) == 0) {
            value[0] = 'P';
        }
        used += (u32)snprintf(
            out + used, room - used, "%s%s", used == 0 ? "" : ", ", shown);
        if (used >= room) {
            break;
        }
    }
    if (out[0] == 0) {
        snprintf(out, room, "nothing");
    }
}

/* A row of the Updates page, or the first page's row of it. */
static void port_MenuDescribeUpdate(
    const MenuRow *row, char *label, char *value) {
    PortUpdateView view;
    const char *status;

    port_UpdateGetView(&view);
    switch (view.status) {
    case PORT_UPDATE_OFF:
        status = "off";
        break;
    case PORT_UPDATE_CHECKING:
        status = "asking...";
        break;
    case PORT_UPDATE_UP_TO_DATE:
        status = "up to date";
        break;
    case PORT_UPDATE_AVAILABLE:
    case PORT_UPDATE_TOO_NEW:
        status = "a newer version";
        break;
    case PORT_UPDATE_DOWNLOADING:
        status = "downloading";
        break;
    case PORT_UPDATE_READY:
        status = "ready to install";
        break;
    case PORT_UPDATE_FAILED:
        status = "it did not work";
        break;
    default:
        status = "not asked yet";
        break;
    }
    switch (row->kind) {
    case ROW_UPDATES:
        snprintf(label, LABEL_BYTES, "Updates");
        if (view.status == PORT_UPDATE_AVAILABLE ||
            view.status == PORT_UPDATE_READY ||
            view.status == PORT_UPDATE_TOO_NEW) {
            snprintf(value, VALUE_BYTES, "%s: %s  ...", view.version, status);
        } else {
            snprintf(value, VALUE_BYTES, "%s  ...", status);
        }
        break;
    case ROW_UPDATE_CHECK:
        snprintf(label, LABEL_BYTES, "Check for updates now");
        if (view.status == PORT_UPDATE_OFF ||
            view.status == PORT_UPDATE_FAILED) {
            snprintf(value, VALUE_BYTES, "%s: %s", status, view.text);
        } else if (view.status == PORT_UPDATE_UP_TO_DATE) {
            snprintf(value, VALUE_BYTES, "up to date: %s", view.own);
        } else if (view.version[0] != 0 &&
                   port_UpdateCompareVersions(view.version, view.own) > 0) {
            snprintf(
                value, VALUE_BYTES, "%s; this is %s", view.version, view.own);
        } else {
            snprintf(value, VALUE_BYTES, "%s; this is %s", status, view.own);
        }
        break;
    case ROW_UPDATE_NOW:
        if (view.status == PORT_UPDATE_READY) {
            snprintf(
                label, LABEL_BYTES, "Restart and install %s", view.version);
        } else if (view.status == PORT_UPDATE_DOWNLOADING) {
            snprintf(label, LABEL_BYTES, "Downloading %s", view.version);
            snprintf(value, VALUE_BYTES, "%d%%", view.permille / 10);
        } else if (view.status == PORT_UPDATE_FAILED) {
            snprintf(
                label, LABEL_BYTES, "Try the update to %s again", view.version);
        } else {
            snprintf(label, LABEL_BYTES, "Update now to %s", view.version);
        }
        break;
    case ROW_UPDATE_LATER:
        snprintf(label, LABEL_BYTES, "Later");
        break;
    default:
        if (row->index < 0) {
            snprintf(label, LABEL_BYTES, "What's new in %s:", view.version);
        } else if (row->index < view.note_count) {
            snprintf(label, LABEL_BYTES, "    %s", view.notes[row->index]);
        } else {
            label[0] = 0;
        }
        break;
    }
}

static void port_MenuDescribe(
    const MenuRow *row, char *label, char *value, s32 *is_arrows) {
    *is_arrows = FALSE;
    value[0] = 0;
    switch (row->kind) {
    case ROW_GROUP:
        snprintf(
            label, LABEL_BYTES, "%s", port_FindChoiceGroup(row->index)->title);
        snprintf(value, VALUE_BYTES, "...");
        break;
    case ROW_CHOICE: {
        const PortChoice *choice = port_FindChoice(row->index);
        s32 now = port_MenuChoiceValue(row->index);

        snprintf(label, LABEL_BYTES, "%s", choice->label);
        snprintf(value, VALUE_BYTES, "%s",
                 now >= 0 ? choice->shown[now] : "(the file's own)");
        *is_arrows = TRUE;
        break;
    }
    case ROW_BUTTONS:
        snprintf(label, LABEL_BYTES, "Player %d's buttons", row->index + 1);
        snprintf(value, VALUE_BYTES, "...");
        break;
    case ROW_CLOSE:
        snprintf(label, LABEL_BYTES, "Back to the game");
        break;
    case ROW_QUIT:
        snprintf(label, LABEL_BYTES, "Quit ReBushido");
        break;
    case ROW_BUTTON: {
        u32 mask = port_FindPadButton(g_port_menu_buttons[row->index][0]);
        char keys[VALUE_BYTES];
        char pads[VALUE_BYTES];

        port_MenuBindingsOf(g_menu.pad, mask, TRUE, keys, sizeof(keys));
        port_MenuBindingsOf(g_menu.pad, mask, FALSE, pads, sizeof(pads));
        snprintf(label, LABEL_BYTES, "%s", g_port_menu_buttons[row->index][1]);
        snprintf(value, VALUE_BYTES, "%s   |   %s", keys, pads);
        break;
    }
    case ROW_RESET:
        snprintf(label, LABEL_BYTES, "All back to the layout's own");
        break;
    case ROW_ONLINE:
        snprintf(label, LABEL_BYTES, "Play online");
        snprintf(value, VALUE_BYTES, "...");
        break;
    case ROW_UPDATES:
    case ROW_UPDATE_CHECK:
    case ROW_UPDATE_NOW:
    case ROW_UPDATE_LATER:
    case ROW_UPDATE_NOTE:
        port_MenuDescribeUpdate(row, label, value);
        break;
    case ROW_REPLAYS:
        snprintf(label, LABEL_BYTES, "Replays");
        snprintf(value, VALUE_BYTES, "...");
        break;
    case ROW_REPLAY:
        port_ReplaysDescribe(
            row->index, label, LABEL_BYTES, value, VALUE_BYTES);
        break;
    case ROW_FILM:
        port_ReplaysFilmDescribe(label, LABEL_BYTES, value, VALUE_BYTES);
        break;
    case ROW_STATS:
    case ROW_STATS_VIEW:
        snprintf(
            label, LABEL_BYTES, "%s",
            port_StatsViewName(
                row->kind == ROW_STATS ? PORT_STATS_VIEW_TOTALS : row->index));
        snprintf(value, VALUE_BYTES, "...");
        break;
    case ROW_STAT_LINE:
    case ROW_STAT_FIGHT:
        port_StatsPageDescribe(g_menu.stats_view, row->index, label,
                               LABEL_BYTES, value, VALUE_BYTES);
        *is_arrows = row->kind == ROW_STAT_LINE &&
                     port_StatsPageIsArrows(g_menu.stats_view, row->index);
        break;
    case ROW_TOUR_ITEM:
        port_TournamentPageDescribe(
            row->index,
            g_menu.is_typing && row == &g_menu.rows[g_menu.cursor]
                ? g_menu.typed
                : NULL,
            label, LABEL_BYTES, value, VALUE_BYTES, is_arrows);
        break;
    case ROW_NET_ITEM:
        port_OnlineDescribe(
            row->index,
            g_menu.is_typing && row == &g_menu.rows[g_menu.cursor]
                ? g_menu.typed
                : NULL,
            label, LABEL_BYTES, value, VALUE_BYTES, is_arrows);
        break;
    default:
        snprintf(label, LABEL_BYTES, "Back");
        break;
    }
}

/* The line under the rows about the cursor's. */
static const char *port_MenuHelp(void) {
    const MenuRow *row = &g_menu.rows[g_menu.cursor];

    if (g_menu.is_capturing) {
        return "Press a key, or a button of a controller. Escape: leave it "
               "as it is";
    }
    switch (row->kind) {
    case ROW_GROUP:
        return port_FindChoiceGroup(row->index)->help;
    case ROW_CHOICE:
        return port_FindChoice(row->index)->help;
    case ROW_CLOSE:
        return "The settings closed; the game goes on where it was";
    case ROW_BACK:
        return "Back to the page before";
    case ROW_BUTTONS:
        return "Which keys and controller buttons press each button";
    case ROW_BUTTON:
        return "Enter / Cross: bind a key or a button.  Delete / Square: "
               "back to the layout's";
    case ROW_RESET:
        return "Every button of this player back to the layout's own";
    case ROW_ONLINE:
        return "Rollback netplay with another PC: host a game, or join one";
    case ROW_NET_ITEM:
        return port_OnlineHelp(row->index, g_menu.is_typing);
    case ROW_TOUR_ITEM:
        return port_TournamentPageHelp(row->index, g_menu.is_typing);
    case ROW_UPDATES:
        return "Whether there is a newer ReBushido, what is new in it, and "
               "installing it";
    case ROW_UPDATE_CHECK:
        return "Asks the releases now, whatever the Updates setting says";
    case ROW_UPDATE_NOW: {
        PortUpdateView view;

        port_UpdateGetView(&view);
        return view.status == PORT_UPDATE_READY
                   ? "The program ends, the new version is put in place and "
                     "started; your settings, cards and mods are kept"
               : view.status == PORT_UPDATE_DOWNLOADING
                   ? "Downloaded beside the program, each file held to the "
                     "release's signed manifest"
                   : "Downloads it beside the program; it is installed when "
                     "you restart";
    }
    case ROW_UPDATE_LATER:
        return "The main menu's notice is not shown again for this version";
    case ROW_UPDATE_NOTE:
        return "The release's notes, signed with it";
    case ROW_REPLAYS:
        return "The fights kept as replays: watch one again";
    case ROW_REPLAY:
        return port_ReplaysHelp(row->index);
    case ROW_FILM:
        return port_ReplaysFilmHelp();
    case ROW_STATS:
        return "Your record: fights and matches won and lost, by fighter, "
               "weapon, stage, mode and opponent, the kills, the history";
    case ROW_STATS_VIEW:
        return "Enter / Cross: the list";
    case ROW_STAT_LINE:
    case ROW_STAT_FIGHT:
        return port_StatsPageHelp(g_menu.stats_view, row->index);
    case ROW_QUIT:
        return "The program ends (closing the window does too); the "
               "settings are kept";
    default:
        return "";
    }
}

/* ---- the Play online page ---- */

/* What was typed into the row under the cursor, kept: FALSE if it is
 * not what that row takes (menu_online.c says why in the note). */
static s32 port_MenuKeepTyped(void) {
    const MenuRow *row = &g_menu.rows[g_menu.cursor];
    s32 page_cursor = g_menu.cursor;
    s32 what;

    if (row->kind == ROW_TOUR_ITEM) {
        /* an entrant's name */
        return port_TournamentPageKeep(row->index, g_menu.typed);
    }
    what = port_OnlineKeep(
        row->index, g_menu.typed, g_menu.note, sizeof(g_menu.note));

    if (what == PORT_ONLINE_REBUILD && g_menu.is_open) {
        port_MenuBuild(PAGE_ONLINE, page_cursor);
    }
    return what >= 0;
}

void port_MenuLeave(void) { port_MenuClose(); }

s32 port_MenuIsTyping(void) { return g_menu.is_open && g_menu.is_typing; }

void port_MenuType(char c) {
    u32 length = (u32)strlen(g_menu.typed);

    if (!port_MenuIsTyping()) {
        return;
    }
    if (c == '\b') {
        if (length != 0) {
            g_menu.typed[length - 1] = 0;
        }
    } else if (c == '\n') {
        g_menu.is_typing = FALSE;
        if (!port_MenuKeepTyped() && g_menu.note[0] == 0) {
            snprintf(
                g_menu.note, sizeof(g_menu.note), "Not kept: %s", g_menu.typed);
        }
    } else if (length + 1 < sizeof(g_menu.typed) &&
               length + 1 < PORT_TOURNAMENT_NAME_BYTES &&
               g_menu.rows[g_menu.cursor].kind == ROW_TOUR_ITEM &&
               port_TournamentPageTakes(g_menu.rows[g_menu.cursor].index, c)) {
        g_menu.typed[length] = c;
        g_menu.typed[length + 1] = 0;
    } else if (length + 1 < sizeof(g_menu.typed) &&
               g_menu.rows[g_menu.cursor].kind == ROW_NET_ITEM &&
               port_OnlineTakes(g_menu.rows[g_menu.cursor].index, c)) {
        g_menu.typed[length] = c;
        g_menu.typed[length + 1] = 0;
    }
}

/* ---- presses ---- */

/* A setting given a value of its own (`next`), kept in the file and
 * taken at once where it can be. */
static void port_MenuSetChoice(s32 choice, s32 next) {
    const PortChoice *of = port_FindChoice(choice);

    if (strcmp(of->name, "graphics") == 0) {
        port_WindowSetRemastered(next == 1);
    } else if (!port_SetChoice(&g_port_settings, choice, next)) {
        return;
    }
    /* the game's own options page sounds its cursor as a value changes */
    port_PageSound(PORT_PAGE_SOUND_CURSOR);
    port_MenuSetLine(of->name, of->words[next]);
    if (of->takes == PORT_TAKES_NOW) {
        port_WindowApplyChoice(choice);
    }
    if (g_menu.page == PAGE_TOURNAMENT) {
        /* (more entrants or fewer) */
        port_MenuBuild(PAGE_TOURNAMENT, g_menu.cursor);
    }
}

static void port_MenuStepChoice(s32 choice, s32 step) {
    port_MenuSetChoice(
        choice, port_StepChoice(choice, port_MenuChoiceValue(choice), step));
}

/* Whether the page is drawn beside the first page's column: opened on
 * the first page, and one of the pages its rows open (docs/UI.md, 7.6). */
static s32 port_MenuHasSide(void) {
    return g_menu.opened_on == PORT_MENU_OPEN_MAIN &&
           (g_menu.page == PAGE_MAIN || g_menu.page == PAGE_GROUP ||
            g_menu.page == PAGE_BUTTONS || g_menu.page == PAGE_UPDATE ||
            g_menu.page == PAGE_REPLAYS || g_menu.page == PAGE_STATS ||
            g_menu.page == PAGE_ONLINE);
}

/* L1 or R1 (`step`): the group before or after, from anywhere beside
 * the first page's column; on the first page the cursor goes to it. */
static void port_MenuStepGroup(s32 step) {
    MenuRow rows[ROWS_MAX];
    s32 count;
    s32 at;
    s32 i;

    if (!port_MenuHasSide()) {
        return;
    }
    count = port_MenuMainRows(rows, ROWS_MAX);
    at = g_menu.page == PAGE_MAIN ? g_menu.cursor : g_menu.main_cursor;
    for (i = 0; i < count; i++) {
        at = (at + step + count) % count;
        if (rows[at].kind == ROW_GROUP) {
            break;
        }
    }
    if (rows[at].kind != ROW_GROUP) {
        return;
    }
    port_PageSound(PORT_PAGE_SOUND_CURSOR);
    if (g_menu.page == PAGE_MAIN) {
        g_menu.cursor = at;
        g_menu.pulse = 0;
        return;
    }
    g_menu.main_cursor = at;
    g_menu.group = rows[at].index;
    port_MenuBuild(PAGE_GROUP, 0);
}

static void port_MenuMove(s32 step) {
    if (g_menu.row_count > 1) {
        g_menu.cursor =
            (g_menu.cursor + step + g_menu.row_count) % g_menu.row_count;
        g_menu.pulse = 0;
        port_PageSound(PORT_PAGE_SOUND_CURSOR);
    }
}

/* Back a page: from a pad's buttons to the controls, from a group's page
 * or Play online to the first page, and from the first page (or a Play
 * online page the menu was opened on) out of the menu. */
static void port_MenuBack(void) {
    if (g_menu.page == PAGE_ENTRANT) {
        port_MenuBuild(PAGE_TOURNAMENT, g_menu.tour_cursor);
        return;
    }
    if (g_menu.page == PAGE_BRACKET ||
        (g_menu.page == PAGE_TOURNAMENT &&
         g_menu.opened_on == PORT_MENU_OPEN_TOURNAMENT)) {
        /* to the main menu, whose Tournament comes back */
        port_MenuClose();
        return;
    }
    if (g_menu.page == PAGE_BUTTONS) {
        port_MenuBuild(PAGE_GROUP, g_menu.group_cursor);
    } else if (g_menu.page == PAGE_STATS &&
               g_menu.stats_view != PORT_STATS_VIEW_TOTALS) {
        /* a list: back to the totals, on its row */
        g_menu.stats_view = PORT_STATS_VIEW_TOTALS;
        port_MenuBuild(PAGE_STATS, g_menu.stats_cursor);
    } else if (g_menu.page == PAGE_GROUP || g_menu.page == PAGE_UPDATE ||
               g_menu.page == PAGE_REPLAYS || g_menu.page == PAGE_STATS ||
               (g_menu.page == PAGE_ONLINE &&
                g_menu.opened_on != PORT_MENU_OPEN_ONLINE)) {
        if (g_menu.page == PAGE_GROUP &&
            g_menu.opened_on == PORT_MENU_OPEN_TRAINING) {
            /* opened on it (Training Options): Back out of the menu */
            port_MenuClose();
            return;
        }
        port_MenuBuild(PAGE_MAIN, g_menu.main_cursor);
    } else {
        port_MenuClose();
    }
}

/* The cursor's button of the pad's page: its name in the file
 * (`p1.cross`). */
static void port_MenuButtonName(char *out, u32 room) {
    snprintf(out, room, "p%d.%s", g_menu.pad + 1,
             g_port_menu_buttons[g_menu.rows[g_menu.cursor].index][0]);
}

static void port_MenuClose(void) {
    port_MenuWriteFile();
    if (g_menu.page == PAGE_ONLINE) {
        port_UpdateSetOnline(FALSE);
    }
    g_menu.is_open = FALSE;
    g_menu.is_capturing = FALSE;
}

static void port_MenuAccept(void) {
    const MenuRow *row = &g_menu.rows[g_menu.cursor];

    switch (row->kind) {
    case ROW_GROUP:
        g_menu.main_cursor = g_menu.cursor;
        g_menu.group = row->index;
        port_MenuBuild(PAGE_GROUP, 0);
        break;
    case ROW_CHOICE:
        port_MenuStepChoice(row->index, 1);
        break;
    case ROW_BUTTONS:
        g_menu.group_cursor = g_menu.cursor;
        g_menu.pad = row->index;
        port_MenuBuild(PAGE_BUTTONS, 0);
        break;
    case ROW_CLOSE:
        port_MenuClose();
        break;
    case ROW_BUTTON:
        g_menu.is_capturing = TRUE;
        break;
    case ROW_RESET:
        if (g_menu.text != NULL) {
            port_ClearBindingsText(g_menu.text, g_menu.pad);
            g_menu.changed = TRUE;
            port_MenuReadBindings();
        }
        break;
    case ROW_ONLINE:
        g_menu.main_cursor = g_menu.cursor;
        port_MenuBuild(PAGE_ONLINE, 0);
        break;
    case ROW_REPLAYS:
        g_menu.main_cursor = g_menu.cursor;
        port_MenuBuild(PAGE_REPLAYS, 0);
        break;
    case ROW_REPLAY:
        if (port_ReplaysAccept(row->index, g_menu.note, sizeof(g_menu.note))) {
            /* it plays from the game's next frame */
            port_MenuClose();
        }
        break;
    case ROW_FILM:
        port_ReplaysFilmAccept();
        break;
    case ROW_STATS:
        g_menu.main_cursor = g_menu.cursor;
        g_menu.stats_view = PORT_STATS_VIEW_TOTALS;
        port_MenuBuild(PAGE_STATS, 0);
        break;
    case ROW_STATS_VIEW:
        g_menu.stats_cursor = g_menu.cursor;
        g_menu.stats_view = row->index;
        port_MenuBuild(PAGE_STATS, 0);
        break;
    case ROW_STAT_LINE:
        /* whose record: the next player's */
        if (port_StatsPageStep(g_menu.stats_view, row->index, 1)) {
            port_MenuBuild(PAGE_STATS, g_menu.cursor);
        }
        break;
    case ROW_STAT_FIGHT:
        if (port_StatsPageAccept(
                row->index, g_menu.note, sizeof(g_menu.note))) {
            /* it plays from the game's next frame */
            port_MenuClose();
        }
        break;
    case ROW_TOUR_ITEM: {
        s32 what = port_TournamentPageAccept(
            row->index, g_menu.typed, sizeof(g_menu.typed), g_menu.note,
            sizeof(g_menu.note));

        if (what == PORT_TOUR_TYPE) {
            g_menu.is_typing = TRUE;
        } else if (what == PORT_TOUR_ENTRANT) {
            g_menu.tour_cursor = g_menu.cursor;
            port_MenuBuild(PAGE_ENTRANT, 0);
        } else if (what == PORT_TOUR_BRACKET) {
            port_MenuBuild(PAGE_BRACKET, 0);
        } else if (what == PORT_TOUR_CLOSE) {
            port_MenuClose();
        } else if (what == PORT_TOUR_REBUILD) {
            port_MenuBuild(g_menu.page, g_menu.cursor);
        }
        break;
    }
    case ROW_NET_ITEM: {
        s32 page_cursor = g_menu.cursor;
        s32 what =
            port_OnlineAccept(row->index, g_menu.typed, sizeof(g_menu.typed),
                              g_menu.note, sizeof(g_menu.note));

        if (what == PORT_ONLINE_TYPE) {
            g_menu.is_typing = TRUE;
        } else if (what == PORT_ONLINE_REBUILD && g_menu.is_open) {
            port_MenuBuild(PAGE_ONLINE, page_cursor);
        }
        break;
    }
    case ROW_UPDATES:
        g_menu.main_cursor = g_menu.cursor;
        port_MenuBuild(PAGE_UPDATE, 0);
        break;
    case ROW_UPDATE_CHECK:
        port_UpdateCheckNow();
        break;
    case ROW_UPDATE_NOW: {
        PortUpdateView view;

        port_UpdateGetView(&view);
        if (view.status == PORT_UPDATE_READY) {
            port_MenuClose();
            port_Say("settings menu: restart and install %s", view.version);
            port_UpdateRestartNow();
        } else {
            port_UpdateDownloadNow();
        }
        break;
    }
    case ROW_UPDATE_LATER:
        port_UpdateLater();
        port_MenuBack();
        break;
    case ROW_UPDATE_NOTE:
        break;
    case ROW_QUIT:
        port_MenuClose();
        port_Say("settings menu: Quit");
        port_Quit(PORT_EXIT_OK);
    default:
        port_MenuBack();
        break;
    }
}

void port_MenuPress(s32 what) {
    const MenuRow *row;

    if (!g_menu.is_open) {
        return;
    }
    if (g_menu.is_capturing) {
        /* the window gives the key or the button itself; anything else
         * leaves the button as it was */
        if (what == PORT_MENU_BACK || what == PORT_MENU_CLOSE) {
            g_menu.is_capturing = FALSE;
        }
        return;
    }
    if (g_menu.is_typing) {
        /* the window gives the letters (port_MenuType); Enter keeps them,
         * Escape leaves the row as it was */
        if (what == PORT_MENU_ACCEPT) {
            port_MenuType('\n');
        } else if (what == PORT_MENU_BACK || what == PORT_MENU_CLOSE) {
            g_menu.is_typing = FALSE;
        }
        return;
    }
    row = &g_menu.rows[g_menu.cursor];
    g_menu.note[0] = 0;
    switch (what) {
    case PORT_MENU_UP:
        port_MenuMove(-1);
        break;
    case PORT_MENU_DOWN:
        port_MenuMove(1);
        break;
    case PORT_MENU_LEFT:
    case PORT_MENU_RIGHT:
        if (g_menu.page == PAGE_MAIN && what == PORT_MENU_RIGHT &&
            port_MenuHasSide() &&
            (row->kind == ROW_GROUP || row->kind == ROW_ONLINE ||
             row->kind == ROW_REPLAYS || row->kind == ROW_STATS ||
             row->kind == ROW_UPDATES)) {
            /* into the column beside, as Cross */
            port_PageSound(PORT_PAGE_SOUND_CONFIRM);
            port_MenuAccept();
        } else if (
            g_menu.page != PAGE_MAIN && g_menu.page != PAGE_BUTTONS &&
            what == PORT_MENU_LEFT && port_MenuHasSide() &&
            (row->kind == ROW_BACK || row->kind == ROW_BUTTONS ||
             row->kind == ROW_REPLAY || row->kind == ROW_FILM ||
             row->kind == ROW_STATS_VIEW || row->kind == ROW_STAT_FIGHT ||
             row->kind == ROW_UPDATE_CHECK || row->kind == ROW_UPDATE_NOW ||
             row->kind == ROW_UPDATE_LATER || row->kind == ROW_UPDATE_NOTE)) {
            /* a row with no value to change: back to the first page's
             * column */
            port_PageSound(PORT_PAGE_SOUND_CANCEL);
            port_MenuBack();
        } else if (row->kind == ROW_CHOICE) {
            port_MenuStepChoice(row->index, what == PORT_MENU_LEFT ? -1 : 1);
        } else if (row->kind == ROW_STAT_LINE) {
            if (port_StatsPageStep(g_menu.stats_view, row->index,
                                   what == PORT_MENU_LEFT ? -1 : 1)) {
                port_MenuBuild(PAGE_STATS, g_menu.cursor);
            }
        } else if (row->kind == ROW_TOUR_ITEM) {
            if (port_TournamentPageStep(
                    row->index, what == PORT_MENU_LEFT ? -1 : 1) ==
                PORT_TOUR_REBUILD) {
                port_MenuBuild(g_menu.page, g_menu.cursor);
            }
        } else if (g_menu.page == PAGE_ONLINE) {
            if (port_OnlineStep(row->index, what == PORT_MENU_LEFT ? -1 : 1) ==
                PORT_ONLINE_REBUILD) {
                port_MenuBuild(PAGE_ONLINE, g_menu.cursor);
            }
        }
        break;
    case PORT_MENU_ACCEPT:
        /* the game's sounds: a row taken, or a way back */
        port_PageSound(row->kind == ROW_BACK || row->kind == ROW_CLOSE
                           ? PORT_PAGE_SOUND_CANCEL
                           : PORT_PAGE_SOUND_CONFIRM);
        port_MenuAccept();
        break;
    case PORT_MENU_BACK:
        port_PageSound(PORT_PAGE_SOUND_CANCEL);
        port_MenuBack();
        break;
    case PORT_MENU_CLOSE:
        port_PageSound(PORT_PAGE_SOUND_CANCEL);
        port_MenuClose();
        break;
    case PORT_MENU_GROUP_BEFORE:
    case PORT_MENU_GROUP_AFTER:
        port_MenuStepGroup(what == PORT_MENU_GROUP_BEFORE ? -1 : 1);
        break;
    case PORT_MENU_CLEAR:
        if (row->kind == ROW_CHOICE &&
            port_FindChoice(row->index)->built_in >= 0 &&
            port_MenuChoiceValue(row->index) !=
                port_FindChoice(row->index)->built_in) {
            /* the value built in again */
            port_MenuSetChoice(
                row->index, port_FindChoice(row->index)->built_in);
        } else if (row->kind == ROW_REPLAY) {
            /* a film of it, made beside the game by another run
             * (sdl_export.c), which reads the settings as they are now */
            port_MenuWriteFile();
            if (port_ReplaysExport(
                    row->index, g_menu.note, sizeof(g_menu.note))) {
                port_PageSound(PORT_PAGE_SOUND_CONFIRM);
                port_MenuFollowFilm();
            } else {
                port_PageSound(PORT_PAGE_SOUND_CANCEL);
            }
        } else if (row->kind == ROW_BUTTON && g_menu.text != NULL) {
            char name[32];

            port_MenuButtonName(name, sizeof(name));
            port_SetBindingText(
                g_menu.text, (u32)g_menu.text_room, name, TRUE, NULL);
            port_SetBindingText(
                g_menu.text, (u32)g_menu.text_room, name, FALSE, NULL);
            g_menu.changed = TRUE;
            port_MenuReadBindings();
        }
        break;
    default:
        break;
    }
}

s32 port_MenuIsCapturing(void) { return g_menu.is_open && g_menu.is_capturing; }

void port_MenuCaptured(s32 keys, const char *value) {
    char name[32];

    if (!port_MenuIsCapturing()) {
        return;
    }
    g_menu.is_capturing = FALSE;
    if (value == NULL || g_menu.text == NULL) {
        return;
    }
    port_MenuButtonName(name, sizeof(name));
    if (keys && strncmp(value, "key ", 4) == 0 &&
        port_LookUpName(PORT_SOURCE_KEY, value + 4) == PORT_NAME_RESERVED) {
        /* F1, F2... are the window's own: a button bound to one would
         * never be pressed, and the file would say a line not used */
        snprintf(g_menu.note, sizeof(g_menu.note),
                 "%s is the window's own key: %s is as it was", value + 4,
                 name);
        port_Say("settings menu: %s is the window's own key; %s is not bound "
                 "to it",
                 value + 4, name);
        return;
    }
    if (keys && strncmp(value, "key ", 4) == 0 &&
        port_LookUpName(PORT_SOURCE_KEY, value + 4) < 0) {
        /* a key SDL gives no name it reads back: the file could not */
        snprintf(g_menu.note, sizeof(g_menu.note),
                 "That key has no name the settings file can keep: %s is as "
                 "it was",
                 name);
        port_Say("settings menu: a key with no name (\"%s\"); %s is not bound "
                 "to it",
                 value + 4, name);
        return;
    }
    if (!port_SetBindingText(
            g_menu.text, (u32)g_menu.text_room, name, keys, value)) {
        snprintf(g_menu.note, sizeof(g_menu.note),
                 "The settings file is full: %s is not kept", name);
        return;
    }
    g_menu.changed = TRUE;
    port_MenuReadBindings();
    snprintf(g_menu.note, sizeof(g_menu.note), "%s = %s", name, value);
}

void port_MenuOpen(const char *path) {
    s32 i;

    snprintf(g_menu.path, sizeof(g_menu.path), "%s", path);
    port_MenuReadFile();
    if (!g_menu.has_start) {
        for (i = 0; i < port_CountChoices() && i < CHOICES_KEPT; i++) {
            g_menu.start[i] = port_MenuChoiceValue(i);
        }
        g_menu.has_start = TRUE;
    }
    if (!g_menu.font_ok) {
        g_menu.font_ok = port_FontStart();
        if (!g_menu.font_ok) {
            port_Say("settings menu: its font cannot be read");
        }
    }
    g_menu.note[0] = 0;
    g_menu.is_capturing = FALSE;
    g_menu.is_typing = FALSE;
    g_menu.opened_on = g_menu.open_on;
    g_menu.open_on = PORT_MENU_OPEN_MAIN;
    g_menu.fade = 0;
    port_MenuBuild(PAGE_MAIN, 0);
    if (g_menu.opened_on == PORT_MENU_OPEN_ONLINE) {
        /* Online Play: its page, Back out of the menu */
        for (i = 0; i < g_menu.row_count; i++) {
            if (g_menu.rows[i].kind == ROW_ONLINE) {
                g_menu.main_cursor = i;
            }
        }
        port_MenuBuild(PAGE_ONLINE, 0);
    } else if (g_menu.opened_on == PORT_MENU_OPEN_TOURNAMENT) {
        /* Tournament: its page, Back out of the menu */
        port_TournamentPageOpened();
        port_MenuBuild(PAGE_TOURNAMENT, 0);
    } else if (g_menu.opened_on == PORT_MENU_OPEN_BRACKET) {
        port_TournamentPageOpened();
        port_MenuBuild(PAGE_BRACKET, 0);
    } else if (g_menu.opened_on == PORT_MENU_OPEN_TRAINING) {
        /* Training Options: the Training group's page */
        for (i = 0; i < g_menu.row_count; i++) {
            if (g_menu.rows[i].kind == ROW_GROUP &&
                g_menu.rows[i].index == PORT_MENU_TRAINING - 1) {
                g_menu.main_cursor = i;
            }
        }
        g_menu.group = PORT_MENU_TRAINING - 1;
        port_MenuBuild(PAGE_GROUP, 0);
    }
    g_menu.is_open = TRUE;
}

void port_MenuOpenOn(s32 page) { g_menu.open_on = page; }

s32 port_MenuBracketShotDue(void) {
    if (!g_menu.is_open || g_menu.page != PAGE_BRACKET || g_menu.bracket_shot ||
        g_menu.bracket_turns < BRACKET_SHOT_TURNS || g_menu.row_count == 0) {
        return FALSE;
    }
    g_menu.bracket_shot = TRUE;
    return TRUE;
}

s32 port_MenuIsOpen(void) { return g_menu.is_open; }

/* ---- a run's test ---- */

s32 port_MenuWord(const char *word) {
    static const char * const g_words[] = {
        "up",   "down",  "left",  "right", "accept",
        "back", "close", "clear", "l1",    "r1"};
    u32 i;

    if (strncmp(word, "type:", 5) == 0) {
        /* what is typed into the row being typed into, and Enter */
        if (!port_MenuIsTyping()) {
            return FALSE;
        }
        g_menu.typed[0] = 0;
        for (word += 5; *word != 0; word++) {
            port_MenuType(*word);
        }
        port_MenuType('\n');
        return TRUE;
    }
    if (strncmp(word, "key:", 4) == 0 || strncmp(word, "pad:", 4) == 0) {
        /* a binding captured, as the window would give it: `key:Space` */
        char value[VALUE_BYTES];
        u32 at;

        snprintf(value, sizeof(value), "%.3s %s", word, word + 4);
        /* a space of the name is a _ of the word: `key:Keypad_5` */
        for (at = 0; value[at] != 0; at++) {
            if (value[at] == '_') {
                value[at] = ' ';
            }
        }
        if (word[0] == 'k' &&
            port_LookUpName(PORT_SOURCE_KEY, value + 4) >= 0) {
            /* the key's name as the window gives it (port_KeyName):
             * `key:#` is `key Hash` */
            snprintf(value, sizeof(value), "key %s",
                     port_KeyName(port_LookUpName(PORT_SOURCE_KEY, value + 4)));
        }
        port_MenuCaptured(word[0] == 'k', value);
        return TRUE;
    }
    for (i = 0; i < sizeof(g_words) / sizeof(g_words[0]); i++) {
        if (strcmp(word, g_words[i]) == 0) {
            port_MenuPress((s32)i);
            return TRUE;
        }
    }
    return FALSE;
}

/* ---- drawing ---- */

static void port_MenuTitle(char *out, u32 room) {
    if (g_menu.page == PAGE_GROUP) {
        snprintf(out, room, "%s", port_FindChoiceGroup(g_menu.group)->title);
        return;
    }
    if (g_menu.page == PAGE_BUTTONS) {
        snprintf(out, room, "Player %d's buttons", (int)(g_menu.pad + 1));
        return;
    }
    if (g_menu.page == PAGE_STATS) {
        port_StatsPageTitle(g_menu.stats_view, out, room);
        return;
    }
    if (g_menu.page == PAGE_TOURNAMENT || g_menu.page == PAGE_ENTRANT) {
        snprintf(out, room, "%s",
                 port_TournamentPageTitle(
                     g_menu.page == PAGE_ENTRANT ? PORT_TOUR_PAGE_ENTRANT
                                                 : PORT_TOUR_PAGE_SETUP));
        return;
    }
    snprintf(out, room, "%s",
             g_menu.page == PAGE_MAIN     ? "Options"
             : g_menu.page == PAGE_ONLINE ? "Play online"
             : g_menu.page == PAGE_UPDATE ? "Updates"
                                          : "Replays");
}

void port_MenuTick(void) {
    if (!g_menu.is_open) {
        return;
    }
    g_menu.pulse++;
    if (g_menu.fade < PORT_LOOK_FADE_FRAMES) {
        g_menu.fade++;
    }
    if (g_menu.page == PAGE_BRACKET) {
        g_menu.bracket_turns++;
    }
}

/* The page built again where what it shows moved on while it is up: a
 * film made or ended, a fight counted, the updater's news, the bracket. */
static void port_MenuFollow(void) {
    if (g_menu.page == PAGE_REPLAYS) {
        port_MenuFollowFilm();
    }
    if (g_menu.page == PAGE_STATS &&
        port_StatsGeneration() != g_menu.stats_generation) {
        port_MenuBuild(PAGE_STATS, g_menu.cursor);
    }
    if (g_menu.page == PAGE_UPDATE) {
        PortUpdateView view;

        port_UpdateGetView(&view);
        if (view.generation != g_menu.update_generation) {
            port_MenuBuild(PAGE_UPDATE, g_menu.cursor);
        }
    }
    if ((g_menu.page == PAGE_BRACKET || g_menu.page == PAGE_TOURNAMENT) &&
        port_TournamentPageGeneration() != g_menu.tour_generation) {
        /* the bracket moved on (begun, a match decided, over) */
        port_MenuBuild(g_menu.page, g_menu.cursor);
    }
}

/* The tournament's bracket, in the game's 4:3 (tournament_page.c). */
void port_MenuDrawLook(PortLook *look, s32 is_own) {
    s32 items[ROWS_MAX];
    s32 i;

    port_MenuFollow();
    port_LookPanel(look, is_own);
    for (i = 0; i < g_menu.row_count; i++) {
        items[i] = g_menu.rows[i].index;
    }
    port_TournamentDrawBracket(look, items, g_menu.row_count, g_menu.cursor,
                               g_menu.pulse, g_menu.note);
    port_LookFade(look, g_menu.fade, PORT_LOOK_FADE_FRAMES);
}

s32 port_MenuIsUi(void) { return g_menu.page != PAGE_BRACKET; }

s32 port_MenuIsPreviewing(void) {
    const MenuRow *row = &g_menu.rows[g_menu.cursor];
    s32 i;

    if (!g_menu.is_open || g_menu.page != PAGE_GROUP ||
        row->kind != ROW_CHOICE) {
        return FALSE;
    }
    for (i = 0; i < PREVIEW_SETTINGS; i++) {
        if (strcmp(port_FindChoice(row->index)->name,
                   g_menu_preview_settings[i]) == 0) {
            return TRUE;
        }
    }
    return FALSE;
}

/* The page's measures in reference pixels (docs/UI.md, 7.6): the panel
 * at its largest, the title's room over it and its baseline's height
 * above it, the prompts' bar under it and the gap before it; the
 * panel's margin, the first page's column and the gap between the two
 * columns; a row's pitch (two lines: a replay, a fight of the history),
 * the gap under its band, its second line's drop; the rows kept in view
 * either side of the cursor, and how much of a faded row is drawn at an
 * edge with more beyond and next to it, and of a column without the
 * cursor (per cent); the description's box,
 * the gap over it and between its lines; the room before a value and
 * after a row's name for its note; a value's pointers and their gap; the
 * way a page rises as it fades in. */
#define PAGE_PANEL_W_MOST 1500
#define PAGE_PANEL_H_MOST 820
#define PAGE_TITLE_ROOM 100
#define PAGE_TITLE_UP 22
#define PAGE_BAR_ROOM 64
#define PAGE_BAR_GAP 12
#define PAGE_PAD 40
#define PAGE_SIDE_W 380
#define PAGE_COLUMN_GAP 56
#define PAGE_ROW_PITCH 44
#define PAGE_TWO_LINE_PITCH 78
#define PAGE_ROW_GAP 6
#define PAGE_DETAIL_DROP 30
#define PAGE_ROWS_KEEP 3
#define PAGE_EDGE_FADE 40
#define PAGE_NEAR_FADE 75
#define PAGE_QUIET_FADE 70
#define PAGE_WHOLE 100
/* a pointer's middle above the baseline, and the most of the panel's
 * width the title takes (per cent of the letters' height, of the panel) */
#define PAGE_POINTER_UP 40
#define PAGE_TITLE_SHARE 60
#define PAGE_DESC_ROOM 132
#define PAGE_DESC_TOP 18
#define PAGE_DESC_LINE 38
#define PAGE_HEAD_ROOM 40
#define PAGE_VALUE_GAP 28
#define PAGE_VALUE_IN 8
#define PAGE_RESTART_GAP 14
#define PAGE_POINTER 16
#define PAGE_POINTER_GAP 12
#define PAGE_RISE 6
/* the most of a row's width its name keeps however long its value
 * (per cent) */
#define PAGE_LABEL_KEEPS 45
#define PAGE_AFTER_RESTART "(after a restart)"
#define PAGE_CAPTURING "press a key or a button..."
#define PAGE_HELP_BYTES 320
#define PAGE_RGB 0xFFFFFFU
#define PAGE_ALPHA_SHIFT 24
#define PAGE_PROMPTS_MOST 6

static s32 port_MenuPx(const PortUiCanvas *canvas, s32 ref) {
    return port_UiCanvasPx(canvas, ref);
}

/* A colour `fade` per cent as strong. */
static u32 port_MenuFaded(u32 color, s32 fade) {
    return (color & PAGE_RGB) |
           ((((color >> PAGE_ALPHA_SHIFT) * (u32)fade) / PAGE_WHOLE)
            << PAGE_ALPHA_SHIFT);
}

/* A row of a column (`box` the column, `top` the row's top): the band and
 * glow of the cursor's where `is_focus`, or the gold bar of the row the
 * other column is of where not; the name, and where `has_values` the
 * value right-aligned (its pointers on the cursor's row), a pointer for a
 * page of its own, a note that waits on a restart, a second line. */
static void port_MenuDrawRow(
    PortUiCanvas *canvas, const PortRect *box, const MenuRow *row, s32 top,
    s32 pitch, s32 is_cursor, s32 is_focus, s32 has_values, s32 fade) {
    char label[LABEL_BYTES];
    char value[VALUE_BYTES];
    s32 is_arrows;
    s32 is_more;
    s32 is_two = row->kind == ROW_REPLAY || row->kind == ROW_STAT_FIGHT;
    s32 band_h = pitch - port_MenuPx(canvas, PAGE_ROW_GAP);
    s32 ascent = port_UiTextAscent(canvas, PORT_UI_TYPE_BODY);
    s32 baseline = is_two ? top + port_MenuPx(canvas, PAGE_ROW_GAP) + ascent
                          : top + (band_h + ascent) / 2;
    s32 pointer = port_MenuPx(canvas, PAGE_POINTER);
    s32 pointer_gap = port_MenuPx(canvas, PAGE_POINTER_GAP);
    s32 right = box->x + box->w - port_MenuPx(canvas, PAGE_VALUE_IN);
    s32 restart_w = 0;
    s32 label_w;
    s32 value_w = 0;
    s32 taken = 0;
    s32 built_in =
        row->kind == ROW_CHOICE ? port_FindChoice(row->index)->built_in : -1;
    u32 color = is_cursor && is_focus ? port_LookPulse(g_menu.pulse)
                : is_cursor           ? PORT_UI_WHITE
                                      : PORT_UI_ROW;
    u32 value_color =
        built_in >= 0 && port_MenuChoiceValue(row->index) != built_in
            ? PORT_UI_GOLD
            : PORT_UI_WHITE;

    port_MenuDescribe(row, label, value, &is_arrows);
    is_more = strcmp(value, "...") == 0;
    if (is_more || !has_values) {
        value[0] = 0;
    }
    is_more = is_more && has_values;
    is_arrows = is_arrows && is_cursor && is_focus && value[0] != 0;
    if (is_cursor) {
        PortRect band;

        band.x = box->x - port_MenuPx(canvas, PAGE_PAD) / 2;
        band.y = top;
        band.w = box->w + port_MenuPx(canvas, PAGE_PAD);
        band.h = band_h;
        if (is_focus) {
            port_UiFocus(canvas, &band);
        } else {
            port_UiFill(
                canvas, band.x, band.y, port_MenuPx(canvas, PORT_UI_FOCUS_BAR),
                band.h, port_MenuFaded(PORT_UI_GOLD, fade));
        }
    }
    if (is_cursor && is_focus && g_menu.is_capturing && value[0] != 0) {
        snprintf(value, VALUE_BYTES, PAGE_CAPTURING);
        value_color = PORT_UI_WARN;
        is_arrows = FALSE;
    }
    if (row->kind == ROW_CHOICE &&
        port_FindChoice(row->index)->takes == PORT_TAKES_RESTART &&
        row->index < CHOICES_KEPT &&
        port_MenuChoiceValue(row->index) != g_menu.start[row->index]) {
        /* changed, and waiting on the program's next start */
        restart_w =
            port_MenuPx(canvas, PAGE_RESTART_GAP) +
            port_UiTextWidth(canvas, PAGE_AFTER_RESTART, PORT_UI_TYPE_SMALL);
    }
    if (is_more) {
        /* a page of its own: a pointer where a value would be */
        port_UiPointer(canvas, right - pointer / 2,
                       baseline - ascent * PAGE_POINTER_UP / PAGE_WHOLE,
                       pointer, port_MenuFaded(PORT_UI_DIM, fade), FALSE);
        taken = pointer + port_MenuPx(canvas, PAGE_VALUE_GAP);
    }
    label_w = port_UiTextWidth(canvas, label, PORT_UI_TYPE_BODY) + restart_w;
    if (value[0] != 0) {
        s32 arrows = is_arrows ? 2 * (pointer + pointer_gap) : 0;
        s32 keeps = box->w * PAGE_LABEL_KEEPS / PAGE_WHOLE;
        s32 end = right - (is_arrows ? pointer + pointer_gap : 0);

        value_w = port_UiFit(canvas, value, PORT_UI_TYPE_TEXT,
                             box->w - port_MenuPx(canvas, PAGE_VALUE_GAP) -
                                 arrows - (label_w < keeps ? label_w : keeps));
        port_UiText(canvas, end - value_w, baseline, value, PORT_UI_TYPE_TEXT,
                    port_MenuFaded(value_color, fade));
        if (is_arrows) {
            port_UiPointer(canvas, end - value_w - pointer_gap - pointer / 2,
                           baseline - ascent * PAGE_POINTER_UP / PAGE_WHOLE,
                           pointer, color, TRUE);
            port_UiPointer(canvas, right - pointer / 2,
                           baseline - ascent * PAGE_POINTER_UP / PAGE_WHOLE,
                           pointer, color, FALSE);
        }
        taken = value_w + arrows + port_MenuPx(canvas, PAGE_VALUE_GAP);
    }
    port_UiFit(canvas, label, PORT_UI_TYPE_BODY, box->w - taken - restart_w);
    label_w = port_UiText(canvas, box->x, baseline, label, PORT_UI_TYPE_BODY,
                          port_MenuFaded(color, fade));
    if (restart_w != 0) {
        port_UiText(
            canvas, box->x + label_w + port_MenuPx(canvas, PAGE_RESTART_GAP),
            baseline, PAGE_AFTER_RESTART, PORT_UI_TYPE_SMALL,
            port_MenuFaded(PORT_UI_WARN, fade));
    }
    if (is_two && has_values) {
        if (row->kind == ROW_REPLAY) {
            port_ReplaysDetail(row->index, label, LABEL_BYTES);
        } else {
            port_StatsPageDetail(row->index, label, LABEL_BYTES);
        }
        port_UiFit(canvas, label, PORT_UI_TYPE_SMALL, box->w);
        port_UiText(
            canvas, box->x, baseline + port_MenuPx(canvas, PAGE_DETAIL_DROP),
            label, PORT_UI_TYPE_SMALL, port_MenuFaded(PORT_UI_GRAY, fade));
    }
}

/* A row's height in a column: two lines for a replay or a fight of the
 * history, one for the rest. */
static s32 port_MenuRowPitch(const PortUiCanvas *canvas, const MenuRow *row) {
    return port_MenuPx(
        canvas, row->kind == ROW_REPLAY || row->kind == ROW_STAT_FIGHT
                    ? PAGE_TWO_LINE_PITCH
                    : PAGE_ROW_PITCH);
}

/* How many rows from `from` fit in `room` pixels. */
static s32 port_MenuRowsIn(const PortUiCanvas *canvas, const MenuRow *rows,
                           s32 count, s32 from, s32 room) {
    s32 used = 0;
    s32 i;

    for (i = from; i < count; i++) {
        used += port_MenuRowPitch(canvas, &rows[i]);
        if (used > room) {
            break;
        }
    }
    return i - from;
}

/* A column of rows in `box`, scrolled from `*first` to keep the cursor's
 * (`cursor`, -1 for none) PAGE_ROWS_KEEP rows from either end where the
 * column has room; the rows at an edge with more beyond it faded. A rule
 * over the first page's Replays, the groups above it. */
static void port_MenuDrawRows(
    PortUiCanvas *canvas, const PortRect *box, const MenuRow *rows, s32 count,
    s32 cursor, s32 is_focus, s32 has_values, s32 *first) {
    s32 keep = PAGE_ROWS_KEEP;
    s32 shown;
    s32 top = box->y;
    s32 i;

    shown = port_MenuRowsIn(canvas, rows, count, *first, box->h);
    if (keep * 2 >= shown) {
        keep = shown > 0 ? (shown - 1) / 2 : 0;
    }
    if (cursor >= 0) {
        s32 last = cursor + keep < count ? cursor + keep : count - 1;

        if (cursor - keep < *first) {
            *first = cursor - keep > 0 ? cursor - keep : 0;
        }
        /* down until the rows to `last` fit */
        while (*first < cursor && port_MenuRowsIn(canvas, rows, count, *first,
                                                  box->h) < last - *first + 1) {
            (*first)++;
        }
    }
    /* no room left under the last row while rows above are out of view */
    while (*first > 0 && port_MenuRowsIn(canvas, rows, count, *first - 1,
                                         box->h) >= count - *first + 1) {
        (*first)--;
    }
    if (*first < 0 || *first >= count) {
        *first = 0;
    }
    shown = port_MenuRowsIn(canvas, rows, count, *first, box->h);
    for (i = *first; i < *first + shown; i++) {
        s32 pitch = port_MenuRowPitch(canvas, &rows[i]);
        /* a column without the cursor quieter than the one with it */
        s32 fade = is_focus || i == cursor ? PAGE_WHOLE : PAGE_QUIET_FADE;

        if (*first > 0 && i - *first < 2) {
            fade = (i == *first ? PAGE_EDGE_FADE : PAGE_NEAR_FADE) * fade /
                   PAGE_WHOLE;
        }
        if (*first + shown < count && *first + shown - 1 - i < 2) {
            fade = (i == *first + shown - 1 ? PAGE_EDGE_FADE : PAGE_NEAR_FADE) *
                   fade / PAGE_WHOLE;
        }
        if (rows[i].kind == ROW_REPLAYS && i > *first) {
            port_UiRule(canvas, box->x, box->x + box->w,
                        top - port_MenuPx(canvas, PAGE_ROW_GAP) / 2);
        }
        port_MenuDrawRow(canvas, box, &rows[i], top, pitch, i == cursor,
                         is_focus, has_values, fade);
        top += pitch;
    }
}

/* The description's box: what the cursor's row is about in two lines at
 * most, cut where longer, and under it a note, or the value built in of
 * a setting; the version on the first page. */
static void port_MenuDrawAbout(PortUiCanvas *canvas, const PortRect *box) {
    char text[PAGE_HELP_BYTES];
    char second[PAGE_HELP_BYTES];
    s32 line = port_MenuPx(canvas, PAGE_DESC_LINE);
    s32 y = box->y + port_MenuPx(canvas, PAGE_DESC_TOP) +
            port_UiTextAscent(canvas, PORT_UI_TYPE_TEXT);
    s32 last = y + 2 * line;
    u32 split = 0;
    u32 i;

    port_UiRule(canvas, box->x, box->x + box->w, box->y);
    snprintf(text, sizeof(text), "%s", port_MenuHelp());
    second[0] = 0;
    if (port_UiTextWidth(canvas, text, PORT_UI_TYPE_TEXT) > box->w) {
        /* the last space before which the first line fits */
        for (i = 1; text[i] != 0; i++) {
            if (text[i] == ' ') {
                text[i] = 0;
                if (port_UiTextWidth(canvas, text, PORT_UI_TYPE_TEXT) >
                    box->w) {
                    text[i] = ' ';
                    break;
                }
                text[i] = ' ';
                split = i;
            }
        }
        if (split != 0) {
            text[split] = 0;
            snprintf(second, sizeof(second), "%s", text + split + 1);
        }
    }
    port_UiFit(canvas, text, PORT_UI_TYPE_TEXT, box->w);
    port_UiText(canvas, box->x, y, text, PORT_UI_TYPE_TEXT, PORT_UI_GRAY);
    if (second[0] != 0) {
        port_UiFit(canvas, second, PORT_UI_TYPE_TEXT, box->w);
        port_UiText(
            canvas, box->x, y + line, second, PORT_UI_TYPE_TEXT, PORT_UI_GRAY);
    }
    if (g_menu.note[0] != 0) {
        snprintf(text, sizeof(text), "%s", g_menu.note);
        port_UiFit(canvas, text, PORT_UI_TYPE_SMALL, box->w);
        port_UiText(
            canvas, box->x, last, text, PORT_UI_TYPE_SMALL, PORT_UI_WARN);
    } else if (g_menu.rows[g_menu.cursor].kind == ROW_CHOICE) {
        const PortChoice *of =
            port_FindChoice(g_menu.rows[g_menu.cursor].index);

        if (of->built_in >= 0) {
            snprintf(text, sizeof(text), "%s: %s", MENU_BUILT_IN,
                     of->shown[of->built_in]);
            port_UiText(
                canvas, box->x, last, text, PORT_UI_TYPE_SMALL, PORT_UI_DIM);
        }
    }
    if (g_menu.page == PAGE_MAIN) {
        const char *version = port_GetVersionText();

        port_UiText(canvas,
                    box->x + box->w -
                        port_UiTextWidth(canvas, version, PORT_UI_TYPE_SMALL),
                    last, version, PORT_UI_TYPE_SMALL, PORT_UI_DIM);
    }
}

/* The prompts under the panel, for the row under the cursor; the keys
 * named are the menu's own (sdl_menu.c). */
static void port_MenuDrawPrompts(PortUiCanvas *canvas, const PortRect *box) {
    PortUiPrompt prompts[PAGE_PROMPTS_MOST];
    const MenuRow *row = &g_menu.rows[g_menu.cursor];
    s32 count = 0;
    s32 i;

    for (i = 0; i < PAGE_PROMPTS_MOST; i++) {
        prompts[i].key = NULL;
    }
    if (g_menu.is_capturing) {
        prompts[0].action = PORT_UI_ACT_BACK;
        prompts[0].word = "Leave it";
        prompts[0].key = "Esc";
        count = 1;
    } else if (g_menu.is_typing) {
        prompts[0].action = PORT_UI_ACT_CONFIRM;
        prompts[0].word = "Keep";
        prompts[0].key = "Enter";
        prompts[1].action = PORT_UI_ACT_BACK;
        prompts[1].word = "Leave it";
        prompts[1].key = "Esc";
        count = 2;
    } else {
        prompts[count].action = PORT_UI_ACT_CONFIRM;
        prompts[count].word = row->kind == ROW_CHOICE ? "Change" : "Choose";
        prompts[count++].key = "Enter";
        if (port_MenuHasSide()) {
            prompts[count].action = PORT_UI_ACT_L1;
            prompts[count].word = "";
            prompts[count++].key = "PgUp";
            prompts[count].action = PORT_UI_ACT_R1;
            prompts[count].word = "Group";
            prompts[count++].key = "PgDn";
        }
        if (row->kind == ROW_BUTTON ||
            (row->kind == ROW_REPLAY && row->index >= 0) ||
            (row->kind == ROW_CHOICE &&
             port_FindChoice(row->index)->built_in >= 0)) {
            prompts[count].action = PORT_UI_ACT_ALTERNATE;
            prompts[count].word = row->kind == ROW_BUTTON   ? "Clear"
                                  : row->kind == ROW_REPLAY ? "Make a film"
                                                            : "Built in";
            prompts[count++].key = "Del";
        }
        prompts[count].action = PORT_UI_ACT_BACK;
        prompts[count].word = "Back";
        prompts[count++].key = "Esc";
        prompts[count].action = PORT_UI_ACT_CLOSE;
        prompts[count].word = "Close";
        prompts[count++].key = "F1";
    }
    port_UiPrompts(canvas, box, prompts, count, port_UiPromptSetNow());
}

/* The page in the one look, in the page frame (docs/UI.md, 7.6): the
 * title over the panel at its left and the group's name at its right in
 * gold; in the panel the first page's rows in a column at the left and
 * the page they open at the right (on the first page, the group under
 * the cursor's settings), or the page alone where it was opened by
 * itself; the description's box at the panel's foot, the prompts under
 * it. It fades in, rising, as the game's pages come up. */
void port_MenuDrawUi(PortUiCanvas *canvas) {
    MenuRow side[ROWS_MAX];
    char title[LABEL_BYTES];
    char heading[LABEL_BYTES];
    char value[VALUE_BYTES];
    s32 scale = port_UiScaleOf(canvas->ui, canvas->frame);
    s32 room_w =
        (s32)(((s64)canvas->w * PORT_UI_ONE) / (scale > 0 ? scale : 1));
    s32 room_h =
        (s32)(((s64)canvas->h * PORT_UI_ONE) / (scale > 0 ? scale : 1));
    s32 has_side = port_MenuHasSide();
    s32 fade = g_menu.fade < PORT_LOOK_FADE_FRAMES ? g_menu.fade
                                                   : PORT_LOOK_FADE_FRAMES;
    s32 pad = port_MenuPx(canvas, PAGE_PAD);
    s32 is_arrows;
    s32 title_w;
    PortRect panel;
    PortRect list;
    PortRect column;
    PortRect about;
    PortRect bar;

    port_MenuFollow();
    port_UiClear(canvas);
    panel.w = port_MenuPx(
        canvas, room_w < PAGE_PANEL_W_MOST ? room_w : PAGE_PANEL_W_MOST);
    panel.h = port_MenuPx(
        canvas, room_h - PAGE_TITLE_ROOM - PAGE_BAR_ROOM < PAGE_PANEL_H_MOST
                    ? room_h - PAGE_TITLE_ROOM - PAGE_BAR_ROOM
                    : PAGE_PANEL_H_MOST);
    panel.x = (canvas->w - panel.w) / 2;
    panel.y = (canvas->h - port_MenuPx(canvas, PAGE_TITLE_ROOM) - panel.h -
               port_MenuPx(canvas, PAGE_BAR_ROOM)) /
                  2 +
              port_MenuPx(canvas, PAGE_TITLE_ROOM) +
              port_MenuPx(canvas, PAGE_RISE) * (PORT_LOOK_FADE_FRAMES - fade) /
                  PORT_LOOK_FADE_FRAMES;
    /* the title, and the group's name or the page's */
    port_MenuTitle(heading, sizeof(heading));
    if (has_side) {
        snprintf(title, sizeof(title), "Options");
        if (g_menu.page == PAGE_MAIN) {
            port_MenuDescribe(
                &g_menu.rows[g_menu.cursor], heading, value, &is_arrows);
        }
    } else {
        snprintf(title, sizeof(title), "%s", heading);
        heading[0] = 0;
    }
    title_w = port_UiFit(canvas, title, PORT_UI_TYPE_DISPLAY,
                         panel.w * PAGE_TITLE_SHARE / PAGE_WHOLE);
    port_UiText(canvas, panel.x, panel.y - port_MenuPx(canvas, PAGE_TITLE_UP),
                title, PORT_UI_TYPE_DISPLAY, PORT_UI_WHITE);
    if (heading[0] != 0) {
        s32 heading_w = port_UiFit(
            canvas, heading, PORT_UI_TYPE_HEADING, panel.w - title_w - pad);

        port_UiText(canvas, panel.x + panel.w - heading_w,
                    panel.y - port_MenuPx(canvas, PAGE_TITLE_UP), heading,
                    PORT_UI_TYPE_HEADING, PORT_UI_GOLD);
    }
    port_UiPanel(canvas, &panel,
                 port_MenuIsPreviewing() ? PORT_UI_PANEL_LIGHT_PAGE
                                         : PORT_UI_PANEL_PAGE);
    /* inside it: the rows, and the description at its foot */
    about.x = panel.x + pad;
    about.w = panel.w - 2 * pad;
    about.h = port_MenuPx(canvas, PAGE_DESC_ROOM);
    about.y = panel.y + panel.h - pad - about.h;
    list.x = panel.x + pad;
    list.y = panel.y + pad;
    list.w = panel.w - 2 * pad;
    list.h = about.y - pad / 2 - list.y;
    column = list;
    if (has_side) {
        s32 count = port_MenuMainRows(side, ROWS_MAX);
        PortRect left = list;
        s32 gap = port_MenuPx(canvas, PAGE_COLUMN_GAP);

        left.x += pad / 2;
        left.w = port_MenuPx(canvas, PAGE_SIDE_W);
        port_UiFill(canvas, left.x + left.w + gap / 2, list.y,
                    port_MenuPx(canvas, 1) > 0 ? port_MenuPx(canvas, 1) : 1,
                    list.h, PORT_UI_GOLD_LINE);
        column.x = left.x + left.w + gap;
        column.w = list.x + list.w - pad / 2 - column.x;
        port_MenuDrawRows(
            canvas, &left, side, count,
            g_menu.page == PAGE_MAIN ? g_menu.cursor : g_menu.main_cursor,
            g_menu.page == PAGE_MAIN, FALSE, &g_menu.side_first);
    } else {
        column.x += pad / 2;
        column.w -= pad;
    }
    if (g_menu.page == PAGE_BUTTONS) {
        port_UiText(canvas,
                    column.x + column.w - port_MenuPx(canvas, PAGE_VALUE_IN) -
                        port_UiTextWidth(canvas, "keys   |   controller",
                                         PORT_UI_TYPE_SMALL),
                    column.y + port_UiTextAscent(canvas, PORT_UI_TYPE_SMALL),
                    "keys   |   controller", PORT_UI_TYPE_SMALL, PORT_UI_GRAY);
        column.y += port_MenuPx(canvas, PAGE_HEAD_ROOM);
        column.h -= port_MenuPx(canvas, PAGE_HEAD_ROOM);
    }
    if (g_menu.page == PAGE_MAIN) {
        const MenuRow *row = &g_menu.rows[g_menu.cursor];

        if (row->kind == ROW_GROUP) {
            /* the group's settings as they are, its Back left out */
            MenuRow beside[ROWS_MAX];
            s32 count = port_MenuGroupRows(row->index, beside, ROWS_MAX);
            s32 first = 0;

            port_MenuDrawRows(
                canvas, &column, beside, count - 1, -1, FALSE, TRUE, &first);
        }
    } else {
        port_MenuDrawRows(canvas, &column, g_menu.rows, g_menu.row_count,
                          g_menu.cursor, TRUE, TRUE, &g_menu.first);
    }
    port_MenuDrawAbout(canvas, &about);
    bar.x = panel.x;
    bar.y = panel.y + panel.h + port_MenuPx(canvas, PAGE_BAR_GAP);
    bar.w = panel.w;
    bar.h = port_MenuPx(canvas, PAGE_BAR_ROOM - PAGE_BAR_GAP);
    port_MenuDrawPrompts(canvas, &bar);
    port_UiFade(canvas, fade, PORT_LOOK_FADE_FRAMES);
}
