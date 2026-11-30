/* A local tournament (port_tournament.h; docs/PORT.md, "A local
 * tournament"): its matches begun from the main menu, its sides given to
 * the entrants, its results into the bracket. A state file: everything
 * here is saved, put back and hashed with the game's own variables, so a
 * rollback, a frame run ahead and a fight's replay see the tournament as
 * the fight did. The window's asks come in at the host's boundary
 * (tournament_ask.c), never during a step. */
#include "common.h"
#include "port_replay.h"
#include "bb2.h"

PortTournament g_port_tournament;

/* What a CPU's draw is made from: the six fighters an empty save offers
 * in versus, the six blades, and stages of open ground (the CPU's levels
 * were measured on them: tools/port_cpu_bench.py). */
static const u8 g_port_tournament_fighters[] = {
    CHARACTER_KANNUKI, CHARACTER_TATSUMI, CHARACTER_MIKADO,
    CHARACTER_GENGORO, CHARACTER_KAUN,    CHARACTER_JO,
};
static const u8 g_port_tournament_weapons[] = {
    WEAPON_ID_KATANA,     WEAPON_ID_LONG_SWORD, WEAPON_ID_NODACHI,
    WEAPON_ID_BROADSWORD, WEAPON_ID_NAGINATA,   WEAPON_ID_YARI,
};
static const u8 g_port_tournament_stages[] = {
    STAGE_TATARA_SHRINE,      STAGE_BAMBOO_THICKET,    STAGE_MEIKYOKAN_DOJO,
    STAGE_ORANGE_TREE_FIELDS, STAGE_TERRACED_FIELDS,   STAGE_LUMBERYARD,
    STAGE_KIMIGAURA_COAST,    STAGE_OUTSIDE_MEIKYOKAN,
};
#define COUNT_OF(array) ((u32)(sizeof(array) / sizeof((array)[0])))

/* xorshift32, the tournament's own dice (never the game's rand()) */
#define DICE_SHIFT_A 13
#define DICE_SHIFT_B 17
#define DICE_SHIFT_C 5
#define DICE_NONE 0x2545F491U

/* A throw of the dice, 0 to sides - 1. */
static u32 port_TournamentDie(PortTournament *tournament, u32 sides) {
    u32 dice = tournament->dice != 0 ? tournament->dice : DICE_NONE;

    dice ^= dice << DICE_SHIFT_A;
    dice ^= dice >> DICE_SHIFT_B;
    dice ^= dice << DICE_SHIFT_C;
    tournament->dice = dice;
    return sides != 0 ? dice % sides : 0;
}

static s32 port_TournamentIsCpu(const PortTournament *tournament, s32 entrant) {
    return entrant < 0 || entrant >= PORT_BRACKET_MOST ||
           tournament->setup.entrant[entrant].pad >= PORT_TOURNAMENT_PADS;
}

/* Two on two: the second of an entrant's team is the CPU's. */
static s32 port_TournamentPartnerCpu(
    const PortTournament *tournament, s32 entrant) {
    return entrant < 0 || entrant >= PORT_BRACKET_MOST ||
           tournament->setup.entrant[entrant].partner_pad >=
               PORT_TOURNAMENT_PADS;
}

u8 port_TournamentFighterFrom(u8 fighter) {
    return fighter < CHARACTER_COUNT ? fighter : PORT_TOURNAMENT_RANDOM;
}

u8 port_TournamentWeaponFrom(u8 weapon) {
    return weapon < WEAPON_ID_COUNT ? weapon : PORT_TOURNAMENT_RANDOM;
}

s32 port_TournamentIsOn(void) {
    return g_port_tournament.phase != PORT_TOURNAMENT_OFF;
}

s32 port_TournamentIsPlaying(void) {
    return g_port_tournament.phase == PORT_TOURNAMENT_PLAYING;
}

/* A side's CPU's fighter and weapon for the match: its own, or drawn;
 * never the other side's fighter, which the select screen would not
 * give. */
static void port_TournamentDraw(PortTournament *tournament, s32 side) {
    const PortTournamentEntrant *entrant =
        &tournament->setup.entrant[tournament->side_entrant[side]];
    u32 fighters = COUNT_OF(g_port_tournament_fighters);
    u32 i;

    tournament->fighter[side] =
        entrant->fighter != PORT_TOURNAMENT_RANDOM
            ? entrant->fighter
            : g_port_tournament_fighters[port_TournamentDie(
                  tournament, fighters)];
    tournament->weapon[side] =
        entrant->weapon != PORT_TOURNAMENT_RANDOM
            ? entrant->weapon
            : g_port_tournament_weapons[port_TournamentDie(
                  tournament, COUNT_OF(g_port_tournament_weapons))];
    if (side == 1 && tournament->fighter[1] == tournament->fighter[0] &&
        port_TournamentIsCpu(tournament, tournament->side_entrant[0])) {
        /* (a player's side picks his own: his draw is never used) */
        /* the same as the first side's: the next of the draw's list */
        for (i = 0; i < fighters; i++) {
            if (g_port_tournament_fighters[i] == tournament->fighter[1]) {
                break;
            }
        }
        tournament->fighter[1] = g_port_tournament_fighters[(i + 1) % fighters];
    }
}

/* Crew (PORT_MATCH_CREW): each side's crew drawn place by place, the
 * first its fighter for the match (set, or drawn above), the rest drawn
 * from the six of a new save with no character twice; the weapon its own
 * where it is set, else one drawn for each place. The second side's
 * place never the first's character at the same place (the select screen
 * keeps two cursors apart). */
static void port_TournamentDrawCrews(PortTournament *tournament) {
    u32 fighters = COUNT_OF(g_port_tournament_fighters);
    s32 size = tournament->setup.rule_count;
    s32 side;

    if (tournament->setup.rule != PORT_MATCH_CREW) {
        return;
    }
    if (size > PORT_TOURNAMENT_CREW_MOST) {
        size = PORT_TOURNAMENT_CREW_MOST;
    }
    for (side = 0; side < 2; side++) {
        const PortTournamentEntrant *entrant =
            &tournament->setup.entrant[tournament->side_entrant[side]];
        u8 pool[COUNT_OF(g_port_tournament_fighters)];
        u32 left = 0;
        s32 place;
        u32 i;

        for (i = 0; i < fighters; i++) {
            if (g_port_tournament_fighters[i] != tournament->fighter[side]) {
                pool[left++] = g_port_tournament_fighters[i];
            }
        }
        tournament->crew_fighter[side][0] = tournament->fighter[side];
        tournament->crew_weapon[side][0] = tournament->weapon[side];
        for (place = 1; place < size; place++) {
            u32 pick = port_TournamentDie(tournament, left);

            if (side == 1 && left > 1 &&
                pool[pick] == tournament->crew_fighter[0][place] &&
                port_TournamentIsCpu(tournament, tournament->side_entrant[0])) {
                pick = (pick + 1) % left;
            }
            tournament->crew_fighter[side][place] = pool[pick];
            pool[pick] = pool[--left];
            tournament->crew_weapon[side][place] =
                entrant->weapon != PORT_TOURNAMENT_RANDOM
                    ? entrant->weapon
                    : g_port_tournament_weapons[port_TournamentDie(
                          tournament, COUNT_OF(g_port_tournament_weapons))];
        }
    }
}

/* Two on two: each side's partner, set or drawn (from the six of a new
 * save, his first's character left out; a blade). Drawn for a player's
 * partner too, whose own pick at the select screen is used instead. */
static void port_TournamentDrawPartners(PortTournament *tournament) {
    u32 fighters = COUNT_OF(g_port_tournament_fighters);
    s32 side;

    if (!tournament->setup.teams) {
        return;
    }
    for (side = 0; side < 2; side++) {
        const PortTournamentEntrant *entrant =
            &tournament->setup.entrant[tournament->side_entrant[side]];

        if (entrant->partner_fighter != PORT_TOURNAMENT_RANDOM) {
            tournament->partner_fighter[side] = entrant->partner_fighter;
        } else {
            u32 pick = port_TournamentDie(tournament, fighters - 1);

            if (g_port_tournament_fighters[pick] == tournament->fighter[side]) {
                pick = fighters - 1;
            }
            tournament->partner_fighter[side] =
                g_port_tournament_fighters[pick];
        }
        tournament->partner_weapon[side] =
            entrant->partner_weapon != PORT_TOURNAMENT_RANDOM
                ? entrant->partner_weapon
                : g_port_tournament_weapons[port_TournamentDie(
                      tournament, COUNT_OF(g_port_tournament_weapons))];
    }
}

/* The match the bracket says is next, its sides seated (a player first
 * where the other is the CPU), each CPU's draw and the stage made: FALSE
 * where the bracket has none. */
static s32 port_TournamentSeat(PortTournament *tournament) {
    s32 next = port_BracketNext(&tournament->bracket);
    const PortBracketMatch *match;
    s32 side;

    if (next < 0) {
        return FALSE;
    }
    match = &tournament->bracket.match[next];
    tournament->match = (u8)next;
    tournament->side_entrant[0] = match->who[0];
    tournament->side_entrant[1] = match->who[1];
    if (port_TournamentIsCpu(tournament, match->who[0]) &&
        !port_TournamentIsCpu(tournament, match->who[1])) {
        tournament->side_entrant[0] = match->who[1];
        tournament->side_entrant[1] = match->who[0];
    }
    for (side = 0; side < 2; side++) {
        port_TournamentDraw(tournament, side);
    }
    port_TournamentDrawCrews(tournament);
    port_TournamentDrawPartners(tournament);
    tournament->stage = g_port_tournament_stages[port_TournamentDie(
        tournament, COUNT_OF(g_port_tournament_stages))];
    tournament->began = FALSE;
    return TRUE;
}

/* A frame of the top menu's page (port_tournament.h): back with no
 * result, the bracket asked for, the match asked for seated. */
s32 port_TournamentTopMenu(void) {
    PortTournament *tournament = &g_port_tournament;

    if (tournament->phase == PORT_TOURNAMENT_OFF) {
        return PORT_TOURNAMENT_STAY;
    }
    if (tournament->phase == PORT_TOURNAMENT_PLAYING) {
        /* back with no result (the select screen left, the pause's Return
         * to Main Menu): the match is not played, the bracket again */
        tournament->phase = PORT_TOURNAMENT_BETWEEN;
        tournament->ask_bracket = !tournament->online;
    }
    if (tournament->ask_bracket) {
        tournament->ask_bracket = FALSE;
        /* the Multiplayer page's Tournament, the top page's cursor on
         * Multiplayer under it */
        port_TopMenuOpenPage(PORT_TOP_PAGE_TOP);
        port_TopMenuCursorOn(PORT_TOP_MULTI);
        port_TopMenuOpenPage(PORT_TOP_PAGE_MULTI);
        port_TopMenuCursorOn(PORT_TOP_TOURNAMENT);
        port_TopMenuAsk(PORT_TOP_ASK_BRACKET);
    }
    if (tournament->phase != PORT_TOURNAMENT_STARTING) {
        return PORT_TOURNAMENT_STAY;
    }
    if (!port_TournamentSeat(tournament)) {
        tournament->phase = PORT_TOURNAMENT_DONE;
        return PORT_TOURNAMENT_STAY;
    }
    tournament->phase = PORT_TOURNAMENT_PLAYING;
    return port_TournamentIsCpu(tournament, tournament->side_entrant[0]) &&
                   port_TournamentIsCpu(tournament, tournament->side_entrant[1])
               ? PORT_TOURNAMENT_TO_FIGHT
               : PORT_TOURNAMENT_TO_SELECT;
}

void port_TournamentFightPicks(u8 *fighters, u8 *weapons, u8 *stage) {
    const PortTournament *tournament = &g_port_tournament;

    fighters[0] = tournament->fighter[0];
    fighters[1] = tournament->fighter[1];
    weapons[0] = tournament->weapon[0];
    weapons[1] = tournament->weapon[1];
    *stage = tournament->stage;
}

/* A mode begins: each side the CPU's or a player's, and what each
 * side picked kept. */
void port_TournamentApplyConfig(void) {
    PortTournament *tournament = &g_port_tournament;
    s32 side;

    if (tournament->phase != PORT_TOURNAMENT_PLAYING) {
        return;
    }
    for (side = 0; side < 2; side++) {
        s32 entrant = tournament->side_entrant[side];

        g_fight_config.is_cpu[side] =
            (s8)port_TournamentIsCpu(tournament, entrant);
        /* what was picked, for the bracket's page and the record */
        tournament->fighter[side] =
            g_fighter_roster_characters[(u8)g_fight_config.roster[side]];
        tournament->weapon[side] = (u8)g_fight_config.weapon[side];
    }
    tournament->began = TRUE;
}

s32 port_TournamentRule(s32 *rule, s32 *count) {
    const PortTournament *tournament = &g_port_tournament;

    if (tournament->phase != PORT_TOURNAMENT_PLAYING &&
        tournament->phase != PORT_TOURNAMENT_STARTING) {
        return FALSE;
    }
    *rule = tournament->setup.rule;
    *count = tournament->setup.rule_count;
    return TRUE;
}

s32 port_TournamentTeams(void) {
    const PortTournament *tournament = &g_port_tournament;

    return (tournament->phase == PORT_TOURNAMENT_PLAYING ||
            tournament->phase == PORT_TOURNAMENT_STARTING) &&
           tournament->setup.teams;
}

/* A CPU entrant's level for its place (two on two: of its first, or of
 * its second where he is in the place). */
s32 port_TournamentCpuLevel(s32 place, s32 *level) {
    const PortTournament *tournament = &g_port_tournament;
    s32 entrant;

    if (tournament->phase != PORT_TOURNAMENT_PLAYING || place < 0 ||
        place > 1) {
        return FALSE;
    }
    entrant = tournament->side_entrant[place];
    if (tournament->setup.teams && port_DuoInSlot(place) >= 2) {
        if (port_TournamentPartnerCpu(tournament, entrant) &&
            entrant < PORT_BRACKET_MOST) {
            *level = tournament->setup.entrant[entrant].partner_cpu;
            return TRUE;
        }
        return FALSE;
    }
    if (!port_TournamentIsCpu(tournament, entrant) ||
        entrant >= PORT_BRACKET_MOST) {
        return FALSE;
    }
    *level = tournament->setup.entrant[entrant].cpu;
    return TRUE;
}

/* The CPU's side's pick at the select screen (port_tournament.h): its
 * fighter and weapon, or a crew's place being picked, or two on two's
 * second place where the team's second is the CPU's. */
s32 port_TournamentCpuPick(s32 side, s32 *fighter, s32 *weapon) {
    const PortTournament *tournament = &g_port_tournament;

    if (tournament->phase == PORT_TOURNAMENT_PLAYING &&
        tournament->setup.teams && side >= 0 && side <= 1) {
        s32 entrant = tournament->side_entrant[side];
        s32 place = port_MatchCrewPlace();

        if (place == 0 && port_TournamentIsCpu(tournament, entrant)) {
            *fighter = tournament->fighter[side];
            *weapon = tournament->weapon[side];
            return TRUE;
        }
        if (place == 1 && port_TournamentPartnerCpu(tournament, entrant)) {
            *fighter = tournament->partner_fighter[side];
            *weapon = tournament->partner_weapon[side];
            return TRUE;
        }
        return FALSE;
    }
    if (tournament->phase != PORT_TOURNAMENT_PLAYING || side < 0 || side > 1 ||
        !port_TournamentIsCpu(tournament, tournament->side_entrant[side])) {
        return FALSE;
    }
    /* a crew's: the place the select screen is picking */
    if (port_TournamentCrewPick(side, port_MatchCrewPlace(), fighter, weapon)) {
        return TRUE;
    }
    *fighter = tournament->fighter[side];
    *weapon = tournament->weapon[side];
    return TRUE;
}

/* A CPU side's crew's place as it was drawn (port_tournament.h). */
s32 port_TournamentCrewPick(s32 side, s32 place, s32 *fighter, s32 *weapon) {
    const PortTournament *tournament = &g_port_tournament;

    if (tournament->phase != PORT_TOURNAMENT_PLAYING ||
        tournament->setup.rule != PORT_MATCH_CREW || side < 0 || side > 1 ||
        place < 0 || place >= tournament->setup.rule_count ||
        place >= PORT_TOURNAMENT_CREW_MOST ||
        !port_TournamentIsCpu(tournament, tournament->side_entrant[side])) {
        return FALSE;
    }
    *fighter = tournament->crew_fighter[side][place];
    *weapon = tournament->crew_weapon[side][place];
    return TRUE;
}

s32 port_TournamentGivesCrews(void) {
    const PortTournament *tournament = &g_port_tournament;

    return tournament->phase == PORT_TOURNAMENT_PLAYING &&
           tournament->setup.rule == PORT_MATCH_CREW &&
           port_TournamentIsCpu(tournament, tournament->side_entrant[0]) &&
           port_TournamentIsCpu(tournament, tournament->side_entrant[1]);
}

/* Two on two, two CPU teams: a side's partner as drawn (port_tournament.h). */
s32 port_TournamentGivesPartner(s32 side, s32 *fighter, s32 *weapon) {
    const PortTournament *tournament = &g_port_tournament;

    if (tournament->phase != PORT_TOURNAMENT_PLAYING ||
        !tournament->setup.teams || side < 0 || side > 1 ||
        !port_TournamentIsCpu(tournament, tournament->side_entrant[0]) ||
        !port_TournamentIsCpu(tournament, tournament->side_entrant[1])) {
        return FALSE;
    }
    *fighter = tournament->partner_fighter[side];
    *weapon = tournament->partner_weapon[side];
    return TRUE;
}

/* Two on two: whether a slot's second is the CPU's (port_tournament.h). */
s32 port_TournamentPartnerIsCpu(s32 slot, s32 *is_cpu) {
    const PortTournament *tournament = &g_port_tournament;

    if (tournament->phase != PORT_TOURNAMENT_PLAYING ||
        !tournament->setup.teams || slot < 0 || slot > 1) {
        return FALSE;
    }
    *is_cpu =
        port_TournamentPartnerCpu(tournament, tournament->side_entrant[slot]);
    return TRUE;
}

/* A tournament's fight: the game's dice and rand() from the tournament's
 * (port_tournament.h). Not a room's match, whose session seeds them. */
void port_TournamentFightSeed(void) {
    PortTournament *tournament = &g_port_tournament;
    u32 seed;

    if (tournament->phase != PORT_TOURNAMENT_PLAYING || tournament->online) {
        return;
    }
    seed = port_TournamentDie(tournament, 0);
    rng_SetSeed((s32)seed);
    srand(seed);
}

/* The match in play won by the side `winner`: the bracket told, the
 * bracket asked for at the main menu. */
static void port_TournamentDecide(PortTournament *tournament, s32 winner) {
    const PortBracketMatch *match;
    s32 entrant;
    s32 side;

    match = &tournament->bracket.match[tournament->match];
    entrant = tournament->side_entrant[winner];
    for (side = 0; side < 2; side++) {
        s32 who = tournament->side_entrant[side];

        if (who < PORT_BRACKET_MOST) {
            tournament->last_fighter[who] = tournament->fighter[side];
            tournament->last_weapon[who] = tournament->weapon[side];
        }
    }
    if (port_BracketReport(&tournament->bracket, tournament->match,
                           match->who[0] == entrant ? 0 : 1)) {
        tournament->decided++;
    }
    tournament->phase = port_BracketIsDone(&tournament->bracket)
                            ? PORT_TOURNAMENT_DONE
                            : PORT_TOURNAMENT_BETWEEN;
    tournament->dice_kept = tournament->dice;
    /* (a room's match: its session ends here, the room's bracket told) */
    tournament->ask_bracket = !tournament->online;
}

/* The match decided at its result's card: the bracket told, the
 * main menu. */
s32 port_TournamentMatchOver(s32 winner) {
    PortTournament *tournament = &g_port_tournament;

    if (tournament->phase != PORT_TOURNAMENT_PLAYING ||
        (winner != 0 && winner != 1)) {
        return FALSE;
    }
    port_TournamentDecide(tournament, winner);
    /* back to the main menu, as a Crew match's end goes (match.c) */
    cdrom_StopAndWait();
    snd_EndFight();
    g_disp_loading_screen = LOADING_SCREEN_NONE;
    g_menu_reopen_mode = 0;
    g_sys_screen = SCREEN_MENU_INIT;
    return TRUE;
}

/* A fighter's wounds, as the judges count them: the legs', the sword
 * arm's and the body's, and the off arm lost. */
static s32 port_TournamentWounds(const Fighter *fighter) {
    return fighter->leg_wounds + fighter->arm_wounds + fighter->body_wounds +
           (fighter->off_arm_ok == 0);
}

/* A team's fallen fighter counts more than any wounds. */
#define JUDGE_FALLEN 0x100

/* Two on two's judges: TRUE where the fight of four has gone the judges'
 * time with neither team out, each team's wounds (a fallen fighter more
 * than any) in `first` and `second`. */
static s32 port_TournamentJudgeFour(s32 *first, s32 *second) {
    s32 frames = 0;
    s32 who;

    if (port_DuoIsDecided()) {
        return FALSE;
    }
    *first = *second = 0;
    for (who = 0; who < PORT_DUO_FIGHTERS; who++) {
        const Fighter *fighter = port_DuoFighterOf(who);
        s32 *wounds = PORT_DUO_SLOT(who) == 0 ? first : second;

        if (fighter->frames_alive > frames) {
            frames = fighter->frames_alive;
        }
        *wounds += fighter->is_defeated ? JUDGE_FALLEN
                                        : port_TournamentWounds(fighter);
    }
    return frames >= PORT_TOURNAMENT_JUDGE_FRAMES;
}

/* Two CPUs past PORT_TOURNAMENT_JUDGE_FRAMES: the one less wounded
 * wins (the dice where they are alike), and out of the fight; in two on
 * two the team less wounded. */
s32 port_TournamentJudge(void) {
    PortTournament *tournament = &g_port_tournament;
    s32 first;
    s32 second;
    s32 winner;

    s32 cpus = port_TournamentIsCpu(tournament, tournament->side_entrant[0]) +
               port_TournamentIsCpu(tournament, tournament->side_entrant[1]);

    if (tournament->online && tournament->setup.teams) {
        /* (a room's two on two: a CPU partner circles as a CPU first) */
        cpus +=
            port_TournamentPartnerCpu(tournament, tournament->side_entrant[0]) +
            port_TournamentPartnerCpu(tournament, tournament->side_entrant[1]);
    }

    /* two CPUs; and in a room's match (online) a player against the CPU
     * too: the CPU circles him as it can circle another for ever, and the
     * whole room waits on the match */
    if (tournament->phase != PORT_TOURNAMENT_PLAYING ||
        cpus < (tournament->online ? 1 : 2)) {
        return FALSE;
    }
    if (port_DuoIsOn()) {
        if (!port_TournamentJudgeFour(&first, &second)) {
            return FALSE;
        }
    } else if (g_fighters[0].is_defeated || g_fighters[1].is_defeated ||
               (g_fighters[0].frames_alive < PORT_TOURNAMENT_JUDGE_FRAMES &&
                g_fighters[1].frames_alive < PORT_TOURNAMENT_JUDGE_FRAMES)) {
        return FALSE;
    } else {
        first = port_TournamentWounds(&g_fighters[0]);
        second = port_TournamentWounds(&g_fighters[1]);
    }
    winner = first < second   ? 0
             : second < first ? 1
                              : (s32)port_TournamentDie(tournament, 2);
    tournament->judged |= (u16)(1 << tournament->match);
    port_TournamentDecide(tournament, winner);
    /* out of the fight to the main menu, as the pause's Return to Main
     * Menu goes (main.c) */
    g_sys_screen = SCREEN_MENU_INIT;
    cdrom_StopAndWait();
    return TRUE;
}

/* The tournament over or left: nothing of it is the game's any more, and
 * the select screen's rule is the window's again (port_match.h). */
void port_TournamentEnd(void) {
    PortTournament *tournament = &g_port_tournament;

    if (tournament->phase == PORT_TOURNAMENT_OFF) {
        return;
    }
    tournament->phase = PORT_TOURNAMENT_OFF;
    tournament->ask_bracket = FALSE;
    port_MatchForgetPage();
}

void port_TournamentModeChosen(void) {
    if (g_port_tournament.phase == PORT_TOURNAMENT_BETWEEN ||
        g_port_tournament.phase == PORT_TOURNAMENT_DONE) {
        port_TournamentEnd();
    }
}

/* A tournament begun (tournament_ask.c, at the host's boundary): the
 * seeds, the bracket, the bracket shown at the main menu. */
void port_TournamentBegin(const PortTournamentSetup *setup) {
    PortTournament *tournament = &g_port_tournament;
    u8 seeds[PORT_BRACKET_MOST];
    u16 number = (u16)(tournament->number + 1);
    u16 taken[PORT_TOURNAMENT_ASKS];
    u32 i;

    for (i = 0; i < PORT_TOURNAMENT_ASKS; i++) {
        taken[i] = tournament->taken[i];
    }
    for (i = 0; i < sizeof(*tournament); i++) {
        ((u8 *)tournament)[i] = 0;
    }
    for (i = 0; i < PORT_TOURNAMENT_ASKS; i++) {
        tournament->taken[i] = taken[i];
    }
    tournament->setup = *setup;
    if (setup->rule == PORT_MATCH_CREW) {
        /* (Crew is one on one: its fighters change between fights) */
        tournament->setup.teams = FALSE;
    }
    for (i = 0; i < setup->count && tournament->setup.teams; i++) {
        PortTournamentEntrant *team = &tournament->setup.entrant[i];

        if (team->pad >= PORT_TOURNAMENT_PADS &&
            team->partner_pad < PORT_TOURNAMENT_PADS) {
            /* a team's player is its first, the CPU his partner */
            u8 pad = team->pad;
            u8 cpu = team->cpu;
            u8 fighter = team->fighter;
            u8 weapon = team->weapon;

            team->pad = team->partner_pad;
            team->cpu = team->partner_cpu;
            team->fighter = team->partner_fighter;
            team->weapon = team->partner_weapon;
            team->partner_pad = pad;
            team->partner_cpu = cpu;
            team->partner_fighter = fighter;
            team->partner_weapon = weapon;
        }
    }
    tournament->number = number;
    tournament->dice = setup->seed;
    port_BracketShuffle(seeds, setup->count, setup->seed);
    if (setup->seeding == PORT_TOURNAMENT_SEED_ORDER) {
        for (i = 0; i < setup->count; i++) {
            seeds[i] = (u8)i;
        }
    }
    if (!port_BracketBuild(
            &tournament->bracket, setup->count, setup->is_double, seeds)) {
        return;
    }
    for (i = 0; i < PORT_BRACKET_MOST; i++) {
        tournament->last_fighter[i] = PORT_TOURNAMENT_RANDOM;
        tournament->last_weapon[i] = PORT_TOURNAMENT_RANDOM;
    }
    tournament->phase = port_BracketIsDone(&tournament->bracket)
                            ? PORT_TOURNAMENT_DONE
                            : PORT_TOURNAMENT_BETWEEN;
    tournament->dice_kept = tournament->dice;
    tournament->ask_bracket = TRUE;
}

/* One kept begun again (port_tournament.h): begun from its setup, each
 * result reported again in its order, its dice as the last was decided. */
s32 port_TournamentResume(const PortTournamentKept *kept) {
    PortTournament *tournament = &g_port_tournament;
    s32 i;

    port_TournamentBegin(&kept->setup);
    if (tournament->phase == PORT_TOURNAMENT_OFF) {
        return FALSE;
    }
    for (i = 0; i < kept->results && i < PORT_BRACKET_MATCHES; i++) {
        s32 index = kept->result[i] >> 1;

        if (port_BracketNext(&tournament->bracket) != index ||
            !port_BracketReport(
                &tournament->bracket, index, kept->result[i] & 1)) {
            /* not this bracket's: nothing begun */
            port_TournamentEnd();
            return FALSE;
        }
        tournament->decided++;
    }
    for (i = 0; i < PORT_BRACKET_MOST; i++) {
        tournament->last_fighter[i] = kept->last_fighter[i];
        tournament->last_weapon[i] = kept->last_weapon[i];
    }
    tournament->judged = kept->judged;
    tournament->dice = kept->dice;
    tournament->dice_kept = kept->dice;
    tournament->resumed = TRUE;
    tournament->phase = port_BracketIsDone(&tournament->bracket)
                            ? PORT_TOURNAMENT_DONE
                            : PORT_TOURNAMENT_BETWEEN;
    return TRUE;
}

/* The window's asks for this input taken in, each once: a tournament
 * left, one begun, the next match played. */
static void port_TournamentTakeAsks(PortTournament *tournament) {
    s32 kind;

    for (kind = 0; kind < PORT_TOURNAMENT_ASKS; kind++) {
        u16 count;

        if (!port_TournamentAsked(kind, &count) ||
            count == tournament->taken[kind]) {
            continue;
        }
        tournament->taken[kind] = count;
        if (kind == PORT_TOURNAMENT_ASK_LEAVE) {
            port_TournamentEnd();
        } else if (kind == PORT_TOURNAMENT_ASK_BEGIN) {
            port_TournamentBegin(port_TournamentAskedSetup());
        } else if (kind == PORT_TOURNAMENT_ASK_RESUME) {
            port_TournamentResume(port_TournamentAskedKept());
        } else if (tournament->phase == PORT_TOURNAMENT_BETWEEN) {
            tournament->phase = PORT_TOURNAMENT_STARTING;
        }
    }
}

/* The input the game takes (port_tournament.h): the window's asks for it
 * taken in, then each side's pad its entrant's, the CPU's none; with two
 * CPUs, any pad's Start on the first. */
void port_TournamentTakeInput(struct PortInput *input) {
    PortTournament *tournament = &g_port_tournament;
    u16 buttons[PORT_INPUT_PADS];
    u16 start = 0;
    s32 people = 0;
    s32 pad;
    s32 side;

    if (port_ReplayIsPlaying()) {
        /* (a replay's input was taken as it was given to the sides) */
        return;
    }
    if (!port_SessionIsOn()) {
        /* (the window's asks are one machine's: never in a session) */
        port_TournamentTakeAsks(tournament);
    }
    if (tournament->phase != PORT_TOURNAMENT_PLAYING) {
        return;
    }
    for (pad = 0; pad < PORT_INPUT_PADS; pad++) {
        buttons[pad] = input->buttons[pad];
        start |= (u16)(buttons[pad] & PADstart);
        input->buttons[pad] = 0;
    }
    for (side = 0; side < 2; side++) {
        s32 entrant = tournament->side_entrant[side];
        const PortTournamentEntrant *team =
            &tournament->setup.entrant[entrant & (PORT_BRACKET_MOST - 1)];

        if (!port_TournamentIsCpu(tournament, entrant)) {
            input->buttons[side] = buttons[team->pad];
            people++;
        }
        if (!tournament->setup.teams) {
            continue;
        }
        /* two on two: a player partner's pad is the third (the first
         * side's) or the fourth, which the fight reads for him; at the
         * select screen's second place the side's own pad is his, or none
         * where the CPU picks for its partner */
        if (!port_TournamentPartnerCpu(tournament, entrant)) {
            input->buttons[2 + side] = buttons[team->partner_pad];
        }
        if (g_sys_screen == SCREEN_MENU_UPDATE && !tournament->began &&
            port_MatchCrewPlace() == 1) {
            input->buttons[side] =
                port_TournamentPartnerCpu(tournament, entrant)
                    ? 0
                    : buttons[team->partner_pad];
        }
    }
    if (people == 0) {
        /* two CPUs: any pad's Start pauses their fight (and its Return to
         * Main Menu leaves the match unplayed) */
        input->buttons[0] = start;
    }
}

/* ---- a room's tournament's match in a session ---- */

/* The match of `form` (port_tournament.h): a tournament of two in order,
 * the session's host's entrant first, its match asked for at once. */
void port_TournamentSessionBegin(const PortTournamentForm *form) {
    PortTournamentSetup setup;
    s32 i;
    u32 byte;

    for (byte = 0; byte < sizeof(setup); byte++) {
        ((u8 *)&setup)[byte] = 0;
    }
    setup.count = 2;
    setup.seeding = PORT_TOURNAMENT_SEED_ORDER;
    setup.rule = form->rule;
    setup.rule_count = form->rule_count;
    setup.seed = form->dice;
    setup.teams = form->teams;
    for (i = 0; i < 2; i++) {
        setup.entrant[i].pad = form->pad[i];
        setup.entrant[i].cpu = form->cpu[i];
        setup.entrant[i].fighter = form->fighter[i];
        setup.entrant[i].weapon = form->weapon[i];
        if (form->teams) {
            /* two on two: the team's second (a pad of the session's, or
             * the CPU), seated as a local tournament's */
            setup.entrant[i].partner_pad = form->partner_pad[i];
            setup.entrant[i].partner_cpu = form->partner_cpu[i];
            setup.entrant[i].partner_fighter = form->partner_fighter[i];
            setup.entrant[i].partner_weapon = form->partner_weapon[i];
        }
    }
    port_TournamentBegin(&setup);
    g_port_tournament.online = TRUE;
    g_port_tournament.ask_bracket = FALSE;
    if (g_port_tournament.phase == PORT_TOURNAMENT_BETWEEN) {
        g_port_tournament.phase = PORT_TOURNAMENT_STARTING;
    }
}

s32 port_TournamentSessionEntrant(s32 side) {
    const PortTournament *tournament = &g_port_tournament;

    if (!tournament->online || tournament->phase == PORT_TOURNAMENT_OFF ||
        side < 0 || side > 1) {
        return side;
    }
    return tournament->side_entrant[side];
}

s32 port_TournamentSessionDecided(s32 *entrant) {
    const PortTournament *tournament = &g_port_tournament;

    if (!tournament->online || tournament->decided == 0 ||
        tournament->bracket.champion >= PORT_BRACKET_MOST) {
        return FALSE;
    }
    *entrant = tournament->bracket.champion;
    return TRUE;
}
