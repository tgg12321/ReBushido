/* A tournament in a room of several (port_room.h; docs/NETPLAY.md,
 * section 22; docs/PORT.md, "A tournament in a room"). Outside the state,
 * as the room's client is: the bracket is the room's host's, and each of
 * its matches a session of two whose state carries only that match
 * (port_tournament.h's PortTournamentForm).
 *
 * Nothing of the lobby is new: it is version 4 as it was. The bracket goes
 * by what a room already carries.
 *
 * - **The host's board.** The room's host opens a match beside the room's
 *   that nobody joins (SIDE_OPEN) and sends as its feed's settings, the 64
 *   bytes a spectator is given of a match, the tournament as it stands
 *   (BOARD_...: its setup, each entrant a member's id or the CPU, the
 *   winners of the matches decided in their order, the walkovers, and the
 *   two members who are to play the next match). Every member asks the
 *   server for it (WATCH) as for any match's settings, about once a
 *   second, and takes the newest; the server keeps the settings as they
 *   were last sent. A match beside the room's that nobody joins is let go
 *   after two minutes: the host opens another.
 * - **The rotation follows the bracket.** The host sets the room's
 *   rotation to a fixed turn, and each member says it plays (the ROOM's
 *   flag that puts it in the rotation) only while the board names it for
 *   the next match: so the server's first two free players are always the
 *   board's two, and the server makes the match, its code and its ticket,
 *   as for any rotation. A player's word that he plays is held back once
 *   he is in a match of the room (the board then names a later one), so
 *   that the two who just played are never put together again before the
 *   host has told the next pair. Where the host is one of the two, it
 *   lets its board go first (a member in a match beside the room's is not
 *   free), once the other shows he plays.
 * - **The result** is the room's: the players tell it as of any match,
 *   and the host reads it in the room's last result, by the two who
 *   played. A member who leaves in the middle of his match loses it, as
 *   in any room's match; one who has left is out, each later match of his
 *   a walkover for the other. A match not met (a draw, the meeting failed)
 *   is played again.
 * - **The CPU** is an entrant too: its match is played by two members,
 *   the CPU's side carried by the room's host where it is not the other
 *   side's player, else by another member, both CPUs by the host and
 *   another. The session's host's welcome says which side is whose; each
 *   machine computes the CPU (it is the game's own). A match of two CPUs
 *   with no other member to carry it is decided by the tournament's dice.
 * - The host's leave ends it: the board was its.
 * - **Two on two** (`teams`, a room of several whose matches are of four):
 *   each entrant a team of two members, or a member and a CPU, or two
 *   CPUs. The board names the next match's four (each side's first and
 *   second, a CPU's carried by a member as above), the server makes their
 *   match of four, and its session's host seats the four at the pads of
 *   their parts (the first entrant's two the first and third pads, the
 *   second's the second and fourth: port_SetSessionSeatPads), whatever
 *   places the server gave them; its result is told by entrant (the first
 *   player's team or the other) and read so. The server's own teams of a
 *   match of four (its first and third players) need not be the
 *   tournament's: where one of the four has left the room, the host gives
 *   the match against his team itself. Protocol 23. */
#include "common.h"
#include "port_host.h"
#include "port_net.h"
#include "port_room.h"
#include "bb2.h"

#define CODE_FIELD 8
#define TOKEN_BYTES 16
#define WORD_BYTES 4
#define HALF_BYTES 2
#define BITS_PER_BYTE 8
#define BYTE_MASK 0xFF
#define NO_START 0xFFFFFFFFU
#define WHY_BYTES 400
#define DATE_BYTES 24
/* an entrant's name as shown, "CPU N" among them */
#define NAME_BYTES (PORT_TOURNAMENT_NAME_BYTES + 8)

enum {
    KIND_FEED = PORT_NET_KIND_RELAY + 11,
    KIND_FEED_ACK,
    KIND_WATCH,
    KIND_SCENE
};

#define PART_SETTINGS 1
#define FEED_CODE PORT_NET_HEADER_BYTES
#define FEED_TICKET (FEED_CODE + CODE_FIELD)
#define FEED_BODY (FEED_TICKET + PORT_RELAY_TICKET_BYTES)
#define WATCH_BYTES 192
#define WATCH_ROOM PORT_NET_HEADER_BYTES
#define WATCH_TOKEN (WATCH_ROOM + CODE_FIELD)
#define WATCH_MATCH (WATCH_TOKEN + TOKEN_BYTES)
#define WATCH_START (WATCH_MATCH + CODE_FIELD)
#define WATCH_WANTS (WATCH_START + WORD_BYTES)
#define WATCH_FLAGS (WATCH_WANTS + WORD_BYTES)
#define SCENE_BODY (PORT_NET_HEADER_BYTES + CODE_FIELD)

/* The board, the 64 bytes of its feed's settings (every member of a room
 * runs one build: the lobby holds their setup codes alike). */
enum {
    BOARD_MARK = 0,                         /* "RBTN" */
    BOARD_NUMBER = BOARD_MARK + WORD_BYTES, /* the host's count of them */
    BOARD_VERSION,                          /* changed by every change */
    BOARD_HOST = BOARD_VERSION + HALF_BYTES,
    BOARD_FLAGS, /* BOARD_FLAG_... */
    BOARD_COUNT,
    BOARD_RULE,
    BOARD_RULE_COUNT,
    BOARD_RESULTS,                         /* matches decided */
    BOARD_SEED,                            /* the dice */
    BOARD_SEEDS = BOARD_SEED + WORD_BYTES, /* each seed's entrant, 3 bits */
    BOARD_ENTRANTS = BOARD_SEEDS + 3,      /* three bytes each */
    /* each team's second (two on two): a member's id or the CPU's level */
    BOARD_PARTNERS = BOARD_ENTRANTS + 3 * PORT_BRACKET_MOST,
    BOARD_WINNERS = BOARD_PARTNERS + PORT_BRACKET_MOST, /* a bit each */
    BOARD_WALKOVERS = BOARD_WINNERS + HALF_BYTES,       /* ... */
    /* the members who play next: each side's first, then each side's
     * second (two on two) */
    BOARD_FOUR = BOARD_WALKOVERS + HALF_BYTES,
    BOARD_AFTER = BOARD_FOUR + 4, /* the room's match they come after */
    BOARD_GONE = BOARD_AFTER + HALF_BYTES, /* entrants who left, a bit each */
    BOARD_BYTES = BOARD_GONE + 1
};

#define BOARD_MARK_WORD 0x4E544252U /* "RBTN" */
#define BOARD_FLAG_DONE 0x01
#define BOARD_FLAG_DOUBLE 0x02
#define BOARD_FLAG_TEAMS 0x04
#define SEED_BITS 3
#define SEED_MASK 0x7U
/* the four of a match: each side's first, then its second */
#define FOUR 4
/* an entrant of the board: a member's id, or the CPU at a level */
#define BOARD_CPU 0x80
#define BOARD_LEVEL_MASK 0x7F

/* How often the host sends its board, asks for its match beside the
 * room's, and how long a board of a tournament over is kept up (while
 * other members are in the room, longer: one who watched the last match
 * may run it well after its players, and has no other way to the champion;
 * not past the server's two minutes for a match beside nobody joins); how
 * often a member asks for the board. */
#define FEED_EVERY_MS 500
#define OPEN_EVERY_MS 2000
#define DONE_KEPT_MS 20000
#define DONE_KEPT_MOST_MS 110000
#define MS_PER_SECOND 1000
#define ASK_EVERY_MS 700
/* the dice of each match's draws, from the tournament's */
#define DICE_STEP 0x9E3779B9U

static struct {
    s32 on;
    s32 done;
    s32 is_host;
    s32 host;
    u32 number;
    u32 version;
    PortTournamentSetup setup;
    u8 member[PORT_BRACKET_MOST];
    u8 partner[PORT_BRACKET_MOST]; /* a team's second's member, two on two */
    u8 seeds[PORT_BRACKET_MOST];
    u8 winners[PORT_BRACKET_MATCHES];
    s32 results;
    u32 walkovers; /* by the order of the results */
    u32 gone;
    /* who plays the next match: each side's first, then each side's
     * second (two on two), a CPU's its carrier; PORT_ROOM_NOBODY */
    s32 four[FOUR];
    u32 after;
    /* the match of four being played here: each place's pad and whether
     * it carries a CPU (port_RoomTournamentPad) */
    u8 place_pad[FOUR];
    u8 pad_is_cpu[FOUR];
    PortBracket bracket;
    char date[DATE_BYTES];
    /* the host's: its board's match beside the room's (its code and
     * ticket, its number), when it last sent and asked */
    s32 has_board;
    PortRoomMatch board;
    u32 fed_at;
    u32 opened_at;
    s32 closing; /* its board let go, this side's number */
    u32 done_at;
    s32 let_go; /* a tournament over: its board let go (port_RtHostTurn) */
    s32 rule_set;
    s32 rule_kept;
    s32 ready; /* every member has read the board: pairs may be named */
    /* a member's: the newest board's version had, the room's last match
     * it was in, its own word of playing before, and when it asked */
    u32 had_number;
    u32 had_version;
    u32 seen_match;
    s32 plays_kept;
    s32 plays_held;
    u32 asked_at;
    char asked_code[PORT_ROOM_CODE_BYTES];
    s32 recorded;
    s32 said;
} g_rt;

static void port_RtText(char *out, u32 room, const char *format, ...) {
    PortArgs args;

    PORT_ARGS_START(args, format);
    port_FormatText(out, room, format, args);
    PORT_ARGS_END(args);
}

static void port_RtCopy(char *out, u32 room, const char *text) {
    u32 i;

    for (i = 0; text != NULL && text[i] != 0 && i + 1 < room; i++) {
        out[i] = text[i];
    }
    out[i] = 0;
}

static s32 port_RtIsMember(s32 entrant) {
    return entrant >= 0 && entrant < PORT_BRACKET_MOST &&
           g_rt.member[entrant] != PORT_ROOM_NOBODY;
}

static s32 port_RtInRoom(const PortRoomView *view, s32 id) {
    s32 i;

    for (i = 0; i < view->count; i++) {
        if (view->members[i].id == id) {
            return TRUE;
        }
    }
    return FALSE;
}

static s32 port_RtFlags(const PortRoomView *view, s32 id) {
    s32 i;

    for (i = 0; i < view->count; i++) {
        if (view->members[i].id == id) {
            return view->members[i].flags;
        }
    }
    return 0;
}

/* The bracket made again from the seeds and every result in its order:
 * the same on every member that has the same board. */
static void port_RtRebuild(void) {
    s32 i;

    port_BracketBuild(
        &g_rt.bracket, g_rt.setup.count, g_rt.setup.is_double, g_rt.seeds);
    for (i = 0; i < g_rt.results; i++) {
        s32 next = port_BracketNext(&g_rt.bracket);

        if (next < 0) {
            break;
        }
        port_BracketReport(&g_rt.bracket, next, g_rt.winners[i]);
    }
    g_rt.done = port_BracketIsDone(&g_rt.bracket);
}

/* An entrant's name as shown: its member's, or "CPU N". */
static void port_RtName(s32 entrant, char *out, u32 room) {
    if (entrant < 0 || entrant >= g_rt.setup.count) {
        port_RtCopy(out, room, "nobody");
        return;
    }
    port_TournamentName(&g_rt.setup.entrant[entrant], entrant, out, room);
}

/* The member who plays an entrant's first (`second` FALSE) or its team's
 * second, or PORT_ROOM_NOBODY where the CPU does. */
static s32 port_RtPlayer(s32 entrant, s32 second) {
    if (entrant < 0 || entrant >= PORT_BRACKET_MOST ||
        (second && !g_rt.setup.teams)) {
        return PORT_ROOM_NOBODY;
    }
    return second ? g_rt.partner[entrant] : g_rt.member[entrant];
}

/* The members' names kept as the roster gives them, for those who leave:
 * a team's "A and B", or "A and CPU". */
static void port_RtKeepNames(void) {
    s32 i;

    for (i = 0; i < g_rt.setup.count; i++) {
        PortTournamentEntrant *entrant = &g_rt.setup.entrant[i];
        const char *name;
        const char *second;

        if (!port_RtIsMember(i)) {
            continue;
        }
        name = port_RoomPlayer(g_rt.member[i]);
        if (!g_rt.setup.teams) {
            if (name[0] != 0) {
                port_RtCopy(entrant->name, sizeof(entrant->name), name);
            }
            continue;
        }
        second = g_rt.partner[i] == PORT_ROOM_NOBODY
                     ? "CPU"
                     : port_RoomPlayer(g_rt.partner[i]);
        if (name[0] != 0 && second[0] != 0) {
            port_RtText(entrant->name, sizeof(entrant->name), "%s and %s", name,
                        second);
        }
    }
}

/* ---- the board ---- */

static void port_RtPutBoard(u8 *out) {
    s32 i;

    for (i = 0; i < PORT_SESSION_SETTINGS_BYTES; i++) {
        out[i] = 0;
    }
    port_NetPutWord(out + BOARD_MARK, BOARD_MARK_WORD);
    out[BOARD_NUMBER] = (u8)g_rt.number;
    out[BOARD_VERSION] = (u8)g_rt.version;
    out[BOARD_VERSION + 1] = (u8)(g_rt.version >> BITS_PER_BYTE);
    out[BOARD_HOST] = (u8)g_rt.host;
    out[BOARD_FLAGS] = (u8)((g_rt.done ? BOARD_FLAG_DONE : 0) |
                            (g_rt.setup.is_double ? BOARD_FLAG_DOUBLE : 0) |
                            (g_rt.setup.teams ? BOARD_FLAG_TEAMS : 0));
    out[BOARD_COUNT] = g_rt.setup.count;
    out[BOARD_RULE] = g_rt.setup.rule;
    out[BOARD_RULE_COUNT] = g_rt.setup.rule_count;
    out[BOARD_RESULTS] = (u8)g_rt.results;
    port_NetPutWord(out + BOARD_SEED, g_rt.setup.seed);
    for (i = 0; i < PORT_BRACKET_MOST; i++) {
        const PortTournamentEntrant *entrant = &g_rt.setup.entrant[i];
        u8 *at = out + BOARD_ENTRANTS + 3 * i;
        s32 bit = SEED_BITS * i;

        out[BOARD_SEEDS + bit / BITS_PER_BYTE] |=
            (u8)((g_rt.seeds[i] & SEED_MASK) << (bit % BITS_PER_BYTE));
        if (bit % BITS_PER_BYTE > BITS_PER_BYTE - SEED_BITS) {
            out[BOARD_SEEDS + bit / BITS_PER_BYTE + 1] |=
                (u8)((g_rt.seeds[i] & SEED_MASK) >>
                     (BITS_PER_BYTE - bit % BITS_PER_BYTE));
        }
        at[0] = port_RtIsMember(i)
                    ? g_rt.member[i]
                    : (u8)(BOARD_CPU | (entrant->cpu & BOARD_LEVEL_MASK));
        at[1] = entrant->fighter;
        at[2] = entrant->weapon;
        out[BOARD_PARTNERS + i] =
            g_rt.partner[i] != PORT_ROOM_NOBODY
                ? g_rt.partner[i]
                : (u8)(BOARD_CPU | (entrant->partner_cpu & BOARD_LEVEL_MASK));
    }
    for (i = 0; i < g_rt.results && i < PORT_BRACKET_MATCHES; i++) {
        if (g_rt.winners[i]) {
            out[BOARD_WINNERS + i / BITS_PER_BYTE] |=
                (u8)(1 << (i % BITS_PER_BYTE));
        }
        if ((g_rt.walkovers >> i) & 1) {
            out[BOARD_WALKOVERS + i / BITS_PER_BYTE] |=
                (u8)(1 << (i % BITS_PER_BYTE));
        }
    }
    for (i = 0; i < FOUR; i++) {
        out[BOARD_FOUR + i] = (u8)g_rt.four[i];
    }
    /* (the room's count of matches, below 65,536) */
    out[BOARD_AFTER] = (u8)g_rt.after;
    out[BOARD_AFTER + 1] = (u8)(g_rt.after >> BITS_PER_BYTE);
    out[BOARD_GONE] = (u8)g_rt.gone;
}

/* A member takes the host's board: the tournament as it stands. */
static void port_RtTakeBoard(const u8 *in) {
    u32 number = in[BOARD_NUMBER];
    u32 version =
        (u32)(in[BOARD_VERSION] | in[BOARD_VERSION + 1] << BITS_PER_BYTE);
    s32 fresh;
    s32 i;

    if (port_NetGetWord(in + BOARD_MARK) != BOARD_MARK_WORD ||
        in[BOARD_COUNT] < PORT_BRACKET_LEAST ||
        in[BOARD_COUNT] > PORT_BRACKET_MOST ||
        in[BOARD_RESULTS] > PORT_BRACKET_MATCHES) {
        return;
    }
    fresh = !g_rt.on || number != g_rt.had_number;
    if (!fresh && version == g_rt.had_version) {
        return;
    }
    if (fresh) {
        PortRoomView view;
        PortDate date;

        port_RoomGet(&view);
        g_rt.plays_kept = view.plays;
        g_rt.plays_held = FALSE;
        g_rt.seen_match = 0;
        g_rt.recorded = FALSE;
        g_rt.said = 0;
        port_HostDate(&date);
        port_RtText(g_rt.date, sizeof(g_rt.date),
                    "%04d-%02d-%02dT%02d:%02d:%02d", date.year, date.month,
                    date.day, date.hour, date.minute, date.second);
        for (i = 0; i < (s32)sizeof(g_rt.setup); i++) {
            ((u8 *)&g_rt.setup)[i] = 0;
        }
    }
    g_rt.on = TRUE;
    g_rt.is_host = FALSE;
    g_rt.had_number = number;
    g_rt.had_version = version;
    g_rt.number = number;
    g_rt.version = version;
    g_rt.host = in[BOARD_HOST];
    g_rt.setup.count = in[BOARD_COUNT];
    g_rt.setup.is_double = (in[BOARD_FLAGS] & BOARD_FLAG_DOUBLE) != 0;
    g_rt.setup.teams = (in[BOARD_FLAGS] & BOARD_FLAG_TEAMS) != 0;
    g_rt.setup.seeding = PORT_TOURNAMENT_SEED_ORDER;
    g_rt.setup.rule = in[BOARD_RULE];
    g_rt.setup.rule_count = in[BOARD_RULE_COUNT];
    g_rt.setup.seed = port_NetGetWord(in + BOARD_SEED);
    g_rt.results = in[BOARD_RESULTS];
    for (i = 0; i < PORT_BRACKET_MOST; i++) {
        const u8 *at = in + BOARD_ENTRANTS + 3 * i;
        PortTournamentEntrant *entrant = &g_rt.setup.entrant[i];
        u8 second = in[BOARD_PARTNERS + i];
        s32 bit = SEED_BITS * i;
        u32 seeds =
            (u32)(in[BOARD_SEEDS] | in[BOARD_SEEDS + 1] << BITS_PER_BYTE |
                  in[BOARD_SEEDS + 2] << (2 * BITS_PER_BYTE));

        g_rt.seeds[i] = (u8)((seeds >> bit) & SEED_MASK);
        g_rt.partner[i] = PORT_ROOM_NOBODY;
        entrant->partner_pad = PORT_TOURNAMENT_CPU;
        entrant->partner_fighter = PORT_TOURNAMENT_RANDOM;
        entrant->partner_weapon = PORT_TOURNAMENT_RANDOM;
        if (g_rt.setup.teams && (second & BOARD_CPU)) {
            entrant->partner_cpu = (u8)(second & BOARD_LEVEL_MASK);
        } else if (g_rt.setup.teams) {
            g_rt.partner[i] = second;
            entrant->partner_pad = PORT_ROOM_TOURNAMENT_MEMBER;
        }
        if (at[0] & BOARD_CPU) {
            g_rt.member[i] = PORT_ROOM_NOBODY;
            entrant->pad = PORT_TOURNAMENT_CPU;
            entrant->cpu = (u8)(at[0] & BOARD_LEVEL_MASK);
            entrant->name[0] = 0;
        } else {
            g_rt.member[i] = at[0];
            entrant->pad = PORT_ROOM_TOURNAMENT_MEMBER;
        }
        entrant->fighter = port_TournamentFighterFrom(at[1]);
        entrant->weapon = port_TournamentWeaponFrom(at[2]);
    }
    g_rt.walkovers = 0;
    for (i = 0; i < g_rt.results; i++) {
        g_rt.winners[i] = (u8)((in[BOARD_WINNERS + i / BITS_PER_BYTE] >>
                                (i % BITS_PER_BYTE)) &
                               1);
        g_rt.walkovers |=
            (u32)((in[BOARD_WALKOVERS + i / BITS_PER_BYTE] >>
                   (i % BITS_PER_BYTE)) &
                  1)
            << i;
    }
    for (i = 0; i < FOUR; i++) {
        g_rt.four[i] = in[BOARD_FOUR + i];
    }
    g_rt.after = (u32)(in[BOARD_AFTER] | in[BOARD_AFTER + 1] << BITS_PER_BYTE);
    g_rt.gone = in[BOARD_GONE];
    port_RtKeepNames();
    port_RtRebuild();
    /* (ended by its host before its champion) */
    g_rt.done |= (in[BOARD_FLAGS] & BOARD_FLAG_DONE) != 0;
    if (fresh) {
        port_Log(
            "room tournament: the host's board: %d entrants%s, %s "
            "elimination, %s %d\n",
            g_rt.setup.count, g_rt.setup.teams ? " (teams, two on two)" : "",
            g_rt.setup.is_double ? "double" : "single",
            g_rt.setup.rule == PORT_MATCH_STOCK ? "stock" : "first_to",
            g_rt.setup.rule_count);
    }
}

/* A SCENE or FEED_ACK of the room's socket (room.c): TRUE where it is the
 * board's, and taken. */
s32 port_RoomTournamentTake(const u8 *in, s32 bytes) {
    s32 detail;
    u32 number;
    s32 kind = port_NetReadHeader(in, bytes, &detail, &number);
    const char *code = g_rt.is_host ? g_rt.board.code : g_rt.asked_code;
    s32 i;

    if ((kind != KIND_SCENE && kind != KIND_FEED_ACK) || code[0] == 0 ||
        bytes < SCENE_BODY) {
        return FALSE;
    }
    for (i = 0; i < CODE_FIELD; i++) {
        char letter = i < PORT_ROOM_CODE_BYTES ? code[i] : 0;

        if ((char)in[PORT_NET_HEADER_BYTES + i] != letter) {
            return FALSE;
        }
        if (letter == 0) {
            break;
        }
    }
    if (kind == KIND_SCENE && detail == PART_SETTINGS && !g_rt.is_host &&
        bytes >= SCENE_BODY + PORT_SESSION_SETTINGS_BYTES) {
        port_RtTakeBoard(in + SCENE_BODY);
    }
    return TRUE;
}

/* ---- the host's ---- */

/* The board sent to its match beside the room's: the server keeps it as
 * that match's settings. */
static void port_RtFeed(void) {
    u8 out[FEED_BODY + PORT_SESSION_SETTINGS_BYTES];
    u32 i;

    port_NetHeader(out, KIND_FEED, PART_SETTINGS, 0);
    for (i = 0; i < CODE_FIELD; i++) {
        out[FEED_CODE + i] = 0;
    }
    for (i = 0; i < PORT_ROOM_CODE_BYTES && g_rt.board.code[i] != 0; i++) {
        out[FEED_CODE + i] = (u8)g_rt.board.code[i];
    }
    for (i = 0; i < PORT_RELAY_TICKET_BYTES; i++) {
        out[FEED_TICKET + i] = g_rt.board.ticket[i];
    }
    port_RtPutBoard(out + FEED_BODY);
    port_RoomSend(out, sizeof(out));
    g_rt.fed_at = port_NetClock();
}

/* Nobody named for the next match yet. */
static void port_RtNoFour(void) {
    s32 k;

    for (k = 0; k < FOUR; k++) {
        g_rt.four[k] = PORT_ROOM_NOBODY;
    }
}

/* The board changed: sent at once. */
static void port_RtChanged(void) {
    g_rt.version++;
    g_rt.fed_at = port_NetClock() - FEED_EVERY_MS;
}

/* A result into the bracket: `slot` of the next match won it. */
static void port_RtReport(s32 slot, s32 walkover) {
    s32 next = port_BracketNext(&g_rt.bracket);
    char winner[NAME_BYTES];
    char loser[NAME_BYTES];
    const PortBracketMatch *match;

    if (next < 0 || g_rt.results >= PORT_BRACKET_MATCHES) {
        return;
    }
    match = &g_rt.bracket.match[next];
    port_RtName(match->who[slot], winner, sizeof(winner));
    port_RtName(match->who[1 - slot], loser, sizeof(loser));
    if (walkover) {
        g_rt.walkovers |= 1U << g_rt.results;
    }
    g_rt.winners[g_rt.results++] = (u8)slot;
    port_BracketReport(&g_rt.bracket, next, slot);
    g_rt.done = port_BracketIsDone(&g_rt.bracket);
    port_RtNoFour();
    port_Log("room tournament: match %d (%s, %d): %s beat %s%s\n", g_rt.results,
             port_BracketRoundName(&g_rt.bracket, next), next, winner, loser,
             walkover ? " (a walkover: the other has left)" : "");
    port_RtChanged();
}

/* A member free to carry a CPU's part, none of the `count` in `taken`:
 * the host first, then the room's members in order. */
static s32 port_RtCarrier(
    const PortRoomView *view, const s32 *taken, s32 count) {
    s32 i;

    for (i = -1; i < view->count; i++) {
        s32 id = i < 0 ? view->you : view->members[i].id;
        s32 free = TRUE;
        s32 k;

        for (k = 0; k < count; k++) {
            free &= taken[k] != id;
        }
        if (free) {
            return id;
        }
    }
    return PORT_ROOM_NOBODY;
}

/* The next match's players (each side's first, then each side's second in
 * two on two: a member, or the carrier of a CPU's part), the walkovers of
 * those who left and the matches nobody can carry decided on the way. */
static void port_RtChoose(const PortRoomView *view) {
    s32 parts = g_rt.setup.teams ? FOUR : 2;

    while (!g_rt.done && g_rt.four[0] == PORT_ROOM_NOBODY) {
        s32 next = port_BracketNext(&g_rt.bracket);
        const PortBracketMatch *match;
        s32 gone[2];
        s32 slot;
        s32 k;

        if (next < 0) {
            g_rt.done = TRUE;
            port_RtChanged();
            break;
        }
        match = &g_rt.bracket.match[next];
        for (slot = 0; slot < 2; slot++) {
            gone[slot] = port_RtIsMember(match->who[slot]) &&
                         ((g_rt.gone >> match->who[slot]) & 1);
        }
        if (gone[0] || gone[1]) {
            port_RtReport(gone[0] ? 1 : 0, TRUE);
            continue;
        }
        /* the members first, then a carrier for each CPU's part */
        for (k = 0; k < parts; k++) {
            g_rt.four[k] = port_RtPlayer(match->who[k % 2], k >= 2);
        }
        for (k = 0; k < parts; k++) {
            if (g_rt.four[k] == PORT_ROOM_NOBODY) {
                g_rt.four[k] = port_RtCarrier(view, g_rt.four, parts);
                if (g_rt.four[k] == PORT_ROOM_NOBODY) {
                    break;
                }
            }
        }
        if (k < parts) {
            /* CPUs and nobody left to carry one: the dice */
            port_RtNoFour();
            port_Log("room tournament: nobody to play the CPUs' match with: "
                     "the dice decide it\n");
            port_RtReport((s32)((g_rt.setup.seed ^ (u32)next) & 1), FALSE);
            continue;
        }
        g_rt.after = (u32)view->last_number;
        port_RtChanged();
        {
            char first[NAME_BYTES];
            char second[NAME_BYTES];

            port_RtName(match->who[0], first, sizeof(first));
            port_RtName(match->who[1], second, sizeof(second));
            if (parts == FOUR) {
                port_Log("room tournament: next, %s: %s vs %s, played by %s "
                         "and %s against %s and %s\n",
                         port_BracketRoundName(&g_rt.bracket, next), first,
                         second, port_RoomPlayer(g_rt.four[0]),
                         port_RoomPlayer(g_rt.four[2]),
                         port_RoomPlayer(g_rt.four[1]),
                         port_RoomPlayer(g_rt.four[3]));
            } else {
                port_Log("room tournament: next, %s: %s vs %s, played by %s "
                         "and %s\n",
                         port_BracketRoundName(&g_rt.bracket, next), first,
                         second, port_RoomPlayer(g_rt.four[0]),
                         port_RoomPlayer(g_rt.four[1]));
            }
        }
    }
}

/* Where member `id` is among the board's four, or -1. */
static s32 port_RtPartOf(s32 id) {
    s32 k;

    for (k = 0; k < FOUR; k++) {
        if (id != PORT_ROOM_NOBODY && g_rt.four[k] == id) {
            return k;
        }
    }
    return -1;
}

/* The slot of the next match that member `id` played (or carried), of the
 * room's match whose first player was `first`. */
static s32 port_RtSlotOf(s32 id, s32 first) {
    s32 next = port_BracketNext(&g_rt.bracket);
    s32 part = port_RtPartOf(id);

    if (next < 0) {
        return 0;
    }
    if (!g_rt.setup.teams &&
        !port_RtIsMember(g_rt.bracket.match[next].who[0]) &&
        !port_RtIsMember(g_rt.bracket.match[next].who[1])) {
        /* two CPUs: the room's match's first carried the first */
        return id == first ? 0 : 1;
    }
    return part >= 0 ? part % 2 : 0;
}

/* The room's last result, where it is the match the board named: -1 not
 * it; else the slot that won, or 2 where it decided nothing of the
 * tournament (not met, a draw, a CPU's carrier left). A match of four's
 * winner is told by entrant (its first player's team, or the other), and
 * where one of its members has left the room his team lost it, whatever
 * the server said (its teams of four need not be the tournament's).
 * `host_gone`: a member's, the host gone after the last match: every one
 * counted as still in (those who have left since are no leavers of it),
 * the server's word as it stands. */
static s32 port_RtLastResult(const PortRoomView *view, s32 host_gone) {
    s32 parts = g_rt.setup.teams ? FOUR : 2;
    s32 lost[2] = {FALSE, FALSE};
    s32 carrier_left = FALSE;
    s32 next = port_BracketNext(&g_rt.bracket);
    s32 slot;
    s32 k;

    if (g_rt.four[0] == PORT_ROOM_NOBODY || next < 0 ||
        (u32)view->last_number <= g_rt.after ||
        port_RtPartOf(view->last_a) < 0 || port_RtPartOf(view->last_b) < 0 ||
        view->last_a == view->last_b) {
        return -1;
    }
    for (k = 0; k < parts; k++) {
        s32 entrant = g_rt.bracket.match[next].who[k % 2];

        if (host_gone || port_RtInRoom(view, g_rt.four[k])) {
            /* (the host gone: the server's word as it stands, those who
             * have left since the match no leavers of it) */
            continue;
        }
        if (parts == 2) {
            /* one on one: a leave in a match against the CPU is played
             * again (the leaver's next a walkover), else the server's */
            carrier_left |= !port_RtIsMember(g_rt.bracket.match[next].who[0]) ||
                            !port_RtIsMember(g_rt.bracket.match[next].who[1]);
        } else if (port_RtPlayer(entrant, k >= 2) == g_rt.four[k]) {
            lost[k % 2] = TRUE;
        } else {
            carrier_left = TRUE;
        }
    }
    if (parts == FOUR && lost[0] != lost[1]) {
        return lost[0] ? 1 : 0;
    }
    if (carrier_left || (parts == FOUR && lost[0]) ||
        (view->last_winner != PORT_ROOM_WON_FIRST &&
         view->last_winner != PORT_ROOM_WON_SECOND)) {
        return 2;
    }
    slot = port_RtSlotOf(view->last_a, view->last_a);
    return view->last_winner == PORT_ROOM_WON_FIRST ? slot : 1 - slot;
}

/* The host's turn: who left, the room's result read, the next match's
 * players, the rotation, and its board up (or let go where it is to
 * play). */
static void port_RtHostTurn(const PortRoomView *view) {
    u32 now = port_NetClock();
    s32 in_four;
    s32 wanted;
    s32 board_up = FALSE;
    s32 result;
    s32 i;

    for (i = 0; i < g_rt.setup.count; i++) {
        s32 first = port_RtPlayer(i, FALSE);
        s32 second = port_RtPlayer(i, TRUE);

        if (!((g_rt.gone >> i) & 1) &&
            ((first != PORT_ROOM_NOBODY && !port_RtInRoom(view, first)) ||
             (second != PORT_ROOM_NOBODY && !port_RtInRoom(view, second)))) {
            char name[NAME_BYTES];

            port_RtName(i, name, sizeof(name));
            g_rt.gone |= 1U << i;
            port_Log("room tournament: %s has left the room: %s matches to "
                     "come are walkovers\n",
                     name, g_rt.setup.teams ? "the team's" : "his");
            port_RtChanged();
        }
    }
    result = port_RtLastResult(view, FALSE);
    if (result >= 0) {
        g_rt.after = (u32)view->last_number;
        if (result > 1) {
            /* not met, a draw, or the one who carried a CPU left: again */
            port_Log("room tournament: room match %d decided nothing of the "
                     "tournament: it is played again\n",
                     view->last_number);
            port_RtNoFour();
            port_RtChanged();
        } else {
            port_RtReport(result, FALSE);
        }
    }
    if (g_rt.four[0] != PORT_ROOM_NOBODY &&
        port_BracketNext(&g_rt.bracket) >= 0 &&
        (view->match.number == 0 || port_RtPartOf(view->match.a) < 0)) {
        const PortBracketMatch *named =
            &g_rt.bracket.match[port_BracketNext(&g_rt.bracket)];

        /* one of the match named left the room before it began: named
         * again (his a walkover) */
        if ((named->who[0] < PORT_BRACKET_MOST &&
             ((g_rt.gone >> named->who[0]) & 1)) ||
            (named->who[1] < PORT_BRACKET_MOST &&
             ((g_rt.gone >> named->who[1]) & 1))) {
            port_RtNoFour();
            port_RtChanged();
        }
    }
    if (!g_rt.ready) {
        /* the first match named once every member has read the board,
         * which names nobody yet: until then a member's word that it plays
         * is its own from before (a player comes into a room playing) */
        g_rt.ready = TRUE;
        for (i = 0; i < view->count; i++) {
            if (view->members[i].flags & PORT_ROOM_PLAYS) {
                g_rt.ready = FALSE;
            }
        }
    }
    if (g_rt.ready) {
        port_RtChoose(view);
    }
    in_four = port_RtPartOf(view->you) >= 0;
    /* the rotation a fixed turn, once nobody but the named says it plays */
    if (!g_rt.rule_set) {
        s32 stray = FALSE;

        for (i = 0; i < view->count; i++) {
            s32 id = view->members[i].id;

            if ((view->members[i].flags & PORT_ROOM_PLAYS) && id != view->you &&
                port_RtPartOf(id) < 0) {
                stray = TRUE;
            }
        }
        if (!stray && view->match.number == 0) {
            port_RoomSetRule(PORT_ROOM_RULE_FIXED);
            g_rt.rule_set = TRUE;
        }
    }
    /* the board: up, but where this program is to play now */
    for (i = 0; i < view->side_count; i++) {
        const PortRoomMatch *side = &view->sides[i];

        if (side->a == view->you && side->b == PORT_ROOM_NOBODY &&
            side->has_ticket && side->number != g_rt.closing) {
            if (!g_rt.has_board || side->number != g_rt.board.number) {
                g_rt.board = *side;
                g_rt.has_board = TRUE;
                g_rt.fed_at = now - FEED_EVERY_MS;
            }
            board_up = TRUE;
        }
    }
    if (!board_up) {
        g_rt.has_board = FALSE;
    }
    if (g_rt.done && g_rt.done_at == 0) {
        g_rt.done_at = now | 1;
        port_RoomSetRule(g_rt.rule_kept);
    }
    {
        /* (signed: `now | 1` is a millisecond past `now` half the time,
         * which as a count without sign let the board go at once) */
        s32 kept = (s32)(now - g_rt.done_at);

        if (g_rt.done && !g_rt.let_go && kept >= DONE_KEPT_MS &&
            (view->count <= 1 || kept >= DONE_KEPT_MOST_MS)) {
            g_rt.let_go = TRUE;
            port_Log("room tournament: its last board let go after %d s, %d "
                     "in the room\n",
                     kept / MS_PER_SECOND, view->count);
        }
    }
    {
        s32 others_play = TRUE;

        for (i = 0; i < FOUR; i++) {
            if (g_rt.four[i] != PORT_ROOM_NOBODY && g_rt.four[i] != view->you) {
                others_play &=
                    (port_RtFlags(view, g_rt.four[i]) & PORT_ROOM_PLAYS) != 0;
            }
        }
        /* this program plays the next: its board let go once the others
         * have read it (they say they play), so that the server makes
         * their match; and a tournament over has its board up a while,
         * then none */
        wanted = !(in_four && !g_rt.done && others_play) &&
                 !(g_rt.done && g_rt.let_go);
    }
    if (!wanted) {
        if (g_rt.has_board) {
            g_rt.closing = g_rt.board.number;
            g_rt.has_board = FALSE;
            port_RoomSideDone(g_rt.board.number);
        }
    } else if (!board_up && now - g_rt.opened_at >= OPEN_EVERY_MS) {
        s32 busy = view->match.a == view->you || view->match.b == view->you ||
                   view->match.c == view->you || view->match.d == view->you;

        for (i = 0; i < view->side_count; i++) {
            busy |=
                view->sides[i].a == view->you || view->sides[i].b == view->you;
        }
        if (!busy && view->side_count < PORT_ROOM_SIDES) {
            port_RoomSideOpen();
            g_rt.opened_at = now;
        }
    }
    if (g_rt.has_board && now - g_rt.fed_at >= FEED_EVERY_MS) {
        port_RtFeed();
    }
}

/* ---- every member's ---- */

/* The tournament over: said, and kept in the record, once: a room's
 * (`room`), its entrants the room's members (`member`) and CPUs, the
 * teams' seconds with them, and which entrant this PC's player was. */
static void port_RtOver(const PortRoomView *view) {
    PortStatsTournament line;
    PortDate date;
    const PortBracket *bracket = &g_rt.bracket;
    char name[NAME_BYTES];
    s32 i;
    u32 byte;

    if (g_rt.recorded) {
        return;
    }
    g_rt.recorded = TRUE;
    port_RtName(bracket->champion, name, sizeof(name));
    port_Log("room tournament: over after %d matches; the champion: %s\n",
             g_rt.results, name);
    for (byte = 0; byte < sizeof(line); byte++) {
        ((u8 *)&line)[byte] = 0;
    }
    port_HostDate(&date);
    line.year = (u16)date.year;
    line.month = (u8)date.month;
    line.day = (u8)date.day;
    line.hour = (u8)date.hour;
    line.minute = (u8)date.minute;
    line.second = (u8)date.second;
    port_RtCopy(line.begun, sizeof(line.begun), g_rt.date);
    line.count = g_rt.setup.count;
    line.is_double = g_rt.setup.is_double;
    line.seeding = PORT_TOURNAMENT_SEED_ORDER;
    line.rule = g_rt.setup.rule;
    line.rule_count = g_rt.setup.rule_count;
    line.champion = bracket->champion;
    line.teams = g_rt.setup.teams;
    line.room = TRUE;
    for (i = 0; i < g_rt.setup.count && i < PORT_STATS_TOURNAMENT_ENTRANTS;
         i++) {
        s32 seed;

        port_RtName(i, line.entrant[i].name, sizeof(line.entrant[i].name));
        line.entrant[i].cpu =
            (s8)(port_RtIsMember(i) ? PORT_STATS_PERSON
                                    : g_rt.setup.entrant[i].cpu);
        line.entrant[i].pad = PORT_STATS_MEMBER_PAD;
        line.entrant[i].partner_cpu =
            (s8)(port_RtPlayer(i, TRUE) != PORT_ROOM_NOBODY
                     ? PORT_STATS_PERSON
                     : g_rt.setup.entrant[i].partner_cpu);
        line.entrant[i].partner_pad = PORT_STATS_MEMBER_PAD;
        if (view->you != PORT_ROOM_NOBODY &&
            (port_RtPlayer(i, FALSE) == view->you ||
             port_RtPlayer(i, TRUE) == view->you)) {
            line.you = (u8)(i + 1);
        }
        line.entrant[i].place = (u8)port_BracketPlace(bracket, i);
        line.entrant[i].losses = (u8)port_BracketLosses(bracket, i);
        for (seed = 0; seed < bracket->count; seed++) {
            if (bracket->seeds[seed] == i) {
                line.entrant[i].seed = (u8)(seed + 1);
            }
        }
        port_Log("room tournament: place %d: %s (%d lost)\n",
                 line.entrant[i].place, line.entrant[i].name,
                 line.entrant[i].losses);
    }
    for (i = 0; i < bracket->match_count; i++) {
        const PortBracketMatch *match = &bracket->match[i];

        if (match->played && match->order >= 1 &&
            match->order <= PORT_STATS_TOURNAMENT_MATCHES) {
            PortStatsTournamentMatch *out = &line.match[match->order - 1];

            out->part = match->part;
            out->round = match->round;
            out->first = match->who[0];
            out->second = match->who[1];
            out->winner = match->who[match->winner];
            line.played++;
        }
    }
    port_StatsAddTournament(&line);
}

/* A member's turn: the room's match it is in noted, its word that it
 * plays the board's, and the board asked for. */
static void port_RtMemberTurn(const PortRoomView *view) {
    u32 now = port_NetClock();
    s32 i;

    if (view->match.number != 0 &&
        (view->match.a == view->you || view->match.b == view->you ||
         view->match.c == view->you || view->match.d == view->you) &&
        (u32)view->match.number > g_rt.seen_match) {
        g_rt.seen_match = (u32)view->match.number;
    }
    if (g_rt.on && !g_rt.done && !g_rt.is_host && view->host != g_rt.host) {
        /* the host may leave as soon as the last match is decided, before
         * this program read its last board (a loaded machine): the room's
         * last result, where it is the match the board named, is taken
         * here as the host took it */
        s32 result = port_RtLastResult(view, TRUE);

        if (result == 0 || result == 1) {
            g_rt.after = (u32)view->last_number;
            port_RtReport(result, FALSE);
        }
        if (!g_rt.done) {
            port_Log("room tournament: its host has left the room: the "
                     "tournament is over, unfinished\n");
            g_rt.on = FALSE;
        }
    }
    if (g_rt.on && !g_rt.done) {
        s32 want =
            port_RtPartOf(view->you) >= 0 && g_rt.after >= g_rt.seen_match &&
            (u32)view->last_number <= g_rt.after;

        if (want != view->plays) {
            port_RoomSetPlays(want);
        }
        g_rt.plays_held = TRUE;
    } else if (g_rt.plays_held) {
        port_RoomSetPlays(g_rt.plays_kept);
        g_rt.plays_held = FALSE;
    }
    if (g_rt.on && g_rt.done) {
        port_RtOver(view);
    }
    while (g_rt.on && g_rt.said < g_rt.results) {
        g_rt.said++;
        if (!g_rt.is_host) {
            port_Log("room tournament: %d of its matches decided\n", g_rt.said);
        }
    }
    if (g_rt.is_host) {
        return;
    }
    /* the board: the host's match beside the room's that nobody joins */
    for (i = 0; i < view->side_count; i++) {
        const PortRoomMatch *side = &view->sides[i];
        u8 out[WATCH_BYTES];
        char code[CODE_FIELD];
        u8 token[TOKEN_BYTES];
        u32 at;

        if (side->a != view->host || side->b != PORT_ROOM_NOBODY ||
            now - g_rt.asked_at < ASK_EVERY_MS || !port_RoomCode(code, token)) {
            continue;
        }
        g_rt.asked_at = now;
        port_RtCopy(g_rt.asked_code, sizeof(g_rt.asked_code), side->code);
        for (at = 0; at < sizeof(out); at++) {
            out[at] = 0;
        }
        port_NetHeader(out, KIND_WATCH, 0, 0);
        for (at = 0; at < CODE_FIELD; at++) {
            out[WATCH_ROOM + at] = (u8)code[at];
            out[WATCH_MATCH + at] =
                at < PORT_ROOM_CODE_BYTES ? (u8)side->code[at] : 0;
        }
        for (at = 0; at < TOKEN_BYTES; at++) {
            out[WATCH_TOKEN + at] = token[at];
        }
        port_NetPutWord(out + WATCH_START, NO_START);
        port_NetPutWord(out + WATCH_WANTS, NO_START);
        port_RoomSend(out, sizeof(out));
        break;
    }
}

/* Each turn of the room's (room.c). */
void port_RoomTournamentTick(void) {
    PortRoomView view;

    port_RoomGet(&view);
    if (!view.in_room) {
        return;
    }
    if (g_rt.on && g_rt.is_host) {
        if (view.host != view.you) {
            port_Log("room tournament: this program is no longer the room's "
                     "host: the tournament ends\n");
            g_rt.on = FALSE;
        } else {
            port_RtHostTurn(&view);
        }
    }
    port_RtMemberTurn(&view);
}

void port_RoomTournamentForget(void) {
    u32 i;

    for (i = 0; i < sizeof(g_rt); i++) {
        ((u8 *)&g_rt)[i] = 0;
    }
}

/* ---- the host's begin and end ---- */

/* --room-tournament's words: port_TournamentParse's, where `@Name` is a
 * member of the room; with `teams`, `@A+@B` a team of two members and
 * `@A+cpu:LEVEL` one of a member and the CPU (the names of the teams'
 * members who are seconds into `partners`, by entrant). */
s32 port_RoomTournamentParse(
    const char *spec, PortTournamentSetup *out, PortRoomPartners *partners) {
    char words[WHY_BYTES];
    char seconds[PORT_BRACKET_MOST][PORT_RELAY_PLAYER_BYTES];
    s32 said = 0;
    u32 at = 0;
    s32 i;
    s32 k;

    for (i = 0; spec[i] != 0 && at + 4 < sizeof(words);) {
        const char *word = spec + i;
        s32 end = 0;
        s32 plus = -1;
        char first[PORT_RELAY_PLAYER_BYTES];

        while (word[end] != 0 && word[end] != ',') {
            if (word[end] == '+' && plus < 0) {
                plus = end;
            }
            end++;
        }
        first[0] = 0;
        if (word[0] == '@' || (plus >= 0 && word[plus + 1] == '@')) {
            /* a member, or a team: each member as a pad of the PC's (the
             * first's name after, the second's kept by itself) */
            for (k = 0; k < 2; k++) {
                s32 from = k == 0 ? 0 : plus + 1;
                s32 to = k == 0 && plus >= 0 ? plus : end;
                s32 letter;

                if (k == 1 && plus < 0) {
                    break;
                }
                if (k == 1) {
                    words[at++] = '+';
                }
                if (word[from] != '@') {
                    for (letter = from; letter < to && at + 2 < sizeof(words);
                         letter++) {
                        words[at++] = word[letter];
                    }
                    continue;
                }
                words[at++] = 'p';
                words[at++] = (char)('1' + k);
                for (letter = 0; letter + 1 < PORT_RELAY_PLAYER_BYTES &&
                                 from + 1 + letter < to;
                     letter++) {
                    (k == 0 ? first : seconds[said])[letter] =
                        word[from + 1 + letter];
                }
                (k == 0 ? first : seconds[said])[letter] = 0;
                if (k == 1 && said < PORT_BRACKET_MOST - 1) {
                    said++;
                }
            }
            if (first[0] != 0) {
                words[at++] = '/';
                for (k = 0; first[k] != 0 && at + 2 < sizeof(words); k++) {
                    words[at++] = first[k];
                }
            }
        } else {
            for (k = 0; k < end && at + 2 < sizeof(words); k++) {
                words[at++] = word[k];
            }
        }
        i += end;
        if (spec[i] == ',') {
            words[at++] = ',';
            i++;
        }
    }
    words[at] = 0;
    if (!port_TournamentParse(words, out)) {
        return FALSE;
    }
    if (partners != NULL) {
        for (i = 0; i < PORT_BRACKET_MOST; i++) {
            partners->name[i][0] = 0;
        }
    }
    for (i = 0, k = 0; i < out->count; i++) {
        PortTournamentEntrant *entrant = &out->entrant[i];

        if (entrant->pad < PORT_TOURNAMENT_PADS) {
            if (entrant->name[0] == 0) {
                return FALSE;
            }
            entrant->pad = PORT_ROOM_TOURNAMENT_MEMBER;
        }
        if (!out->teams) {
            continue;
        }
        if (entrant->partner_pad < PORT_TOURNAMENT_PADS) {
            if (k >= said || partners == NULL) {
                return FALSE;
            }
            port_RtCopy(
                partners->name[i], sizeof(partners->name[i]), seconds[k++]);
            entrant->partner_pad = PORT_ROOM_TOURNAMENT_MEMBER;
        }
    }
    return TRUE;
}

/* The member of the room named `name` (letters alike in either case). */
static s32 port_RtMemberNamed(const PortRoomView *view, const char *name) {
    s32 i;

    for (i = 0; i < view->count; i++) {
        const char *theirs = view->members[i].player;
        u32 at;

        for (at = 0; theirs[at] != 0 && name[at] != 0; at++) {
            char mine = theirs[at] >= 'a' && theirs[at] <= 'z'
                            ? (char)(theirs[at] - 'a' + 'A')
                            : theirs[at];
            char asked = name[at] >= 'a' && name[at] <= 'z'
                             ? (char)(name[at] - 'a' + 'A')
                             : name[at];

            if (mine != asked) {
                break;
            }
        }
        if (theirs[at] == 0 && name[at] == 0) {
            return view->members[i].id;
        }
    }
    return PORT_ROOM_NOBODY;
}

/* The member named `name` for an entrant's part, into `*id`: 1, or 0 with
 * why where he is not in the room or plays a part already. */
static s32 port_RtFind(
    const PortRoomView *view, const char *name, u8 *id, char *why, u32 room) {
    s32 i;

    *id = (u8)port_RtMemberNamed(view, name);
    if (*id == PORT_ROOM_NOBODY) {
        port_RtText(why, room, "%s is not in the room.", name);
        return 0;
    }
    for (i = 0; i < PORT_BRACKET_MOST; i++) {
        if ((&g_rt.member[i] != id && g_rt.member[i] == *id) ||
            (&g_rt.partner[i] != id && g_rt.partner[i] == *id)) {
            port_RtText(why, room, "%s is an entrant twice.", name);
            return 0;
        }
    }
    return 1;
}

/* The room's host begins a tournament (port_room.h): its members found by
 * name, the seeds drawn, nobody in the rotation until the board says who. */
s32 port_RoomTournamentBegin(
    const PortTournamentSetup *setup, const PortRoomPartners *partners,
    char *why, u32 room) {
    PortRoomView view;
    PortDate date;
    s32 i;

    port_RoomGet(&view);
    if (!view.in_room || view.host != view.you) {
        port_RtText(why, room, "Only the room's host can begin a tournament.");
        return 0;
    }
    if (g_rt.on && !g_rt.done) {
        port_RtText(why, room, "A tournament is under way in the room.");
        return 0;
    }
    if (view.match.number != 0) {
        port_RtText(
            why, room, "The room's match must end before a tournament begins.");
        return 0;
    }
    if (setup->count < PORT_BRACKET_LEAST || setup->count > PORT_BRACKET_MOST) {
        port_RtText(why, room, "A tournament has two to eight entrants.");
        return 0;
    }
    if (setup->teams && setup->rule == PORT_MATCH_CREW) {
        port_RtText(why, room, "Two on two is never with Crew.");
        return 0;
    }
    if ((setup->teams != 0) != (view.size == PORT_RELAY_FOUR)) {
        /* (each match is the rotation's: of four in two on two) */
        port_RtText(why, room,
                    setup->teams ? "Two on two needs a room whose matches are "
                                   "of four."
                                 : "A room whose matches are of four has a "
                                   "tournament of two on two.");
        return 0;
    }
    for (i = 0; i < PORT_BRACKET_MOST; i++) {
        g_rt.member[i] = PORT_ROOM_NOBODY;
        g_rt.partner[i] = PORT_ROOM_NOBODY;
    }
    for (i = 0; i < setup->count; i++) {
        const PortTournamentEntrant *entrant = &setup->entrant[i];

        if (entrant->pad == PORT_ROOM_TOURNAMENT_MEMBER &&
            !port_RtFind(&view, entrant->name, &g_rt.member[i], why, room)) {
            return 0;
        }
        if (setup->teams &&
            entrant->partner_pad == PORT_ROOM_TOURNAMENT_MEMBER &&
            (partners == NULL || !port_RtFind(&view, partners->name[i],
                                              &g_rt.partner[i], why, room))) {
            if (partners == NULL) {
                port_RtText(why, room, "A team's second has no name.");
            }
            return 0;
        }
    }
    g_rt.on = TRUE;
    g_rt.done = FALSE;
    g_rt.is_host = TRUE;
    g_rt.host = view.you;
    g_rt.number++;
    g_rt.version = 0;
    g_rt.setup = *setup;
    g_rt.setup.seeding = PORT_TOURNAMENT_SEED_ORDER;
    for (i = 0; i < setup->count && setup->teams; i++) {
        PortTournamentEntrant *team = &g_rt.setup.entrant[i];

        /* a team's member is its first, a CPU his second; a CPU second's
         * fighter and weapon drawn each match (the board carries his
         * level alone) */
        if (g_rt.member[i] == PORT_ROOM_NOBODY &&
            g_rt.partner[i] != PORT_ROOM_NOBODY) {
            g_rt.member[i] = g_rt.partner[i];
            g_rt.partner[i] = PORT_ROOM_NOBODY;
            team->partner_cpu = team->cpu;
            team->pad = PORT_ROOM_TOURNAMENT_MEMBER;
            team->fighter = PORT_TOURNAMENT_RANDOM;
            team->weapon = PORT_TOURNAMENT_RANDOM;
        }
        team->partner_pad = g_rt.partner[i] != PORT_ROOM_NOBODY
                                ? PORT_ROOM_TOURNAMENT_MEMBER
                                : PORT_TOURNAMENT_CPU;
        team->partner_fighter = PORT_TOURNAMENT_RANDOM;
        team->partner_weapon = PORT_TOURNAMENT_RANDOM;
    }
    port_BracketShuffle(g_rt.seeds, setup->count, setup->seed);
    if (setup->seeding == PORT_TOURNAMENT_SEED_ORDER) {
        for (i = 0; i < setup->count; i++) {
            g_rt.seeds[i] = (u8)i;
        }
    }
    g_rt.results = 0;
    g_rt.walkovers = 0;
    g_rt.gone = 0;
    port_RtNoFour();
    g_rt.after = (u32)view.last_number;
    g_rt.seen_match = 0;
    g_rt.has_board = FALSE;
    g_rt.closing = 0;
    g_rt.done_at = 0;
    g_rt.let_go = FALSE;
    g_rt.opened_at = 0;
    g_rt.rule_kept = view.rule;
    g_rt.rule_set = FALSE;
    g_rt.ready = FALSE;
    g_rt.plays_kept = view.plays;
    g_rt.plays_held = FALSE;
    g_rt.recorded = FALSE;
    g_rt.said = 0;
    port_HostDate(&date);
    port_RtText(
        g_rt.date, sizeof(g_rt.date), "%04d-%02d-%02dT%02d:%02d:%02d",
        date.year, date.month, date.day, date.hour, date.minute, date.second);
    port_RtKeepNames();
    port_RtRebuild();
    /* nobody in the rotation until the board says who */
    port_RoomSetRule(PORT_ROOM_RULE_OFF);
    port_Log("room tournament: begun by this program, the room's host: %d "
             "entrants%s, %s elimination, %s %d, seeds:",
             setup->count, setup->teams ? " (teams, two on two)" : "",
             setup->is_double ? "double" : "single",
             setup->rule == PORT_MATCH_STOCK ? "stock" : "first_to",
             setup->rule_count);
    for (i = 0; i < setup->count; i++) {
        char name[NAME_BYTES];

        port_RtName(g_rt.seeds[i], name, sizeof(name));
        port_Log(" %d. %s", i + 1, name);
    }
    port_Log("\n");
    port_RtChanged();
    return 1;
}

void port_RoomTournamentEnd(void) {
    if (!g_rt.on || !g_rt.is_host) {
        return;
    }
    port_Log("room tournament: ended by its host\n");
    g_rt.done = TRUE;
    port_RtChanged();
}

/* The tournament as this member has it (port_room.h). */
void port_RoomTournamentGet(PortRoomTournamentView *out) {
    u32 i;

    for (i = 0; i < sizeof(*out); i++) {
        ((u8 *)out)[i] = 0;
    }
    out->on = g_rt.on;
    out->done = g_rt.done;
    out->is_host = g_rt.is_host;
    out->host = g_rt.host;
    out->number = g_rt.number;
    out->setup = g_rt.setup;
    for (i = 0; i < PORT_BRACKET_MOST; i++) {
        out->member[i] = g_rt.member[i];
        out->partner[i] = g_rt.partner[i];
    }
    out->gone = g_rt.gone;
    out->walkovers = g_rt.walkovers;
    out->results = g_rt.results;
    out->bracket = g_rt.bracket;
    out->next = g_rt.done ? -1 : port_BracketNext(&g_rt.bracket);
    for (i = 0; i < FOUR; i++) {
        out->four[i] = g_rt.four[i];
    }
    out->finished =
        g_rt.done && (!g_rt.is_host || (g_rt.done_at != 0 && g_rt.let_go));
}

/* ---- a match of it, as a session (online.c) ---- */

#define MATCH_COUNT_SHIFT 8

u32 port_RoomTournamentRule(void) {
    return port_MatchBitsTeams(
        (u32)g_rt.setup.rule |
            (u32)(g_rt.setup.rule_count > 0 ? g_rt.setup.rule_count : 1)
                << MATCH_COUNT_SHIFT,
        g_rt.setup.teams ? PORT_TEAMS_TWO_PADS : PORT_TEAMS_ONE);
}

/* Two on two: the session's pad of the form's entrant `k`'s part `second`
 * (port_tournament.h): the first entrant's (the session's host's) the
 * first and third pads, the host's own part the first; the second's the
 * second and fourth, a member's part the second. */
static s32 port_RtPadOf(s32 k, s32 second, s32 host_part, s32 entrant) {
    if (k == 0) {
        return second == host_part ? 0 : 2;
    }
    if (second) {
        return port_RtPlayer(entrant, FALSE) == PORT_ROOM_NOBODY &&
                       port_RtPlayer(entrant, TRUE) != PORT_ROOM_NOBODY
                   ? 1
                   : 3;
    }
    return port_RtPlayer(entrant, FALSE) == PORT_ROOM_NOBODY &&
                   port_RtPlayer(entrant, TRUE) != PORT_ROOM_NOBODY
               ? 3
               : 1;
}

/* The room's match `next` is the tournament's next (port_room.h): its
 * form, the session's host's entrant first, each a pad or the CPU; in two
 * on two the pad of each of its four places as well. */
s32 port_RoomTournamentMatch(
    const PortRoomNext *next, PortTournamentForm *form) {
    const PortRoomMatch *match = &next->match;
    s32 index = port_BracketNext(&g_rt.bracket);
    s32 parts = g_rt.setup.teams ? FOUR : 2;
    s32 place[FOUR];
    const PortBracketMatch *bracket_match;
    s32 slot[2];
    s32 k;
    u32 i;

    for (i = 0; i < sizeof(*form); i++) {
        ((u8 *)form)[i] = 0;
    }
    place[0] = match->a;
    place[1] = match->b;
    place[2] = match->c;
    place[3] = match->d;
    for (k = 0; k < FOUR; k++) {
        g_rt.place_pad[k] = (u8)k;
        g_rt.pad_is_cpu[k] = FALSE;
    }
    if (!g_rt.on || g_rt.done || next->side || index < 0 ||
        next->players != parts) {
        return FALSE;
    }
    for (k = 0; k < parts; k++) {
        s32 j;

        if (port_RtPartOf(place[k]) < 0 || port_RtPartOf(place[k]) >= parts) {
            return FALSE;
        }
        for (j = 0; j < k; j++) {
            if (place[j] == place[k]) {
                return FALSE;
            }
        }
    }
    if ((u32)match->number > g_rt.seen_match) {
        g_rt.seen_match = (u32)match->number;
    }
    bracket_match = &g_rt.bracket.match[index];
    slot[0] = port_RtSlotOf(match->a, match->a);
    slot[1] = port_RtSlotOf(match->b, match->a);
    if (slot[1] == slot[0] || parts == FOUR) {
        slot[1] = 1 - slot[0];
    }
    form->on = TRUE;
    form->rule = g_rt.setup.rule;
    form->rule_count = g_rt.setup.rule_count > 0 ? g_rt.setup.rule_count : 1;
    form->teams = parts == FOUR;
    for (k = 0; k < 2; k++) {
        s32 entrant = bracket_match->who[slot[k]];
        const PortTournamentEntrant *of;

        if (entrant >= PORT_BRACKET_MOST) {
            return FALSE;
        }
        of = &g_rt.setup.entrant[entrant];

        form->pad[k] = port_RtIsMember(entrant) ? (u8)k : PORT_TOURNAMENT_CPU;
        form->cpu[k] = of->cpu;
        form->fighter[k] =
            port_RtIsMember(entrant) ? PORT_TOURNAMENT_RANDOM : of->fighter;
        form->weapon[k] =
            port_RtIsMember(entrant) ? PORT_TOURNAMENT_RANDOM : of->weapon;
        if (parts == FOUR) {
            s32 host_part = port_RtPartOf(match->a) / 2;

            form->pad[k] = port_RtIsMember(entrant)
                               ? (u8)port_RtPadOf(k, FALSE, host_part, entrant)
                               : PORT_TOURNAMENT_CPU;
            form->partner_pad[k] =
                port_RtPlayer(entrant, TRUE) != PORT_ROOM_NOBODY
                    ? (u8)port_RtPadOf(k, TRUE, host_part, entrant)
                    : PORT_TOURNAMENT_CPU;
            form->partner_cpu[k] = of->partner_cpu;
            form->partner_fighter[k] = PORT_TOURNAMENT_RANDOM;
            form->partner_weapon[k] = PORT_TOURNAMENT_RANDOM;
        }
    }
    for (k = 0; k < parts && parts == FOUR; k++) {
        /* each place's pad, by its part: whose entrant, first or second */
        s32 part = port_RtPartOf(place[k]);
        s32 side = part % 2 == slot[0] ? 0 : 1;
        s32 pad = port_RtPadOf(side, part >= 2, port_RtPartOf(match->a) / 2,
                               bracket_match->who[part % 2]);

        g_rt.place_pad[k] = (u8)pad;
        g_rt.pad_is_cpu[pad] =
            (u8)(port_RtPlayer(bracket_match->who[part % 2], part >= 2) !=
                 place[k]);
    }
    form->dice =
        g_rt.setup.seed + DICE_STEP * (u32)(index + 1) + (u32)match->number;
    {
        char first[NAME_BYTES];
        char second[NAME_BYTES];

        port_RtName(bracket_match->who[slot[0]], first, sizeof(first));
        port_RtName(bracket_match->who[slot[1]], second, sizeof(second));
        port_Log("room tournament: room match %d is its %s, %s vs %s\n",
                 match->number, port_BracketRoundName(&g_rt.bracket, index),
                 first, second);
        for (k = 0; k < parts && parts == FOUR; k++) {
            port_Log("room tournament: room match %d: %s at place %d plays "
                     "pad %d%s\n",
                     match->number, port_RoomPlayer(place[k]), k + 1,
                     g_rt.place_pad[k] + 1,
                     g_rt.pad_is_cpu[g_rt.place_pad[k]] ? ", a CPU's" : "");
        }
    }
    return TRUE;
}

/* The match of four played here: the session's pad of `place` (its own
 * where it is not the tournament's), and whether a pad is a CPU's. */
s32 port_RoomTournamentPad(s32 place) {
    return place >= 0 && place < FOUR ? g_rt.place_pad[place] : place;
}

s32 port_RoomTournamentPadIsCpu(s32 pad) {
    return pad >= 0 && pad < FOUR && g_rt.pad_is_cpu[pad];
}

const char *port_RoomTournamentDate(void) { return g_rt.on ? g_rt.date : ""; }
