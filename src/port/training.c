/* The native port's training mode (port_training.h; docs/PORT.md,
 * "Training"): what a fight of training is, as the game's state. A state
 * file: what is here is saved, put back and hashed with the game's own
 * variables, so a moment put back puts the dummy, the freeze and the
 * presses shown back with the fighters. The recordings are kept outside
 * the state (training_kept.c). */
#include "common.h"
#include "bb2.h"

/* The game's mark of a blade frame not in the move (Fighter's
 * hit_start_frames). */
#define NO_FRAME 0xFF
/* The dummy that guards presses its answer from this many frames before
 * the blow can land to the frame it can (the game's CPU from the one
 * before: cpu.c's threat, other->move_frame + 1 >= its hit frame). */
#define GUARD_LEAD 1
/* The dummy that guards a thing thrown presses its answer from this many
 * frames before it lands to the frame it does: an attack begun then is in
 * its first frames as the thing reaches it, and beats it aside
 * (fighter_TakeHit, the clash frames). */
#define THROWN_LEAD 1
/* A look at a thing thrown runs this many frames of its flight at most: a
 * thrown blade crosses the fighters' distance at a fight's start in fewer.
 * One that has not landed by then is looked at again. */
#define THROWN_LOOK_STEPS 24
/* Training's own numbers for a random slot: a linear congruential
 * generator's (Numerical Recipes'), never the game's rng. */
#define SEED_MUL 1664525U
#define SEED_ADD 1013904223U
#define SEED_START 0x5EED7A11U
#define SEED_SHIFT 16

#define PAD_BUTTONS 0xFFFF

PortTraining g_port_training;

s32 port_TrainingIsOn(void) { return g_port_training.is_on; }

/* A mode chosen on the main menu: training afresh, nothing recorded,
 * played or held from before but what is kept outside the state; or not
 * training. Never in a session. */
void port_TrainingChoose(s32 on) {
    PortTraining *training = &g_port_training;
    u32 i;

    /* a fresh training: nothing recorded, played or held from before but
     * what training keeps outside the state */
    for (i = 0; i < sizeof(*training); i++) {
        ((u8 *)training)[i] = 0;
    }
    training->is_on = (u8)(on != 0 && !port_SessionIsOn());
    training->seed = SEED_START;
}

void port_TrainingPause(s32 up) {
    /* nothing of training's written outside it */
    if (g_port_training.is_on) {
        g_port_training.in_pause = (u8)(up != 0);
    }
}

/* ---- the presses shown ---- */

static void port_TrainingShow(s32 pad, u16 buttons) {
    PortTraining *training = &g_port_training;
    PortTrainingPress *shown = training->shown[pad];
    s32 i;

    if (training->shown_count[pad] != 0 && shown[0].buttons == buttons) {
        if (shown[0].frames < PAD_BUTTONS) {
            shown[0].frames++;
        }
        return;
    }
    for (i = PORT_TRAINING_SHOWN - 1; i > 0; i--) {
        shown[i] = shown[i - 1];
    }
    shown[0].buttons = buttons;
    shown[0].frames = 1;
    if (training->shown_count[pad] < PORT_TRAINING_SHOWN) {
        training->shown_count[pad]++;
    }
}

/* ---- the dummy ---- */

/* The attack the guard answers, as the dummy's next frame will see it:
 * the player's armed, its first hit frame this frame or the next (the
 * game's CPU's own lead, cpu.c's threat). Its first and last frames of
 * hitting; FALSE where there is none. */
static s32 port_TrainingAttackDue(s32 *start, s32 *end) {
    const Fighter *player = &g_fighters[0];
    s32 blade = player->hit_start_frames[0] != NO_FRAME ? 0 : 1;

    *start = player->hit_start_frames[blade];
    *end = player->hit_end_frames[blade];
    return player->attack_armed && *start != NO_FRAME &&
           player->move_frame + GUARD_LEAD >= *start &&
           player->move_frame <= *start;
}

/* The guard: as the game's CPU answers an attack about to land (cpu.c,
 * the threat's guard scripts g_cpu_script_guard_a and _b), the frontal
 * attack's button against an attack begun with the second kind, the
 * reverse attack's against one begun with the first, pressed from a frame
 * before the blow can land. Those are Circle and Cross in the game's own
 * button configuration (pad.c, pad_ResetConfig).
 *
 * Only a blow that would land: the host's look (port_TrainingGuardDue,
 * training_kept.c) ran the fight on from the boundary before this frame,
 * the dummy standing, and saw whether the blade reaches its body; one
 * that would not (swung from too far off, or stopped by the dummy's own
 * blade in the way) is let by, as a player would let a swing at the air
 * go by. Where nothing was looked for the frame (a frame run ahead of the
 * boundary that looks, or no room for a look), the game's CPU's own
 * estimate of the reach (cpu.c's CPU_THREAT_NEAR: the motion's reach, the
 * weapon's, the attacker's size; cpu_PortBlowReach) stands in. */
static u16 port_TrainingGuardBlow(void) {
    PortTraining *training = &g_port_training;
    Fighter *player = &g_fighters[0];
    s32 start;
    s32 end;
    s32 lands;

    if (!port_TrainingAttackDue(&start, &end)) {
        return 0;
    }
    lands = port_TrainingLookedAt(training->frames);
    if (lands < 0) {
        lands = cpu_PortBlowReach(player) >= g_fight_distance;
    }
    if (!lands) {
        training->let_by++;
        return 0;
    }
    training->guards++;
    return (player->attack_kind & 1) ? FIGHTER_PAD_FRONTAL_ATTACK
                                     : FIGHTER_PAD_REVERSE_ATTACK;
}

/* Whether something the player threw is on its way to the dummy, as
 * object_HitFighters tests it: in flight, and touching nothing yet. */
static s32 port_TrainingThrownDue(void) {
    s32 i;

    for (i = 0; i < OBJECT_COUNT; i++) {
        const LooseObject *object = &g_object_pool[i];

        if (object->kind != OBJECT_NONE && object->can_hit_fighter &&
            object->is_moving && object->owner == 0) {
            return TRUE;
        }
    }
    return FALSE;
}

/* The guard against a thing thrown: as the game's CPU meets one that is
 * nearly there (port_CpuDodge, the frontal guard), the frontal attack's
 * button from a frame before it lands, an attack just begun beating it
 * aside; only one the look saw land (port_TrainingThrownLookedAt). One
 * that would not reach the dummy is let by; where nothing was looked, the
 * dummy stands. */
static u16 port_TrainingGuardThrown(void) {
    PortTraining *training = &g_port_training;
    u32 lands_at;
    s32 lands;

    if (!port_TrainingThrownDue()) {
        return 0;
    }
    lands = port_TrainingThrownLookedAt(training->frames, &lands_at);
    if (lands == 0) {
        training->thrown_let_by++;
        return 0;
    }
    if (lands < 0 || training->frames + THROWN_LEAD < lands_at ||
        training->frames > lands_at) {
        return 0;
    }
    training->thrown_guards++;
    return FIGHTER_PAD_FRONTAL_ATTACK;
}

/* The guard's answer this frame: to a blow, or else to a thing thrown. */
static u16 port_TrainingGuard(void) {
    u16 buttons;

    /* the look's own frames: the dummy stands, to see where the blow goes */
    if (port_TrainingLooking()) {
        return 0;
    }
    buttons = port_TrainingGuardBlow();
    return buttons != 0 ? buttons : port_TrainingGuardThrown();
}

/* Whether the host looks at this boundary (port_training.h): the dummy
 * guards, and its next frame of the fight answers an attack. The frames of
 * the fight the look is for (PortTraining.frames, `*first` to `*last`, the
 * frames the guard presses in), and the steps it runs: to the blow's last
 * frame of hitting, and one. With `thrown`, a thing the player threw on
 * its way: the look from the next frame for a while of its flight. */
s32 port_TrainingGuardDue(s32 thrown, u32 *first, u32 *last, s32 *steps) {
    const PortTraining *training = &g_port_training;
    const Fighter *player = &g_fighters[0];
    s32 start;
    s32 end;

    if (!training->is_on || g_sys_screen != SCREEN_FIGHT_UPDATE ||
        training->in_pause || training->holding || training->recording ||
        training->playing ||
        port_GetTrainingSwitches()->dummy != PORT_TRAINING_GUARD) {
        return FALSE;
    }
    if (thrown) {
        if (!port_TrainingThrownDue()) {
            return FALSE;
        }
        *first = training->frames;
        *last = training->frames + THROWN_LOOK_STEPS - 1;
        *steps = THROWN_LOOK_STEPS;
        return TRUE;
    }
    if (!port_TrainingAttackDue(&start, &end)) {
        return FALSE;
    }
    *first = training->frames;
    *last = training->frames + (u32)(start - player->move_frame);
    *steps =
        (end != NO_FRAME && end > start ? end : start) - player->move_frame + 2;
    return TRUE;
}

/* The slot the playback plays next: the window's, or one of those
 * recorded at random. -1 where none has anything. */
static s32 port_TrainingNextSlot(void) {
    PortTraining *training = &g_port_training;
    const PortTrainingSwitches *switches = port_GetTrainingSwitches();
    s32 kept[PORT_TRAINING_SLOTS];
    s32 count = 0;
    s32 i;

    if (!switches->random) {
        return port_TrainingKeptLength(switches->slot) > 0
                   ? switches->slot
                   : -1;
    }
    for (i = 0; i < PORT_TRAINING_SLOTS; i++) {
        if (port_TrainingKeptLength(i) > 0) {
            kept[count++] = i;
        }
    }
    if (count == 0) {
        return -1;
    }
    training->seed = training->seed * SEED_MUL + SEED_ADD;
    return kept[(training->seed >> SEED_SHIFT) % (u32)count];
}

static void port_TrainingPlayFromStart(void) {
    PortTraining *training = &g_port_training;
    s32 slot = port_TrainingNextSlot();

    training->playing = (u8)(slot >= 0 ? slot + 1 : 0);
    training->played_slot = (u16)(slot >= 0 ? slot : 0);
    training->play_at = 0;
}

/* The dummy's buttons this frame, from the player's own where the dummy
 * is being recorded. */
static u16 port_TrainingDummy(u16 *own) {
    PortTraining *training = &g_port_training;
    const PortTrainingSwitches *switches = port_GetTrainingSwitches();
    u16 buttons;

    if (training->recording) {
        buttons = *own;
        *own = 0;
        if (!g_port_ahead) {
            port_TrainingKeep(
                training->recording - 1, training->record_at, buttons);
        }
        if (++training->record_at >= PORT_TRAINING_SLOT_FRAMES) {
            training->recording = 0;
        }
        return buttons;
    }
    training->dummy = (u8)switches->dummy;
    if (training->playing &&
        training->play_at >= port_TrainingKeptLength(training->played_slot)) {
        /* the slot played to its end: round again from the start of one
         * where the dummy plays back, and otherwise back to what it does */
        training->playing = 0;
        if (switches->dummy == PORT_TRAINING_PLAYBACK) {
            port_TrainingPlayFromStart();
        }
    } else if (
        !training->playing && switches->dummy == PORT_TRAINING_PLAYBACK) {
        port_TrainingPlayFromStart();
    }
    if (training->playing) {
        training->dummy = PORT_TRAINING_PLAYBACK;
        return port_TrainingKept(training->played_slot, training->play_at++);
    }
    if (switches->dummy == PORT_TRAINING_GUARD) {
        return port_TrainingGuard();
    }
    return 0;
}

/* ---- Select's presses ---- */

static void port_TrainingCommand(u16 fresh) {
    PortTraining *training = &g_port_training;
    /* asked of what is outside the state: not by a frame run ahead, which
     * is put back after; a frame run again is the frame's own, and asks
     * again what it asked the first time */
    s32 is_heard = !g_port_ahead;

    if (fresh & PADRdown) {
        if (training->recording) {
            training->recording = 0;
        } else {
            training->recording = (u8)(port_GetTrainingSwitches()->slot + 1);
            training->record_at = 0;
            training->playing = 0;
            if (is_heard) {
                /* the slot begins again empty */
                port_TrainingKeep(training->recording - 1, -1, 0);
            }
        }
    }
    if ((fresh & PADRright) && !training->recording) {
        port_TrainingPlayFromStart();
    }
    if ((fresh & PADL1) && is_heard) {
        port_TrainingAsk(PORT_TRAINING_KEEP);
    }
    if ((fresh & PADR1) && is_heard) {
        port_TrainingAsk(PORT_TRAINING_PUT_BACK);
    }
    if (fresh & PADL2) {
        training->slow =
            training->slow ? 0 : (u8)port_GetTrainingSwitches()->slow;
    }
    if (fresh & PADRup) {
        training->frozen = (u8)!training->frozen;
        training->step = 0;
    }
    if (fresh & PADRleft) {
        training->frozen = 1;
        training->step = 1;
    }
}

/* The input the game takes (port_training.h): outside a fight of
 * training as it is; in one, Select's presses are training's, the
 * first pad's buttons its fighter's (with what was pressed while the
 * fight was held) and the second pad's the dummy's. While the fight is
 * held none of it is read: the presses are kept for its next frame. */
void port_TrainingTakeInput(struct PortInput *input) {
    PortTraining *training = &g_port_training;
    u16 own;
    u16 theirs;
    u16 fresh;

    if (!training->is_on) {
        return;
    }
    own = input->buttons[0];
    fresh = own & (u16)~training->last;
    training->last = own;
    port_TrainingNoteHeld(own);
    if (g_sys_screen != SCREEN_FIGHT_UPDATE || training->in_pause) {
        return;
    }
    if (own & PADselect) {
        port_TrainingCommand(fresh);
        own = 0;
    }
    if (training->holding) {
        /* held: the fight does not read this input; what is pressed is
         * kept for its next frame, and Start is the pause's */
        training->latched[0] |= own & (u16)~PADstart;
        if (fresh & own & PADstart) {
            training->wants_pause = 1;
        }
        input->buttons[1] = 0;
        return;
    }
    own |= training->latched[0];
    training->latched[0] = 0;
    theirs = port_TrainingDummy(&own);
    input->buttons[0] = own;
    input->buttons[1] = theirs;
    port_TrainingShow(0, own);
    port_TrainingShow(1, theirs);
    training->frames++;
}

/* ---- the hit areas ---- */

/* The projection, as the renderer projects the frame (duo.c's tags): the
 * view's rotation from the camera's place, the coprocessor's plane and
 * offset, the frame squashed to half its height. */
#define FIXED_SHIFT 12
#define OFFSET_SHIFT 16
#define NEAREST_DEPTH 64
#define SCREEN_LIMIT 0x7000

/* A world point on the game's screen, and a radius about it there: FALSE
 * behind the camera or far off the screen. */
static s32 port_TrainingProject(
    const Vec3 *at, s32 radius, s16 *x, s16 *y, s16 *radius_out) {
    const MATRIX *view = &g_render_view_matrix;
    const s32 *eye = g_node_camera_root_ptr->world.t;
    s32 rel[3];
    s32 out[3];
    s32 h = (s32)(port_GteReadControl(PORT_GTE_PLANE) & 0xFFFF);
    s32 ofx = (s32)port_GteReadControl(PORT_GTE_OFX) >> OFFSET_SHIFT;
    s32 ofy = (s32)port_GteReadControl(PORT_GTE_OFY) >> OFFSET_SHIFT;
    s32 sx;
    s32 sy;
    s32 i;

    rel[0] = (at->x - eye[0]) >> 2;
    rel[1] = (at->y - eye[1]) >> 2;
    rel[2] = (at->z - eye[2]) >> 2;
    for (i = 0; i < 3; i++) {
        out[i] = (view->m[i][0] * rel[0] + view->m[i][1] * rel[1] +
                  view->m[i][2] * rel[2]) >>
                 (FIXED_SHIFT - 2);
    }
    if (out[2] < NEAREST_DEPTH) {
        return FALSE;
    }
    sx = ofx + out[0] * h / out[2];
    sy = ofy + (out[1] / 2) * h / out[2];
    if (sx < -SCREEN_LIMIT || sx > SCREEN_LIMIT || sy < -SCREEN_LIMIT ||
        sy > SCREEN_LIMIT) {
        return FALSE;
    }
    *x = (s16)sx;
    *y = (s16)sy;
    if (radius_out != NULL) {
        *radius_out = (s16)(radius * h / out[2]);
    }
    return TRUE;
}

/* The group of a body point (enum BodyPointId): what the window colours
 * it by. */
static u8 port_TrainingAreaGroup(s32 point) {
    return point == BODY_HEAD     ? 0
           : point < BODY_OFF_ARM ? 1
           : point < BODY_LEGS    ? 2
                                  : 3;
}

/* Before the frame's hit tests (fight.c): the frame's sweeps and shots
 * noted afresh as fighter_hit.c makes them, and whether the frame's test
 * is a paired move's blow (fight_UpdateFighterPair). Not in the guard's
 * look, whose frames are never shown. */
void port_TrainingNoteSweep(void) {
    PortTrainingAreas *areas = &g_port_training_areas;
    s32 i;

    areas->noting = (u8)(g_port_training.is_on && !port_TrainingLooking());
    if (!areas->noting) {
        return;
    }
    areas->sweep_paired = (u8)(g_fighters[0].move_kind == MOVE_KIND_PAIRED);
    areas->sweep_count[0] = 0;
    areas->sweep_count[1] = 0;
    for (i = 0; i < 3; i++) {
        areas->sweep_kinds[0][i] = 0;
        areas->sweep_kinds[1][i] = 0;
    }
    areas->shot_count[0] = 0;
    areas->shot_count[1] = 0;
    areas->thrown_count[0] = 0;
    areas->thrown_count[1] = 0;
    areas->dirt_count[0] = 0;
    areas->dirt_count[1] = 0;
}

/* A triangle fight_TestBladesOnBodies tests the weapon of `side` by,
 * from its corners as the test has them (port_training.h). */
void port_TrainingNoteTested(s32 side, s32 kind, const Vec3 *first,
                             const Vec3 *second, const Vec3 *third) {
    PortTrainingAreas *areas = &g_port_training_areas;
    s32 at;

    if (!areas->noting || side < 0 || side > 1 ||
        areas->sweep_count[side] >= PORT_TRAINING_SWEEP_TRIS) {
        return;
    }
    at = areas->sweep_count[side]++;
    areas->sweep_kinds[side][kind]++;
    areas->sweep_kind[side][at] = (u8)kind;
    areas->tested[side][at][0] = *first;
    areas->tested[side][at][1] = *second;
    areas->tested[side][at][2] = *third;
}

/* A shot fighter_TestShot tests against a body: its line from the muzzle
 * on (port_training.h). */
void port_TrainingNoteShot(s32 side, const Vec3 *from, const Vec3 *to) {
    PortTrainingAreas *areas = &g_port_training_areas;
    s32 at;

    if (!areas->noting || side < 0 || side > 1 ||
        areas->shot_count[side] >= PORT_TRAINING_SHOTS) {
        return;
    }
    at = areas->shot_count[side]++;
    areas->shot_line[side][at][0] = *from;
    areas->shot_line[side][at][1] = *to;
}

/* A thing in flight object_HitFighters tests against a body: its step
 * from where it was the frame before (port_training.h). */
void port_TrainingNoteThrown(s32 side, const Vec3 *from, const Vec3 *to) {
    PortTrainingAreas *areas = &g_port_training_areas;
    s32 at;

    if (!areas->noting || side < 0 || side > 1 ||
        areas->thrown_count[side] >= PORT_TRAINING_THROWN) {
        return;
    }
    at = areas->thrown_count[side]++;
    areas->thrown_line[side][at][0] = *from;
    areas->thrown_line[side][at][1] = *to;
}

/* A handful of dirt object_DirtHitFighters tests the other by: where it
 * is, how near it catches, and the point of his it measures to. */
void port_TrainingNoteDirt(
    s32 side, const Vec3 *at, s32 reach, const Vec3 *target) {
    PortTrainingAreas *areas = &g_port_training_areas;
    s32 i;

    if (!areas->noting || side < 0 || side > 1 ||
        areas->dirt_count[side] >= PORT_TRAINING_DIRT) {
        return;
    }
    i = areas->dirt_count[side]++;
    areas->dirt_at[side][i] = *at;
    areas->dirt_reach[side][i] = reach;
    areas->dirt_target_at[side] = *target;
}

/* The frame's hit areas into what the window reads (port_training.h). */
void port_TrainingNoteAreas(void) {
    PortTrainingAreas *areas = &g_port_training_areas;
    s32 side;
    s32 i;
    s32 k;

    if (port_TrainingLooking()) {
        return;
    }
    areas->noting = FALSE;
    if (!g_port_training.is_on) {
        areas->on = FALSE;
        return;
    }
    areas->frame = g_disp_frame_count;
    areas->on = TRUE;
    for (side = 0; side < 2; side++) {
        const Fighter *fighter = &g_fighters[side];

        /* the points as fighter_PlacePoints left them for the hit tests
         * this frame, the scratchpad's (fight.h) */
        for (i = 0; i < PORT_TRAINING_BODY_POINTS; i++) {
            const BodyPoint *point = &g_fighter_body_points[side][i];
            PortTrainingArea *area = &areas->body[side][i];
            s16 core = 0;

            area->group = port_TrainingAreaGroup(i);
            area->seen = (u8)port_TrainingProject(
                &SPAD->body_points[side][i], point->radius, &area->x, &area->y,
                &area->radius);
            if (area->seen && point->has_core) {
                port_TrainingProject(
                    &SPAD->body_points[side][i], point->core_radius, &area->x,
                    &area->y, &core);
            }
            area->core_radius = core;
        }
        areas->blade_points[side] =
            (u8)(fighter->weapon_id == WEAPON_ID_NAGINATA ||
                         fighter->weapon_id == WEAPON_ID_YARI
                     ? PORT_TRAINING_BLADE_POINTS
                     : PORT_TRAINING_BLADE_POINTS - 1);
        areas->blade_live[side] =
            (u8)(fighter->weapon_live_state != WEAPON_LIVE_OFF &&
                 !fighter->is_defeated);
        areas->blade_hits[side] = (u8)(fighter->hit_window_open != 0);
        for (i = 0; i < PORT_TRAINING_BLADE_POINTS; i++) {
            areas->blade_seen[side][i] = (u8)port_TrainingProject(
                &SPAD->weapon_points[side][i], 0, &areas->blade[side][i][0],
                &areas->blade[side][i][1], NULL);
        }
        /* the off hand's blade, a sidearm's (fighter_PlacePoints' second
         * points) */
        areas->off_hand_live[side] =
            (u8)(fighter->sub_weapon_live_state != WEAPON_LIVE_OFF &&
                 !fighter->is_defeated);
        for (i = 0; i < 2; i++) {
            areas->off_hand_seen[side][i] = (u8)port_TrainingProject(
                &SPAD->second_weapon_points[side][i], 0,
                &areas->off_hand[side][i][0], &areas->off_hand[side][i][1],
                NULL);
        }
        /* the sweeps and the shots as the frame's tests made them */
        for (i = 0; i < areas->sweep_count[side]; i++) {
            s32 seen = TRUE;

            for (k = 0; k < 3; k++) {
                seen &= port_TrainingProject(
                    &areas->tested[side][i][k], 0, &areas->sweep[side][i][k][0],
                    &areas->sweep[side][i][k][1], NULL);
            }
            areas->sweep_seen[side][i] = (u8)seen;
        }
        for (i = 0; i < areas->shot_count[side]; i++) {
            s32 seen = TRUE;

            for (k = 0; k < 2; k++) {
                seen &= port_TrainingProject(&areas->shot_line[side][i][k], 0,
                                             &areas->shot[side][i][k][0],
                                             &areas->shot[side][i][k][1], NULL);
            }
            areas->shot_seen[side][i] = (u8)seen;
        }
        /* what it threw, as object.c's tests made it */
        for (i = 0; i < areas->thrown_count[side]; i++) {
            s32 seen = TRUE;

            for (k = 0; k < 2; k++) {
                seen &= port_TrainingProject(
                    &areas->thrown_line[side][i][k], 0,
                    &areas->thrown[side][i][k][0],
                    &areas->thrown[side][i][k][1], NULL);
            }
            areas->thrown_seen[side][i] = (u8)seen;
        }
        for (i = 0; i < areas->dirt_count[side]; i++) {
            areas->dirt_seen[side][i] = (u8)port_TrainingProject(
                &areas->dirt_at[side][i], areas->dirt_reach[side][i],
                &areas->dirt[side][i][0], &areas->dirt[side][i][1],
                &areas->dirt_radius[side][i]);
        }
        areas->dirt_target_seen[side] =
            (u8)(areas->dirt_count[side] != 0 &&
                 port_TrainingProject(&areas->dirt_target_at[side], 0,
                                      &areas->dirt_target[side][0],
                                      &areas->dirt_target[side][1], NULL));
    }
}

/* ---- a kill ---- */

s32 port_TrainingRestart(void) {
    if (!g_port_training.is_on) {
        return FALSE;
    }
    g_port_training.restarts++;
    /* as practice starts again (fight.c): where the fighters are, the one
     * standing (or the first) nearest his start */
    g_fight_restart = 1;
    g_fight_restart_pair = fight_FindNearestStartPair(
        &g_fighters[g_fight_winner == FIGHT_NOBODY ? 0 : g_fight_winner]
             .world_pos);
    /* the dummy's playback from its start, with the fight's */
    if (g_port_training.playing) {
        g_port_training.play_at = 0;
    }
    g_sys_screen = SCREEN_FIGHT_INIT;
    return TRUE;
}

/* ---- slow motion and the freeze ---- */

s32 port_TrainingHolds(void) {
    PortTraining *training = &g_port_training;

    /* the guard's look runs the fight's frames one after another */
    if (!training->is_on || port_TrainingLooking()) {
        return FALSE;
    }
    if (training->frozen) {
        if (training->step) {
            /* this frame was the step's */
            training->step = 0;
        }
        return TRUE;
    }
    return training->slow > 1;
}

void port_TrainingHoldBegin(void) {
    g_port_training.holding = 1;
    g_port_training.held = 0;
    g_port_training.wants_pause = 0;
}

/* A frame held: TRUE while the hold goes on, frozen until a step or a run
 * on, slow motion for its frames, either until Start. */
s32 port_TrainingHoldGoesOn(void) {
    PortTraining *training = &g_port_training;

    training->held++;
    training->holds++;
    if (training->wants_pause) {
        return FALSE;
    }
    if (training->frozen) {
        return !training->step;
    }
    return training->slow > 1 && training->held < training->slow - 1;
}

s32 port_TrainingHoldEnd(void) {
    s32 pause = g_port_training.wants_pause;

    g_port_training.holding = 0;
    g_port_training.wants_pause = 0;
    return pause;
}
