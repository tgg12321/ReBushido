/* The ground carried on past its edge (gl_edge.h; docs/PORT.md, "The far
 * edge of the ground").
 *
 * The ground's faces that look up are laid on a grid of the world, a node
 * every CELL units over the ground and REACH past it on every side: each
 * node that a face covers keeps the highest such face's height and which
 * face it is. What is not covered and can be reached from the grid's own
 * border without crossing the ground is outside, and a covered node beside
 * one is on the outline. Each node of the outline takes the floor about it
 * -- the middle of the heights the ground has within FLOOR_RADIUS nodes,
 * so that the top of a wall or a cliff's foot beside it does not count --
 * and the face of that floor nearest it, which the skirt there is textured
 * and lit as. Each node outside takes the floor of the nearest node of the
 * outline, running into the one floor of the whole outline (the middle of
 * theirs) -- a higher floor than that kept level beside the ground and then
 * going down to it in a long slope, a lower one rising to it farther out --
 * and smoothed among its neighbours, reaching the one floor at the grid's
 * border, where the flat ring begins and carries that floor to the
 * distance.
 *
 * A cell of the grid with a corner outside is a quad of the skirt; its
 * corners on the outline lie at the outline's floor, under the ground's own
 * faces there (SINK lower), so that the ground covers it where the two
 * overlap and it carries on where the ground stops. Its texture points are
 * its source face's own, carried on across the world as that face lays its
 * texture, and are wrapped into the face's texels as they are read
 * (gl_stage.c). Where the cells beside one take another face, a seam's
 * quad over it mixes that face's texture in by how much of the land about
 * each corner is that face's, so the land's texture changes across two
 * cells and not along a line. */
#include "port_dressing.h"
#include "gl_edge.h"

/* The grid's spacing and how far past the ground it reaches, in the
 * world's units. */
#define CELL 1000.0f
#define REACH 16000.0f
#define NODES_SIDE_MOST 128
#define NODES_MOST (NODES_SIDE_MOST * NODES_SIDE_MOST)
/* how many nodes about a node of the outline its floor is looked for in */
#define FLOOR_RADIUS 4
/* a face of the floor's height within this is as good as the middle */
#define FLOOR_NEAR 50.0f
/* how many times the heights outside are smoothed among their neighbours */
#define SMOOTHING 8
/* from where to where, as a share of the reach, the heights outside run
 * into the outline's one floor */
#define FLAT_FROM 0.25f
#define FLAT_TO 0.8f
/* ... and where a floor of the outline higher than that one goes down to
 * it, from this far out to this far, in the world's units */
#define BANK_FROM 1000.0f
#define BANK_TO 8000.0f
/* past this many steps from the outline the skirt takes the one floor's
 * face, as the flat ring about it does */
#define FAR_SOURCE_STEPS 10
/* the most other faces a cell of the skirt is mixed with at its seams */
#define SEAM_OTHERS 3
/* how far under the floor the skirt lies, so that the ground's own faces
 * cover it where the two overlap */
#define SINK 24.0f
/* A face looks up where the square of its normal's height is at least
 * this share of the square of its length: within sixty degrees of level. */
#define UP_SHARE 0.25f
/* the least area (twice it) a face's corners make on the level, and its
 * texture's map with it */
#define FACE_LEAST 1.0f

static struct {
    s32 nodes_x;
    s32 nodes_z;
    float x0;
    float z0;
    float far_floor;
    s32 far_face;
    u8 covered[NODES_MOST];
    u8 outside[NODES_MOST];
    u8 outline[NODES_MOST];
    float top[NODES_MOST];
    s32 face[NODES_MOST];
    /* on the outline, its floor and the face of it; outside, the skirt's
     * height there */
    float floor[NODES_MOST];
    s32 floor_face[NODES_MOST];
    float smooth[NODES_MOST];
    /* outside: the nearest node of the outline, and how many steps off */
    s32 nearest[NODES_MOST];
    s32 steps[NODES_MOST];
    s32 queue[NODES_MOST];
    float sorting[NODES_MOST];
    /* each cell of the grid (by its first corner): the face its quad of the
     * skirt takes, or -1 where it has none */
    s32 cell_source[NODES_MOST];
    /* whether the grid is of the skirt last built */
    s32 is_built;
} g_edge;

/* ---- the stages ---- */

#define EDGE_STAGES 38

/* What each stage's edge is, looked at stage by stage over the pictures of
 * the fight's camera and the free camera (docs/PORT.md, "The far edge of
 * the ground"). The halls and the stages with no sky keep their dark. */
static const u8 g_edge_kind[EDGE_STAGES] = {
    PORT_GL_EDGE_NONE, /* the main Tatara shrine: a hall */
    PORT_GL_EDGE_NONE, /* the Meikyokan dojo: a hall */
    PORT_GL_EDGE_LAND, /* Shainto HQ */
    PORT_GL_EDGE_LAND, /* the Tatara shrine */
    PORT_GL_EDGE_LAND, /* the bus stop */
    PORT_GL_EDGE_NONE, /* the lost bridge: water (the dressing) */
    PORT_GL_EDGE_LAND, /* the Tatara shrine path */
    PORT_GL_EDGE_LAND, /* the bamboo thicket */
    PORT_GL_EDGE_LAND, /* outside the Meikyokan */
    PORT_GL_EDGE_LAND, /* the future dump site */
    PORT_GL_EDGE_LAND, /* the snake cliff */
    PORT_GL_EDGE_NONE, /* Kimigaura coast: water (the dressing) */
    PORT_GL_EDGE_LAND, /* the orange tree fields */
    PORT_GL_EDGE_NONE, /* the castle rooftop: a backdrop of its own */
    PORT_GL_EDGE_LAND, /* under the lost bridge */
    PORT_GL_EDGE_LAND, /* the terraced fields */
    PORT_GL_EDGE_LAND, /* under the railway */
    PORT_GL_EDGE_LAND, /* the water tower dam */
    PORT_GL_EDGE_LAND, /* the lumberyard */
    PORT_GL_EDGE_NONE, /* the lighthouse: water (the dressing) */
    PORT_GL_EDGE_LAND, /* the kabuki stage */
    PORT_GL_EDGE_NONE, /* the abandoned ship: water (the dressing) */
    PORT_GL_EDGE_NONE, /* the ferry dock: water (the dressing) */
    PORT_GL_EDGE_LAND, /* the Shainto gate */
    PORT_GL_EDGE_NONE, /* the purple cavern: a cave */
    PORT_GL_EDGE_LAND, /* the abandoned station */
    PORT_GL_EDGE_NONE, /* the railway: a bridge, its deck no land */
    PORT_GL_EDGE_LAND, /* the abandoned tunnel */
    PORT_GL_EDGE_NONE, /* the abandoned shipyard: water (the dressing) */
    PORT_GL_EDGE_NONE, /* the building's rooftop: the town is below */
    PORT_GL_EDGE_NONE, /* the building's parking lot: a garage */
    PORT_GL_EDGE_LAND, /* the Shainto cemetery */
    PORT_GL_EDGE_NONE, /* the first team battle court: a hall */
    PORT_GL_EDGE_LAND, /* the second team battle court: a yard */
    PORT_GL_EDGE_NONE, /* chanbara's hall */
    PORT_GL_EDGE_NONE, /* practice 1: a dojo */
    PORT_GL_EDGE_NONE, /* practice 2: a dojo */
    PORT_GL_EDGE_NONE, /* stage 37: a model seen from afar */
};

/* (gl_edge.h) A stage's far edge. */
s32 port_GlEdgeKind(s32 stage) {
    /* the stage's dressing's `[stage]` block's `edge` where it says */
    const PortDressDef *own =
        port_DressingStageSays(stage, PORT_STAGE_SAYS_EDGE);

    if (own != NULL) {
        return own->edge == PORT_STAGE_EDGE_LAND ? PORT_GL_EDGE_LAND
                                                 : PORT_GL_EDGE_NONE;
    }
    return stage >= 0 && stage < EDGE_STAGES ? g_edge_kind[stage]
                                             : PORT_GL_EDGE_NONE;
}

/* ---- arithmetic ---- */

static float port_GlEdgeSmoothstep(float from, float to, float at) {
    float t = (at - from) / (to - from);

    t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    return t * t * (3.0f - 2.0f * t);
}

static float port_GlEdgeAbs(float a) { return a < 0.0f ? -a : a; }

static s32 port_GlEdgeFloorDiv(float a, float b) {
    float q = a / b;
    s32 whole = (s32)q;

    return (float)whole > q ? whole - 1 : whole;
}

/* The middle of `count` heights (they are put in order). */
static float port_GlEdgeMiddle(float *at, s32 count) {
    s32 i;

    for (i = 1; i < count; i++) {
        float one = at[i];
        s32 j = i - 1;

        while (j >= 0 && at[j] > one) {
            at[j + 1] = at[j];
            j--;
        }
        at[j + 1] = one;
    }
    return at[count / 2];
}

/* A face's texture laid on the level: u = a[0] + a[1] x + a[2] z, and v
 * likewise with b. FALSE where its corners make no area on the level. */
static s32 port_GlEdgeMap(const float *place, const float *texture, s32 stride,
                          s32 face, float *a, float *b) {
    const float *p0 = place + (face * 3) * stride;
    const float *p1 = p0 + stride;
    const float *p2 = p1 + stride;
    const float *t0 = texture + (face * 3) * stride;
    const float *t1 = t0 + stride;
    const float *t2 = t1 + stride;
    float x1 = p1[0] - p0[0];
    float z1 = p1[2] - p0[2];
    float x2 = p2[0] - p0[0];
    float z2 = p2[2] - p0[2];
    float d = x1 * z2 - x2 * z1;
    float u1 = t1[0] - t0[0];
    float u2 = t2[0] - t0[0];
    float v1 = t1[1] - t0[1];
    float v2 = t2[1] - t0[1];

    if (port_GlEdgeAbs(d) < FACE_LEAST) {
        return FALSE;
    }
    a[1] = (u1 * z2 - u2 * z1) / d;
    a[2] = (u2 * x1 - u1 * x2) / d;
    a[0] = t0[0] - a[1] * p0[0] - a[2] * p0[2];
    b[1] = (v1 * z2 - v2 * z1) / d;
    b[2] = (v2 * x1 - v1 * x2) / d;
    b[0] = t0[1] - b[1] * p0[0] - b[2] * p0[2];
    return TRUE;
}

/* ---- the grid ---- */

/* Each face that looks up, laid on the nodes it covers. */
static void port_GlEdgeCover(const float *place, s32 stride, s32 faces) {
    s32 f;

    for (f = 0; f < faces; f++) {
        const float *a = place + (f * 3) * stride;
        const float *b = a + stride;
        const float *c = b + stride;
        float ex = b[0] - a[0];
        float ey = b[1] - a[1];
        float ez = b[2] - a[2];
        float gx = c[0] - a[0];
        float gy = c[1] - a[1];
        float gz = c[2] - a[2];
        float nx = ey * gz - ez * gy;
        float ny = ez * gx - ex * gz;
        float nz = ex * gy - ey * gx;
        float d = ex * gz - gx * ez;
        float least_x = a[0];
        float most_x = a[0];
        float least_z = a[2];
        float most_z = a[2];
        s32 i0;
        s32 i1;
        s32 j0;
        s32 j1;
        s32 i;
        s32 j;

        if (ny * ny < UP_SHARE * (nx * nx + ny * ny + nz * nz) ||
            port_GlEdgeAbs(d) < FACE_LEAST) {
            continue;
        }
        least_x = b[0] < least_x ? b[0] : least_x;
        least_x = c[0] < least_x ? c[0] : least_x;
        most_x = b[0] > most_x ? b[0] : most_x;
        most_x = c[0] > most_x ? c[0] : most_x;
        least_z = b[2] < least_z ? b[2] : least_z;
        least_z = c[2] < least_z ? c[2] : least_z;
        most_z = b[2] > most_z ? b[2] : most_z;
        most_z = c[2] > most_z ? c[2] : most_z;
        i0 = port_GlEdgeFloorDiv(least_x - g_edge.x0, CELL);
        i1 = port_GlEdgeFloorDiv(most_x - g_edge.x0, CELL) + 1;
        j0 = port_GlEdgeFloorDiv(least_z - g_edge.z0, CELL);
        j1 = port_GlEdgeFloorDiv(most_z - g_edge.z0, CELL) + 1;
        i0 = i0 < 0 ? 0 : i0;
        j0 = j0 < 0 ? 0 : j0;
        i1 = i1 >= g_edge.nodes_x ? g_edge.nodes_x - 1 : i1;
        j1 = j1 >= g_edge.nodes_z ? g_edge.nodes_z - 1 : j1;
        for (j = j0; j <= j1; j++) {
            for (i = i0; i <= i1; i++) {
                float px = g_edge.x0 + (float)i * CELL - a[0];
                float pz = g_edge.z0 + (float)j * CELL - a[2];
                /* the node as a + s (b - a) + t (c - a) on the level */
                float s = (px * gz - gx * pz) / d;
                float t = (ex * pz - px * ez) / d;
                s32 at = j * g_edge.nodes_x + i;
                float y;

                if (s < -1e-4f || t < -1e-4f || s + t > 1.0f + 1e-4f) {
                    continue;
                }
                y = a[1] + s * ey + t * gy;
                /* the world's y runs down: the highest is the least */
                if (!g_edge.covered[at] || y < g_edge.top[at]) {
                    g_edge.covered[at] = TRUE;
                    g_edge.top[at] = y;
                    g_edge.face[at] = f;
                }
            }
        }
    }
}

/* Every node not covered that the grid's border reaches without crossing
 * the ground. */
static void port_GlEdgeOutside(void) {
    s32 w = g_edge.nodes_x;
    s32 h = g_edge.nodes_z;
    s32 head = 0;
    s32 tail = 0;
    s32 i;

    for (i = 0; i < w * h; i++) {
        s32 x = i % w;
        s32 z = i / w;

        if ((x == 0 || z == 0 || x == w - 1 || z == h - 1) &&
            !g_edge.covered[i]) {
            g_edge.outside[i] = TRUE;
            g_edge.queue[tail++] = i;
        }
    }
    while (head < tail) {
        s32 at = g_edge.queue[head++];
        s32 x = at % w;
        s32 z = at / w;
        s32 k;

        for (k = 0; k < 4; k++) {
            s32 nx = x + (k == 0) - (k == 1);
            s32 nz = z + (k == 2) - (k == 3);
            s32 next = nz * w + nx;

            if (nx < 0 || nz < 0 || nx >= w || nz >= h ||
                g_edge.covered[next] || g_edge.outside[next]) {
                continue;
            }
            g_edge.outside[next] = TRUE;
            g_edge.queue[tail++] = next;
        }
    }
}

/* The nodes of the outline, each with its floor; returns how many. */
static s32 port_GlEdgeOutline(
    const float *place, const float *texture, s32 stride) {
    s32 w = g_edge.nodes_x;
    s32 h = g_edge.nodes_z;
    s32 count = 0;
    s32 i;

    for (i = 0; i < w * h; i++) {
        s32 x = i % w;
        s32 z = i / w;
        s32 dx;
        s32 dz;
        s32 found = 0;
        s32 best = -1;
        float best_off = 0.0f;
        s32 best_far = 0;
        float middle;
        float a[3];
        float b[3];

        if (!g_edge.covered[i]) {
            continue;
        }
        for (dz = -1; dz <= 1 && !g_edge.outline[i]; dz++) {
            for (dx = -1; dx <= 1; dx++) {
                s32 nx = x + dx;
                s32 nz = z + dz;

                if (nx >= 0 && nz >= 0 && nx < w && nz < h &&
                    g_edge.outside[nz * w + nx]) {
                    g_edge.outline[i] = TRUE;
                    break;
                }
            }
        }
        if (!g_edge.outline[i]) {
            continue;
        }
        count++;
        for (dz = -FLOOR_RADIUS; dz <= FLOOR_RADIUS; dz++) {
            for (dx = -FLOOR_RADIUS; dx <= FLOOR_RADIUS; dx++) {
                s32 nx = x + dx;
                s32 nz = z + dz;

                if (nx >= 0 && nz >= 0 && nx < w && nz < h &&
                    g_edge.covered[nz * w + nx]) {
                    g_edge.sorting[found++] = g_edge.top[nz * w + nx];
                }
            }
        }
        middle = port_GlEdgeMiddle(g_edge.sorting, found);
        /* the face of that floor nearest the node, whose texture is laid
         * on the level */
        for (dz = -FLOOR_RADIUS; dz <= FLOOR_RADIUS; dz++) {
            for (dx = -FLOOR_RADIUS; dx <= FLOOR_RADIUS; dx++) {
                s32 nx = x + dx;
                s32 nz = z + dz;
                s32 at = nz * w + nx;
                float off;
                s32 far;

                if (nx < 0 || nz < 0 || nx >= w || nz >= h ||
                    !g_edge.covered[at] ||
                    !port_GlEdgeMap(
                        place, texture, stride, g_edge.face[at], a, b)) {
                    continue;
                }
                off = port_GlEdgeAbs(g_edge.top[at] - middle);
                off = off < FLOOR_NEAR ? 0.0f : off;
                far = dx * dx + dz * dz;
                if (best < 0 || off < best_off ||
                    (off == best_off && far < best_far)) {
                    best = g_edge.face[at];
                    best_off = off;
                    best_far = far;
                }
            }
        }
        g_edge.floor[i] = middle;
        g_edge.floor_face[i] = best;
    }
    return count;
}

/* The outline's one floor, the middle of its nodes' floors, and its face:
 * the face of the node whose floor is nearest it. */
static void port_GlEdgeFarFloor(void) {
    s32 count = 0;
    s32 i;
    float best_off = 0.0f;

    for (i = 0; i < g_edge.nodes_x * g_edge.nodes_z; i++) {
        if (g_edge.outline[i] && g_edge.floor_face[i] >= 0) {
            g_edge.sorting[count++] = g_edge.floor[i];
        }
    }
    g_edge.far_face = -1;
    if (count == 0) {
        return;
    }
    g_edge.far_floor = port_GlEdgeMiddle(g_edge.sorting, count);
    for (i = 0; i < g_edge.nodes_x * g_edge.nodes_z; i++) {
        float off;

        if (!g_edge.outline[i] || g_edge.floor_face[i] < 0) {
            continue;
        }
        off = port_GlEdgeAbs(g_edge.floor[i] - g_edge.far_floor);
        if (g_edge.far_face < 0 || off < best_off) {
            g_edge.far_face = g_edge.floor_face[i];
            best_off = off;
        }
    }
}

/* Each node outside: its nearest node of the outline, how far, and the
 * skirt's height there. */
static void port_GlEdgeHeights(void) {
    s32 w = g_edge.nodes_x;
    s32 h = g_edge.nodes_z;
    s32 head = 0;
    s32 tail = 0;
    s32 pass;
    s32 i;

    for (i = 0; i < w * h; i++) {
        g_edge.nearest[i] = -1;
        if (g_edge.outline[i] && g_edge.floor_face[i] >= 0) {
            g_edge.nearest[i] = i;
            g_edge.steps[i] = 0;
            g_edge.queue[tail++] = i;
        }
    }
    while (head < tail) {
        s32 at = g_edge.queue[head++];
        s32 x = at % w;
        s32 z = at / w;
        s32 dx;
        s32 dz;

        for (dz = -1; dz <= 1; dz++) {
            for (dx = -1; dx <= 1; dx++) {
                s32 nx = x + dx;
                s32 nz = z + dz;
                s32 next = nz * w + nx;

                if (nx < 0 || nz < 0 || nx >= w || nz >= h ||
                    !g_edge.outside[next] || g_edge.nearest[next] >= 0) {
                    continue;
                }
                g_edge.nearest[next] = g_edge.nearest[at];
                g_edge.steps[next] = g_edge.steps[at] + 1;
                g_edge.floor[next] = g_edge.floor[g_edge.nearest[at]];
                g_edge.queue[tail++] = next;
            }
        }
    }
    /* outside that no outline reached (a grid with no floor face): the
     * one floor */
    for (i = 0; i < w * h; i++) {
        if (g_edge.outside[i] && g_edge.nearest[i] < 0) {
            g_edge.floor[i] = g_edge.far_floor;
            g_edge.steps[i] = NODES_SIDE_MOST;
        }
    }
    /* Each runs from its outline's floor into the one floor (the world's y
     * runs down). A floor of the outline higher than the one floor -- a
     * terrace, a roof, the top of a bank -- is carried on level a little
     * way and then goes down to it in a long slope: dropped at once, the
     * floor stood over the land as a bank and its corners as teeth; carried
     * out whole, it would stand across the view of a camera off the stage.
     * A lower one, a shore, rises gently to it farther out. */
    for (i = 0; i < w * h; i++) {
        float off;
        float mix;

        if (!g_edge.outside[i]) {
            continue;
        }
        off = (float)g_edge.steps[i] * CELL;
        mix = g_edge.floor[i] < g_edge.far_floor
                  ? port_GlEdgeSmoothstep(BANK_FROM, BANK_TO, off)
                  : port_GlEdgeSmoothstep(
                        FLAT_FROM * REACH, FLAT_TO * REACH, off);
        g_edge.floor[i] += (g_edge.far_floor - g_edge.floor[i]) * mix;
    }
    /* smoothed among the neighbours, the outline's own held */
    for (pass = 0; pass < SMOOTHING; pass++) {
        for (i = 0; i < w * h; i++) {
            s32 x = i % w;
            s32 z = i / w;
            float sum = 0.0f;
            s32 many = 0;
            s32 dx;
            s32 dz;

            if (!g_edge.outside[i]) {
                g_edge.smooth[i] = g_edge.floor[i];
                continue;
            }
            for (dz = -1; dz <= 1; dz++) {
                for (dx = -1; dx <= 1; dx++) {
                    s32 nx = x + dx;
                    s32 nz = z + dz;
                    s32 at = nz * w + nx;

                    if (nx < 0 || nz < 0 || nx >= w || nz >= h ||
                        !(g_edge.outside[at] || g_edge.outline[at])) {
                        continue;
                    }
                    sum += g_edge.floor[at];
                    many++;
                }
            }
            g_edge.smooth[i] = sum / (float)many;
        }
        for (i = 0; i < w * h; i++) {
            if (g_edge.outside[i]) {
                g_edge.floor[i] = g_edge.smooth[i];
            }
        }
    }
    /* ... and the one floor reached where the flat ring begins */
    for (i = 0; i < w * h; i++) {
        if (g_edge.outside[i] &&
            (float)g_edge.steps[i] * CELL >= FLAT_TO * REACH) {
            g_edge.floor[i] = g_edge.far_floor;
        }
    }
}

/* ---- the quads ---- */

static void port_GlEdgeCorner(const float *a, const float *b, float x, float y,
                              float z, PortGlEdgeCorner *out) {
    out->x = x;
    out->y = y + SINK;
    out->z = z;
    out->u = a[0] + a[1] * x + a[2] * z;
    out->v = b[0] + b[1] * x + b[2] * z;
    out->weight = 1.0f;
}

/* A level quad from (x0, z0) to (x1, z1) at the heights of its corners, in
 * the order (x0, z0), (x1, z0), (x1, z1), (x0, z1). */
static void port_GlEdgeQuad(
    const float *place, const float *texture, s32 stride, s32 source,
    const float *x, const float *z, const float *y, PortGlEdgeQuad *out) {
    float a[3];
    float b[3];

    if (!port_GlEdgeMap(place, texture, stride, source, a, b)) {
        a[0] = a[1] = a[2] = b[0] = b[1] = b[2] = 0.0f;
    }
    out->source = source;
    out->is_seam = FALSE;
    port_GlEdgeCorner(a, b, x[0], y[0], z[0], &out->corner[0]);
    port_GlEdgeCorner(a, b, x[1], y[1], z[0], &out->corner[1]);
    port_GlEdgeCorner(a, b, x[1], y[2], z[1], &out->corner[2]);
    port_GlEdgeCorner(a, b, x[0], y[3], z[1], &out->corner[3]);
}

/* The height of the skirt at a node: outside, its own; on the outline, the
 * floor; elsewhere (no corner of a quad) the ground's. */
static float port_GlEdgeHeightAt(s32 at) {
    if (g_edge.outside[at] || g_edge.outline[at]) {
        return g_edge.floor[at];
    }
    return g_edge.covered[at] ? g_edge.top[at] : g_edge.far_floor;
}

/* Each cell of the grid with a corner outside: the face of the outline
 * nearest its nearest corner outside, and far out the one floor's face, so
 * that the land meets the flat ring in the ring's own texture. */
static void port_GlEdgeSources(void) {
    s32 w = g_edge.nodes_x;
    s32 h = g_edge.nodes_z;
    s32 i;
    s32 j;

    for (j = 0; j < h; j++) {
        for (i = 0; i < w; i++) {
            s32 source = -1;
            s32 least = 0;
            s32 k;

            g_edge.cell_source[j * w + i] = -1;
            if (i + 1 >= w || j + 1 >= h) {
                continue;
            }
            for (k = 0; k < 4; k++) {
                s32 at = (j + (k >= 2)) * w + i + (k == 1 || k == 2);
                s32 near = g_edge.nearest[at];

                if (!g_edge.outside[at]) {
                    continue;
                }
                if (source < 0 || g_edge.steps[at] < least) {
                    source =
                        near >= 0 ? g_edge.floor_face[near] : g_edge.far_face;
                    least = g_edge.steps[at];
                }
            }
            if (source >= 0 && least > FAR_SOURCE_STEPS) {
                source = g_edge.far_face;
            }
            g_edge.cell_source[j * w + i] = source;
        }
    }
}

/* A cell's corners, x0 x1, z0 z1, and the heights at its four corners in
 * the order a quad takes them. */
static void port_GlEdgeCell(s32 i, s32 j, float *x, float *z, float *y) {
    s32 w = g_edge.nodes_x;
    s32 k;

    x[0] = g_edge.x0 + (float)i * CELL;
    x[1] = x[0] + CELL;
    z[0] = g_edge.z0 + (float)j * CELL;
    z[1] = z[0] + CELL;
    for (k = 0; k < 4; k++) {
        y[k] = port_GlEdgeHeightAt((j + (k >= 2)) * w + i + (k == 1 || k == 2));
    }
}

/* The face of the land in the cell (i, j): -1 where there is none, the
 * flat ring's past the grid. */
static s32 port_GlEdgeCellSource(s32 i, s32 j) {
    if (i < 0 || j < 0 || i + 1 >= g_edge.nodes_x || j + 1 >= g_edge.nodes_z) {
        return g_edge.far_face;
    }
    return g_edge.cell_source[j * g_edge.nodes_x + i];
}

/* How much of the land about the node (i, j) -- the four cells it is a
 * corner of, those that have any -- is of the face `source`. */
static float port_GlEdgeShare(s32 i, s32 j, s32 source) {
    s32 of = 0;
    s32 all = 0;
    s32 k;

    for (k = 0; k < 4; k++) {
        s32 at = port_GlEdgeCellSource(i - 1 + (k & 1), j - 1 + (k >> 1));

        if (at >= 0) {
            all++;
            of += at == source;
        }
    }
    return all > 0 ? (float)of / (float)all : 0.0f;
}

/* The other faces of the land beside the cell (i, j), the cell's own being
 * one of the land's, in the order of their numbers (so that where three
 * meet each cell mixes them in the same order); returns how many. */
static s32 port_GlEdgeOthers(s32 i, s32 j, s32 *others) {
    s32 own = port_GlEdgeCellSource(i, j);
    s32 count = 0;
    s32 dx;
    s32 dz;

    if (own < 0 || i + 1 >= g_edge.nodes_x || j + 1 >= g_edge.nodes_z) {
        return 0;
    }
    for (dz = -1; dz <= 1; dz++) {
        for (dx = -1; dx <= 1; dx++) {
            s32 at = port_GlEdgeCellSource(i + dx, j + dz);
            s32 k;

            if (at < 0 || at == own) {
                continue;
            }
            for (k = 0; k < count && others[k] != at; k++) {
            }
            if (k < count || count >= SEAM_OTHERS) {
                continue;
            }
            /* put in its place among those found */
            for (k = count; k > 0 && others[k - 1] > at; k--) {
                others[k] = others[k - 1];
            }
            others[k] = at;
            count++;
        }
    }
    return count;
}

s32 port_GlEdgeBuild(const float *place, const float *texture, s32 stride,
                     s32 count, PortGlEdgeQuad *out, s32 most) {
    s32 faces = count / 3;
    float least_x = 0.0f;
    float most_x = 0.0f;
    float least_z = 0.0f;
    float most_z = 0.0f;
    s32 made = 0;
    s32 w;
    s32 h;
    s32 i;
    s32 j;
    float x[2];
    float z[2];
    float y[4];
    float far_x[2];
    float far_z[2];
    float middle_x;
    float middle_z;

    g_edge.far_floor = 0.0f;
    g_edge.is_built = FALSE;
    if (faces <= 0 || most <= 0) {
        return 0;
    }
    for (i = 0; i < faces * 3; i++) {
        const float *p = place + i * stride;

        if (i == 0 || p[0] < least_x) {
            least_x = p[0];
        }
        if (i == 0 || p[0] > most_x) {
            most_x = p[0];
        }
        if (i == 0 || p[2] < least_z) {
            least_z = p[2];
        }
        if (i == 0 || p[2] > most_z) {
            most_z = p[2];
        }
    }
    g_edge.x0 = (float)port_GlEdgeFloorDiv(least_x - REACH, CELL) * CELL;
    g_edge.z0 = (float)port_GlEdgeFloorDiv(least_z - REACH, CELL) * CELL;
    w = port_GlEdgeFloorDiv(most_x + REACH - g_edge.x0, CELL) + 2;
    h = port_GlEdgeFloorDiv(most_z + REACH - g_edge.z0, CELL) + 2;
    g_edge.nodes_x = w > NODES_SIDE_MOST ? NODES_SIDE_MOST : w;
    g_edge.nodes_z = h > NODES_SIDE_MOST ? NODES_SIDE_MOST : h;
    w = g_edge.nodes_x;
    h = g_edge.nodes_z;
    for (i = 0; i < w * h; i++) {
        g_edge.covered[i] = FALSE;
        g_edge.outside[i] = FALSE;
        g_edge.outline[i] = FALSE;
        g_edge.floor_face[i] = -1;
        g_edge.face[i] = -1;
        g_edge.top[i] = 0.0f;
        g_edge.floor[i] = 0.0f;
    }
    port_GlEdgeCover(place, stride, faces);
    port_GlEdgeOutside();
    if (port_GlEdgeOutline(place, texture, stride) == 0) {
        return 0;
    }
    port_GlEdgeFarFloor();
    if (g_edge.far_face < 0) {
        return 0;
    }
    port_GlEdgeHeights();
    port_GlEdgeSources();
    g_edge.is_built = TRUE;
    /* the grid's cells with a corner outside */
    for (j = 0; j + 1 < h; j++) {
        for (i = 0; i + 1 < w; i++) {
            s32 source = g_edge.cell_source[j * w + i];

            if (source < 0) {
                continue;
            }
            if (made >= most) {
                return made;
            }
            port_GlEdgeCell(i, j, x, z, y);
            port_GlEdgeQuad(
                place, texture, stride, source, x, z, y, &out[made++]);
        }
    }
    /* the flat ring about the grid, out to the distance: a quad of the
     * ring for each cell along the grid's border, so that no corner of the
     * grid's lies along a ring's edge, and one at each corner */
    middle_x = g_edge.x0 + (float)(w - 1) * CELL * 0.5f;
    middle_z = g_edge.z0 + (float)(h - 1) * CELL * 0.5f;
    far_x[0] = middle_x - (float)PORT_GL_EDGE_FAR;
    far_x[1] = middle_x + (float)PORT_GL_EDGE_FAR;
    far_z[0] = middle_z - (float)PORT_GL_EDGE_FAR;
    far_z[1] = middle_z + (float)PORT_GL_EDGE_FAR;
    y[0] = y[1] = y[2] = y[3] = g_edge.far_floor;
    for (i = 0; i + 1 < w && made + 2 <= most; i++) {
        x[0] = g_edge.x0 + (float)i * CELL;
        x[1] = x[0] + CELL;
        z[0] = far_z[0];
        z[1] = g_edge.z0;
        port_GlEdgeQuad(
            place, texture, stride, g_edge.far_face, x, z, y, &out[made++]);
        z[0] = g_edge.z0 + (float)(h - 1) * CELL;
        z[1] = far_z[1];
        port_GlEdgeQuad(
            place, texture, stride, g_edge.far_face, x, z, y, &out[made++]);
    }
    for (j = 0; j + 1 < h && made + 2 <= most; j++) {
        z[0] = g_edge.z0 + (float)j * CELL;
        z[1] = z[0] + CELL;
        x[0] = far_x[0];
        x[1] = g_edge.x0;
        port_GlEdgeQuad(
            place, texture, stride, g_edge.far_face, x, z, y, &out[made++]);
        x[0] = g_edge.x0 + (float)(w - 1) * CELL;
        x[1] = far_x[1];
        port_GlEdgeQuad(
            place, texture, stride, g_edge.far_face, x, z, y, &out[made++]);
    }
    for (i = 0; i < 4 && made < most; i++) {
        x[0] = (i & 1) ? g_edge.x0 + (float)(w - 1) * CELL : far_x[0];
        x[1] = (i & 1) ? far_x[1] : g_edge.x0;
        z[0] = (i & 2) ? g_edge.z0 + (float)(h - 1) * CELL : far_z[0];
        z[1] = (i & 2) ? far_z[1] : g_edge.z0;
        port_GlEdgeQuad(
            place, texture, stride, g_edge.far_face, x, z, y, &out[made++]);
    }
    /* the seams: over each cell beside another face's, that face's
     * texture mixed in by how much of the land about each corner is its */
    for (j = 0; j + 1 < h; j++) {
        for (i = 0; i + 1 < w; i++) {
            s32 others[SEAM_OTHERS];
            s32 other_count = port_GlEdgeOthers(i, j, others);
            s32 o;

            for (o = 0; o < other_count; o++) {
                PortGlEdgeQuad *quad;
                s32 k;

                if (made >= most) {
                    return made;
                }
                quad = &out[made++];
                port_GlEdgeCell(i, j, x, z, y);
                port_GlEdgeQuad(
                    place, texture, stride, others[o], x, z, y, quad);
                quad->is_seam = TRUE;
                for (k = 0; k < 4; k++) {
                    quad->corner[k].weight = port_GlEdgeShare(
                        i + (k == 1 || k == 2), j + (k >= 2), others[o]);
                }
            }
        }
    }
    return made;
}

float port_GlEdgeFloor(void) { return g_edge.far_floor; }

void port_GlEdgeForget(void) { g_edge.is_built = FALSE; }

s32 port_GlEdgeGroundAt(float x, float z, PortGlEdgeGround *out) {
    s32 w = g_edge.nodes_x;
    s32 i;
    s32 j;
    s32 k;
    s32 near = -1;
    s32 at;
    float best = 0.0f;
    float s;
    float t;
    float cx[2];
    float cz[2];
    float y[4];

    if (!g_edge.is_built) {
        return FALSE;
    }
    i = port_GlEdgeFloorDiv(x - g_edge.x0, CELL);
    j = port_GlEdgeFloorDiv(z - g_edge.z0, CELL);
    if (i < 0 || j < 0 || i + 1 >= w || j + 1 >= g_edge.nodes_z ||
        g_edge.cell_source[j * w + i] < 0) {
        return FALSE;
    }
    port_GlEdgeCell(i, j, cx, cz, y);
    s = (x - cx[0]) / CELL;
    t = (z - cz[0]) / CELL;
    /* as the quad's two triangles lie, split from its first corner to its
     * third */
    out->y = SINK + (s >= t ? y[0] + s * (y[1] - y[0]) + t * (y[2] - y[1])
                            : y[0] + t * (y[3] - y[0]) + s * (y[2] - y[3]));
    /* the nearest of its corners outside, and the outline's node nearest
     * that */
    for (k = 0; k < 4; k++) {
        float dx = (k == 1 || k == 2) ? 1.0f - s : s;
        float dz = k >= 2 ? 1.0f - t : t;
        float d = dx * dx + dz * dz;

        at = (j + (k >= 2)) * w + i + (k == 1 || k == 2);
        if (g_edge.outside[at] && g_edge.nearest[at] >= 0 &&
            (near < 0 || d < best)) {
            near = g_edge.nearest[at];
            best = d;
        }
    }
    if (near < 0) {
        return FALSE;
    }
    out->outline_x = g_edge.x0 + (float)(near % w) * CELL;
    out->outline_z = g_edge.z0 + (float)(near / w) * CELL;
    out->outline_y = g_edge.floor[near];
    out->off_squared = (x - out->outline_x) * (x - out->outline_x) +
                       (z - out->outline_z) * (z - out->outline_z);
    return TRUE;
}
