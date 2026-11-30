/* A stage's dressing in the remastered picture (gl_dressing.h; docs/PORT.md,
 * "The dressing").
 *
 * Three steps. When the ground's mesh is built its triangles are kept here
 * (port_GlDressingNoteGround), with a copy of video memory to read their
 * textures from. The first time the stage's dressing is drawn it is grown:
 * every block of the stage's files is turned into things -- tufts, bushes,
 * reeds, flowers at places looked up on the ground under them; water
 * quads; meshes read from the mods and set in place -- and sent to the card
 * once. Each picture then draws them: the foliage by instancing, its
 * blades built and bent in the vertex shader from the wind, the fighters
 * and their slashes; the meshes; the water; the particles, stateless where
 * they fall or rise over an area, and from a ring of the frame's events
 * where they are a step's dust.
 *
 * Nothing here is the game's state, nor changes a value the game
 * computes. */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common.h"
#include "gl.h"
#include "gl_bench.h"
#include "gl_dressing.h"
#include "gl_edge.h"
#include "gl_lights.h"
#include "gl_post.h"
#include "gl_see.h"
#include "gl_stage.h"
#include "gl_sun.h"
#include "gl_time.h"
#include "port_dressing.h"
#include "port_fighter.h"
#include "port_gpu.h"
#include "port_lights.h"
#include "port_mods.h"
#include "port_remaster.h"
#include "port_stage_choice.h"

/* ---- GL, as much of it as this file uses ---- */

typedef unsigned int GLenum;
typedef unsigned char GLboolean;
typedef unsigned int GLbitfield;
typedef int GLint;
typedef unsigned int GLuint;
typedef int GLsizei;
typedef float GLfloat;
typedef char GLchar;
typedef ptrdiff_t GLsizeiptr;
typedef ptrdiff_t GLintptr;

#define GL_FALSE 0
#define GL_TRUE 1
#define GL_TRIANGLES 0x0004
#define GL_CLIP_DISTANCE0 0x3000
#define GL_FLOAT 0x1406
#define GL_UNSIGNED_BYTE 0x1401
#define GL_ARRAY_BUFFER 0x8892
#define GL_ELEMENT_ARRAY_BUFFER 0x8893
#define GL_UNSIGNED_SHORT 0x1403
#define GL_STATIC_DRAW 0x88E4
#define GL_DYNAMIC_DRAW 0x88E8
#define GL_VERTEX_SHADER 0x8B31
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_DEPTH_TEST 0x0B71
#define GL_BLEND 0x0BE2
#define GL_CULL_FACE 0x0B44
#define GL_FRONT 0x0404
#define GL_BACK 0x0405
#define GL_LESS 0x0201
#define GL_SRC_ALPHA 0x0302
#define GL_ONE_MINUS_SRC_ALPHA 0x0303
#define GL_ONE 1
#define GL_ZERO 0
#define GL_FUNC_ADD 0x8006
#define GL_TEXTURE_2D 0x0DE1
#define GL_RGBA 0x1908
#define GL_RGBA8 0x8058
#define GL_RED 0x1903
#define GL_R32F 0x822E
#define GL_RGBA16F 0x881A
#define GL_NEAREST 0x2600
#define GL_COLOR 0x1800
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_COLOR_ATTACHMENT1 0x8CE1
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_LINEAR 0x2601
#define GL_TEXTURE_WRAP_S 0x2802
#define GL_TEXTURE_WRAP_T 0x2803
#define GL_CLAMP_TO_EDGE 0x812F
#define GL_REPEAT 0x2901
#define GL_TEXTURE0 0x84C0
#define GL_FRAMEBUFFER 0x8D40
#define GL_SCISSOR_TEST 0x0C11
#define GL_SCISSOR_BOX 0x0C10

#define PORT_GL_DRESSING_FUNCTIONS                                             \
    GL(void, glEnable, (GLenum))                                               \
    GL(void, glDisable, (GLenum))                                              \
    GL(void, glCullFace, (GLenum))                                             \
    GL(void, glDepthFunc, (GLenum))                                            \
    GL(void, glDepthMask, (GLboolean))                                         \
    GL(void, glBlendFuncSeparate, (GLenum, GLenum, GLenum, GLenum))            \
    GL(void, glBlendEquation, (GLenum))                                        \
    GL(void, glColorMaski,                                                     \
       (GLuint, GLboolean, GLboolean, GLboolean, GLboolean))                   \
    GL(void, glGenBuffers, (GLsizei, GLuint *))                                \
    GL(void, glBindBuffer, (GLenum, GLuint))                                   \
    GL(void, glBufferData, (GLenum, GLsizeiptr, const void *, GLenum))         \
    GL(void, glBufferSubData, (GLenum, GLintptr, GLsizeiptr, const void *))    \
    GL(void, glGenVertexArrays, (GLsizei, GLuint *))                           \
    GL(void, glBindVertexArray, (GLuint))                                      \
    GL(void, glVertexAttribPointer,                                            \
       (GLuint, GLint, GLenum, GLboolean, GLsizei, const void *))              \
    GL(void, glVertexAttribDivisor, (GLuint, GLuint))                          \
    GL(void, glEnableVertexAttribArray, (GLuint))                              \
    GL(GLuint, glCreateShader, (GLenum))                                       \
    GL(void, glShaderSource,                                                   \
       (GLuint, GLsizei, const GLchar * const *, const GLint *))               \
    GL(void, glCompileShader, (GLuint))                                        \
    GL(void, glGetShaderiv, (GLuint, GLenum, GLint *))                         \
    GL(void, glGetShaderInfoLog, (GLuint, GLsizei, GLsizei *, GLchar *))       \
    GL(GLuint, glCreateProgram, (void))                                        \
    GL(void, glAttachShader, (GLuint, GLuint))                                 \
    GL(void, glLinkProgram, (GLuint))                                          \
    GL(void, glGetProgramiv, (GLuint, GLenum, GLint *))                        \
    GL(void, glGetProgramInfoLog, (GLuint, GLsizei, GLsizei *, GLchar *))      \
    GL(void, glUseProgram, (GLuint))                                           \
    GL(GLint, glGetUniformLocation, (GLuint, const GLchar *))                  \
    GL(void, glUniform1i, (GLint, GLint))                                      \
    GL(void, glUniform1f, (GLint, GLfloat))                                    \
    GL(void, glUniform2f, (GLint, GLfloat, GLfloat))                           \
    GL(void, glUniform3f, (GLint, GLfloat, GLfloat, GLfloat))                  \
    GL(void, glUniform4f, (GLint, GLfloat, GLfloat, GLfloat, GLfloat))         \
    GL(void, glUniform1iv, (GLint, GLsizei, const GLint *))                    \
    GL(void, glUniform3fv, (GLint, GLsizei, const GLfloat *))                  \
    GL(void, glUniform4fv, (GLint, GLsizei, const GLfloat *))                  \
    GL(void, glUniform1fv, (GLint, GLsizei, const GLfloat *))                  \
    GL(void, glUniformMatrix3fv, (GLint, GLsizei, GLboolean, const GLfloat *)) \
    GL(void, glUniformMatrix4fv, (GLint, GLsizei, GLboolean, const GLfloat *)) \
    GL(void, glDrawArrays, (GLenum, GLint, GLsizei))                           \
    GL(void, glDrawArraysInstanced, (GLenum, GLint, GLsizei, GLsizei))         \
    GL(void, glDrawElementsInstanced,                                          \
       (GLenum, GLsizei, GLenum, const void *, GLsizei))                       \
    GL(void, glGenTextures, (GLsizei, GLuint *))                               \
    GL(void, glDeleteTextures, (GLsizei, const GLuint *))                      \
    GL(void, glBindTexture, (GLenum, GLuint))                                  \
    GL(void, glActiveTexture, (GLenum))                                        \
    GL(void, glTexParameteri, (GLenum, GLenum, GLint))                         \
    GL(void, glTexImage2D,                                                     \
       (GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum,         \
        const void *))                                                         \
    GL(void, glBindFramebuffer, (GLenum, GLuint))                              \
    GL(void, glGenFramebuffers, (GLsizei, GLuint *))                           \
    GL(void, glFramebufferTexture2D, (GLenum, GLenum, GLenum, GLuint, GLint))  \
    GL(void, glDrawBuffers, (GLsizei, const GLenum *))                         \
    GL(void, glClearBufferfv, (GLenum, GLint, const GLfloat *))                \
    GL(void, glViewport, (GLint, GLint, GLsizei, GLsizei))                     \
    GL(void, glScissor, (GLint, GLint, GLsizei, GLsizei))                      \
    GL(void, glGetIntegerv, (GLenum, GLint *))                                 \
    GL(GLboolean, glIsEnabled, (GLenum))

#define GL(result, name, args) static result(*name) args;
PORT_GL_DRESSING_FUNCTIONS
#undef GL

/* ---- the numbers ---- */

/* The world's y runs down; the ground's normals are 4096 long. */
#define NORMAL_ONE 4096.0f
/* A face of the ground looks up when its normal's y is below this, of one. */
#define FACES_UP (-0.5f)
/* The lookup's squares over the ground, in world units, and the most of
 * them a side. */
#define BIN_SIZE 512.0f
#define BINS_MOST 160
/* Video memory's size, and a texture page's colour tables. */
#define VRAM_W 1024
#define VRAM_H 512
#define TEXTURES_MOST 128
/* The sum of what is read of the ground (port_DressGroundSum): FNV-1a's 64
 * bits, its offset basis and prime. */
#define SUM_START 0xCBF29CE484222325ULL
#define SUM_PRIME 0x100000001B3ULL
/* The most things of every block of a stage together, and of the meshes'
 * vertices. */
#define THINGS_MOST 100000
#define MESH_VERTICES_MOST 200000
/* How many tries a place is looked for, a thing (most are kept where the
 * ground is right). */
#define TRIES_EACH 4
/* The vertices one instance of each kind of foliage is drawn with: blades
 * of two or three bends and a tip, a bloom's two crossed quads, a bush's
 * leaves as cards. */
#define GRASS_BLADES 7
#define REEDS_BLADES 3
#define FLOWER_BLADES 3
#define BUSH_CARDS 36
#define BLADE_VERTICES(bends) ((bends) * 6 + 3)
/* ... of which so many are corners of their own (two at each bend's height
 * and the root's, and the tip), the rest the same corners again: a thing
 * is drawn by the numbers of its corners (g_dress_corners), so that each
 * corner is worked out once (a quad's four, a blade's seven of fifteen) */
#define BLADE_CORNERS(bends) (((bends) + 1) * 2 + 1)
#define FOLIAGE_KINDS 4
#define GRASS_VERTICES (GRASS_BLADES * BLADE_VERTICES(2))
#define REEDS_VERTICES (REEDS_BLADES * BLADE_VERTICES(3))
#define FLOWER_VERTICES (FLOWER_BLADES * BLADE_VERTICES(2) + 12)
#define BUSH_VERTICES (BUSH_CARDS * 6)
/* How far from the camera, in world units, the foliage begins to thin:
 * past it fewer things and fewer blades to a tuft. */
#define FOLIAGE_THIN 7500.0f
/* ... and as a light sees it, from the light (port_GlDressingDrawLightCasters):
 * a few hundred units about a lantern is what its shadows are seen in */
#define FOLIAGE_LIGHT_THIN 1500.0f
/* the squares a block's foliage is kept in, for the lights' maps */
#define SPAN_SIZE 1024.0f
/* ... counted from this many squares before the ground's least corner,
 * past what grows on the land beyond the ground's edge */
#define SPANS_BEFORE 8
/* The grass carried out onto the land past the ground's edge (gl_edge.h),
 * where the floor at the edge has it: as thick as on the floor out to
 * EDGE_GRASS_FULL from the floor's outline, thinning to none at
 * EDGE_GRASS_REACH; at most EDGE_GRASS_MOST tufts a block. The floor about
 * a place of the outline is looked at EDGE_LOOKS_SIDE by EDGE_LOOKS_SIDE
 * times, EDGE_LOOK_STEP apart, and has grass where at least
 * EDGE_LOOKS_GRASS of them are of the block's kind; a tuft of the land is
 * never where the ground's own faces lie over it, nor within EDGE_COVER
 * under them. */
#define EDGE_GRASS_FULL 1500.0f
#define EDGE_GRASS_REACH 5000.0f
#define EDGE_GRASS_MOST 16000
#define EDGE_LOOKS_SIDE 3
#define EDGE_LOOK_STEP 400.0f
#define EDGE_LOOKS_GRASS 4
#define EDGE_LOOKS_ALL ((float)(EDGE_LOOKS_SIDE * EDGE_LOOKS_SIDE))
#define EDGE_COVER 50.0f
/* the places of the outline looked at, kept by where they are: a node of
 * the outline's grid (CELL 1000 of gl_edge.c) from EDGE_KEEP_FROM */
#define EDGE_KEEP_SIDE 160
#define EDGE_KEEP_FROM (-80000.0f)
#define EDGE_KEEP_CELL 1000.0f
/* ... and the ways each square's things are put in order along, nearest
 * first, a copy of the buffer each (port_DressMakeOrders) */
#define ORDERS 8
#define SPANS_MOST 4096
#define SQUARES_MOST (256 * 256)
/* ... and as the sun sees it (port_GlDressingDrawFoliageCasters) */
#define FOLIAGE_CAST_THIN 3000.0f
/* ... and how far towards the sun a blade reads the maps: a blade of grass
 * lies in its own shadow there, which only darkened it in specks */
#define FOLIAGE_SUN_LIFT 45.0f
/* ... and how much of a lamp behind a blade comes through it (a blade of
 * grass is thin: lit from behind it glows), and how much more of a lamp's
 * light a blade takes than the ground under it, so that a lamp's pool on a
 * lawn and the blades' shadows across it read at the fight's distance */
#define FOLIAGE_THROUGH 0.7f
#define FOLIAGE_LAMP_GAIN 1.0f
/* How far a tuft's blades reach from its root, about. */
#define TUFT_REACH 60.0f
/* What pushes the foliage, at most: the fighters, where they were a few
 * frames ago (so the grass rises again behind them), and the slashes. */
#define PUSHERS_MOST 16
#define PUSH_HISTORY 3
#define PUSH_HISTORY_FRAMES 8
#define SLASHES_MOST 4
/* The dust's ring, and the ripples'. */
#define DUST_MOST 512
#define RIPPLES_MOST 8
/* The game steps sixty times a second. */
#define FRAMES_A_SECOND 60.0f
/* The flames the embers rise from (port_lights.h). */
#define FLAMES_MOST PORT_LIGHTS_FLAMES
/* A colour's channel, and a byte of light that is one (the coprocessor's
 * 128) */
#define CHANNEL_MOST 255.0f
#define PI_F 3.14159265f
#define DEGREES_HALF 180.0f
#define LOG_SIZE 2048
#define NEWS_SIZE 256
/* How far below the fighters' lowest bone his feet are, and how far about
 * his axis he pushes the grass, of his cylinder (gl_see.h). */
#define FEET_REACH 0.55f
/* How near the ground a fighter's or a weapon's height must be to push. */
#define PUSH_HEIGHT 900.0f
/* A fighter who moves this far in a frame kicks up dust and ripples. */
#define STEP_SPEED 9.0f
/* A weapon whose hand moves this far in a frame is a slash. */
#define SLASH_SPEED 45.0f
/* the night's sky, for the water at the stage's own time (gl_time.c's) */
#define NIGHT_HORIZON_R 0.05f
#define NIGHT_HORIZON_G 0.07f
#define NIGHT_HORIZON_B 0.13f
#define NIGHT_ZENITH_R 0.005f
#define NIGHT_ZENITH_G 0.01f
#define NIGHT_ZENITH_B 0.03f

/* The water's map (port_DressGrowMap): how deep the ground lies under it,
 * where it is (a stream painted across the ground's faces) and how near
 * the shore, a texel of each place, read by the water's fragments. The
 * texture unit it is bound to, past the sun's and the lights' (12 to 15
 * are the picture's own maps). */
#define MAP_UNIT 12
#define MAP_SIDE 256
#define MAP_SIDE_STREAM 512
#define MAP_SIDE_PUDDLES 8
#define MAPS_MOST 8
/* the ground within this of the water's height is the stage's own water;
 * deeper than DEEP below it is as deep as it gets; foam reaches this far
 * from the shore, at sea and along a stream */
#define WATER_LEVEL_NEAR 60.0f
#define WATER_DEEP 1500.0f
#define SHORE_REACH 650.0f
#define SHORE_REACH_STREAM 180.0f
/* Shafts of light through a door or a window: at most this many, each at
 * least this long; their motes' size, and how bright of the light */
#define BEAMS_MOST 16
/* the stage's pieces a mesh may stand in for (gl_stage.c's sixty-four),
 * and the tile number its first's faces carry */
#define PIECES_MOST 64
#define PIECE_TILE_FIRST 512
/* the most culms a piece's mesh is set at (culms); how far a column's
 * faces may lie apart and still be one; how much wider than its column a
 * round culm is, so that the column's corners stay inside it */
#define CULMS_MOST 8
#define CULM_JOIN 24.0f
#define CULM_COVER 1.06f
#define BEAM_LEAST 500.0f
#define SHAFT_MOTE_SIZE 14.0f
/* the texture unit the shafts read the fighters' depth from */
#define SHAFT_FIGHTER_UNIT 11
/* ... and the mist's look at the ground's depth */
#define MIST_SCENE_UNIT 10
/* ... and its tile of noise */
#define MIST_NOISE_UNIT 5
/* ... and its first pass's buffers, at MIST_SHRINK times fewer pixels each
 * way than the picture's (port_DressDrawMist) */
#define MIST_LOW_UNIT 6
#define MIST_END_UNIT 7
#define MIST_SHRINK 4
#define MIST_SHRINK_TEXT "4"
/* The frame's lights in the mist (m_lamps): the most of the list looked at;
 * the steps taken through each one's reach; the radius of a lamp's bright
 * core in the air, how much brighter its light is there, and how thick the
 * air about a lamp is (its halo, over the mist too); the light's gain in
 * the mist; and how far the mist's box reaches over its slab for that air,
 * where the picture has lights */
#define MIST_LAMPS_MOST_TEXT "16"
#define MIST_LAMP_STEPS_TEXT "16"
#define MIST_LAMP_CORE_TEXT "300.0"
#define MIST_LAMP_HALO_TEXT "2.0"
#define MIST_LAMP_AIR_TEXT "1.0"
#define MIST_LAMP_GAIN_TEXT "8.0"
#define MIST_AIR 1400.0f
#define NOISE_SIDE 256
#define SHAFT_MOTE_GAIN 2.0f
/* the particles' program's own kinds, past PORT_PARTICLES_...: the rain's
 * splashes, a splash for every third drop, and a shaft's motes */
#define PARTICLES_SPLASHES 20
#define PARTICLES_SHAFT_MOTES 21
/* a gull: a body, a tail and two wings of an inner and an outer part */
#define GULL_VERTICES 24
#define RAIN_SPLASH_SIZE 38.0f
#define RAIN_SPLASH_SHARE 3

/* ---- what is kept of the ground ---- */

/* A triangle of the ground's mesh that looks up: where it is, its texture
 * points and where it reads them, and whether it is a piece's. */
typedef struct {
    float p[3][3];
    float uv[3][2];
    s16 page[2];
    s16 clut[2];
    u8 bits;
    u8 is_piece;
    s16 piece;
    float normal_y; /* of one, the face's */
} DressTri;

/* gl_stage.c's StageVertex, as far as it is read here (the mesh's own
 * layout: gl_stage.c keeps it, and port_GlDressingNoteGround is given its
 * size). */
typedef struct {
    float x;
    float y;
    float z;
    float u;
    float v;
    u8 color[4];
    s16 page[4];
    u8 info[4];
    u16 tile;
    u16 reflect;
    s16 normal[4];
} DressStageVertex;

/* A thing of the foliage, as the card has it: where its root is and how it
 * is turned; how tall and wide, its seed, and how much it sways; its
 * colour. */
typedef struct {
    float root[4];
    float shape[4];
    u8 color[4];
} DressThing;

/* A vertex of a mesh or of the water. */
typedef struct {
    float place[3];
    float normal[3];
    u8 color[4];
} DressVertex;

/* A particle of the dust: where and when it was kicked up, which way, its
 * size and colour. */
typedef struct {
    float at[4];  /* x y z, the clock it began at */
    float way[4]; /* x y z a second, its size */
    u8 color[4];  /* and its life, in tenths of a second */
} DressDust;

/* What a block of the stage's files grew into. */
typedef struct {
    s32 block; /* its place in the set */
    s32 kind;
    s32 first;      /* its first thing, or mesh or water vertex, or beam */
    s32 count;      /* things or vertices or beams */
    s32 is_mesh;    /* its vertices are the meshes' buffer's */
    float ground_y; /* the mean height of the ground it grew on */
    /* a water's map (MAPS_MOST, -1 none) and where it lies: x0 z0 and one
     * over its width and depth */
    s32 map;
    float map_box[4];
    /* a mist's box of air: its top and its bottom, y (port_DressGrowMist) */
    float slab[2];
} DressRun;

/* A square of a block's foliage (SPAN_SIZE a side): its things, which are
 * kept together in the buffer, and the box they reach into. What a light's
 * map draws of the foliage is the squares within its reach
 * (port_GlDressingDrawLightCasters). */
typedef struct {
    s32 run;
    s32 first;
    s32 count;
    float lo[3];
    float hi[3];
    /* its things in the order the vertex shader thins them in
     * (port_DressThinOf): all but the last span of a block that had no
     * span left for the rest of its squares */
    s32 is_thinned;
} DressSpan;

/* A shaft of light: a box from the opening (its middle `o`, half its width
 * `u` and half its height `v`) along the light's way (`d`, the whole
 * length), the inverse of those three as columns, the floor it ends at,
 * the light's colour in bytes times its intensity, and its times. */
typedef struct {
    float o[3];
    float u[3];
    float v[3];
    float d[3];
    float inverse[9];
    float floor_y;
    float color[3];
    u8 times;
} DressBeam;

typedef struct {
    GLint view;
    GLint camera;
    GLint h;
    GLint screen;
    GLint target;
    GLint scale;
    GLint near_plane;
    GLint depth;
    GLint depth_shift;
    GLint fog_levels;
    GLint fog_slot;
    GLint fog_color;
    GLint light;
    GLint color;
    GLint back;
    GLint eye;
    GLint tone_on;
    GLint clock;
    GLint wind;
    GLint right;
    GLint down;
    PortGlSunAt sun;
    PortGlLightsAt lights;
    /* the foliage's own */
    GLint kind;
    GLint sway;
    GLint bloom;
    GLint push;
    GLint push_way;
    GLint push_count;
    GLint thin;
    GLint lift;
    GLint through;
    /* the particles' */
    GLint area;
    GLint size;
    GLint tint;
    GLint ground;
    GLint top;
    GLint flames;
    GLint flame_count;
    /* the water's */
    GLint water;
    GLint clarity;
    GLint waves;
    GLint sky_low;
    GLint sky_high;
    GLint ripples;
    GLint ripple_count;
    GLint map;
    GLint map_box;
    GLint mask_on;
    GLint shallow;
    GLint foam;
    GLint reflect;
    GLint sky_amount;
    GLint flow;
    GLint puddles;
    GLint rain;
    GLint pass;
    /* the particles' and the shafts' */
    GLint glow;
    GLint beam_o;
    GLint beam_u;
    GLint beam_v;
    GLint beam_d;
    GLint beam_inverse;
    GLint beam_floor;
    GLint beam_color;
    GLint fighter_on;
    GLint fighter;
    GLint fighter_matrix;
    GLint fighter_a_b;
    /* the mist's */
    GLint slab;
    GLint mist_top;
    GLint scene;
    GLint noise;
    GLint low;
    GLint low_end;
    /* the meshes' see-through */
    GLint see_count;
    GLint see_axis;
    GLint see_radius;
} DressAt;

static struct {
    s32 is_started;
    s32 is_on;
    char problem[NEWS_SIZE];
    s32 has_news;
    char news[NEWS_SIZE];
    /* the programs */
    GLuint foliage;
    GLuint mesh;
    GLuint water;
    GLuint particles;
    GLuint caster;
    GLuint shaft;
    GLuint mist;
    DressAt mist_at;
    /* its second pass (MIST_PASS 2), and the first's buffers and their size */
    GLuint mist_up;
    DressAt mist_up_at;
    GLuint mist_framebuffer;
    GLuint mist_low;
    GLuint mist_end;
    s32 mist_w;
    s32 mist_h;
    GLuint noise; /* the mist's tile of noise (port_DressMakeNoise) */
    GLint caster_at_sun;
    /* the foliage as the sun sees it */
    GLuint foliage_caster;
    DressAt foliage_caster_at;
    GLint foliage_caster_at_cast;
    GLint foliage_caster_at_sun;
    DressAt shaft_at;
    /* the water's maps, and the shafts of light */
    GLuint maps[MAPS_MOST];
    s32 map_count;
    DressBeam beams[BEAMS_MOST];
    s32 beam_count;
    /* the shafts are drawn at the picture's end (port_GlDressingDrawLate),
     * with the view of its ground and the scissor the ground had */
    PortGlDressingView late_view;
    s32 has_late;
    s32 late_scissor_on;
    GLint late_scissor[4];
    DressAt foliage_at;
    DressAt mesh_at;
    DressAt water_at;
    DressAt particles_at;
    GLuint thing_buffer;
    /* each kind of foliage's corners in the order of its triangles
     * (port_DressMakeCorners) */
    GLuint corner_buffer;
    GLuint thing_array;
    GLuint mesh_buffer;
    GLuint mesh_array;
    GLuint dust_buffer;
    GLuint dust_array;
    GLuint empty_array;
    /* the ground, as the mesh was last built */
    DressTri *tris;
    s32 tri_count;
    s32 ground_serial;
    /* a sum of all of the ground's that is read here, and its stage's
     * number (port_DressGroundSum): a ground built again the same is not
     * noted again, and what grew on it stays */
    u64 ground_sum;
    s32 ground_stage;
    /* the planes the water gave the post as it grew (port_GlPostWaterPlane),
     * given again where the ground is built again the same */
    float water_planes[PORT_DRESSING_MOST][2];
    s32 water_plane_count;
    u16 *vram;
    PortStageTexture textures[TEXTURES_MOST];
    s32 texture_count;
    float lo[2];
    s32 bins_x;
    s32 bins_z;
    s32 *bin_first; /* bins_x * bins_z + 1 */
    /* each piece's box, of all its faces */
    float piece_lo[PIECES_MOST][3];
    float piece_hi[PIECES_MOST][3];
    s32 piece_has[PIECES_MOST];
    /* each piece's culms: the boxes of its upright columns that stand on its
     * foot (port_DressFindCulms) */
    float culm_lo[PIECES_MOST][CULMS_MOST][3];
    float culm_hi[PIECES_MOST][CULMS_MOST][3];
    s32 culm_count[PIECES_MOST];
    s32 *bin_list;
    /* what is grown from it */
    s32 grown_serial;
    s32 grown_stage;
    const PortDressSet *grown_set;
    /* whether the land past the ground's edge was shown, and grown on */
    s32 grown_edge;
    s32 edge_grown; /* how many tufts grew there */
    s32 run_count;
    DressRun runs[PORT_DRESSING_MOST];
    DressThing *things;
    s32 thing_count;
    /* the buffer holds the things' copies in order along ORDERS ways
     * (port_DressMakeOrders) */
    s32 is_ordered;
    DressSpan spans[SPANS_MOST];
    s32 span_count;
    DressVertex *mesh_vertices;
    s32 mesh_vertex_count;
    u32 hidden[2];
    /* the pieces standing as the last ground was drawn (PortGlDressingView) */
    u32 standing[2];
    u32 queued[2];
    float wind[4];
    /* the frame's */
    float pushers[PUSHERS_MOST][4];
    float push_ways[PUSHERS_MOST][4];
    s32 pusher_count;
    PortSeeFighter fighters[PUSH_HISTORY][PORT_SEE_FIGHTERS];
    s32 fighter_counts[PUSH_HISTORY];
    u32 frames;
    float weapon_at[PORT_FIGHTER_WEAPONS][3];
    s32 weapon_count;
    s32 slash_count;
    DressDust dust[DUST_MOST];
    s32 dust_next;
    s32 dust_used;
    float ripples[RIPPLES_MOST][4];
    s32 ripple_next;
    u32 seed;
    /* what the last picture drew */
    u32 drawn_things;
    u32 triangles;
    u32 draws;
} g_dress;

/* ---- arithmetic (the window's build has no mathematics library) ---- */

static float port_DressRoot(float value) {
    float root = value > 1.0f ? value : 1.0f;
    s32 i;

    if (value <= 0.0f) {
        return 0.0f;
    }
    for (i = 0; i < 40; i++) {
        float next = 0.5f * (root + value / root);

        if (next >= root) {
            break;
        }
        root = next;
    }
    return root;
}

/* sin of `angle` in radians, to a few parts in a million */
static float port_DressSin(float angle) {
    float x2;
    s32 turns = (s32)(angle / (2.0f * PI_F));

    angle -= (float)turns * 2.0f * PI_F;
    if (angle > PI_F) {
        angle -= 2.0f * PI_F;
    } else if (angle < -PI_F) {
        angle += 2.0f * PI_F;
    }
    if (angle > PI_F / 2.0f) {
        angle = PI_F - angle;
    } else if (angle < -PI_F / 2.0f) {
        angle = -PI_F - angle;
    }
    x2 = angle * angle;
    return angle *
           (1.0f - x2 / 6.0f *
                       (1.0f - x2 / 20.0f *
                                   (1.0f - x2 / 42.0f * (1.0f - x2 / 72.0f))));
}

static float port_DressCos(float angle) {
    return port_DressSin(angle + PI_F / 2.0f);
}

/* A number of 0 to 1 from the run's own sequence (the same in every run:
 * a stage grows the same each time it is loaded). */
static float port_DressRandom(u32 *state) {
    u32 x = *state;

    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return (float)(x >> 8) / (float)(1 << 24);
}

static u32 port_DressSeedOf(const char *name, s32 stage, s32 kind) {
    u32 hash = 2166136261u ^ (u32)(stage * 131 + kind);

    while (*name != 0) {
        hash = (hash ^ (u8)*name++) * 16777619u;
    }
    return hash == 0 ? 1 : hash;
}

/* ---- the shaders ---- */

/* What every program of the dressing has: the ground's projection and
 * depth (gl_stage.c's), its slots and fog, and the stage's light. */
#define DRESS_COMMON                                                             \
    "uniform mat3 u_view;\n"                                                     \
    "uniform vec3 u_camera;\n"                                                   \
    "uniform float u_h;\n"                                                       \
    "uniform vec2 u_screen;\n"                                                   \
    "uniform vec2 u_target;\n"                                                   \
    "uniform vec2 u_scale;\n"                                                    \
    "uniform float u_near;\n"                                                    \
    "uniform float u_clock;\n" /* seconds */                                     \
    "uniform vec4 u_wind;\n"   /* its way x and z, strength, gusts */            \
    "uniform vec3 u_right;\n"  /* the camera's axes in the world */              \
    "uniform vec3 u_down;\n"                                                     \
    "uint dress_hash(uint x) {\n"                                                \
    "    x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu;\n"      \
    "    x ^= x >> 16; return x;\n"                                              \
    "}\n"                                                                        \
    "float dress_random(uint seed, uint k) {\n"                                  \
    "    return float(dress_hash(seed * 747796405u + k * 2891336453u + 1u)\n"    \
    "                 >> 8) / 16777216.0;\n"                                     \
    "}\n" /* the coprocessor's projection, as gl_stage.c writes it */            \
    "vec4 dress_project(vec3 p, out float depth) {\n"                            \
    "    vec3 v = u_view * (p - u_camera);\n"                                    \
    "    vec2 at = 2.0 * u_scale * u_h * v.xy\n"                                 \
    "            + (2.0 * u_scale * u_screen + vec2(1.0)) * v.z;\n"              \
    "    depth = v.z;\n"                                                         \
    "    return vec4(at / u_target - v.z, v.z - u_near, v.z);\n"                 \
    "}\n" /* the wind at a place: how far it leans a thing's top, of its         \
           * height, its way in x and z */                                       \
    "vec2 dress_wind(vec3 root, float seed) {\n"                                 \
    "    vec2 way = u_wind.xy;\n"                                                \
    "    float along = dot(root.xz, way);\n"                                     \
    "    float sway = 0.55 * sin(u_clock * 1.9 + along * 0.0011 + seed * 6.3)\n" \
    "               + 0.25 * sin(u_clock * 3.3 + along * 0.0023 + seed * 2.1)\n" \
    "               + 0.20 * sin(u_clock * 5.1 + root.x * 0.004 + seed);\n"      \
    "    float gust = sin(u_clock * 0.47 - along * 0.00031)\n"                   \
    "               * sin(u_clock * 0.29 - along * 0.00019 + 1.3);\n"            \
    "    gust = max(gust, 0.0) * u_wind.w * 1.6;\n"                              \
    "    vec2 cross_way = vec2(-way.y, way.x);\n"                                \
    "    float flutter = 0.15 * sin(u_clock * 4.7 + seed * 11.0);\n"             \
    "    return u_wind.z * (way * (0.25 + 0.30 * sway + gust)\n"                 \
    "                       + cross_way * flutter);\n"                           \
    "}\n"

/* The fragments' side: the ground's slots and fog, and the stage's light
 * with the sun's maps and the frame's lights, as the mesh's shader lights
 * the ground (gl_stage.c). */
#define DRESS_FRAGMENT_COMMON                                                        \
    "uniform int u_depth_shift;\n"                                                   \
    "uniform float u_depth;\n"                                                       \
    "uniform int u_fog_levels;\n"                                                    \
    "uniform int u_fog_slot[32];\n"                                                  \
    "uniform vec4 u_fog_color;\n" /* rgb 0 to 1, and how much at the most */         \
    "uniform mat3 u_light;\n"                                                        \
    "uniform mat3 u_color;\n"                                                        \
    "uniform vec3 u_back;\n"                                                         \
    "uniform vec3 u_eye;\n" PORT_GL_SUN_SHADER PORT_GL_LIGHTS_SHADER                 \
        PORT_GL_LIGHTS_LIFTED_SHADER PORT_GL_TONE_SHADER                             \
    "int slot_scaled(int scaled) {\n"                                                \
    "    int octave = scaled >> 11;\n"                                               \
    "    int fraction = (scaled & 2047) - 4096;\n"                                   \
    "    return (fraction >> (octave & 31)) & 4095;\n"                               \
    "}\n"                                                                            \
    "int slot_of(int depth) { return slot_scaled(depth >> u_depth_shift); }\n"       \
    "int fog_level(int slot) {\n"                                                    \
    "    int level = 0;\n"                                                           \
    "    for (int i = 0; i < 32; i++) {\n"                                           \
    "        if (i < u_fog_levels && slot >= u_fog_slot[i]) { level = i + 1; }\n"    \
    "    }\n"                                                                        \
    "    return level;\n"                                                            \
    "}\n" /* how far into the fog's levels a depth is, as the mesh's time fog        \
           */                                                                        \
    "float dress_fog(float depth) {\n"                                               \
    "    if (u_fog_levels <= 0) { return 0.0; }\n"                                   \
    "    int slot = slot_of(int(clamp(depth, 0.0, 65535.0)));\n"                     \
    "    int level = fog_level(slot);\n"                                             \
    "    int low = (level > 0) ? u_fog_slot[level - 1] : 0;\n"                       \
    "    int high = (level < u_fog_levels) ? u_fog_slot[level] : low;\n"             \
    "    float part = (high > low)\n"                                                \
    "               ? clamp(float(slot - low) / float(high - low), 0.0, 1.0)\n"      \
    "               : 1.0;\n"                                                        \
    "    return clamp((float(level) + part - 0.5) / float(u_fog_levels),\n"          \
    "                 0.0, 1.0) * u_fog_color.a;\n"                                  \
    "}\n" /* the light at a place, in the game's bytes (128 one), its normal         \
           * of length one: the stage's lights, less the sun where its maps          \
           * hide it, and the frame's lights; `base` the stage's alone */            \
    "vec3 dress_light(vec3 place, vec3 n, out vec3 base) {\n"                        \
    "    vec3 ir = max(u_light * n, vec3(0.0)) * 4096.0;\n"                          \
    "    vec3 color = clamp(u_back + (u_color * ir) / 16.0, 0.0, 255.0);\n"          \
    "    if (u_sun_on != 0) {\n"                                                     \
    "        float seen = sun_visible(place, n);\n"                                  \
    "        if (seen < 1.0) {\n"                                                    \
    "            vec3 to_sun = vec3(u_light[0][0], u_light[1][0], u_light[2][0]);\n" \
    "            float turn = max(dot(to_sun, n), 0.0);\n"                           \
    "            color = sun_shade(color, u_color[0] * turn * 256.0, seen);\n"       \
    "        }\n"                                                                    \
    "    }\n"                                                                        \
    "    base = color;\n"                                                            \
    "    if (u_lights_count != 0) { color += lights_add(place, n); }\n"              \
    "    return color;\n"                                                            \
    "}\n" /* the same, the sun's maps read at `sun_place` and the lights' at         \
           * `place`, each light's `lift` units nearer to it (the foliage:           \
           * port_GlDressingDrawLightCasters) */                                     \
    "uniform vec2 u_through;\n"                                                      \
    "vec3 dress_light_lifted(vec3 sun_place, vec3 place, vec3 n, float lift,\n"      \
    "                        out vec3 base) {\n"                                     \
    "    vec3 ir = max(u_light * n, vec3(0.0)) * 4096.0;\n"                          \
    "    vec3 color = clamp(u_back + (u_color * ir) / 16.0, 0.0, 255.0);\n"          \
    "    if (u_sun_on != 0) {\n"                                                     \
    "        float seen = sun_visible(sun_place, n);\n"                              \
    "        if (seen < 1.0) {\n"                                                    \
    "            vec3 to_sun = vec3(u_light[0][0], u_light[1][0], u_light[2][0]);\n" \
    "            float turn = max(dot(to_sun, n), 0.0);\n"                           \
    "            color = sun_shade(color, u_color[0] * turn * 256.0, seen);\n"       \
    "        }\n"                                                                    \
    "    }\n"                                                                        \
    "    base = color;\n"                                                            \
    "    if (u_lights_count != 0) {\n"                                               \
    "        color += lights_add_lifted(place, n, lift, u_through.x)\n"              \
    "               * (1.0 + u_through.y);\n"                                        \
    "    }\n"                                                                        \
    "    return color;\n"                                                            \
    "}\n" /* a colour of 0 to 1 lit, in bytes: the texel times the light over        \
           * sixteen, as the mesh (a texel being five bits) */                       \
    "vec3 dress_shade(vec3 albedo, vec3 base, vec3 lit) {\n"                         \
    "    vec3 texel = albedo * 31.0;\n"                                              \
    "    return tone_map(texel * base / 16.0, texel * lit / 16.0);\n"                \
    "}\n"

/* The foliage: a thing's blades, bloom or leaves built from its vertex's
 * number, bent by the wind and pushed by what pushes. */
static const char g_dress_foliage_vertex[] =
    "#version 330 core\n"
    "layout(location = 0) in vec4 a_root;\n"  /* x y z, its turn */
    "layout(location = 1) in vec4 a_shape;\n" /* height, width, seed, sway */
    "layout(location = 2) in vec4 a_color;\n" DRESS_COMMON
    "uniform int u_kind;\n"
    "uniform float u_sway;\n"
    "uniform vec4 u_push[16];\n"     /* x y z, how far */
    "uniform vec4 u_push_way[16];\n" /* x z of a slash's way, strength, 1 for a
                                        way */
    "uniform int u_push_count;\n"
    "uniform float u_thin;\n" /* how far off the foliage begins to thin */
    /* the ground's depth scale (DRESS_FRAGMENT_COMMON's): the picture's
     * depth of a blade, as the solid fragment wrote it, at its vertices */
    "uniform float u_depth;\n"
    /* as the sun sees it, into its maps (port_GlDressingDrawFoliageCasters) */
    "uniform int u_cast;\n"
    "uniform mat4 u_sun;\n"
    "out vec3 v_place;\n"
    "out vec3 v_normal;\n"
    "out vec3 v_albedo;\n"
    "out float v_depth;\n"
    "out float v_shade;\n" /* the darker near the root */
    "out vec3 v_card;\n"   /* a leaf's or a bloom's place in its card, and 1 */
    "const vec3 UP = vec3(0.0, -1.0, 0.0);\n"
    /* how far what pushes moves a thing's top here, of its height */
    "vec2 dress_push(vec3 root, float height) {\n"
    "    vec2 sum = vec2(0.0);\n"
    "    for (int i = 0; i < u_push_count; i++) {\n"
    "        vec4 p = u_push[i];\n"
    "        vec2 d = root.xz - p.xz;\n"
    "        float apart = length(d);\n"
    "        if (apart >= p.w || abs(root.y - p.y) > 900.0) { continue; }\n"
    "        float k = 1.0 - apart / p.w;\n"
    "        k = k * k * (3.0 - 2.0 * k) * u_push_way[i].z;\n"
    "        vec2 way = u_push_way[i].w > 0.5 ? u_push_way[i].xy\n"
    "                 : (apart > 1.0 ? d / apart : vec2(1.0, 0.0));\n"
    "        sum += way * k * 1.3;\n"
    "    }\n"
    "    return sum;\n"
    "}\n"
    /* a point of a blade: `t` of the way up, `side` -1 to 1 across */
    "vec3 dress_blade(vec3 base, vec2 lean, float height, float width,\n"
    "                 vec2 across, float t, float side, out vec3 n) {\n"
    "    float most = 0.92;\n"
    "    float bend = length(lean);\n"
    "    if (bend > most) { lean *= most / bend; bend = most; }\n"
    "    float rise = sqrt(1.0 - bend * bend);\n"
    "    vec2 out_at = lean * height * t * t;\n"
    "    float w = width * (1.0 - 0.85 * pow(t, 1.4));\n"
    "    vec3 p = base + vec3(out_at.x + across.x * side * w, -rise * height * t,\n"
    "                         out_at.y + across.y * side * w);\n"
    /* the blade's face: across it, and along it as it bends */
    "    vec3 along = normalize(vec3(2.0 * lean.x * t, -rise, 2.0 * lean.y * t));\n"
    "    n = normalize(cross(vec3(across.x, 0.0, across.y), along));\n"
    "    return p;\n"
    "}\n"
    "void main() {\n"
    "    uint seed = uint(a_shape.z);\n"
    "    vec3 root = a_root.xyz;\n"
    "    float height = a_shape.x;\n"
    "    float width = a_shape.y;\n"
    "    int id = gl_VertexID;\n"
    "    gl_ClipDistance[0] = 1.0;\n"
    /* fewer of them farther off, and fewer blades to a tuft: what is far
     * is a few pixels, and the most of the vertices */
    "    float far_off = distance(root, u_camera);\n"
    "    if (dress_random(seed, 99u)\n"
    "        > clamp(1.7 - far_off / u_thin, 0.15, 1.0)) {\n"
    "        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);\n"
    "        return;\n"
    "    }\n"
    "    if (u_kind == 0 && id >= (far_off > 1.4 * u_thin ? 3 : far_off > 0.8 * u_thin ? 5 : 7)\n"
    "                                * 7) {\n"
    "        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);\n"
    "        return;\n"
    "    }\n"
    "    vec2 thing_lean = dress_wind(root, a_shape.z * 0.001) * u_sway * a_shape.w\n"
    "                    + dress_push(root, height);\n"
    "    vec3 p;\n"
    "    vec3 n;\n"
    "    v_card = vec3(0.0);\n"
    "    v_albedo = a_color.rgb;\n"
    "    v_shade = 1.0;\n"
    "    if (u_kind == 1) {\n"
    /* a bush: leaves as cards over half an egg */
    "        int card = id / 4;\n"
    "        int corner = id % 4;\n"
    "        uint s = seed + uint(card) * 7919u;\n"
    "        float phi = dress_random(s, 1u) * 6.2831853;\n"
    "        float up = mix(-0.15, 1.0, sqrt(dress_random(s, 2u)));\n"
    "        float around = sqrt(max(1.0 - up * up, 0.0));\n"
    "        vec3 radii = vec3(height * 0.62 * width, height * 0.52,\n"
    "                          height * 0.62 * width);\n"
    "        vec3 middle = root + vec3(0.0, -height * 0.46, 0.0);\n"
    "        vec3 dir = vec3(cos(phi + a_root.w) * around, -up,\n"
    "                        sin(phi + a_root.w) * around);\n"
    "        vec3 at = middle + dir * radii * mix(0.75, 1.0,\n"
    "                                             dress_random(s, 3u));\n"
    "        n = normalize(dir / max(radii, vec3(1.0)));\n"
    "        vec3 t1 = normalize(cross(n, abs(n.y) > 0.9 ? vec3(1.0, 0.0, 0.0) : UP));\n"
    "        vec3 t2 = cross(n, t1);\n"
    "        float spin = dress_random(s, 4u) * 6.2831853;\n"
    "        vec3 a1 = cos(spin) * t1 + sin(spin) * t2;\n"
    "        vec3 a2 = -sin(spin) * t1 + cos(spin) * t2;\n"
    "        const vec2 quad[4] = vec2[4](vec2(-1.0, -1.0), vec2(1.0, -1.0),\n"
    "                                     vec2(1.0, 1.0), vec2(-1.0, 1.0));\n"
    "        vec2 q = quad[corner];\n"
    "        float size = height * 0.20 * mix(0.8, 1.2, dress_random(s, 5u));\n"
    "        float rise = clamp((root.y - at.y) / height, 0.0, 1.0);\n"
    "        vec2 sway = thing_lean * 0.25 * rise * height;\n"
    "        p = at + a1 * q.x * size * 0.5 + a2 * q.y * size\n"
    "          + vec3(sway.x, 0.0, sway.y);\n"
    "        v_card = vec3(q, 1.0);\n"
    "        v_shade = mix(0.55, 1.0, rise);\n"
    "        float tone = mix(0.8, 1.15, dress_random(s, 6u));\n"
    "        v_albedo = a_color.rgb * tone;\n"
    "    } else {\n"
    "        int bends = u_kind == 2 ? 3 : 2;\n"
    "        int each = (bends + 1) * 2 + 1;\n"
    "        int blades = u_kind == 2 ? 3 : u_kind == 3 ? 3 : 7;\n"
    "        int blade = id / each;\n"
    "        int local = id % each;\n"
    "        bool bloom = u_kind == 3 && blade >= blades;\n"
    "        if (bloom) { blade = 0; }\n"
    "        uint s = seed + uint(blade) * 104729u;\n"
    "        float spread = u_kind == 2 ? 55.0 : 48.0;\n"
    "        float a = dress_random(s, 1u) * 6.2831853;\n"
    "        float r = sqrt(dress_random(s, 2u)) * spread * width;\n"
    "        vec3 base = root + vec3(cos(a) * r, 0.0, sin(a) * r);\n"
    "        float turn = a_root.w + dress_random(s, 3u) * 6.2831853;\n"
    "        vec2 across = vec2(cos(turn), sin(turn));\n"
    "        float h = height * mix(0.6, 1.0, dress_random(s, 4u));\n"
    "        float bw = (u_kind == 2 ? 9.0 : u_kind == 3 ? 5.0 : 15.0) * width;\n"
    "        vec2 own_lean = vec2(cos(a), sin(a)) * mix(0.08, 0.35,\n"
    "                                                   dress_random(s, 5u));\n"
    "        vec2 lean = own_lean + thing_lean;\n"
    "        if (bloom) {\n"
    /* the flower's bloom: two crossed quads at the tip of its first blade */
    "            vec3 tip_n;\n"
    "            vec3 tip = dress_blade(base, lean, h, bw, across, 1.0, 0.0, tip_n);\n"
    "            int corner = (id - blades * each) % 4;\n"
    "            int which = (id - blades * each) / 4;\n"
    "            const vec2 quad[4] = vec2[4](vec2(-1.0, -1.0), vec2(1.0, -1.0),\n"
    "                                         vec2(1.0, 1.0), vec2(-1.0, 1.0));\n"
    "            vec2 q = quad[corner];\n"
    "            vec3 a1 = which == 0 ? vec3(across.x, 0.0, across.y)\n"
    "                                 : vec3(-across.y, 0.0, across.x);\n"
    "            float size = 20.0 + 14.0 * width;\n"
    "            p = tip + a1 * q.x * size + UP * (q.y * 0.6 + 0.4) * size;\n"
    "            n = normalize(UP * 0.6 + normalize(u_camera - tip) * 0.4);\n"
    "            v_card = vec3(q, 2.0);\n"
    "            v_albedo = vec3(-1.0);\n"
    "        } else {\n"
    /* a blade's corner: two at each of its bends' heights and its root's,
     * the left first, then its tip */
    "            float t;\n"
    "            float side;\n"
    "            if (local < (bends + 1) * 2) {\n"
    "                t = float(local >> 1) / float(bends + 1);\n"
    "                side = (local & 1) == 0 ? -1.0 : 1.0;\n"
    "            } else {\n"
    "                t = 1.0;\n"
    "                side = 0.0;\n"
    "            }\n"
    "            float w = bw;\n"
    /* a reed's head: brown and wider, below its tip */
    "            if (u_kind == 2 && blade == 0 && t > 0.55 && t < 0.95) {\n"
    "                w *= 2.6;\n"
    "                v_albedo = vec3(0.36, 0.24, 0.14);\n"
    "            }\n"
    "            p = dress_blade(base, lean, h, w, across, t, side, n);\n"
    /* lit nearer the way the ground faces than the way the blade does, as
     * a meadow is lit */
    "            n = normalize(mix(n, UP, 0.6));\n"
    "            v_shade = mix(0.62, 1.08, t);\n"
    "            float tone = mix(0.82, 1.12, dress_random(s, 6u));\n"
    "            if (v_albedo.r >= 0.0) { v_albedo *= tone; }\n"
    "        }\n"
    "    }\n"
    "    v_place = p;\n"
    "    v_normal = n;\n"
    "    gl_Position = dress_project(p, v_depth);\n"
    /* the depth the fragments are tested and written at: the linear one,
     * as the ground's (rasterised, so the fragments are tested before they
     * are shaded); the near plane where the projection's z had it */
    "    gl_ClipDistance[0] = gl_Position.z + gl_Position.w;\n"
    "    gl_Position.z = (2.0 * clamp(v_depth / u_depth, 0.0, 1.0) - 1.0)\n"
    "                  * gl_Position.w;\n"
    "    if (u_cast != 0) {\n"
    "        gl_Position = u_sun * vec4(p, 1.0);\n"
    "        gl_ClipDistance[0] = 1.0;\n"
    "    }\n"
    "}\n";

/* The meshes: their vertices as they are, in the world. */
static const char g_dress_mesh_vertex[] =
    "#version 330 core\n"
    "layout(location = 0) in vec3 a_place;\n"
    "layout(location = 1) in vec3 a_normal;\n"
    "layout(location = 2) in vec4 a_color;\n" DRESS_COMMON "out vec3 v_place;\n"
    "out vec3 v_normal;\n"
    "out vec3 v_albedo;\n"
    "out float v_depth;\n"
    "out float v_shade;\n"
    "out vec3 v_card;\n"
    "void main() {\n"
    "    v_place = a_place;\n"
    "    v_normal = a_normal;\n"
    "    v_albedo = a_color.rgb;\n"
    "    v_shade = 1.0;\n"
    "    v_card = vec3(0.0);\n"
    "    gl_Position = dress_project(a_place, v_depth);\n"
    "}\n";

/* The foliage's and the meshes' fragments: lit as the ground, into the
 * colour buffer, the ground's slots and its depth. */
static const char g_dress_solid_fragment[] =
    "#version 430 core\n" DRESS_FRAGMENT_COMMON "uniform vec3 u_bloom;\n"
    /* how far towards the sun a blade looks into its maps: past its own
     * shadow, into its neighbours' (port_GlDressingDrawFoliageCasters) */
    "uniform float u_lift;\n"
    "in vec3 v_place;\n"
    "in vec3 v_normal;\n"
    "in vec3 v_albedo;\n"
    "in float v_depth;\n"
    "in float v_shade;\n"
    "in vec3 v_card;\n"
    "layout(location = 0) out vec4 o_color;\n"
    "layout(location = 1) out float o_slot;\n"
    "layout(location = 2) out float o_deep;\n"
    /* a mesh between the camera and a fighter thinned as the ground's mesh
     * thins the piece it stands in for (gl_stage.c, `see_through`): the
     * fighters' upright cylinders, none for the foliage */
    "uniform int u_see_count;\n"
    "uniform vec4 u_see_axis[3];\n"
    "uniform float u_see_radius[3];\n"
    "float see_through() {\n"
    "    vec3 normal = normalize(v_normal);\n"
    "    if (abs(normal.y) > 0.7 && u_eye.y < v_place.y) { return 0.0; }\n"
    "    vec3 sight = v_place - u_eye;\n"
    "    float reach = length(sight);\n"
    "    if (reach < 1.0) { return 0.0; }\n"
    "    sight /= reach;\n"
    "    float level = dot(sight.xz, sight.xz);\n"
    "    if (level < 1e-4) { return 0.0; }\n"
    "    float most = 0.0;\n"
    "    for (int i = 0; i < 3; i++) {\n"
    "        if (i >= u_see_count) { break; }\n"
    "        vec2 axis = u_see_axis[i].xy;\n"
    "        float t = dot(axis - u_eye.xz, sight.xz) / level;\n"
    "        float apart = length(u_eye.xz + t * sight.xz - axis);\n"
    "        float height = u_eye.y + t * sight.y;\n"
    "        float r = u_see_radius[i];\n"
    "        float inside = 1.0 - smoothstep(0.45 * r, r, apart);\n"
    "        float upright = smoothstep(u_see_axis[i].z - 240.0,\n"
    "                                   u_see_axis[i].z, height)\n"
    "                      * (1.0 - smoothstep(u_see_axis[i].w - 80.0,\n"
    "                                          u_see_axis[i].w + 20.0,\n"
    "                                          height));\n"
    "        float behind = smoothstep(80.0, 320.0, t - reach);\n"
    "        most = max(most, inside * upright * behind);\n"
    "    }\n"
    "    return most;\n"
    "}\n"
    "void main() {\n"
    "    if (u_see_count > 0) {\n"
    "        ivec2 at = ivec2(gl_FragCoord.xy) & 3;\n"
    "        int order[16] = int[16](0, 8, 2, 10, 12, 4, 14, 6,\n"
    "                                3, 11, 1, 9, 15, 7, 13, 5);\n"
    "        if ((float(order[at.y * 4 + at.x]) + 0.5) / 16.0\n"
    "            < 0.8 * see_through()) { discard; }\n"
    "    }\n"
    "    vec3 albedo = v_albedo;\n"
    "    if (v_card.z > 0.5) {\n"
    "        vec2 q = v_card.xy;\n"
    "        if (v_card.z > 1.5) {\n"
    /* a bloom: five petals about a middle */
    "            float r = length(q);\n"
    "            float a = atan(q.y, q.x);\n"
    "            float petal = 0.55 + 0.45 * abs(cos(a * 2.5));\n"
    "            if (r > petal) { discard; }\n"
    "            albedo = r < 0.22 ? vec3(0.95, 0.82, 0.30) : u_bloom;\n"
    "        } else {\n"
    /* a leaf: pointed at both ends */
    "            float w = 0.55 * (1.0 - q.y * q.y);\n"
    "            if (abs(q.x) > w) { discard; }\n"
    "            albedo *= 0.85 + 0.15 * (1.0 - abs(q.x) / max(w, 0.01));\n"
    "        }\n"
    "    }\n"
    "    vec3 n = normalize(v_normal);\n"
    "    if (dot(n, u_eye - v_place) < 0.0 && v_card.z < 0.5) { n = -n; }\n"
    "    vec3 base;\n"
    "    vec3 lit = dress_light_lifted(v_place - u_sun_travel * u_lift, v_place,\n"
    "                                  n, u_lift, base);\n"
    "    vec3 color = dress_shade(albedo * v_shade, base, lit);\n"
    "    color = mix(color, u_fog_color.rgb * 255.0, dress_fog(v_depth));\n"
    "    o_color = vec4(color / 255.0, 1.0);\n"
    "    float depth = clamp(v_depth / u_depth, 0.0, 1.0);\n"
    "#ifndef DRESS_RASTER_DEPTH\n"
    "    gl_FragDepth = depth;\n"
    "#endif\n"
    "    o_slot = float(slot_of(int(clamp(v_depth, 0.0, 65535.0))));\n"
    "    o_deep = depth * 32768.0;\n"
    "}\n";

/* The water: a level quad of each of its rectangles. */
static const char g_dress_water_vertex[] =
    "#version 330 core\n"
    "layout(location = 0) in vec3 a_place;\n" DRESS_COMMON "out vec3 v_place;\n"
    "out float v_depth;\n"
    "void main() {\n"
    "    v_place = a_place;\n"
    "    gl_Position = dress_project(a_place, v_depth);\n"
    "}\n";

static const char g_dress_water_fragment[] =
    "#version 430 core\n" DRESS_FRAGMENT_COMMON "uniform float u_clock;\n"
    "uniform vec4 u_wind;\n"
    "uniform vec3 u_water;\n"   /* its own colour where deep, 0 to 1 */
    "uniform vec3 u_shallow;\n" /* ... and where shallow */
    "uniform float u_clarity;\n"
    "uniform float u_waves;\n"
    "uniform vec3 u_sky_low;\n" /* the sky at the horizon and overhead */
    "uniform vec3 u_sky_high;\n"
    "uniform vec4 u_ripples[8];\n" /* x z, the clock it began at, strength */
    "uniform int u_ripple_count;\n"
    /* the map (port_DressGrowMap): r how deep, g where it is, b how near
     * the shore; x0 z0 and one over the width and depth it covers */
    "uniform sampler2D u_map;\n"
    "uniform vec4 u_map_box;\n"
    "uniform int u_mask_on;\n"
    "uniform float u_foam;\n"
    "uniform float u_reflect;\n"
    "uniform float u_sky_amount;\n" /* none under a roof */
    "uniform vec3 u_flow;\n"        /* its way, x and z, and units a second */
    "uniform float u_puddles;\n"
    "uniform float u_rain;\n"
    "uniform int u_pass;\n" /* 0 its colour, 1 the post's code alone */
    "in vec3 v_place;\n"
    "in float v_depth;\n"
    "layout(location = 0) out vec4 o_color;\n"
    "uint dress_hash(uint x) {\n"
    "    x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu;\n"
    "    x ^= x >> 16; return x;\n"
    "}\n"
    "float w_hash(vec2 p) {\n"
    "    uvec2 q = uvec2(ivec2(floor(p)) + ivec2(65536));\n"
    "    return float(dress_hash(q.x * 1597334677u ^ q.y * 3812015801u) >> 8)\n"
    "           / 16777216.0;\n"
    "}\n"
    "float w_noise(vec2 p) {\n"
    "    vec2 i = floor(p);\n"
    "    vec2 f = fract(p);\n"
    "    f = f * f * (3.0 - 2.0 * f);\n"
    "    return mix(mix(w_hash(i), w_hash(i + vec2(1.0, 0.0)), f.x),\n"
    "               mix(w_hash(i + vec2(0.0, 1.0)), w_hash(i + vec2(1.0)), f.x),\n"
    "               f.y);\n"
    "}\n"
    "float w_fbm(vec2 p) {\n"
    "    return 0.5 * w_noise(p) + 0.3 * w_noise(p * 2.03 + 5.1)\n"
    "         + 0.2 * w_noise(p * 4.07 + 1.7);\n"
    "}\n"
    /* the water's slope at a place: waves along the wind and across it,
     * carried along its flow, and the rings where a fighter waded */
    "vec2 slope(vec2 at, vec2 still) {\n"
    "    vec2 s = vec2(0.0);\n"
    "    vec2 way = normalize(u_wind.xy + vec2(1e-4));\n"
    "    vec2 dirs[4] = vec2[4](way, vec2(-way.y, way.x),\n"
    "                           normalize(way + vec2(0.6, -0.3)),\n"
    "                           normalize(vec2(-0.4, 0.9) - way * 0.5));\n"
    "    float sizes[4] = float[4](900.0, 610.0, 330.0, 170.0);\n"
    "    for (int i = 0; i < 4; i++) {\n"
    "        float k = 6.2831853 / sizes[i];\n"
    "        float speed = sqrt(9.8 * 1000.0 / k) * 0.6;\n"
    "        float phase = k * (dot(dirs[i], at) - speed * u_clock);\n"
    "        float amp = sizes[i] * 0.018 * u_waves;\n"
    "        s += dirs[i] * cos(phase) * amp * k;\n"
    "    }\n"
    "    for (int i = 0; i < u_ripple_count; i++) {\n"
    "        vec4 r = u_ripples[i];\n"
    "        float age = u_clock - r.z;\n"
    "        if (age < 0.0 || age > 3.0) { continue; }\n"
    "        vec2 d = still - r.xy;\n"
    "        float apart = length(d) + 1e-3;\n"
    "        float ring = age * 420.0;\n"
    "        float off = apart - ring;\n"
    "        float fall = exp(-age * 1.4) * exp(-off * off / 9000.0) * r.w;\n"
    "        s += d / apart * cos(off * 0.06) * fall * 0.35;\n"
    "    }\n"
    "    return s;\n"
    "}\n"
    /* the rain's rings: a drop now and then in each square of 240 units,
     * stateless, its ring running out and fading; the four squares
     * nearest a place are the rings that reach it */
    "vec2 rain_rings(vec2 at) {\n"
    "    vec2 s = vec2(0.0);\n"
    "    vec2 cell = floor(at / 240.0 - 0.5);\n"
    "    for (int i = 0; i <= 1; i++) {\n"
    "        for (int j = 0; j <= 1; j++) {\n"
    "            vec2 c = cell + vec2(float(i), float(j));\n"
    "            float h1 = w_hash(c);\n"
    "            float h2 = w_hash(c + vec2(17.0, 3.0));\n"
    "            float h3 = w_hash(c + vec2(5.0, 41.0));\n"
    "            float period = mix(0.5, 1.2, h3) / max(u_rain, 0.1);\n"
    "            float age = fract(u_clock / period + h1) * period;\n"
    "            vec2 drop = (c + vec2(h1, h2)) * 240.0;\n"
    "            vec2 d = at - drop;\n"
    "            float apart = length(d) + 1e-3;\n"
    "            float off = apart - age * 260.0;\n"
    "            float fall = exp(-age * 2.6) * exp(-off * off / 260.0);\n"
    "            s += d / apart * sin(off * 0.3) * fall * 0.9;\n"
    "        }\n"
    "    }\n"
    "    return s;\n"
    "}\n"
    "void main() {\n"
    "    vec4 m = texture(u_map, (v_place.xz - u_map_box.xy) * u_map_box.zw);\n"
    "    float mask = u_mask_on != 0 ? smoothstep(0.3, 0.7, m.g) : 1.0;\n"
    "    float wet = 0.0;\n"
    /* puddles: where the ground dips, as a noise of the place says; about
     * them the ground darkened, wet */
    "    if (u_puddles > 0.0) {\n"
    "        float n = w_fbm(v_place.xz / 1100.0 + vec2(3.7, 1.3));\n"
    "        float th = mix(0.78, 0.30, u_puddles);\n"
    "        wet = smoothstep(th - 0.14, th - 0.02, n);\n"
    "        mask *= smoothstep(th - 0.005, th + 0.02, n);\n"
    "    }\n"
    "    if (mask < 0.004 && wet < 0.004) { discard; }\n"
    "    if (mask < 0.5 && u_puddles > 0.0) {\n"
    "        if (u_pass == 1) { discard; }\n"
    "        o_color = vec4(0.0, 0.0, 0.0, wet * 0.32);\n"
    "        gl_FragDepth = clamp(v_depth / u_depth, 0.0, 1.0);\n"
    "        return;\n"
    "    }\n"
    "    float deep = m.r;\n"
    "    float shore = m.b;\n"
    /* the post's code wants nothing else where there is no foam: a
     * puddle's or a still water's second pass is cheap */
    "    if (u_pass == 1 && u_foam <= 0.0) {\n"
    "        float shine = u_reflect * mask;\n"
    "        if (shine < 0.02) { discard; }\n"
    "        o_color = vec4(0.0, 0.0, 0.0, 0.6 + 0.25 * shine);\n"
    "        gl_FragDepth = clamp(v_depth / u_depth, 0.0, 1.0);\n"
    "        return;\n"
    "    }\n"
    "    vec2 at = v_place.xz - u_flow.xy * u_flow.z * u_clock;\n"
    "    vec2 s = u_waves > 0.0 ? slope(at, v_place.xz) : vec2(0.0);\n"
    "    if (u_rain > 0.0) { s += rain_rings(v_place.xz); }\n"
    /* the flow's own streaks along it, so a stream is seen to run */
    "    if (u_flow.z > 0.0) {\n"
    "        vec2 across = vec2(-u_flow.y, u_flow.x);\n"
    "        float a = dot(at, u_flow.xy) / 260.0;\n"
    "        float b = dot(v_place.xz, across) / 70.0;\n"
    "        s += across * (w_noise(vec2(a, b)) - 0.5) * 0.35;\n"
    "    }\n"
    /* far off the waves are smaller than a pixel: their slope evened
     * out, so a sea far away is a sheen and not a ripple of sand */
    /* and broken up by a noise of their own, so they are not a lattice */
    "    if (u_waves > 0.0) {\n"
    "        vec2 e = vec2(37.0, 0.0);\n"
    "        vec2 q = at / 520.0 + vec2(u_clock * 0.09, -u_clock * 0.06);\n"
    "        s += vec2(w_fbm(q + e.xy / 520.0) - w_fbm(q - e.xy / 520.0),\n"
    "                  w_fbm(q + e.yx / 520.0) - w_fbm(q - e.yx / 520.0))\n"
    "             * 3.2 * u_waves;\n"
    "    }\n"
    "    s *= 1.0 / (1.0 + v_depth / 9000.0);\n"
    /* up is -y */
    "    vec3 n = normalize(vec3(-s.x, -1.0, -s.y));\n"
    "    vec3 from_eye = normalize(v_place - u_eye);\n"
    "    vec3 r = reflect(from_eye, n);\n"
    "    float up = clamp(-r.y, 0.0, 1.0);\n"
    /* the sky it mirrors, coloured a little by the water's own */
    "    vec3 hue = u_shallow / max(max(u_shallow.r, u_shallow.g),\n"
    "                               max(u_shallow.b, 1e-3));\n"
    "    vec3 sky = mix(u_sky_low, u_sky_high, pow(up, 0.55)) * 255.0\n"
    "             * mix(vec3(1.0), hue, 0.7) * u_sky_amount;\n"
    "    vec3 base;\n"
    "    vec3 lit = dress_light(v_place, vec3(0.0, -1.0, 0.0), base);\n"
    "    vec3 own = mix(u_shallow, u_water, smoothstep(0.0, 0.7, deep));\n"
    /* its own colour lit by how bright the light is and not by its hue:
     * a sea under a sunset's orange stays a sea's colour */
    "    const vec3 luma = vec3(0.30, 0.59, 0.11);\n"
    "    vec3 body = dress_shade(own, vec3(dot(base, luma)),\n"
    "                            vec3(dot(base, luma)) + (lit - base));\n"
    "    float facing = clamp(dot(-from_eye, n), 0.0, 1.0);\n"
    "    float fresnel = 0.03 + 0.97 * pow(1.0 - facing, 4.0);\n"
    "    vec3 to_sun = normalize(vec3(u_light[0][0], u_light[1][0],\n"
    "                                 u_light[2][0]) + vec3(1e-5));\n"
    "    float seen = u_sun_on != 0 ? sun_visible(v_place, vec3(0.0, -1.0, 0.0))\n"
    "                               : 1.0;\n"
    "    vec3 sun = u_color[0] * 256.0;\n"
    /* the glint widened and dimmed with distance, its light kept: a
     * pixel far off holds many waves, and a sharp glint there was a
     * scatter of single white pixels across the sea and the stream */
    "    float sharp = mix(180.0, 28.0, smoothstep(1500.0, 12000.0, v_depth));\n"
    "    float facing_sun = max(dot(r, to_sun), 0.0);\n"
    "    float glint = pow(facing_sun, sharp) * 1.4 * (sharp + 8.0) / 188.0\n"
    "                + pow(facing_sun, 40.0) * 0.10;\n"
    /* never all mirror: the water's own colour shows even far off, so it
     * reads as water and not as the sky's colour laid on the ground */
    "    vec3 color = mix(body, sky, min(fresnel, 0.62)) + sun * glint * seen;\n"
    "    if (u_lights_count != 0) {\n"
    "        color += lights_add(v_place, n) * (0.35 + fresnel);\n"
    "    }\n"
    /* foam: a band along the shore lapping in and out, and caps where the
     * waves run high */
    "    float foam = 0.0;\n"
    "    if (u_foam > 0.0) {\n"
    "        float lap = 0.5 + 0.5 * sin(shore * 9.0 - u_clock * 1.7\n"
    "                                    + w_noise(at / 420.0) * 4.0);\n"
    "        float band = smoothstep(0.45, 1.0, shore) * (0.45 + 0.55 * lap);\n"
    "        float grain = w_fbm(at / 70.0 + vec2(u_clock * 0.21, 0.0));\n"
    "        foam = band * smoothstep(0.30, 0.62, grain + band * 0.45);\n"
    "        float caps = smoothstep(0.70, 0.86, w_fbm(at / 300.0\n"
    "                     + vec2(u_clock * 0.07, -u_clock * 0.05)))\n"
    "                   * smoothstep(1.0, 2.2, u_waves) * smoothstep(0.4, 0.75, grain);\n"
    "        foam = clamp(max(foam, caps * 0.8) * u_foam, 0.0, 1.0);\n"
    "    }\n"
    "    vec3 white = dress_shade(vec3(0.85, 0.89, 0.92), base, lit);\n"
    "    color = mix(color, white, foam);\n"
    "    color = mix(color, u_fog_color.rgb * 255.0, dress_fog(v_depth) * 0.35);\n"
    "    float clear = u_clarity * (1.0 - 0.6 * smoothstep(0.0, 0.6, deep));\n"
    "    float alpha = clamp(mix(1.0 - clear, 1.0, fresnel) + glint + foam, 0.0, 1.0);\n"
    "    gl_FragDepth = clamp(v_depth / u_depth, 0.0, 1.0);\n"
    /* the post's code (gl_post.h): this pixel is a floor that reflects
     * this much, so that the stage and the fighters are mirrored in it */
    "    if (u_pass == 1) {\n"
    "        float shine = u_reflect * (1.0 - foam) * mask;\n"
    "        if (shine < 0.02) { discard; }\n"
    "        o_color = vec4(0.0, 0.0, 0.0, 0.6 + 0.25 * shine);\n"
    "        return;\n"
    "    }\n"
    "    o_color = vec4(clamp(color, 0.0, 255.0) / 255.0, alpha * mask);\n"
    "}\n";

/* The particles: quads facing the camera. Over an area each is worked out
 * from its number and the clock alone; the dust from its own event. The
 * kinds are PORT_PARTICLES_..., and two of the program's own: 20 the
 * rain's splashes on the ground, 21 the motes in a shaft of light. A gull
 * (11) is no quad but GULL_VERTICES of its own shape, in the world. */
static const char g_dress_particles_vertex[] =
    "#version 330 core\n"
    "layout(location = 0) in vec4 a_at;\n"  /* the dust's: x y z, begun */
    "layout(location = 1) in vec4 a_way;\n" /* a second's move, its size */
    "layout(location = 2) in vec4 a_color;\n" DRESS_COMMON
    "uniform int u_kind;\n"
    "uniform vec4 u_area;\n" /* x0 z0 x1 z1 */
    "uniform float u_size;\n"
    "uniform vec3 u_tint;\n"
    "uniform float u_ground;\n"
    "uniform float u_top;\n"
    "uniform vec4 u_flames[5];\n"
    "uniform int u_flame_count;\n"
    "uniform float u_glow;\n"
    "uniform vec3 u_beam_o;\n" /* a shaft's box (DressBeam) */
    "uniform vec3 u_beam_u;\n"
    "uniform vec3 u_beam_v;\n"
    "uniform vec3 u_beam_d;\n"
    "uniform float u_beam_floor;\n"
    "uniform vec3 u_beam_color;\n"
    "out vec3 v_place;\n"
    "out float v_depth;\n"
    "out vec2 v_corner;\n"
    "out vec4 v_color;\n"
    "out float v_glow;\n"
    "void hide() { gl_Position = vec4(2.0, 2.0, 2.0, 1.0); }\n"
    "void main() {\n"
    "    const vec2 quad[6] = vec2[6](vec2(-1.0, -1.0), vec2(1.0, -1.0),\n"
    "        vec2(1.0, 1.0), vec2(-1.0, -1.0), vec2(1.0, 1.0), vec2(-1.0, 1.0));\n"
    "    vec2 q = quad[gl_VertexID % 6];\n"
    "    uint s = uint(gl_InstanceID) * 2654435761u + uint(u_kind) * 97u;\n"
    "    vec3 at;\n"
    "    float size = u_size * mix(0.7, 1.3, dress_random(s, 9u));\n"
    "    float alpha = 1.0;\n"
    "    float spin = 0.0;\n"
    "    float squash = 1.0;\n"
    "    vec3 streak = vec3(0.0);\n" /* a streak's way and length */
    "    vec3 placed = vec3(0.0);\n" /* a gull's corner, in the world */
    "    bool is_placed = false;\n"
    "    v_glow = 0.0;\n"
    "    vec3 tint = u_tint;\n"
    "    vec2 drift = u_wind.xy * u_wind.z;\n"
    "    vec2 at_xz = mix(u_area.xy, u_area.zw,\n"
    "                     vec2(dress_random(s, 1u), dress_random(s, 2u)));\n"
    "    float wob = dress_random(s, 4u) * 6.2831853;\n"
    "    if (u_kind == 0) {\n"
    /* dust: from its event, slowing, rising a little, fading */
    "        float age = u_clock - a_at.w;\n"
    "        float life = a_color.a * 25.5;\n"
    "        if (age < 0.0 || age > life) { hide(); return; }\n"
    "        float slow = (1.0 - exp(-age * 2.2)) / 2.2;\n"
    "        at = a_at.xyz + a_way.xyz * slow + vec3(drift.x, 0.0, drift.y) * age * 60.0;\n"
    "        size = a_way.w * (1.0 + age * 1.6) * u_glow;\n"
    "        alpha = 0.8 * (1.0 - age / life) * smoothstep(0.0, 0.12, age);\n"
    "        tint = a_color.rgb;\n"
    "    } else if (u_kind == 2 || (u_kind == 7 && u_flame_count > 0)) {\n"
    /* embers: rising from a flame, wandering, cooling; smoke: rising
     * slowly from it, spreading and thinning, blown by the wind */
    "        int flame = int(dress_random(s, 1u) * float(max(u_flame_count, 1)));\n"
    "        vec4 f = u_flames[min(flame, 4)];\n"
    "        if (u_kind == 2) {\n"
    "            float life = mix(1.4, 3.2, dress_random(s, 2u));\n"
    "            float age = fract(u_clock / life + dress_random(s, 3u)) * life;\n"
    "            at = f.xyz + vec3(sin(u_clock * 2.3 + wob) * 60.0 * age\n"
    "                              + (dress_random(s, 5u) - 0.5) * 160.0,\n"
    "                              -age * mix(260.0, 520.0, dress_random(s, 6u)),\n"
    "                              cos(u_clock * 1.9 + wob) * 60.0 * age\n"
    "                              + (dress_random(s, 7u) - 0.5) * 160.0)\n"
    "               + vec3(drift.x, 0.0, drift.y) * age * 120.0;\n"
    "            alpha = (1.0 - age / life) * (0.75 + 0.25 * sin(u_clock * 17.0 + wob));\n"
    "            v_glow = 1.0;\n"
    "            size *= 3.0;\n" /* the core and its glow about it */
    "            tint = mix(u_tint, vec3(1.0, 0.25, 0.05), age / life);\n"
    "            if (u_flame_count == 0) { alpha = 0.0; }\n"
    "        } else {\n"
    "            float life = mix(4.0, 7.0, dress_random(s, 2u));\n"
    "            float age = fract(u_clock / life + dress_random(s, 3u)) * life;\n"
    "            float k = age / life;\n"
    "            at = f.xyz + vec3((dress_random(s, 5u) - 0.5) * 40.0, -40.0, 0.0)\n"
    "               + vec3(sin(u_clock * 0.7 + wob) * 220.0 * k,\n"
    "                      -age * mix(110.0, 180.0, dress_random(s, 6u)),\n"
    "                      cos(u_clock * 0.5 + wob) * 220.0 * k)\n"
    "               + vec3(drift.x, 0.0, drift.y) * age * 70.0 * (0.3 + k);\n"
    "            size *= 1.0 + k * 5.0;\n"
    "            alpha = 0.30 * u_glow * smoothstep(0.0, 0.08, k) * pow(1.0 - k, 1.5);\n"
    "            spin = wob + u_clock * 0.25;\n"
    "        }\n"
    "    } else if (u_kind == 6) {\n"
    /* rain: streaks falling from `top` to the ground, slanted by the wind */
    "        float fall = mix(5200.0, 6400.0, dress_random(s, 5u));\n"
    "        float life = u_top / fall;\n"
    "        float age = fract(u_clock / life + dress_random(s, 3u)) * life;\n"
    "        vec3 vel = vec3(drift.x * 1100.0, fall, drift.y * 1100.0);\n"
    "        at = vec3(at_xz.x, u_ground - u_top, at_xz.y) + vel * age;\n"
    "        streak = normalize(vel) * length(vel) * 0.026;\n"
    "        alpha = 0.55 * u_glow;\n"
    "    } else if (u_kind == 20) {\n"
    /* a drop's splash: a small crown thrown up where it lands */
    "        float period = mix(0.35, 0.9, dress_random(s, 3u));\n"
    "        float age = fract(u_clock / period + dress_random(s, 5u)) * period;\n"
    "        float k = age / 0.2;\n"
    "        if (k > 1.0) { hide(); return; }\n"
    "        size = u_size * mix(0.5, 1.0, k);\n"
    "        at = vec3(at_xz.x, u_ground - size * 0.5, at_xz.y);\n"
    "        alpha = 0.75 * (1.0 - k) * u_glow;\n"
    "    } else if (u_kind == 7) {\n"
    /* smoke over an area, from the ground */
    "        float life = mix(5.0, 8.0, dress_random(s, 2u));\n"
    "        float age = fract(u_clock / life + dress_random(s, 3u)) * life;\n"
    "        float k = age / life;\n"
    "        at = vec3(at_xz.x, u_ground - age * 140.0, at_xz.y)\n"
    "           + vec3(drift.x, 0.0, drift.y) * age * 90.0;\n"
    "        size *= 1.0 + k * 4.0;\n"
    "        alpha = 0.25 * u_glow * smoothstep(0.0, 0.1, k) * (1.0 - k);\n"
    "        spin = wob + u_clock * 0.2;\n"
    "    } else if (u_kind == 8) {\n"
    /* motes: hanging in the air, drifting slowly, seen where a light
     * falls on them */
    "        at = vec3(at_xz.x, u_ground - mix(60.0, u_top, dress_random(s, 3u)),\n"
    "                  at_xz.y)\n"
    "           + vec3(sin(u_clock * 0.13 + wob) * 140.0,\n"
    "                  sin(u_clock * 0.21 + wob * 1.3) * 70.0,\n"
    "                  cos(u_clock * 0.11 + wob) * 140.0);\n"
    "        alpha = u_glow * (0.6 + 0.4 * sin(u_clock * mix(1.0, 2.6,\n"
    "                                          dress_random(s, 5u)) + wob));\n"
    "        v_glow = 2.0;\n"
    "    } else if (u_kind == 21) {\n"
    /* a shaft's motes: inside its box, brightest by the opening */
    "        float a = dress_random(s, 1u) * 2.0 - 1.0;\n"
    "        float b = dress_random(s, 2u) * 2.0 - 1.0;\n"
    "        float c = pow(dress_random(s, 3u), 1.4);\n"
    "        at = u_beam_o + a * u_beam_u + b * u_beam_v + c * u_beam_d\n"
    "           + vec3(sin(u_clock * 0.17 + wob) * 90.0,\n"
    "                  sin(u_clock * 0.23 + wob * 1.7) * 60.0,\n"
    "                  cos(u_clock * 0.13 + wob) * 90.0);\n"
    "        float edge = (1.0 - smoothstep(0.6, 1.0, abs(a)))\n"
    "                   * (1.0 - smoothstep(0.6, 1.0, abs(b)));\n"
    "        float twinkle = 0.5 + 0.5 * sin(u_clock * mix(1.3, 3.1,\n"
    "                                        dress_random(s, 5u)) + wob);\n"
    "        alpha = edge * pow(1.0 - c, 1.2) * twinkle * u_glow;\n"
    "        if (at.y > u_beam_floor - 10.0) { alpha = 0.0; }\n"
    "        tint = u_beam_color / 255.0;\n"
    "        v_glow = 3.0;\n"
    "    } else if (u_kind == 9) {\n"
    /* spray: thrown up in bursts where the waves break against the
     * area, a burst of a group of 24 at once, falling back */
    "        uint g = uint(gl_InstanceID / 24) * 2246822519u + 13u;\n"
    "        vec2 base = mix(u_area.xy, u_area.zw,\n"
    "                        vec2(dress_random(g, 1u), dress_random(g, 2u)));\n"
    "        float period = mix(2.4, 4.2, dress_random(g, 3u));\n"
    "        float t = fract(u_clock / period + dress_random(g, 4u)) * period;\n"
    "        float life = mix(0.9, 1.4, dress_random(s, 6u));\n"
    "        if (t > life) { hide(); return; }\n"
    "        vec3 v0 = vec3((dress_random(s, 5u) - 0.5) * 700.0,\n"
    "                       -mix(800.0, 1900.0, dress_random(s, 7u)),\n"
    "                       (dress_random(s, 8u) - 0.5) * 700.0);\n"
    "        at = vec3(base.x + (dress_random(s, 1u) - 0.5) * 500.0, u_ground,\n"
    "                  base.y + (dress_random(s, 2u) - 0.5) * 500.0)\n"
    "           + v0 * t + vec3(0.0, 1100.0 * t * t, 0.0)\n"
    "           + vec3(drift.x, 0.0, drift.y) * t * 400.0;\n"
    "        size *= 1.0 + 2.5 * t / life;\n"
    "        alpha = 0.6 * u_glow * (1.0 - t / life) * smoothstep(0.0, 0.08, t);\n"
    "        if (at.y > u_ground) { alpha = 0.0; }\n"
    "    } else if (u_kind == 11) {\n"
    /* a gull: circling a place of the area at its own height and pace, some
     * clockwise, banked into the turn; flapping a few seconds and gliding
     * the rest, its wings an M seen from ahead */
    "        float radius = mix(1600.0, 4200.0, dress_random(s, 3u));\n"
    "        float way = dress_random(s, 5u) < 0.5 ? -1.0 : 1.0;\n"
    "        float pace = mix(650.0, 1000.0, dress_random(s, 6u)) / radius;\n"
    "        float turn = wob + way * pace * u_clock;\n"
    "        vec3 middle = vec3(at_xz.x, u_ground - mix(0.45, 1.0, dress_random(s, 7u)) * u_top,\n"
    "                           at_xz.y);\n"
    "        at = middle + vec3(cos(turn), 0.0, sin(turn)) * radius\n"
    "           + vec3(0.0, sin(u_clock * 0.37 + wob) * 160.0, 0.0);\n"
    "        vec3 ahead = way * vec3(-sin(turn), 0.0, cos(turn));\n"
    "        vec3 inward = -vec3(cos(turn), 0.0, sin(turn));\n"
    "        const vec3 UP = vec3(0.0, -1.0, 0.0);\n"
    "        float bank = 0.35;\n"
    "        vec3 up = normalize(UP * cos(bank) + inward * sin(bank));\n"
    "        vec3 side = normalize(cross(ahead, up));\n"
    "        float cycle = mix(5.0, 9.0, dress_random(s, 8u));\n"
    "        float in_cycle = fract(u_clock / cycle + dress_random(s, 9u)) * cycle;\n"
    "        float flapping = smoothstep(0.0, 0.3, in_cycle)\n"
    "                       * (1.0 - smoothstep(2.2, 2.6, in_cycle));\n"
    "        float flap = sin(u_clock * 7.5 + wob) * 0.65 * flapping;\n"
    "        float inner = 0.18 + flap;\n"
    "        float outer = inner - 0.45 - 0.25 * flapping * sin(u_clock * 7.5 + wob + 0.8);\n"
    "        int v = gl_VertexID % 24;\n"
    "        int part = v / 3;\n"
    "        int k = v % 3;\n"
    "        float m = part >= 5 ? -1.0 : 1.0;\n" /* the left wing, mirrored */
    "        int wing = part >= 5 ? part - 3 : part;\n"
    "        vec2 elbow = vec2(0.5 * cos(inner), 0.5 * sin(inner));\n"
    "        vec2 tip = elbow + vec2(0.5 * cos(outer), 0.5 * sin(outer));\n"
    "        vec3 c;\n"
    "        float shade = 1.0;\n"
    "        if (part == 0) {\n"
    /* the body twisted about its length, so that it has some width seen
     * from the side as from below */
    "            c = k == 0 ? vec3(0.0, 0.0, 0.55)\n"
    "                       : vec3(k == 1 ? -0.09 : 0.09, k == 1 ? 0.06 : -0.06, -0.35);\n"
    "        } else if (part == 1) {\n"
    "            c = k == 0 ? vec3(0.0, 0.0, -0.3) : vec3(k == 1 ? -0.13 : 0.13, 0.0, -0.62);\n"
    "            shade = 0.9;\n"
    "        } else if (wing == 2 || wing == 3) {\n"
    /* the inner wing: from the body to the elbow, a quad of two */
    "            int q4 = wing == 2 ? (k == 0 ? 0 : k == 1 ? 1 : 2) : (k == 0 ? 0 : k == 1 ? 2 : 3);\n"
    "            c = q4 == 0 ? vec3(0.06, 0.0, 0.24) : q4 == 1 ? vec3(0.06, 0.0, -0.16)\n"
    "              : q4 == 2 ? vec3(elbow.x + 0.06, elbow.y, -0.06) : vec3(elbow.x + 0.06, elbow.y, 0.16);\n"
    "        } else {\n"
    /* the outer wing to its tip, darker */
    "            c = k == 0 ? vec3(elbow.x + 0.06, elbow.y, 0.16)\n"
    "              : k == 1 ? vec3(elbow.x + 0.06, elbow.y, -0.06) : vec3(tip.x + 0.06, tip.y, -0.2);\n"
    "            shade = k == 2 ? 0.35 : 0.85;\n"
    "        }\n"
    "        c.x *= m;\n"
    "        placed = at + (side * c.x + up * c.y + ahead * c.z) * size;\n"
    "        is_placed = true;\n"
    "        tint *= shade;\n"
    "        size = 0.0;\n"
    "    } else {\n"
    /* over an area: falling (leaves, snow, petals) or hovering (fireflies) */
    "        if (u_kind == 5) {\n"
    "            float y = u_ground - mix(80.0, u_top, dress_random(s, 3u));\n"
    "            at = vec3(at_xz.x + sin(u_clock * 0.37 + wob) * 260.0,\n"
    "                      y + sin(u_clock * 0.71 + wob * 1.7) * 90.0,\n"
    "                      at_xz.y + cos(u_clock * 0.29 + wob) * 260.0);\n"
    "            float blink = sin(u_clock * mix(0.9, 1.7, dress_random(s, 5u)) + wob);\n"
    "            alpha = smoothstep(0.2, 0.9, blink);\n"
    "            v_glow = 1.0;\n"
    "            size *= 3.0;\n"
    "        } else {\n"
    "            float fall = u_kind == 3 ? 160.0 : u_kind == 1 ? 210.0 : 170.0;\n"
    "            fall *= mix(0.7, 1.3, dress_random(s, 5u));\n"
    "            float life = u_top / fall;\n"
    "            float age = fract(u_clock / life + dress_random(s, 3u)) * life;\n"
    "            float sway = u_kind == 3 ? 40.0 : 140.0;\n"
    "            at = vec3(at_xz.x + sin(u_clock * 1.3 + wob) * sway,\n"
    "                      u_ground - u_top + age * fall,\n"
    "                      at_xz.y + cos(u_clock * 1.1 + wob) * sway)\n"
    "               + vec3(drift.x, 0.0, drift.y) * age * 90.0;\n"
    "            alpha = smoothstep(0.0, 0.4, age) * smoothstep(life, life - 0.6, age);\n"
    "            spin = u_clock * mix(1.5, 4.0, dress_random(s, 6u)) + wob;\n"
    "            tint *= mix(0.8, 1.15, dress_random(s, 7u));\n"
    "        }\n"
    "    }\n"
    "    vec3 p;\n"
    "    if (is_placed) {\n"
    "        p = placed;\n"
    "        q = vec2(0.0);\n"
    "    } else if (u_kind == 6) {\n"
    /* a streak: along its fall, across the line of sight */
    "        vec3 along = normalize(streak);\n"
    "        vec3 side = normalize(cross(along, at - u_camera));\n"
    "        p = at + side * q.x * size + along * q.y * length(streak);\n"
    "    } else {\n"
    "        vec2 turned = vec2(cos(spin) * q.x - sin(spin) * q.y,\n"
    "                           sin(spin) * q.x + cos(spin) * q.y);\n"
    "        if (u_kind == 1 || u_kind == 4) { squash = 0.55; }\n"
    "        p = at + u_right * turned.x * size + u_down * turned.y * size * squash;\n"
    "    }\n"
    "    v_place = p;\n"
    "    v_corner = q;\n"
    "    v_color = vec4(tint, alpha);\n"
    "    gl_Position = dress_project(p, v_depth);\n"
    "}\n";

static const char g_dress_particles_fragment[] =
    "#version 430 core\n" DRESS_FRAGMENT_COMMON "uniform int u_kind;\n"
    "in vec3 v_place;\n"
    "in float v_depth;\n"
    "in vec2 v_corner;\n"
    "in vec4 v_color;\n"
    "in float v_glow;\n"
    "layout(location = 0) out vec4 o_color;\n"
    "void main() {\n"
    "    float r = length(v_corner);\n"
    "    float shape;\n"
    "    if (u_kind == 1 || u_kind == 4) {\n"
    "        float w = 0.6 * (1.0 - v_corner.y * v_corner.y);\n"
    "        shape = abs(v_corner.x) < w ? 1.0 : 0.0;\n"
    "    } else if (u_kind == 0) {\n"
    "        shape = (1.0 - smoothstep(0.2, 1.0, r));\n"
    "    } else if (u_kind == 6) {\n"
    "        shape = (1.0 - abs(v_corner.x)) * smoothstep(1.0, 0.2, abs(v_corner.y));\n"
    "    } else if (u_kind == 20) {\n"
    /* a crown: a ring's upper half and a few drops above it */
    "        vec2 c = v_corner * vec2(1.0, 2.0);\n"
    "        float ring = 1.0 - smoothstep(0.0, 0.25, abs(length(c) - 0.75));\n"
    "        shape = v_corner.y < 0.1 ? ring : 0.0;\n"
    "    } else if (u_kind == 7 || u_kind == 9) {\n"
    "        shape = 1.0 - smoothstep(0.0, 1.0, r);\n"
    "        shape *= shape;\n"
    "    } else if (v_glow > 0.5 && (u_kind == 2 || u_kind == 5)) {\n"
    /* a glowing core, and its glow about it: the bloom of an ember */
    "        shape = (1.0 - smoothstep(0.12, 0.3, r)) + 0.35 * exp(-r * r * 9.0);\n"
    "    } else {\n"
    "        shape = 1.0 - smoothstep(0.45, 1.0, r);\n"
    "    }\n"
    "    float alpha = v_color.a * shape;\n"
    "    if (alpha < 0.004) { discard; }\n"
    "    vec3 color;\n"
    "    vec3 base;\n"
    "    if (v_glow > 2.5) {\n"
    /* a shaft's mote: its light's colour */
    "        color = v_color.rgb * 255.0 * 0.9;\n"
    "    } else if (v_glow > 1.5) {\n"
    /* a mote: the light the stage's lights add at it, and a little of
     * its own */
    "        vec3 lit = dress_light(v_place, normalize(u_eye - v_place), base);\n"
    "        vec3 added = u_lights_count != 0\n"
    "            ? lights_add_wrapped(v_place, normalize(u_eye - v_place), 1.0)\n"
    "            : vec3(0.0);\n"
    "        color = v_color.rgb * (added * 1.6 + base * 0.22);\n"
    "    } else if (v_glow > 0.5) {\n"
    "        color = v_color.rgb * 255.0 * (1.0 + 1.5 * (1.0 - smoothstep(0.0, 0.3, r)));\n"
    "    } else if (u_kind == 6 || u_kind == 20) {\n"
    /* the rain: thousands of thin streaks, lit by the stage's light
     * alone, with no look into the sun's maps or the lights' list */
    "        vec3 ir = max(u_light * vec3(0.0, -1.0, 0.0), vec3(0.0)) * 4096.0;\n"
    "        base = clamp(u_back + (u_color * ir) / 16.0, 0.0, 255.0);\n"
    "        color = dress_shade(v_color.rgb, base, base);\n"
    "    } else {\n"
    "        vec3 lit = dress_light(v_place, normalize(u_eye - v_place), base);\n"
    "        color = dress_shade(v_color.rgb, base, max(lit, base));\n"
    "    }\n"
    "    color = mix(color, u_fog_color.rgb * 255.0, dress_fog(v_depth));\n"
    "    o_color = vec4(clamp(color, 0.0, 255.0) / 255.0, alpha);\n"
    /* tested in the ground's own depth, the world's units over the
     * mesh's range (as the water): the card's own is another scale */
    "    gl_FragDepth = clamp(v_depth / u_depth, 0.0, 1.0);\n"
    "}\n";

/* A shaft of light: the box of a DressBeam, each of its faces, and in the
 * fragment the light gathered along the line of sight through it, up to
 * the floor, with the dust in it stirring. */
static const char g_dress_shaft_vertex[] =
    "#version 330 core\n" DRESS_COMMON "uniform vec3 u_beam_o;\n"
    "uniform vec3 u_beam_u;\n"
    "uniform vec3 u_beam_v;\n"
    "uniform vec3 u_beam_d;\n"
    "out vec3 v_place;\n"
    "out float v_depth;\n"
    "void main() {\n"
    "    const int corner[36] = int[36](0, 4, 6, 0, 6, 2, 1, 3, 7, 1, 7, 5,\n"
    "        0, 1, 5, 0, 5, 4, 2, 6, 7, 2, 7, 3, 0, 2, 3, 0, 3, 1,\n"
    "        4, 5, 7, 4, 7, 6);\n"
    "    int c = corner[gl_VertexID % 36];\n"
    "    vec3 p = u_beam_o + ((c & 1) != 0 ? 1.0 : -1.0) * u_beam_u\n"
    "           + ((c & 2) != 0 ? 1.0 : -1.0) * u_beam_v\n"
    "           + ((c & 4) != 0 ? 1.0 : 0.0) * u_beam_d;\n"
    "    v_place = p;\n"
    "    gl_Position = dress_project(p, v_depth);\n"
    "}\n";

static const char g_dress_shaft_fragment[] =
    "#version 430 core\n" DRESS_FRAGMENT_COMMON "uniform float u_clock;\n"
    "uniform vec3 u_beam_o;\n"
    "uniform mat3 u_beam_inverse;\n"
    "uniform float u_beam_floor;\n"
    "uniform vec3 u_beam_color;\n" /* bytes of light a unit of thickness */
    /* the fighters' depth (gl_post.h, port_GlPostFighterDepthNow) */
    "uniform int u_fighter_on;\n"
    "uniform sampler2D u_fighter;\n"
    "uniform mat4 u_fighter_matrix;\n"
    "uniform vec2 u_fighter_a_b;\n"
    "in vec3 v_place;\n"
    "in float v_depth;\n"
    "layout(location = 0) out vec4 o_color;\n"
    /* how thick the light is at a point of the box (x and y across it, -1
     * to 1, z along it, 0 at the opening): soft at its sides, fading
     * along it */
    "float thick(vec3 l, vec3 w) {\n"
    "    float side = (1.0 - smoothstep(0.5, 1.0, abs(l.x)))\n"
    "               * (1.0 - smoothstep(0.5, 1.0, abs(l.y)));\n"
    "    float dust = 0.75 + 0.25 * sin(w.x * 0.0031 + u_clock * 0.31)\n"
    "                      * sin(w.z * 0.0027 - u_clock * 0.23)\n"
    "                      * sin(w.y * 0.0041 + u_clock * 0.17);\n"
    /* the opening's lattice: the light in several blades across it */
    "    float bars = 0.30 + 0.70 * pow(0.5 + 0.5 * sin(l.x * 8.5 + 1.1\n"
    "                                   + 0.6 * sin(l.y * 2.3)), 2.0);\n"
    "    return side * bars * pow(clamp(1.0 - l.z, 0.0, 1.0), 1.6) * dust;\n"
    "}\n"
    "void main() {\n"
    "    vec3 ray = v_place - u_eye;\n"
    "    vec3 lo = u_beam_inverse * (u_eye - u_beam_o);\n"
    "    vec3 ld = u_beam_inverse * ray;\n"
    "    vec3 inv = 1.0 / (ld + vec3(1e-7));\n"
    "    vec3 t1 = (vec3(-1.0, -1.0, 0.0) - lo) * inv;\n"
    "    vec3 t2 = (vec3(1.0) - lo) * inv;\n"
    "    vec3 tn = min(t1, t2);\n"
    "    vec3 tf = max(t1, t2);\n"
    "    float t0 = max(max(tn.x, tn.y), tn.z);\n"
    "    float te = min(min(tf.x, tf.y), tf.z);\n"
    /* this face is the first of the box seen: where the line of sight
     * enters it, or where it leaves it with the eye inside */
    "    if (t0 < 0.0) {\n"
    "        if (abs(te - 1.0) > 0.02) { discard; }\n"
    "        t0 = 0.0;\n"
    "        te = 1.0;\n"
    "    } else if (abs(t0 - 1.0) > 0.02) {\n"
    "        discard;\n"
    "    }\n"
    /* not below the floor (y runs down) */
    "    if (ray.y > 1e-4) {\n"
    "        te = min(te, (u_beam_floor - u_eye.y) / ray.y);\n"
    "    } else if (ray.y < -1e-4) {\n"
    "        t0 = max(t0, (u_beam_floor - u_eye.y) / ray.y);\n"
    "    } else if (u_eye.y > u_beam_floor) {\n"
    "        discard;\n"
    "    }\n"
    /* not behind a fighter: his depth where the line of sight meets him
     * (the view's depth runs along it, v_depth at this face) */
    "    if (u_fighter_on != 0) {\n"
    "        vec4 c = u_fighter_matrix * vec4(v_place, 1.0);\n"
    "        vec2 uv = c.xy / max(c.w, 1e-3) * 0.5 + 0.5;\n"
    "        if (c.w > 0.0 && uv == clamp(uv, 0.0, 1.0)) {\n"
    "            float d = texture(u_fighter, uv).r;\n"
    "            if (d < 1.0) {\n"
    "                float z = u_fighter_a_b.y / (2.0 * d - 1.0 - u_fighter_a_b.x);\n"
    "                te = min(te, z * u_depth / 262144.0 / max(v_depth, 1e-3));\n"
    "            }\n"
    "        }\n"
    "    }\n"
    "    if (te <= t0) { discard; }\n"
    "    float sum = 0.0;\n"
    "    for (int i = 0; i < 8; i++) {\n"
    "        float t = mix(t0, te, (float(i) + 0.5) / 8.0);\n"
    "        sum += thick(lo + ld * t, u_eye + ray * t);\n"
    "    }\n"
    "    float gathered = sum / 8.0 * (te - t0) * length(ray);\n"
    /* the light it scatters towards the eye, the more the thicker, up to
     * nine tenths of the light's own (a long look along a beam is not a white
     * wall) */
    "    vec3 color = u_beam_color * 0.9 * (1.0 - exp(-gathered / 900.0))\n"
    "               * (1.0 - dress_fog(v_depth));\n"
    "    o_color = vec4(clamp(color, 0.0, 255.0) / 255.0, 1.0);\n"
    "    gl_FragDepth = clamp(v_depth / u_depth, 0.0, 1.0);\n"
    "}\n";

/* The mist (`kind = mist`): the box of air over its area, from the ground
 * up to `top` over its highest, each of its faces; in the fragment the mist
 * gathered along the line of sight through it, up to the ground's or a
 * fighter's depth there, thick near the ground under each point (the map
 * of the ground's heights, port_DressGrowMist) and thinning with height,
 * in banks that drift with the wind. Drawn at the picture's end, with the
 * shafts (port_GlDressingDrawLate). */
static const char g_dress_mist_vertex[] =
    "#version 330 core\n" DRESS_COMMON "uniform vec4 u_area;\n"
    "uniform vec2 u_slab;\n" /* the box's top and bottom, y */
    "out vec3 v_place;\n"
    "out float v_depth;\n"
    "void main() {\n"
    "    const int corner[36] = int[36](0, 4, 6, 0, 6, 2, 1, 3, 7, 1, 7, 5,\n"
    "        0, 1, 5, 0, 5, 4, 2, 6, 7, 2, 7, 3, 0, 2, 3, 0, 3, 1,\n"
    "        4, 5, 7, 4, 7, 6);\n"
    "    int c = corner[gl_VertexID % 36];\n"
    "    vec3 p = vec3((c & 1) != 0 ? u_area.z : u_area.x,\n"
    "                  (c & 2) != 0 ? u_slab.y : u_slab.x,\n"
    "                  (c & 4) != 0 ? u_area.w : u_area.y);\n"
    "    v_place = p;\n"
    "    gl_Position = dress_project(p, v_depth);\n"

    "}\n";

/* The mist's fragment, both of its passes (port_DressDrawMist): MIST_PASS 1
 * gathers the mist along the line of sight at a pixel of a buffer of
 * MIST_SHRINK times fewer pixels each way, its colour times how much of it is
 * seen and how far the line ran (where it met the ground or a fighter);
 * MIST_PASS 2, at each of the picture's own pixels the box covers, takes it
 * from the four of that buffer about it, each as near as its line's end lies
 * to the pixel's own (so the mist of the ground behind a fighter is not
 * smeared over his edge), and mixes it over the picture.
 *
 * u_top is how high it lies over the ground, u_size a bank's size, u_glow
 * how thick, u_sky_low the time's horizon (0 to 1); u_map the heights of the
 * ground under the area (r, world y; the world's y runs down) over u_map_box
 * (x0 z0 and one over the width and depth it covers); u_scene the ground's
 * depth a pixel, the world's units along the view (gl.h, PortGlPicture's
 * ground_depth). m_thick is how thick the mist is at a point: banks of a
 * noise drifting with the wind (the tile made once, port_DressMakeNoise,
 * eight of its cells across), a slower one under them, thinning upwards
 * from the ground under the point, their tops ragged, and less towards the
 * area's edges; none outside the area, under the ground or over the highest
 * its top reaches (u_top times 1.3, where it falls to nought by 1.25 of
 * that), where the noise is not read. In main: the face is the first of the
 * box the line of sight meets (where it enters, or leaves with the eye
 * inside); the line ends at the ground or a fighter (the view's depth runs
 * along it: v_depth at this face, t of 1), and not right at the eye; six
 * steps along it, the first shifted by the pixel so that the steps' bands
 * become a fine grain; its light the stage's from above, the sun's through
 * it brighter looking towards the sun, far off the colour of the time's
 * horizon. Those steps are within the mist's own slab (u_mist_top down);
 * where the picture has lights the box reaches MIST_AIR higher (u_slab.x),
 * for the air about a lamp.
 *
 * The lamps (m_lamps, the first pass alone, at a sixteenth of the pixels):
 * each of the frame's lights whose reach the line of sight passes through
 * is gathered along the part of the line within its reach in LAMP_STEPS
 * steps spaced by the angle seen from the light (equiangular: closest
 * together where the line passes nearest it, where its light is the most),
 * shifted by the pixel; at each the mist's thickness and, about the light,
 * a thin air of its own that falls off as the fourth power of the distance
 * (its halo, over the mist's top too), times the light as the ground's
 * shader has it (its reach, its cone) brighter towards its core, times
 * how much of it is thrown towards the eye (forward, as a mist does), times
 * its shadow in the light's cube (the stage, the foliage, the fighters: the
 * shafts and shadows cut through the glow; not within a core's width of
 * the light, where its own basket or lantern would bar the glow with a
 * line), dimmed by half the mist the line passed through before it (the
 * six steps' thickness, summed up to there). Added over the mist's own
 * colour, so a lamp glows in the air even where no mist is seen. */
#define MIST_FRAGMENT_BODY                                                              \
    "uniform float u_clock;\n"                                                          \
    "uniform vec4 u_wind;\n"                                                            \
    "uniform vec4 u_area;\n"                                                            \
    "uniform vec2 u_slab;\n"                                                            \
    "uniform float u_top;\n"                                                            \
    "uniform float u_size;\n"                                                           \
    "uniform float u_glow;\n"                                                           \
    "uniform vec3 u_tint;\n"                                                            \
    "uniform vec3 u_sky_low;\n"                                                         \
    "uniform sampler2D u_map;\n"                                                        \
    "uniform vec4 u_map_box;\n"                                                         \
    "uniform sampler2D u_scene;\n"                                                      \
    "uniform sampler2D u_noise;\n"                                                      \
    "uniform int u_fighter_on;\n"                                                       \
    "uniform sampler2D u_fighter;\n"                                                    \
    "uniform mat4 u_fighter_matrix;\n"                                                  \
    "uniform vec2 u_fighter_a_b;\n"                                                     \
    "uniform sampler2D u_low;\n"                                                        \
    "uniform sampler2D u_low_end;\n"                                                    \
    "uniform float u_mist_top;\n"                                                       \
    "in vec3 v_place;\n"                                                                \
    "in float v_depth;\n"                                                               \
    "layout(location = 0) out vec4 o_color;\n"                                          \
    "#if MIST_PASS == 1\n"                                                              \
    "layout(location = 1) out float o_end;\n"                                           \
    "#endif\n"                                                                          \
    "float m_thick_air(vec3 p, float air) {\n"                                          \
    "    vec2 edge = min(p.xz - u_area.xy, u_area.zw - p.xz);\n"                        \
    "    if (min(edge.x, edge.y) <= 0.0) { return 0.0; }\n"                             \
    "    float inside = smoothstep(0.0, u_size * 0.8, min(edge.x, edge.y));\n"          \
    "    float ground = textureLod(u_map, (p.xz - u_map_box.xy) * u_map_box.zw,\n"      \
    "                              0.0).r;\n"                                           \
    "    float h = ground - p.y;\n"                                                     \
    "    if (h < -40.0) { return 0.0; }\n"                                              \
    "    float haze = air * inside * smoothstep(0.0, 400.0, p.y - u_slab.x);\n"         \
    "    if (h > u_top * 1.7) { return haze; }\n"                                       \
    "    vec2 drift = u_wind.xy * u_clock * (40.0 + 160.0 * u_wind.z);\n"               \
    "    vec2 q = (p.xz - drift) / u_size;\n"                                           \
    "    float n = textureLod(u_noise, q / 8.0, 0.0).r;\n"                              \
    "    float slow = textureLod(u_noise, (p.xz + drift * 0.4) / (u_size * 3.1)\n"      \
    "                                     / 8.0 + 0.37, 0.0).g;\n"                      \
    "    float banks = smoothstep(0.34, 0.70, n * 0.7 + slow * 0.45);\n"                \
    "    float top = u_top * (0.45 + 0.85 * n);\n"                                      \
    "    float rise = exp(-max(h, 0.0) / max(top * 0.45, 1.0))\n"                       \
    "               * (1.0 - smoothstep(top * 0.6, top * 1.25, h));\n"                  \
    "    return (0.12 + 0.88 * banks) * rise * inside + haze;\n"                        \
    "}\n"                                                                               \
    "float m_thick(vec3 p) { return m_thick_air(p, 0.0); }\n"                           \
    "#if MIST_PASS == 1\n"                                                              \
    "const float LAMP_CORE = " MIST_LAMP_CORE_TEXT ";\n"                                \
    "const float LAMP_HALO = " MIST_LAMP_HALO_TEXT ";\n"                                \
    "const float LAMP_AIR = " MIST_LAMP_AIR_TEXT ";\n"                                  \
    "const float LAMP_GAIN = " MIST_LAMP_GAIN_TEXT ";\n"                                \
    "const int LAMP_STEPS = " MIST_LAMP_STEPS_TEXT ";\n"                                \
    "vec3 m_lamps(vec3 dir, float s0, float s1, float m0, float dm, float ks[6],\n"     \
    "             float jitter) {\n"                                                    \
    "    vec3 sum = vec3(0.0);\n"                                                       \
    "    int count = min(abs(u_lights_count), " MIST_LAMPS_MOST_TEXT ");\n"             \
    "    for (int k = 0; k < count; k++) {\n"                                           \
    "        PortLight l = port_light[k];\n"                                            \
    "        vec3 rel = l.place.xyz - u_eye;\n"                                         \
    "        float r = l.place.w;\n"                                                    \
    "        float sc = dot(rel, dir);\n"                                               \
    "        float h2 = max(dot(rel, rel) - sc * sc, 0.0);\n"                           \
    "        if (h2 >= r * r) { continue; }\n"                                          \
    "        float half_chord = sqrt(r * r - h2);\n"                                    \
    "        float a = max(s0, sc - half_chord);\n"                                     \
    "        float b = min(s1, sc + half_chord);\n"                                     \
    "        if (b <= a) { continue; }\n"                                               \
    "        float h = sqrt(h2 + LAMP_CORE * LAMP_CORE);\n"                             \
    "        float ta = atan((a - sc) / h);\n"                                          \
    "        float tb = atan((b - sc) / h);\n"                                          \
    "        vec3 got = vec3(0.0);\n"                                                   \
    "        for (int i = 0; i < LAMP_STEPS; i++) {\n"                                  \
    "            float th = mix(ta, tb, (float(i) + jitter)\n"                          \
    "                                   / float(LAMP_STEPS));\n"                        \
    "            float s = sc + h * tan(th);\n"                                         \
    "            vec3 p = u_eye + dir * s;\n"                                           \
    "            vec3 to_light = l.place.xyz - p;\n"                                    \
    "            float d2 = dot(to_light, to_light);\n"                                 \
    "            float core2 = LAMP_CORE * LAMP_CORE;\n"                                \
    "            float core = core2 / (d2 + core2);\n"                                  \
    "            float kk = m_thick_air(p, LAMP_AIR * core * core);\n"                  \
    "            if (kk <= 0.0) { continue; }\n"                                        \
    "            float d = sqrt(d2);\n"                                                 \
    "            float near = d / r;\n"                                                 \
    "            float fall = clamp(1.0 - near * near, 0.0, 1.0);\n"                    \
    "            fall *= fall;\n"                                                       \
    "            vec3 ld = to_light / max(d, 1e-3);\n"                                  \
    "            if (l.color.w > 0.5) {\n"                                              \
    "                fall *= smoothstep(l.extra.x, l.aim.w, dot(-ld, l.aim.xyz));\n"    \
    "            }\n"                                                                   \
    "            if (fall <= 0.0) { continue; }\n"                                      \
    "            float c = dot(dir, ld);\n"                                             \
    "            float phase = 0.45 + 0.55 * 0.75 / pow(1.25 - c, 1.5);\n"              \
    "            float lit = fall * phase * (1.0 + LAMP_HALO * core);\n"                \
    "            if (l.extra.y >= 0.0 && lit > 0.01) {\n"                               \
    "                float shade = light_shadow(int(l.extra.y), -to_light, p, ld);\n"   \
    "                lit *= mix(1.0, shade, smoothstep(LAMP_CORE * 0.5,\n"              \
    "                                                  LAMP_CORE * 2.0, d));\n"         \
    "            }\n"                                                                   \
    "            float w = (tb - ta) * (h * h + (s - sc) * (s - sc)) / h;\n"            \
    "            float before = 0.0;\n"                                                 \
    "            for (int j = 0; j < 6; j++) {\n"                                       \
    "                before += ks[j] * clamp(s - m0 - float(j) * dm, 0.0, dm);\n"       \
    "            }\n"                                                                   \
    "            got += vec3(kk * lit * w * exp(-before * u_glow / 600.0 * 0.5));\n"    \
    "        }\n"                                                                       \
    "        sum += l.color.rgb * got / float(LAMP_STEPS);\n"                           \
    "    }\n"                                                                           \
    "    return sum;\n"                                                                 \
    "}\n"                                                                               \
    "#endif\n"                                                                          \
    "void main() {\n"                                                                   \
    "    vec3 ray = v_place - u_eye;\n"                                                 \
    "    vec3 lo = vec3(u_area.x, u_slab.x, u_area.y);\n"                               \
    "    vec3 hi = vec3(u_area.z, u_slab.y, u_area.w);\n"                               \
    "    vec3 inv = 1.0 / (ray + vec3(1e-7));\n"                                        \
    "    vec3 t1 = (lo - u_eye) * inv;\n"                                               \
    "    vec3 t2 = (hi - u_eye) * inv;\n"                                               \
    "    vec3 tn = min(t1, t2);\n"                                                      \
    "    vec3 tf = max(t1, t2);\n"                                                      \
    "    float t0 = max(max(tn.x, tn.y), tn.z);\n"                                      \
    "    float te = min(min(tf.x, tf.y), tf.z);\n"                                      \
    "    if (t0 < 0.0) {\n"                                                             \
    "        if (abs(te - 1.0) > 0.02) { discard; }\n"                                  \
    "        t0 = 0.0;\n"                                                               \
    "        te = 1.0;\n"                                                               \
    "    } else if (abs(t0 - 1.0) > 0.02) {\n"                                          \
    "        discard;\n"                                                                \
    "    }\n"                                                                           \
    "    ivec2 own = ivec2(gl_FragCoord.xy * float(MIST_SHRINK_HERE));\n"               \
    "    float z = texelFetch(u_scene, own, 0).r;\n"                                    \
    "    if (z > 0.0) { te = min(te, z * u_depth / 262144.0 / max(v_depth, 1e-3)); }\n" \
    "    if (u_fighter_on != 0) {\n"                                                    \
    "        vec4 c = u_fighter_matrix * vec4(v_place, 1.0);\n"                         \
    "        vec2 uv = c.xy / max(c.w, 1e-3) * 0.5 + 0.5;\n"                            \
    "        if (c.w > 0.0 && uv == clamp(uv, 0.0, 1.0)) {\n"                           \
    "            float d = texture(u_fighter, uv).r;\n"                                 \
    "            if (d < 1.0) {\n"                                                      \
    "                float fz = u_fighter_a_b.y / (2.0 * d - 1.0 - u_fighter_a_b.x);\n" \
    "                te = min(te, fz * u_depth / 262144.0 / max(v_depth, 1e-3));\n"     \
    "            }\n"                                                                   \
    "        }\n"                                                                       \
    "    }\n"                                                                           \
    "    float len = length(ray);\n"                                                    \
    "    t0 = max(t0, 250.0 / max(len, 1e-3));\n"                                       \
    "#if MIST_PASS == 2\n"                                                              \
    "    if (te <= t0) { discard; }\n"                                                  \
    "    float end = te * len;\n"                                                       \
    "    vec2 at = gl_FragCoord.xy / float(MIST_SHRINK) - 0.5;\n"                       \
    "    ivec2 base = ivec2(floor(at));\n"                                              \
    "    vec2 f = at - vec2(base);\n"                                                   \
    "    ivec2 most = textureSize(u_low, 0) - 1;\n"                                     \
    "    vec4 sum = vec4(0.0);\n"                                                       \
    "    float weights = 0.0;\n"                                                        \
    "    for (int k = 0; k < 4; k++) {\n"                                               \
    "        ivec2 o = ivec2(k & 1, k >> 1);\n"                                         \
    "        ivec2 q = clamp(base + o, ivec2(0), most);\n"                              \
    "        float w = (o.x == 1 ? f.x : 1.0 - f.x) * (o.y == 1 ? f.y : 1.0 - f.y);\n"  \
    "        float e = texelFetch(u_low_end, q, 0).r;\n"                                \
    "        w *= 1.0 / (1.0 + abs(e - end) / (end * 0.02 + 20.0));\n"                  \
    "        w = max(w, 1e-6);\n"                                                       \
    "        sum += texelFetch(u_low, q, 0) * w;\n"                                     \
    "        weights += w;\n"                                                           \
    "    }\n"                                                                           \
    "    o_color = sum / weights;\n"                                                    \
    "    if (max(o_color.a, max(o_color.r, max(o_color.g, o_color.b)))\n"               \
    "        < 0.003 * 0.92) {\n"                                                       \
    "        discard;\n"                                                                \
    "    }\n"                                                                           \
    "#else\n"                                                                           \
    "    o_end = te * len;\n"                                                           \
    "    o_color = vec4(0.0);\n"                                                        \
    "    if (te <= t0) { return; }\n"                                                   \
    "    float m0 = t0;\n"                                                              \
    "    float m1 = te;\n"                                                              \
    "    if (abs(ray.y) > 1e-6) {\n"                                                    \
    "        float ty = (u_mist_top - u_eye.y) / ray.y;\n"                              \
    "        if (ray.y > 0.0) { m0 = max(m0, ty); } else { m1 = min(m1, ty); }\n"       \
    "    } else if (u_eye.y < u_mist_top) {\n"                                          \
    "        m1 = m0;\n"                                                                \
    "    }\n"                                                                           \
    "    float jitter = fract(52.9829189 * fract(dot(gl_FragCoord.xy,\n"                \
    "                                              vec2(0.06711056, 0.00583715))));\n"  \
    "    float optical = 0.0;\n"                                                        \
    "    float ks[6] = float[6](0.0, 0.0, 0.0, 0.0, 0.0, 0.0);\n"                       \
    "    float weighted = 0.0;\n"                                                       \
    "    float dt = max(m1 - m0, 0.0) / 6.0;\n"                                         \
    "    if (m1 > m0) {\n"                                                              \
    "        for (int i = 0; i < 6; i++) {\n"                                           \
    "            float t = m0 + (float(i) + jitter) * dt;\n"                            \
    "            float k = m_thick(u_eye + ray * t);\n"                                 \
    "            ks[i] = k;\n"                                                          \
    "            optical += k;\n"                                                       \
    "            weighted += k * t;\n"                                                  \
    "        }\n"                                                                       \
    "    }\n"                                                                           \
    "    float seen = 1.0 - exp(-optical * dt * len * u_glow / 600.0);\n"               \
    "    vec3 dir = ray / len;\n"                                                       \
    "    float t_mid = optical > 0.0 ? weighted / optical : 0.5 * (t0 + te);\n"         \
    "    float fogged = dress_fog(t_mid * v_depth);\n"                                  \
    "    float a = 0.0;\n"                                                              \
    "    vec3 color = vec3(0.0);\n"                                                     \
    "    if (seen >= 0.003) {\n"                                                        \
    "        vec3 up = vec3(0.0, -1.0, 0.0);\n"                                         \
    "        vec3 ir = max(u_light * up, vec3(0.0)) * 4096.0;\n"                        \
    "        vec3 base = clamp(u_back + (u_color * ir) / 16.0, 0.0, 255.0);\n"          \
    "        vec3 to_sun = vec3(u_light[0][0], u_light[1][0], u_light[2][0]);\n"        \
    "        float toward = max(dot(dir, normalize(to_sun + vec3(1e-5))), 0.0);\n"      \
    "        vec3 sun = u_color[0] * 256.0 * (0.35 * pow(toward, 6.0) + 0.12);\n"       \
    "        color = u_tint * (base * 1.45 + u_sky_low * 255.0 * 0.6\n"                 \
    "                          + max(sun, vec3(0.0)));\n"                               \
    "        float far_off = smoothstep(4000.0, 30000.0, t_mid * len);\n"               \
    "        color = mix(color, u_sky_low * 255.0 * 0.85, far_off * 0.55);\n"           \
    "        color = tone_map(color, color);\n"                                         \
    "        color = mix(color, u_fog_color.rgb * 255.0, fogged);\n"                    \
    "        a = seen * 0.92;\n"                                                        \
    "    }\n"                                                                           \
    "    vec3 lamps = vec3(0.0);\n"                                                     \
    "    if (u_lights_count != 0) {\n"                                                  \
    "        float sigma = u_glow / 600.0;\n"                                           \
    "        lamps = m_lamps(dir, t0 * len, te * len, m0 * len, dt * len, ks,\n"        \
    "                        jitter)\n"                                                 \
    "              * sigma * u_tint * LAMP_GAIN * (1.0 - fogged);\n"                    \
    "        lamps = tone_map(lamps, lamps);\n"                                         \
    "    }\n"                                                                           \
    "    if (a <= 0.0 && max(lamps.r, max(lamps.g, lamps.b)) < 0.5) { return; }\n"      \
    "    o_color = vec4(clamp(clamp(color, 0.0, 255.0) * a + lamps, 0.0, 255.0)\n"      \
    "                   / 255.0, a);\n"                                                 \
    "#endif\n"                                                                          \
    "}\n"

static const char g_dress_mist_fragment[] =
    "#version 430 core\n#define MIST_PASS 1\n#define MIST_SHRINK_HERE " MIST_SHRINK_TEXT
    "\n#define MIST_SHRINK " MIST_SHRINK_TEXT
    "\n" DRESS_FRAGMENT_COMMON MIST_FRAGMENT_BODY;
static const char g_dress_mist_up_fragment[] =
    "#version 430 core\n#define MIST_PASS 2\n#define MIST_SHRINK_HERE 1\n"
    "#define MIST_SHRINK " MIST_SHRINK_TEXT
    "\n" DRESS_FRAGMENT_COMMON MIST_FRAGMENT_BODY;
/* The foliage as the sun sees it: its depth alone, a leaf and a bloom cut
 * to their shapes as they are drawn. */
static const char g_dress_foliage_caster_fragment[] =
    "#version 330 core\n"
    "in vec3 v_card;\n"
    "void main() {\n"
    "    if (v_card.z > 1.5) {\n"
    "        float a = atan(v_card.y, v_card.x);\n"
    "        if (length(v_card.xy) > 0.55 + 0.45 * abs(cos(a * 2.5))) { discard; }\n"
    "    } else if (v_card.z > 0.5) {\n"
    "        if (abs(v_card.x) > 0.55 * (1.0 - v_card.y * v_card.y)) { discard; }\n"
    "    }\n"
    "}\n";

/* The meshes as the sun or a light sees them: their depth alone. */
static const char g_dress_caster_vertex[] =
    "#version 330 core\n"
    "layout(location = 0) in vec3 a_place;\n"
    "uniform mat4 u_sun;\n"
    "void main() {\n"
    "    gl_Position = u_sun * vec4(a_place, 1.0);\n"
    "}\n";

static const char g_dress_caster_fragment[] =
    "#version 330 core\n"
    "void main() {\n"
    "}\n";

/* ---- making the programs ---- */

/* Each kind of foliage's triangles as numbers of its corners (the vertex
 * shader's gl_VertexID): grass, bush, reeds, flowers, one after another.
 * A blade's triangles go up it two to a bend, each pair a quad between
 * two heights, then its tip; a leaf's or a bloom's quad is two. */
static const s32 g_dress_kind_indices[FOLIAGE_KINDS] = {
    GRASS_VERTICES, BUSH_VERTICES, REEDS_VERTICES, FLOWER_VERTICES};
static s32 g_dress_kind_first[FOLIAGE_KINDS];

static s32 port_DressBladeCorners(u16 *out, s32 blades, s32 bends) {
    s32 n = 0;
    s32 blade;

    for (blade = 0; blade < blades; blade++) {
        s32 base = blade * BLADE_CORNERS(bends);
        s32 step;

        for (step = 0; step < bends; step++) {
            /* (its left and right at this height and the next) */
            out[n++] = (u16)(base + step * 2);
            out[n++] = (u16)(base + step * 2 + 2);
            out[n++] = (u16)(base + step * 2 + 1);
            out[n++] = (u16)(base + step * 2 + 1);
            out[n++] = (u16)(base + step * 2 + 3);
            out[n++] = (u16)(base + step * 2 + 2);
        }
        out[n++] = (u16)(base + bends * 2);
        out[n++] = (u16)(base + bends * 2 + 1);
        out[n++] = (u16)(base + bends * 2 + 2);
    }
    return n;
}

static s32 port_DressQuadCorners(u16 *out, s32 first, s32 quads) {
    s32 n = 0;
    s32 quad;

    for (quad = 0; quad < quads; quad++) {
        s32 base = first + quad * 4;

        out[n++] = (u16)base;
        out[n++] = (u16)(base + 1);
        out[n++] = (u16)(base + 2);
        out[n++] = (u16)base;
        out[n++] = (u16)(base + 2);
        out[n++] = (u16)(base + 3);
    }
    return n;
}

/* The corners' buffer, into the things' array bound now. */
static void port_DressMakeCorners(void) {
    static u16 corners[GRASS_VERTICES + BUSH_VERTICES + REEDS_VERTICES +
                       FLOWER_VERTICES];
    s32 n = 0;

    g_dress_kind_first[0] = n;
    n += port_DressBladeCorners(corners + n, GRASS_BLADES, 2);
    g_dress_kind_first[1] = n;
    n += port_DressQuadCorners(corners + n, 0, BUSH_CARDS);
    g_dress_kind_first[2] = n;
    n += port_DressBladeCorners(corners + n, REEDS_BLADES, 3);
    g_dress_kind_first[3] = n;
    n += port_DressBladeCorners(corners + n, FLOWER_BLADES, 2);
    n +=
        port_DressQuadCorners(corners + n, FLOWER_BLADES * BLADE_CORNERS(2), 2);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g_dress.corner_buffer);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(n * sizeof(u16)),
                 corners, GL_STATIC_DRAW);
}

/* `count` things of the foliage's kind `kind` (the vertex shader's u_kind),
 * from the things' format set now (port_DressThingFormat). */
static void port_DressDrawThings(s32 kind, s32 count) {
    glDrawElementsInstanced(
        GL_TRIANGLES, g_dress_kind_indices[kind], GL_UNSIGNED_SHORT,
        (const u16 *)NULL + g_dress_kind_first[kind], count);
}

/* ... and of the grass only its first `blades` blades a tuft (each blade's
 * triangles are together in the corners' list). */
static void port_DressDrawBlades(s32 kind, s32 count, s32 blades) {
    if (kind != 0 || blades >= GRASS_BLADES) {
        port_DressDrawThings(kind, count);
        return;
    }
    glDrawElementsInstanced(
        GL_TRIANGLES, blades * BLADE_VERTICES(2), GL_UNSIGNED_SHORT,
        (const u16 *)NULL + g_dress_kind_first[kind], count);
}

static void port_DressSay(const char *what, const char *more) {
    snprintf(g_dress.problem, sizeof(g_dress.problem), "%s%s", what,
             more != NULL ? more : "");
}

static GLuint port_DressShader(GLenum kind, const char *text) {
    GLuint shader = glCreateShader(kind);
    GLint ok = GL_FALSE;

    glShaderSource(shader, 1, &text, NULL);
    glCompileShader(shader);
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        static char log[LOG_SIZE];

        glGetShaderInfoLog(shader, (GLsizei)sizeof(log), NULL, log);
        port_DressSay("a dressing shader does not compile: ", log);
        return 0;
    }
    return shader;
}

static GLuint port_DressProgram(
    const char *vertex_text, const char *fragment_text) {
    GLuint vertex = port_DressShader(GL_VERTEX_SHADER, vertex_text);
    GLuint fragment = port_DressShader(GL_FRAGMENT_SHADER, fragment_text);
    GLuint program;
    GLint ok = GL_FALSE;

    if (vertex == 0 || fragment == 0) {
        return 0;
    }
    program = glCreateProgram();
    glAttachShader(program, vertex);
    glAttachShader(program, fragment);
    glLinkProgram(program);
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok) {
        static char log[LOG_SIZE];

        glGetProgramInfoLog(program, (GLsizei)sizeof(log), NULL, log);
        port_DressSay("a dressing program does not link: ", log);
        return 0;
    }
    return program;
}

static void port_DressLocate(GLuint program, DressAt *at) {
    at->view = glGetUniformLocation(program, "u_view");
    at->camera = glGetUniformLocation(program, "u_camera");
    at->h = glGetUniformLocation(program, "u_h");
    at->screen = glGetUniformLocation(program, "u_screen");
    at->target = glGetUniformLocation(program, "u_target");
    at->scale = glGetUniformLocation(program, "u_scale");
    at->near_plane = glGetUniformLocation(program, "u_near");
    at->depth = glGetUniformLocation(program, "u_depth");
    at->depth_shift = glGetUniformLocation(program, "u_depth_shift");
    at->fog_levels = glGetUniformLocation(program, "u_fog_levels");
    at->fog_slot = glGetUniformLocation(program, "u_fog_slot");
    at->fog_color = glGetUniformLocation(program, "u_fog_color");
    at->light = glGetUniformLocation(program, "u_light");
    at->color = glGetUniformLocation(program, "u_color");
    at->back = glGetUniformLocation(program, "u_back");
    at->eye = glGetUniformLocation(program, "u_eye");
    at->tone_on = glGetUniformLocation(program, "u_tone_on");
    at->clock = glGetUniformLocation(program, "u_clock");
    at->wind = glGetUniformLocation(program, "u_wind");
    at->right = glGetUniformLocation(program, "u_right");
    at->down = glGetUniformLocation(program, "u_down");
    at->kind = glGetUniformLocation(program, "u_kind");
    at->sway = glGetUniformLocation(program, "u_sway");
    at->bloom = glGetUniformLocation(program, "u_bloom");
    at->push = glGetUniformLocation(program, "u_push");
    at->push_way = glGetUniformLocation(program, "u_push_way");
    at->push_count = glGetUniformLocation(program, "u_push_count");
    at->thin = glGetUniformLocation(program, "u_thin");
    at->lift = glGetUniformLocation(program, "u_lift");
    at->through = glGetUniformLocation(program, "u_through");
    at->area = glGetUniformLocation(program, "u_area");
    at->size = glGetUniformLocation(program, "u_size");
    at->tint = glGetUniformLocation(program, "u_tint");
    at->ground = glGetUniformLocation(program, "u_ground");
    at->top = glGetUniformLocation(program, "u_top");
    at->flames = glGetUniformLocation(program, "u_flames");
    at->flame_count = glGetUniformLocation(program, "u_flame_count");
    at->water = glGetUniformLocation(program, "u_water");
    at->clarity = glGetUniformLocation(program, "u_clarity");
    at->waves = glGetUniformLocation(program, "u_waves");
    at->sky_low = glGetUniformLocation(program, "u_sky_low");
    at->sky_high = glGetUniformLocation(program, "u_sky_high");
    at->ripples = glGetUniformLocation(program, "u_ripples");
    at->ripple_count = glGetUniformLocation(program, "u_ripple_count");
    at->map = glGetUniformLocation(program, "u_map");
    at->map_box = glGetUniformLocation(program, "u_map_box");
    at->mask_on = glGetUniformLocation(program, "u_mask_on");
    at->shallow = glGetUniformLocation(program, "u_shallow");
    at->foam = glGetUniformLocation(program, "u_foam");
    at->reflect = glGetUniformLocation(program, "u_reflect");
    at->sky_amount = glGetUniformLocation(program, "u_sky_amount");
    at->flow = glGetUniformLocation(program, "u_flow");
    at->puddles = glGetUniformLocation(program, "u_puddles");
    at->rain = glGetUniformLocation(program, "u_rain");
    at->pass = glGetUniformLocation(program, "u_pass");
    at->glow = glGetUniformLocation(program, "u_glow");
    at->beam_o = glGetUniformLocation(program, "u_beam_o");
    at->beam_u = glGetUniformLocation(program, "u_beam_u");
    at->beam_v = glGetUniformLocation(program, "u_beam_v");
    at->beam_d = glGetUniformLocation(program, "u_beam_d");
    at->beam_inverse = glGetUniformLocation(program, "u_beam_inverse");
    at->beam_floor = glGetUniformLocation(program, "u_beam_floor");
    at->beam_color = glGetUniformLocation(program, "u_beam_color");
    at->fighter_on = glGetUniformLocation(program, "u_fighter_on");
    at->fighter = glGetUniformLocation(program, "u_fighter");
    at->fighter_matrix = glGetUniformLocation(program, "u_fighter_matrix");
    at->fighter_a_b = glGetUniformLocation(program, "u_fighter_a_b");
    at->slab = glGetUniformLocation(program, "u_slab");
    at->mist_top = glGetUniformLocation(program, "u_mist_top");
    at->scene = glGetUniformLocation(program, "u_scene");
    at->noise = glGetUniformLocation(program, "u_noise");
    at->low = glGetUniformLocation(program, "u_low");
    at->low_end = glGetUniformLocation(program, "u_low_end");
    at->see_count = glGetUniformLocation(program, "u_see_count");
    at->see_axis = glGetUniformLocation(program, "u_see_axis");
    at->see_radius = glGetUniformLocation(program, "u_see_radius");
    port_GlSunLocate(program, &at->sun);
    port_GlLightsLocate(program, &at->lights);
}

static u8 port_DressByte(float value);

/* A lattice value of the mist's noise: a hash of the cell, wrapping at
 * `period` so that the tile repeats, 0 to 1. */
static float port_DressLattice(s32 x, s32 z, s32 period, u32 seed) {
    u32 h = (u32)((x % period + period) % period) * 1597334677u ^
            (u32)((z % period + period) % period) * 3812015801u ^ seed;

    h ^= h >> 16;
    h *= 0x7FEB352Du;
    h ^= h >> 15;
    h *= 0x846CA68Bu;
    h ^= h >> 16;
    return (float)(h >> 8) / 16777216.0f;
}

/* A value noise of `period` cells across the tile, at a texel. */
static float port_DressValueNoise(s32 tx, s32 tz, s32 period, u32 seed) {
    float fx = (float)tx * (float)period / NOISE_SIDE;
    float fz = (float)tz * (float)period / NOISE_SIDE;
    s32 ix = (s32)fx;
    s32 iz = (s32)fz;
    float u = fx - (float)ix;
    float v = fz - (float)iz;
    float a;
    float b;

    u = u * u * (3.0f - 2.0f * u);
    v = v * v * (3.0f - 2.0f * v);
    a = port_DressLattice(ix, iz, period, seed) +
        (port_DressLattice(ix + 1, iz, period, seed) -
         port_DressLattice(ix, iz, period, seed)) *
            u;
    b = port_DressLattice(ix, iz + 1, period, seed) +
        (port_DressLattice(ix + 1, iz + 1, period, seed) -
         port_DressLattice(ix, iz + 1, period, seed)) *
            u;
    return a + (b - a) * v;
}

/* The mist's tile of noise, made once: red three octaves of a value noise
 * (8, 16 and 32 cells across), green another of the same, both repeating,
 * so that the mist's banks are two reads of a texture a step and not
 * sixteen hashes (it was 3 ms of the card's frame at 2,560 by 1,440). */
static void port_DressMakeNoise(void) {
    u8 *texels = (u8 *)malloc(NOISE_SIDE * NOISE_SIDE * 4);
    s32 x;
    s32 z;

    if (texels == NULL) {
        return;
    }
    for (z = 0; z < NOISE_SIDE; z++) {
        for (x = 0; x < NOISE_SIDE; x++) {
            u8 *t = &texels[(z * NOISE_SIDE + x) * 4];
            float r = 0.55f * port_DressValueNoise(x, z, 8, 11u) +
                      0.30f * port_DressValueNoise(x, z, 16, 23u) +
                      0.15f * port_DressValueNoise(x, z, 32, 37u);
            float g = 0.55f * port_DressValueNoise(x, z, 8, 51u) +
                      0.30f * port_DressValueNoise(x, z, 16, 67u) +
                      0.15f * port_DressValueNoise(x, z, 32, 79u);

            t[0] = port_DressByte(r);
            t[1] = port_DressByte(g);
            t[2] = 0;
            t[3] = 255;
        }
    }
    glGenTextures(1, &g_dress.noise);
    glBindTexture(GL_TEXTURE_2D, g_dress.noise);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, NOISE_SIDE, NOISE_SIDE, 0, GL_RGBA,
                 GL_UNSIGNED_BYTE, texels);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glBindTexture(GL_TEXTURE_2D, 0);
    free(texels);
}

const char *port_GlDressingStart(void *(*getproc)(const char *name)) {
    if (g_dress.is_started) {
        return NULL;
    }
#define GL(result, name, args)                                                 \
    name = (result(*) args)getproc(#name);                                     \
    if (name == NULL) {                                                        \
        port_DressSay("no ", #name);                                           \
        return g_dress.problem;                                                \
    }
    PORT_GL_DRESSING_FUNCTIONS
#undef GL
    {
        /* the foliage's fragments are the solid ones that leave the depth
         * to the vertices (DRESS_RASTER_DEPTH): tested before they are
         * shaded, a blade hidden behind nearer blades costs no light */
        static char foliage_fragment[sizeof(g_dress_solid_fragment) + 64];
        const char *rest = strchr(g_dress_solid_fragment, '\n') + 1;
        size_t version = (size_t)(rest - g_dress_solid_fragment);

        memcpy(foliage_fragment, g_dress_solid_fragment, version);
        strcpy(foliage_fragment + version, "#define DRESS_RASTER_DEPTH 1\n");
        strcat(foliage_fragment, rest);
        g_dress.foliage =
            port_DressProgram(g_dress_foliage_vertex, foliage_fragment);
    }
    g_dress.mesh =
        port_DressProgram(g_dress_mesh_vertex, g_dress_solid_fragment);
    g_dress.water =
        port_DressProgram(g_dress_water_vertex, g_dress_water_fragment);
    g_dress.particles =
        port_DressProgram(g_dress_particles_vertex, g_dress_particles_fragment);
    g_dress.caster =
        port_DressProgram(g_dress_caster_vertex, g_dress_caster_fragment);
    g_dress.shaft =
        port_DressProgram(g_dress_shaft_vertex, g_dress_shaft_fragment);
    g_dress.foliage_caster = port_DressProgram(
        g_dress_foliage_vertex, g_dress_foliage_caster_fragment);
    g_dress.mist =
        port_DressProgram(g_dress_mist_vertex, g_dress_mist_fragment);
    g_dress.mist_up =
        port_DressProgram(g_dress_mist_vertex, g_dress_mist_up_fragment);
    if (g_dress.foliage == 0 || g_dress.mesh == 0 || g_dress.water == 0 ||
        g_dress.particles == 0 || g_dress.caster == 0 || g_dress.shaft == 0 ||
        g_dress.foliage_caster == 0 || g_dress.mist == 0 ||
        g_dress.mist_up == 0) {
        return g_dress.problem;
    }
    port_DressLocate(g_dress.foliage_caster, &g_dress.foliage_caster_at);
    g_dress.foliage_caster_at_cast =
        glGetUniformLocation(g_dress.foliage_caster, "u_cast");
    g_dress.foliage_caster_at_sun =
        glGetUniformLocation(g_dress.foliage_caster, "u_sun");
    port_DressLocate(g_dress.shaft, &g_dress.shaft_at);
    port_DressLocate(g_dress.mist, &g_dress.mist_at);
    port_DressLocate(g_dress.mist_up, &g_dress.mist_up_at);
    glGenTextures(MAPS_MOST, g_dress.maps);
    g_dress.caster_at_sun = glGetUniformLocation(g_dress.caster, "u_sun");
    port_DressLocate(g_dress.foliage, &g_dress.foliage_at);
    port_DressLocate(g_dress.mesh, &g_dress.mesh_at);
    port_DressLocate(g_dress.water, &g_dress.water_at);
    port_DressLocate(g_dress.particles, &g_dress.particles_at);
    glGenBuffers(1, &g_dress.thing_buffer);
    glGenBuffers(1, &g_dress.corner_buffer);
    glGenBuffers(1, &g_dress.mesh_buffer);
    glGenBuffers(1, &g_dress.dust_buffer);
    glGenVertexArrays(1, &g_dress.thing_array);
    glGenVertexArrays(1, &g_dress.mesh_array);
    glGenVertexArrays(1, &g_dress.dust_array);
    glGenVertexArrays(1, &g_dress.empty_array);
    {
        const DressVertex *one = NULL;
        const DressDust *dust = NULL;

        glBindVertexArray(g_dress.mesh_array);
        glBindBuffer(GL_ARRAY_BUFFER, g_dress.mesh_buffer);
        glVertexAttribPointer(
            0, 3, GL_FLOAT, GL_FALSE, (GLsizei)sizeof(*one), one->place);
        glVertexAttribPointer(
            1, 3, GL_FLOAT, GL_FALSE, (GLsizei)sizeof(*one), one->normal);
        glVertexAttribPointer(
            2, 4, GL_UNSIGNED_BYTE, GL_TRUE, (GLsizei)sizeof(*one), one->color);
        glEnableVertexAttribArray(0);
        glEnableVertexAttribArray(1);
        glEnableVertexAttribArray(2);
        glBindVertexArray(g_dress.dust_array);
        glBindBuffer(GL_ARRAY_BUFFER, g_dress.dust_buffer);
        glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)sizeof(g_dress.dust), NULL,
                     GL_DYNAMIC_DRAW);
        glVertexAttribPointer(
            0, 4, GL_FLOAT, GL_FALSE, (GLsizei)sizeof(*dust), dust->at);
        glVertexAttribPointer(
            1, 4, GL_FLOAT, GL_FALSE, (GLsizei)sizeof(*dust), dust->way);
        glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE,
                              (GLsizei)sizeof(*dust), dust->color);
        glVertexAttribDivisor(0, 1);
        glVertexAttribDivisor(1, 1);
        glVertexAttribDivisor(2, 1);
        glEnableVertexAttribArray(0);
        glEnableVertexAttribArray(1);
        glEnableVertexAttribArray(2);
        glBindVertexArray(g_dress.thing_array);
        port_DressMakeCorners();
        glBindBuffer(GL_ARRAY_BUFFER, g_dress.thing_buffer);
        glVertexAttribDivisor(0, 1);
        glVertexAttribDivisor(1, 1);
        glVertexAttribDivisor(2, 1);
        glEnableVertexAttribArray(0);
        glEnableVertexAttribArray(1);
        glEnableVertexAttribArray(2);
        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }
    port_DressMakeNoise();
    g_dress.grown_serial = -1;
    g_dress.seed = 0x9E3779B9u;
    g_dress.is_started = TRUE;
    return NULL;
}

void port_GlDressingSetOn(s32 on) { g_dress.is_on = on != 0; }

s32 port_GlDressingIsOn(void) { return g_dress.is_on; }

u32 port_GlDressingThings(void) { return g_dress.drawn_things; }

u32 port_GlDressingTriangles(void) { return g_dress.triangles; }

u32 port_GlDressingDraws(void) { return g_dress.draws; }

const char *port_GlDressingNews(void) {
    if (!g_dress.has_news) {
        return NULL;
    }
    g_dress.has_news = FALSE;
    return g_dress.news;
}

/* ---- the ground ---- */

/* Which row a face's colour table is really at: the row it names is the
 * one the fog writes over each frame; the table was loaded where its
 * texture says (port_lights.py, read_mesh). */
static s32 port_DressClutRow(s32 x, s32 y) {
    s32 i;

    for (i = 0; i < g_dress.texture_count; i++) {
        const PortStageTexture *t = &g_dress.textures[i];
        s32 w = t->clut_w > 1 ? t->clut_w : 1;
        s32 h = t->clut_h > 1 ? t->clut_h : 1;

        if (t->clut_x >= 0 && x >= t->clut_x && x < t->clut_x + w &&
            y >= t->named_y && y < t->named_y + h) {
            return t->clut_y + y - t->named_y;
        }
    }
    return y;
}

/* A corner of a piece's face into its box. */
static void port_DressPieceGrow(s32 piece, const float *at) {
    s32 k;

    for (k = 0; k < 3; k++) {
        if (!g_dress.piece_has[piece] || at[k] < g_dress.piece_lo[piece][k]) {
            g_dress.piece_lo[piece][k] = at[k];
        }
        if (!g_dress.piece_has[piece] || at[k] > g_dress.piece_hi[piece][k]) {
            g_dress.piece_hi[piece][k] = at[k];
        }
    }
    g_dress.piece_has[piece] = TRUE;
}

/* A face of a piece, as the culms are found from it: its box, and whether
 * it stands upright. */
typedef struct {
    s32 piece;
    s32 is_upright;
    float lo[3];
    float hi[3];
} DressPieceFace;

/* How far from level a face's normal may be and the face still upright. */
#define CULM_UPRIGHT 0.35f

/* Each piece's culms (`culms`): its upright faces that reach down to the
 * piece's foot, those whose boxes touch from above made one column; each
 * column then as tall as every face of the piece over its footprint; kept
 * where it is at least three times as tall as it is wide. A bamboo clump's
 * culm is its one column of faces, its leaves the cards that hang about it
 * high up and reach no foot. */
static void port_DressFindCulms(const DressPieceFace *faces, s32 count) {
    s32 i;
    s32 c;

    for (i = 0; i < count; i++) {
        const DressPieceFace *f = &faces[i];
        s32 p = f->piece;
        s32 n;

        if (!f->is_upright || !g_dress.piece_has[p] ||
            f->hi[1] < g_dress.piece_hi[p][1] - CULM_JOIN) {
            continue;
        }
        n = g_dress.culm_count[p];
        for (c = 0; c < n; c++) {
            float *lo = g_dress.culm_lo[p][c];
            float *hi = g_dress.culm_hi[p][c];

            if (f->lo[0] <= hi[0] + CULM_JOIN &&
                f->hi[0] >= lo[0] - CULM_JOIN &&
                f->lo[2] <= hi[2] + CULM_JOIN &&
                f->hi[2] >= lo[2] - CULM_JOIN) {
                break;
            }
        }
        if (c == n) {
            if (n >= CULMS_MOST) {
                continue;
            }
            g_dress.culm_count[p]++;
            memcpy(g_dress.culm_lo[p][c], f->lo, sizeof(f->lo));
            memcpy(g_dress.culm_hi[p][c], f->hi, sizeof(f->hi));
            continue;
        }
        for (n = 0; n < 3; n++) {
            float *lo = g_dress.culm_lo[p][c];
            float *hi = g_dress.culm_hi[p][c];

            lo[n] = f->lo[n] < lo[n] ? f->lo[n] : lo[n];
            hi[n] = f->hi[n] > hi[n] ? f->hi[n] : hi[n];
        }
    }
    /* each column's top: any face of the piece over its footprint */
    for (i = 0; i < count; i++) {
        const DressPieceFace *f = &faces[i];
        s32 p = f->piece;

        for (c = 0; c < g_dress.culm_count[p]; c++) {
            float *lo = g_dress.culm_lo[p][c];
            const float *hi = g_dress.culm_hi[p][c];

            if (f->lo[0] >= lo[0] - CULM_JOIN &&
                f->hi[0] <= hi[0] + CULM_JOIN &&
                f->lo[2] >= lo[2] - CULM_JOIN &&
                f->hi[2] <= hi[2] + CULM_JOIN && f->lo[1] < lo[1]) {
                lo[1] = f->lo[1];
            }
        }
    }
    /* only the tall: a column, not a block */
    for (i = 0; i < PIECES_MOST; i++) {
        s32 kept = 0;

        for (c = 0; c < g_dress.culm_count[i]; c++) {
            float *lo = g_dress.culm_lo[i][c];
            float *hi = g_dress.culm_hi[i][c];
            float wide =
                hi[0] - lo[0] > hi[2] - lo[2] ? hi[0] - lo[0] : hi[2] - lo[2];

            if (hi[1] - lo[1] >= 3.0f * wide && wide > 1.0f) {
                memmove(g_dress.culm_lo[i][kept], lo, 3 * sizeof(float));
                memmove(g_dress.culm_hi[i][kept], hi, 3 * sizeof(float));
                kept++;
            }
        }
        g_dress.culm_count[i] = kept;
    }
}

/* One word into a sum (FNV-1a's step, a word at a time). */
static u64 port_DressSumWord(u64 sum, u32 word) {
    return (sum ^ word) * SUM_PRIME;
}

/* A sum of all that port_GlDressingNoteGround reads: each vertex's place,
 * texture point, page, texel bits, tile and normal (not its colour, which
 * the game's lights give it), how many there are and where the pieces'
 * begin, and of video memory the stage's textures and colour tables where
 * they were loaded (the rows the fog writes over while a frame is drawn are
 * the faces' own, and not read here). */
static u64 port_DressGroundSum(
    const u8 *bytes, s32 stride, s32 count, s32 pieces_from, const u16 *vram) {
    u64 sum = SUM_START;
    u32 version = 0;
    s32 textures = 0;
    const PortStageTexture *texture =
        port_RemasterStageTextures(&textures, &version);
    s32 i;

    sum = port_DressSumWord(sum, (u32)count);
    sum = port_DressSumWord(sum, (u32)pieces_from);
    for (i = 0; i < count; i++) {
        const DressStageVertex *v =
            (const DressStageVertex *)(bytes + (size_t)i * stride);
        u32 words[5];
        s32 k;

        memcpy(words, &v->x, sizeof(words));
        for (k = 0; k < 5; k++) {
            sum = port_DressSumWord(sum, words[k]);
        }
        sum = port_DressSumWord(
            sum, (u32)(u16)v->page[0] | (u32)(u16)v->page[1] << 16);
        sum = port_DressSumWord(
            sum, (u32)(u16)v->page[2] | (u32)(u16)v->page[3] << 16);
        sum = port_DressSumWord(
            sum, (u32)v->info[0] | (u32)v->info[1] << 8 | (u32)v->tile << 16);
        sum = port_DressSumWord(
            sum, (u32)(u16)v->normal[0] | (u32)(u16)v->normal[1] << 16);
        sum = port_DressSumWord(sum, (u32)(u16)v->normal[2]);
    }
    if (textures > TEXTURES_MOST) {
        textures = TEXTURES_MOST;
    }
    sum = port_DressSumWord(sum, (u32)textures);
    for (i = 0; i < textures; i++) {
        const PortStageTexture *t = &texture[i];
        s32 rect[2][4];
        s32 r;

        rect[0][0] = t->x;
        rect[0][1] = t->y;
        rect[0][2] = t->w;
        rect[0][3] = t->h;
        rect[1][0] = t->clut_x;
        rect[1][1] = t->clut_y;
        rect[1][2] = t->clut_w;
        rect[1][3] = t->clut_h;
        sum = port_DressSumWord(sum, (u32)(u16)t->bits);
        for (r = 0; r < 2; r++) {
            s32 x;
            s32 y;

            for (y = rect[r][1]; y < rect[r][1] + rect[r][3]; y++) {
                const u16 *row;

                if (y < 0 || y >= VRAM_H) {
                    continue;
                }
                row = vram + (size_t)y * VRAM_W;
                sum = port_DressSumWord(sum, (u32)y);
                for (x = rect[r][0]; x < rect[r][0] + rect[r][2]; x++) {
                    if (x >= 0 && x < VRAM_W) {
                        sum = port_DressSumWord(sum, row[x]);
                    }
                }
            }
        }
    }
    return sum;
}

/* The water's plane given to the post (port_GlPostWaterPlane), and kept to
 * be given again. */
static void port_DressWaterPlane(float height, float size) {
    if (g_dress.water_plane_count < PORT_DRESSING_MOST) {
        g_dress.water_planes[g_dress.water_plane_count][0] = height;
        g_dress.water_planes[g_dress.water_plane_count][1] = size;
        g_dress.water_plane_count++;
    }
    port_GlPostWaterPlane(height, size);
}

void port_GlDressingNoteGround(
    const void *vertices, s32 stride, s32 count, s32 pieces_from) {
    const u8 *bytes = (const u8 *)vertices;
    const u16 *vram = g_port_gl_vram != NULL ? g_port_gl_vram : g_port_vram;
    DressPieceFace *faces;
    s32 face_count = 0;
    s32 kept = 0;
    s32 i;
    s32 b;
    float hi[2];
    u64 sum = 0;
    s32 stage = port_RemasterStageNumber();
    /* Kept only for a stage that will be dressed: a stage with nothing to
     * grow pays nothing where the ground is built. Turned on later, the
     * dressing grows with the next stage loaded. */
    const PortDressSet *set =
        g_dress.is_on && vertices != NULL && count >= 3 &&
                stride >= (s32)sizeof(DressStageVertex)
            ? port_DressingOfStage(stage)
            : NULL;

    if (set != NULL && set->count > 0) {
        /* the ground built again as it was (the stage's mesh, built while
         * the game loaded, built again in the fight's first frame for its
         * lights, gl_stage.h): what grew on it stays, and the water gives
         * the post its plane again, the mesh's having begun the floors
         * anew */
        sum = port_DressGroundSum(bytes, stride, count, pieces_from, vram);
        if (g_dress.tris != NULL && g_dress.tri_count > 0 &&
            g_dress.ground_stage == stage && g_dress.ground_sum == sum) {
            for (i = 0; i < g_dress.water_plane_count; i++) {
                port_GlPostWaterPlane(
                    g_dress.water_planes[i][0], g_dress.water_planes[i][1]);
            }
            return;
        }
    }
    g_dress.ground_serial++;
    g_dress.water_plane_count = 0;
    g_dress.ground_sum = sum;
    g_dress.ground_stage = stage;
    g_dress.tri_count = 0;
    free(g_dress.tris);
    free(g_dress.bin_first);
    free(g_dress.bin_list);
    g_dress.tris = NULL;
    g_dress.bin_first = NULL;
    g_dress.bin_list = NULL;
    if (set == NULL || set->count == 0) {
        return;
    }
    g_dress.tris = (DressTri *)malloc((size_t)(count / 3) * sizeof(DressTri));
    if (g_dress.vram == NULL) {
        g_dress.vram = (u16 *)malloc(VRAM_W * VRAM_H * sizeof(u16));
    }
    if (g_dress.tris == NULL || g_dress.vram == NULL) {
        return;
    }
    memcpy(g_dress.vram, vram, VRAM_W * VRAM_H * sizeof(u16));
    {
        u32 version = 0;
        s32 textures = 0;
        const PortStageTexture *texture =
            port_RemasterStageTextures(&textures, &version);

        if (textures > TEXTURES_MOST) {
            textures = TEXTURES_MOST;
        }
        g_dress.texture_count = textures;
        if (textures > 0) {
            memcpy(g_dress.textures, texture,
                   (size_t)textures * sizeof(PortStageTexture));
        }
    }
    memset(g_dress.piece_has, 0, sizeof(g_dress.piece_has));
    memset(g_dress.culm_count, 0, sizeof(g_dress.culm_count));
    faces =
        count > pieces_from
            ? (DressPieceFace *)malloc((size_t)((count - pieces_from) / 3 + 1) *
                                       sizeof(DressPieceFace))
            : NULL;
    for (i = 0; i + 2 < count; i += 3) {
        const DressStageVertex *v[3];
        DressTri *t = &g_dress.tris[kept];
        float up;
        s32 k;

        for (k = 0; k < 3; k++) {
            v[k] = (const DressStageVertex *)(bytes + (size_t)(i + k) * stride);
        }
        up = ((float)v[0]->normal[1] + (float)v[1]->normal[1] +
              (float)v[2]->normal[1]) /
             (3.0f * NORMAL_ONE);
        /* a piece's box, of all its faces: what a mesh standing in for it
         * is fitted into (port_DressPieceBox) */
        if (i >= pieces_from) {
            s32 piece = (s32)v[0]->tile - PIECE_TILE_FIRST;

            if (piece >= 0 && piece < PIECES_MOST) {
                port_DressPieceGrow(piece, &v[0]->x);
                port_DressPieceGrow(piece, &v[1]->x);
                port_DressPieceGrow(piece, &v[2]->x);
                if (faces != NULL) {
                    DressPieceFace *f = &faces[face_count++];

                    f->piece = piece;
                    f->is_upright = up > -CULM_UPRIGHT && up < CULM_UPRIGHT;
                    for (k = 0; k < 3; k++) {
                        f->lo[k] = f->hi[k] = (&v[0]->x)[k];
                    }
                    for (k = 0; k < 3; k++) {
                        s32 c;

                        for (c = 1; c < 3; c++) {
                            float a = (&v[c]->x)[k];

                            f->lo[k] = a < f->lo[k] ? a : f->lo[k];
                            f->hi[k] = a > f->hi[k] ? a : f->hi[k];
                        }
                    }
                }
            }
        }
        if (up > FACES_UP) {
            continue;
        }
        for (k = 0; k < 3; k++) {
            t->p[k][0] = v[k]->x;
            t->p[k][1] = v[k]->y;
            t->p[k][2] = v[k]->z;
            t->uv[k][0] = v[k]->u;
            t->uv[k][1] = v[k]->v;
        }
        t->page[0] = v[0]->page[0];
        t->page[1] = v[0]->page[1];
        t->clut[0] = v[0]->page[2];
        t->clut[1] = (s16)port_DressClutRow(v[0]->page[2], v[0]->page[3]);
        t->bits = v[0]->info[0];
        t->is_piece = i >= pieces_from;
        t->piece = (s16)(t->is_piece ? (s32)v[0]->tile - PIECE_TILE_FIRST : -1);
        t->normal_y = up;
        if (kept == 0) {
            g_dress.lo[0] = hi[0] = t->p[0][0];
            g_dress.lo[1] = hi[1] = t->p[0][2];
        }
        for (k = 0; k < 3; k++) {
            if (t->p[k][0] < g_dress.lo[0]) {
                g_dress.lo[0] = t->p[k][0];
            }
            if (t->p[k][0] > hi[0]) {
                hi[0] = t->p[k][0];
            }
            if (t->p[k][2] < g_dress.lo[1]) {
                g_dress.lo[1] = t->p[k][2];
            }
            if (t->p[k][2] > hi[1]) {
                hi[1] = t->p[k][2];
            }
        }
        kept++;
    }
    g_dress.tri_count = kept;
    if (faces != NULL) {
        port_DressFindCulms(faces, face_count);
        free(faces);
    }
    if (kept == 0) {
        return;
    }
    /* the triangles sorted into squares over the ground, a triangle into
     * every square its box touches */
    g_dress.bins_x = (s32)((hi[0] - g_dress.lo[0]) / BIN_SIZE) + 1;
    g_dress.bins_z = (s32)((hi[1] - g_dress.lo[1]) / BIN_SIZE) + 1;
    if (g_dress.bins_x > BINS_MOST) {
        g_dress.bins_x = BINS_MOST;
    }
    if (g_dress.bins_z > BINS_MOST) {
        g_dress.bins_z = BINS_MOST;
    }
    g_dress.bin_first = (s32 *)calloc(
        (size_t)(g_dress.bins_x * g_dress.bins_z + 1), sizeof(s32));
    if (g_dress.bin_first == NULL) {
        g_dress.tri_count = 0;
        return;
    }
    for (b = 0; b < 2; b++) {
        s32 filled = 0;

        for (i = 0; i < kept; i++) {
            const DressTri *t = &g_dress.tris[i];
            float x0 = t->p[0][0];
            float x1 = x0;
            float z0 = t->p[0][2];
            float z1 = z0;
            s32 bx0;
            s32 bx1;
            s32 bz0;
            s32 bz1;
            s32 bx;
            s32 bz;
            s32 k;

            for (k = 1; k < 3; k++) {
                x0 = t->p[k][0] < x0 ? t->p[k][0] : x0;
                x1 = t->p[k][0] > x1 ? t->p[k][0] : x1;
                z0 = t->p[k][2] < z0 ? t->p[k][2] : z0;
                z1 = t->p[k][2] > z1 ? t->p[k][2] : z1;
            }
            bx0 = (s32)((x0 - g_dress.lo[0]) / BIN_SIZE);
            bx1 = (s32)((x1 - g_dress.lo[0]) / BIN_SIZE);
            bz0 = (s32)((z0 - g_dress.lo[1]) / BIN_SIZE);
            bz1 = (s32)((z1 - g_dress.lo[1]) / BIN_SIZE);
            bx1 = bx1 >= g_dress.bins_x ? g_dress.bins_x - 1 : bx1;
            bz1 = bz1 >= g_dress.bins_z ? g_dress.bins_z - 1 : bz1;
            for (bz = bz0; bz <= bz1; bz++) {
                for (bx = bx0; bx <= bx1; bx++) {
                    s32 at = bz * g_dress.bins_x + bx;

                    if (b == 0) {
                        g_dress.bin_first[at + 1]++;
                    } else {
                        g_dress.bin_list[g_dress.bin_first[at]++] = i;
                    }
                }
            }
            filled++;
        }
        if (b == 0) {
            s32 total;

            for (i = 0; i < g_dress.bins_x * g_dress.bins_z; i++) {
                g_dress.bin_first[i + 1] += g_dress.bin_first[i];
            }
            total = g_dress.bin_first[g_dress.bins_x * g_dress.bins_z];
            g_dress.bin_list = (s32 *)malloc((size_t)(total + 1) * sizeof(s32));
            if (g_dress.bin_list == NULL) {
                g_dress.tri_count = 0;
                return;
            }
        }
        (void)filled;
    }
    /* the second pass moved each square's first on to its end: back */
    for (i = g_dress.bins_x * g_dress.bins_z; i > 0; i--) {
        g_dress.bin_first[i] = g_dress.bin_first[i - 1];
    }
    g_dress.bin_first[0] = 0;
}

/* The colour a triangle's texture has at a point of it (weights of its
 * corners): FALSE where the texel is clear. */
static s32 port_DressTexel(const DressTri *t, const float *weight, float *rgb) {
    const u16 *vram = g_dress.vram;
    s32 u = (s32)(weight[0] * t->uv[0][0] + weight[1] * t->uv[1][0] +
                  weight[2] * t->uv[2][0]) &
            0xFF;
    s32 v = (s32)(weight[0] * t->uv[0][1] + weight[1] * t->uv[1][1] +
                  weight[2] * t->uv[2][1]) &
            0xFF;
    s32 row = ((t->page[1] + v) & (VRAM_H - 1)) * VRAM_W;
    s32 clut = (t->clut[1] & (VRAM_H - 1)) * VRAM_W;
    u16 color;

    if (t->bits == 0) {
        s32 index = (vram[row + ((t->page[0] + u / 4) & (VRAM_W - 1))] >>
                     ((u % 4) * 4)) &
                    0xF;
        color = vram[clut + ((t->clut[0] + index) & (VRAM_W - 1))];
    } else if (t->bits == 1) {
        s32 index = (vram[row + ((t->page[0] + u / 2) & (VRAM_W - 1))] >>
                     ((u % 2) * 8)) &
                    0xFF;
        color = vram[clut + ((t->clut[0] + index) & (VRAM_W - 1))];
    } else {
        color = vram[row + ((t->page[0] + u) & (VRAM_W - 1))];
    }
    if (color == 0) {
        return FALSE;
    }
    rgb[0] = (float)(color & 31) / 31.0f;
    rgb[1] = (float)((color >> 5) & 31) / 31.0f;
    rgb[2] = (float)((color >> 10) & 31) / 31.0f;
    return TRUE;
}

/* The ground at (x, z): the highest face that looks up, where it is, how
 * level it lies, its texture's colour there, and whether it is a piece's.
 * FALSE where there is none. */
static s32 port_DressGroundAt(
    float x, float z, float *y, float *level, float *rgb, s32 *is_piece) {
    s32 bx = (s32)((x - g_dress.lo[0]) / BIN_SIZE);
    s32 bz = (s32)((z - g_dress.lo[1]) / BIN_SIZE);
    const DressTri *best = NULL;
    float best_weight[3] = {0.0f, 0.0f, 0.0f};
    float best_y = 0.0f;
    s32 at;
    s32 i;

    if (g_dress.tri_count == 0 || bx < 0 || bz < 0 || bx >= g_dress.bins_x ||
        bz >= g_dress.bins_z) {
        return FALSE;
    }
    at = bz * g_dress.bins_x + bx;
    for (i = g_dress.bin_first[at]; i < g_dress.bin_first[at + 1]; i++) {
        const DressTri *t = &g_dress.tris[g_dress.bin_list[i]];
        float ax = t->p[0][0];
        float az = t->p[0][2];
        float e1x = t->p[1][0] - ax;
        float e1z = t->p[1][2] - az;
        float e2x = t->p[2][0] - ax;
        float e2z = t->p[2][2] - az;
        float area = e1x * e2z - e1z * e2x;
        float w1;
        float w2;
        float w0;
        float py;

        if (area < 1.0f && area > -1.0f) {
            continue;
        }
        w1 = ((x - ax) * e2z - (z - az) * e2x) / area;
        w2 = (e1x * (z - az) - e1z * (x - ax)) / area;
        w0 = 1.0f - w1 - w2;
        if (w0 < 0.0f || w1 < 0.0f || w2 < 0.0f) {
            continue;
        }
        py = w0 * t->p[0][1] + w1 * t->p[1][1] + w2 * t->p[2][1];
        if (best == NULL || py < best_y) {
            best = t;
            best_y = py;
            best_weight[0] = w0;
            best_weight[1] = w1;
            best_weight[2] = w2;
        }
    }
    if (best == NULL) {
        return FALSE;
    }
    *y = best_y;
    *level = -best->normal_y;
    *is_piece = best->is_piece;
    if (!port_DressTexel(best, best_weight, rgb)) {
        rgb[0] = rgb[1] = rgb[2] = -1.0f;
    }
    return TRUE;
}

/* Whether a colour of the ground is of the kind a block grows on
 * (PORT_DRESS_ON_...). */
static s32 port_DressGroundIs(const float *rgb, s32 on) {
    float high = rgb[0];
    float low = rgb[0];
    float saturation;
    float hue = 0.0f;
    s32 k;

    if (rgb[0] < 0.0f) {
        return FALSE;
    }
    if (on == PORT_DRESS_ON_ANY) {
        return TRUE;
    }
    for (k = 1; k < 3; k++) {
        high = rgb[k] > high ? rgb[k] : high;
        low = rgb[k] < low ? rgb[k] : low;
    }
    saturation = high > 0.0f ? (high - low) / high : 0.0f;
    if (high > low) {
        if (high == rgb[0]) {
            hue = 60.0f * (rgb[1] - rgb[2]) / (high - low);
        } else if (high == rgb[1]) {
            hue = 60.0f * (2.0f + (rgb[2] - rgb[0]) / (high - low));
        } else {
            hue = 60.0f * (4.0f + (rgb[0] - rgb[1]) / (high - low));
        }
        if (hue < 0.0f) {
            hue += 360.0f;
        }
    }
    switch (on) {
    case PORT_DRESS_ON_GREEN:
        return saturation > 0.12f && hue >= 62.0f && hue <= 190.0f &&
               high > 0.08f;
    case PORT_DRESS_ON_EARTH:
        return saturation > 0.12f && (hue < 55.0f || hue > 340.0f) &&
               high < 0.75f;
    case PORT_DRESS_ON_SAND:
        return saturation <= 0.45f && hue >= 15.0f && hue <= 60.0f &&
               high >= 0.45f;
    case PORT_DRESS_ON_STONE:
        return saturation < 0.15f && high >= 0.15f && high < 0.8f;
    case PORT_DRESS_ON_SNOW:
        return saturation < 0.18f && high >= 0.7f;
    case PORT_DRESS_ON_BLUE:
        return saturation > 0.2f && hue > 190.0f && hue <= 260.0f;
    default:
        return TRUE;
    }
}

/* ---- growing ---- */

static s32 port_DressInside(const s32 (*list)[4], s32 count, float x, float z) {
    s32 i;

    for (i = 0; i < count; i++) {
        if (x >= (float)list[i][0] && x <= (float)list[i][2] &&
            z >= (float)list[i][1] && z <= (float)list[i][3]) {
            return TRUE;
        }
    }
    return FALSE;
}

/* A place of a block's areas, each as likely as its size makes it. */
static void port_DressPlace(
    const PortDressDef *def, u32 *state, float *x, float *z) {
    float total = 0.0f;
    float pick;
    s32 i;

    for (i = 0; i < def->area_count; i++) {
        total += (float)(def->area[i][2] - def->area[i][0]) *
                 (float)(def->area[i][3] - def->area[i][1]);
    }
    pick = port_DressRandom(state) * total;
    for (i = 0; i + 1 < def->area_count; i++) {
        float size = (float)(def->area[i][2] - def->area[i][0]) *
                     (float)(def->area[i][3] - def->area[i][1]);

        if (pick < size) {
            break;
        }
        pick -= size;
    }
    *x = (float)def->area[i][0] +
         port_DressRandom(state) * (float)(def->area[i][2] - def->area[i][0]);
    *z = (float)def->area[i][1] +
         port_DressRandom(state) * (float)(def->area[i][3] - def->area[i][1]);
}

static u8 port_DressByte(float value) {
    value *= CHANNEL_MOST;
    return (u8)(value < 0.0f           ? 0.0f
                : value > CHANNEL_MOST ? CHANNEL_MOST
                                       : value);
}

/* Whether the ground a tuft's width about (x, z) is of the kind `on` and
 * at about its height. */
static s32 port_DressAroundIs(float x, float z, float y, s32 on) {
    static const float about[4][2] = {
        {TUFT_REACH, 0.0f},
        {-TUFT_REACH, 0.0f},
        {0.0f, TUFT_REACH},
        {0.0f, -TUFT_REACH}};
    s32 k;
    s32 misses = 0;

    for (k = 0; k < 4; k++) {
        float there_y;
        float level;
        float rgb[3];
        s32 is_piece;

        if (!port_DressGroundAt(x + about[k][0], z + about[k][1], &there_y,
                                &level, rgb, &is_piece) ||
            is_piece || !port_DressGroundIs(rgb, on) ||
            there_y < y - TUFT_REACH || there_y > y + TUFT_REACH) {
            misses++;
        }
    }
    /* one side of four may be another ground: a texture's own speckle */
    return misses <= 1;
}

/* A thing of a block's foliage at (x, y, z), on ground of the colour `rgb`. */
static void port_DressAddThing(const PortDressDef *def, u32 *state, float x,
                               float y, float z, const float *rgb) {
    DressThing *thing = &g_dress.things[g_dress.thing_count++];
    float shade;
    s32 k;

    thing->root[0] = x;
    thing->root[1] = y;
    thing->root[2] = z;
    thing->root[3] = port_DressRandom(state) * 2.0f * PI_F;
    thing->shape[0] =
        (float)def->height[0] +
        port_DressRandom(state) * (float)(def->height[1] - def->height[0]);
    thing->shape[1] = (float)def->width / PORT_DRESSING_ONE;
    thing->shape[2] = (float)(u32)(port_DressRandom(state) * 16777215.0f);
    thing->shape[3] = 0.7f + 0.6f * port_DressRandom(state);
    /* its colour: the block's, or the ground's under it made a little
     * richer, as the grass is to the earth it grows from */
    shade = 0.9f + 0.2f * port_DressRandom(state);
    for (k = 0; k < 3; k++) {
        float c = def->has_color ? (float)def->color[k] / CHANNEL_MOST
                                 : rgb[k] * 1.1f;

        c *= shade * (float)def->tint[k] / PORT_DRESSING_ONE;
        thing->color[k] = port_DressByte(c);
    }
    thing->color[3] = 255;
}

/* How many of the points looked at about a place of the floor's outline
 * (x, z, at the height y) are ground the block's grass grows on, 0 where
 * fewer than EDGE_LOOKS_GRASS, and the colour of that ground there. */
static s32 port_DressEdgeHasGrass(
    const PortDressDef *def, float x, float z, float y, float *rgb) {
    s32 found = 0;
    s32 i;
    s32 j;

    rgb[0] = rgb[1] = rgb[2] = 0.0f;
    for (j = 0; j < EDGE_LOOKS_SIDE; j++) {
        for (i = 0; i < EDGE_LOOKS_SIDE; i++) {
            float at_x =
                x + ((float)i - 0.5f * (EDGE_LOOKS_SIDE - 1)) * EDGE_LOOK_STEP;
            float at_z =
                z + ((float)j - 0.5f * (EDGE_LOOKS_SIDE - 1)) * EDGE_LOOK_STEP;
            float at_y;
            float level;
            float one[3];
            s32 is_piece;

            if (!port_DressInside(def->area, def->area_count, at_x, at_z) ||
                port_DressInside(def->avoid, def->avoid_count, at_x, at_z) ||
                !port_DressGroundAt(
                    at_x, at_z, &at_y, &level, one, &is_piece) ||
                is_piece || level * PORT_DRESSING_ONE < (float)def->level ||
                !port_DressGroundIs(one, def->on) ||
                at_y - y > EDGE_LOOK_STEP || y - at_y > EDGE_LOOK_STEP) {
                continue;
            }
            if (def->has_heights && (at_y < (float)def->heights[0] ||
                                     at_y > (float)def->heights[1])) {
                continue;
            }
            rgb[0] += one[0];
            rgb[1] += one[1];
            rgb[2] += one[2];
            found++;
        }
    }
    if (found < EDGE_LOOKS_GRASS) {
        return 0;
    }
    rgb[0] /= (float)found;
    rgb[1] /= (float)found;
    rgb[2] /= (float)found;
    return found;
}

/* A grass block carried out onto the land past the ground's edge
 * (gl_edge.h), `density` places tried a unit of area as on the floor:
 * beside the floor's outline where the floor there has the block's grass,
 * thinning out to none EDGE_GRASS_REACH from it. Returns how many tufts. */
static s32 port_DressGrowOnEdge(
    const PortDressDef *def, u32 *state, float density) {
    /* each place of the outline looked at: 0 not yet, else one more than
     * port_DressEdgeHasGrass said, and the grass's colour there */
    static u8 looked[EDGE_KEEP_SIDE * EDGE_KEEP_SIDE];
    static float color[EDGE_KEEP_SIDE * EDGE_KEEP_SIDE][3];
    float lo_x = g_dress.lo[0] - EDGE_GRASS_REACH;
    float lo_z = g_dress.lo[1] - EDGE_GRASS_REACH;
    float wide = (float)g_dress.bins_x * BIN_SIZE + 2.0f * EDGE_GRASS_REACH;
    float deep = (float)g_dress.bins_z * BIN_SIZE + 2.0f * EDGE_GRASS_REACH;
    float want = density * wide * deep;
    s32 tries =
        want > (float)(EDGE_GRASS_MOST * 8) ? EDGE_GRASS_MOST * 8 : (s32)want;
    s32 grown = 0;
    s32 t;

    memset(looked, 0, sizeof(looked));
    for (t = 0; t < tries && grown < EDGE_GRASS_MOST &&
                g_dress.thing_count < THINGS_MOST;
         t++) {
        float x = lo_x + port_DressRandom(state) * wide;
        float z = lo_z + port_DressRandom(state) * deep;
        float keep = port_DressRandom(state);
        float share = port_DressRandom(state);
        PortGlEdgeGround land;
        float off;
        float ground_y;
        float level;
        float rgb[3];
        s32 is_piece;
        s32 kx;
        s32 kz;
        s32 key;

        if (!port_GlEdgeGroundAt(x, z, &land) ||
            land.off_squared > EDGE_GRASS_REACH * EDGE_GRASS_REACH ||
            port_DressInside(def->avoid, def->avoid_count, x, z)) {
            continue;
        }
        off = port_DressRoot(land.off_squared);
        if (off > EDGE_GRASS_FULL &&
            keep > 1.0f - (off - EDGE_GRASS_FULL) /
                              (EDGE_GRASS_REACH - EDGE_GRASS_FULL)) {
            continue;
        }
        /* never under the ground's own faces, which lie over the land
         * where the two meet (the world's y runs down) */
        if (port_DressGroundAt(x, z, &ground_y, &level, rgb, &is_piece) &&
            ground_y < land.y + EDGE_COVER) {
            continue;
        }
        if (def->has_heights && (land.y < (float)def->heights[0] ||
                                 land.y > (float)def->heights[1])) {
            continue;
        }
        kx = (s32)((land.outline_x - EDGE_KEEP_FROM) / EDGE_KEEP_CELL);
        kz = (s32)((land.outline_z - EDGE_KEEP_FROM) / EDGE_KEEP_CELL);
        if (kx < 0 || kz < 0 || kx >= EDGE_KEEP_SIDE || kz >= EDGE_KEEP_SIDE) {
            continue;
        }
        key = kz * EDGE_KEEP_SIDE + kx;
        if (looked[key] == 0) {
            looked[key] = (u8)(1 + port_DressEdgeHasGrass(
                                       def, land.outline_x, land.outline_z,
                                       land.outline_y, color[key]));
        }
        /* as much of the land as of the floor there */
        if (looked[key] == 1 ||
            share > (float)(looked[key] - 1) / EDGE_LOOKS_ALL) {
            continue;
        }
        port_DressAddThing(def, state, x, land.y, z, color[key]);
        g_dress.edge_grown++;
        grown++;
    }
    return grown;
}

/* The foliage of a block: places on the ground of its kind. */
static void port_DressGrowFoliage(
    const PortDressDef *def, DressRun *run, s32 stage) {
    u32 state = port_DressSeedOf(def->name, stage, def->kind);
    s32 tries = def->count * TRIES_EACH;
    double ground_sum = 0.0;
    /* the places tried that were ground of the block's kind */
    s32 kind_tries = 0;
    s32 t;

    run->first = g_dress.thing_count;
    run->count = 0;
    if (def->area_count == 0) {
        return;
    }
    for (t = 0; t < tries && run->count < def->count &&
                g_dress.thing_count < THINGS_MOST;
         t++) {
        float x;
        float z;
        float y;
        float level;
        float rgb[3];
        s32 is_piece;

        port_DressPlace(def, &state, &x, &z);
        if (port_DressInside(def->avoid, def->avoid_count, x, z) ||
            !port_DressGroundAt(x, z, &y, &level, rgb, &is_piece) || is_piece ||
            level * PORT_DRESSING_ONE < (float)def->level ||
            !port_DressGroundIs(rgb, def->on)) {
            continue;
        }
        if (def->has_heights &&
            (y < (float)def->heights[0] || y > (float)def->heights[1])) {
            continue;
        }
        kind_tries++;
        /* a tuft's blades spread about its root: the ground there must be
         * of its kind too, or it grows over a path's stones */
        if (def->kind != PORT_DRESS_BUSH && def->on != PORT_DRESS_ON_ANY &&
            !port_DressAroundIs(x, z, y, def->on)) {
            continue;
        }
        port_DressAddThing(def, &state, x, y, z, rgb);
        ground_sum += y;
        run->count++;
    }
    run->ground_y = run->count > 0 ? (float)(ground_sum / run->count) : 0.0f;
    /* the land past the ground's edge, where it is drawn: as thick as it
     * grew on the ground of its kind -- its tufts over that ground's share
     * of its areas, the share of the places tried that were of it */
    if (def->kind == PORT_DRESS_GRASS && g_dress.grown_edge && kind_tries > 0) {
        float area = 0.0f;
        s32 i;

        for (i = 0; i < def->area_count; i++) {
            area += (float)(def->area[i][2] - def->area[i][0]) *
                    (float)(def->area[i][3] - def->area[i][1]);
        }
        if (area > 0.0f) {
            run->count += port_DressGrowOnEdge(
                def, &state,
                (float)run->count / (area * (float)kind_tries / (float)t));
        }
    }
}

/* A thing's square, as a number to sort by, its thinning's number
 * (port_DressThinOf), and the thing's own number. */
typedef struct {
    u32 key;
    u32 thin;
    s32 index;
} DressSquareOf;

/* The vertex shader's dress_hash, and its dress_random(seed, 99) times
 * 2^24: the number a thing of the foliage is thinned by, far off (drawn
 * where it is under clamp(1.7 - far_off / u_thin, 0.15, 1) of 2^24). */
static u32 port_DressHash(u32 x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

static u32 port_DressThinOf(const DressThing *thing) {
    u32 seed = (u32)thing->shape[2];

    return port_DressHash(seed * 747796405u + 99u * 2891336453u + 1u) >> 8;
}

/* One of `order`'s numbers: the square (`which` 0), or the thinning's low
 * or high twelve bits (1, 2). */
static u32 port_DressSortKey(const DressSquareOf *one, s32 which) {
    return which == 0 ? one->key : (one->thin >> (which == 1 ? 0 : 12)) & 4095u;
}

/* `order` sorted by one of its numbers, those alike kept in their order: a
 * count of each value, then each put after those before it (a sort by
 * comparing took some milliseconds of the first frame). */
static s32 port_DressCountSort(DressSquareOf *order, s32 count, s32 which) {
    s32 values = which == 0 ? SQUARES_MOST : 4096;
    s32 *first = (s32 *)calloc((size_t)values + 1, sizeof(s32));
    DressSquareOf *sorted =
        (DressSquareOf *)malloc((size_t)count * sizeof(*sorted));
    s32 i;

    if (first == NULL || sorted == NULL) {
        free(first);
        free(sorted);
        return FALSE;
    }
    for (i = 0; i < count; i++) {
        first[port_DressSortKey(&order[i], which) + 1]++;
    }
    for (i = 0; i < values; i++) {
        first[i + 1] += first[i];
    }
    for (i = 0; i < count; i++) {
        sorted[first[port_DressSortKey(&order[i], which)]++] = order[i];
    }
    memcpy(order, sorted, (size_t)count * sizeof(*order));
    free(sorted);
    free(first);
    return TRUE;
}

/* A block's foliage put in the order of its squares, and a span made of
 * each square (DressSpan), the box it reaches into grown by the tallest
 * thing's height (a blade leans by less than its height). */
/* The square a place `along` past the ground's least corner is in, along
 * one way: before it, less than nought. */
static s32 port_DressSquareOf(float along) {
    float before = -along / SPAN_SIZE;
    s32 whole = (s32)before;

    if (along >= 0.0f) {
        return (s32)(along / SPAN_SIZE);
    }
    return (float)whole == before ? -whole : -whole - 1;
}

static void port_DressSpanRun(const PortDressDef *def, s32 run_at) {
    DressRun *run = &g_dress.runs[run_at];
    DressSquareOf *order;
    DressThing *copy;
    float reach = (float)def->height[1] + TUFT_REACH;
    s32 i;

    if (run->count == 0) {
        return;
    }
    order = (DressSquareOf *)malloc((size_t)run->count * sizeof(*order));
    copy = (DressThing *)malloc((size_t)run->count * sizeof(*copy));
    if (order == NULL || copy == NULL) {
        free(order);
        free(copy);
        return;
    }
    for (i = 0; i < run->count; i++) {
        const DressThing *t = &g_dress.things[run->first + i];
        /* (from a few squares before the ground, for the land past its
         * edge) */
        s32 sx = port_DressSquareOf(t->root[0] - g_dress.lo[0]) + SPANS_BEFORE;
        s32 sz = port_DressSquareOf(t->root[2] - g_dress.lo[1]) + SPANS_BEFORE;

        sx = sx < 0 ? 0 : sx > 255 ? 255 : sx;
        sz = sz < 0 ? 0 : sz > 255 ? 255 : sz;
        order[i].key = (u32)(sz * 256 + sx);
        order[i].thin = port_DressThinOf(t);
        order[i].index = i;
    }
    /* in the order of the squares, each square's things in the order they
     * are thinned in, so that what a far square draws of them is its first
     * (port_DressSpanKept): by the thinning's number, then by the square
     * keeping that order */
    if (!port_DressCountSort(order, run->count, 1) ||
        !port_DressCountSort(order, run->count, 2) ||
        !port_DressCountSort(order, run->count, 0)) {
        free(order);
        free(copy);
        return;
    }
    memcpy(
        copy, &g_dress.things[run->first], (size_t)run->count * sizeof(*copy));
    for (i = 0; i < run->count; i++) {
        g_dress.things[run->first + i] = copy[order[i].index];
    }
    for (i = 0; i < run->count; i++) {
        const DressThing *t = &g_dress.things[run->first + i];
        DressSpan *span;
        s32 k;

        if (i == 0 || order[i].key != order[i - 1].key) {
            if (g_dress.span_count < SPANS_MOST) {
                span = &g_dress.spans[g_dress.span_count++];
                span->run = run_at;
                span->first = run->first + i;
                span->count = 0;
                span->is_thinned = TRUE;
                for (k = 0; k < 3; k++) {
                    span->lo[k] = t->root[k] - reach;
                    span->hi[k] = t->root[k] + reach;
                }
            } else if (i == 0) {
                /* no span left: the block casts into no light's map */
                break;
            } else {
                /* (its last now holds squares after its own) */
                g_dress.spans[g_dress.span_count - 1].is_thinned = FALSE;
            }
        }
        /* with no span left, the rest of the block goes into its last */
        span = &g_dress.spans[g_dress.span_count - 1];
        span->count = run->first + i + 1 - span->first;
        for (k = 0; k < 3; k++) {
            span->lo[k] = t->root[k] - reach < span->lo[k] ? t->root[k] - reach
                                                           : span->lo[k];
            span->hi[k] = t->root[k] + reach > span->hi[k] ? t->root[k] + reach
                                                           : span->hi[k];
        }
    }
    free(order);
    free(copy);
}

/* A water's map, a texel of each place over its areas, read by its
 * fragments: r how deep the ground lies under a level water (0 at the
 * surface, 255 WATER_DEEP below or more, or where the ground is the stage's
 * own water), g where a stream is (the ground's texture of its colour,
 * `on`, smoothed: a stream painted across the ground's faces), b how near
 * the shore is (255 at it, 0 SHORE_REACH out). The shore is the ground
 * that stands above a level water, or what is not the stream. */
static void port_DressGrowMap(
    const PortDressDef *def, DressRun *run, s32 is_stream) {
    s32 side = def->puddles > 0 ? MAP_SIDE_PUDDLES
               : is_stream      ? MAP_SIDE_STREAM
                                : MAP_SIDE;
    float water_y = (float)def->at[1];
    float reach = is_stream ? SHORE_REACH_STREAM : SHORE_REACH;
    float lo[2];
    float hi[2];
    float cell;
    u8 *texels;
    float *far;
    s32 has_land = FALSE;
    s32 i;
    s32 x;
    s32 z;

    run->map = -1;
    if (def->area_count == 0) {
        return;
    }
    lo[0] = (float)def->area[0][0];
    lo[1] = (float)def->area[0][1];
    hi[0] = (float)def->area[0][2];
    hi[1] = (float)def->area[0][3];
    for (i = 1; i < def->area_count; i++) {
        lo[0] = (float)def->area[i][0] < lo[0] ? (float)def->area[i][0] : lo[0];
        lo[1] = (float)def->area[i][1] < lo[1] ? (float)def->area[i][1] : lo[1];
        hi[0] = (float)def->area[i][2] > hi[0] ? (float)def->area[i][2] : hi[0];
        hi[1] = (float)def->area[i][3] > hi[1] ? (float)def->area[i][3] : hi[1];
    }
    /* the shore may be just past the areas: the map reaches as far again */
    if (def->puddles == 0) {
        lo[0] -= reach;
        lo[1] -= reach;
        hi[0] += reach;
        hi[1] += reach;
    }
    texels = (u8 *)malloc((size_t)side * (size_t)side * 4);
    far = (float *)malloc((size_t)side * (size_t)side * sizeof(float));
    if (texels == NULL || far == NULL) {
        free(texels);
        free(far);
        return;
    }
    cell = ((hi[0] - lo[0]) + (hi[1] - lo[1])) / (2.0f * (float)side);
    for (z = 0; z < side; z++) {
        for (x = 0; x < side; x++) {
            float px =
                lo[0] + ((float)x + 0.5f) * (hi[0] - lo[0]) / (float)side;
            float pz =
                lo[1] + ((float)z + 0.5f) * (hi[1] - lo[1]) / (float)side;
            u8 *t = &texels[(z * side + x) * 4];
            float y = 0.0f;
            float level;
            float rgb[3];
            s32 is_piece = FALSE;
            s32 found = port_DressGroundAt(px, pz, &y, &level, rgb, &is_piece);
            s32 is_land = FALSE;

            t[0] = 255;
            t[1] = 255;
            t[2] = 0;
            t[3] = 255;
            if (def->puddles > 0) {
                t[0] = 0;
            } else if (is_stream) {
                s32 is_in =
                    found && !is_piece && port_DressGroundIs(rgb, def->on);

                t[0] = 64;
                t[1] = is_in ? 255 : 0;
                is_land = !is_in;
            } else if (found && y < water_y) {
                t[0] = 0;
                is_land = TRUE;
            } else if (found && !is_piece &&
                       !port_DressGroundIs(rgb, PORT_DRESS_ON_BLUE) &&
                       y > water_y + WATER_LEVEL_NEAR) {
                t[0] = port_DressByte((y - water_y) / WATER_DEEP);
            }
            far[z * side + x] = is_land ? 0.0f : 1e9f;
            has_land |= is_land;
        }
    }
    /* how far each place is from the shore, in cells: two passes of a
     * chamfer, the diagonal 1.414 */
    if (has_land && def->puddles == 0) {
        static const s32 back[4][2] = {{-1, 0}, {0, -1}, {-1, -1}, {1, -1}};
        s32 pass;

        for (pass = 0; pass < 2; pass++) {
            s32 step = pass == 0 ? 1 : -1;
            s32 z0 = pass == 0 ? 0 : side - 1;
            s32 x0 = z0;

            for (z = z0; z >= 0 && z < side; z += step) {
                for (x = x0; x >= 0 && x < side; x += step) {
                    float *here = &far[z * side + x];
                    s32 k;

                    for (k = 0; k < 4; k++) {
                        s32 ax = x + back[k][0] * step;
                        s32 az = z + back[k][1] * step;
                        float add = k < 2 ? 1.0f : 1.414f;

                        if (ax >= 0 && az >= 0 && ax < side && az < side &&
                            far[az * side + ax] + add < *here) {
                            *here = far[az * side + ax] + add;
                        }
                    }
                }
            }
        }
        for (i = 0; i < side * side; i++) {
            float near = 1.0f - far[i] * cell / reach;

            texels[i * 4 + 2] = port_DressByte(near);
        }
    }
    /* a stream's edge softened over a cell about it */
    if (is_stream) {
        for (i = 0; i < side * side; i++) {
            far[i] = (float)texels[i * 4 + 1];
        }
        for (z = 0; z < side; z++) {
            for (x = 0; x < side; x++) {
                float sum = 0.0f;
                s32 n = 0;
                s32 dx;
                s32 dz;

                for (dz = -1; dz <= 1; dz++) {
                    for (dx = -1; dx <= 1; dx++) {
                        if (x + dx >= 0 && z + dz >= 0 && x + dx < side &&
                            z + dz < side) {
                            sum += far[(z + dz) * side + x + dx];
                            n++;
                        }
                    }
                }
                texels[(z * side + x) * 4 + 1] = (u8)(sum / (float)n);
            }
        }
    }
    run->map =
        g_dress.map_count < MAPS_MOST ? g_dress.map_count++ : MAPS_MOST - 1;
    run->map_box[0] = lo[0];
    run->map_box[1] = lo[1];
    run->map_box[2] = 1.0f / (hi[0] - lo[0]);
    run->map_box[3] = 1.0f / (hi[1] - lo[1]);
    glActiveTexture(GL_TEXTURE0 + MAP_UNIT);
    glBindTexture(GL_TEXTURE_2D, g_dress.maps[run->map]);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, side, side, 0, GL_RGBA,
                 GL_UNSIGNED_BYTE, texels);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);
    free(texels);
    free(far);
}

/* The water of a block: a level quad of each of its rectangles; or, with
 * `on`, the ground's own faces in its areas lifted `y` above them -- each
 * face where a stream is painted across them (its map says where), or the
 * faces of that colour where it is puddles. */
/* The heights a water laid on the ground's faces lies at, each with its
 * area: the most is the plane the post mirrors the scene in
 * (port_GlPostWaterPlane). A stream's bed, and not the mean of the banks
 * about it, which stood 20 units and more over the bed under the lost
 * bridge, out of the mirror's reach. */
#define WATER_HEIGHTS 32
#define WATER_HEIGHT_STEP 4.0f

typedef struct {
    float height[WATER_HEIGHTS];
    float area[WATER_HEIGHTS];
    s32 count;
} DressHeights;

static void port_DressHeightAdd(DressHeights *h, const DressTri *t) {
    float u[3];
    float v[3];
    float n[3];
    float y = (t->p[0][1] + t->p[1][1] + t->p[2][1]) / 3.0f;
    s32 k;

    for (k = 0; k < 3; k++) {
        u[k] = t->p[1][k] - t->p[0][k];
        v[k] = t->p[2][k] - t->p[0][k];
    }
    n[0] = u[1] * v[2] - u[2] * v[1];
    n[1] = u[2] * v[0] - u[0] * v[2];
    n[2] = u[0] * v[1] - u[1] * v[0];
    y = WATER_HEIGHT_STEP *
        (float)(s32)(y / WATER_HEIGHT_STEP + (y < 0.0f ? -0.5f : 0.5f));
    for (k = 0; k < h->count; k++) {
        if (h->height[k] == y) {
            break;
        }
    }
    if (k == h->count) {
        if (k == WATER_HEIGHTS) {
            return;
        }
        h->height[k] = y;
        h->area[k] = 0.0f;
        h->count++;
    }
    h->area[k] += port_DressRoot(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
}

static void port_DressGrowWater(const PortDressDef *def, DressRun *run) {
    s32 is_stream = def->on != PORT_DRESS_ON_ANY && def->puddles == 0;
    DressHeights heights;
    s32 i;

    heights.count = 0;

    run->first = g_dress.mesh_vertex_count;
    run->count = 0;
    run->is_mesh = TRUE;
    if (def->on != PORT_DRESS_ON_ANY || def->puddles > 0) {
        double sum = 0.0;

        for (i = 0; i < g_dress.tri_count &&
                    g_dress.mesh_vertex_count + 3 <= MESH_VERTICES_MOST;
             i++) {
            const DressTri *t = &g_dress.tris[i];
            float weight[3] = {1.0f / 3.0f, 1.0f / 3.0f, 1.0f / 3.0f};
            float middle[3];
            float rgb[3];
            s32 k;

            for (k = 0; k < 3; k++) {
                middle[k] = (t->p[0][k] + t->p[1][k] + t->p[2][k]) / 3.0f;
            }
            if (t->is_piece || -t->normal_y * PORT_DRESSING_ONE < def->level ||
                !port_DressInside(
                    def->area, def->area_count, middle[0], middle[2]) ||
                (def->has_heights && (middle[1] < (float)def->heights[0] ||
                                      middle[1] > (float)def->heights[1])) ||
                (!is_stream && (!port_DressTexel(t, weight, rgb) ||
                                !port_DressGroundIs(rgb, def->on)))) {
                continue;
            }
            for (k = 0; k < 3; k++) {
                DressVertex *v =
                    &g_dress.mesh_vertices[g_dress.mesh_vertex_count++];

                v->place[0] = t->p[k][0];
                v->place[1] = t->p[k][1] - (float)def->at[1];
                v->place[2] = t->p[k][2];
                v->normal[0] = 0.0f;
                v->normal[1] = -1.0f;
                v->normal[2] = 0.0f;
                memset(v->color, 255, sizeof(v->color));
            }
            sum += middle[1];
            run->count += 3;
            if (def->reflect > 0 && -t->normal_y > 0.99f &&
                (!is_stream || (port_DressTexel(t, weight, rgb) &&
                                port_DressGroundIs(rgb, def->on)))) {
                port_DressHeightAdd(&heights, t);
            }
        }
        run->ground_y = run->count > 0 ? (float)(sum / (run->count / 3)) : 0.0f;
        port_DressGrowMap(def, run, is_stream);
        if (heights.count > 0) {
            s32 best = 0;

            for (i = 1; i < heights.count; i++) {
                if (heights.area[i] > heights.area[best]) {
                    best = i;
                }
            }
            port_DressWaterPlane(heights.height[best], heights.area[best]);
        }
        return;
    }
    for (i = 0; i < def->area_count &&
                g_dress.mesh_vertex_count + 6 <= MESH_VERTICES_MOST;
         i++) {
        static const s32 corners[6][2] = {
            {0, 1}, {2, 1}, {2, 3}, {0, 1}, {2, 3}, {0, 3}};
        s32 k;

        for (k = 0; k < 6; k++) {
            DressVertex *v =
                &g_dress.mesh_vertices[g_dress.mesh_vertex_count++];

            v->place[0] = (float)def->area[i][corners[k][0]];
            v->place[1] = (float)def->at[1];
            v->place[2] = (float)def->area[i][corners[k][1]];
            v->normal[0] = 0.0f;
            v->normal[1] = -1.0f;
            v->normal[2] = 0.0f;
            memset(v->color, 255, sizeof(v->color));
        }
        run->count += 6;
    }
    run->ground_y = (float)def->at[1];
    port_DressGrowMap(def, run, FALSE);
    if (def->reflect > 0) {
        float size = 0.0f;

        for (i = 0; i < def->area_count; i++) {
            size += 2.0f * (float)(def->area[i][2] - def->area[i][0]) *
                    (float)(def->area[i][3] - def->area[i][1]);
        }
        port_DressWaterPlane(run->ground_y, size);
    }
}

/* A shafts block's beams: for each of the stage's lights it names, shown at
 * some time of day, a box from its opening (`at`, or the light's own place;
 * `size` wide and high, across the light's way) along the light's way to
 * the floor under the opening, or as far as the light reaches. */
static void port_DressGrowShafts(
    const PortDressDef *def, DressRun *run, s32 stage) {
    const PortLightSet *lights = port_LightsOfStage(stage);
    s32 i;
    s32 n;

    run->first = g_dress.beam_count;
    run->count = 0;
    if (lights == NULL) {
        return;
    }
    for (n = 0; n < def->light_count; n++) {
        for (i = 0; i < lights->count && g_dress.beam_count < BEAMS_MOST; i++) {
            const PortLightDef *light = &lights->light[i];
            DressBeam *beam = &g_dress.beams[g_dress.beam_count];
            float way[3];
            float o[3];
            float across;
            float length;
            float top;
            float y;
            float level;
            float rgb[3];
            float m[9];
            float det;
            s32 is_piece;
            s32 k;

            if (strcmp(light->name, def->light[n]) != 0 ||
                light->on != PORT_LIGHT_ON_STAGE) {
                continue;
            }
            for (k = 0; k < 3; k++) {
                way[k] = light->kind == PORT_LIGHT_SPOT
                             ? (float)light->direction[k]
                             : (k == 1 ? 1.0f : 0.0f);
                o[k] = (def->at[0] != 0 || def->at[1] != 0 || def->at[2] != 0)
                           ? (float)def->at[k]
                           : (float)light->at[k];
            }
            length = port_DressRoot(
                way[0] * way[0] + way[1] * way[1] + way[2] * way[2]);
            if (length < 1e-3f) {
                continue;
            }
            for (k = 0; k < 3; k++) {
                way[k] /= length;
                beam->o[k] = o[k];
            }
            /* across the light's way, level; and upright */
            across = port_DressRoot(way[0] * way[0] + way[2] * way[2]);
            if (across < 1e-3f) {
                beam->u[0] = (float)def->height[0] / 2.0f;
                beam->u[1] = 0.0f;
                beam->u[2] = 0.0f;
                beam->v[0] = 0.0f;
                beam->v[1] = 0.0f;
                beam->v[2] = (float)def->height[1] / 2.0f;
            } else {
                beam->u[0] = -way[2] / across * (float)def->height[0] / 2.0f;
                beam->u[1] = 0.0f;
                beam->u[2] = way[0] / across * (float)def->height[0] / 2.0f;
                beam->v[0] = 0.0f;
                beam->v[1] = (float)def->height[1] / 2.0f;
                beam->v[2] = 0.0f;
            }
            /* the floor: the ground a little in from the opening */
            beam->floor_y = o[1] + (float)def->height[1];
            if (port_DressGroundAt(
                    o[0] + way[0] * 400.0f, o[2] + way[2] * 400.0f, &y, &level,
                    rgb, &is_piece)) {
                beam->floor_y = y;
            }
            top = o[1] - (float)def->height[1] / 2.0f;
            length = way[1] > 0.05f ? (beam->floor_y - top) / way[1]
                                    : (float)light->radius * 0.6f;
            length =
                length > (float)light->radius ? (float)light->radius : length;
            if (length < BEAM_LEAST) {
                length = BEAM_LEAST;
            }
            for (k = 0; k < 3; k++) {
                beam->d[k] = way[k] * length;
                m[k] = beam->u[k];
                m[3 + k] = beam->v[k];
                m[6 + k] = beam->d[k];
            }
            /* the inverse of the columns u v d, as columns */
            det = m[0] * (m[4] * m[8] - m[7] * m[5]) -
                  m[3] * (m[1] * m[8] - m[7] * m[2]) +
                  m[6] * (m[1] * m[5] - m[4] * m[2]);
            if (det > -1e-6f && det < 1e-6f) {
                continue;
            }
            beam->inverse[0] = (m[4] * m[8] - m[5] * m[7]) / det;
            beam->inverse[1] = (m[2] * m[7] - m[1] * m[8]) / det;
            beam->inverse[2] = (m[1] * m[5] - m[2] * m[4]) / det;
            beam->inverse[3] = (m[5] * m[6] - m[3] * m[8]) / det;
            beam->inverse[4] = (m[0] * m[8] - m[2] * m[6]) / det;
            beam->inverse[5] = (m[2] * m[3] - m[0] * m[5]) / det;
            beam->inverse[6] = (m[3] * m[7] - m[4] * m[6]) / det;
            beam->inverse[7] = (m[1] * m[6] - m[0] * m[7]) / det;
            beam->inverse[8] = (m[0] * m[4] - m[1] * m[3]) / det;
            for (k = 0; k < 3; k++) {
                beam->color[k] = (float)light->color[k] *
                                 (float)light->intensity / PORT_LIGHT_ONE;
            }
            beam->times = light->times;

            g_dress.beam_count++;
            run->count++;
        }
    }
    run->ground_y = run->count > 0 ? g_dress.beams[run->first].floor_y : 0.0f;
}

/* The ground's height under a block's areas, for its particles: the mean of
 * a few places. */
/* A mist's map: the height of the ground under each place of its first
 * area (the ground's own faces, not a piece's, and within its `heights`
 * where it says: a bridge over a gorge holds no mist, the gorge does),
 * MIST_SIDE a side, where none is found the mean of those that are; and its box
 * of air, from the lowest ground to `top` over the highest. */
#define MIST_SIDE 160
#define MIST_UNDER 120.0f

static void port_DressGrowMist(const PortDressDef *def, DressRun *run) {
    float *heights;
    u8 *has;
    float lo[2];
    float hi[2];
    float low = -1e30f; /* the lowest ground: the largest y */
    float high = 1e30f; /* the highest: the least */
    double sum = 0.0;
    s32 found = 0;
    s32 x;
    s32 z;
    s32 i;

    run->map = -1;
    if (def->area_count == 0) {
        return;
    }
    heights = (float *)malloc(MIST_SIDE * MIST_SIDE * sizeof(float));
    has = (u8 *)malloc(MIST_SIDE * MIST_SIDE);
    if (heights == NULL || has == NULL) {
        free(heights);
        free(has);
        return;
    }
    lo[0] = (float)def->area[0][0];
    lo[1] = (float)def->area[0][1];
    hi[0] = (float)def->area[0][2];
    hi[1] = (float)def->area[0][3];
    for (z = 0; z < MIST_SIDE; z++) {
        for (x = 0; x < MIST_SIDE; x++) {
            float px = lo[0] + ((float)x + 0.5f) * (hi[0] - lo[0]) / MIST_SIDE;
            float pz = lo[1] + ((float)z + 0.5f) * (hi[1] - lo[1]) / MIST_SIDE;
            float y;
            float level;
            float rgb[3];
            s32 is_piece = FALSE;

            i = z * MIST_SIDE + x;
            has[i] =
                port_DressGroundAt(px, pz, &y, &level, rgb, &is_piece) &&
                !is_piece &&
                (!def->has_heights ||
                 (y >= (float)def->heights[0] && y <= (float)def->heights[1]));
            heights[i] = has[i] ? y : 0.0f;
            if (has[i]) {
                sum += y;
                found++;
                low = y > low ? y : low;
                high = y < high ? y : high;
            }
        }
    }
    if (found == 0) {
        free(heights);
        free(has);
        return;
    }
    for (i = 0; i < MIST_SIDE * MIST_SIDE; i++) {
        if (!has[i]) {
            heights[i] = (float)(sum / found);
        }
    }
    run->slab[0] = high - (float)def->top;
    run->slab[1] = low + MIST_UNDER;
    run->map =
        g_dress.map_count < MAPS_MOST ? g_dress.map_count++ : MAPS_MOST - 1;
    run->map_box[0] = lo[0];
    run->map_box[1] = lo[1];
    run->map_box[2] = 1.0f / (hi[0] - lo[0]);
    run->map_box[3] = 1.0f / (hi[1] - lo[1]);
    glActiveTexture(GL_TEXTURE0 + MAP_UNIT);
    glBindTexture(GL_TEXTURE_2D, g_dress.maps[run->map]);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R32F, MIST_SIDE, MIST_SIDE, 0, GL_RED,
                 GL_FLOAT, heights);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);
    free(heights);
    free(has);
}

static void port_DressGrowParticles(
    const PortDressDef *def, DressRun *run, s32 stage) {
    u32 state = port_DressSeedOf(def->name, stage, def->kind);
    double sum = 0.0;
    s32 found = 0;
    s32 t;

    run->first = 0;
    run->count = def->count;
    run->ground_y = (float)def->at[1];
    for (t = 0; t < 64 && def->area_count > 0; t++) {
        float x;
        float z;
        float y;
        float level;
        float rgb[3];
        s32 is_piece;

        port_DressPlace(def, &state, &x, &z);
        if (port_DressGroundAt(x, z, &y, &level, rgb, &is_piece)) {
            sum += y;
            found++;
        }
    }
    if (found > 0) {
        run->ground_y = (float)(sum / found);
    }
    if (def->subkind == PORT_PARTICLES_MIST) {
        port_DressGrowMist(def, run);
    }
}

/* ---- a mesh of the mods' (Wavefront OBJ) ---- */

/* The most of a mesh file's own points and normals, and its size. */
#define OBJ_POINTS_MOST 30000
#define OBJ_BYTES_MOST (4 << 20)

static float port_DressNumber(const char **text) {
    const char *at = *text;
    float sign = 1.0f;
    float value = 0.0f;
    float scale = 1.0f;
    s32 exponent = 0;
    s32 exponent_sign = 1;

    while (*at == ' ' || *at == '\t') {
        at++;
    }
    if (*at == '-' || *at == '+') {
        sign = *at == '-' ? -1.0f : 1.0f;
        at++;
    }
    while (*at >= '0' && *at <= '9') {
        value = value * 10.0f + (float)(*at++ - '0');
    }
    if (*at == '.') {
        at++;
        while (*at >= '0' && *at <= '9') {
            scale /= 10.0f;
            value += (float)(*at++ - '0') * scale;
        }
    }
    if (*at == 'e' || *at == 'E') {
        at++;
        if (*at == '-' || *at == '+') {
            exponent_sign = *at == '-' ? -1 : 1;
            at++;
        }
        while (*at >= '0' && *at <= '9') {
            exponent = exponent * 10 + (*at++ - '0');
        }
        while (exponent-- > 0) {
            value = exponent_sign > 0 ? value * 10.0f : value / 10.0f;
        }
    }
    *text = at;
    return sign * value;
}

/* A mesh file's triangles into the meshes' vertices: its points (with
 * their colours where it gives them, `v x y z r g b`), its faces (a
 * polygon made a fan), in its own units, the world's y down. The box of
 * its points. How many vertices; 0 where it could not be read. */
static s32 port_DressReadObj(const char *path, float *lo, float *hi) {
    u32 size = port_ModFileSize(path);
    char *text;
    float(*points)[6];
    s32 point_count = 0;
    s32 first = g_dress.mesh_vertex_count;
    const char *at;
    s32 k;

    if (size == 0 || size > OBJ_BYTES_MOST) {
        return 0;
    }
    text = (char *)malloc(size + 1);
    points = (float(*)[6])malloc(OBJ_POINTS_MOST * sizeof(*points));
    if (text == NULL || points == NULL) {
        free(text);
        free(points);
        return 0;
    }
    size = port_ModReadFile(path, text, size);
    text[size] = 0;
    for (k = 0; k < 3; k++) {
        lo[k] = 1e30f;
        hi[k] = -1e30f;
    }
    for (at = text; *at != 0;) {
        const char *line = at;

        while (*at != 0 && *at != '\n') {
            at++;
        }
        if (line[0] == 'v' && line[1] == ' ' && point_count < OBJ_POINTS_MOST) {
            const char *p = line + 2;
            float *point = points[point_count++];

            for (k = 0; k < 6; k++) {
                point[k] = k < 3 ? port_DressNumber(&p) : -1.0f;
            }
            while (*p == ' ' || *p == '\t') {
                p++;
            }
            if (*p != '\n' && *p != '\r' && *p != 0) {
                for (k = 3; k < 6; k++) {
                    point[k] = port_DressNumber(&p);
                }
            }
            for (k = 0; k < 3; k++) {
                lo[k] = point[k] < lo[k] ? point[k] : lo[k];
                hi[k] = point[k] > hi[k] ? point[k] : hi[k];
            }
        } else if (line[0] == 'f' && line[1] == ' ') {
            const char *p = line + 2;
            s32 corner[16];
            s32 corners = 0;

            while (corners < 16) {
                s32 number;

                while (*p == ' ' || *p == '\t') {
                    p++;
                }
                if (*p == '\n' || *p == '\r' || *p == 0 || p >= at) {
                    break;
                }
                number = (s32)port_DressNumber(&p);
                while (*p != ' ' && *p != '\t' && *p != '\n' && *p != '\r' &&
                       *p != 0) {
                    p++; /* a texture's or a normal's number: not read */
                }
                corner[corners++] =
                    number < 0 ? point_count + number : number - 1;
            }
            for (k = 1; k + 1 < corners; k++) {
                s32 three[3];
                float e1[3];
                float e2[3];
                float n[3];
                float length;
                s32 c;
                s32 j;

                three[0] = corner[0];
                three[1] = corner[k];
                three[2] = corner[k + 1];
                if (g_dress.mesh_vertex_count + 3 > MESH_VERTICES_MOST) {
                    break;
                }
                for (c = 0; c < 3; c++) {
                    if (three[c] < 0 || three[c] >= point_count) {
                        three[0] = -1;
                    }
                }
                if (three[0] < 0) {
                    continue;
                }
                for (j = 0; j < 3; j++) {
                    e1[j] = points[three[1]][j] - points[three[0]][j];
                    e2[j] = points[three[2]][j] - points[three[0]][j];
                }
                n[0] = e1[1] * e2[2] - e1[2] * e2[1];
                n[1] = e1[2] * e2[0] - e1[0] * e2[2];
                n[2] = e1[0] * e2[1] - e1[1] * e2[0];
                length =
                    port_DressRoot(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
                for (c = 0; c < 3; c++) {
                    DressVertex *v =
                        &g_dress.mesh_vertices[g_dress.mesh_vertex_count++];
                    const float *point = points[three[c]];

                    for (j = 0; j < 3; j++) {
                        v->place[j] = point[j];
                        v->normal[j] = length > 0.0f ? n[j] / length : 0.0f;
                    }
                    for (j = 0; j < 3; j++) {
                        v->color[j] = point[3] < 0.0f
                                          ? 200
                                          : port_DressByte(point[3 + j]);
                    }
                    v->color[3] = 255;
                }
            }
        }
        if (*at == '\n') {
            at++;
        }
    }
    free(text);
    free(points);
    return g_dress.mesh_vertex_count - first;
}

/* The mesh files read as a stage grows, kept as they were read: a stage
 * that names one file for many pieces (the bamboo's seventeen culms, of
 * three files) reads each once (OBJ_KEPT_MOST of them). */
#define OBJ_KEPT_MOST 8

static struct {
    char path[512];
    DressVertex *vertices;
    s32 count;
    float lo[3];
    float hi[3];
} g_obj_kept[OBJ_KEPT_MOST];

static s32 g_obj_kept_count;

static void port_DressForgetObjs(void) {
    s32 i;

    for (i = 0; i < g_obj_kept_count; i++) {
        free(g_obj_kept[i].vertices);
        g_obj_kept[i].vertices = NULL;
    }
    g_obj_kept_count = 0;
}

/* port_DressReadObj, or the vertices of the same file read before this
 * growing copied in. */
static s32 port_DressReadObjKept(const char *path, float *lo, float *hi) {
    s32 first = g_dress.mesh_vertex_count;
    s32 count;
    s32 i;

    for (i = 0; i < g_obj_kept_count; i++) {
        if (strcmp(g_obj_kept[i].path, path) == 0) {
            count = g_obj_kept[i].count;
            if (first + count > MESH_VERTICES_MOST) {
                return 0;
            }
            memcpy(&g_dress.mesh_vertices[first], g_obj_kept[i].vertices,
                   (size_t)count * sizeof(DressVertex));
            memcpy(lo, g_obj_kept[i].lo, sizeof(g_obj_kept[i].lo));
            memcpy(hi, g_obj_kept[i].hi, sizeof(g_obj_kept[i].hi));
            g_dress.mesh_vertex_count = first + count;
            return count;
        }
    }
    count = port_DressReadObj(path, lo, hi);
    if (count > 0 && g_obj_kept_count < OBJ_KEPT_MOST &&
        strlen(path) < sizeof(g_obj_kept[0].path)) {
        DressVertex *copy =
            (DressVertex *)malloc((size_t)count * sizeof(DressVertex));

        if (copy != NULL) {
            memcpy(copy, &g_dress.mesh_vertices[first],
                   (size_t)count * sizeof(DressVertex));
            snprintf(g_obj_kept[g_obj_kept_count].path,
                     sizeof(g_obj_kept[0].path), "%s", path);
            g_obj_kept[g_obj_kept_count].vertices = copy;
            g_obj_kept[g_obj_kept_count].count = count;
            memcpy(g_obj_kept[g_obj_kept_count].lo, lo, 3 * sizeof(float));
            memcpy(g_obj_kept[g_obj_kept_count].hi, hi, 3 * sizeof(float));
            g_obj_kept_count++;
        }
    }
    return count;
}

/* A piece's box in the world, of all its faces (port_GlDressingNoteGround):
 * FALSE where the mesh has none of it. */
static s32 port_DressPieceBox(s32 piece, float *lo, float *hi) {
    s32 k;

    if (piece < 0 || piece >= PIECES_MOST || !g_dress.piece_has[piece]) {
        return FALSE;
    }
    for (k = 0; k < 3; k++) {
        lo[k] = g_dress.piece_lo[piece][k];
        hi[k] = g_dress.piece_hi[piece][k];
    }
    return TRUE;
}

/* A mesh's vertices scaled and set in place, their normals turned with
 * them, and coloured as its block says (`color`, `tint`). */
static void port_DressPlaceMesh(
    const PortDressDef *def, DressVertex *vertices, s32 count,
    const float *scale, const float *offset) {
    s32 i;
    s32 k;

    for (i = 0; i < count; i++) {
        DressVertex *v = &vertices[i];
        float n[3];
        float length;

        for (k = 0; k < 3; k++) {
            v->place[k] = v->place[k] * scale[k] + offset[k];
            n[k] = v->normal[k] / scale[k];
        }
        length = port_DressRoot(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        for (k = 0; k < 3; k++) {
            v->normal[k] = length > 0.0f ? n[k] / length : 0.0f;
        }
        if (def->has_color) {
            for (k = 0; k < 3; k++) {
                v->color[k] = def->color[k];
            }
        }
        for (k = 0; k < 3; k++) {
            float tinted = (float)v->color[k] * (float)def->tint[k] /
                           PORT_DRESSING_ONE / CHANNEL_MOST;

            v->color[k] = port_DressByte(tinted);
        }
    }
}

/* A mesh set at each culm of its piece (`culms`, port_DressFindCulms): a
 * copy of it for each, as tall as the culm's column, as wide as its wider
 * side and a little more (CULM_COVER) both ways, so that a round culm
 * keeps the column's own corners inside it; the piece is kept (a bamboo
 * clump's leaves hang from it), its column hidden in the mesh. */
static void port_DressGrowCulms(
    const PortDressDef *def, DressRun *run, s32 count, const float *turned_lo,
    const float *turned_hi) {
    s32 culms = def->piece < PIECES_MOST ? g_dress.culm_count[def->piece] : 0;
    s32 c;

    if (culms == 0) {
        snprintf(g_dress.news, sizeof(g_dress.news),
                 "dressing: mesh %s: piece %d has no culms (upright columns "
                 "on its foot)",
                 def->name, def->piece);
        g_dress.has_news = TRUE;
        g_dress.mesh_vertex_count = run->first;
        return;
    }
    if (run->first + count * culms > MESH_VERTICES_MOST) {
        culms = (MESH_VERTICES_MOST - run->first) / count;
    }
    for (c = culms - 1; c >= 0; c--) {
        DressVertex *copy = &g_dress.mesh_vertices[run->first + c * count];
        const float *lo = g_dress.culm_lo[def->piece][c];
        const float *hi = g_dress.culm_hi[def->piece][c];
        float wide =
            (hi[0] - lo[0] > hi[2] - lo[2] ? hi[0] - lo[0] : hi[2] - lo[2]) *
            CULM_COVER;
        float scale[3];
        float offset[3];
        s32 k;

        if (c > 0) {
            memcpy(copy, &g_dress.mesh_vertices[run->first],
                   (size_t)count * sizeof(DressVertex));
        }
        for (k = 0; k < 3; k++) {
            float own = turned_hi[k] - turned_lo[k];
            float want = k == 1 ? hi[1] - lo[1] : wide;

            scale[k] = own > 1e-3f ? want / own : 1.0f;
            offset[k] =
                k == 1 ? lo[1] - turned_lo[1] * scale[1]
                       : 0.5f * (lo[k] + hi[k]) -
                             0.5f * (turned_lo[k] + turned_hi[k]) * scale[k];
        }
        port_DressPlaceMesh(def, copy, count, scale, offset);
    }
    g_dress.mesh_vertex_count = run->first + count * culms;
    run->count = count * culms;
    run->ground_y = g_dress.culm_hi[def->piece][0][1];
}

/* A mesh block: its file read, turned, scaled and set in place -- at `at`,
 * or fitted into a piece's box where it stands in for the piece. */
static void port_DressGrowMesh(const PortDressDef *def, DressRun *run) {
    const char *path = port_ModFind(PORT_MOD_DRESSING, def->file);
    float lo[3];
    float hi[3];
    float turn = (float)def->turn * PI_F / DEGREES_HALF;
    float c = port_DressCos(turn);
    float s = port_DressSin(turn);
    float scale[3];
    float offset[3];
    float turned_lo[3];
    float turned_hi[3];
    s32 count;
    s32 i;
    s32 k;

    run->first = g_dress.mesh_vertex_count;
    run->count = 0;
    run->is_mesh = TRUE;
    if (path == NULL) {
        snprintf(g_dress.news, sizeof(g_dress.news),
                 "dressing: mesh %s: no file %s.obj in the mods' dressing/",
                 def->name, def->file);
        g_dress.has_news = TRUE;
        return;
    }
    count = port_DressReadObjKept(path, lo, hi);
    if (count == 0) {
        return;
    }
    /* turned about the upright through its own middle */
    for (k = 0; k < 3; k++) {
        turned_lo[k] = 1e30f;
        turned_hi[k] = -1e30f;
    }
    for (i = run->first; i < run->first + count; i++) {
        DressVertex *v = &g_dress.mesh_vertices[i];
        float x = v->place[0];
        float z = v->place[2];
        float nx = v->normal[0];
        float nz = v->normal[2];

        v->place[0] = c * x - s * z;
        v->place[2] = s * x + c * z;
        v->normal[0] = c * nx - s * nz;
        v->normal[2] = s * nx + c * nz;
        for (k = 0; k < 3; k++) {
            turned_lo[k] =
                v->place[k] < turned_lo[k] ? v->place[k] : turned_lo[k];
            turned_hi[k] =
                v->place[k] > turned_hi[k] ? v->place[k] : turned_hi[k];
        }
    }
    for (k = 0; k < 3; k++) {
        scale[k] = (float)def->scale / PORT_DRESSING_ONE;
        offset[k] = (float)def->at[k];
    }
    if (def->sit) {
        /* on the ground under it: its own y is up from there */
        float y;
        float level;
        float rgb[3];
        s32 is_piece;

        if (port_DressGroundAt((float)def->at[0], (float)def->at[2], &y, &level,
                               rgb, &is_piece)) {
            offset[1] = y + (float)def->at[1];
        }
    }
    if (def->culms && def->piece >= 0) {
        port_DressGrowCulms(def, run, count, turned_lo, turned_hi);
        return;
    }
    if (def->piece >= 0) {
        float box_lo[3];
        float box_hi[3];
        float worst = 0.0f;

        if (!port_DressPieceBox(def->piece, box_lo, box_hi)) {
            snprintf(g_dress.news, sizeof(g_dress.news),
                     "dressing: mesh %s: the stage's mesh has no piece %d",
                     def->name, def->piece);
            g_dress.has_news = TRUE;
            g_dress.mesh_vertex_count = run->first;
            return;
        }
        /* fitted into the piece's box: it keeps the piece's outline, and a
         * mesh whose proportions are not the box's is refused */
        for (k = 0; k < 3; k++) {
            float own = turned_hi[k] - turned_lo[k];
            float box = box_hi[k] - box_lo[k];

            scale[k] = own > 1e-3f ? box / own : 1.0f;
        }
        for (k = 0; k < 3; k++) {
            float ratio =
                scale[k] /
                (scale[(k + 1) % 3] > 1e-6f ? scale[(k + 1) % 3] : 1e-6f);
            float off = ratio > 1.0f ? ratio - 1.0f : 1.0f / ratio - 1.0f;

            worst = off > worst ? off : worst;
        }
        if (worst > 0.25f) {
            snprintf(g_dress.news, sizeof(g_dress.news),
                     "dressing: mesh %s refused: its proportions are not "
                     "piece %d's (%d%% off)",
                     def->name, def->piece, (s32)(worst * 100.0f));
            g_dress.has_news = TRUE;
            g_dress.mesh_vertex_count = run->first;
            return;
        }
        for (k = 0; k < 3; k++) {
            offset[k] = box_lo[k] - turned_lo[k] * scale[k];
        }
        g_dress.hidden[def->piece >> 5] |= 1u << (def->piece & 31);
    }
    port_DressPlaceMesh(
        def, &g_dress.mesh_vertices[run->first], count, scale, offset);
    run->count = count;
    run->ground_y = offset[1];
}

/* The ways a square's things are put in order along: ORDERS of them about
 * the ground, x and z (made with the copies). */
static float g_dress_order_way[ORDERS][2];

/* A thing of a square and how far along a way it stands. */
typedef struct {
    float along;
    s32 index;
} DressAlong;

static int port_DressAlongCompare(const void *a, const void *b) {
    const DressAlong *one = (const DressAlong *)a;
    const DressAlong *two = (const DressAlong *)b;

    return one->along < two->along   ? -1
           : one->along > two->along ? 1
           : one->index < two->index ? -1
           : one->index > two->index ? 1
                                     : 0;
}

/* The things to the card: as they are (each square's in the order they
 * are thinned in, which the maps' casters draw by), and after them ORDERS
 * copies, in each of which every square's things are in the order they
 * stand along one of ORDERS ways about the ground (g_dress_order_way), so
 * that the picture draws a square's nearest blades first and those behind
 * them are turned away by the depth before they are shaded
 * (port_DressDrawRunSeen). A square's things are at the same place in
 * every copy, a copy `thing_count` on. */
static void port_DressMakeOrders(void) {
    size_t each = (size_t)(g_dress.thing_count > 0 ? g_dress.thing_count : 1) *
                  sizeof(DressThing);
    DressThing *copy = (DressThing *)malloc(each);
    DressAlong *along = (DressAlong *)malloc(
        (size_t)(g_dress.thing_count > 0 ? g_dress.thing_count : 1) *
        sizeof(DressAlong));
    s32 way;

    for (way = 0; way < ORDERS; way++) {
        float turn = (float)way * 2.0f * PI_F / (float)ORDERS;

        g_dress_order_way[way][0] = port_DressCos(turn);
        g_dress_order_way[way][1] = port_DressSin(turn);
    }
    glBindBuffer(GL_ARRAY_BUFFER, g_dress.thing_buffer);
    g_dress.is_ordered = copy != NULL && along != NULL;
    glBufferData(GL_ARRAY_BUFFER,
                 (GLsizeiptr)(each * (g_dress.is_ordered ? 1 + ORDERS : 1)),
                 NULL, GL_STATIC_DRAW);
    glBufferSubData(
        GL_ARRAY_BUFFER, 0,
        (GLsizeiptr)((size_t)g_dress.thing_count * sizeof(DressThing)),
        g_dress.things);
    for (way = 0; g_dress.is_ordered && way < ORDERS; way++) {
        s32 i;

        memcpy(copy, g_dress.things,
               (size_t)g_dress.thing_count * sizeof(DressThing));
        for (i = 0; i < g_dress.span_count; i++) {
            const DressSpan *span = &g_dress.spans[i];
            s32 k;

            for (k = 0; k < span->count; k++) {
                const DressThing *t = &g_dress.things[span->first + k];

                along[k].along = t->root[0] * g_dress_order_way[way][0] +
                                 t->root[2] * g_dress_order_way[way][1];
                along[k].index = span->first + k;
            }
            qsort(along, (size_t)span->count, sizeof(DressAlong),
                  port_DressAlongCompare);
            for (k = 0; k < span->count; k++) {
                copy[span->first + k] = g_dress.things[along[k].index];
            }
        }
        glBufferSubData(
            GL_ARRAY_BUFFER, (GLintptr)(each * (size_t)(1 + way)),
            (GLsizeiptr)((size_t)g_dress.thing_count * sizeof(DressThing)),
            copy);
    }
    free(copy);
    free(along);
}

/* Everything of the stage's set made into things and sent to the card. */
static void port_DressGrow(const PortDressSet *set, s32 stage) {
    s32 i;
    s32 counts[PORT_DRESS_KINDS];

    g_dress.grown_serial = g_dress.ground_serial;
    g_dress.grown_stage = stage;
    g_dress.grown_set = set;
    g_dress.grown_edge = port_GlStageEdgeIsShown();
    g_dress.edge_grown = 0;
    g_dress.water_plane_count = 0;
    g_dress.run_count = 0;
    g_dress.thing_count = 0;
    g_dress.span_count = 0;
    port_DressForgetObjs();
    g_dress.mesh_vertex_count = 0;
    g_dress.map_count = 0;
    g_dress.beam_count = 0;
    g_dress.hidden[0] = g_dress.hidden[1] = 0;
    g_dress.wind[0] = 0.87f;
    g_dress.wind[1] = 0.5f;
    g_dress.wind[2] = 0.5f;
    g_dress.wind[3] = 0.33f;
    memset(counts, 0, sizeof(counts));
    if (g_dress.things == NULL) {
        g_dress.things = (DressThing *)malloc(THINGS_MOST * sizeof(DressThing));
    }
    if (g_dress.mesh_vertices == NULL) {
        g_dress.mesh_vertices =
            (DressVertex *)malloc(MESH_VERTICES_MOST * sizeof(DressVertex));
    }
    if (set == NULL || g_dress.things == NULL ||
        g_dress.mesh_vertices == NULL) {
        return;
    }
    for (i = 0; i < set->count; i++) {
        const PortDressDef *def = &set->block[i];
        DressRun *run = &g_dress.runs[g_dress.run_count];

        memset(run, 0, sizeof(*run));
        run->block = i;
        run->kind = def->kind;
        run->map = -1;
        switch (def->kind) {
        case PORT_DRESS_GRASS:
        case PORT_DRESS_BUSH:
        case PORT_DRESS_REEDS:
        case PORT_DRESS_FLOWERS:
            port_DressGrowFoliage(def, run, stage);
            port_DressSpanRun(def, g_dress.run_count);
            break;
        case PORT_DRESS_WATER:
            port_DressGrowWater(def, run);
            break;
        case PORT_DRESS_PARTICLES:
            port_DressGrowParticles(def, run, stage);
            break;
        case PORT_DRESS_MESH:
            port_DressGrowMesh(def, run);
            break;
        case PORT_DRESS_SHAFTS:
            port_DressGrowShafts(def, run, stage);
            break;
        case PORT_DRESS_WIND: {
            float way = (float)def->direction * PI_F / DEGREES_HALF;

            g_dress.wind[0] = port_DressCos(way);
            g_dress.wind[1] = port_DressSin(way);
            g_dress.wind[2] = (float)def->strength / PORT_DRESSING_ONE;
            g_dress.wind[3] = (float)def->gusts / PORT_DRESSING_ONE;
            continue;
        }
        default:
            continue;
        }
        counts[def->kind] += run->count;
        g_dress.run_count++;
    }
    port_DressForgetObjs();
    port_DressMakeOrders();
    glBindBuffer(GL_ARRAY_BUFFER, g_dress.mesh_buffer);
    glBufferData(GL_ARRAY_BUFFER,
                 (GLsizeiptr)((size_t)(g_dress.mesh_vertex_count > 0
                                           ? g_dress.mesh_vertex_count
                                           : 1) *
                              sizeof(DressVertex)),
                 g_dress.mesh_vertices, GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    snprintf(g_dress.news, sizeof(g_dress.news),
             "dressing: stage %d grown from %d blocks: %d tufts of grass (%d "
             "past the edge), %d bushes, %d reeds, %d flowers, %d vertices of "
             "water and meshes, %d particles, %d shafts of light",
             stage, set->count, counts[PORT_DRESS_GRASS], g_dress.edge_grown,
             counts[PORT_DRESS_BUSH], counts[PORT_DRESS_REEDS],
             counts[PORT_DRESS_FLOWERS], g_dress.mesh_vertex_count,
             counts[PORT_DRESS_PARTICLES], counts[PORT_DRESS_SHAFTS]);
    g_dress.has_news = TRUE;
}

/* The stage's set, grown if it has not been for this ground: NULL where
 * nothing is to be drawn. */
static const PortDressSet *port_DressNow(void) {
    s32 stage = port_RemasterStageNumber();
    const PortDressSet *set;

    if (!g_dress.is_started || !g_dress.is_on || g_dress.tri_count == 0) {
        return NULL;
    }
    set = port_DressingOfStage(stage);
    if (set == NULL || set->count == 0) {
        return NULL;
    }
    if (g_dress.grown_serial != g_dress.ground_serial ||
        g_dress.grown_stage != stage || g_dress.grown_set != set ||
        g_dress.grown_edge != port_GlStageEdgeIsShown()) {
        port_DressGrow(set, stage);
    }
    return set;
}

s32 port_GlDressingIsShown(void) { return port_DressNow() != NULL; }

void port_GlDressingPrepare(void) { (void)port_DressNow(); }

s32 port_GlDressingWeather(float *wind, s32 *is_raining) {
    const PortDressSet *set;
    s32 i;

    wind[0] = 0.87f;
    wind[1] = 0.5f;
    wind[2] = 0.5f;
    wind[3] = 0.33f;
    *is_raining = FALSE;
    if (!g_dress.is_started || !g_dress.is_on) {
        return FALSE;
    }
    set = port_DressingOfStage(port_RemasterStageNumber());
    if (set == NULL || set->count == 0) {
        return FALSE;
    }
    for (i = 0; i < set->count; i++) {
        const PortDressDef *def = &set->block[i];

        if (def->kind == PORT_DRESS_WIND) {
            float way = (float)def->direction * PI_F / DEGREES_HALF;

            wind[0] = port_DressCos(way);
            wind[1] = port_DressSin(way);
            wind[2] = (float)def->strength / PORT_DRESSING_ONE;
            wind[3] = (float)def->gusts / PORT_DRESSING_ONE;
        } else if (def->kind == PORT_DRESS_PARTICLES &&
                   def->subkind == PORT_PARTICLES_RAIN) {
            *is_raining = TRUE;
        }
    }
    return TRUE;
}

void port_GlDressingHiddenPieces(u32 *words, s32 count) {
    s32 i;

    for (i = 0; i < count; i++) {
        words[i] = 0;
    }
    if (port_DressNow() == NULL) {
        return;
    }
    for (i = 0; i < count && i < 2; i++) {
        words[i] = g_dress.hidden[i];
    }
}

/* ---- the frame: what pushes, the dust, the ripples ---- */

static void port_DressAddDust(
    float x, float y, float z, const float *way, const u8 *rgb, float clock) {
    DressDust *d = &g_dress.dust[g_dress.dust_next];

    d->at[0] = x;
    d->at[1] = y;
    d->at[2] = z;
    d->at[3] = clock;
    d->way[0] = way[0];
    d->way[1] = way[1];
    d->way[2] = way[2];
    d->way[3] = 30.0f + 30.0f * port_DressRandom(&g_dress.seed);
    d->color[0] = rgb[0];
    d->color[1] = rgb[1];
    d->color[2] = rgb[2];
    d->color[3] =
        (u8)(12 + 10 * port_DressRandom(&g_dress.seed)); /* 1.2 to 2.2 s */
    g_dress.dust_next = (g_dress.dust_next + 1) % DUST_MOST;
    if (g_dress.dust_used < DUST_MOST) {
        g_dress.dust_used++;
    }
}

/* The particles block of the stage that is dust, or NULL. */
static const PortDressDef *port_DressDust(const PortDressSet *set) {
    s32 i;

    for (i = 0; i < set->count; i++) {
        if (set->block[i].kind == PORT_DRESS_PARTICLES &&
            set->block[i].subkind == PORT_PARTICLES_DUST) {
            return &set->block[i];
        }
    }
    return NULL;
}

/* Whether a place is in the water, and its height. */
static s32 port_DressInWater(
    const PortDressSet *set, float x, float y, float z, float *water_y) {
    s32 i;

    for (i = 0; i < set->count; i++) {
        const PortDressDef *def = &set->block[i];

        if (def->kind == PORT_DRESS_WATER &&
            port_DressInside(def->area, def->area_count, x, z) &&
            y > (float)def->at[1] - 300.0f && y < (float)def->at[1] + 900.0f) {
            *water_y = (float)def->at[1];
            return TRUE;
        }
    }
    return FALSE;
}

static float port_DressClock(void) {
    return port_GlLightsClock() / FRAMES_A_SECOND;
}

void port_GlDressingFrame(void) {
    const PortDressSet *set = port_DressNow();
    PortSeeFighter now[PORT_SEE_FIGHTERS];
    s32 count;
    s32 i;
    s32 h;
    float clock = port_DressClock();
    const PortDressDef *dust;

    g_dress.pusher_count = 0;
    g_dress.slash_count = 0;
    if (set == NULL) {
        g_dress.fighter_counts[0] = 0;
        return;
    }
    g_dress.frames++;
    dust = port_DressDust(set);
    count = port_GlSeeFightersAlways(now);
    /* each fighter: where he is, and where he was (the grass rises again
     * behind him); his step's dust and ripples, by how far he moved */
    for (i = 0; i < count; i++) {
        float dx = 0.0f;
        float dz = 0.0f;
        float speed = 0.0f;
        float feet = now[i].bottom;
        float water_y;

        if (i < g_dress.fighter_counts[0]) {
            dx = now[i].x - g_dress.fighters[0][i].x;
            dz = now[i].z - g_dress.fighters[0][i].z;
            speed = port_DressRoot(dx * dx + dz * dz);
        }
        if (speed > 400.0f) {
            speed = 0.0f; /* a cut: the fighters placed again */
        }
        if (dust != NULL && speed > STEP_SPEED &&
            port_DressRandom(&g_dress.seed) < 0.12f + speed * 0.01f) {
            float rgb[3];
            float y;
            float level;
            s32 is_piece;
            u8 color[3];
            float way[3];
            s32 k;
            s32 puffs = 2 + (s32)(speed / 15.0f);

            if (port_DressGroundAt(
                    now[i].x, now[i].z, &y, &level, rgb, &is_piece) &&
                port_DressGroundIs(rgb, dust->on) &&
                (dust->area_count == 0 ||
                 port_DressInside(
                     dust->area, dust->area_count, now[i].x, now[i].z))) {
                for (k = 0; k < 3; k++) {
                    float c = dust->has_color
                                  ? (float)dust->color[k] / CHANNEL_MOST
                                  : (rgb[0] < 0.0f ? 0.5f : rgb[k] * 1.15f);

                    color[k] = port_DressByte(c);
                }
                for (k = 0; k < puffs && k < 6; k++) {
                    float a = port_DressRandom(&g_dress.seed) * 2.0f * PI_F;
                    float out =
                        60.0f + 120.0f * port_DressRandom(&g_dress.seed);

                    way[0] = port_DressCos(a) * out - dx * 6.0f;
                    way[1] = -40.0f - 90.0f * port_DressRandom(&g_dress.seed);
                    way[2] = port_DressSin(a) * out - dz * 6.0f;
                    port_DressAddDust(
                        now[i].x + port_DressCos(a) * 120.0f, y - 20.0f,
                        now[i].z + port_DressSin(a) * 120.0f, way, color,
                        clock);
                }
            }
        }
        if (port_DressInWater(set, now[i].x, feet, now[i].z, &water_y) &&
            (speed > STEP_SPEED ? g_dress.frames % 9 == 0
                                : g_dress.frames % 50 == 0)) {
            float *r = g_dress.ripples[g_dress.ripple_next];

            r[0] = now[i].x;
            r[1] = now[i].z;
            r[2] = clock;
            r[3] = speed > STEP_SPEED ? 1.0f : 0.4f;
            g_dress.ripple_next = (g_dress.ripple_next + 1) % RIPPLES_MOST;
        }
    }
    /* history: every few frames the oldest goes */
    if (g_dress.frames % PUSH_HISTORY_FRAMES == 0) {
        for (h = PUSH_HISTORY - 1; h > 0; h--) {
            memcpy(g_dress.fighters[h], g_dress.fighters[h - 1],
                   sizeof(g_dress.fighters[h]));
            g_dress.fighter_counts[h] = g_dress.fighter_counts[h - 1];
        }
    }
    memcpy(g_dress.fighters[0], now, sizeof(now));
    g_dress.fighter_counts[0] = count;
    for (h = 0; h < PUSH_HISTORY; h++) {
        for (i = 0; i < g_dress.fighter_counts[h] &&
                    g_dress.pusher_count < PUSHERS_MOST - SLASHES_MOST;
             i++) {
            const PortSeeFighter *f = &g_dress.fighters[h][i];
            float *p = g_dress.pushers[g_dress.pusher_count];
            float *w = g_dress.push_ways[g_dress.pusher_count];

            p[0] = f->x;
            p[1] = f->bottom;
            p[2] = f->z;
            p[3] = f->radius * FEET_REACH * (1.0f + 0.25f * (float)h);
            w[0] = 0.0f;
            w[1] = 0.0f;
            w[2] = 1.0f - 0.3f * (float)h;
            w[3] = 0.0f;
            g_dress.pusher_count++;
        }
    }
    /* the slashes: a weapon's hand that moves fast near the ground sweeps
     * the grass its way */
    {
        s32 weapons = 0;
        const PortFighterWeapon *weapon = port_GetFighterWeapons(&weapons);
        u32 serial = port_FighterSerial();
        s32 n = 0;

        for (i = 0; weapon != NULL && i < weapons && i < PORT_FIGHTER_WEAPONS;
             i++) {
            float at[3];
            float way[3];
            float speed;
            float lowest = -1e30f;
            s32 f;
            s32 k;

            if (serial - weapon[i].serial > 1) {
                continue;
            }
            for (k = 0; k < 3; k++) {
                at[k] = (float)weapon[i].world.t[k];
                way[k] = i < g_dress.weapon_count
                             ? at[k] - g_dress.weapon_at[i][k]
                             : 0.0f;
                g_dress.weapon_at[i][k] = at[k];
            }
            speed = port_DressRoot(way[0] * way[0] + way[2] * way[2]);
            for (f = 0; f < count; f++) {
                lowest = now[f].bottom > lowest ? now[f].bottom : lowest;
            }
            if (speed < SLASH_SPEED || speed > 2000.0f ||
                at[1] < lowest - PUSH_HEIGHT - 400.0f ||
                g_dress.pusher_count >= PUSHERS_MOST) {
                continue;
            }
            {
                float *p = g_dress.pushers[g_dress.pusher_count];
                float *w = g_dress.push_ways[g_dress.pusher_count];

                p[0] = at[0] + way[0] * 6.0f;
                p[1] = lowest;
                p[2] = at[2] + way[2] * 6.0f;
                p[3] = 900.0f;
                w[0] = way[0] / speed;
                w[1] = way[2] / speed;
                w[2] = speed > 120.0f ? 1.0f : speed / 120.0f;
                w[3] = 1.0f;
                g_dress.pusher_count++;
                n++;
            }
        }
        g_dress.weapon_count =
            weapons < PORT_FIGHTER_WEAPONS ? weapons : PORT_FIGHTER_WEAPONS;
        g_dress.slash_count = n;
    }
}

/* ---- drawing ---- */

/* Whether a block is shown at the time of day chosen (its `times`). */
static s32 port_DressShownNow(const PortDressDef *def) {
    return def->times == 0 || port_GlTimeLightGain(def->times) > 0.0f;
}

static void port_DressUniforms(
    const DressAt *at, const PortGlDressingView *view) {
    const void *setup = port_GlTimeTileLights();
    const PortGlTime *look = port_GlTime();
    GLfloat light[9];
    GLfloat color[9];
    GLfloat back[3];
    GLfloat fog[4];

    glUniformMatrix3fv(at->view, 1, GL_FALSE, view->view);
    glUniform3f(at->camera, view->camera[0], view->camera[1], view->camera[2]);
    glUniform3f(at->eye, view->camera[0], view->camera[1], view->camera[2]);
    glUniform1f(at->h, view->h);
    glUniform2f(at->screen, view->screen[0], view->screen[1]);
    glUniform2f(at->target, view->target[0], view->target[1]);
    glUniform2f(at->scale, view->scale[0], view->scale[1]);
    glUniform1f(at->near_plane, view->near_plane);
    glUniform1f(at->depth, view->depth);
    glUniform1i(at->depth_shift, view->depth_shift);
    glUniform1i(at->fog_levels, view->fog_levels);
    glUniform1iv(at->fog_slot, 32, view->fog_slot);
    /* the fog: the time's, or the game's own towards its black distance */
    fog[0] = look->on ? look->fog[0] : 0.0f;
    fog[1] = look->on ? look->fog[1] : 0.0f;
    fog[2] = look->on ? look->fog[2] : 0.0f;
    fog[3] = look->on ? look->fog_amount : 1.0f;
    glUniform4fv(at->fog_color, 1, fog);
    if (setup != NULL) {
        port_GlTimeSetupFloats(setup, light, color, back);
        glUniformMatrix3fv(at->light, 1, GL_TRUE, light);
        glUniformMatrix3fv(at->color, 1, GL_TRUE, color);
        glUniform3f(at->back, back[0], back[1], back[2]);
    }
    glUniform1i(at->tone_on, port_GlPostToneIsOn());
    glUniform1f(at->clock, port_DressClock());
    glUniform4f(at->wind, g_dress.wind[0], g_dress.wind[1], g_dress.wind[2],
                g_dress.wind[3]);
    glUniform3f(
        at->right, view->rotation[0], view->rotation[1], view->rotation[2]);
    glUniform3f(
        at->down, view->rotation[3], view->rotation[4], view->rotation[5]);
    port_GlSunBind(&at->sun);
    port_GlLightsBind(&at->lights);
}

static void port_DressThingFormat(s32 first) {
    const DressThing *one = (const DressThing *)NULL + first;

    glBindVertexArray(g_dress.thing_array);
    glBindBuffer(GL_ARRAY_BUFFER, g_dress.thing_buffer);
    glVertexAttribPointer(
        0, 4, GL_FLOAT, GL_FALSE, (GLsizei)sizeof(DressThing), one->root);
    glVertexAttribPointer(
        1, 4, GL_FLOAT, GL_FALSE, (GLsizei)sizeof(DressThing), one->shape);
    glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE,
                          (GLsizei)sizeof(DressThing), one->color);
}

/* Whether a mesh casts now: not one of a piece the game has cut down or
 * changed (PortGlDressingView's `standing`). */
static s32 port_DressMeshStands(const PortDressDef *def) {
    return def->piece < 0 || def->piece >= 64 ||
           (g_dress.standing[def->piece >> 5] & (1u << (def->piece & 31))) != 0;
}

/* An ordering-table slot of a depth in the world's units over eight, as
 * the mesh's shader works it out (gl_stage.c, `slot_scaled`). */
static s32 port_DressSlotScaled(s32 scaled) {
    s32 octave = scaled >> 11;
    s32 fraction = (scaled & 2047) - 4096;

    return (fraction >> (octave & 31)) & 4095;
}

/* ... and is in the picture: where the game queued its piece this frame,
 * and as the ground's mesh draws the piece itself (gl_stage.c): not where
 * the piece, sorted at its middle's depth, is nearer than the frame's
 * cutoff, which the game leaves out (a bamboo culm right by the camera). */
static s32 port_DressMeshShown(
    const PortDressDef *def, const PortGlDressingView *view) {
    float lo[3];
    float hi[3];
    float z = 0.0f;
    s32 k;

    if (def->piece < 0 || def->piece >= 64) {
        return TRUE;
    }
    if ((g_dress.queued[def->piece >> 5] & (1u << (def->piece & 31))) == 0) {
        return FALSE;
    }
    if (!port_DressPieceBox(def->piece, lo, hi)) {
        return TRUE;
    }
    for (k = 0; k < 3; k++) {
        z += view->rotation[6 + k] * (0.5f * (lo[k] + hi[k]) - view->camera[k]);
    }
    return z > 0.0f && port_DressSlotScaled((s32)z >> 3) >= view->cutoff;
}

/* What of a span the foliage's vertex shader draws, seen from `eye` and
 * thinned from `thin` (its u_camera and u_thin): how many of its first
 * things, the rest thinned away wherever in the span they stand (its
 * things are in the order they are thinned in), and of a tuft of grass
 * how many blades (`blades`). By the span's nearest point, which is
 * nearer than any of its things, and a unit nearer still for the card's
 * rounding: what is left out the card would have thrown away. */
static s32 port_DressSpanKept(
    const DressSpan *span, const float *eye, float thin, s32 *blades) {
    float d2 = 0.0f;
    float near;
    float keep;
    u32 most;
    s32 low = 0;
    s32 high = span->count;
    s32 k;

    for (k = 0; k < 3; k++) {
        float at = eye[k] < span->lo[k]   ? span->lo[k]
                   : eye[k] > span->hi[k] ? span->hi[k]
                                          : eye[k];

        d2 += (at - eye[k]) * (at - eye[k]);
    }
    near = port_DressRoot(d2) - 1.0f;
    *blades = near > 1.4f * thin ? 3 : near > 0.8f * thin ? 5 : GRASS_BLADES;
    keep = 1.7f - near / thin;
    if (keep >= 1.0f || !span->is_thinned) {
        return span->count;
    }
    keep = keep < 0.15f ? 0.15f : keep;
    most = (u32)(keep * 16777216.0f) + 2u;
    /* the first thing past `most` */
    while (low < high) {
        s32 middle = (low + high) / 2;

        if (port_DressThinOf(&g_dress.things[span->first + middle]) > most) {
            high = middle;
        } else {
            low = middle + 1;
        }
    }
    return low;
}

/* Whether a box of the world lies wholly outside the picture through
 * `view`: every corner beyond one side of it, or nearer than the near
 * plane, as dress_project puts a place in the picture (its clip x and y
 * within its w, its z over -w). */
static s32 port_DressBoxUnseen(
    const PortGlDressingView *view, const float *lo, const float *hi) {
    s32 out[5] = {0, 0, 0, 0, 0};
    s32 c;

    for (c = 0; c < 8; c++) {
        float d[3];
        float v[3];
        float clip[2];
        s32 r;
        s32 k;

        d[0] = ((c & 1) ? hi[0] : lo[0]) - view->camera[0];
        d[1] = ((c & 2) ? hi[1] : lo[1]) - view->camera[1];
        d[2] = ((c & 4) ? hi[2] : lo[2]) - view->camera[2];
        for (r = 0; r < 3; r++) {
            v[r] = 0.0f;
            for (k = 0; k < 3; k++) {
                v[r] += view->view[k * 3 + r] * d[k];
            }
        }
        for (k = 0; k < 2; k++) {
            clip[k] =
                (2.0f * view->scale[k] * view->h * v[k] +
                 (2.0f * view->scale[k] * view->screen[k] + 1.0f) * v[2]) /
                    view->target[k] -
                v[2];
        }
        out[0] += clip[0] < -v[2];
        out[1] += clip[0] > v[2];
        out[2] += clip[1] < -v[2];
        out[3] += clip[1] > v[2];
        out[4] += v[2] - view->near_plane < -v[2];
    }
    for (c = 0; c < 5; c++) {
        if (out[c] == 8) {
            return TRUE;
        }
    }
    return FALSE;
}

/* How much more than its roots' reach a block's square's box may hold of
 * its things: as much again, more for a wider kind, for a lean, a push or a
 * bloom. */
static float port_DressLeanReach(const PortDressDef *def) {
    return ((float)def->height[1] + TUFT_REACH) *
           (def->width > PORT_DRESSING_ONE
                ? (float)def->width / PORT_DRESSING_ONE
                : 1.0f);
}

/* A square of foliage in the picture: where its things begin in the
 * buffer, how many are drawn and how many blades of a tuft
 * (port_DressSpanKept), and how far its middle is from the camera,
 * squared. */
typedef struct {
    float far_off;
    s32 first;
    s32 count;
    s32 blades;
} DressSeen;

static DressSeen g_dress_seen[SPANS_MOST];

/* The copy of the things whose squares are in order along the way nearest
 * to the one from `eye` to a square's middle (port_DressMakeOrders), as
 * the number of things it begins at: a square of it is drawn nearest
 * first. The buffer as it is where there are no copies. */
static s32 port_DressOrderFrom(const DressSpan *span, const float *eye) {
    float x = 0.5f * (span->lo[0] + span->hi[0]) - eye[0];
    float z = 0.5f * (span->lo[2] + span->hi[2]) - eye[2];
    float most = 0.0f;
    s32 best = 0;
    s32 way;

    if (!g_dress.is_ordered) {
        return 0;
    }
    for (way = 0; way < ORDERS; way++) {
        float d = x * g_dress_order_way[way][0] + z * g_dress_order_way[way][1];

        if (way == 0 || d > most) {
            most = d;
            best = way;
        }
    }
    return (1 + best) * g_dress.thing_count;
}

/* The foliage of a run that is in the picture, drawn: its squares
 * (DressSpan) whose boxes, grown by `grow` more for what a blade's lean, a
 * push or a bloom may reach past a root's own reach, are not wholly
 * outside it, the nearest first, so that a blade hidden behind nearer ones
 * is turned away by the depth before it is shaded; of each, only the
 * things and blades the vertex shader does not thin away. A block none of
 * whose things is in a square (there were no squares left) is drawn whole.
 * The things drawn; the triangles added to the picture's count, of a thing
 * `vertices` (its blades all drawn). */
static s32 port_DressDrawRunSeen(const PortGlDressingView *view, s32 run_at,
                                 s32 kind, float grow, s32 vertices) {
    const DressRun *run = &g_dress.runs[run_at];
    s32 seen = 0;
    s32 drawn = 0;
    s32 covered = 0;
    s32 i;

    for (i = 0; i < g_dress.span_count; i++) {
        const DressSpan *span = &g_dress.spans[i];
        float lo[3];
        float hi[3];
        float far_off = 0.0f;
        s32 k;
        s32 at;
        s32 kept;
        s32 blades;

        if (span->run != run_at) {
            continue;
        }
        covered += span->count;
        for (k = 0; k < 3; k++) {
            float d = 0.5f * (span->lo[k] + span->hi[k]) - view->camera[k];

            lo[k] = span->lo[k] - grow;
            hi[k] = span->hi[k] + grow;
            far_off += d * d;
        }
        if (port_DressBoxUnseen(view, lo, hi)) {
            continue;
        }
        kept = port_DressSpanKept(span, view->camera, FOLIAGE_THIN, &blades);
        if (kept == 0) {
            continue;
        }
        /* (put in its place among the nearer and the farther) */
        for (at = seen; at > 0 && g_dress_seen[at - 1].far_off > far_off;
             at--) {
            g_dress_seen[at] = g_dress_seen[at - 1];
        }
        g_dress_seen[at].far_off = far_off;
        /* (all of the square's things, in the copy of its way: its things
         * are no longer in the order they are thinned in) */
        if (g_dress.is_ordered) {
            kept = span->count;
        }
        g_dress_seen[at].first =
            span->first + port_DressOrderFrom(span, view->camera);
        g_dress_seen[at].count = kept;
        g_dress_seen[at].blades = blades;
        seen++;
        drawn += kept;
    }
    if (covered == 0) {
        port_DressThingFormat(run->first);
        port_DressDrawThings(kind, run->count);
        g_dress.draws++;
        g_dress.triangles += (u32)(run->count * vertices / 3);
        return run->count;
    }
    for (i = 0; i < seen; i++) {
        const DressSeen *one = &g_dress_seen[i];

        port_DressThingFormat(one->first);
        port_DressDrawBlades(kind, one->count, one->blades);
        g_dress.draws++;
        g_dress.triangles +=
            (u32)(one->count *
                  (kind == 0 ? one->blades * BLADE_VERTICES(2) : vertices) / 3);
    }
    return drawn;
}

void port_GlDressingDrawSolid(const PortGlDressingView *view) {
    const PortDressSet *set = port_DressNow();
    s32 i;

    g_dress.drawn_things = 0;
    g_dress.triangles = 0;
    g_dress.draws = 0;
    if (set == NULL) {
        return;
    }
    g_dress.standing[0] = view->standing[0];
    g_dress.standing[1] = view->standing[1];
    g_dress.queued[0] = view->queued[0];
    g_dress.queued[1] = view->queued[1];
    PORT_GPU_BEGIN(PORT_GPU_DRESS);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    /* the foliage */
    glUseProgram(g_dress.foliage);
    port_DressUniforms(&g_dress.foliage_at, view);
    glUniform4fv(
        g_dress.foliage_at.push, g_dress.pusher_count, g_dress.pushers[0]);
    glUniform4fv(g_dress.foliage_at.push_way, g_dress.pusher_count,
                 g_dress.push_ways[0]);
    glUniform1i(g_dress.foliage_at.push_count, g_dress.pusher_count);
    glUniform1f(g_dress.foliage_at.thin, FOLIAGE_THIN);
    glUniform1f(g_dress.foliage_at.lift, FOLIAGE_SUN_LIFT);
    glUniform2f(g_dress.foliage_at.through, FOLIAGE_THROUGH, FOLIAGE_LAMP_GAIN);
    glUniform1i(g_dress.foliage_at.see_count, 0);
    /* the near plane, which the foliage's depth leaves to a clip distance */
    glEnable(GL_CLIP_DISTANCE0);
    for (i = 0; i < g_dress.run_count; i++) {
        const DressRun *run = &g_dress.runs[i];
        const PortDressDef *def = &set->block[run->block];
        s32 kind;
        s32 vertices;
        s32 drawn;

        if (run->is_mesh || run->count == 0 || !port_DressShownNow(def)) {
            continue;
        }
        switch (run->kind) {
        case PORT_DRESS_GRASS:
            kind = 0;
            vertices = GRASS_VERTICES;
            break;
        case PORT_DRESS_BUSH:
            kind = 1;
            vertices = BUSH_VERTICES;
            break;
        case PORT_DRESS_REEDS:
            kind = 2;
            vertices = REEDS_VERTICES;
            break;
        case PORT_DRESS_FLOWERS:
            kind = 3;
            vertices = FLOWER_VERTICES;
            break;
        default:
            continue;
        }
        glUniform1i(g_dress.foliage_at.kind, kind);
        glUniform1f(
            g_dress.foliage_at.sway, (float)def->sway / PORT_DRESSING_ONE);
        glUniform3f(
            g_dress.foliage_at.bloom,
            def->has_color ? (float)def->color[0] / CHANNEL_MOST : 0.92f,
            def->has_color ? (float)def->color[1] / CHANNEL_MOST : 0.62f,
            def->has_color ? (float)def->color[2] / CHANNEL_MOST : 0.78f);
        drawn = port_DressDrawRunSeen(
            view, i, kind, port_DressLeanReach(def), vertices);
        g_dress.drawn_things += (u32)drawn;
    }
    glDisable(GL_CLIP_DISTANCE0);
    /* the meshes */
    glUseProgram(g_dress.mesh);
    port_DressUniforms(&g_dress.mesh_at, view);
    glUniform1f(g_dress.mesh_at.lift, 0.0f);
    {
        PortSeeFighter fighters[PORT_SEE_FIGHTERS];
        GLfloat axis[4 * PORT_SEE_FIGHTERS];
        GLfloat radius[PORT_SEE_FIGHTERS];
        s32 count = port_GlSeeFighters(fighters);

        for (i = 0; i < PORT_SEE_FIGHTERS; i++) {
            axis[4 * i] = i < count ? fighters[i].x : 0.0f;
            axis[4 * i + 1] = i < count ? fighters[i].z : 0.0f;
            axis[4 * i + 2] = i < count ? fighters[i].top : 0.0f;
            axis[4 * i + 3] = i < count ? fighters[i].bottom : 0.0f;
            radius[i] = i < count ? fighters[i].radius : 0.0f;
        }
        glUniform1i(g_dress.mesh_at.see_count, count);
        glUniform4fv(g_dress.mesh_at.see_axis, PORT_SEE_FIGHTERS, axis);
        glUniform1fv(g_dress.mesh_at.see_radius, PORT_SEE_FIGHTERS, radius);
    }
    glBindVertexArray(g_dress.mesh_array);
    for (i = 0; i < g_dress.run_count; i++) {
        const DressRun *run = &g_dress.runs[i];
        const PortDressDef *def = &set->block[run->block];

        if (run->kind != PORT_DRESS_MESH || run->count == 0 ||
            !port_DressShownNow(def) || !port_DressMeshShown(def, view)) {
            continue;
        }
        glDrawArrays(GL_TRIANGLES, run->first, run->count);
        g_dress.drawn_things++;
        g_dress.triangles += (u32)(run->count / 3);
        g_dress.draws++;
    }
    glBindVertexArray(0);
    port_GlCountDraw(g_dress.triangles * 3, g_dress.draws);
    PORT_GPU_END();
}

/* Whether the stage grew any foliage. */
static s32 port_DressHasFoliage(void) {
    s32 i;

    for (i = 0; i < g_dress.run_count; i++) {
        if (!g_dress.runs[i].is_mesh && g_dress.runs[i].count > 0 &&
            (g_dress.runs[i].kind == PORT_DRESS_GRASS ||
             g_dress.runs[i].kind == PORT_DRESS_BUSH ||
             g_dress.runs[i].kind == PORT_DRESS_REEDS ||
             g_dress.runs[i].kind == PORT_DRESS_FLOWERS)) {
            return TRUE;
        }
    }
    return FALSE;
}

/* Whether a box is wholly outside a view (a face of a light's cube, a map
 * of the sun's): all its corners past one of the view's first `sides`
 * sides (left, right, bottom, top, near, far; the sun's maps clamp the
 * depth, so a caster past their near or far side still casts). `m` a
 * column after a column. */
static s32 port_DressBoxOutside(
    const float *m, const float *lo, const float *hi, s32 sides) {
    s32 out[6] = {0, 0, 0, 0, 0, 0};
    s32 c;

    for (c = 0; c < 8; c++) {
        float p[3];
        float clip[4];
        s32 r;

        p[0] = (c & 1) ? hi[0] : lo[0];
        p[1] = (c & 2) ? hi[1] : lo[1];
        p[2] = (c & 4) ? hi[2] : lo[2];
        for (r = 0; r < 4; r++) {
            clip[r] =
                m[r] * p[0] + m[4 + r] * p[1] + m[8 + r] * p[2] + m[12 + r];
        }
        out[0] += clip[0] < -clip[3];
        out[1] += clip[0] > clip[3];
        out[2] += clip[1] < -clip[3];
        out[3] += clip[1] > clip[3];
        out[4] += clip[2] < -clip[3];
        out[5] += clip[2] > clip[3];
    }
    for (c = 0; c < sides; c++) {
        if (out[c] == 8) {
            return TRUE;
        }
    }
    return FALSE;
}

u32 port_GlDressingDrawFoliageCasters(const float *matrix, const float *eye) {
    const PortDressSet *set = port_DressNow();
    const DressAt *at = &g_dress.foliage_caster_at;
    u32 triangles = 0;
    s32 covered;
    float grow;
    s32 i;
    s32 k;

    if (set == NULL || !g_dress.is_on || !port_DressHasFoliage()) {
        return 0;
    }
    glUseProgram(g_dress.foliage_caster);
    glUniform1i(g_dress.foliage_caster_at_cast, 1);
    glUniformMatrix4fv(g_dress.foliage_caster_at_sun, 1, GL_FALSE, matrix);
    glUniform3f(at->camera, eye[0], eye[1], eye[2]);
    glUniform1f(at->clock, port_DressClock());
    glUniform4f(at->wind, g_dress.wind[0], g_dress.wind[1], g_dress.wind[2],
                g_dress.wind[3]);
    glUniform4fv(at->push, g_dress.pusher_count, g_dress.pushers[0]);
    glUniform4fv(at->push_way, g_dress.pusher_count, g_dress.push_ways[0]);
    glUniform1i(at->push_count, g_dress.pusher_count);
    /* thinned sooner than in the picture: a tuft's shadow far off is a
     * texel or two of the map */
    glUniform1f(at->thin, FOLIAGE_CAST_THIN);
    for (i = 0; i < g_dress.run_count; i++) {
        const DressRun *run = &g_dress.runs[i];
        const PortDressDef *def = &set->block[run->block];
        s32 kind;
        s32 vertices;

        if (run->is_mesh || run->count == 0 || !port_DressShownNow(def)) {
            continue;
        }
        switch (run->kind) {
        case PORT_DRESS_GRASS:
            kind = 0;
            vertices = GRASS_VERTICES;
            break;
        case PORT_DRESS_BUSH:
            kind = 1;
            vertices = BUSH_VERTICES;
            break;
        case PORT_DRESS_REEDS:
            kind = 2;
            vertices = REEDS_VERTICES;
            break;
        case PORT_DRESS_FLOWERS:
            kind = 3;
            vertices = FLOWER_VERTICES;
            break;
        default:
            continue;
        }
        glUniform1i(at->kind, kind);
        glUniform1f(at->sway, (float)def->sway / PORT_DRESSING_ONE);
        /* its squares the map sees across the sun's way, of each what the
         * vertex shader does not thin away; a block in no square whole */
        covered = 0;
        grow = port_DressLeanReach(def);
        for (k = 0; k < g_dress.span_count; k++) {
            const DressSpan *span = &g_dress.spans[k];
            float lo[3];
            float hi[3];
            s32 blades;
            s32 kept;
            s32 c;

            if (span->run != i) {
                continue;
            }
            covered += span->count;
            for (c = 0; c < 3; c++) {
                lo[c] = span->lo[c] - grow;
                hi[c] = span->hi[c] + grow;
            }
            if (port_DressBoxOutside(matrix, lo, hi, 4)) {
                continue;
            }
            kept = port_DressSpanKept(span, eye, FOLIAGE_CAST_THIN, &blades);
            if (kept == 0) {
                continue;
            }
            port_DressThingFormat(span->first);
            port_DressDrawBlades(kind, kept, blades);
            triangles +=
                (u32)(kept *
                      (kind == 0 ? blades * BLADE_VERTICES(2) : vertices) / 3);
        }
        if (covered == 0) {
            port_DressThingFormat(run->first);
            port_DressDrawThings(kind, run->count);
            triangles += (u32)(run->count * vertices / 3);
        }
    }
    glBindVertexArray(0);
    return triangles;
}

u32 port_GlDressingDrawLightCasters(const float *matrix, const float *place) {
    const PortDressSet *set = port_DressNow();
    const DressAt *at = &g_dress.foliage_caster_at;
    u32 triangles = 0;
    s32 last_run = -1;
    s32 i;

    if (set == NULL || !g_dress.is_on || g_dress.span_count == 0) {
        return 0;
    }
    glUseProgram(g_dress.foliage_caster);
    glUniform1i(g_dress.foliage_caster_at_cast, 1);
    glUniformMatrix4fv(g_dress.foliage_caster_at_sun, 1, GL_FALSE, matrix);
    /* thinned by the distance from the light, as the sun's by the camera's */
    glUniform3f(at->camera, place[0], place[1], place[2]);
    glUniform1f(at->clock, port_DressClock());
    glUniform4f(at->wind, g_dress.wind[0], g_dress.wind[1], g_dress.wind[2],
                g_dress.wind[3]);
    glUniform4fv(at->push, g_dress.pusher_count, g_dress.pushers[0]);
    glUniform4fv(at->push_way, g_dress.pusher_count, g_dress.push_ways[0]);
    glUniform1i(at->push_count, g_dress.pusher_count);
    glUniform1f(at->thin, FOLIAGE_LIGHT_THIN);
    for (i = 0; i < g_dress.span_count; i++) {
        const DressSpan *span = &g_dress.spans[i];
        const DressRun *run = &g_dress.runs[span->run];
        const PortDressDef *def = &set->block[run->block];
        float near[3];
        float d2 = 0.0f;
        s32 k;
        s32 vertices;
        s32 kept;
        s32 blades;

        /* within the light's reach, and the face's view */
        for (k = 0; k < 3; k++) {
            near[k] = place[k] < span->lo[k]   ? span->lo[k]
                      : place[k] > span->hi[k] ? span->hi[k]
                                               : place[k];
            d2 += (near[k] - place[k]) * (near[k] - place[k]);
        }
        if (d2 >= place[3] * place[3] || !port_DressShownNow(def) ||
            port_DressBoxOutside(matrix, span->lo, span->hi, 6)) {
            continue;
        }
        kept = port_DressSpanKept(span, place, FOLIAGE_LIGHT_THIN, &blades);
        if (kept == 0) {
            continue;
        }
        vertices = run->kind == PORT_DRESS_BUSH      ? BUSH_VERTICES
                   : run->kind == PORT_DRESS_REEDS   ? REEDS_VERTICES
                   : run->kind == PORT_DRESS_FLOWERS ? FLOWER_VERTICES
                                                     : GRASS_VERTICES;
        if (span->run != last_run) {
            last_run = span->run;
            glUniform1i(at->kind, run->kind == PORT_DRESS_BUSH      ? 1
                                  : run->kind == PORT_DRESS_REEDS   ? 2
                                  : run->kind == PORT_DRESS_FLOWERS ? 3
                                                                    : 0);
            glUniform1f(at->sway, (float)def->sway / PORT_DRESSING_ONE);
        }
        port_DressThingFormat(span->first);
        port_DressDrawBlades(
            run->kind == PORT_DRESS_BUSH      ? 1
            : run->kind == PORT_DRESS_REEDS   ? 2
            : run->kind == PORT_DRESS_FLOWERS ? 3
                                              : 0,
            kept, blades);
        triangles +=
            (u32)(kept *
                  (run->kind == PORT_DRESS_GRASS ? blades * BLADE_VERTICES(2)
                                                 : vertices) /
                  3);
    }
    glBindVertexArray(0);
    return triangles;
}

u32 port_GlDressingDrawSunCasters(const float *matrix) {
    const PortDressSet *set = port_DressNow();
    u32 triangles = 0;
    s32 i;

    if (set == NULL || g_dress.mesh_vertex_count == 0) {
        return 0;
    }
    glUseProgram(g_dress.caster);
    glUniformMatrix4fv(g_dress.caster_at_sun, 1, GL_FALSE, matrix);
    glBindVertexArray(g_dress.mesh_array);
    for (i = 0; i < g_dress.run_count; i++) {
        const DressRun *run = &g_dress.runs[i];

        if (run->kind != PORT_DRESS_MESH || run->count == 0 ||
            !port_DressShownNow(&set->block[run->block]) ||
            !port_DressMeshStands(&set->block[run->block])) {
            continue;
        }
        glDrawArrays(GL_TRIANGLES, run->first, run->count);
        triangles += (u32)(run->count / 3);
    }
    glBindVertexArray(0);
    return triangles;
}

void port_GlDressingWarmCasters(void) {
    if (!g_dress.is_started || !g_dress.is_on) {
        return;
    }
    /* a triangle of three corners at nought: no texel of the map */
    glUseProgram(g_dress.foliage_caster);
    glUniform1i(g_dress.foliage_caster_at_cast, 1);
    glBindVertexArray(g_dress.dust_array);
    glDrawArraysInstanced(GL_TRIANGLES, 0, 3, 1);
    glUseProgram(g_dress.caster);
    glBindVertexArray(g_dress.empty_array);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
}

static s32 port_DressMistBuffers(s32 w, s32 h);

void port_GlDressingWarm(void) {
    static const float nought[3 * sizeof(DressVertex) / sizeof(float)];
    static s32 is_warm;
    PortGlPicture picture;
    GLint box[4];
    GLboolean was_scissor;

    if (is_warm || !g_dress.is_started || !g_dress.is_on) {
        return;
    }
    port_GlGetPicture(&picture);
    if (picture.framebuffer == 0) {
        return;
    }
    is_warm = TRUE;
    /* the meshes' corners, where none are grown yet: three of nought, which
     * the first grown set's own replace */
    if (g_dress.mesh_vertex_count == 0) {
        glBindBuffer(GL_ARRAY_BUFFER, g_dress.mesh_buffer);
        glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)sizeof(nought), nought,
                     GL_DYNAMIC_DRAW);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }
    was_scissor = glIsEnabled(GL_SCISSOR_TEST);
    glGetIntegerv(GL_SCISSOR_BOX, box);
    glBindFramebuffer(GL_FRAMEBUFFER, picture.framebuffer);
    /* every program drawn once in its own state, through a scissor of no
     * pixel: nothing of the picture is touched */
    glEnable(GL_SCISSOR_TEST);
    glScissor(0, 0, 0, 0);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glUseProgram(g_dress.foliage);
    port_GlSunBind(&g_dress.foliage_at.sun);
    port_GlLightsBind(&g_dress.foliage_at.lights);
    /* the dust's corners are laid out as a thing's, one an instance */
    glBindVertexArray(g_dress.dust_array);
    glDrawArraysInstanced(GL_TRIANGLES, 0, 3, 1);
    glUseProgram(g_dress.mesh);
    port_GlSunBind(&g_dress.mesh_at.sun);
    port_GlLightsBind(&g_dress.mesh_at.lights);
    glBindVertexArray(g_dress.mesh_array);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glBlendEquation(GL_FUNC_ADD);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
    glUseProgram(g_dress.water);
    port_GlSunBind(&g_dress.water_at.sun);
    port_GlLightsBind(&g_dress.water_at.lights);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glDisable(GL_BLEND);
    glColorMaski(0, GL_FALSE, GL_FALSE, GL_FALSE, GL_TRUE);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glColorMaski(0, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glEnable(GL_BLEND);
    glUseProgram(g_dress.particles);
    port_GlSunBind(&g_dress.particles_at.sun);
    port_GlLightsBind(&g_dress.particles_at.lights);
    glBindVertexArray(g_dress.empty_array);
    glDrawArraysInstanced(GL_TRIANGLES, 0, 6, 1);
    glBlendFuncSeparate(GL_ONE, GL_ONE, GL_ZERO, GL_ONE);
    glUseProgram(g_dress.shaft);
    port_GlSunBind(&g_dress.shaft_at.sun);
    port_GlLightsBind(&g_dress.shaft_at.lights);
    glDrawArrays(GL_TRIANGLES, 0, 36);
    /* the mist: gathered into its own buffers, nothing mixed, then mixed
     * over the picture with no depth test (port_DressDrawMist) */
    glDisable(GL_DEPTH_TEST);
    if (port_DressMistBuffers(picture.target_w, picture.target_h)) {
        glBindFramebuffer(GL_FRAMEBUFFER, g_dress.mist_framebuffer);
        glDisable(GL_BLEND);
        glUseProgram(g_dress.mist);
        port_GlSunBind(&g_dress.mist_at.sun);
        port_GlLightsBind(&g_dress.mist_at.lights);
        glDrawArrays(GL_TRIANGLES, 0, 36);
        glBindFramebuffer(GL_FRAMEBUFFER, picture.framebuffer);
        glEnable(GL_BLEND);
    }
    glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
    glUseProgram(g_dress.mist_up);
    port_GlSunBind(&g_dress.mist_up_at.sun);
    port_GlLightsBind(&g_dress.mist_up_at.lights);
    glDrawArrays(GL_TRIANGLES, 0, 36);
    /* the foliage as the sun and the lights see it: its depth alone */
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glColorMaski(0, GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    glUseProgram(g_dress.foliage_caster);
    glUniform1i(g_dress.foliage_caster_at_cast, 1);
    glBindVertexArray(g_dress.dust_array);
    glDrawArraysInstanced(GL_TRIANGLES, 0, 3, 1);
    glColorMaski(0, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_FALSE);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glBindVertexArray(0);
    glScissor(box[0], box[1], box[2], box[3]);
    if (!was_scissor) {
        glDisable(GL_SCISSOR_TEST);
    }
    port_GlForgetState();
}

/* A colour of a block (`color`), 0 to 1, or the one given. */
static void port_DressColorOf(
    const PortDressDef *def, float r, float g, float b, float *rgb) {
    rgb[0] = def->has_color ? (float)def->color[0] / CHANNEL_MOST : r;
    rgb[1] = def->has_color ? (float)def->color[1] / CHANNEL_MOST : g;
    rgb[2] = def->has_color ? (float)def->color[2] / CHANNEL_MOST : b;
}

/* The water's runs, each with its map; `pass` 0 their colour, 1 the post's
 * code of how much they reflect (gl_post.h), into the alpha alone. */
static void port_DressDrawWater(const PortDressSet *set, s32 pass) {
    const DressAt *at = &g_dress.water_at;
    s32 i;

    glUniform1i(at->pass, pass);
    glUniform1i(at->map, MAP_UNIT);
    glActiveTexture(GL_TEXTURE0 + MAP_UNIT);
    for (i = 0; i < g_dress.run_count; i++) {
        const DressRun *run = &g_dress.runs[i];
        const PortDressDef *def = &set->block[run->block];
        float rgb[3];
        float way;

        if (run->kind != PORT_DRESS_WATER || run->count == 0 || run->map < 0 ||
            !port_DressShownNow(def) || (pass == 1 && def->reflect == 0)) {
            continue;
        }
        port_DressColorOf(def, 0.10f, 0.22f, 0.28f, rgb);
        glUniform3f(at->water, rgb[0], rgb[1], rgb[2]);
        if (def->has_shallow) {
            glUniform3f(at->shallow, (float)def->shallow[0] / CHANNEL_MOST,
                        (float)def->shallow[1] / CHANNEL_MOST,
                        (float)def->shallow[2] / CHANNEL_MOST);
        } else {
            /* lighter and greener than the deep */
            glUniform3f(at->shallow, rgb[0] * 1.6f + 0.04f,
                        rgb[1] * 1.6f + 0.08f, rgb[2] * 1.4f + 0.06f);
        }
        glUniform1f(at->clarity, (float)def->clarity / PORT_DRESSING_ONE);
        glUniform1f(at->waves, (float)def->waves / PORT_DRESSING_ONE);
        glUniform1f(at->foam, (float)def->foam / PORT_DRESSING_ONE);
        glUniform1f(at->reflect, (float)def->reflect / PORT_DRESSING_ONE);
        glUniform1f(at->sky_amount, (float)def->sky / PORT_DRESSING_ONE);
        glUniform1f(at->puddles, (float)def->puddles / PORT_DRESSING_ONE);
        glUniform1f(at->rain, (float)def->rain / PORT_DRESSING_ONE);
        glUniform1i(
            at->mask_on, def->on != PORT_DRESS_ON_ANY && def->puddles == 0);
        way = (float)def->flow[0] * PI_F / DEGREES_HALF;
        glUniform3f(at->flow, port_DressCos(way), port_DressSin(way),
                    (float)def->flow[1]);
        glUniform4f(at->map_box, run->map_box[0], run->map_box[1],
                    run->map_box[2], run->map_box[3]);
        glBindTexture(GL_TEXTURE_2D, g_dress.maps[run->map]);
        glDrawArrays(GL_TRIANGLES, run->first, run->count);
        g_dress.triangles += (u32)(run->count / 3);
        g_dress.draws++;
    }
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);
}

/* A beam's box into a program's uniforms. */
static void port_DressBeamUniforms(const DressAt *at, const DressBeam *beam) {
    glUniform3f(at->beam_o, beam->o[0], beam->o[1], beam->o[2]);
    glUniform3f(at->beam_u, beam->u[0], beam->u[1], beam->u[2]);
    glUniform3f(at->beam_v, beam->v[0], beam->v[1], beam->v[2]);
    glUniform3f(at->beam_d, beam->d[0], beam->d[1], beam->d[2]);
    glUniformMatrix3fv(at->beam_inverse, 1, GL_FALSE, beam->inverse);
    glUniform1f(at->beam_floor, beam->floor_y);
}

/* How bright a beam is now: its light's gain at the time of day (0 where
 * the light is not lit), times the block's `glow`. */
static float port_DressBeamGain(
    const PortDressDef *def, const DressBeam *beam) {
    return port_GlTimeLightGain(beam->times) * (float)def->glow /
           PORT_DRESSING_ONE;
}

/* The shafts of light: each beam's box, the light gathered through it
 * added; then its motes. */
static void port_DressDrawShafts(
    const PortDressSet *set, const PortGlDressingView *view) {
    s32 i;
    s32 b;

    if (g_dress.beam_count == 0) {
        return;
    }
    glBlendFuncSeparate(GL_ONE, GL_ONE, GL_ZERO, GL_ONE);
    glUseProgram(g_dress.shaft);
    port_DressUniforms(&g_dress.shaft_at, view);
    {
        u32 texture = 0;
        float matrix[16];
        float a_b[2];
        s32 on = port_GlPostFighterDepthNow(&texture, matrix, a_b);

        glUniform1i(g_dress.shaft_at.fighter_on, on);
        if (on) {
            glActiveTexture(GL_TEXTURE0 + SHAFT_FIGHTER_UNIT);
            glBindTexture(GL_TEXTURE_2D, texture);
            glActiveTexture(GL_TEXTURE0);
            glUniform1i(g_dress.shaft_at.fighter, SHAFT_FIGHTER_UNIT);
            glUniformMatrix4fv(
                g_dress.shaft_at.fighter_matrix, 1, GL_FALSE, matrix);
            glUniform2f(g_dress.shaft_at.fighter_a_b, a_b[0], a_b[1]);
        }
    }
    glBindVertexArray(g_dress.empty_array);
    for (i = 0; i < g_dress.run_count; i++) {
        const DressRun *run = &g_dress.runs[i];
        const PortDressDef *def = &set->block[run->block];

        if (run->kind != PORT_DRESS_SHAFTS || !port_DressShownNow(def)) {
            continue;
        }
        for (b = run->first; b < run->first + run->count; b++) {
            const DressBeam *beam = &g_dress.beams[b];
            float gain = port_DressBeamGain(def, beam);

            if (gain <= 0.0f) {
                continue;
            }
            port_DressBeamUniforms(&g_dress.shaft_at, beam);
            glUniform3f(g_dress.shaft_at.beam_color, beam->color[0] * gain,
                        beam->color[1] * gain, beam->color[2] * gain);
            glDrawArrays(GL_TRIANGLES, 0, 36);
            g_dress.triangles += 12;
            g_dress.draws++;
        }
    }
    glActiveTexture(GL_TEXTURE0 + SHAFT_FIGHTER_UNIT);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);
    /* the motes in them */
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE, GL_ZERO, GL_ONE);
    glUseProgram(g_dress.particles);
    port_DressUniforms(&g_dress.particles_at, view);
    glUniform1i(g_dress.particles_at.kind, PARTICLES_SHAFT_MOTES);
    for (i = 0; i < g_dress.run_count; i++) {
        const DressRun *run = &g_dress.runs[i];
        const PortDressDef *def = &set->block[run->block];

        if (run->kind != PORT_DRESS_SHAFTS || def->count == 0 ||
            !port_DressShownNow(def)) {
            continue;
        }
        glUniform1f(g_dress.particles_at.size, SHAFT_MOTE_SIZE);
        for (b = run->first; b < run->first + run->count; b++) {
            const DressBeam *beam = &g_dress.beams[b];
            float gain = port_DressBeamGain(def, beam);

            if (gain <= 0.0f) {
                continue;
            }
            port_DressBeamUniforms(&g_dress.particles_at, beam);
            glUniform3f(g_dress.particles_at.beam_color,
                        beam->color[0] * gain * SHAFT_MOTE_GAIN,
                        beam->color[1] * gain * SHAFT_MOTE_GAIN,
                        beam->color[2] * gain * SHAFT_MOTE_GAIN);
            glUniform1f(g_dress.particles_at.glow, 1.0f);
            glDrawArraysInstanced(GL_TRIANGLES, 0, 6, def->count);
            g_dress.triangles += (u32)(def->count * 2);
            g_dress.draws++;
        }
    }
}

/* Whether a mist is shown now: a mist block grown with its map, at its
 * times. */
static s32 port_DressHasMist(const PortDressSet *set) {
    s32 i;

    for (i = 0; i < g_dress.run_count; i++) {
        const DressRun *run = &g_dress.runs[i];
        const PortDressDef *def = &set->block[run->block];

        if (run->kind == PORT_DRESS_PARTICLES &&
            def->subkind == PORT_PARTICLES_MIST && run->map >= 0 &&
            port_DressShownNow(def)) {
            return TRUE;
        }
    }
    return FALSE;
}

/* How far a mist's box of air reaches over its slab for the lamps' light in
 * it (m_lamps' haze): MIST_AIR where the picture just drawn had lights, so
 * that a lamp over the mist glows in the air about it; none where it had
 * none, and the box is the mist's own. */
static float port_DressMistAir(void) {
    return port_GlLightsLastCount() > 0 ? MIST_AIR : 0.0f;
}

/* Whether the eye is inside a mist's box of air (the mist's vertex shader's
 * corners: its area across, its slab up, `air` over it). */
static s32 port_DressEyeIsInside(
    const float *eye, const PortDressDef *def, const DressRun *run, float air) {
    float y_lo = run->slab[0] - air;
    float y_hi = run->slab[1];

    return eye[0] > (float)def->area[0][0] && eye[0] < (float)def->area[0][2] &&
           eye[2] > (float)def->area[0][1] && eye[2] < (float)def->area[0][3] &&
           eye[1] > y_lo && eye[1] < y_hi;
}

/* The mist's first pass's buffers, for a picture `w` by `h`: made, or made
 * again at another size. FALSE where they cannot be. */
static s32 port_DressMistBuffers(s32 w, s32 h) {
    static const GLenum both[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
    s32 low_w = (w + MIST_SHRINK - 1) / MIST_SHRINK;
    s32 low_h = (h + MIST_SHRINK - 1) / MIST_SHRINK;

    if (g_dress.mist_framebuffer == 0) {
        glGenFramebuffers(1, &g_dress.mist_framebuffer);
        glGenTextures(1, &g_dress.mist_low);
        glGenTextures(1, &g_dress.mist_end);
    }
    if (g_dress.mist_framebuffer == 0) {
        return FALSE;
    }
    if (low_w == g_dress.mist_w && low_h == g_dress.mist_h) {
        return TRUE;
    }
    g_dress.mist_w = low_w;
    g_dress.mist_h = low_h;
    glBindTexture(GL_TEXTURE_2D, g_dress.mist_low);
    glTexImage2D(
        GL_TEXTURE_2D, 0, GL_RGBA16F, low_w, low_h, 0, GL_RGBA, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glBindTexture(GL_TEXTURE_2D, g_dress.mist_end);
    glTexImage2D(
        GL_TEXTURE_2D, 0, GL_R32F, low_w, low_h, 0, GL_RED, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glBindTexture(GL_TEXTURE_2D, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, g_dress.mist_framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                           g_dress.mist_low, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D,
                           g_dress.mist_end, 0);
    glDrawBuffers(2, both);
    return TRUE;
}

/* What both of the mist's passes are given (MIST_FRAGMENT_BODY): the view,
 * the time's horizon, the fighters' depth, the ground's, the noise. */
static void port_DressMistUniforms(
    const DressAt *at, const PortGlDressingView *view, u32 ground_depth) {
    const PortGlTime *look = port_GlTime();
    u32 texture = 0;
    float matrix[16];
    float a_b[2];
    s32 on = port_GlPostFighterDepthNow(&texture, matrix, a_b);

    port_DressUniforms(at, view);
    /* the picture's lights: it has ended (port_GlShadowFinish) */
    port_GlLightsBindLast(&at->lights);
    if (look->on) {
        glUniform3f(
            at->sky_low, look->horizon[0], look->horizon[1], look->horizon[2]);
    } else {
        glUniform3f(
            at->sky_low, NIGHT_HORIZON_R, NIGHT_HORIZON_G, NIGHT_HORIZON_B);
    }
    glUniform1i(at->fighter_on, on);
    if (on) {
        glActiveTexture(GL_TEXTURE0 + SHAFT_FIGHTER_UNIT);
        glBindTexture(GL_TEXTURE_2D, texture);
        glUniform1i(at->fighter, SHAFT_FIGHTER_UNIT);
        glUniformMatrix4fv(at->fighter_matrix, 1, GL_FALSE, matrix);
        glUniform2f(at->fighter_a_b, a_b[0], a_b[1]);
    }
    glActiveTexture(GL_TEXTURE0 + MIST_SCENE_UNIT);
    glBindTexture(GL_TEXTURE_2D, ground_depth);
    glUniform1i(at->scene, MIST_SCENE_UNIT);
    glActiveTexture(GL_TEXTURE0 + MIST_NOISE_UNIT);
    glBindTexture(GL_TEXTURE_2D, g_dress.noise);
    glUniform1i(at->noise, MIST_NOISE_UNIT);
    glUniform1i(at->map, MAP_UNIT);
    glUniform1i(at->low, MIST_LOW_UNIT);
    glUniform1i(at->low_end, MIST_END_UNIT);
}

/* One block's box of air, its own uniforms given: of its faces only the
 * first the line of sight meets has its mist gathered, the near ones from
 * outside, the far ones from within, the others culled and not shaded only
 * to be thrown away. */
static void port_DressMistBox(const DressAt *at, const PortGlDressingView *view,
                              const PortDressDef *def, const DressRun *run) {
    float air = port_DressMistAir();
    float rgb[3];

    port_DressColorOf(def, 0.86f, 0.89f, 0.94f, rgb);
    glUniform3f(at->tint, rgb[0], rgb[1], rgb[2]);
    glUniform4f(at->area, (float)def->area[0][0], (float)def->area[0][1],
                (float)def->area[0][2], (float)def->area[0][3]);
    glUniform2f(at->slab, run->slab[0] - air, run->slab[1]);
    glUniform1f(at->mist_top, run->slab[0]);
    glUniform1f(at->top, (float)def->top);
    glUniform1f(at->size, (float)def->height[0]);
    /* how thick: its `glow` */
    glUniform1f(at->glow, (float)def->glow / PORT_DRESSING_ONE);
    glUniform4f(at->map_box, run->map_box[0], run->map_box[1], run->map_box[2],
                run->map_box[3]);
    glActiveTexture(GL_TEXTURE0 + MAP_UNIT);
    glBindTexture(GL_TEXTURE_2D, g_dress.maps[run->map]);
    glEnable(GL_CULL_FACE);
    glCullFace(port_DressEyeIsInside(view->camera, def, run, air) ? GL_BACK
                                                                  : GL_FRONT);
    glDrawArrays(GL_TRIANGLES, 0, 36);
    glCullFace(GL_BACK);
    glDisable(GL_CULL_FACE);
    g_dress.triangles += 12;
    g_dress.draws++;
}

/* The mist: each block's box of air, the mist gathered through it mixed
 * over the picture, its alpha left as it was (gl_post.h). Over everything
 * the game painted, held by the ground's depth and the fighters' read in
 * the fragment, as the depth test cannot: the eye may be inside the box,
 * and the face it sees is then the box's far one. Gathered at a quarter of
 * the picture's pixels (MIST_SHRINK each way: its six steps through the
 * box were half a millisecond of the card's frame over the cemetery at
 * 2,560 by 1,440), then laid over the picture's own pixels, each taking the
 * gathered pixels about it whose lines of sight ended as far as its own
 * (MIST_FRAGMENT_BODY). Into `framebuffer`, `w` by `h`, the late pass's
 * scissor given again for the second pass. */
static void port_DressDrawMist(
    const PortDressSet *set, const PortGlDressingView *view, u32 framebuffer,
    s32 w, s32 h) {
    static const GLfloat nought[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    PortGlPicture picture;
    s32 i;

    if (!port_DressHasMist(set) || !port_GlGroundDepthIsWritten() ||
        !port_DressMistBuffers(w, h)) {
        return;
    }
    port_GlGetPicture(&picture);
    glDisable(GL_DEPTH_TEST);
    glBindVertexArray(g_dress.empty_array);
    for (i = 0; i < g_dress.run_count; i++) {
        const DressRun *run = &g_dress.runs[i];
        const PortDressDef *def = &set->block[run->block];

        if (run->kind != PORT_DRESS_PARTICLES ||
            def->subkind != PORT_PARTICLES_MIST || run->map < 0 ||
            !port_DressShownNow(def)) {
            continue;
        }
        /* the first pass: into its buffers, nothing mixed */
        glBindFramebuffer(GL_FRAMEBUFFER, g_dress.mist_framebuffer);
        glViewport(0, 0, g_dress.mist_w, g_dress.mist_h);
        glDisable(GL_SCISSOR_TEST);
        glDisable(GL_BLEND);
        glClearBufferfv(GL_COLOR, 0, nought);
        glClearBufferfv(GL_COLOR, 1, nought);
        glUseProgram(g_dress.mist);
        port_DressMistUniforms(&g_dress.mist_at, view, picture.ground_depth);
        port_DressMistBox(&g_dress.mist_at, view, def, run);
        /* the second: over the picture, its colour already times its
         * alpha */
        glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
        glViewport(0, 0, w, h);
        if (g_dress.late_scissor_on) {
            glEnable(GL_SCISSOR_TEST);
        }
        glEnable(GL_BLEND);
        glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
        glUseProgram(g_dress.mist_up);
        port_DressMistUniforms(&g_dress.mist_up_at, view, picture.ground_depth);
        glActiveTexture(GL_TEXTURE0 + MIST_LOW_UNIT);
        glBindTexture(GL_TEXTURE_2D, g_dress.mist_low);
        glActiveTexture(GL_TEXTURE0 + MIST_END_UNIT);
        glBindTexture(GL_TEXTURE_2D, g_dress.mist_end);
        port_DressMistBox(&g_dress.mist_up_at, view, def, run);
    }
    glActiveTexture(GL_TEXTURE0 + MAP_UNIT);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0 + MIST_LOW_UNIT);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0 + MIST_END_UNIT);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0 + MIST_SCENE_UNIT);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0 + MIST_NOISE_UNIT);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0 + SHAFT_FIGHTER_UNIT);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
}

void port_GlDressingDrawMixed(const PortGlDressingView *view) {
    const PortDressSet *set = port_DressNow();
    const PortGlTime *look;
    s32 flame_count = 0;
    s32 i;

    if (set == NULL) {
        return;
    }
    look = port_GlTime();
    PORT_GPU_BEGIN(PORT_GPU_DRESS);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glBlendEquation(GL_FUNC_ADD);
    glDisable(GL_CULL_FACE);
    /* the water: mixed over what is under it, its alpha left as the ground
     * wrote it (gl_post.h); then, the colour left, its alpha the post's
     * code of a floor that reflects, so the stage and the fighters are
     * mirrored in it */
    glUseProgram(g_dress.water);
    port_DressUniforms(&g_dress.water_at, view);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
    if (look->on) {
        glUniform3f(g_dress.water_at.sky_low, look->horizon[0],
                    look->horizon[1], look->horizon[2]);
        glUniform3f(g_dress.water_at.sky_high, look->zenith[0], look->zenith[1],
                    look->zenith[2]);
    } else {
        glUniform3f(g_dress.water_at.sky_low, NIGHT_HORIZON_R, NIGHT_HORIZON_G,
                    NIGHT_HORIZON_B);
        glUniform3f(g_dress.water_at.sky_high, NIGHT_ZENITH_R, NIGHT_ZENITH_G,
                    NIGHT_ZENITH_B);
    }
    glUniform4fv(g_dress.water_at.ripples, RIPPLES_MOST, g_dress.ripples[0]);
    glUniform1i(g_dress.water_at.ripple_count, RIPPLES_MOST);
    glBindVertexArray(g_dress.mesh_array);
    port_DressDrawWater(set, 0);
    glDisable(GL_BLEND);
    glColorMaski(0, GL_FALSE, GL_FALSE, GL_FALSE, GL_TRUE);
    port_DressDrawWater(set, 1);
    glColorMaski(0, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glEnable(GL_BLEND);
    /* the particles */
    glUseProgram(g_dress.particles);
    port_DressUniforms(&g_dress.particles_at, view);
    {
        const PortLightsGame *game = port_LightsGame();
        GLfloat flames[4 * FLAMES_MOST];

        memset(flames, 0, sizeof(flames));
        if (game != NULL && game->flame_stage == port_RemasterStageNumber()) {
            for (i = 0; i < game->flame_count && i < FLAMES_MOST; i++) {
                flames[4 * i] = (float)game->flame[i].at[0];
                flames[4 * i + 1] = (float)game->flame[i].at[1] - 200.0f;
                flames[4 * i + 2] = (float)game->flame[i].at[2];
                flame_count++;
            }
        }
        glUniform4fv(g_dress.particles_at.flames, FLAMES_MOST, flames);
        glUniform1i(g_dress.particles_at.flame_count, flame_count);
    }
    for (i = 0; i < g_dress.run_count; i++) {
        const DressRun *run = &g_dress.runs[i];
        const PortDressDef *def = &set->block[run->block];
        s32 sub = def->subkind;
        s32 is_glow =
            sub == PORT_PARTICLES_EMBERS || sub == PORT_PARTICLES_FIREFLIES ||
            sub == PORT_PARTICLES_MOTES;
        float rgb[3];

        /* the mist is drawn at the picture's end (port_GlDressingDrawLate) */
        if (run->kind != PORT_DRESS_PARTICLES || sub == PORT_PARTICLES_MIST ||
            !port_DressShownNow(def)) {
            continue;
        }
        if (is_glow) {
            glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE, GL_ZERO, GL_ONE);
        } else {
            glBlendFuncSeparate(
                GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
        }
        glUniform1i(g_dress.particles_at.kind, sub);
        glUniform1f(g_dress.particles_at.size, (float)def->height[0]);
        glUniform1f(
            g_dress.particles_at.glow, (float)def->glow / PORT_DRESSING_ONE);
        port_DressColorOf(def, 0.8f, 0.7f, 0.6f, rgb);
        glUniform3f(g_dress.particles_at.tint, rgb[0], rgb[1], rgb[2]);
        glUniform1f(g_dress.particles_at.ground, run->ground_y);
        glUniform1f(g_dress.particles_at.top, (float)def->top);
        if (sub == PORT_PARTICLES_DUST) {
            if (g_dress.dust_used == 0) {
                continue;
            }
            glBindVertexArray(g_dress.dust_array);
            glBindBuffer(GL_ARRAY_BUFFER, g_dress.dust_buffer);
            glBufferSubData(
                GL_ARRAY_BUFFER, 0,
                (GLsizeiptr)((size_t)g_dress.dust_used * sizeof(DressDust)),
                g_dress.dust);
            glDrawArraysInstanced(GL_TRIANGLES, 0, 6, g_dress.dust_used);
            g_dress.triangles += (u32)(g_dress.dust_used * 2);
        } else {
            if (def->area_count == 0 && sub != PORT_PARTICLES_EMBERS &&
                !(sub == PORT_PARTICLES_SMOKE && def->on_flames)) {
                continue;
            }
            glUniform4f(g_dress.particles_at.area,
                        def->area_count > 0 ? (float)def->area[0][0] : 0.0f,
                        def->area_count > 0 ? (float)def->area[0][1] : 0.0f,
                        def->area_count > 0 ? (float)def->area[0][2] : 0.0f,
                        def->area_count > 0 ? (float)def->area[0][3] : 0.0f);
            glUniform1i(g_dress.particles_at.flame_count,
                        sub == PORT_PARTICLES_SMOKE && !def->on_flames
                            ? 0
                            : flame_count);
            glBindVertexArray(g_dress.empty_array);
            if (sub == PORT_PARTICLES_GULLS) {
                glDrawArraysInstanced(
                    GL_TRIANGLES, 0, GULL_VERTICES, run->count);
                g_dress.triangles += (u32)(run->count * GULL_VERTICES / 3);
            } else {
                glDrawArraysInstanced(GL_TRIANGLES, 0, 6, run->count);
                g_dress.triangles += (u32)(run->count * 2);
            }
            if (sub == PORT_PARTICLES_RAIN) {
                /* and where the drops land, their splashes */
                glUniform1i(g_dress.particles_at.kind, PARTICLES_SPLASHES);
                glUniform1f(g_dress.particles_at.size, RAIN_SPLASH_SIZE);
                glDrawArraysInstanced(
                    GL_TRIANGLES, 0, 6, run->count / RAIN_SPLASH_SHARE);
                g_dress.triangles += (u32)(run->count / RAIN_SPLASH_SHARE * 2);
                g_dress.draws++;
            }
        }
        g_dress.draws++;
    }
    /* the shafts of light, kept for the picture's end */
    g_dress.late_view = *view;
    g_dress.has_late = g_dress.beam_count > 0 || port_DressHasMist(set);
    g_dress.late_scissor_on = glIsEnabled(GL_SCISSOR_TEST);
    glGetIntegerv(GL_SCISSOR_BOX, g_dress.late_scissor);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    PORT_GPU_END();
}

/* The shafts of light, at the picture's end (gl_dressing.h): over the
 * stage's walls and pieces the game painted after the ground, held by the
 * ground's depth. */
s32 port_GlDressingDrawLate(u32 framebuffer, s32 w, s32 h) {
    const PortDressSet *set;

    if (!g_dress.has_late) {
        return FALSE;
    }
    g_dress.has_late = FALSE;
    set = port_DressNow();
    if (set == NULL || w <= 0 || h <= 0) {
        return FALSE;
    }
    PORT_GPU_BEGIN(PORT_GPU_DRESS);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glViewport(0, 0, w, h);
    if (g_dress.late_scissor_on) {
        glEnable(GL_SCISSOR_TEST);
        glScissor(g_dress.late_scissor[0], g_dress.late_scissor[1],
                  g_dress.late_scissor[2], g_dress.late_scissor[3]);
    } else {
        glDisable(GL_SCISSOR_TEST);
    }
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glBlendEquation(GL_FUNC_ADD);
    glDisable(GL_CULL_FACE);
    port_DressDrawMist(set, &g_dress.late_view, framebuffer, w, h);
    glEnable(GL_DEPTH_TEST);
    port_DressDrawShafts(set, &g_dress.late_view);
    glBindVertexArray(0);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_SCISSOR_TEST);
    PORT_GPU_END();
    return TRUE;
}

s32 port_GlDressingWantsFighters(void) {
    const PortDressSet *set;

    if (!g_dress.is_on) {
        return FALSE;
    }
    set = port_DressNow();
    return set != NULL && (g_dress.beam_count > 0 || port_DressHasMist(set));
}

s32 port_GlDressingWantsDepth(void) {
    const PortDressSet *set;

    if (!g_dress.is_on) {
        return FALSE;
    }
    set = port_DressNow();
    return set != NULL && port_DressHasMist(set);
}
