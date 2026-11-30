#ifndef PORT_GL_EDGE_H
#define PORT_GL_EDGE_H

/* The ground carried on past its edge, for the remastered picture alone
 * (`stage_edge`; docs/PORT.md, "The far edge of the ground").
 *
 * A stage was built to be seen through a fog that ends 26,000 units out,
 * and its ground is an island: a floor of a few dozen cells, its sides
 * dropping away into the dark. With the whole stage drawn, the wider
 * picture, the sky and the free camera, the line where that floor stops is
 * in view. Here the ground goes on: a skirt of level land laid about the
 * floor's outline at the floor's own height, wrapped in the texture of the
 * floor nearest it, out past where the stage's fog is whole, and a flat
 * ring beyond that to the distance. gl_stage.c draws it with the ground's
 * own program after the ground, under its fog, mixed into the sky as the
 * fog closes, so that the land fades into the distance instead of
 * stopping.
 *
 * This file is the arithmetic alone: the outline found on a grid over the
 * ground's own faces, the floor's height and texture at each place of it,
 * and the skirt's quads. No GL, no C library; tests/port/edge.c runs it. */

#include "common.h"

/* What a stage's edge is: nothing (a hall, or ground whose edge is not
 * land's), or land carried on. */
#define PORT_GL_EDGE_NONE 0
#define PORT_GL_EDGE_LAND 1

/* How far the flat ring reaches from the middle of the ground, in the
 * world's units: past the farthest the fog is ever placed (four times
 * STAGE_FAR at `draw_distance max`), and within the depth the mesh's
 * buffer keeps (PORT_GL_DEPTH_RANGE) at its corners. */
#define PORT_GL_EDGE_FAR 150000

/* The most quads a skirt has: the grid's cells, the ring's and the seams'. */
#define PORT_GL_EDGE_QUADS_MOST 32000

/* A corner of the skirt: where it is in the world (y running down, as the
 * game's), and its texture point, which runs on past the source face's
 * own texels and is wrapped into them as it is read. */
typedef struct {
    float x;
    float y;
    float z;
    float u;
    float v;
    /* how much of the quad's texture is laid there: 1 on a quad of the
     * land, a share on a seam's */
    float weight;
} PortGlEdgeCorner;

/* A level quad of the skirt, its corners in order about it, and which of
 * the ground's triangles it takes its texture, its colour and its light
 * from (the first vertex of that triangle is `source * 3`). A seam's quad
 * lies over a quad of the land beside land of another face, and mixes that
 * face's texture into it by its corners' weights, so that where the land's
 * texture changes it changes across two cells and not along a line. The
 * seams' quads come after all the land's. */
typedef struct {
    PortGlEdgeCorner corner[4];
    s32 source;
    s32 is_seam;
} PortGlEdgeQuad;

/* The skirt at a place, as port_GlEdgeGroundAt finds it: its height there
 * (on the land, the quad's own), and the node of the floor's outline it was
 * carried on from -- where it is, its floor, and how far the place is from
 * it, squared. */
typedef struct {
    float y;
    float outline_x;
    float outline_z;
    float outline_y;
    float off_squared;
} PortGlEdgeGround;

/* What a stage's edge is (PORT_GL_EDGE_...), by its number. */
extern s32 port_GlEdgeKind(s32 stage);

/* The skirt of a ground of `count` vertices, three a triangle: the first
 * vertex's place (x, y, z) at `place` and its texture point (u, v) at
 * `texture`, each next vertex `stride` floats on. Writes at most `most`
 * quads to `out` and returns how many; 0 where there is no ground. */
extern s32 port_GlEdgeBuild(
    const float *place, const float *texture, s32 stride, s32 count,
    PortGlEdgeQuad *out, s32 most);

/* The height the skirt was laid at far off, after port_GlEdgeBuild: the
 * floor's own, for the log. */
extern float port_GlEdgeFloor(void);

/* The skirt last built at (x, z) of the world: FALSE where it has no land
 * there (the floor, or past the grid of land into the flat ring), or none
 * was built. What grows on the land (gl_dressing.c) is placed by it. */
extern s32 port_GlEdgeGroundAt(float x, float z, PortGlEdgeGround *out);

/* That none is built: a stage with no land forgets the last one's. */
extern void port_GlEdgeForget(void);

#endif
