/* The ground carried on past its edge (src/port/gl/gl_edge.c; docs/PORT.md,
 * "The far edge of the ground"): a made-up stage -- a floor, a wall
 * dropping from one side of it and a block standing on it -- and the skirt
 * built about it: all round it and out to the distance, never over the
 * floor, at the floor's height and not the block's, its texture the
 * floor's own carried on. */
#include "common.h"
#include "src/port/gl/gl_edge.c"
#include "runtime/runtime.h"

/* No dressing here: every stage's edge is gl_edge.c's own (port_dressing.h,
 * `[stage]`). */
const PortDressDef *port_DressingStageSays(s32 stage, s32 what) {
    (void)stage;
    (void)what;
    return NULL;
}

/* a vertex as the mesh keeps it, as far as the skirt reads it */
typedef struct {
    float x, y, z, u, v;
} Vertex;

#define FLOOR_HALF 5000.0f
#define TEXELS 64.0f /* the floor's texture across its whole width */
#define BLOCK_TOP (-3000.0f)
#define SINK_AT 24.0f

static Vertex g_ground[64];
static s32 g_count;
static PortGlEdgeQuad g_quads[PORT_GL_EDGE_QUADS_MOST];

static float test_U(float x) {
    return (x + FLOOR_HALF) * (TEXELS / (2.0f * FLOOR_HALF)) + 0.5f;
}

static void test_Put(float x, float y, float z) {
    Vertex *v = &g_ground[g_count++];

    v->x = x;
    v->y = y;
    v->z = z;
    v->u = test_U(x);
    v->v = test_U(z);
}

/* a level square, two triangles */
static void test_Square(float x0, float z0, float x1, float z1, float y) {
    test_Put(x0, y, z0);
    test_Put(x1, y, z0);
    test_Put(x1, y, z1);
    test_Put(x0, y, z0);
    test_Put(x1, y, z1);
    test_Put(x0, y, z1);
}

static s32 test_Inside(const PortGlEdgeQuad *q, float x, float z) {
    float lx =
        q->corner[0].x < q->corner[2].x ? q->corner[0].x : q->corner[2].x;
    float hx =
        q->corner[0].x < q->corner[2].x ? q->corner[2].x : q->corner[0].x;
    float lz =
        q->corner[0].z < q->corner[2].z ? q->corner[0].z : q->corner[2].z;
    float hz =
        q->corner[0].z < q->corner[2].z ? q->corner[2].z : q->corner[0].z;

    return x >= lx && x <= hx && z >= lz && z <= hz;
}

static s32 test_Covered(s32 count, float x, float z) {
    s32 i;

    for (i = 0; i < count; i++) {
        if (test_Inside(&g_quads[i], x, z)) {
            return TRUE;
        }
    }
    return FALSE;
}

/* A floor of two faces, a terrace higher than the rest along its +x side
 * with a texture of its own: the land beside the terrace at the terrace's
 * height, going down to the one floor with no step, and where the land's
 * texture changes, seams that mix the two. */
#define TERRACE_TOP (-1000.0f)
#define TERRACE_FROM 3000.0f

static void test_Banks(void) {
    s32 count;
    s32 i;
    s32 k;
    s32 seams = 0;
    s32 bad_weights = 0;
    s32 steps = 0;
    s32 beside = 0;
    s32 far_off = 0;

    g_count = 0;
    test_Square(-FLOOR_HALF, -FLOOR_HALF, TERRACE_FROM, FLOOR_HALF, 0.0f);
    test_Square(TERRACE_FROM, -FLOOR_HALF, FLOOR_HALF, FLOOR_HALF, TERRACE_TOP);
    /* the terrace's texture laid another way */
    for (i = 6; i < 12; i++) {
        g_ground[i].u += 17.0f;
    }
    count = port_GlEdgeBuild(&g_ground[0].x, &g_ground[0].u, 5, g_count,
                             g_quads, PORT_GL_EDGE_QUADS_MOST);
    CHECK(count > 0);
    CHECK(port_GlEdgeFloor() == 0.0f);
    for (i = 0; i < count; i++) {
        const PortGlEdgeQuad *q = &g_quads[i];
        float most = 0.0f;

        if (q->is_seam) {
            seams++;
            for (k = 0; k < 4; k++) {
                if (q->corner[k].weight < 0.0f || q->corner[k].weight > 1.0f) {
                    bad_weights++;
                }
                most = q->corner[k].weight > most ? q->corner[k].weight : most;
            }
            if (most <= 0.0f) {
                bad_weights++;
            }
            continue;
        }
        for (k = 0; k < 4; k++) {
            if (q->corner[k].weight != 1.0f) {
                bad_weights++;
            }
        }
        /* out from the terrace's side, within the grid, no step steeper
         * than the land's slope down (along the outline, the floor's own
         * step from the terrace to the rest stays) */
        if (q->corner[2].x - q->corner[0].x <= 1000.0f &&
            q->corner[0].x >= FLOOR_HALF && q->corner[0].z >= -4000.0f &&
            q->corner[2].z <= 4000.0f) {
            for (k = 0; k < 4; k++) {
                float d = q->corner[k].y - q->corner[(k + 1) & 3].y;

                if (d > 300.0f || d < -300.0f) {
                    steps++;
                }
            }
        }
    }
    CHECK(seams > 0);
    CHECK_EQ(bad_weights, 0);
    CHECK_EQ(steps, 0);
    {
        PortGlEdgeGround land;

        /* beside the terrace, at its height */
        for (i = 0; i < 8; i++) {
            float z = -FLOOR_HALF + 500.0f + (float)i * 1200.0f;

            if (port_GlEdgeGroundAt(FLOOR_HALF + 500.0f, z, &land) &&
                land.y < TERRACE_TOP + SINK_AT + 100.0f) {
                beside++;
            }
            /* ... and far out at the one floor */
            if (port_GlEdgeGroundAt(FLOOR_HALF + 13500.0f, z, &land) &&
                land.y == SINK_AT) {
                far_off++;
            }
        }
    }
    CHECK_EQ(beside, 8);
    CHECK_EQ(far_off, 8);
}

void test_Main(void) {
    s32 count;
    s32 i;
    s32 k;
    s32 over_floor = 0;
    s32 wrong_height = 0;
    s32 wrong_texture = 0;
    s32 uncovered = 0;
    float most = 0.0f;

    /* the halls keep their dark; the open stages have land */
    CHECK_EQ(port_GlEdgeKind(0), PORT_GL_EDGE_NONE);
    CHECK_EQ(port_GlEdgeKind(24), PORT_GL_EDGE_NONE);
    CHECK_EQ(port_GlEdgeKind(4), PORT_GL_EDGE_LAND);
    CHECK_EQ(port_GlEdgeKind(-1), PORT_GL_EDGE_NONE);
    CHECK_EQ(port_GlEdgeKind(38), PORT_GL_EDGE_NONE);

    /* nothing that looks up: no skirt */
    g_count = 0;
    test_Put(FLOOR_HALF, 0.0f, -FLOOR_HALF);
    test_Put(FLOOR_HALF, 2000.0f, -FLOOR_HALF);
    test_Put(FLOOR_HALF, 2000.0f, FLOOR_HALF);
    CHECK_EQ(port_GlEdgeBuild(&g_ground[0].x, &g_ground[0].u, 5, g_count,
                              g_quads, PORT_GL_EDGE_QUADS_MOST),
             0);

    /* the floor, the wall down from its side at +x, and a block on it */
    g_count = 0;
    test_Square(-FLOOR_HALF, -FLOOR_HALF, FLOOR_HALF, FLOOR_HALF, 0.0f);
    test_Put(FLOOR_HALF, 0.0f, -FLOOR_HALF);
    test_Put(FLOOR_HALF, 2000.0f, -FLOOR_HALF);
    test_Put(FLOOR_HALF, 2000.0f, FLOOR_HALF);
    test_Square(3000.0f, -1000.0f, 5000.0f, 1000.0f, BLOCK_TOP);
    count = port_GlEdgeBuild(&g_ground[0].x, &g_ground[0].u, 5, g_count,
                             g_quads, PORT_GL_EDGE_QUADS_MOST);
    CHECK(count > 0);
    CHECK(count <= PORT_GL_EDGE_QUADS_MOST);
    /* the floor's height, not the block's on the outline */
    CHECK(port_GlEdgeFloor() == 0.0f);
    for (i = 0; i < count; i++) {
        const PortGlEdgeQuad *q = &g_quads[i];
        float mx = 0.0f;
        float mz = 0.0f;

        for (k = 0; k < 4; k++) {
            const PortGlEdgeCorner *c = &q->corner[k];
            float ax = c->x < 0.0f ? -c->x : c->x;
            float az = c->z < 0.0f ? -c->z : c->z;

            mx += c->x / 4.0f;
            mz += c->z / 4.0f;
            most = ax > most ? ax : most;
            most = az > most ? az : most;
            /* level land at the floor's height, under it */
            if (c->y != SINK_AT) {
                wrong_height++;
            }
            /* the floor's texture carried on as the floor lays it */
            if (c->u - test_U(c->x) > 0.01f || test_U(c->x) - c->u > 0.01f ||
                c->v - test_U(c->z) > 0.01f || test_U(c->z) - c->v > 0.01f) {
                wrong_texture++;
            }
        }
        /* no quad lies over the floor, past the cell its outline is in */
        if (mx > -FLOOR_HALF + 1000.0f && mx < FLOOR_HALF - 1000.0f &&
            mz > -FLOOR_HALF + 1000.0f && mz < FLOOR_HALF - 1000.0f) {
            over_floor++;
        }
    }
    CHECK_EQ(wrong_height, 0);
    CHECK_EQ(wrong_texture, 0);
    CHECK_EQ(over_floor, 0);
    /* out to the distance */
    CHECK(most >= (float)PORT_GL_EDGE_FAR - 20000.0f);
    /* all round the floor, from its edge outwards, with no gap */
    for (i = 0; i < 64; i++) {
        float d;

        for (d = FLOOR_HALF + 10.0f; d < 60000.0f; d += 1700.0f) {
            float x = (i < 16)   ? -d
                      : (i < 32) ? d
                                 : -FLOOR_HALF + (float)(i % 16) * 600.0f;
            float z = (i < 32)   ? -FLOOR_HALF + (float)(i % 16) * 600.0f
                      : (i < 48) ? -d
                                 : d;

            if (!test_Covered(count, x, z)) {
                uncovered++;
            }
        }
    }
    CHECK_EQ(uncovered, 0);
    /* what grows on it finds it: land past the edge, none on the floor */
    {
        PortGlEdgeGround land;

        CHECK(port_GlEdgeGroundAt(FLOOR_HALF + 2500.0f, 0.0f, &land));
        CHECK(land.y == SINK_AT);
        CHECK(land.outline_x >= FLOOR_HALF - 1000.0f &&
              land.outline_x <= FLOOR_HALF);
        CHECK(land.off_squared >= 2500.0f * 2500.0f &&
              land.off_squared <= 3500.0f * 3500.0f);
        CHECK(!port_GlEdgeGroundAt(0.0f, 0.0f, &land));
        port_GlEdgeForget();
        CHECK(!port_GlEdgeGroundAt(FLOOR_HALF + 2500.0f, 0.0f, &land));
    }
    test_Banks();
}
