/* What the training mode keeps outside the game's state (port_training.h):
 * the run's switches as the window or the command line asked for them,
 * the dummy's recorded slots and the moment kept. Outside the state, so
 * that a moment put back, run-ahead or a rollback takes none of them
 * away; the game's step reads them (src/port/training.c). */
#include "common.h"
#include "port_host.h"
#include "port_replay.h"
#include "bb2.h"

PortTrainingAreas g_port_training_areas;

static PortTrainingSwitches g_port_training_switches = {
    PORT_TRAINING_STAND, 0, FALSE, PORT_TRAINING_SLOW_LEAST};

/* The slots: each one's frames of the second pad's buttons, and how many
 * were recorded. */
static u16
    g_port_training_slots[PORT_TRAINING_SLOTS][PORT_TRAINING_SLOT_FRAMES];
static s32 g_port_training_lengths[PORT_TRAINING_SLOTS];

/* The moment: a snapshot of the state (port_state.h), made the first time
 * one is kept. */
static u8 *g_port_training_moment;
static s32 g_port_training_has_moment;
static s32 g_port_training_asked;
static u32 g_port_training_kept;
static u32 g_port_training_put_back;

/* The run's switches, each held to what it can be. */
void port_SetTrainingSwitches(const PortTrainingSwitches *switches) {
    PortTrainingSwitches *own = &g_port_training_switches;

    own->dummy = switches->dummy >= 0 && switches->dummy < PORT_TRAINING_DUMMIES
                     ? switches->dummy
                     : PORT_TRAINING_STAND;
    own->slot = switches->slot >= 0 && switches->slot < PORT_TRAINING_SLOTS
                    ? switches->slot
                    : 0;
    own->random = switches->random != 0;
    own->slow =
        switches->slow < PORT_TRAINING_SLOW_LEAST ? PORT_TRAINING_SLOW_LEAST
        : switches->slow > PORT_TRAINING_SLOW_MOST
            ? PORT_TRAINING_SLOW_MOST
            : switches->slow;
}

const PortTrainingSwitches *port_GetTrainingSwitches(void) {
    return &g_port_training_switches;
}

/* A frame of a slot written, the slot's length up to it; or, at -1, the
 * slot emptied. */
void port_TrainingKeep(s32 slot, s32 at, u16 buttons) {
    if (slot < 0 || slot >= PORT_TRAINING_SLOTS ||
        at >= PORT_TRAINING_SLOT_FRAMES) {
        return;
    }
    if (at < 0) {
        /* the slot emptied, to be recorded again */
        g_port_training_lengths[slot] = 0;
        return;
    }
    g_port_training_slots[slot][at] = buttons;
    g_port_training_lengths[slot] = at + 1;
}

s32 port_TrainingKeptLength(s32 slot) {
    return slot >= 0 && slot < PORT_TRAINING_SLOTS
               ? g_port_training_lengths[slot]
               : 0;
}

u16 port_TrainingKept(s32 slot, s32 at) {
    return slot >= 0 && slot < PORT_TRAINING_SLOTS && at >= 0 &&
                   at < g_port_training_lengths[slot]
               ? g_port_training_slots[slot][at]
               : 0;
}

void port_TrainingAsk(s32 what) { g_port_training_asked = what; }

/* The state's runs that are the run's own (config/port_state.txt's
 * `run`: a test's plan), which a moment put back leaves as they are: the
 * run's input goes on from where it is, as a player's hands do. */
static u8 *g_port_training_run;

/* Those runs copied aside (`out`), or back. */
static void port_TrainingRunCopy(s32 out) {
    u32 data = (u32)(g_port_state_data_end - g_port_run_data);
    u32 bss = (u32)(g_port_state_bss_end - g_port_run_bss);
    u32 i;

    if (g_port_training_run == NULL) {
        g_port_training_run = port_HostAllocate(data + bss + 1);
        if (g_port_training_run == NULL) {
            return;
        }
    }
    for (i = 0; i < data; i++) {
        if (out) {
            g_port_training_run[i] = (u8)g_port_run_data[i];
        } else {
            g_port_run_data[i] = (char)g_port_training_run[i];
        }
    }
    for (i = 0; i < bss; i++) {
        if (out) {
            g_port_training_run[data + i] = (u8)g_port_run_bss[i];
        } else {
            g_port_run_bss[i] = (char)g_port_training_run[data + i];
        }
    }
}

static u16 g_port_training_held;

void port_TrainingNoteHeld(u16 buttons) { g_port_training_held = buttons; }

/* The moment put back: the game's state, but for the run's input. */
static void port_TrainingPutBack(void) {
    PortPadsNow pads;

    /* the plan's runs, and the pads as the PC holds them now (pad.c):
     * the driver's read put back with the moment would be the one it was
     * kept at, Select and L1 held, and keep the moment again */
    port_GetPadsNow(&pads);
    port_TrainingRunCopy(TRUE);
    port_StateLoad(g_port_training_moment);
    port_TrainingRunCopy(FALSE);
    port_SetPadsNow(&pads);
    g_port_training.last = g_port_training_held;
}

/* ---- the guard's look ---- */

/* What the looks saw, the newest last: for the fight's frames `first` to
 * `last` (PortTraining.frames), whether the blow reaches the dummy. A
 * frame run again (the rollback self-test) or ahead finds it there as the
 * frame did; a moment put back, which takes the count of frames back, and a
 * boundary out of training forget them all. */
#define LOOKS_KEPT 16
/* the steps a look runs at most: a blow's frames of hitting are fewer */
#define LOOK_STEPS_MOST 24

typedef struct {
    u32 first;
    u32 last;
    u8 reaches;
    u8 thrown; /* at a thing thrown: it lands at `last` where it reaches */
} TrainingLook;

/* What a look saw of the blow (port_TrainingNoteReached). */
enum {
    LOOK_SAW_NOTHING = 0,
    LOOK_SAW_BLADE = 1, /* it met the dummy's blade, which stood in its way */
    LOOK_SAW_BODY = 2,  /* it landed on the dummy's body */
};

static TrainingLook g_port_training_looks[LOOKS_KEPT];
static s32 g_port_training_look_count;
static s32 g_port_training_looking;
/* the look running is at a thing thrown, and the steps it has run */
static s32 g_port_training_look_thrown;
static s32 g_port_training_look_steps;
static s32 g_port_training_saw;
static u32 g_port_training_looks_made;
static u32 g_port_training_looks_body;
static u32 g_port_training_looks_blade;
static u32 g_port_training_looks_given_up;
static u32 g_port_training_thrown_looks;
static u32 g_port_training_thrown_lands;
static u32 g_port_training_thrown_given_up;

s32 port_TrainingLooking(void) { return g_port_training_looking; }

/* What the looks saw for the fight's frame `frame` (port_training.h):
 * whether the blow reaches the dummy, or -1 where nothing was looked for
 * it. */
s32 port_TrainingLookedAt(u32 frame) {
    s32 i;

    for (i = g_port_training_look_count - 1; i >= 0; i--) {
        const TrainingLook *look = &g_port_training_looks[i];

        if (!look->thrown && frame >= look->first && frame <= look->last) {
            return look->reaches;
        }
    }
    return -1;
}

/* What the looks at a thing thrown saw for the fight's frame `frame`
 * (port_training.h): whether it lands on the dummy, and at which frame;
 * -1 where nothing was looked. */
s32 port_TrainingThrownLookedAt(u32 frame, u32 *lands_at) {
    s32 i;

    for (i = g_port_training_look_count - 1; i >= 0; i--) {
        const TrainingLook *look = &g_port_training_looks[i];

        if (look->thrown && frame >= look->first && frame <= look->last) {
            *lands_at = look->last;
            return look->reaches;
        }
    }
    return -1;
}

/* fighter_hit.c's moments of a blow reaching the fighter of `side`
 * (port_training.h), which a look watches the dummy for. */
void port_TrainingNoteReached(s32 side, s32 body) {
    if (g_port_training_looking && !g_port_training_look_thrown && side == 1 &&
        g_port_training_saw != LOOK_SAW_BODY) {
        g_port_training_saw = body ? LOOK_SAW_BODY : LOOK_SAW_BLADE;
    }
}

/* object.c's moment of a thing thrown reaching the body of the fighter of
 * `side` (port_training.h), which a look at a thing thrown watches for. */
void port_TrainingNoteThrownReached(s32 side) {
    if (g_port_training_looking && g_port_training_look_thrown && side == 1) {
        g_port_training_saw = LOOK_SAW_BODY;
    }
}

/* After each step of a look: stopped where it saw what it looked for. */
static s32 port_TrainingLookStops(void) {
    g_port_training_look_steps++;
    return g_port_training_saw != LOOK_SAW_NOTHING;
}

/* Where the dummy guards and an attack is about to land: the fight run on
 * from here with the dummy standing, unseen, and what it saw kept for the
 * frames the guard answers in. Once for a blow: a boundary whose next frame
 * has been looked for runs nothing. A look given up before it saw the blow
 * reach (a step that loads, a test's plan ending in it) keeps nothing, and
 * the guard judges by the CPU's estimate (training.c).
 *
 * At a thing thrown (`thrown`) likewise, but for the frames of its flight
 * the look ran: to the frame it lands at, or through all of them where it
 * does not, and a thing still on its way after them is looked at again. A
 * look given up keeps nothing, and the dummy stands. */
static void port_TrainingLookAt(s32 thrown) {
    TrainingLook *look;
    u32 first;
    u32 last;
    s32 steps;
    s32 ran;
    s32 i;

    if (!port_TrainingGuardDue(thrown, &first, &last, &steps)) {
        return;
    }
    if (thrown ? port_TrainingThrownLookedAt(first, &last) >= 0
               : port_TrainingLookedAt(first) >= 0) {
        return;
    }
    g_port_training_looking = TRUE;
    g_port_training_look_thrown = thrown;
    g_port_training_look_steps = 0;
    g_port_training_saw = LOOK_SAW_NOTHING;
    ran = port_RunUnseen(steps < LOOK_STEPS_MOST ? steps : LOOK_STEPS_MOST,
                         port_TrainingLookStops);
    g_port_training_looking = FALSE;
    g_port_training_look_thrown = FALSE;
    if (!ran && g_port_training_saw == LOOK_SAW_NOTHING) {
        if (thrown) {
            g_port_training_thrown_given_up++;
        } else {
            g_port_training_looks_given_up++;
        }
        return;
    }
    if (thrown) {
        /* the frame it lands at, or the last of its flight looked at */
        last = first + (u32)(g_port_training_look_steps > 0
                                 ? g_port_training_look_steps - 1
                                 : 0);
    }
    if (g_port_training_look_count == LOOKS_KEPT) {
        for (i = 1; i < LOOKS_KEPT; i++) {
            g_port_training_looks[i - 1] = g_port_training_looks[i];
        }
        g_port_training_look_count--;
    }
    look = &g_port_training_looks[g_port_training_look_count++];
    look->first = first;
    look->last = last;
    look->reaches = (u8)(g_port_training_saw != LOOK_SAW_NOTHING);
    look->thrown = (u8)thrown;
    if (thrown) {
        g_port_training_thrown_looks++;
        g_port_training_thrown_lands += g_port_training_saw == LOOK_SAW_BODY;
        return;
    }
    g_port_training_looks_made++;
    g_port_training_looks_body += g_port_training_saw == LOOK_SAW_BODY;
    g_port_training_looks_blade += g_port_training_saw == LOOK_SAW_BLADE;
}

/* A boundary's looks: at a blow, then at a thing thrown. */
static void port_TrainingLook(void) {
    port_TrainingLookAt(FALSE);
    port_TrainingLookAt(TRUE);
}

/* The run's looks, at its end (port_training.h): how many, and where
 * the blows they looked at would have gone. */
void port_PrintTrainingReport(void) {
    if (g_port_training_looks_made != 0) {
        port_Log("rebushido: training: the guard looked ahead at %u blows: "
                 "%u would land, %u would meet the dummy's blade, %u would "
                 "not reach it (%u looks given up)\n",
                 g_port_training_looks_made, g_port_training_looks_body,
                 g_port_training_looks_blade,
                 g_port_training_looks_made - g_port_training_looks_body -
                     g_port_training_looks_blade,
                 g_port_training_looks_given_up);
    }
    if (g_port_training_thrown_looks != 0) {
        port_Log("rebushido: training: the guard looked ahead at %u flights "
                 "of a thing thrown: %u would land, %u would not reach it "
                 "(%u looks given up)\n",
                 g_port_training_thrown_looks, g_port_training_thrown_lands,
                 g_port_training_thrown_looks - g_port_training_thrown_lands,
                 g_port_training_thrown_given_up);
    }
}

/* At a frame's boundary, between two steps, where the state is whole: the
 * moment kept, or put back; then the guard's look. */
void port_TrainingBoundary(void) {
    s32 what = g_port_training_asked;

    g_port_training_asked = 0;
    if (!g_port_training.is_on) {
        g_port_training_look_count = 0;
    }
    if (port_ReplayIsPlaying()) {
        return;
    }
    if (what == PORT_TRAINING_KEEP) {
        if (g_port_training_moment == NULL) {
            g_port_training_moment = port_HostAllocate(port_StateSize());
            if (g_port_training_moment == NULL) {
                port_Log("rebushido: training: no memory for a moment\n");
                return;
            }
        }
        port_StateSave(g_port_training_moment);
        g_port_training_has_moment = TRUE;
        g_port_training_kept++;
        port_Log("rebushido: training: the moment kept\n");
    } else if (what == PORT_TRAINING_PUT_BACK && g_port_training_has_moment) {
        port_TrainingPutBack();
        g_port_training_put_back++;
        /* the fight's count of frames is back where it was kept */
        g_port_training_look_count = 0;
        port_Log("rebushido: training: the moment put back\n");
    }
    port_TrainingLook();
}

u32 port_TrainingMomentsKept(void) { return g_port_training_kept; }

u32 port_TrainingMomentsPutBack(void) { return g_port_training_put_back; }
