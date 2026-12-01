/* The native port's window: the sound between the game, which makes a
 * vertical blank's samples at a time, and the sound card, which asks for
 * them when it wants them (window.h; docs/PORT.md, "The window"). No SDL
 * in it: tests/port/window.c runs it on made-up samples.
 *
 * When the sound card asks for more than is waiting, it is not given a
 * hole: the last pair played fades to silence over PORT_RING_FADE
 * samples, silence follows, and play begins again, fading in, only when
 * the usual number of samples is waiting. So a stall is heard as a
 * short silence with soft edges, not as a crackle.
 *
 * The window's ring is also stretched and quick to come back (window.h):
 * with the queue low, it is played a little slower, a few parts in a
 * hundred, so that a game a few milliseconds behind is not heard at
 * all; and having run out it begins again with a quarter of the queue's
 * length waiting, not the whole of it, so that a stall's silence is as
 * short as the stall. */
#include "common.h"
#include "window.h"

void port_InitRing(PortRing *ring, s16 *samples, u32 capacity, u32 target) {
    ring->samples = samples;
    ring->capacity = capacity;
    ring->start = 0;
    ring->count = 0;
    ring->target = target < capacity ? target : capacity;
    ring->is_waiting = 1;
    ring->fade = 0;
    ring->last[0] = 0;
    ring->last[1] = 0;
    ring->underruns = 0;
    ring->dropped = 0;
    ring->phase = 0;
    ring->is_stretched = 0;
    ring->resume = 0;
    ring->silent = 0;
    ring->stretched = 0;
}

/* The queue's length after a blank: a step longer after it ran out, a
 * step shorter after `calm` blanks with none, within its least and
 * most. */
u32 port_QueueLengthAfter(
    PortQueueLength *queue, u32 target, u32 blank, s32 ran_out, s32 may_grow) {
    if (ran_out) {
        queue->calm_from = blank;
        if (may_grow && target < queue->most) {
            target = target + queue->step < queue->most ? target + queue->step
                                                        : queue->most;
        }
        return target;
    }
    if (target > queue->least && blank - queue->calm_from >= queue->calm) {
        queue->calm_from = blank;
        target = target - queue->step > queue->least ? target - queue->step
                                                     : queue->least;
    }
    return target;
}

/* The newest are kept (window.h). */
void port_WriteRing(PortRing *ring, const s16 *samples, u32 frames) {
    u32 i;

    if (ring->capacity == 0) {
        return;
    }
    if (frames > ring->capacity) {
        /* more than the ring holds: only its last part can stay */
        ring->dropped += frames - ring->capacity;
        samples += (frames - ring->capacity) * 2;
        frames = ring->capacity;
    }
    if (frames > ring->capacity - ring->count) {
        u32 over = frames - (ring->capacity - ring->count);

        ring->start = (ring->start + over) % ring->capacity;
        ring->count -= over;
        ring->dropped += over;
    }
    for (i = 0; i < frames; i++) {
        u32 at = (ring->start + ring->count + i) % ring->capacity;

        ring->samples[at * 2] = samples[i * 2];
        ring->samples[at * 2 + 1] = samples[i * 2 + 1];
    }
    ring->count += frames;
}

/* The newest pairs waiting taken back (window.h). */
u32 port_TakeBackRing(PortRing *ring, u32 frames) {
    if (frames > ring->count) {
        frames = ring->count;
    }
    ring->count -= frames;
    return frames;
}

/* How far the pairs waiting are read for each pair played, in parts of
 * PORT_RING_STEP_ONE: a whole pair, or less where `is_stretched` and
 * fewer than half the queue's length are waiting -- the less the fewer,
 * down to PORT_RING_STRETCH_MOST parts less with none (window.h). */
static u32 port_RingStep(const PortRing *ring) {
    u32 half = ring->target / 2;

    if (!ring->is_stretched || half == 0 || ring->count >= half) {
        return PORT_RING_STEP_ONE;
    }
    return PORT_RING_STEP_ONE -
           PORT_RING_STRETCH_MOST * (half - ring->count) / half;
}

/* The pair at the reading place: between the first waiting and the one
 * after it where the reading is part of the way there. */
static void port_RingPair(const PortRing *ring, s16 *pair) {
    u32 at = ring->start;
    s32 side;

    for (side = 0; side < 2; side++) {
        s32 here = ring->samples[at * 2 + side];

        if (ring->phase != 0 && ring->count >= 2) {
            s32 next = ring->samples[((at + 1) % ring->capacity) * 2 + side];

            /* in halves of the step, so that the product stays within 31
             * bits (no 64-bit division in the 32-bit port's tests) */
            here += (next - here) * (s32)(ring->phase >> 1) /
                    (s32)(PORT_RING_STEP_ONE >> 1);
        }
        pair[side] = (s16)here;
    }
}

/* Every pair asked for, whatever is waiting (window.h). */
void port_ReadRing(PortRing *ring, s16 *out, u32 frames) {
    u32 i;

    for (i = 0; i < frames; i++) {
        /* after running out, play begins again with `resume` waiting
         * where that is set, the first time with `target` */
        u32 begin = ring->underruns != 0 && ring->resume != 0 &&
                            ring->resume < ring->target
                        ? ring->resume
                        : ring->target;

        if (ring->is_waiting && ring->count != 0 && ring->count >= begin) {
            ring->is_waiting = 0;
        } else if (!ring->is_waiting && ring->count == 0) {
            ring->is_waiting = 1;
            ring->underruns++;
            ring->phase = 0;
        }
        if (ring->is_waiting) {
            /* the way down from the last pair played, then silence */
            if (ring->fade > 0) {
                ring->fade--;
            }
            if (ring->underruns != 0) {
                ring->silent++;
            }
        } else {
            u32 step = port_RingStep(ring);

            port_RingPair(ring, ring->last);
            if (step != PORT_RING_STEP_ONE) {
                ring->stretched++;
            }
            ring->phase += step;
            while (ring->phase >= PORT_RING_STEP_ONE && ring->count != 0) {
                ring->phase -= PORT_RING_STEP_ONE;
                ring->start = (ring->start + 1) % ring->capacity;
                ring->count--;
            }
            if (ring->count == 0) {
                ring->phase = 0;
            }
            if (ring->fade < PORT_RING_FADE) {
                ring->fade++;
            }
        }
        out[i * 2] = (s16)(ring->last[0] * ring->fade / PORT_RING_FADE);
        out[i * 2 + 1] = (s16)(ring->last[1] * ring->fade / PORT_RING_FADE);
    }
}
