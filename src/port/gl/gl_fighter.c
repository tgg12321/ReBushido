/* The fighters drawn from models of their own, on the game's bones
 * (gl_fighter.h; docs/PORT.md, "The fighters' own models").
 *
 * Each model is a glTF file skinned on the skeleton every model shares
 * (gl_fighter_file.h). Its vertices are in the game's own units and axes
 * at the bind pose, and a joint's matrix is the game's world matrix of
 * the bone times the joint's inverse bind matrix: so the card skins the
 * mesh on exactly the bones the game posed and placed, the camera is the
 * one the game projected its own fighter with, and the lights are the
 * fighter's own, lit as the coprocessor lights a normal (NCS: the light
 * matrix, the colour matrix and the colour of the dark). The texture is
 * read as the chip reads a texel, five bits a channel times the colour,
 * 128 being one.
 *
 * Nothing here is in the build without a window; nothing here changes a
 * value the game computes. */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common.h"
#include "gl.h"
#include "gl_bench.h"
#include "gl_cloth.h"
#include "gl_fighter.h"
#include "gl_time.h"
#include "gl_sun.h"
#include "gl_lights.h"
#include "gl_post.h"
#include "gl_fighter_card.h"
#include "gl_fighter_file.h"
#include "gl_joints.h"
#include "gl_light.h"
#include "gl_load.h"
#include "port_profile.h"
#include "gl_shadow.h"
#include "gl_stage.h"
#include "port_fighter.h"
#include "port_gpu.h"
#include "port_mods.h"
#include "port_remaster.h"

/* ---- GL, as much of it as this file uses ---- */

typedef unsigned int GLenum;
typedef unsigned char GLboolean;
typedef unsigned int GLbitfield;
typedef int GLint;
typedef unsigned int GLuint;
typedef int GLsizei;
typedef float GLfloat;
typedef double GLclampd;
typedef char GLchar;
typedef ptrdiff_t GLsizeiptr;

#define GL_FALSE 0
#define GL_TRUE 1
#define GL_TRIANGLES 0x0004
#define GL_UNSIGNED_BYTE 0x1401
#define GL_UNSIGNED_INT 0x1405
#define GL_FLOAT 0x1406
#define GL_RGBA 0x1908
#define GL_RGBA8 0x8058
#define GL_RED 0x1903
#define GL_R32F 0x822E
#define GL_TEXTURE_2D 0x0DE1
#define GL_TEXTURE0 0x84C0
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_TEXTURE_WRAP_S 0x2802
#define GL_TEXTURE_WRAP_T 0x2803
#define GL_NEAREST 0x2600
#define GL_LINEAR 0x2601
#define GL_LINEAR_MIPMAP_LINEAR 0x2703
#define GL_CLAMP_TO_EDGE 0x812F
#define GL_FRAMEBUFFER 0x8D40
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_COLOR_ATTACHMENT1 0x8CE1
#define GL_DEPTH_ATTACHMENT 0x8D00
#define GL_RENDERBUFFER 0x8D41
#define GL_DEPTH_COMPONENT24 0x81A6
#define GL_FRAMEBUFFER_COMPLETE 0x8CD5
#define GL_COLOR 0x1800
#define GL_DEPTH_BUFFER_BIT 0x00000100
#define GL_DEPTH_TEST 0x0B71
#define GL_LESS 0x0201
#define GL_NO_ERROR 0
#define GL_ALWAYS 0x0207
#define GL_CULL_FACE 0x0B44
#define GL_BACK 0x0405
#define GL_CW 0x0900
#define GL_CCW 0x0901
#define GL_ARRAY_BUFFER 0x8892
#define GL_ELEMENT_ARRAY_BUFFER 0x8893
#define GL_STATIC_DRAW 0x88E4
#define GL_STREAM_DRAW 0x88E0
#define GL_SHADER_STORAGE_BUFFER 0x90D2
#define GL_VERTEX_SHADER 0x8B31
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_BLEND 0x0BE2
#define GL_SCISSOR_TEST 0x0C11
#define GL_POLYGON_OFFSET_FILL 0x8037
#define GL_TEXTURE_2D_MULTISAMPLE 0x9100
#define GL_SRC_ALPHA 0x0302
#define GL_ONE_MINUS_SRC_ALPHA 0x0303
#define GL_CONSTANT_ALPHA 0x8003
#define GL_FUNC_ADD 0x8006

#define PORT_GL_FIGHTER_FUNCTIONS                                              \
    GL(void, glTexImage2DMultisample,                                          \
       (GLenum, GLsizei, GLenum, GLsizei, GLsizei, GLboolean))                 \
    GL(void, glBlendFunc, (GLenum, GLenum))                                    \
    GL(void, glBlendEquation, (GLenum))                                        \
    GL(void, glBlendFuncSeparate, (GLenum, GLenum, GLenum, GLenum))            \
    GL(void, glBlendColor, (GLfloat, GLfloat, GLfloat, GLfloat))               \
    GL(void, glRenderbufferStorageMultisample,                                 \
       (GLenum, GLsizei, GLenum, GLsizei, GLsizei))                            \
    GL(void, glViewport, (GLint, GLint, GLsizei, GLsizei))                     \
    GL(void, glScissor, (GLint, GLint, GLsizei, GLsizei))                      \
    GL(void, glEnable, (GLenum))                                               \
    GL(void, glDisable, (GLenum))                                              \
    GL(void, glCullFace, (GLenum))                                             \
    GL(void, glFrontFace, (GLenum))                                            \
    GL(void, glClear, (GLbitfield))                                            \
    GL(void, glClearDepth, (GLclampd))                                         \
    GL(void, glClearBufferfv, (GLenum, GLint, const GLfloat *))                \
    GL(void, glDepthFunc, (GLenum))                                            \
    GL(void, glDepthMask, (GLboolean))                                         \
    GL(void, glPolygonOffset, (GLfloat, GLfloat))                              \
    GL(void, glDrawBuffers, (GLsizei, const GLenum *))                         \
    GL(void, glColorMask, (GLboolean, GLboolean, GLboolean, GLboolean))        \
    GL(void, glGenerateMipmap, (GLenum))                                       \
    GL(void, glGenTextures, (GLsizei, GLuint *))                               \
    GL(void, glBindTexture, (GLenum, GLuint))                                  \
    GL(void, glActiveTexture, (GLenum))                                        \
    GL(void, glTexImage2D,                                                     \
       (GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum,         \
        const void *))                                                         \
    GL(void, glTexParameteri, (GLenum, GLenum, GLint))                         \
    GL(void, glGenFramebuffers, (GLsizei, GLuint *))                           \
    GL(void, glBindFramebuffer, (GLenum, GLuint))                              \
    GL(void, glFramebufferTexture2D, (GLenum, GLenum, GLenum, GLuint, GLint))  \
    GL(void, glFramebufferRenderbuffer, (GLenum, GLenum, GLenum, GLuint))      \
    GL(GLenum, glCheckFramebufferStatus, (GLenum))                             \
    GL(void, glGenRenderbuffers, (GLsizei, GLuint *))                          \
    GL(void, glBindRenderbuffer, (GLenum, GLuint))                             \
    GL(void, glRenderbufferStorage, (GLenum, GLenum, GLsizei, GLsizei))        \
    GL(void, glGenBuffers, (GLsizei, GLuint *))                                \
    GL(void, glBindBuffer, (GLenum, GLuint))                                   \
    GL(void, glBufferData, (GLenum, GLsizeiptr, const void *, GLenum))         \
    GL(void, glDeleteBuffers, (GLsizei, const GLuint *))                       \
    GL(void, glBindBufferBase, (GLenum, GLuint, GLuint))                       \
    GL(void, glGenVertexArrays, (GLsizei, GLuint *))                           \
    GL(void, glBindVertexArray, (GLuint))                                      \
    GL(void, glVertexAttribPointer,                                            \
       (GLuint, GLint, GLenum, GLboolean, GLsizei, const void *))              \
    GL(void, glVertexAttribIPointer,                                           \
       (GLuint, GLint, GLenum, GLsizei, const void *))                         \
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
    GL(void, glUniform4fv, (GLint, GLsizei, const GLfloat *))                  \
    GL(void, glUniform1f, (GLint, GLfloat))                                    \
    GL(void, glUniform2f, (GLint, GLfloat, GLfloat))                           \
    GL(void, glUniform3f, (GLint, GLfloat, GLfloat, GLfloat))                  \
    GL(void, glUniform4f, (GLint, GLfloat, GLfloat, GLfloat, GLfloat))         \
    GL(void, glUniformMatrix3fv, (GLint, GLsizei, GLboolean, const GLfloat *)) \
    GL(void, glUniformMatrix4fv, (GLint, GLsizei, GLboolean, const GLfloat *)) \
    GL(void, glDrawArrays, (GLenum, GLint, GLsizei))                           \
    GL(void, glDrawElements, (GLenum, GLsizei, GLenum, const void *))          \
    GL(GLenum, glGetError, (void))

#define GL(result, name, args) static result(*name) args;
PORT_GL_FIGHTER_FUNCTIONS
#undef GL

/* ---- what is kept ---- */

/* The models a fight can have (Model.model_id, g_model_scales). */
#define MODELS_MAX 80
/* The model files' names by NDATA id (docs/formats/NDATA.md, DATA0). */
#define MODEL_FILES 37
/* An asset of the third set (Slash Mode's and the last opponents', ids 58
 * to 63) is read from NDATA id 27 below its own (ndata_ReadModel). */
#define MODEL_FIRST_REMAPPED 31
#define MODEL_REMAP 27
/* The weapon models (enum WeaponModel), whose files are `W00` to `W57`. */
#define WEAPON_FILES 58
/* the mods' weapons with models of their own (port_weapons.h) */
#define MOD_WEAPON_MODELS 32 /* PORT_WEAPONS_MAX */
/* GL's float texture, for what the game has done to a colour table */
#define GL_RGBA32F 0x8814
/* How much nearer the game sorts a cloth's face than it is
 * (render_SidedDepth), in the coprocessor's depth at the scale the
 * fighter is drawn at: so many times two to that scale in the world's. */
#define CLOTH_NEAR 80
/* How far outside the model's body its cloth is kept, in the world's
 * units (a fighter stands some 1,800 tall, the model's vertices some 26
 * apart). */
#define CLOTH_GAP 6.0
/* The planes the layer's depth is kept between, in the world's units.
 * A depth buffer of 24 bits in perspective holds a step of about
 * z * z / (NEAR_PLANE * 2^24) at depth z: a fighter in a fight stands some
 * 9,000 to 10,000 units from the camera, where a near plane of 1 made the
 * step 5 units, and faces of the game's models that lie a few units over
 * one another (a hand's fingers over its palm, a collar over the neck,
 * the belt) took turns in front from one picture to the next. At 16, the
 * stage's own near plane (gl_stage.c), the step there is a third of a
 * unit; nothing of a fighter comes nearer the camera than that. */
#define NEAR_PLANE 16.0f
#define NEAR_PLANE_TEXT "16.0"
#define FAR_PLANE 262144.0f
/* The cloth's faces taken nearer than the body in the layer's depth, in
 * steps of it (glPolygonOffset's units): the 4 steps they were at a near
 * plane of 1, the same depth in the world's units now */
#define CLOTH_OFFSET_UNITS (-4.0f * NEAR_PLANE)

static const char * const g_model_files[MODEL_FILES] = {
    "M000", "M001", "M002", "M100", "M101", "M102", "M103", "M104",
    "M105", "M106", "M107", "M108", "M109", "M110", "M111", "M003",
    "M004", "M005", "M200", "M201", "M202", "M203", "M204", "M205",
    "M206", "M207", "M208", "M209", "M210", "M211", "M301", "M302",
    "M303", "M304", "M305", "M300", "M306",
};

enum { MODEL_UNTRIED, MODEL_LOADED, MODEL_MISSING };

/* A cloth of a model drawn as a smooth surface through the game's points
 * (gl_cloth.h): which of the model file's meshes it is, its surface, what
 * the card makes it with (gl_fighter_card.h), and its indices, which the
 * card draws it by from the buffer it was made into. */
typedef struct {
    s32 mesh;
    PortGlCloth *surface;
    PortGlCardCloth *card;
    GLuint array;
    GLuint elements;
} FighterCloth;

typedef struct {
    s32 state;
    GLuint array;
    GLuint buffer;
    GLuint elements;
    /* each vertex's band about a joint (gl_joints.h), four floats a
     * vertex, attribute 15; 0 where no vertex is in one (a weapon) */
    GLuint band;
    s32 part_count;
    PortFighterPart part[PORT_FIGHTER_FILE_PARTS];
    GLuint texture[PORT_FIGHTER_FILE_TEXTURES];
    float inverse_bind[PORT_FIGHTER_FILE_JOINTS][16];
    s32 triangles;
    s32 vertex_count;
    /* the box the shadows are cast in (port_GlFighterCastOf): how far a
     * vertex is from its shares of the bones' places at most, and the
     * most its shares come to without their signs; FALSE where a
     * vertex's shares do not add up to one */
    s32 is_cast_boxed;
    float cast_reach;
    float cast_shares;
    /* where on the screen it falls (port_GlFighterBoundModel): a vertex
     * is placed about the bone of its largest share, no farther from it
     * than its terms' vectors and its shares of the other bones' places
     * from that one; for each bone, the most its vertices' vectors come
     * to, and the most of each other bone's place they take */
    float bone_reach[PORT_FIGHTER_FILE_JOINTS];
    float bone_share[PORT_FIGHTER_FILE_JOINTS][PORT_FIGHTER_FILE_JOINTS];
    /* rb_palette: the picture of entries, and the tables as the file
     * has them (clut_count 0: none) */
    GLuint index_texture;
    s32 clut_count;
    PortFighterClut *clut;
    /* rb_cloth: the cloths drawn smooth, and the texture they are laid
     * from, the atlas of the body's first part */
    s32 cloth_count;
    FighterCloth cloth[PORT_FIGHTER_FILE_CLOTHS];
    GLuint cloth_texture;
} FighterModel;

/* Where the game has put a drawn thing's colour tables: the primitives
 * of a frame name the tables they read, and the model's file says where
 * its own were when it was made. The difference is the slot's (the second
 * fighter's tables are two pages to the right), the fog's or the weapons'
 * place, and it is worked out once from a frame's primitives and kept
 * while the same model is drawn there. */
#define SEEN_CLUTS 8

typedef struct {
    s32 model; /* the model the sightings and the shift are of, or -1 */
    s32 count;
    s32 x[SEEN_CLUTS];
    s32 y[SEEN_CLUTS];
    s32 is_known;
    s32 dx;
    s32 dy;
    /* the sightings and the model the shift was last looked for with:
     * the same again finds the same, so it is not looked for again
     * (port_GlFighterFindPlace) */
    s32 tried_count;
    const void *tried_model;
} ClutPlace;

/* What the models are drawn into before they are laid over the picture:
 * the fighters' layer, and the tiny model's, which the game draws after
 * the scene into a corner of the screen (model_tiny.c). */
enum { LAYER_FIGHTERS, LAYER_TINY, LAYERS };

typedef struct {
    GLuint framebuffer;
    GLuint color;
    GLuint depth_value;
    GLuint depth;
    s32 w;
    s32 h;
    /* Where the picture is multisampled (PortGlPicture.samples), the
     * models are drawn into these, as many samples a pixel, and taken
     * down into the three above before they are laid over the picture
     * (port_GlFighterTakeDown), so that what reads the layer reads one
     * value a pixel as before and a fighter's edge is still smoothed. */
    GLuint multi_framebuffer;
    GLuint multi_color;
    GLuint multi_depth_value;
    GLuint multi_depth;
    s32 samples;
} FighterLayer;

/* The tiny models' files, `T00` to `T26` (g_model_tiny_ids). */
#define TINY_FILES 27

/* The things drawn into the layer whose tables are followed: the fighters'
 * slots, and the weapon models after them. */
#define PLACES (PORT_FIGHTER_SLOTS + WEAPON_FILES)

static struct {
    s32 is_started;
    s32 is_on;
    char folder[512];
    GLuint program;
    GLuint composite_program;
    GLuint take_down_program;
    GLint t_at_color;
    GLint t_at_depth;
    GLint t_at_samples;
    GLint t_at_far;
    GLint t_at_box;
    GLint c_at_soft;
    GLuint quad_array;
    GLuint quad_buffer;
    FighterLayer layer[LAYERS];
    GLint at_joint;
    GLint at_world;
    GLint at_dual;
    GLint at_joints;
    GLint at_index;
    GLint at_palette;
    GLint at_paletted;
    GLint at_view;
    GLint at_h;
    GLint at_screen;
    GLint at_scale;
    GLint at_origin;
    GLint at_size;
    GLint at_light;
    GLint at_color;
    GLint at_back;
    GLint at_smooth_light;
    GLint at_tone_on;
    GLint at_texture;
    GLint at_cloth;
    GLint at_cloth_near;
    GLint at_cloth_t;
    GLint at_cloth_camera;
    GLint at_eye_world;
    GLint at_normal_on;
    GLint at_orm_on;
    GLint at_normal_map;
    GLint at_orm;
    PortGlSunAt sun;
    PortGlLightsAt lights;
    GLint c_at_layer;
    GLint c_at_layer_depth;
    GLint c_at_ground_slots;
    GLint c_at_ground_order;
    GLint c_at_origin;
    GLint c_at_rect;
    GLint c_at_target;
    GLint c_at_depth_range;
    /* the fighters of this frame are drawn: the rest of their
     * primitives are only left out */
    s32 is_drawn;
    /* the layer of this picture is laid, and its depth is what a cloth is
     * held against (port_GlFighterHolds); and what the shadows' mask
     * marks the fighters by at the picture's end
     * (port_GlFighterDrawOccluders). Not `is_drawn`, which a picture
     * between two frames puts back before it is finished: the mask of
     * every such picture had no fighter in it, and the shadow darkened
     * his feet, a flicker over them on a screen. */
    s32 is_laid;
    /* the primitive port_GlFighterTakes was last given is a cloth of a
     * fighter drawn from a model of his own */
    s32 holds;
    /* where the layer was laid over the picture, and where in it the
     * fighters are (port_GlFighterBound) */
    s32 laid[4];
    s32 bound[4];
    /* a picture between two frames is being drawn, `phase` of the way */
    s32 tween_phase;
    /* the views of the last two frames the fighters were drawn in: the
     * frame on show and the frame after it, for the pictures between */
    PortFighterView before[PORT_FIGHTER_SLOTS];
    PortFighterView latest[PORT_FIGHTER_SLOTS];
    /* ... and the weapons of the same two frames */
    PortFighterWeapon before_weapon[PORT_FIGHTER_WEAPONS];
    PortFighterWeapon latest_weapon[PORT_FIGHTER_WEAPONS];
    s32 before_weapons;
    s32 latest_weapons;
    u32 latest_serial;
    u32 takings; /* frames' views taken so far */
    /* where each drawn thing's colour tables are, and a texture of what
     * the game has done to them */
    ClutPlace place[PLACES];
    GLuint palette_texture[PLACES];
    /* what each place's texture was last sent, so that the same tables
     * are not sent again for every drawing of every picture: a texture
     * made again while the card still draws from it is a new one for the
     * driver each time (port_GlFighterPalette) */
    u64 palette_sent[PLACES];
    float palette[256 * PORT_FIGHTER_FILE_CLUTS * 4];
    s32 cull;
    /* the cloths drawn smooth where a file has them (RB_HD_CLOTH=0: the
     * game's own faces, as before) */
    s32 is_cloth_smooth;
    /* ... and kept out of the body (RB_HD_CLOTH_HOLD=0: as the game moved
     * them, for measuring) */
    s32 is_cloth_held;
    /* ... and whether a place kept out is looked at again, to count the
     * ones still inside (the prover's log; port_GlFighterCountCloth) */
    s32 is_counting_cloth;
    /* --gl-fighter-pose: the next frame's poses and primitives */
    char dump_folder[512];
    s32 dump_armed;
    FILE *dump;
    FighterModel model[MODELS_MAX];
    FighterModel weapon_model[WEAPON_FILES];
    /* the mods' weapons' own models, each by its key's pointer */
    FighterModel mod_weapon_model[MOD_WEAPON_MODELS];
    const char *mod_weapon_key[MOD_WEAPON_MODELS];
    FighterModel tiny_model[TINY_FILES];
    /* the tiny model of the frame on show and the frame after it, and
     * whether it is drawn in this picture */
    PortFighterView tiny_before[PORT_FIGHTER_SLOTS];
    PortFighterView tiny_latest[PORT_FIGHTER_SLOTS];
    s32 is_tiny_drawn;
    /* the copy of a fighter the benchmark's stress is drawing
     * (port_GlBenchFighterCopies), 0 the fighter himself: a copy's cloth
     * is kept out under keys of its own, so that the card makes it once
     * for each, as it would for so many fighters */
    s32 copy;
    PortGlFighterCounts counts;
    /* whether the card took the run's first draw of a body: a draw it
     * refuses (a sampler of the wrong kind on a unit, gl_sun.c) draws
     * nothing and says so only to glGetError, so it is asked once */
    s32 is_draw_checked;
    char problem[512];
} g_fighter;

/* ---- the shaders ---- */

/* The texture units a remade model's maps are read from (rb_remade). */
#define NORMAL_MAP_UNIT 6
#define ORM_MAP_UNIT 7

static const char g_fighter_vertex_text[] =
    "#version 430 core\n"
    "layout(location = 0) in vec3 a_place;\n"
    "layout(location = 1) in vec3 a_normal;\n"
    "layout(location = 2) in vec2 a_uv;\n"
    "layout(location = 3) in vec4 a_weight;\n"
    "layout(location = 4) in uvec4 a_joint;\n"
    /* the vertex as the game builds it: each bone's world matrix times a
     * vector and a share of its place (gl_fighter_file.h) */
    "layout(location = 5) in vec4 a_term[8];\n"
    "layout(location = 13) in uvec4 a_term_joint;\n"
    "layout(location = 14) in uvec4 a_term_joint1;\n"
    /* its band about a joint, and the pose's dual quaternions, where the
     * joints are blended (gl_joints.h) */
    "layout(location = 15) in vec4 a_band;\n"
    "uniform vec4 u_dual[42];\n"
    "uniform int u_joints;\n" PORT_GL_JOINTS_GLSL
    /* each bone's world matrix less the camera's place, times its
     * inverse bind matrix: for the normals */
    "uniform mat4 u_joint[21];\n"
    /* ... and without it, for the terms */
    "uniform mat4 u_world[21];\n"
    /* the view's rotation, 1.12 made 1, its second row halved (the
     * console's frame is half as tall as it is wide) */
    "uniform mat3 u_view;\n"
    "uniform float u_h;\n"
    "uniform vec2 u_screen;\n" /* the screen's middle, in video memory */
    "uniform vec2 u_scale;\n"  /* a pixel of video memory, of the buffer */
    "uniform vec2 u_origin;\n" /* the layer's corner in the buffer */
    "uniform vec2 u_size;\n"
    "uniform mat3 u_light;\n" /* the coprocessor's light matrix, made 1 */
    "uniform mat3 u_color;\n" /* ... and its colour matrix */
    "uniform vec3 u_back;\n"  /* the colour of the dark, 0 to 255 */
    /* a cloth (gl_cloth.h): its places are in the world already, less the
     * camera's, its normals the surface's own, and it is seen from both
     * sides, the side that looks away lit as the game lights such a face
     * of a cloth, by the normal turned round */
    "uniform int u_cloth;\n"
    /* ... its vertices as the card made them (gl_fighter_card.h), the
     * frame on show's and the frame after it's, PortGlClothVertex each,
     * in the world's units: `u_cloth_t` of the way from one to the
     * other, less the camera's place */
    "layout(std430, binding = 0) readonly buffer ClothOne { float one[]; };\n"
    "layout(std430, binding = 1) readonly buffer ClothTwo { float two[]; };\n"
    "uniform float u_cloth_t;\n"
    "uniform vec3 u_cloth_camera;\n"
    /* where the camera is in the world, which the places above are less */
    "uniform vec3 u_eye_world;\n"
    "out vec2 v_uv;\n"
    /* where the vertex is in the world, for the sun's maps (gl_sun.h) */
    "out vec3 v_world;\n"
    "out vec3 v_color;\n"
    "out vec3 v_color_back;\n"
    /* the normal the colour was lit from, for `smooth_light`; nought
     * where there is none */
    "out vec3 v_normal;\n"
    "out float v_depth;\n"
    /* NCS: each light's turn on the normal, none below nought, through
     * the colour matrix onto the colour of the dark; a byte of colour is
     * that over sixteen, held to 255 */
    "vec3 lit(vec3 normal) {\n"
    "    float length_of = length(normal);\n"
    "    if (length_of < 0.5) {\n"
    "        return vec3(128.0);\n"
    "    }\n"
    "    vec3 ir = max(u_light * (normal / length_of), vec3(0.0)) * 4096.0;\n"
    "    return clamp(u_back + (u_color * ir) / 16.0, 0.0, 255.0);\n"
    "}\n"
    "void main() {\n"
    "    vec3 world;\n"
    "    vec3 normal;\n"
    "    vec2 uv = a_uv;\n"
    "    if (u_cloth != 0) {\n"
    "        int b = gl_VertexID * 8;\n"
    "        vec3 p = vec3(one[b], one[b + 1], one[b + 2]);\n"
    "        vec3 m = vec3(one[b + 3], one[b + 4], one[b + 5]);\n"
    "        p += u_cloth_t * (vec3(two[b], two[b + 1], two[b + 2]) - p);\n"
    "        m += u_cloth_t * (vec3(two[b + 3], two[b + 4], two[b + 5]) - m);\n"
    "        float length_of = length(m);\n"
    "        world = p - u_cloth_camera;\n"
    "        normal = length_of > 0.0 ? m / length_of : vec3(0.0);\n"
    "        uv = vec2(one[b + 6], one[b + 7]);\n"
    "    } else {\n"
    "        mat4 skin = a_weight.x * u_joint[a_joint.x]\n"
    "                  + a_weight.y * u_joint[a_joint.y]\n"
    "                  + a_weight.z * u_joint[a_joint.z]\n"
    "                  + a_weight.w * u_joint[a_joint.w];\n"
    "        world = (u_world[a_term_joint.x] * a_term[0]\n"
    "              + u_world[a_term_joint.y] * a_term[1]\n"
    "              + u_world[a_term_joint.z] * a_term[2]\n"
    "              + u_world[a_term_joint.w] * a_term[3]\n"
    "              + u_world[a_term_joint1.x] * a_term[4]\n"
    "              + u_world[a_term_joint1.y] * a_term[5]\n"
    "              + u_world[a_term_joint1.z] * a_term[6]\n"
    "              + u_world[a_term_joint1.w] * a_term[7]).xyz;\n"
    "        normal = mat3(skin) * a_normal;\n"
    "        if (u_joints != 0 && a_band.w == 0.0) {\n"
    "            normal = a_normal;\n"
    "            int a = int(a_band.x) * 2;\n"
    "            int b = int(a_band.y) * 2;\n"
    "            world = joint_place(u_dual[a], u_dual[a + 1], u_dual[b],\n"
    "                                u_dual[b + 1], a_band.z, a_place, normal);\n"
    "        }\n"
    "    }\n"
    "    vec3 v = u_view * world;\n"
    /* the projection the coprocessor makes, as the stage's mesh has it
     * (gl_stage.c), every component linear in the point */
    "    vec2 at = (u_h * v.xy + u_screen * v.z) * u_scale\n"
    "            + vec2(0.5) * v.z - u_origin * v.z;\n"
    "    vec2 ndc = at / u_size * 2.0 - vec2(v.z);\n"
    "    float n = " NEAR_PLANE_TEXT ";\n"
    "    float f = "
    "262144.0"
    ";\n"
    "    gl_Position = vec4(ndc, (v.z * (f + n) - 2.0 * f * n) / (f - n),\n"
    "                       v.z);\n"
    "    v_color = lit(normal);\n"
    "    v_color_back = u_cloth != 0 ? lit(-normal) : v_color;\n"
    "    v_normal = length(normal) < 0.5 ? vec3(0.0) : normalize(normal);\n"
    "    v_uv = uv;\n"
    "    v_depth = v.z;\n"
    "    v_world = world + u_eye_world;\n"
    "}\n";

static const char g_fighter_fragment_text[] =
    "#version 430 core\n"
    "uniform sampler2D u_texture;\n"
    /* the entry of a colour table each texel is, and what the game has
     * done to the tables since the file was made (rb_palette) */
    "uniform sampler2D u_index;\n"
    "uniform sampler2D u_palette;\n"
    "uniform int u_paletted;\n"
    "uniform int u_cloth;\n"
    "uniform float u_cloth_near;\n"
    /* `smooth_light`: the same lights worked out at the pixel, from the
     * normal the corners' colours were lit from (docs/PORT.md,
     * "Lighting") */
    "uniform int u_smooth_light;\n"
    "uniform mat3 u_light;\n"
    "uniform mat3 u_color;\n"
    "uniform vec3 u_back;\n"
    "in vec2 v_uv;\n"
    "in vec3 v_color;\n"
    "in vec3 v_color_back;\n"
    "in vec3 v_normal;\n"
    "in float v_depth;\n"
    "in vec3 v_world;\n"
    "uniform vec3 u_eye_world;\n"
    /* a remade model's maps (rb_remade): the normal in tangent space,
     * OpenGL's convention; and ambient occlusion, roughness and metal */
    "uniform int u_normal_on;\n"
    "uniform int u_orm_on;\n"
    "uniform sampler2D u_normal_map;\n"
    "uniform sampler2D u_orm;\n"
    /* the normal turned by the map: the file has no tangents, so they are
     * worked out at the pixel from how the place and the texture point
     * change across it (as glTF's own sample viewer does) */
    "vec3 turned_normal(vec3 n, vec3 p, vec2 uv, vec3 m) {\n"
    "    vec3 dpx = dFdx(p);\n"
    "    vec3 dpy = dFdy(p);\n"
    "    vec2 dux = dFdx(uv);\n"
    "    vec2 duy = dFdy(uv);\n"
    "    float det = dux.x * duy.y - duy.x * dux.y;\n"
    "    if (abs(det) < 1e-12) { return n; }\n"
    "    vec3 t = (duy.y * dpx - dux.y * dpy) / det;\n"
    "    t = t - n * dot(n, t);\n"
    "    if (dot(t, t) < 1e-12) { return n; }\n"
    "    t = normalize(t);\n"
    "    vec3 b = cross(n, t);\n"
    "    return normalize(mat3(t, b, n) * m);\n"
    "}\n"
    /* a highlight of light from `l` seen from `v`, the GGX distribution
     * with Smith's masking and Schlick's Fresnel, times the light's turn:
     * what a unit of light gives back towards the eye */
    "vec3 highlight(vec3 n, vec3 v, vec3 l, float rough, vec3 f0) {\n"
    "    float nl = dot(n, l);\n"
    "    if (nl <= 0.0) { return vec3(0.0); }\n"
    "    float nv = max(dot(n, v), 1e-3);\n"
    "    vec3 h = normalize(l + v);\n"
    "    float nh = max(dot(n, h), 0.0);\n"
    "    float vh = max(dot(v, h), 0.0);\n"
    "    float a = rough * rough;\n"
    "    float a2 = a * a;\n"
    "    float d = nh * nh * (a2 - 1.0) + 1.0;\n"
    "    float dist = a2 / (3.14159265 * d * d);\n"
    "    float k = (rough + 1.0) * (rough + 1.0) / 8.0;\n"
    "    float g = nl / (nl * (1.0 - k) + k) * nv / (nv * (1.0 - k) + k);\n"
    "    vec3 f = f0 + (vec3(1.0) - f0) * pow(1.0 - vh, 5.0);\n"
    "    return dist * g * f / (4.0 * nv);\n"
    "}\n"
    "layout(location = 0) out vec4 o_color;\n"
    "layout(location = 1) out float o_depth;\n"
    /* the sun's maps (gl_sun.h), the lights of a frame (gl_lights.h) */
    PORT_GL_SUN_SHADER PORT_GL_LIGHTS_SHADER PORT_GL_TONE_SHADER
    "void main() {\n"
    "    vec4 texel = texture(u_texture, v_uv);\n"
    "    if (u_paletted != 0) {\n"
    "        vec4 entry = texture(u_index, v_uv);\n"
    "        if (entry.a > 0.5) {\n"
    "            vec4 change = texelFetch(u_palette,\n"
    "                ivec2(int(entry.r * 255.0 + 0.5), int(entry.g * 255.0 + 0.5)), 0);\n"
    "            texel.rgb = clamp(texel.rgb + change.rgb, 0.0, 1.0);\n"
    /* an entry the game has made nothing is not drawn */
    "            if (change.a < 0.0) { discard; }\n"
    "        }\n"
    "    }\n"
    /* a texel of nothing is not drawn, as the chip leaves it */
    "    if (texel.a < 0.5) { discard; }\n"
    /* the chip's five bits a channel times the colour, 128 being one; a
     * cloth's face seen from behind is lit from behind (the front being
     * the side its normal is on, gl_cloth.h) */
    "    bool is_back = u_cloth != 0 && !gl_FrontFacing;\n"
    "    vec3 lit = is_back ? v_color_back : v_color;\n"
    "    vec3 normal = is_back ? -v_normal : v_normal;\n"
    "    float length_of = length(normal);\n"
    /* a remade model's material (rb_remade); a model without one is
     * flat, unoccluded, rough and not metal */
    "    float ao = 1.0;\n"
    "    float rough = 0.8;\n"
    "    float metal = 0.0;\n"
    "    if (u_orm_on != 0) {\n"
    "        vec3 orm = texture(u_orm, v_uv).rgb;\n"
    "        ao = orm.r;\n"
    "        rough = clamp(orm.g, 0.05, 1.0);\n"
    "        metal = orm.b;\n"
    "    }\n"
    "    if (u_normal_on != 0 && length_of > 0.25) {\n"
    "        vec3 m = texture(u_normal_map, v_uv).xyz * 2.0 - 1.0;\n"
    "        normal = turned_normal(normal / length_of, v_world, v_uv, m);\n"
    "        length_of = 1.0;\n"
    "    }\n"
    /* the stage's lights at the pixel, the occlusion on the colour of the
     * dark (the light that comes from all about) */
    "    if ((u_smooth_light != 0 || u_normal_on != 0) && length_of > 0.25) {\n"
    "        vec3 ir = max(u_light * (normal / length_of), vec3(0.0))\n"
    "                * 4096.0;\n"
    "        lit = clamp(u_back * ao + (u_color * ir) / 16.0, 0.0, 255.0);\n"
    "    } else if (ao < 1.0) {\n"
    "        lit *= ao;\n"
    "    }\n"
    "    float sun_seen = 1.0;\n"
    /* `shadows map`: the sun's own share taken away where its map says it
     * does not reach, the fighter's own body casting on himself */
    "    if (u_sun_on != 0 && length_of > 0.25) {\n"
    "        vec3 n = normal / length_of;\n"
    "        float seen = sun_visible(v_world, n);\n"
    "        sun_seen = seen;\n"
    "        if (seen < 1.0) {\n"
    "            vec3 to_sun = vec3(u_light[0][0], u_light[1][0], u_light[2][0]);\n"
    "            float turn = max(dot(to_sun, n), 0.0);\n"
    "            lit = sun_shade(lit, u_color[0] * turn * 256.0, seen);\n"
    "        }\n"
    "    }\n"
    /* the game's own light, before the frame's are added: what the
     * tonemap holds the picture to (gl_post.h) */
    "    vec3 base_lit = lit;\n"
    "    if (u_lights_count != 0 && length_of > 0.25) {\n"
    "        lit += lights_add(v_world, normal / length_of);\n"
    "    }\n"
    /* a metal's colour is in its highlight, not in what it scatters */
    "    vec3 base = texel.rgb * 31.0 * base_lit / 16.0 * (1.0 - 0.6 * metal);\n"
    "    vec3 c = texel.rgb * 31.0 * lit / 16.0 * (1.0 - 0.6 * metal);\n"
    /* the sun's highlight, where the sun reaches: its colour in the
     * game's bytes (128 one) made the picture's */
    "    if (length_of > 0.25) {\n"
    "        vec3 to_sun = vec3(u_light[0][0], u_light[1][0], u_light[2][0]);\n"
    "        float of_sun = length(to_sun);\n"
    "        if (of_sun > 0.0) {\n"
    "            vec3 f0 = mix(vec3(0.04), texel.rgb, metal);\n"
    "            vec3 v = normalize(u_eye_world - v_world);\n"
    "            c += highlight(normal / length_of, v, to_sun / of_sun, rough,\n"
    "                           f0) * (u_color[0] * 4096.0 / 16.0)\n"
    "                 * (255.0 / 128.0) * sun_seen;\n"
    "        }\n"
    "    }\n"
    "    o_color = vec4(tone_map(base, c) / 255.0, 1.0);\n"
    /* the depth the layer is held to the scene by: a cloth's nearer by
     * what the game sorts its faces nearer by (render_SidedDepth), so
     * that a hem on the ground is not cut by the ground nor painted over
     * by the shadow under it, as the game's own is not */
    "    o_depth = v_depth - (u_cloth != 0 ? u_cloth_near : 0.0);\n"
    "}\n";

/* The layer laid over the picture. */
static const char g_composite_vertex_text[] =
    "#version 330 core\n"
    "layout(location = 0) in vec2 a_corner;\n"
    "uniform vec4 u_rect;\n" /* in the buffer's pixels */
    "uniform vec2 u_target;\n"
    "void main() {\n"
    "    vec2 at = u_rect.xy + a_corner * u_rect.zw;\n"
    "    gl_Position = vec4(at / u_target * 2.0 - vec2(1.0), 0.0, 1.0);\n"
    "}\n";

static const char g_composite_fragment_text[] =
    "#version 330 core\n"
    /* 1: the layer was taken down from several samples a pixel, and its
     * alpha is how much of a pixel the models cover (port_GlFighterTakeDown):
     * an edge is mixed over the picture by it. 2: one sample a pixel, laid
     * over the picture; 0: into the shadows' mask, whose alpha is 1. Over
     * the picture the alpha says the fighters painted it (gl_post.h). */
    "uniform int u_soft;\n"
    "uniform sampler2D u_layer;\n"
    "uniform sampler2D u_layer_depth;\n"
    "uniform usampler2D u_ground_slots;\n"
    "uniform int u_ground_order;\n"
    "uniform vec2 u_origin;\n"
    "uniform float u_depth_range;\n"
    "out vec4 o_color;\n"
    /* the ordering-table slot a depth is sorted at (render_OtIndexShifted):
     * the coprocessor has a fighter's depth scaled down by the scale he is
     * drawn at, and the renderer shifts it by three less that scale into
     * the table (render_DrawSkinned, render_DrawPart), so a depth in the
     * world's units goes in shifted by three whatever the scale */
    "int slot_of(int depth) {\n"
    "    int scaled = depth >> 3;\n"
    "    int octave = scaled >> 11;\n"
    "    int fraction = (scaled & 2047) - 4096;\n"
    "    return (fraction >> (octave & 31)) & 4095;\n"
    "}\n"
    "void main() {\n"
    "    ivec2 at = ivec2(gl_FragCoord.xy - u_origin);\n"
    "    vec4 c = texelFetch(u_layer, at, 0);\n"
    "    if (c.a < (u_soft == 1 ? 0.01 : 0.5)) { discard; }\n"
    "    float deep = texelFetch(u_layer_depth, at, 0).r;\n"
    /* held against the ground's mesh by the slots, as the game's own
     * primitives of a fighter are (gl_draw.c, port_GlIsOverGround) */
    "    if (u_ground_order != 0 &&\n"
    "        texelFetch(u_ground_slots, ivec2(gl_FragCoord.xy), 0).r\n"
    "            < uint(slot_of(int(clamp(deep, 0.0, 1048575.0))))) {\n"
    "        discard;\n"
    "    }\n"
    "    o_color = vec4(c.rgb, u_soft == 1 ? c.a : u_soft == 2 ? 0.95 : 1.0);\n"
    /* what the scene paints after this is held against the fighter */
    "    gl_FragDepth = clamp(deep / u_depth_range, 0.0, 1.0);\n"
    "}\n";

/* The layer of several samples a pixel taken down to one: the colour the
 * average of the samples the models cover, the alpha the share of them
 * they cover, and the depth the nearest of theirs (the far plane where
 * they cover none). */
static const char g_take_down_vertex_text[] =
    "#version 330 core\n"
    "layout(location = 0) in vec2 a_corner;\n"
    "void main() {\n"
    "    gl_Position = vec4(a_corner * 2.0 - vec2(1.0), 0.0, 1.0);\n"
    "}\n";

static const char g_take_down_fragment_text[] =
    "#version 330 core\n"
    "uniform sampler2DMS u_color;\n"
    "uniform sampler2DMS u_depth;\n"
    "uniform int u_samples;\n"
    "uniform float u_far;\n"
    /* where the models are; nothing is read outside it */
    "uniform vec4 u_box;\n"
    "layout(location = 0) out vec4 o_color;\n"
    "layout(location = 1) out float o_depth;\n"
    "void main() {\n"
    "    ivec2 at = ivec2(gl_FragCoord.xy);\n"
    "    if (any(lessThan(gl_FragCoord.xy, u_box.xy))\n"
    "        || any(greaterThanEqual(gl_FragCoord.xy, u_box.xy + u_box.zw))) {\n"
    "        o_color = vec4(0.0);\n"
    "        o_depth = u_far;\n"
    "        return;\n"
    "    }\n"
    "    vec3 sum = vec3(0.0);\n"
    "    float covered = 0.0;\n"
    "    float nearest = u_far;\n"
    "    for (int i = 0; i < u_samples; i++) {\n"
    "        vec4 c = texelFetch(u_color, at, i);\n"
    "        if (c.a >= 0.5) {\n"
    "            sum += c.rgb;\n"
    "            covered += 1.0;\n"
    "            nearest = min(nearest, texelFetch(u_depth, at, i).r);\n"
    "        }\n"
    "    }\n"
    "    o_color = covered > 0.0\n"
    "        ? vec4(sum / covered, covered / float(u_samples))\n"
    "        : vec4(0.0);\n"
    "    o_depth = nearest;\n"
    "}\n";

/* ---- starting ---- */

static void port_GlFighterSay(const char *what, const char *more) {
    snprintf(g_fighter.problem, sizeof(g_fighter.problem), "%s%s", what,
             more != NULL ? more : "");
}

static GLuint port_GlFighterShader(GLenum kind, const char *text) {
    GLuint shader = glCreateShader(kind);
    GLint ok = GL_FALSE;

    glShaderSource(shader, 1, &text, NULL);
    glCompileShader(shader);
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        static char log[2048];

        glGetShaderInfoLog(shader, (GLsizei)sizeof(log), NULL, log);
        port_GlFighterSay("a shader does not compile: ", log);
        return 0;
    }
    return shader;
}

static GLuint port_GlFighterProgram(
    const char *vertex_text, const char *fragment_text) {
    GLuint vertex = port_GlFighterShader(GL_VERTEX_SHADER, vertex_text);
    GLuint fragment = port_GlFighterShader(GL_FRAGMENT_SHADER, fragment_text);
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
        static char log[2048];

        glGetProgramInfoLog(program, (GLsizei)sizeof(log), NULL, log);
        port_GlFighterSay("the shaders do not link: ", log);
        return 0;
    }
    return program;
}

const char *port_GlFighterStart(void *(*getproc)(const char *name)) {
    static const GLfloat corners[12] = {0, 0, 1, 0, 0, 1, 1, 0, 1, 1, 0, 1};
    const char *cull = getenv("RB_FIGHTER_CULL");
    const char *smooth_cloth = getenv("RB_HD_CLOTH");
    const char *held_cloth = getenv("RB_HD_CLOTH_HOLD");

    g_fighter.problem[0] = 0;
#define GL(result, name, args)                                                 \
    name = (result(*) args)getproc(#name);                                     \
    if (name == NULL) {                                                        \
        port_GlFighterSay("OpenGL has no ", #name);                            \
        return g_fighter.problem;                                              \
    }
    PORT_GL_FIGHTER_FUNCTIONS
#undef GL
    g_fighter.program =
        port_GlFighterProgram(g_fighter_vertex_text, g_fighter_fragment_text);
    g_fighter.composite_program = port_GlFighterProgram(
        g_composite_vertex_text, g_composite_fragment_text);
    g_fighter.take_down_program = port_GlFighterProgram(
        g_take_down_vertex_text, g_take_down_fragment_text);
    if (g_fighter.program == 0 || g_fighter.composite_program == 0 ||
        g_fighter.take_down_program == 0) {
        return g_fighter.problem;
    }
#define AT(member, name)                                                       \
    g_fighter.member = glGetUniformLocation(g_fighter.program, name)
    AT(at_joint, "u_joint");
    AT(at_world, "u_world");
    AT(at_dual, "u_dual");
    AT(at_joints, "u_joints");
    AT(at_index, "u_index");
    AT(at_palette, "u_palette");
    AT(at_paletted, "u_paletted");
    AT(at_view, "u_view");
    AT(at_h, "u_h");
    AT(at_screen, "u_screen");
    AT(at_scale, "u_scale");
    AT(at_origin, "u_origin");
    AT(at_size, "u_size");
    AT(at_light, "u_light");
    AT(at_color, "u_color");
    AT(at_back, "u_back");
    AT(at_smooth_light, "u_smooth_light");
    AT(at_tone_on, "u_tone_on");
    AT(at_texture, "u_texture");
    AT(at_cloth, "u_cloth");
    AT(at_cloth_near, "u_cloth_near");
    AT(at_cloth_t, "u_cloth_t");
    AT(at_cloth_camera, "u_cloth_camera");
    AT(at_eye_world, "u_eye_world");
    AT(at_normal_on, "u_normal_on");
    AT(at_orm_on, "u_orm_on");
    AT(at_normal_map, "u_normal_map");
    AT(at_orm, "u_orm");
    port_GlSunLocate(g_fighter.program, &g_fighter.sun);
    port_GlLightsLocate(g_fighter.program, &g_fighter.lights);
#undef AT
#define AT(member, name)                                                       \
    g_fighter.member = glGetUniformLocation(g_fighter.composite_program, name)
    AT(c_at_layer, "u_layer");
    AT(c_at_layer_depth, "u_layer_depth");
    AT(c_at_ground_slots, "u_ground_slots");
    AT(c_at_ground_order, "u_ground_order");
    AT(c_at_origin, "u_origin");
    AT(c_at_rect, "u_rect");
    AT(c_at_target, "u_target");
    AT(c_at_depth_range, "u_depth_range");
    AT(c_at_soft, "u_soft");
#undef AT
#define AT(member, name)                                                       \
    g_fighter.member = glGetUniformLocation(g_fighter.take_down_program, name)
    AT(t_at_color, "u_color");
    AT(t_at_depth, "u_depth");
    AT(t_at_samples, "u_samples");
    AT(t_at_far, "u_far");
    AT(t_at_box, "u_box");
#undef AT
    glGenVertexArrays(1, &g_fighter.quad_array);
    glGenBuffers(1, &g_fighter.quad_buffer);
    glBindVertexArray(g_fighter.quad_array);
    glBindBuffer(GL_ARRAY_BUFFER, g_fighter.quad_buffer);
    glBufferData(
        GL_ARRAY_BUFFER, (GLsizeiptr)sizeof(corners), corners, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(GLfloat), NULL);
    glEnableVertexAttribArray(0);
    glBindVertexArray(0);
    {
        s32 i;

        for (i = 0; i < LAYERS; i++) {
            FighterLayer *layer = &g_fighter.layer[i];

            glGenFramebuffers(1, &layer->framebuffer);
            glGenTextures(1, &layer->color);
            glGenTextures(1, &layer->depth_value);
            glGenRenderbuffers(1, &layer->depth);
            glGenFramebuffers(1, &layer->multi_framebuffer);
            glGenTextures(1, &layer->multi_color);
            glGenTextures(1, &layer->multi_depth_value);
            glGenRenderbuffers(1, &layer->multi_depth);
        }
    }
    glGenTextures(PLACES, g_fighter.palette_texture);
    {
        s32 i;

        for (i = 0; i < PLACES; i++) {
            g_fighter.place[i].model = -1;
        }
        /* the tiny model has the first of its views alone */
        for (i = 0; i < PORT_FIGHTER_SLOTS; i++) {
            g_fighter.tiny_before[i].model_id = -1;
            g_fighter.tiny_latest[i].model_id = -1;
        }
    }
    /* which way round a face is its front, as the console's (the
     * renderer's own test: render_FaceFront) */
    g_fighter.cull = cull != NULL ? atoi(cull) : 1;
    g_fighter.is_cloth_smooth = smooth_cloth == NULL || atoi(smooth_cloth) != 0;
    g_fighter.is_cloth_held = held_cloth == NULL || atoi(held_cloth) != 0;
    g_fighter.tween_phase = -1;
    {
        /* the cloths and the bodies they are kept out of, on the card:
         * without it a cloth is the game's own faces */
        const char *why = port_GlFighterCardStart(getproc);

        if (why != NULL) {
            port_GlFighterSay("the cloth cannot be made on the card: ", why);
        }
    }
    g_fighter.is_started = TRUE;
    return NULL;
}

void port_GlFighterSetOn(s32 on) { g_fighter.is_on = on != 0; }

void port_GlFighterCountCloth(s32 on) { g_fighter.is_counting_cloth = on != 0; }

s32 port_GlFighterIsOn(void) { return g_fighter.is_on && g_fighter.is_started; }

void port_GlFighterSetFolder(const char *folder) {
    s32 i;

    if (folder == NULL) {
        /* the mods' own (port_ModFind) */
        folder = "";
    }
    snprintf(g_fighter.folder, sizeof(g_fighter.folder), "%s", folder);
    /* the folder changed: every model is looked for again */
    for (i = 0; i < MODELS_MAX; i++) {
        if (g_fighter.model[i].state == MODEL_MISSING) {
            g_fighter.model[i].state = MODEL_UNTRIED;
        }
    }
    for (i = 0; i < MOD_WEAPON_MODELS; i++) {
        if (g_fighter.mod_weapon_model[i].state == MODEL_MISSING) {
            g_fighter.mod_weapon_model[i].state = MODEL_UNTRIED;
        }
    }
    for (i = 0; i < WEAPON_FILES; i++) {
        if (g_fighter.weapon_model[i].state == MODEL_MISSING) {
            g_fighter.weapon_model[i].state = MODEL_UNTRIED;
        }
    }
    for (i = 0; i < TINY_FILES; i++) {
        if (g_fighter.tiny_model[i].state == MODEL_MISSING) {
            g_fighter.tiny_model[i].state = MODEL_UNTRIED;
        }
    }
}

const PortGlFighterCounts *port_GlFighterCounts(void) {
    /* the cloth's places inside the body are counted on the card */
    if (g_fighter.is_started) {
        port_GlFighterCardCounts(&g_fighter.counts.cloth_inside,
                                 &g_fighter.counts.cloth_left_inside);
    }
    return &g_fighter.counts;
}

const char *port_GlFighterProblem(void) {
    return g_fighter.problem[0] != 0 ? g_fighter.problem : NULL;
}

/* ---- the models ---- */

static const char *port_GlFighterFileName(s32 model_id) {
    s32 file = model_id >= MODEL_FIRST_REMAPPED + MODEL_REMAP
                   ? model_id - MODEL_REMAP
                   : model_id;

    if (file < 0 || file >= MODEL_FILES) {
        return NULL;
    }
    return g_model_files[file];
}

/* A picture for the card. `is_smooth`: a picture drawn finer than the
 * console's (larger than the colour tables' picture of the same layout,
 * tools/fighter_hd.py), read between its texels and from smaller copies
 * of itself where it is drawn small; otherwise the console's own texels,
 * which are blocks. */
static GLuint port_GlFighterTexture(
    const PortFighterTexture *t, s32 is_smooth) {
    GLuint texture = 0;

    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, t->w, t->h, 0, GL_RGBA,
                 GL_UNSIGNED_BYTE, t->rgba);
    if (is_smooth) {
        glGenerateMipmap(GL_TEXTURE_2D);
    }
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER,
                    is_smooth ? GL_LINEAR_MIPMAP_LINEAR : GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER,
                    is_smooth ? GL_LINEAR : GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return texture;
}

/* A cloth of the file's as a smooth surface, and what the card draws it
 * from: the places and normals are written again each picture. */
static void port_GlFighterMakeCloth(
    FighterModel *model, const PortFighterFileCloth *from) {
    FighterCloth *cloth = &model->cloth[model->cloth_count];
    PortGlCloth *surface;

    if (!g_fighter.is_cloth_smooth ||
        from->point_count > PORT_FIGHTER_CLOTH_POINTS) {
        return;
    }
    surface = port_GlClothMake(
        from->point_count, from->face_count, from->corners,
        (const s32(*)[4])from->face, (const float(*)[4][2])from->uv);
    if (surface == NULL) {
        return;
    }
    cloth->mesh = from->mesh;
    cloth->surface = surface;
    cloth->card = port_GlFighterCardCloth(surface);
    if (cloth->card == NULL) {
        port_GlClothFree(surface);
        return;
    }
    /* the vertices are read by their number from the buffer the card
     * made them into (the fighters' shader, u_cloth) */
    glGenVertexArrays(1, &cloth->array);
    glGenBuffers(1, &cloth->elements);
    glBindVertexArray(cloth->array);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, cloth->elements);
    glBufferData(
        GL_ELEMENT_ARRAY_BUFFER,
        (GLsizeiptr)((size_t)port_GlClothTriangles(surface) * 3 * sizeof(u32)),
        port_GlClothIndices(surface), GL_STATIC_DRAW);
    glBindVertexArray(0);
    model->cloth_count++;
}

/* The numbers of the box a model's shadow is cast in
 * (port_GlFighterCastOf): a vertex is the sum of its terms, each a bone's
 * rotation of a vector and a share of its place, so it is no farther
 * from its shares of the places than its vectors' lengths together; and
 * where its shares add up to one, those shares of the places are no
 * farther from any point than the shares' sizes times the farthest
 * place. */
static void port_GlFighterCastBox(
    FighterModel *model, const PortFighterFile *file, const float (*band)[4]) {
    s32 i;
    s32 k;

    model->is_cast_boxed = TRUE;
    model->cast_reach = 0.0f;
    model->cast_shares = 0.0f;
    memset(model->bone_reach, 0, sizeof(model->bone_reach));
    memset(model->bone_share, 0, sizeof(model->bone_share));
    for (i = 0; i < file->vertex_count; i++) {
        const PortFighterVertex *v = &file->vertices[i];
        float share[PORT_FIGHTER_FILE_JOINTS];
        double reach = 0.0;
        double shares = 0.0;
        double sizes = 0.0;
        s32 largest = 0;
        s32 j;

        memset(share, 0, sizeof(share));
        for (k = 0; k < PORT_FIGHTER_TERMS; k++) {
            const float *term = v->term[k];
            s32 bone = v->term_joint[k] % PORT_FIGHTER_FILE_JOINTS;

            share[bone] += term[3] < 0.0f ? -term[3] : term[3];
            if (share[bone] > share[largest]) {
                largest = bone;
            }
        }
        for (j = 0; j < PORT_FIGHTER_FILE_JOINTS; j++) {
            if (j != largest &&
                share[j] + 0.001f > model->bone_share[largest][j] &&
                share[j] > 0.0f) {
                model->bone_share[largest][j] = share[j] + 0.001f;
            }
        }
        for (k = 0; k < PORT_FIGHTER_TERMS; k++) {
            const float *term = v->term[k];

            reach += port_GlClothRoot(
                (double)term[0] * term[0] + (double)term[1] * term[1] +
                (double)term[2] * term[2]);
            shares += term[3];
            sizes += term[3] < 0.0f ? -term[3] : term[3];
        }
        if (shares < 0.999 || shares > 1.001) {
            model->is_cast_boxed = FALSE;
        }
        /* a little over, for the card's rounding */
        if ((float)reach + 1.0f > model->cast_reach) {
            model->cast_reach = (float)reach + 1.0f;
        }
        if ((float)reach + 1.0f > model->bone_reach[largest]) {
            model->bone_reach[largest] = (float)reach + 1.0f;
        }
        if ((float)sizes + 0.01f > model->cast_shares) {
            model->cast_shares = (float)sizes + 0.01f;
        }
        /* a vertex of a joint's band (gl_joints.h) is turned about the
         * joint, whatever its terms */
        if (band != NULL) {
            float joint = port_GlJointsReach(file, band[i], v->place, largest);

            if (joint > model->bone_reach[largest]) {
                model->bone_reach[largest] = joint;
            }
            if (joint > model->cast_reach) {
                model->cast_reach = joint;
            }
        }
    }
}

/* The model's joints' bands (gl_joints.h), worked out of its bind pose
 * once, as it loads: a buffer of them, attribute 15 of its vertex array,
 * where any vertex is in one; and the boxes it is cast and drawn in, which
 * hold the bands turned. */
static void port_GlFighterJoints(
    FighterModel *model, const PortFighterFile *file) {
    float(*band)[4] = NULL;

    model->band = 0;
    if (file->vertex_count > 0) {
        band = malloc((size_t)file->vertex_count * sizeof(*band));
    }
    if (band != NULL && port_GlJointsWeigh(file, band) > 0) {
        glGenBuffers(1, &model->band);
        glBindVertexArray(model->array);
        glBindBuffer(GL_ARRAY_BUFFER, model->band);
        glBufferData(GL_ARRAY_BUFFER,
                     (GLsizeiptr)((size_t)file->vertex_count * sizeof(*band)),
                     band, GL_STATIC_DRAW);
        glVertexAttribPointer(15, 4, GL_FLOAT, GL_FALSE, 0, NULL);
        glEnableVertexAttribArray(15);
        glBindVertexArray(0);
    }
    port_GlFighterCastBox(
        model, file, model->band != 0 ? (const float(*)[4])band : NULL);
    free(band);
}

/* A model's file, `name`.glb, read and made ready for the card the first
 * time it is asked for. */
static FighterModel *port_GlFighterLoad(
    FighterModel *model, const char *name, s32 is_mod_key) {
    PortFighterFile file;
    const PortFighterVertex *one = NULL;
    const char *why;
    char path[700];
    s32 i;

    if (model->state == MODEL_LOADED) {
        return model;
    }
    if (model->state == MODEL_MISSING) {
        return NULL;
    }
    model->state = MODEL_MISSING;
    if (is_mod_key) {
        /* a mod's weapon's own model: always the mods' models/, by its
         * whole key */
        const char *found = port_ModFind(PORT_MOD_MODELS, name);

        if (found == NULL) {
            return NULL;
        }
        snprintf(path, sizeof(path), "%s", found);
    } else if (g_fighter.folder[0] != 0) {
        snprintf(path, sizeof(path), "%s/%s.glb", g_fighter.folder, name);
    } else {
        /* a mod's models/ folder: the key is the file's name in small
         * letters (docs/MODS.md) */
        char key[8];
        const char *found;

        for (i = 0; name[i] != 0 && i < (s32)sizeof(key) - 1; i++) {
            key[i] = (char)(name[i] >= 'A' && name[i] <= 'Z' ? name[i] + 32
                                                             : name[i]);
        }
        key[i] = 0;
        found = port_ModFind(PORT_MOD_MODELS, key);
        if (found == NULL) {
            return NULL;
        }
        snprintf(path, sizeof(path), "%s", found);
    }
    why = port_FighterFileRead(path, &file);
    if (why != NULL) {
        if (strcmp(why, "no such file") != 0) {
            g_fighter.counts.failed++;
            snprintf(g_fighter.problem, sizeof(g_fighter.problem), "%s: %s",
                     path, why);
        }
        return NULL;
    }
    glGenVertexArrays(1, &model->array);
    glGenBuffers(1, &model->buffer);
    glGenBuffers(1, &model->elements);
    glBindVertexArray(model->array);
    glBindBuffer(GL_ARRAY_BUFFER, model->buffer);
    glBufferData(
        GL_ARRAY_BUFFER, (GLsizeiptr)((size_t)file.vertex_count * sizeof(*one)),
        file.vertices, GL_STATIC_DRAW);
    glVertexAttribPointer(
        0, 3, GL_FLOAT, GL_FALSE, (GLsizei)sizeof(*one), one->place);
    glVertexAttribPointer(
        1, 3, GL_FLOAT, GL_FALSE, (GLsizei)sizeof(*one), one->normal);
    glVertexAttribPointer(
        2, 2, GL_FLOAT, GL_FALSE, (GLsizei)sizeof(*one), one->uv);
    glVertexAttribPointer(
        3, 4, GL_FLOAT, GL_FALSE, (GLsizei)sizeof(*one), one->weight);
    glVertexAttribIPointer(
        4, 4, GL_UNSIGNED_BYTE, (GLsizei)sizeof(*one), one->joint);
    for (i = 0; i < PORT_FIGHTER_TERMS; i++) {
        glVertexAttribPointer((GLuint)(5 + i), 4, GL_FLOAT, GL_FALSE,
                              (GLsizei)sizeof(*one), one->term[i]);
    }
    glVertexAttribIPointer(
        13, 4, GL_UNSIGNED_BYTE, (GLsizei)sizeof(*one), one->term_joint);
    glVertexAttribIPointer(
        14, 4, GL_UNSIGNED_BYTE, (GLsizei)sizeof(*one), one->term_joint + 4);
    for (i = 0; i < 15; i++) {
        glEnableVertexAttribArray((GLuint)i);
    }
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, model->elements);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                 (GLsizeiptr)((size_t)file.index_count * sizeof(u32)),
                 file.indices, GL_STATIC_DRAW);
    glBindVertexArray(0);
    model->part_count = file.part_count;
    for (i = 0; i < file.part_count; i++) {
        model->part[i] = file.part[i];
    }
    for (i = 0; i < file.texture_count; i++) {
        /* a material's maps are smoothed as any picture finer than the
         * colour tables' is */
        model->texture[i] = port_GlFighterTexture(
            &file.texture[i],
            file.is_map[i] ||
                (file.index.w > 0 && file.texture[i].w > file.index.w));
    }
    for (i = 0; i < PORT_FIGHTER_FILE_JOINTS; i++) {
        if (file.has_joint[i]) {
            memcpy(model->inverse_bind[i], file.inverse_bind[i],
                   sizeof(model->inverse_bind[i]));
        } else {
            s32 k;

            /* a bone the file has no joint for moves nothing of it */
            for (k = 0; k < 16; k++) {
                model->inverse_bind[i][k] = (k % 5 == 0) ? 1.0f : 0.0f;
            }
        }
    }
    model->triangles = file.index_count / 3;
    model->vertex_count = file.vertex_count;
    port_GlFighterJoints(model, &file);
    model->clut_count = 0;
    if (file.clut_count > 0 && file.index.w > 0) {
        model->clut = malloc((size_t)file.clut_count * sizeof(*model->clut));
        if (model->clut != NULL) {
            memcpy(model->clut, file.clut,
                   (size_t)file.clut_count * sizeof(*model->clut));
            model->clut_count = file.clut_count;
            /* an entry is a whole number: never smoothed */
            model->index_texture = port_GlFighterTexture(&file.index, FALSE);
        }
    }
    model->cloth_count = 0;
    if (file.part_count > 0 && file.part[0].texture >= 0) {
        model->cloth_texture = model->texture[file.part[0].texture];
        for (i = 0; i < file.cloth_count; i++) {
            port_GlFighterMakeCloth(model, &file.cloth[i]);
        }
    }
    port_FighterFileFree(&file);
    model->state = MODEL_LOADED;
    g_fighter.counts.loaded++;
    return model;
}

/* These three are asked for every primitive of a fighter the game draws,
 * every picture: a model that is loaded is given at once, without the
 * file's name made again (a `snprintf` a primitive) or the loader's own
 * frame, which is large enough to be probed page by page
 * (`___chkstk_ms`). */
static FighterModel *port_GlFighterModel(s32 model_id) {
    const char *name;

    if (model_id >= 0 && model_id < MODELS_MAX &&
        g_fighter.model[model_id].state == MODEL_LOADED) {
        return &g_fighter.model[model_id];
    }
    name = port_GlFighterFileName(model_id);
    if (model_id < 0 || model_id >= MODELS_MAX || name == NULL) {
        return NULL;
    }
    return port_GlFighterLoad(&g_fighter.model[model_id], name, FALSE);
}

/* A weapon model's (enum WeaponModel): `W00` to `W57`. */
static FighterModel *port_GlFighterWeaponModel(s32 weapon) {
    char name[8];

    if (weapon < 0 || weapon >= WEAPON_FILES) {
        return NULL;
    }
    if (g_fighter.weapon_model[weapon].state == MODEL_LOADED) {
        return &g_fighter.weapon_model[weapon];
    }
    if (g_fighter.weapon_model[weapon].state == MODEL_MISSING) {
        return NULL;
    }
    snprintf(name, sizeof(name), "W%02d", weapon);
    return port_GlFighterLoad(&g_fighter.weapon_model[weapon], name, FALSE);
}

/* The model a weapon as drawn this frame is drawn from: a mod's weapon's
 * own (`model =`, port_WeaponHeldModel), found by its key, or else the
 * weapon model's (`W00` to `W57`). A key keeps one place among
 * MOD_WEAPON_MODELS for the run; its pointer is the weapons' table's,
 * which does not change. */
static FighterModel *port_GlFighterWeaponOf(const PortFighterWeapon *weapon) {
    FighterModel *model;
    s32 i;

    if (weapon->model_key == NULL) {
        return port_GlFighterWeaponModel(weapon->weapon);
    }
    for (i = 0; i < MOD_WEAPON_MODELS; i++) {
        if (g_fighter.mod_weapon_key[i] == NULL) {
            g_fighter.mod_weapon_key[i] = weapon->model_key;
        }
        if (g_fighter.mod_weapon_key[i] == weapon->model_key) {
            break;
        }
    }
    model = i < MOD_WEAPON_MODELS ? &g_fighter.mod_weapon_model[i] : NULL;
    if (model == NULL || model->state == MODEL_MISSING) {
        return port_GlFighterWeaponModel(weapon->weapon);
    }
    if (model->state == MODEL_LOADED) {
        return model;
    }
    model = port_GlFighterLoad(model, weapon->model_key, TRUE);
    return model != NULL ? model : port_GlFighterWeaponModel(weapon->weapon);
}

/* A tiny model's (g_model_tiny_ids): `T00` to `T26`. */
static FighterModel *port_GlFighterTinyModel(s32 tiny) {
    char name[8];

    if (tiny < 0 || tiny >= TINY_FILES) {
        return NULL;
    }
    if (g_fighter.tiny_model[tiny].state == MODEL_LOADED) {
        return &g_fighter.tiny_model[tiny];
    }
    if (g_fighter.tiny_model[tiny].state == MODEL_MISSING) {
        return NULL;
    }
    snprintf(name, sizeof(name), "T%02d", tiny);
    return port_GlFighterLoad(&g_fighter.tiny_model[tiny], name, FALSE);
}

/* ---- a frame ---- */

void port_GlFighterNewFrame(void) {
    g_fighter.is_drawn = FALSE;
    g_fighter.is_laid = FALSE;
    g_fighter.is_tiny_drawn = FALSE;
}

/* The slot whose model the primitive is a drawing of, by where its node
 * is, or -1. */
static s32 port_GlFighterSlotOf(
    const PortRemasterPrim *prim, const PortFighterView *views) {
    s32 slot;

    for (slot = 0; slot < PORT_FIGHTER_SLOTS; slot++) {
        const PortFighterView *view = &views[slot];

        if (view->model_id >= 0 && prim->id.object >= view->nodes_from &&
            prim->id.object < view->nodes_to) {
            return slot;
        }
    }
    return -1;
}

/* A square root, by Newton's steps: the program is linked with no maths
 * library. Forty of them, as it always was, but the steps stop where they
 * have come to rest: a step that gives what it was given gives it ever
 * after, and one that gives what the step before it was given goes back
 * and forth between the two, so the fortieth is known. The same number
 * to the bit, in some six steps where forty were taken: a fighter's pose
 * takes three of these a bone, and they were most of posing him
 * (2026-11-18). */
#define ROOT_STEPS 40

static double port_GlFighterRoot(double x) {
    double before = 0.0;
    double r = x > 1.0 ? x : 1.0;
    s32 i;

    if (x <= 0.0) {
        return 0.0;
    }
    for (i = 1; i <= ROOT_STEPS; i++) {
        double next = 0.5 * (r + x / r);

        if (next == r) {
            return next;
        }
        if (i >= 2 && next == before) {
            /* back and forth: step i gives `next`, step i + 1 `r` */
            return (ROOT_STEPS - i) % 2 == 0 ? next : r;
        }
        before = r;
        r = next;
    }
    return r;
}

/* A matrix's rotation part between two, made a rotation again. */
static void port_GlFighterMixRotation(
    double *out, const s16 *a, const s16 *b, double t) {
    double row[3][3];
    s32 i;
    s32 j;

    for (i = 0; i < 3; i++) {
        for (j = 0; j < 3; j++) {
            row[i][j] = ((1.0 - t) * a[i * 3 + j] + t * b[i * 3 + j]) / 4096.0;
        }
    }
    /* Gram-Schmidt on the columns: the bones are turned, never stretched */
    for (j = 0; j < 3; j++) {
        double length;
        s32 k;

        for (k = 0; k < j; k++) {
            double dot = 0.0;

            for (i = 0; i < 3; i++) {
                dot += row[i][j] * row[i][k];
            }
            for (i = 0; i < 3; i++) {
                row[i][j] -= dot * row[i][k];
            }
        }
        length =
            port_GlFighterRoot(row[0][j] * row[0][j] + row[1][j] * row[1][j] +
                               row[2][j] * row[2][j]);
        if (length < 1e-9) {
            length = 1.0;
        }
        for (i = 0; i < 3; i++) {
            row[i][j] /= length;
        }
    }
    for (i = 0; i < 9; i++) {
        out[i] = row[i / 3][i % 3];
    }
}

/* The view a fighter is drawn with: the frame's own, or between the
 * frame on show and the one after it. Rotations as numbers, 1 being 1. */
typedef struct {
    double bone_rotation[PORT_FIGHTER_BONES][9];
    double bone_place[PORT_FIGHTER_BONES][3];
    double view[9];
    double camera[3];
    double h;
    double ofx;
    double ofy;
    /* the lights: their matrix and colours, and the colour of the dark */
    const s16 *light;
    const s16 *color;
    const s32 *back;
} FighterPose;

static void port_GlFighterPoseOf(FighterPose *pose, const PortFighterView *a,
                                 const PortFighterView *b, double t) {
    s32 i;
    s32 k;

    if (b == NULL || b->model_id != a->model_id) {
        b = a;
        t = 0.0;
    }
    for (i = 0; i < PORT_FIGHTER_BONES; i++) {
        port_GlFighterMixRotation(
            pose->bone_rotation[i], a->bone[i].m, b->bone[i].m, t);
        for (k = 0; k < 3; k++) {
            pose->bone_place[i][k] =
                (1.0 - t) * a->bone[i].t[k] + t * b->bone[i].t[k];
        }
    }
    /* the view as the stage's mesh mixes it (port_GlStageMixView): each
     * number of the rotation evenly */
    for (i = 0; i < 9; i++) {
        pose->view[i] = ((1.0 - t) * a->view[i] + t * b->view[i]) / 4096.0;
    }
    for (k = 0; k < 3; k++) {
        pose->camera[k] = (1.0 - t) * a->camera[k] + t * b->camera[k];
    }
    pose->h = (1.0 - t) * a->h + t * b->h;
    pose->ofx = ((1.0 - t) * a->ofx + t * b->ofx) / 65536.0;
    pose->ofy = ((1.0 - t) * a->ofy + t * b->ofy) / 65536.0;
    pose->light = t < 0.5 ? a->light : b->light;
    pose->color = t < 0.5 ? a->color : b->color;
    pose->back = t < 0.5 ? a->back : b->back;
}

/* The layer's buffers of `samples` samples a pixel, `w` by `h`, and the
 * framebuffer of them bound. */
static s32 port_GlFighterMultiLayer(
    FighterLayer *layer, s32 w, s32 h, s32 samples) {
    static const GLenum both[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};

    glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, layer->multi_color);
    glTexImage2DMultisample(
        GL_TEXTURE_2D_MULTISAMPLE, samples, GL_RGBA8, w, h, GL_TRUE);
    glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, layer->multi_depth_value);
    glTexImage2DMultisample(
        GL_TEXTURE_2D_MULTISAMPLE, samples, GL_R32F, w, h, GL_TRUE);
    glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, 0);
    glBindRenderbuffer(GL_RENDERBUFFER, layer->multi_depth);
    glRenderbufferStorageMultisample(
        GL_RENDERBUFFER, samples, GL_DEPTH_COMPONENT24, w, h);
    glBindFramebuffer(GL_FRAMEBUFFER, layer->multi_framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                           GL_TEXTURE_2D_MULTISAMPLE, layer->multi_color, 0);
    glFramebufferTexture2D(
        GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D_MULTISAMPLE,
        layer->multi_depth_value, 0);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
                              GL_RENDERBUFFER, layer->multi_depth);
    glDrawBuffers(2, both);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        port_GlFighterSay(
            "the fighters' layer of several samples cannot be drawn into",
            NULL);
        layer->samples = 0;
        return FALSE;
    }
    layer->samples = samples;
    return TRUE;
}

/* A layer the models are drawn into: at least `w` by `h`, with `samples`
 * samples a pixel (more than one: port_GlFighterTakeDown before it is
 * read). */
static s32 port_GlFighterLayer(FighterLayer *layer, s32 w, s32 h, s32 samples) {
    static const GLenum both[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};

    if (samples < 2) {
        samples = 1;
    }
    if (w <= layer->w && h <= layer->h &&
        (samples == 1 || samples == layer->samples)) {
        if (samples > 1) {
            glBindFramebuffer(GL_FRAMEBUFFER, layer->multi_framebuffer);
        } else {
            layer->samples = 1;
            glBindFramebuffer(GL_FRAMEBUFFER, layer->framebuffer);
        }
        glDrawBuffers(2, both);
        return TRUE;
    }
    if (w < layer->w) {
        w = layer->w;
    }
    if (h < layer->h) {
        h = layer->h;
    }
    glBindTexture(GL_TEXTURE_2D, layer->color);
    glTexImage2D(
        GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glBindTexture(GL_TEXTURE_2D, layer->depth_value);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R32F, w, h, 0, GL_RED, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glBindRenderbuffer(GL_RENDERBUFFER, layer->depth);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, w, h);
    glBindFramebuffer(GL_FRAMEBUFFER, layer->framebuffer);
    glFramebufferTexture2D(
        GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, layer->color, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D,
                           layer->depth_value, 0);
    glFramebufferRenderbuffer(
        GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, layer->depth);
    glDrawBuffers(2, both);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        port_GlFighterSay("the fighters' layer cannot be drawn into", NULL);
        layer->w = 0;
        layer->h = 0;
        return FALSE;
    }
    layer->w = w;
    layer->h = h;
    if (samples > 1) {
        return port_GlFighterMultiLayer(layer, w, h, samples);
    }
    layer->samples = 1;
    return TRUE;
}

/* The layer drawn with several samples a pixel taken down to one, into
 * the layer's own colour and depth (g_take_down_fragment_text): the box
 * at `bx`, `by` (`bw` by `bh`) where the models are taken down, and the
 * rest of the `w` by `h` made nothing at the far plane without a sample
 * read (a clear of it to the far plane cost more). Leaves the layer's
 * framebuffer bound. */
static void port_GlFighterTakeDown(
    FighterLayer *layer, s32 w, s32 h, s32 bx, s32 by, s32 bw, s32 bh) {
    static const GLenum both[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};

    glBindFramebuffer(GL_FRAMEBUFFER, layer->framebuffer);
    glDrawBuffers(2, both);
    glViewport(0, 0, w, h);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glUseProgram(g_fighter.take_down_program);
    glActiveTexture(GL_TEXTURE0 + 2);
    glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, layer->multi_color);
    glActiveTexture(GL_TEXTURE0 + 3);
    glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, layer->multi_depth_value);
    glActiveTexture(GL_TEXTURE0);
    glUniform1i(g_fighter.t_at_color, 2);
    glUniform1i(g_fighter.t_at_depth, 3);
    glUniform1i(g_fighter.t_at_samples, layer->samples);
    glUniform1f(g_fighter.t_at_far, FAR_PLANE);
    glUniform4f(
        g_fighter.t_at_box, (GLfloat)bx, (GLfloat)by, (GLfloat)bw, (GLfloat)bh);
    glBindVertexArray(g_fighter.quad_array);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);
    glActiveTexture(GL_TEXTURE0 + 2);
    glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, 0);
    glActiveTexture(GL_TEXTURE0 + 3);
    glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, 0);
    glActiveTexture(GL_TEXTURE0);
}

static void port_GlFighterUpload3(
    GLint at, const double *m, double scale_row1) {
    GLfloat rows[9];
    s32 i;

    for (i = 0; i < 9; i++) {
        rows[i] = (GLfloat)(m[i] * (i / 3 == 1 ? scale_row1 : 1.0));
    }
    /* the numbers are a row after a row */
    glUniformMatrix3fv(at, 1, GL_TRUE, rows);
}

static void port_GlFighterUploadLights(const FighterPose *pose) {
    /* the time of day's light over the stage's own, each channel
     * (gl_time.h): 1 at the stage's own time */
    const float *time = port_GlTime()->floor;
    GLfloat light[9];
    GLfloat color[9];
    s32 i;

    for (i = 0; i < 9; i++) {
        light[i] = (GLfloat)pose->light[i] / 4096.0f;
        color[i] = (GLfloat)pose->color[i] / 4096.0f * time[i / 3];
    }
    glUniformMatrix3fv(g_fighter.at_light, 1, GL_TRUE, light);
    glUniformMatrix3fv(g_fighter.at_color, 1, GL_TRUE, color);
    glUniform3f(
        g_fighter.at_back, (GLfloat)pose->back[0] * time[0],
        (GLfloat)pose->back[1] * time[1], (GLfloat)pose->back[2] * time[2]);
    glUniform1i(g_fighter.at_smooth_light, port_GlLightIsSmooth() ? 1 : 0);
    glUniform1i(g_fighter.at_tone_on, port_GlPostToneIsOn());
    glUniform3f(g_fighter.at_eye_world, (GLfloat)pose->camera[0],
                (GLfloat)pose->camera[1], (GLfloat)pose->camera[2]);
    port_GlSunBind(&g_fighter.sun);
    port_GlLightsBind(&g_fighter.lights);
}

/* A primitive of a drawn thing read a colour table at (x, y): kept, as
 * long as the model drawn there is the same, until the place of its
 * tables is known. */
static void port_GlFighterSawClut(s32 place, s32 model_id, s32 x, s32 y) {
    ClutPlace *p = &g_fighter.place[place];
    s32 i;

    if (p->model != model_id) {
        memset(p, 0, sizeof(*p));
        p->model = model_id;
    }
    if (p->is_known || p->count >= SEEN_CLUTS) {
        return;
    }
    for (i = 0; i < p->count; i++) {
        if (p->x[i] == x && p->y[i] == y) {
            return;
        }
    }
    p->x[p->count] = x;
    p->y[p->count] = y;
    p->count++;
}

/* Whether every table seen, moved back by (dx, dy), is one of the file's. */
static s32 port_GlFighterShiftFits(
    const ClutPlace *p, const FighterModel *model, s32 dx, s32 dy) {
    s32 i;
    s32 k;

    for (i = 0; i < p->count; i++) {
        for (k = 0; k < model->clut_count; k++) {
            if (model->clut[k].x == p->x[i] - dx &&
                model->clut[k].y == p->y[i] - dy) {
                break;
            }
        }
        if (k == model->clut_count) {
            return FALSE;
        }
    }
    return TRUE;
}

/* Where the place's tables are, from what its primitives read: the one
 * shift that takes every table seen to one of the file's. Left unknown
 * while more than one would. */
static void port_GlFighterFindPlace(s32 place, const FighterModel *model) {
    ClutPlace *p = &g_fighter.place[place];
    s32 found = 0;
    s32 dx = 0;
    s32 dy = 0;
    s32 k;

    if (p->is_known || p->count == 0 || model == NULL ||
        model->clut_count == 0) {
        return;
    }
    /* Asked at every textured primitive of the thing, every picture: a
     * place whose shift is not one (two of the file's tables a shift
     * apart, both seen) was looked for again each time, the file's
     * tables by the file's tables by the sightings, which was most of
     * what a picture between frames cost the processor (2026-11-18). */
    if (p->tried_count == p->count && p->tried_model == (const void *)model) {
        return;
    }
    p->tried_count = p->count;
    p->tried_model = model;
    for (k = 0; k < model->clut_count; k++) {
        s32 x = p->x[0] - model->clut[k].x;
        s32 y = p->y[0] - model->clut[k].y;

        if (port_GlFighterShiftFits(p, model, x, y) &&
            (found == 0 || x != dx || y != dy)) {
            found++;
            dx = x;
            dy = y;
        }
    }
    if (found == 1) {
        p->is_known = TRUE;
        p->dx = dx;
        p->dy = dy;
    }
}

/* A hash of bytes (FNV-1a, 64 bits). */
#define HASH_START 0xCBF29CE484222325ULL
#define HASH_STEP 0x100000001B3ULL

static u64 port_GlFighterHash(u64 hash, const void *bytes, size_t size) {
    const u8 *at = bytes;
    size_t i;

    for (i = 0; i < size; i++) {
        hash = (hash ^ at[i]) * HASH_STEP;
    }
    return hash;
}

/* What the game has done to the model's colour tables, into the place's
 * texture: each entry's colour now less its colour in the file, a
 * channel of five bits made 0 to 1, and alpha -1 where the game has made
 * an entry nothing. FALSE where nothing has changed, or where the
 * tables have not been found. */
static s32 port_GlFighterPalette(const FighterModel *model, s32 place) {
    const ClutPlace *p = &g_fighter.place[place];
    float *out = g_fighter.palette;
    s32 changed = FALSE;
    s32 c;
    s32 k;

    if (model->clut_count == 0 || !p->is_known) {
        return FALSE;
    }
    for (c = 0; c < model->clut_count; c++) {
        const PortFighterClut *clut = &model->clut[c];
        s32 y = clut->y + p->dy;
        /* (a fighter of two on two's second bank names its tables further
         * down: port_gpu.h) */
        const u16 *row = y < PORT_VRAM_BANK_NAMED_Y
                             ? &g_port_gl_vram[(y & (PORT_VRAM_HEIGHT - 1)) *
                                               PORT_VRAM_WIDTH]
                             : NULL;

        for (k = 0; k < 256; k++) {
            float *at = out + (c * 256 + k) * 4;
            u16 now;
            u16 was;
            s32 i;

            if (k >= clut->entries) {
                at[0] = at[1] = at[2] = at[3] = 0.0f;
                continue;
            }
            if (row != NULL) {
                now = row[(clut->x + p->dx + k) & (PORT_VRAM_WIDTH - 1)];
            } else {
                const u16 *banked = port_VramBankAt(clut->x + p->dx + k, y);

                now = banked != NULL ? *banked : 0;
            }
            was = clut->color[k];
            for (i = 0; i < 3; i++) {
                at[i] = (float)((s32)((now >> (5 * i)) & 31) -
                                (s32)((was >> (5 * i)) & 31)) /
                        31.0f;
            }
            at[3] = now == 0 && was != 0 ? -1.0f : 0.0f;
            if ((now & 0x7FFF) != (was & 0x7FFF) || (now == 0) != (was == 0)) {
                changed = TRUE;
            }
        }
    }
    if (changed) {
        u64 sent = port_GlFighterHash(
            HASH_START, out,
            (size_t)model->clut_count * 256 * 4 * sizeof(*out));

        sent = port_GlFighterHash(
            sent, &model->clut_count, sizeof(model->clut_count));
        glActiveTexture(GL_TEXTURE0 + 5);
        glBindTexture(GL_TEXTURE_2D, g_fighter.palette_texture[place]);
        if (sent != g_fighter.palette_sent[place]) {
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, 256, model->clut_count,
                         0, GL_RGBA, GL_FLOAT, out);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            g_fighter.palette_sent[place] = sent;
            g_fighter.counts.palettes_sent++;
        }
        glActiveTexture(GL_TEXTURE0 + 4);
        glBindTexture(GL_TEXTURE_2D, model->index_texture);
        glActiveTexture(GL_TEXTURE0);
        g_fighter.counts.tinted++;
    }
    return changed;
}

/* One fighter, or one weapon, into the layer: `place` is whose colour
 * tables it reads (ClutPlace). */
static void port_GlFighterDrawOne(
    const FighterModel *model, const FighterPose *pose, s32 place) {
    GLfloat joints[PORT_FIGHTER_FILE_JOINTS * 16];
    GLfloat worlds[PORT_FIGHTER_FILE_JOINTS * 16];
    s32 j;
    s32 i;

    for (j = 0; j < PORT_FIGHTER_FILE_JOINTS; j++) {
        /* the bone's world matrix, its place from the camera's, times the
         * inverse bind matrix: a column after a column */
        double world[16];
        const float *ibm = model->inverse_bind[j];
        s32 r;
        s32 c;

        for (r = 0; r < 3; r++) {
            for (c = 0; c < 3; c++) {
                world[c * 4 + r] = pose->bone_rotation[j][r * 3 + c];
            }
            world[12 + r] = pose->bone_place[j][r] - pose->camera[r];
            world[r * 4 + 3] = 0.0;
        }
        world[15] = 1.0;
        for (c = 0; c < 16; c++) {
            worlds[j * 16 + c] = (GLfloat)world[c];
        }
        for (c = 0; c < 4; c++) {
            for (r = 0; r < 4; r++) {
                double sum = 0.0;
                s32 k;

                for (k = 0; k < 4; k++) {
                    sum += world[k * 4 + r] * (double)ibm[c * 4 + k];
                }
                joints[j * 16 + c * 4 + r] = (GLfloat)sum;
            }
        }
    }
    glUniformMatrix4fv(
        g_fighter.at_joint, PORT_FIGHTER_FILE_JOINTS, GL_FALSE, joints);
    glUniformMatrix4fv(
        g_fighter.at_world, PORT_FIGHTER_FILE_JOINTS, GL_FALSE, worlds);
    /* the joints blended (gl_joints.h) on the same matrices */
    if (model->band != 0 && port_GlJointsIsOn()) {
        float dual[PORT_GL_JOINT_DUALS][4];

        port_GlJointsDuals((const float(*)[16])model->inverse_bind,
                           (const float(*)[16])worlds, dual);
        glUniform4fv(g_fighter.at_dual, PORT_GL_JOINT_DUALS, dual[0]);
        glUniform1i(g_fighter.at_joints, 1);
    } else {
        glUniform1i(g_fighter.at_joints, 0);
    }
    glUniform1i(g_fighter.at_paletted, port_GlFighterPalette(model, place));
    port_GlFighterUpload3(g_fighter.at_view, pose->view, 0.5);
    glUniform1f(g_fighter.at_h, (GLfloat)pose->h);
    port_GlFighterUploadLights(pose);
    glBindVertexArray(model->array);
    for (i = 0; i < model->part_count; i++) {
        const PortFighterPart *part = &model->part[i];

        if (part->texture < 0) {
            continue;
        }
        /* a remade model's maps (rb_remade), where the piece has them */
        if (part->normal_map >= 0) {
            glActiveTexture(GL_TEXTURE0 + NORMAL_MAP_UNIT);
            glBindTexture(GL_TEXTURE_2D, model->texture[part->normal_map]);
        }
        if (part->orm_map >= 0) {
            glActiveTexture(GL_TEXTURE0 + ORM_MAP_UNIT);
            glBindTexture(GL_TEXTURE_2D, model->texture[part->orm_map]);
        }
        glUniform1i(g_fighter.at_normal_on, part->normal_map >= 0);
        glUniform1i(g_fighter.at_orm_on, part->orm_map >= 0);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, model->texture[part->texture]);
        if (!g_fighter.is_draw_checked) {
            s32 left = 16;

            while (glGetError() != GL_NO_ERROR && --left > 0) {
            }
        }
        glDrawElements(GL_TRIANGLES, part->count, GL_UNSIGNED_INT,
                       (const void *)(size_t)((u32)part->first * sizeof(u32)));
        if (!g_fighter.is_draw_checked) {
            GLenum error = glGetError();

            g_fighter.is_draw_checked = TRUE;
            if (error != GL_NO_ERROR) {
                char code[32];

                snprintf(code, sizeof(code), "0x%X", (unsigned)error);
                port_GlFighterSay(
                    "the card refused a body's draw: GL error ", code);
            }
        }
    }
    glBindVertexArray(0);
    /* what is drawn after (the cloths) has no maps of its own */
    glUniform1i(g_fighter.at_normal_on, 0);
    glUniform1i(g_fighter.at_orm_on, 0);
    g_fighter.counts.triangles += (u32)model->triangles;
}

/* ---- the cloths (gl_cloth.h) ---- */

/* The model's smooth cloth that a cloth the frame drew is, or NULL: the
 * same mesh of the model's file, of as many points. */
static const FighterCloth *port_GlFighterClothFor(
    const FighterModel *model, const PortFighterCloth *drawn) {
    s32 i;

    for (i = 0; i < model->cloth_count; i++) {
        const FighterCloth *cloth = &model->cloth[i];

        if (cloth->mesh == drawn->mesh &&
            port_GlClothPoints(cloth->surface) == drawn->count) {
            return cloth;
        }
    }
    return NULL;
}

/* Which of the view's cloths the node is, if it is drawn smooth: its
 * number in the view, or -1. */
static s32 port_GlFighterClothOfNode(
    const FighterModel *model, const PortFighterView *view, PortAddress node) {
    s32 k;

    if (model == NULL) {
        return -1;
    }
    for (k = 0; k < view->cloth_count; k++) {
        if (view->cloth[k].node == node) {
            return port_GlFighterClothFor(model, &view->cloth[k]) != NULL
                       ? k
                       : -1;
        }
    }
    return -1;
}

/* The view's body posed on the card (gl_fighter_card.h), in the world's
 * own units: what his cloths are kept out of, and where the shadows find
 * his lowest point. Posed once for each set of his bones: the ask for it
 * (port_GlFighterCardPoses), with its matrices in `world` and `turn`.
 * FALSE where the model has no buffer to pose. */
static s32 port_GlFighterPoseAsk(
    const FighterModel *model, const PortFighterView *view, s32 slot,
    float (*world)[16], float (*turn)[9], float (*dual)[4],
    PortGlCardPoseAsk *ask) {
    FighterPose pose;
    u64 key = HASH_START;
    s32 is_blended = model->band != 0 && port_GlJointsIsOn();
    s32 j;

    if (model->buffer == 0 || model->vertex_count <= 0) {
        return FALSE;
    }
    key = port_GlFighterHash(key, &view->model_id, sizeof(view->model_id));
    key = port_GlFighterHash(key, view->bone, sizeof(view->bone));
    if (g_fighter.copy != 0) {
        key = port_GlFighterHash(key, &g_fighter.copy, sizeof(g_fighter.copy));
    }
    /* the joints blended pose another body (gl_joints.h) */
    if (is_blended) {
        key = port_GlFighterHash(key, &is_blended, sizeof(is_blended));
    }
    port_GlFighterPoseOf(&pose, view, NULL, 0.0);
    /* each bone's world matrix, a column after a column; and each joint's
     * turn, the bone's rotation times the inverse bind matrix's, row
     * after row */
    for (j = 0; j < PORT_FIGHTER_FILE_JOINTS; j++) {
        const float *ibm = model->inverse_bind[j];
        s32 r;
        s32 c;
        s32 k;

        for (r = 0; r < 3; r++) {
            for (c = 0; c < 3; c++) {
                double sum = 0.0;

                world[j][c * 4 + r] = (float)pose.bone_rotation[j][r * 3 + c];
                for (k = 0; k < 3; k++) {
                    sum += pose.bone_rotation[j][r * 3 + k] *
                           (double)ibm[c * 4 + k];
                }
                turn[j][r * 3 + c] = (float)sum;
            }
            world[j][12 + r] = (float)pose.bone_place[j][r];
            world[j][r * 4 + 3] = 0.0f;
        }
        world[j][15] = 1.0f;
    }
    ask->slot = slot;
    ask->key = key;
    ask->vertex_buffer = model->buffer;
    ask->vertex_count = model->vertex_count;
    ask->world = (const float(*)[16])world;
    ask->turn = (const float(*)[9])turn;
    ask->band_buffer = 0;
    ask->dual = NULL;
    if (is_blended) {
        port_GlJointsDuals((const float(*)[16])model->inverse_bind,
                           (const float(*)[16])world, dual);
        ask->band_buffer = model->band;
        ask->dual = (const float(*)[4])dual;
    }
    ask->pose = -1;
    return TRUE;
}

/* ... posed now, alone: the pose's number, or -1. */
static s32 port_GlFighterPoseOnCard(
    const FighterModel *model, const PortFighterView *view, s32 slot) {
    static float world[PORT_FIGHTER_FILE_JOINTS][16];
    static float turn[PORT_FIGHTER_FILE_JOINTS][9];
    static float dual[PORT_GL_JOINT_DUALS][4];
    PortGlCardPoseAsk ask;

    if (!port_GlFighterPoseAsk(model, view, slot, world, turn, dual, &ask)) {
        return -1;
    }
    port_GlFighterCardPoses(&ask, 1);
    return ask.pose;
}

/* **A cloth is kept out of the body once a frame** (docs/PORT.md, "Where
 * the time goes"), on the card (gl_fighter_card.h): the same frame's
 * cloth is read by its picture, its shadow, each of the pictures between
 * it and the next and each frame run ahead (step.c) that comes to the
 * same pose. So a frame's cloth kept out, in the world's own units, is
 * kept on the card under what it was made from (the model, its bones and
 * the cloth's points), and a picture between two frames mixes the two
 * frames' buffers in the fighters' shader. Enough are kept for the
 * shadows' two frames, the frames run ahead and five cloths a fighter. */
#define HELD_KEPT 64

typedef struct {
    u64 key; /* 0: nothing kept here */
    s32 count;
    s32 room;
    GLuint buffer; /* PortGlClothVertex each, on the card */
} HeldCloth;

static HeldCloth g_held[PORT_FIGHTER_SLOTS][HELD_KEPT];
static s32 g_held_next[PORT_FIGHTER_SLOTS];

/* What a frame's cloth kept out is made from: the model, the body's bones
 * and the cloth's own points. */
static u64 port_GlFighterHeldKey(
    const PortFighterView *view, const PortFighterCloth *drawn) {
    u64 hash = HASH_START;

    hash = port_GlFighterHash(hash, &view->model_id, sizeof(view->model_id));
    hash = port_GlFighterHash(hash, view->bone, sizeof(view->bone));
    hash = port_GlFighterHash(hash, &drawn->mesh, sizeof(drawn->mesh));
    hash = port_GlFighterHash(hash, &drawn->count, sizeof(drawn->count));
    hash = port_GlFighterHash(
        hash, drawn->point, (size_t)drawn->count * sizeof(drawn->point[0]));
    if (g_fighter.copy != 0) {
        hash =
            port_GlFighterHash(hash, &g_fighter.copy, sizeof(g_fighter.copy));
    }
    /* ... and whether the body it was kept out of had its joints blended
     * (gl_joints.h) */
    if (port_GlJointsIsOn()) {
        s32 is_on = TRUE;

        hash = port_GlFighterHash(hash, &is_on, sizeof(is_on));
    }
    return hash != 0 ? hash : 1;
}

/* The slot's cloth kept out under `key`, of `count` vertices, or NULL. */
static HeldCloth *port_GlFighterHeldFind(s32 slot, u64 key, s32 count) {
    s32 i;

    for (i = 0; i < HELD_KEPT; i++) {
        HeldCloth *held = &g_held[slot][i];

        if (held->key == key && held->count == count) {
            return held;
        }
    }
    return NULL;
}

/* What one view asks of the card: its smooth cloths not kept yet, each
 * given its place among the kept, and its body posed. */
typedef struct {
    PortGlCardHold hold[PORT_FIGHTER_CLOTHS];
    HeldCloth *made[PORT_FIGHTER_CLOTHS];
    u64 key[PORT_FIGHTER_CLOTHS];
    s32 places[PORT_FIGHTER_CLOTHS];
    float points[PORT_FIGHTER_CLOTHS][PORT_FIGHTER_CLOTH_POINTS * 3];
    float world[PORT_FIGHTER_FILE_JOINTS][16];
    float turn[PORT_FIGHTER_FILE_JOINTS][9];
    float dual[PORT_GL_JOINT_DUALS][4];
    s32 count;
} HoldAsk;

/* The view's smooth cloths that are not kept yet, into `ask`: each one's
 * buffer taken from the slot's ring (its key 0 until it is made). The
 * cloths asked for, 0 where every one is kept. */
static s32 port_GlFighterHoldAsk(
    const FighterModel *model, const PortFighterView *view, s32 slot,
    HoldAsk *ask) {
    s32 i;
    s32 k;

    ask->count = 0;
    for (k = 0; k < view->cloth_count && ask->count < PORT_FIGHTER_CLOTHS;
         k++) {
        const PortFighterCloth *drawn = &view->cloth[k];
        const FighterCloth *cloth = port_GlFighterClothFor(model, drawn);
        PortGlClothSums sums;
        HeldCloth *held;
        u64 key;
        s32 vertices;
        s32 n = ask->count;
        s32 c;

        if (cloth == NULL || cloth->card == NULL) {
            continue;
        }
        key = port_GlFighterHeldKey(view, drawn);
        vertices = port_GlClothVertices(cloth->surface);
        if (port_GlFighterHeldFind(slot, key, vertices) != NULL) {
            continue;
        }
        held = &g_held[slot][g_held_next[slot]];
        g_held_next[slot] = (g_held_next[slot] + 1) % HELD_KEPT;
        held->key = 0;
        if (held->room < vertices) {
            if (held->buffer != 0) {
                glDeleteBuffers(1, &held->buffer);
            }
            held->room = 0;
            held->buffer = port_GlFighterCardBuffer(
                (s32)((size_t)vertices * sizeof(PortGlClothVertex)));
            if (held->buffer == 0) {
                continue;
            }
            held->room = vertices;
        }
        held->count = vertices;
        /* a point is in 128ths of the world's unit (ClothPoint) */
        for (i = 0; i < drawn->count; i++) {
            for (c = 0; c < 3; c++) {
                ask->points[n][i * 3 + c] =
                    (float)((double)drawn->point[i][c] / 128.0);
            }
        }
        port_GlClothSums(cloth->surface, &sums);
        ask->hold[n].cloth = cloth->card;
        ask->hold[n].points = ask->points[n];
        ask->hold[n].out = held->buffer;
        ask->made[n] = held;
        ask->key[n] = key;
        ask->places[n] = sums.place_count;
        ask->count++;
    }
    return ask->count;
}

/* The views' smooth cloths kept out of their posed bodies, those not
 * kept yet made on the card together (gl_fighter_card.h): the bodies
 * posed side by side, then the cloths. `copy` of each view (the stress's
 * copies, 0 the fighter himself). */
static void port_GlFighterHoldViews(
    const FighterModel * const *models, const PortFighterView * const *views,
    const s32 *slots, const s32 *copies, s32 count) {
    static HoldAsk asks[PORT_GL_CARD_ASKS];
    PortGlCardPoseAsk poses[PORT_GL_CARD_ASKS];
    PortGlCardHoldSet sets[PORT_GL_CARD_ASKS];
    s32 n = 0;
    s32 was = g_fighter.copy;
    s32 part;
    s32 i;
    s32 k;

    for (k = 0; k < count && n < PORT_GL_CARD_ASKS; k++) {
        g_fighter.copy = copies[k];
        if (port_GlFighterHoldAsk(models[k], views[k], slots[k], &asks[n]) >
                0 &&
            port_GlFighterPoseAsk(models[k], views[k], slots[k], asks[n].world,
                                  asks[n].turn, asks[n].dual, &poses[n])) {
            n++;
        }
    }
    g_fighter.copy = was;
    if (n == 0) {
        return;
    }
    /* what follows is the card's work, asked for: the driver's time in it
     * is `card`, as any batch's; on Mesa's software renderer (the budget,
     * the provers) it is the shaders run on the processor, some 10 ms of
     * a fight frame, where an RTX 3090's driver takes under a tenth of a
     * millisecond and the card 0.4 (docs/PORT.md, "The budget") */
    part = port_ProfileSwitch(PORT_PROFILE_CARD);
    port_GlFighterCardPoses(poses, n);
    for (k = 0; k < n; k++) {
        sets[k].holds = asks[k].hold;
        sets[k].count = poses[k].pose >= 0 ? asks[k].count : 0;
        sets[k].pose = poses[k].pose;
    }
    port_GlFighterCardHolds(sets, n, CLOTH_GAP, g_fighter.is_cloth_held,
                            g_fighter.is_counting_cloth);
    port_ProfileSwitch(part);
    for (k = 0; k < n; k++) {
        for (i = 0; i < sets[k].count; i++) {
            asks[k].made[i]->key = asks[k].key[i];
            g_fighter.counts.cloth_holds++;
            g_fighter.counts.cloth_places += (u32)asks[k].places[i];
        }
    }
}

/* Every smooth cloth of the view kept out of its posed body: those not
 * kept yet made on the card together. */
static void port_GlFighterHoldView(
    const FighterModel *model, const PortFighterView *view, s32 slot) {
    s32 copy = g_fighter.copy;

    port_GlFighterHoldViews(&model, &view, &slot, &copy, 1);
}

/* Before a picture's fighters are drawn, the cloths of all of them (the
 * frame's and, for a picture between two frames, the frame after it's;
 * and the stress's copies') kept out at once: one fighter's after
 * another's, each waited for in turn, took as long again for each. */
static void port_GlFighterHoldAll(
    const PortFighterView *views, const PortFighterView *after) {
    const FighterModel *models[PORT_GL_CARD_ASKS];
    const PortFighterView *asked[PORT_GL_CARD_ASKS];
    s32 slots[PORT_GL_CARD_ASKS];
    s32 copies[PORT_GL_CARD_ASKS];
    s32 count = 0;
    s32 copy;
    s32 slot;
    s32 f;

    for (copy = 0; copy < port_GlBenchFighterCopies(); copy++) {
        for (slot = 0; slot < PORT_FIGHTER_SLOTS; slot++) {
            for (f = 0; f < 2 && count < PORT_GL_CARD_ASKS; f++) {
                const PortFighterView *view =
                    f == 0 ? &views[slot]
                           : (after != NULL ? &after[slot] : NULL);
                const FighterModel *model;

                if (view == NULL || view->model_id < 0 ||
                    view->cloth_count <= 0 ||
                    (f == 1 && view->model_id != views[slot].model_id)) {
                    continue;
                }
                model = port_GlFighterModel(view->model_id);
                if (model == NULL || model->cloth_count <= 0) {
                    continue;
                }
                models[count] = model;
                asked[count] = view;
                slots[count] = slot;
                copies[count] = copy;
                count++;
            }
        }
    }
    port_GlFighterHoldViews(models, asked, slots, copies, count);
}

/* The view's cloth `drawn` kept out of the posed body, in the world's
 * units: made on the card the first time it is asked for, with the
 * view's other cloths, and then read. Its buffer, or 0. */
static GLuint port_GlFighterHeldCloth(
    const FighterModel *model, const FighterCloth *cloth,
    const PortFighterView *view, const PortFighterCloth *drawn, s32 slot) {
    u64 key = port_GlFighterHeldKey(view, drawn);
    s32 count = port_GlClothVertices(cloth->surface);
    HeldCloth *held = port_GlFighterHeldFind(slot, key, count);

    if (cloth->card == NULL) {
        return 0;
    }
    if (held != NULL) {
        g_fighter.counts.cloth_reused++;
        return held->buffer;
    }
    port_GlFighterHoldView(model, view, slot);
    held = port_GlFighterHeldFind(slot, key, count);
    return held != NULL ? held->buffer : 0;
}

/* A slot's room on the card made for its model while the game loads,
 * and the card's programs run once (port_GlFighterCardWarm): the held
 * cloths' buffers at the size of the model's largest cloth. */
static void port_GlFighterWarm(const FighterModel *model, s32 slot) {
    static const float points[PORT_FIGHTER_CLOTH_POINTS * 3];
    PortGlCardHold holds[PORT_FIGHTER_FILE_CLOTHS];
    s32 largest = 0;
    s32 count = 0;
    s32 i;

    port_GlFighterCardKeep(port_GlBenchFighterCopies());
    for (i = 0; i < model->cloth_count; i++) {
        s32 vertices = port_GlClothVertices(model->cloth[i].surface);

        largest = vertices > largest ? vertices : largest;
    }
    for (i = 0; i < HELD_KEPT && largest > 0; i++) {
        HeldCloth *held = &g_held[slot][i];

        if (held->room >= largest) {
            continue;
        }
        if (held->buffer != 0) {
            glDeleteBuffers(1, &held->buffer);
        }
        held->key = 0;
        held->room = 0;
        held->buffer = port_GlFighterCardBuffer(
            (s32)((size_t)largest * sizeof(PortGlClothVertex)));
        if (held->buffer != 0) {
            held->room = largest;
        }
    }
    for (i = 0; i < model->cloth_count; i++) {
        if (model->cloth[i].card == NULL || g_held[slot][i].buffer == 0) {
            continue;
        }
        holds[count].cloth = model->cloth[i].card;
        holds[count].points = points;
        holds[count].out = g_held[slot][i].buffer;
        count++;
    }
    port_GlFighterCardWarm(
        slot, model->buffer, model->vertex_count, holds, count);
    /* the layer at the picture's size, and the program drawn with once,
     * the body and a cloth, three corners each: the layer is cleared
     * before every drawing of it */
    {
        PortGlPicture picture;

        port_GlGetPicture(&picture);
        if (picture.target_w > 0 && picture.target_h > 0 &&
            port_GlFighterLayer(
                &g_fighter.layer[LAYER_FIGHTERS], picture.target_w,
                picture.target_h, picture.samples)) {
            glViewport(0, 0, 1, 1);
            glUseProgram(g_fighter.program);
            glUniform1i(g_fighter.at_cloth, 0);
            glBindVertexArray(model->array);
            glDrawElements(GL_TRIANGLES, 3, GL_UNSIGNED_INT, NULL);
            if (count > 0) {
                glUniform1i(g_fighter.at_cloth, 1);
                glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, holds[0].out);
                glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, holds[0].out);
                glBindVertexArray(model->cloth[0].array);
                glDrawElements(GL_TRIANGLES, 3, GL_UNSIGNED_INT, NULL);
                glUniform1i(g_fighter.at_cloth, 0);
            }
            glBindVertexArray(0);
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            port_GlForgetState();
        }
    }
}

void port_GlFighterPreload(void) {
    static s32 warmed[PORT_FIGHTER_SLOTS];
    s32 i;

    if (!g_fighter.is_on || !g_fighter.is_started) {
        return;
    }
    for (i = 0; i < PORT_FIGHTER_SLOTS; i++) {
        s32 model_id = port_FighterLoadedModel(i);

        if (model_id >= 0) {
            const FighterModel *model = port_GlFighterModel(model_id);

            if (model != NULL && warmed[i] != model_id + 1) {
                port_GlFighterWarm(model, i);
                port_GlShadowWarm();
                warmed[i] = model_id + 1;
            }
            /* and its first-person view's figure, a small file */
            port_GlFighterTinyModel(port_FighterLoadedTiny(i));
        }
    }
    for (i = 0; i < WEAPON_FILES; i++) {
        s32 weapon = port_FighterLoadedWeapon(i);

        if (weapon < 0) {
            break;
        }
        port_GlFighterWeaponModel(weapon);
    }
}

/* The view's cloth `k` as a picture draws it: kept out of the body as its
 * frame posed it (`one`), and `t` of the way to the same cloth kept out
 * in the frame after it (`after`, `two`; `two` is `one` where that has
 * none, `t` then 0). FALSE where there is none. */
static s32 port_GlFighterClothPicture(
    const FighterModel *model, const FighterCloth *cloth,
    const PortFighterView *view, s32 k, const PortFighterView *after, double *t,
    s32 slot, GLuint *one, GLuint *two) {
    const PortFighterCloth *drawn = &view->cloth[k];
    s32 i;

    *one = port_GlFighterHeldCloth(model, cloth, view, drawn, slot);
    *two = 0;
    if (*one == 0) {
        return FALSE;
    }
    for (i = 0; after != NULL && *t > 0.0 && i < after->cloth_count; i++) {
        if (after->cloth[i].mesh == drawn->mesh &&
            after->cloth[i].count == drawn->count) {
            *two = port_GlFighterHeldCloth(
                model, cloth, after, &after->cloth[i], slot);
            break;
        }
    }
    if (*two == 0) {
        *two = *one;
        *t = 0.0;
    }
    return TRUE;
}

/* The slot's cloths that are drawn smooth, into the layer after his body,
 * with the body's view, lights and colour tables; from both sides. */
static void port_GlFighterDrawCloths(
    const FighterModel *model, const PortFighterView *view,
    const PortFighterView *after, double t, const FighterPose *pose, s32 slot) {
    s32 drawn = 0;
    s32 was;
    s32 k;

    if (after != NULL && after->model_id != view->model_id) {
        after = NULL;
    }
    for (k = 0; k < view->cloth_count; k++) {
        const FighterCloth *cloth =
            port_GlFighterClothFor(model, &view->cloth[k]);
        double cloth_t = t;
        GLuint one;
        GLuint two;
        s32 is_made;

        if (cloth == NULL) {
            continue;
        }
        was = port_ProfileSwitch(PORT_PROFILE_CLOTH);
        is_made = port_GlFighterClothPicture(
            model, cloth, view, k, after, &cloth_t, slot, &one, &two);
        port_ProfileSwitch(was);
        if (!is_made) {
            continue;
        }
        /* the card may have made it just now, with programs of its own */
        glUseProgram(g_fighter.program);
        if (drawn++ == 0) {
            glUniform1i(g_fighter.at_cloth, 1);
            glUniform1f(g_fighter.at_cloth_near,
                        (GLfloat)(CLOTH_NEAR << (view->scale_shift & 3)));
            glUniform3f(g_fighter.at_cloth_camera, (GLfloat)pose->camera[0],
                        (GLfloat)pose->camera[1], (GLfloat)pose->camera[2]);
            glDisable(GL_CULL_FACE);
            /* kept out of the body by CLOTH_GAP, and taken a little
             * nearer in the depth buffer as well, so that where it lies
             * close over the body the two never flicker in turn */
            glEnable(GL_POLYGON_OFFSET_FILL);
            glPolygonOffset(-1.0f, CLOTH_OFFSET_UNITS);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, model->cloth_texture);
        }
        glUniform1f(g_fighter.at_cloth_t, (GLfloat)cloth_t);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, one);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, two);
        glBindVertexArray(cloth->array);
        glDrawElements(GL_TRIANGLES, port_GlClothTriangles(cloth->surface) * 3,
                       GL_UNSIGNED_INT, NULL);
        g_fighter.counts.triangles +=
            (u32)port_GlClothTriangles(cloth->surface);
        g_fighter.counts.cloths++;
    }
    if (drawn > 0) {
        glBindVertexArray(0);
        glUniform1i(g_fighter.at_cloth, 0);
        glDisable(GL_POLYGON_OFFSET_FILL);
        if (g_fighter.cull != 0) {
            glEnable(GL_CULL_FACE);
        }
    }
}

/* A weapon's place in the frame after the one on show: the weapon of the
 * same model drawn there in the same turn, or another of the same model. */
static const PortFighterWeapon *port_GlFighterWeaponAfter(
    const PortFighterWeapon *weapon, s32 index, const PortFighterWeapon *after,
    s32 count) {
    s32 i;

    if (after == NULL) {
        return NULL;
    }
    if (index < count && after[index].weapon == weapon->weapon) {
        return &after[index];
    }
    for (i = 0; i < count; i++) {
        if (after[i].weapon == weapon->weapon) {
            return &after[i];
        }
    }
    return NULL;
}

/* A weapon's pose: every bone on the weapon's world matrix (its file's
 * vertices are on bone 0, rb_weapon), between two frames as the bones of
 * a fighter are; the view is the frame's, `frame`. */
static void port_GlFighterWeaponPose(
    FighterPose *pose, const FighterPose *frame, const PortFighterWeapon *a,
    const PortFighterWeapon *b, double t) {
    double rotation[9];
    s32 i;
    s32 k;

    *pose = *frame;
    if (b == NULL) {
        b = a;
        t = 0.0;
    }
    port_GlFighterMixRotation(rotation, a->world.m, b->world.m, t);
    for (i = 0; i < PORT_FIGHTER_BONES; i++) {
        memcpy(pose->bone_rotation[i], rotation, sizeof(rotation));
        for (k = 0; k < 3; k++) {
            pose->bone_place[i][k] =
                (1.0 - t) * a->world.t[k] + t * b->world.t[k];
        }
    }
    pose->light = t < 0.5 ? a->light : b->light;
    pose->color = t < 0.5 ? a->color : b->color;
    pose->back = t < 0.5 ? a->back : b->back;
}

/* ---- where on the screen the models fall ---- */

/* How far the layer's box is kept beyond what it bounds, in the world's
 * units about a cloth's points (the surface through them may swell past
 * them, and is kept out of the body by CLOTH_GAP) and in pixels about
 * the whole. */
#define BOUND_CLOTH 96.0
#define BOUND_PIXELS 2

typedef struct {
    double lo[2];
    double hi[2];
    s32 is_whole; /* something could not be bounded: the whole area */
} ScreenBox;

/* The most a matrix of numbers (a row after a row) lengthens a vector:
 * no more than the root of its largest row's sum times its largest
 * column's. */
static double port_GlFighterStretch(const double *m) {
    double rows = 0.0;
    double columns = 0.0;
    s32 i;

    for (i = 0; i < 3; i++) {
        double row = 0.0;
        double column = 0.0;
        s32 k;

        for (k = 0; k < 3; k++) {
            row += m[i * 3 + k] < 0.0 ? -m[i * 3 + k] : m[i * 3 + k];
            column += m[k * 3 + i] < 0.0 ? -m[k * 3 + i] : m[k * 3 + i];
        }

        rows = row > rows ? row : rows;
        columns = column > columns ? column : columns;
    }
    return port_GlFighterRoot(rows * columns);
}

/* The box of the world from lo to hi as `pose` projects it at `screen`
 * (the shader's own projection, g_fighter_vertex_text), into `box`, in
 * the picture's pixels; whole where a corner is not well in front. */
static void port_GlFighterBoundBox(
    ScreenBox *box, const FighterPose *pose, const double screen[2],
    const PortGlPicture *picture, const double lo[3], const double hi[3]) {
    s32 corner;

    for (corner = 0; corner < 8 && !box->is_whole; corner++) {
        double w[3];
        double v[3];
        s32 r;

        w[0] = (corner & 1 ? hi[0] : lo[0]) - pose->camera[0];
        w[1] = (corner & 2 ? hi[1] : lo[1]) - pose->camera[1];
        w[2] = (corner & 4 ? hi[2] : lo[2]) - pose->camera[2];
        for (r = 0; r < 3; r++) {
            v[r] = (pose->view[r * 3] * w[0] + pose->view[r * 3 + 1] * w[1] +
                    pose->view[r * 3 + 2] * w[2]) *
                   (r == 1 ? 0.5 : 1.0);
        }
        if (v[2] < 2.0 * NEAR_PLANE) {
            box->is_whole = TRUE;
            break;
        }
        for (r = 0; r < 2; r++) {
            double at = (pose->h * v[r] / v[2] + screen[r]) *
                            (r == 0 ? picture->draw_x : picture->draw_y) +
                        0.5;

            box->lo[r] = at < box->lo[r] ? at : box->lo[r];
            box->hi[r] = at > box->hi[r] ? at : box->hi[r];
        }
    }
}

/* Each bone's ball as `pose` poses the model: the vertices whose largest
 * share is of the bone (port_GlFighterCastBox) lie within `reach[bone]`
 * of its place, their terms' vectors stretched as far as any bone
 * stretches one and their shares of the other bones' places as far as
 * those are from it; 0 where the bone has none. FALSE where the model's
 * shares do not add up to one and nothing is bounded. */
static s32 port_GlFighterBoneReach(
    const FighterModel *model, const FighterPose *pose, float *reach) {
    double stretch = 0.0;
    s32 i;
    s32 j;
    s32 k;

    if (!model->is_cast_boxed) {
        return FALSE;
    }
    for (i = 0; i < PORT_FIGHTER_BONES; i++) {
        double n = port_GlFighterStretch(pose->bone_rotation[i]);

        stretch = n > stretch ? n : stretch;
    }
    for (i = 0; i < PORT_FIGHTER_BONES; i++) {
        double r = model->bone_reach[i] * stretch;

        reach[i] = 0.0f;
        if (model->bone_reach[i] <= 0.0f) {
            continue;
        }
        for (j = 0; j < PORT_FIGHTER_BONES; j++) {
            double d = 0.0;

            if (model->bone_share[i][j] <= 0.0f) {
                continue;
            }
            for (k = 0; k < 3; k++) {
                double e = pose->bone_place[j][k] - pose->bone_place[i][k];

                d += e * e;
            }
            r += model->bone_share[i][j] * port_GlFighterRoot(d);
        }
        /* a little over, for the card's rounding */
        reach[i] = (float)r + 1.0f;
    }
    return TRUE;
}

/* A model posed by `pose` into `box`, a ball a bone. */
static void port_GlFighterBoundModel(
    ScreenBox *box, const FighterModel *model, const FighterPose *pose,
    const double screen[2], const PortGlPicture *picture) {
    float reach[PORT_FIGHTER_BONES];
    s32 i;
    s32 k;

    if (!port_GlFighterBoneReach(model, pose, reach)) {
        box->is_whole = TRUE;
        return;
    }
    for (i = 0; i < PORT_FIGHTER_BONES && !box->is_whole; i++) {
        double lo[3];
        double hi[3];

        if (reach[i] <= 0.0f) {
            continue;
        }
        for (k = 0; k < 3; k++) {
            lo[k] = pose->bone_place[i][k] - reach[i];
            hi[k] = pose->bone_place[i][k] + reach[i];
        }
        port_GlFighterBoundBox(box, pose, screen, picture, lo, hi);
    }
}

/* A view's smooth cloths into `box`: their points' box, grown by
 * BOUND_CLOTH (a place kept out of the body lands by the body, which is
 * bounded already). */
static void port_GlFighterBoundCloths(
    ScreenBox *box, const FighterModel *model, const PortFighterView *view,
    const FighterPose *pose, const double screen[2],
    const PortGlPicture *picture) {
    double lo[3] = {0.0, 0.0, 0.0};
    double hi[3] = {0.0, 0.0, 0.0};
    s32 has = FALSE;
    s32 i;
    s32 k;
    s32 c;

    for (k = 0; k < view->cloth_count; k++) {
        const PortFighterCloth *drawn = &view->cloth[k];

        if (port_GlFighterClothFor(model, drawn) == NULL) {
            continue;
        }
        for (i = 0; i < drawn->count; i++) {
            for (c = 0; c < 3; c++) {
                double v = (double)drawn->point[i][c] / 128.0;

                lo[c] = !has || v < lo[c] ? v : lo[c];
                hi[c] = !has || v > hi[c] ? v : hi[c];
            }
            has = TRUE;
        }
    }
    if (!has) {
        return;
    }
    for (c = 0; c < 3; c++) {
        lo[c] -= BOUND_CLOTH;
        hi[c] += BOUND_CLOTH;
    }
    port_GlFighterBoundBox(box, pose, screen, picture, lo, hi);
}

/* Where the picture's fighters, their cloths, their copies (the stress)
 * and the weapons fall, as a box of whole pixels of the picture; FALSE
 * where any of them could not be bounded (the whole drawing area, then).
 * A picture of two fighters face to face in the wide shot covers a
 * fifth of the screen or so: the layer is cleared, taken down and laid
 * over the picture there and nowhere else, which was most of the
 * fighters' time on the card at 2560 by 1440. */
static s32 port_GlFighterBound(
    const PortRemasterPrim *paint, const PortFighterView *views,
    const PortFighterView *after, double t, const PortFighterWeapon *weapons,
    s32 weapon_count, const PortFighterWeapon *after_weapons,
    s32 after_weapon_count, const PortGlPicture *picture, s32 rect[4]) {
    ScreenBox box;
    FighterPose pose;
    FighterPose frame;
    s32 has_frame = FALSE;
    s32 copies = port_GlBenchFighterCopies();
    s32 slot;
    s32 i;

    box.lo[0] = box.lo[1] = 1e30;
    box.hi[0] = box.hi[1] = -1e30;
    box.is_whole = FALSE;
    for (slot = 0; slot < PORT_FIGHTER_SLOTS && !box.is_whole; slot++) {
        const PortFighterView *view = &views[slot];
        const PortFighterView *next = after != NULL ? &after[slot] : NULL;
        const FighterModel *model;
        s32 copy;

        if (view->model_id < 0) {
            continue;
        }
        port_GlFighterPoseOf(&pose, view, next, t);
        if (!has_frame) {
            frame = pose;
            has_frame = TRUE;
        }
        model = port_GlFighterModel(view->model_id);
        if (model == NULL) {
            continue;
        }
        for (copy = 0; copy < copies; copy++) {
            double screen[2];

            screen[0] = pose.ofx + paint->offset_x + picture->margin +
                        (copy & 1 ? 1 : -1) * ((copy + 1) / 2) * 96;
            screen[1] = pose.ofy + paint->offset_y;
            port_GlFighterBoundModel(&box, model, &pose, screen, picture);
            port_GlFighterBoundCloths(
                &box, model, view, &pose, screen, picture);
            if (next != NULL && t > 0.0 && next->model_id == view->model_id) {
                port_GlFighterBoundCloths(
                    &box, model, next, &pose, screen, picture);
            }
        }
    }
    for (i = 0; i < weapon_count && has_frame && !box.is_whole; i++) {
        const FighterModel *model = port_GlFighterWeaponOf(&weapons[i]);
        double screen[2];

        if (model == NULL) {
            continue;
        }
        port_GlFighterWeaponPose(
            &pose, &frame, &weapons[i],
            port_GlFighterWeaponAfter(
                &weapons[i], i, after_weapons, after_weapon_count),
            t);
        screen[0] = pose.ofx + paint->offset_x + picture->margin;
        screen[1] = pose.ofy + paint->offset_y;
        port_GlFighterBoundModel(&box, model, &pose, screen, picture);
    }
    if (box.is_whole) {
        return FALSE;
    }
    if (box.lo[0] > box.hi[0]) {
        /* nothing to draw */
        rect[0] = rect[1] = 0;
        rect[2] = rect[3] = 1;
        return TRUE;
    }
    /* whole pixels, a pixel more each way than the truncation */
    rect[0] = (s32)box.lo[0] - 1 - BOUND_PIXELS;
    rect[1] = (s32)box.lo[1] - 1 - BOUND_PIXELS;
    rect[2] = (s32)box.hi[0] + 1 + BOUND_PIXELS - rect[0];
    rect[3] = (s32)box.hi[1] + 1 + BOUND_PIXELS - rect[1];
    return TRUE;
}

/* Every fighter and weapon of the frame that has a model of its own into
 * the layer, and the layer over the picture, in place of the primitive
 * `paint`. */
/* --bench-stress: the fighter drawn again beside himself, for more
 * fighters' worth of the card's work (gl_bench.h), his cloth kept out
 * of the body again as another fighter's would be. */
static void port_GlFighterDrawCopies(
    const FighterModel *model, const PortFighterView *view,
    const PortFighterView *after, double t, const FighterPose *pose, s32 slot,
    const PortRemasterPrim *paint, const PortGlPicture *picture) {
    s32 copy;

    for (copy = 1; copy < port_GlBenchFighterCopies(); copy++) {
        s32 shift = (copy & 1 ? 1 : -1) * ((copy + 1) / 2) * 96;

        glUseProgram(g_fighter.program);
        glUniform2f(
            g_fighter.at_screen,
            (GLfloat)(pose->ofx + paint->offset_x + picture->margin + shift),
            (GLfloat)(pose->ofy + paint->offset_y));
        port_GlFighterDrawOne(model, pose, slot);
        g_fighter.copy = copy;
        port_GlFighterDrawCloths(model, view, after, t, pose, slot);
        g_fighter.copy = 0;
    }
}

static void port_GlFighterDrawAll(
    const PortRemasterPrim *paint, s32 which, const PortFighterView *views,
    const PortFighterView *after, double t, const PortFighterWeapon *weapons,
    s32 weapon_count, const PortFighterWeapon *after_weapons,
    s32 after_weapon_count) {
    FighterLayer *layer = &g_fighter.layer[which];
    s32 is_tiny = which == LAYER_TINY;
    static const GLfloat clear_color[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    static const GLfloat clear_depth[4] = {FAR_PLANE, 0.0f, 0.0f, 0.0f};
    PortGlPicture picture;
    PortGlOptions options;
    FighterPose pose;
    FighterPose frame;
    s32 has_frame = FALSE;
    s32 i;
    s32 x;
    s32 y;
    s32 w;
    s32 h;
    s32 slot;
    s32 drawn = 0;
    s32 bound[4];

    /* the sun's maps, which the models read, drawn first if the ground
     * has not drawn them yet this picture (gl_sun.h) */
    if (!is_tiny) {
        port_GlStageSunPrepare();
    }
    port_GlGetPicture(&picture);
    port_GlGetOptions(&options);
    /* the layer covers the drawing area, or the whole width of a wider
     * picture, as the scene is drawn across it (gl_draw.c) */
    y = paint->clip_top * picture.draw_y;
    h = (paint->clip_bottom - paint->clip_top + 1) * picture.draw_y;
    if (picture.margin > 0 && picture.display_w > 0) {
        x = picture.display_x * picture.draw_x;
        w = (picture.display_w + 2 * picture.margin) * picture.draw_x;
    } else {
        x = (paint->clip_left + picture.margin) * picture.draw_x;
        w = (paint->clip_right - paint->clip_left + 1) * picture.draw_x;
    }
    /* ... and where in it the fighters are (port_GlFighterBound): the
     * layer is taken down and laid over the picture there alone. The
     * layer itself stays the area's, so that the models are drawn by the
     * same numbers whatever the bound is (a layer as small as the bound,
     * a few hundredths of a pixel elsewhere, moved an edge) */
    bound[0] = x;
    bound[1] = y;
    bound[2] = w;
    bound[3] = h;
    if (!is_tiny && port_GlFighterBound(
                        paint, views, after, t, weapons, weapon_count,
                        after_weapons, after_weapon_count, &picture, bound)) {
        s32 right = x + w < bound[0] + bound[2] ? x + w : bound[0] + bound[2];
        s32 top = y + h < bound[1] + bound[3] ? y + h : bound[1] + bound[3];

        bound[0] = x > bound[0] ? x : bound[0];
        bound[1] = y > bound[1] ? y : bound[1];
        bound[2] = right - bound[0] > 1 ? right - bound[0] : 1;
        bound[3] = top - bound[1] > 1 ? top - bound[1] : 1;
    }
    if (w <= 0 || h <= 0 ||
        !port_GlFighterLayer(layer, w, h, picture.samples)) {
        return;
    }
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_BLEND);
    glViewport(0, 0, w, h);
    PORT_GPU_BEGIN(PORT_GPU_FLAYER);
    glClearBufferfv(GL_COLOR, 0, clear_color);
    /* Where there are several samples a pixel the depth of a sample is
     * read only where the sample is covered (g_take_down_fragment_text),
     * and the layer taken down is written whole: so only a layer of one
     * sample a pixel needs its depth cleared. Cleared to the far plane,
     * which a card cannot clear by its marks alone, it was the most of
     * the layer's time on an RTX 3090 (0.2 ms at 2,560 by 1,440). */
    if (layer->samples <= 1) {
        glClearBufferfv(GL_COLOR, 1, clear_depth);
    }
    glClearDepth(1.0);
    glDepthMask(GL_TRUE);
    glClear(GL_DEPTH_BUFFER_BIT);
    PORT_GPU_END();
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    if (g_fighter.cull != 0) {
        glEnable(GL_CULL_FACE);
        glCullFace(GL_BACK);
        glFrontFace(g_fighter.cull == 1 ? GL_CW : GL_CCW);
    }
    /* the card's own programs, before this one is set up */
    if (!is_tiny && g_fighter.is_cloth_smooth) {
        port_GlFighterHoldAll(views, after);
    }
    glUseProgram(g_fighter.program);
    glUniform1i(g_fighter.at_texture, 0);
    glUniform2f(
        g_fighter.at_scale, (GLfloat)picture.draw_x, (GLfloat)picture.draw_y);
    glUniform2f(g_fighter.at_origin, (GLfloat)x, (GLfloat)y);
    glUniform2f(g_fighter.at_size, (GLfloat)w, (GLfloat)h);
    glUniform1i(g_fighter.at_index, 4);
    glUniform1i(g_fighter.at_palette, 5);
    glUniform1i(g_fighter.at_normal_map, NORMAL_MAP_UNIT);
    glUniform1i(g_fighter.at_orm, ORM_MAP_UNIT);
    glUniform1i(g_fighter.at_normal_on, 0);
    glUniform1i(g_fighter.at_orm_on, 0);
    for (slot = 0; slot < PORT_FIGHTER_SLOTS; slot++) {
        const PortFighterView *view = &views[slot];
        const FighterModel *model;

        if (view->model_id < 0) {
            continue;
        }
        port_GlFighterPoseOf(
            &pose, view, after != NULL ? &after[slot] : NULL, t);
        if (!has_frame) {
            /* the view the weapons are drawn with */
            frame = pose;
            has_frame = TRUE;
        }
        model = is_tiny ? port_GlFighterTinyModel(view->model_id)
                        : port_GlFighterModel(view->model_id);
        if (model == NULL) {
            continue;
        }
        glUniform2f(g_fighter.at_screen,
                    (GLfloat)(pose.ofx + paint->offset_x + picture.margin),
                    (GLfloat)(pose.ofy + paint->offset_y));
        glUseProgram(g_fighter.program);
        port_GlFighterDrawOne(model, &pose, slot);
        port_GlFighterDrawCloths(
            model, view, after != NULL ? &after[slot] : NULL, t, &pose, slot);
        if (!is_tiny) {
            port_GlFighterDrawCopies(
                model, view, after != NULL ? &after[slot] : NULL, t, &pose,
                slot, paint, &picture);
        }
        drawn++;
    }
    for (i = 0; i < weapon_count && has_frame; i++) {
        const PortFighterWeapon *weapon = &weapons[i];
        const FighterModel *model = port_GlFighterWeaponOf(weapon);

        if (model == NULL) {
            continue;
        }
        port_GlFighterWeaponPose(
            &pose, &frame, weapon,
            port_GlFighterWeaponAfter(
                weapon, i, after_weapons, after_weapon_count),
            t);
        glUniform2f(g_fighter.at_screen,
                    (GLfloat)(pose.ofx + paint->offset_x + picture.margin),
                    (GLfloat)(pose.ofy + paint->offset_y));
        port_GlFighterDrawOne(
            model, &pose, PORT_FIGHTER_SLOTS + weapon->weapon);
        drawn++;
    }
    glDisable(GL_CULL_FACE);

    if (layer->samples > 1) {
        PORT_GPU_BEGIN(PORT_GPU_FLAYER);
        port_GlFighterTakeDown(
            layer, w, h, bound[0] - x, bound[1] - y, bound[2], bound[3]);
        PORT_GPU_END();
    }
    PORT_GPU_BEGIN(PORT_GPU_FLAY);

    /* the layer over the picture */
    glBindFramebuffer(GL_FRAMEBUFFER, picture.framebuffer);
    {
        static const GLenum one[1] = {GL_COLOR_ATTACHMENT0};

        glDrawBuffers(1, one);
    }
    glViewport(0, 0, picture.target_w, picture.target_h);
    glEnable(GL_SCISSOR_TEST);
    glScissor(bound[0], bound[1], bound[2], bound[3]);
    glUseProgram(g_fighter.composite_program);
    glActiveTexture(GL_TEXTURE0 + 2);
    glBindTexture(GL_TEXTURE_2D, layer->color);
    glActiveTexture(GL_TEXTURE0 + 3);
    glBindTexture(GL_TEXTURE_2D, layer->depth_value);
    glActiveTexture(GL_TEXTURE0 + 1);
    glBindTexture(GL_TEXTURE_2D, picture.slot_texture);
    glActiveTexture(GL_TEXTURE0);
    glUniform1i(g_fighter.c_at_layer, 2);
    glUniform1i(g_fighter.c_at_layer_depth, 3);
    glUniform1i(g_fighter.c_at_ground_slots, 1);
    /* the tiny model is drawn after the scene, over everything */
    glUniform1i(
        g_fighter.c_at_ground_order,
        !is_tiny && port_GlStageSaveFrame() && options.is_stage_depth ? 1 : 0);
    glUniform2f(g_fighter.c_at_origin, (GLfloat)x, (GLfloat)y);
    glUniform4f(
        g_fighter.c_at_rect, (GLfloat)x, (GLfloat)y, (GLfloat)w, (GLfloat)h);
    glUniform2f(g_fighter.c_at_target, (GLfloat)picture.target_w,
                (GLfloat)picture.target_h);
    glUniform1f(g_fighter.c_at_depth_range, PORT_GL_DEPTH_RANGE);
    glUniform1i(g_fighter.c_at_soft, layer->samples > 1 ? 1 : 2);
    if (layer->samples > 1) {
        /* the colour mixed by the share covered; the alpha the fighters'
         * code by the same share (gl_post.h) */
        glEnable(GL_BLEND);
        glBlendEquation(GL_FUNC_ADD);
        glBlendColor(0.0f, 0.0f, 0.0f, (GLfloat)PORT_GL_POST_ALPHA_FIGHTER);
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA,
                            GL_CONSTANT_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }
    /* kept for the shadows' mask (port_GlFighterDrawOccluders) */
    if (!is_tiny) {
        g_fighter.laid[0] = x;
        g_fighter.laid[1] = y;
        g_fighter.laid[2] = w;
        g_fighter.laid[3] = h;
        memcpy(g_fighter.bound, bound, sizeof(g_fighter.bound));
    }
    /* the depth is written whatever is there: the test is only how GL
     * lets a fragment write it */
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_ALWAYS);
    glDepthMask(GL_TRUE);
    glBindVertexArray(g_fighter.quad_array);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);
    glDisable(GL_BLEND);
    glDepthMask(GL_FALSE);
    glDepthFunc(GL_LESS);
    glDisable(GL_DEPTH_TEST);
    /* the layer's depth into the ground's, for the lighting's passes
     * after the scene (gl.h, gl_post.h) */
    if (!is_tiny) {
        port_GlGroundDepthAddLayer(
            layer->depth_value, layer->color, x, y, w, h, bound);
    }
    PORT_GPU_END();
    port_GlForgetState();
    if (is_tiny) {
        return;
    }
    g_fighter.is_laid = TRUE;
    if (drawn > 0) {
        g_fighter.counts.frames++;
    }
}

static s32 port_GlFighterWritePosesNow(
    const char *folder, const PortFighterView *views);

/* The poses of the frame that begins, and the game's own projected corners
 * of each of its fighters' primitives (--gl-fighter-pose): what the
 * exporter's reading of a model is held to. A frame's worth is written,
 * from the first primitive of the frame after the one asked at. */
static void port_GlFighterDumpFrame(void) {
    char path[700];

    if (g_fighter.dump != NULL) {
        fclose(g_fighter.dump);
        g_fighter.dump = NULL;
    }
    if (!g_fighter.dump_armed) {
        return;
    }
    g_fighter.dump_armed = FALSE;
    port_GlFighterWritePosesNow(g_fighter.dump_folder, g_fighter.latest);
    snprintf(path, sizeof(path), "%s/prims.txt", g_fighter.dump_folder);
    g_fighter.dump = fopen(path, "w");
}

static void port_GlFighterDumpPrim(
    const PortRemasterPrim *prim, const PortFighterView *view, s32 slot) {
    s32 i;

    fprintf(g_fighter.dump, "%d %ld %d %d %d", slot,
            (long)(prim->id.group - view->body_mesh), prim->id.face,
            prim->id.piece, prim->corner_count);
    for (i = 0; i < prim->corner_count; i++) {
        fprintf(g_fighter.dump, " %.3f %.3f %d",
                (double)(prim->corner[i].x - prim->offset_x * 65536) / 65536.0,
                (double)(prim->corner[i].y - prim->offset_y * 65536) / 65536.0,
                prim->corner[i].depth);
    }
    fprintf(g_fighter.dump, "\n");
}

/* The weapon of the frame the primitive is a drawing of, by its node, or
 * -1. A weapon's node is made afresh in each frame's buffer
 * (weapon_Queue), so its address names it within the frame. */
static s32 port_GlFighterWeaponIndexOf(
    const PortRemasterPrim *prim, const PortFighterWeapon *weapons, s32 count) {
    s32 i;

    for (i = 0; i < count; i++) {
        if (prim->id.object == weapons[i].node) {
            return i;
        }
    }
    return -1;
}

/* A primitive of the tiny model's body (port_GetFighterTinyView) where a
 * file of it is drawn instead: left out, and the model drawn into a layer
 * of its own at the first of them, held to nothing of the scene, as the
 * game draws the figure after it. Its weapon is the game's. */
static s32 port_GlFighterTakesTiny(const PortRemasterPrim *prim) {
    const PortFighterView *views =
        g_fighter.tween_phase >= 0 ? g_fighter.tiny_before
                                   : g_fighter.tiny_latest;
    const PortFighterView *view = &views[0];

    if (view->model_id < 0 || prim->id.object < view->nodes_from ||
        prim->id.object >= view->nodes_to || !prim->is_tiny_body ||
        port_GlFighterTinyModel(view->model_id) == NULL) {
        return FALSE;
    }
    /* a picture set aside draws none of it (gl.h) */
    if (!g_fighter.is_tiny_drawn && !port_GlIsAside()) {
        g_fighter.is_tiny_drawn = TRUE;
        port_GlFlushBatch();
        PORT_GPU_BEGIN(PORT_GPU_FIGHTERS);
        port_GlFighterDrawAll(
            prim, LAYER_TINY, views,
            g_fighter.tween_phase >= 0 ? g_fighter.tiny_latest : NULL,
            g_fighter.tween_phase >= 0
                ? (double)g_fighter.tween_phase / (double)(1 << 16)
                : 0.0,
            NULL, 0, NULL, 0);
        PORT_GPU_END();
    }
    g_fighter.counts.left_out++;
    return TRUE;
}

s32 port_GlFighterTakes(const PortRemasterPrim *prim) {
    const PortFighterView *views;
    const PortFighterView *after = NULL;
    const PortFighterWeapon *weapons;
    const PortFighterWeapon *after_weapons = NULL;
    s32 weapon_count;
    s32 after_weapon_count = 0;
    const FighterModel *model = NULL;
    s32 place = 0;
    s32 is_cloth;
    s32 slot;
    s32 s;

    g_fighter.holds = FALSE;
    if (!g_fighter.is_on || !g_fighter.is_started || prim->id.object == 0 ||
        prim->is_shadow) {
        return FALSE;
    }
    if (g_fighter.tween_phase >= 0) {
        /* a picture between the frame on show and the one after it: the
         * primitives are the frame on show's */
        views = g_fighter.before;
        after = g_fighter.latest;
        weapons = g_fighter.before_weapon;
        weapon_count = g_fighter.before_weapons;
        after_weapons = g_fighter.latest_weapon;
        after_weapon_count = g_fighter.latest_weapons;
    } else {
        views = g_fighter.latest;
        weapons = g_fighter.latest_weapon;
        port_GlFighterTakeViews();
        weapon_count = g_fighter.latest_weapons;
    }
    if (port_GlFighterTakesTiny(prim)) {
        return TRUE;
    }
    slot = port_GlFighterSlotOf(prim, views);
    is_cloth = slot >= 0 && prim->is_cloth_node;
    if (is_cloth) {
        /* A cloth whose model's file has it is drawn smooth in the layer
         * (gl_cloth.h) and its faces left out. Any other is the game's
         * own (port_fighter.h), held against the layer's depth where its
         * fighter is drawn from a model. So the layer is drawn before the
         * first cloth as well: a cloth the table painted before the
         * models would otherwise be painted over by them wherever they
         * lie, in front of it or not (the long robes: 646 of 16,384 cloth
         * faces in port_game's fight of ROSTER_VICTIM against
         * ROSTER_LAST_2). */
        model = port_GlFighterModel(views[slot].model_id);
        if (model == NULL) {
            return FALSE;
        }
        g_fighter.holds =
            port_GlFighterClothOfNode(model, &views[slot], prim->id.object) < 0;
    }
    if (!g_fighter.holds) {
        if (slot >= 0 && !is_cloth && g_fighter.dump != NULL) {
            port_GlFighterDumpPrim(prim, &views[slot], slot);
        }
        if (slot >= 0) {
            model = port_GlFighterModel(views[slot].model_id);
            place = slot;
            s = views[slot].model_id;
        } else {
            s32 i = port_GlFighterWeaponIndexOf(prim, weapons, weapon_count);

            if (i >= 0) {
                model = port_GlFighterWeaponOf(&weapons[i]);
                place = PORT_FIGHTER_SLOTS + weapons[i].weapon;
                s = weapons[i].weapon;
            }
        }
        if (model == NULL) {
            return FALSE;
        }
        if (prim->is_textured && prim->texel_bits != PORT_REMASTER_DEPTH_15) {
            port_GlFighterSawClut(place, s, prim->clut_x, prim->clut_y);
            port_GlFighterFindPlace(place, model);
        }
    }
    if (!g_fighter.is_drawn && !port_GlIsAside()) {
        /* drawn where the first of their primitives would have been:
         * what was painted before is painted first (and in a picture
         * set aside, not at all: gl.h) */
        g_fighter.is_drawn = TRUE;
        port_GlFlushBatch();
        PORT_GPU_BEGIN(PORT_GPU_FIGHTERS);
        port_GlFighterDrawAll(
            prim, LAYER_FIGHTERS, views, after,
            g_fighter.tween_phase >= 0
                ? (double)g_fighter.tween_phase / (double)(1 << 16)
                : 0.0,
            weapons, weapon_count, after_weapons, after_weapon_count);
        PORT_GPU_END();
    }
    if (g_fighter.holds) {
        /* the cloth itself is painted by the game's own path */
        return FALSE;
    }
    g_fighter.counts.left_out++;
    return TRUE;
}

s32 port_GlFighterHolds(void) { return g_fighter.holds && g_fighter.is_laid; }

s32 port_GlFighterLayerDepth(s32 rect[4]) {
    if (!g_fighter.is_laid || g_fighter.laid[2] <= 0) {
        return 0;
    }
    rect[0] = g_fighter.laid[0];
    rect[1] = g_fighter.laid[1];
    rect[2] = g_fighter.laid[2];
    rect[3] = g_fighter.laid[3];
    return (s32)g_fighter.layer[LAYER_FIGHTERS].depth_value;
}

/* ---- the shadows cast from the models (gl_fighter.h) ---- */

void port_GlFighterDrawOccluders(u32 framebuffer) {
    PortGlPicture picture;

    if (!g_fighter.is_laid || g_fighter.laid[2] <= 0) {
        return;
    }
    port_GlGetPicture(&picture);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glViewport(0, 0, picture.target_w, picture.target_h);
    glUseProgram(g_fighter.composite_program);
    glActiveTexture(GL_TEXTURE0 + 2);
    glBindTexture(GL_TEXTURE_2D, g_fighter.layer[LAYER_FIGHTERS].color);
    glActiveTexture(GL_TEXTURE0 + 3);
    glBindTexture(GL_TEXTURE_2D, g_fighter.layer[LAYER_FIGHTERS].depth_value);
    glActiveTexture(GL_TEXTURE0 + 1);
    glBindTexture(GL_TEXTURE_2D, picture.slot_texture);
    glActiveTexture(GL_TEXTURE0);
    glUniform1i(g_fighter.c_at_layer, 2);
    glUniform1i(g_fighter.c_at_layer_depth, 3);
    glUniform1i(g_fighter.c_at_ground_slots, 1);
    /* Every pixel of the fighter, the ground's slots not asked: where his
     * soles stand on the ground the slot of the face of the ground and his
     * own are a step apart, and which wins changes from one picture to the
     * next as he breathes. Darkened there, that is a flicker over his
     * feet; kept out of the darkening, it is a sliver of ground the size
     * of a sole's edge left as lit as the sole. */
    glUniform1i(g_fighter.c_at_ground_order, 0);
    glUniform2f(g_fighter.c_at_origin, (GLfloat)g_fighter.laid[0],
                (GLfloat)g_fighter.laid[1]);
    /* over where the fighters are; the layer is nothing elsewhere */
    glUniform4f(g_fighter.c_at_rect, (GLfloat)g_fighter.bound[0],
                (GLfloat)g_fighter.bound[1], (GLfloat)g_fighter.bound[2],
                (GLfloat)g_fighter.bound[3]);
    glUniform2f(g_fighter.c_at_target, (GLfloat)picture.target_w,
                (GLfloat)picture.target_h);
    glUniform1f(g_fighter.c_at_depth_range, PORT_GL_DEPTH_RANGE);
    glUniform1i(g_fighter.c_at_soft, 0);
    /* the alpha alone, as the game's own faces mark it (gl_draw.c,
     * port_GlDrawOccluders) */
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_BLEND);
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_TRUE);
    PORT_GPU_BEGIN(PORT_GPU_FLAY);
    glBindVertexArray(g_fighter.quad_array);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);
    PORT_GPU_END();
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glBindFramebuffer(GL_FRAMEBUFFER, picture.framebuffer);
    port_GlForgetState();
}

s32 port_GlFighterCaster(PortAddress object, s32 is_cloth) {
    s32 slot;
    s32 i;

    if (!port_GlFighterIsOn() || object == 0) {
        return -1;
    }
    for (slot = 0; slot < PORT_FIGHTER_SLOTS; slot++) {
        const PortFighterView *view = &g_fighter.latest[slot];

        if (view->model_id >= 0 && object >= view->nodes_from &&
            object < view->nodes_to) {
            const FighterModel *model = port_GlFighterModel(view->model_id);

            /* a cloth drawn smooth casts with the body
             * (port_GlFighterCastOf); one that is the game's own casts
             * its own faces */
            if (is_cloth &&
                port_GlFighterClothOfNode(model, view, object) < 0) {
                return -1;
            }
            return model != NULL ? slot : -1;
        }
    }
    for (i = 0; i < g_fighter.latest_weapons; i++) {
        if (g_fighter.latest_weapon[i].node == object) {
            return port_GlFighterWeaponOf(&g_fighter.latest_weapon[i]) != NULL
                       ? PORT_FIGHTER_SLOTS + i
                       : -1;
        }
    }
    return -1;
}

/* How far a smooth cloth's surface may lie outside the box of the game's
 * points it is made through, in the world's units: the fit takes it a
 * little past them, and the body puts it out by some tens. */
#define CLOTH_BOX_GROW 96.0f

s32 port_GlFighterCastOf(s32 caster, s32 with_feet, PortGlFighterCast *cast) {
    const FighterModel *model;
    const PortFighterView *view = NULL;
    FighterPose pose;
    float middle[3];
    float half = 0.0f;
    s32 i;
    s32 k;

    memset(cast, 0, sizeof(*cast));
    if (caster < 0) {
        return FALSE;
    }
    if (caster < PORT_FIGHTER_SLOTS) {
        view = &g_fighter.latest[caster];
        model = port_GlFighterModel(view->model_id);
        if (model == NULL) {
            return FALSE;
        }
        port_GlFighterPoseOf(&pose, view, NULL, 0.0);
    } else {
        const PortFighterWeapon *weapon;
        double rotation[9];

        if (caster - PORT_FIGHTER_SLOTS >= g_fighter.latest_weapons) {
            return FALSE;
        }
        weapon = &g_fighter.latest_weapon[caster - PORT_FIGHTER_SLOTS];
        model = port_GlFighterWeaponOf(weapon);
        if (model == NULL) {
            return FALSE;
        }
        port_GlFighterMixRotation(
            rotation, weapon->world.m, weapon->world.m, 0.0);
        for (i = 0; i < PORT_FIGHTER_BONES; i++) {
            memcpy(pose.bone_rotation[i], rotation, sizeof(rotation));
            for (k = 0; k < 3; k++) {
                pose.bone_place[i][k] = (double)weapon->world.t[k];
            }
        }
    }
    cast->array = model->array;
    cast->indices = model->triangles * 3;
    cast->triangles = model->triangles;
    for (i = 0; i < PORT_FIGHTER_BONES; i++) {
        s32 r;
        s32 c;

        for (r = 0; r < 3; r++) {
            for (c = 0; c < 3; c++) {
                cast->world[i][c * 4 + r] =
                    (float)pose.bone_rotation[i][r * 3 + c];
            }
            cast->world[i][12 + r] = (float)pose.bone_place[i][r];
        }
        cast->world[i][15] = 1.0f;
    }
    if (model->band != 0 && port_GlJointsIsOn()) {
        cast->is_blended = TRUE;
        port_GlJointsDuals((const float(*)[16])model->inverse_bind,
                           (const float(*)[16])cast->world, cast->dual);
    }
    /* The box: a vertex is its terms' vectors turned, no farther from the
     * sum of its shares of the bones' places than `cast_reach`; and that
     * sum, its shares adding up to one, is no farther from the middle of
     * the bones' places than `cast_shares` times half the box of them. */
    cast->is_boxed = model->is_cast_boxed;
    port_GlFighterBoneReach(model, &pose, cast->bone_reach);
    for (k = 0; k < 3; k++) {
        float lo = (float)pose.bone_place[0][k];
        float hi = lo;

        for (i = 1; i < PORT_FIGHTER_BONES; i++) {
            float v = (float)pose.bone_place[i][k];

            lo = v < lo ? v : lo;
            hi = v > hi ? v : hi;
        }
        middle[k] = 0.5f * (lo + hi);
        half += 0.25f * (hi - lo) * (hi - lo);
    }
    half = (float)port_GlClothRoot((double)half);
    for (k = 0; k < 3; k++) {
        float reach = model->cast_reach + model->cast_shares * half;

        cast->lo[k] = middle[k] - reach;
        cast->hi[k] = middle[k] + reach;
    }
    if (view == NULL) {
        return TRUE;
    }
    if (with_feet) {
        s32 at = port_GlFighterPoseOnCard(model, view, caster);

        cast->feet = port_GlFighterCardFeetBuffer(at);
    }
    for (k = 0; k < 3; k++) {
        cast->cloth_lo[k] = 1e30f;
        cast->cloth_hi[k] = -1e30f;
    }
    for (i = 0;
         i < view->cloth_count && cast->cloth_count < PORT_GL_CAST_CLOTHS;
         i++) {
        const PortFighterCloth *drawn = &view->cloth[i];
        const FighterCloth *cloth = port_GlFighterClothFor(model, drawn);
        GLuint held;
        s32 was;
        s32 n;

        if (cloth == NULL) {
            continue;
        }
        /* in the world's own units, as the frame's picture kept it out */
        was = port_ProfileSwitch(PORT_PROFILE_CLOTH);
        held = port_GlFighterHeldCloth(model, cloth, view, drawn, caster);
        port_ProfileSwitch(was);
        if (held == 0) {
            continue;
        }
        n = cast->cloth_count++;
        cast->cloth_mesh[n] = drawn->mesh;
        cast->cloth_array[n] = cloth->array;
        cast->cloth_indices[n] = port_GlClothTriangles(cloth->surface) * 3;
        cast->cloth_held[n] = held;
        cast->triangles += port_GlClothTriangles(cloth->surface);
        cast->has_cloth_box = drawn->count > 0 || cast->has_cloth_box;
        for (k = 0; k < drawn->count; k++) {
            s32 c;

            for (c = 0; c < 3; c++) {
                float v = (float)((double)drawn->point[k][c] / 128.0);

                cast->lo[c] = v - CLOTH_BOX_GROW < cast->lo[c]
                                  ? v - CLOTH_BOX_GROW
                                  : cast->lo[c];
                cast->hi[c] = v + CLOTH_BOX_GROW > cast->hi[c]
                                  ? v + CLOTH_BOX_GROW
                                  : cast->hi[c];
                if (v - CLOTH_BOX_GROW < cast->cloth_lo[c]) {
                    cast->cloth_lo[c] = v - CLOTH_BOX_GROW;
                }
                if (v + CLOTH_BOX_GROW > cast->cloth_hi[c]) {
                    cast->cloth_hi[c] = v + CLOTH_BOX_GROW;
                }
            }
        }
    }
    return TRUE;
}

void port_GlFighterTakeViews(void) {
    const PortFighterWeapon *built;
    s32 s;

    if (g_fighter.tween_phase >= 0 ||
        g_fighter.latest_serial == port_FighterSerial()) {
        return;
    }
    /* the first primitive of a frame the game has built, or the first
     * thing of it that needs the fighters (the sun's maps, gl_sun.h): its
     * views become the latest, and the latest the one before */
    memcpy(g_fighter.before, g_fighter.latest, sizeof(g_fighter.before));
    memcpy(g_fighter.before_weapon, g_fighter.latest_weapon,
           sizeof(g_fighter.before_weapon));
    g_fighter.before_weapons = g_fighter.latest_weapons;
    for (s = 0; s < PORT_FIGHTER_SLOTS; s++) {
        g_fighter.latest[s] = *port_GetFighterView(s);
    }
    built = port_GetFighterWeapons(&g_fighter.latest_weapons);
    memcpy(g_fighter.latest_weapon, built,
           (size_t)g_fighter.latest_weapons * sizeof(*built));
    memcpy(g_fighter.tiny_before, g_fighter.tiny_latest,
           sizeof(g_fighter.tiny_before));
    g_fighter.tiny_latest[0] = *port_GetFighterTinyView();
    g_fighter.latest_serial = port_FighterSerial();
    g_fighter.takings++;
    port_GlFighterDumpFrame();
}

u32 port_GlFighterTakings(void) { return g_fighter.takings; }

void port_GlFighterTween(s32 phase) {
    g_fighter.tween_phase = phase;
    g_fighter.is_drawn = FALSE;
    g_fighter.is_tiny_drawn = FALSE;
    /* a new picture has no layer yet; the end of one keeps its layer
     * until the batch is drawn (port_GlFinishFrame) */
    if (phase >= 0) {
        g_fighter.is_laid = FALSE;
    }
}

/* ---- the poses, for the exporter ---- */

static s32 port_GlFighterWritePosesNow(
    const char *folder, const PortFighterView *views) {
    s32 written = 0;
    s32 slot;

    for (slot = 0; slot < PORT_FIGHTER_SLOTS; slot++) {
        const PortFighterView *view = &views[slot];
        const char *name;
        char path[700];
        FILE *f;
        s32 i;
        s32 k;

        if (view == NULL || view->model_id < 0) {
            continue;
        }
        name = port_GlFighterFileName(view->model_id);
        if (name == NULL) {
            continue;
        }
        snprintf(path, sizeof(path), "%s/%s.pose.json", folder, name);
        f = fopen(path, "w");
        if (f == NULL) {
            continue;
        }
        fprintf(f, "{\"model_id\": %d, \"rotation\": [", view->model_id);
        for (i = 0; i < PORT_FIGHTER_BONES; i++) {
            fprintf(f, "%s[", i ? ", " : "");
            for (k = 0; k < 9; k++) {
                fprintf(f, "%s%d", k ? ", " : "", view->bone[i].m[k]);
            }
            fprintf(f, "]");
        }
        fprintf(f, "], \"translation\": [");
        for (i = 0; i < PORT_FIGHTER_BONES; i++) {
            fprintf(f, "%s[%d, %d, %d]", i ? ", " : "", view->bone[i].t[0],
                    view->bone[i].t[1], view->bone[i].t[2]);
        }
        fprintf(f, "], \"view\": [");
        for (k = 0; k < 9; k++) {
            fprintf(f, "%s%d", k ? ", " : "", view->view[k]);
        }
        fprintf(f,
                "], \"camera\": [%d, %d, %d], \"h\": %d, \"ofx\": %d, "
                "\"ofy\": %d, \"scale_shift\": %d}\n",
                view->camera[0], view->camera[1], view->camera[2], view->h,
                view->ofx, view->ofy, view->scale_shift);
        fclose(f);
        written++;
    }
    return written;
}

/* --gl-fighter-motion: each frame's bones of each fighter, a line a frame
 * appended to FOLDER/<model>.motion.txt (the frame's serial, then each
 * bone's nine turns and three places), for the model pipeline's checks
 * and Blender's review of a model in motion (tools/port_models/). A frame
 * is written once, however many pictures show it. */
s32 port_GlFighterWriteMotion(const char *folder) {
    static u32 written_serial = 0xFFFFFFFFu;
    s32 written = 0;
    s32 slot;

    if (!g_fighter.is_started || g_fighter.latest_serial == written_serial) {
        return 0;
    }
    written_serial = g_fighter.latest_serial;
    for (slot = 0; slot < PORT_FIGHTER_SLOTS; slot++) {
        const PortFighterView *view = &g_fighter.latest[slot];
        const char *name;
        char path[700];
        FILE *f;
        s32 i;
        s32 k;

        if (view->model_id < 0) {
            continue;
        }
        name = port_GlFighterFileName(view->model_id);
        if (name == NULL) {
            continue;
        }
        snprintf(
            path, sizeof(path), "%s/%s.%d.motion.txt", folder, name, (int)slot);
        f = fopen(path, "a");
        if (f == NULL) {
            continue;
        }
        fprintf(f, "%u", written_serial);
        for (i = 0; i < PORT_FIGHTER_BONES; i++) {
            for (k = 0; k < 9; k++) {
                fprintf(f, " %d", view->bone[i].m[k]);
            }
            fprintf(f, " %d %d %d", view->bone[i].t[0], view->bone[i].t[1],
                    view->bone[i].t[2]);
        }
        fprintf(f, "\n");
        fclose(f);
        written++;
    }
    return written;
}

s32 port_GlFighterWritePoses(const char *folder) {
    snprintf(
        g_fighter.dump_folder, sizeof(g_fighter.dump_folder), "%s", folder);
    g_fighter.dump_armed = TRUE;
    return 0;
}
