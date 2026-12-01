/* The window's interface laid out in frames (src/port/window/ui_layout.c;
 * docs/UI.md, "The layout system"): the frames, the scales, the anchors
 * and the game's points at the seven window sizes of the design's table,
 * worked out by hand there. */
#include "common.h"
#include "src/port/window/ui_layout.c"
#include "runtime/runtime.h"

static PortUiFrame g_ui;

static void test_Make(s32 window_w, s32 window_h, s32 px, s32 py, s32 pw,
                      s32 ph, s32 ui_scale, s32 safe_area, s32 hud_width) {
    PortRect picture;
    PortUiAsked asked;

    picture.x = px;
    picture.y = py;
    picture.w = pw;
    picture.h = ph;
    asked.ui_scale = ui_scale;
    asked.safe_area = safe_area;
    asked.hud_width = hud_width;
    port_UiFrameMake(window_w, window_h, &picture, &asked, &g_ui);
}

static void test_Rect(s32 frame, s32 x, s32 y, s32 w, s32 h) {
    const PortRect *r = &g_ui.frame[frame];

    CHECK_EQ(r->x, x);
    CHECK_EQ(r->y, y);
    CHECK_EQ(r->w, w);
    CHECK_EQ(r->h, h);
}

static void test_Place(s32 frame, s32 anchor, s32 dx, s32 dy, s32 w, s32 h,
                       s32 x0, s32 y0, s32 w0, s32 h0) {
    PortRect r;

    port_UiPlace(&g_ui, frame, anchor, dx, dy, w, h, &r);
    CHECK_EQ(r.x, x0);
    CHECK_EQ(r.y, y0);
    CHECK_EQ(r.w, w0);
    CHECK_EQ(r.h, h0);
}

/* docs/UI.md's table: the picture, the hud frame, and the scales as the
 * window pixels of the reference's 1080 */
static void test_Sizes(void) {
    test_Make(1280, 720, 0, 0, 1280, 720, 100, 0, PORT_UI_HUD_16_9);
    test_Rect(PORT_UI_HUD, 32, 32, 1216, 656);
    test_Rect(PORT_UI_SAFE, 32, 32, 1216, 656);
    test_Rect(PORT_UI_PAGE, 32, 32, 1216, 656);
    test_Rect(PORT_UI_CONSOLE, 160, 0, 960, 720);
    CHECK_EQ(port_UiPx(&g_ui, PORT_UI_HUD, 1080), 720);
    CHECK_EQ(port_UiPx(&g_ui, PORT_UI_PAGE, 1080), 720);

    test_Make(1920, 1080, 0, 0, 1920, 1080, 100, 0, PORT_UI_HUD_16_9);
    test_Rect(PORT_UI_HUD, 48, 48, 1824, 984);
    test_Rect(PORT_UI_CONSOLE, 240, 0, 1440, 1080);
    CHECK_EQ(g_ui.hud_scale, PORT_UI_ONE);
    CHECK_EQ(g_ui.page_scale, PORT_UI_ONE);

    test_Make(2560, 1440, 0, 0, 2560, 1440, 100, 0, PORT_UI_HUD_16_9);
    test_Rect(PORT_UI_HUD, 64, 64, 2432, 1312);
    CHECK_EQ(port_UiPx(&g_ui, PORT_UI_HUD, 1080), 1440);

    /* a 21:9 picture: the HUD in its middle 16:9 */
    test_Make(3440, 1440, 0, 0, 3440, 1440, 100, 0, PORT_UI_HUD_16_9);
    test_Rect(PORT_UI_HUD, 504, 64, 2432, 1312);
    test_Rect(PORT_UI_SAFE, 64, 64, 3312, 1312);
    test_Rect(PORT_UI_PAGE, 64, 64, 3312, 1312);
    CHECK_EQ(port_UiPx(&g_ui, PORT_UI_HUD, 1080), 1440);
    CHECK_EQ(port_UiPx(&g_ui, PORT_UI_PAGE, 1080), 1440);
    /* ... or at its edges, with hud_width = full */
    test_Make(3440, 1440, 0, 0, 3440, 1440, 100, 0, PORT_UI_HUD_FULL);
    test_Rect(PORT_UI_HUD, 64, 64, 3312, 1312);
    /* ... and the 16:9 picture the program pillarboxes there: the same */
    test_Make(3440, 1440, 440, 0, 2560, 1440, 100, 0, PORT_UI_HUD_16_9);
    test_Rect(PORT_UI_HUD, 504, 64, 2432, 1312);
    test_Rect(PORT_UI_CONSOLE, 760, 0, 1920, 1440);

    /* 5:4, the picture letterboxed: the HUD by the picture, the pages by
     * the window's height (0.889, not 0.667) */
    test_Make(1280, 1024, 0, 152, 1280, 720, 100, 0, PORT_UI_HUD_16_9);
    test_Rect(PORT_UI_HUD, 32, 184, 1216, 656);
    test_Rect(PORT_UI_CONSOLE, 160, 152, 960, 720);
    test_Rect(PORT_UI_PAGE, 43, 43, 1194, 938);
    CHECK_EQ(port_UiPx(&g_ui, PORT_UI_HUD, 1080), 720);
    CHECK_EQ(port_UiPx(&g_ui, PORT_UI_PAGE, 1080), 960);

    test_Make(640, 480, 0, 60, 640, 360, 100, 0, PORT_UI_HUD_16_9);
    test_Rect(PORT_UI_HUD, 16, 76, 608, 328);
    test_Rect(PORT_UI_PAGE, 21, 21, 598, 438);
    CHECK_EQ(port_UiPx(&g_ui, PORT_UI_HUD, 1080), 360);
    CHECK_EQ(port_UiPx(&g_ui, PORT_UI_PAGE, 1080), 480);

    test_Make(3840, 2160, 0, 0, 3840, 2160, 100, 0, PORT_UI_HUD_16_9);
    test_Rect(PORT_UI_HUD, 96, 96, 3648, 1968);
    CHECK_EQ(port_UiPx(&g_ui, PORT_UI_HUD, 1080), 2160);

    /* the original's 4:3 picture: the console frame is all of it */
    test_Make(1920, 1080, 240, 0, 1440, 1080, 100, 0, PORT_UI_HUD_16_9);
    test_Rect(PORT_UI_CONSOLE, 240, 0, 1440, 1080);
    test_Rect(PORT_UI_HUD, 288, 48, 1344, 984);
}

/* ui_scale and safe_area */
static void test_Settings(void) {
    /* 150%: the margin and every size half again */
    test_Make(1920, 1080, 0, 0, 1920, 1080, 150, 0, PORT_UI_HUD_16_9);
    test_Rect(PORT_UI_HUD, 72, 72, 1776, 936);
    CHECK_EQ(port_UiPx(&g_ui, PORT_UI_HUD, 100), 150);
    /* 75% */
    test_Make(1920, 1080, 0, 0, 1920, 1080, 75, 0, PORT_UI_HUD_16_9);
    test_Rect(PORT_UI_HUD, 36, 36, 1848, 1008);
    /* a TV's crop of 5% of each side: past the margin */
    test_Make(1920, 1080, 0, 0, 1920, 1080, 100, 5, PORT_UI_HUD_16_9);
    test_Rect(PORT_UI_SAFE, 144, 102, 1632, 876);
    test_Rect(PORT_UI_HUD, 144, 102, 1632, 876);
    /* the pages keep the window's margin alone */
    test_Rect(PORT_UI_PAGE, 48, 48, 1824, 984);
}

/* a pixel at least, however small the window */
static void test_Px(void) {
    test_Make(160, 90, 0, 0, 160, 90, 100, 0, PORT_UI_HUD_16_9);
    CHECK_EQ(port_UiPx(&g_ui, PORT_UI_HUD, 1), 1);
    CHECK_EQ(port_UiPx(&g_ui, PORT_UI_HUD, 0), 0);
    CHECK_EQ(port_UiPx(&g_ui, PORT_UI_HUD, 12), 1);
    /* an empty window: nothing, and no division by it */
    test_Make(0, 0, 0, 0, 0, 0, 100, 0, PORT_UI_HUD_16_9);
    CHECK_EQ(port_UiPx(&g_ui, PORT_UI_HUD, 1080), 1);
    test_Rect(PORT_UI_HUD, 0, 0, 0, 0);
}

static void test_Anchors(void) {
    test_Make(1920, 1080, 0, 0, 1920, 1080, 100, 0, PORT_UI_HUD_16_9);
    test_Place(PORT_UI_HUD, PORT_UI_TOP_LEFT, 0, 0, 100, 50, 48, 48, 100, 50);
    test_Place(
        PORT_UI_HUD, PORT_UI_TOP_RIGHT, 10, 20, 100, 50, 1762, 68, 100, 50);
    test_Place(
        PORT_UI_HUD, PORT_UI_BOTTOM_RIGHT, 10, 0, 100, 50, 1762, 982, 100, 50);
    test_Place(PORT_UI_HUD, PORT_UI_CENTER, 0, 0, 100, 50, 910, 515, 100, 50);
    test_Place(PORT_UI_HUD, PORT_UI_BOTTOM, 0, 16, 300, 40, 810, 976, 300, 40);
    test_Place(PORT_UI_PAGE, PORT_UI_LEFT, 0, 0, 600, 400, 48, 340, 600, 400);
    /* at 1280x720, two thirds, to whole pixels */
    test_Make(1280, 720, 0, 0, 1280, 720, 100, 0, PORT_UI_HUD_16_9);
    test_Place(
        PORT_UI_HUD, PORT_UI_TOP_RIGHT, 10, 20, 100, 50, 1174, 45, 67, 33);
    /* 21:9: the top right of the HUD is the 16:9 middle's */
    test_Make(3440, 1440, 0, 0, 3440, 1440, 100, 0, PORT_UI_HUD_16_9);
    test_Place(
        PORT_UI_HUD, PORT_UI_TOP_RIGHT, 0, 0, 100, 50, 2803, 64, 133, 67);
}

static void test_FromGame(void) {
    s32 x;
    s32 y;

    test_Make(1920, 1080, 0, 0, 1920, 1080, 100, 0, PORT_UI_HUD_16_9);
    port_UiFromGame(&g_ui, 0, 0, &x, &y);
    CHECK_EQ(x, 240);
    CHECK_EQ(y, 0);
    port_UiFromGame(&g_ui, 640, 240, &x, &y);
    CHECK_EQ(x, 1680);
    CHECK_EQ(y, 1080);
    /* in the band left of the console frame */
    port_UiFromGame(&g_ui, -80, 120, &x, &y);
    CHECK_EQ(x, 60);
    CHECK_EQ(y, 540);
    port_UiFromGame(&g_ui, -1, 0, &x, &y);
    CHECK_EQ(x, 237);
}

static void test_Names(void) {
    CHECK(port_UiFrameName(PORT_UI_HUD)[0] == 'h');
    CHECK(port_UiFrameName(PORT_UI_FRAMES)[0] == '?');
    CHECK(port_UiAnchorName(PORT_UI_BOTTOM_RIGHT)[7] == 'r');
    CHECK(port_UiAnchorName(-1)[0] == '?');
}

/* the set a prompt shows, and each action's button in it */
static void test_Prompts(void) {
    PortUiGlyph glyph;

    /* auto: the last device's */
    CHECK_EQ(port_UiPromptSet(PORT_UI_PROMPTS_AUTO, PORT_UI_DEVICE_KEYBOARD),
             PORT_UI_PROMPTS_KEYBOARD);
    CHECK_EQ(port_UiPromptSet(PORT_UI_PROMPTS_AUTO, PORT_UI_DEVICE_PLAYSTATION),
             PORT_UI_PROMPTS_PLAYSTATION);
    CHECK_EQ(port_UiPromptSet(PORT_UI_PROMPTS_AUTO, PORT_UI_DEVICE_XBOX),
             PORT_UI_PROMPTS_XBOX);
    CHECK_EQ(port_UiPromptSet(PORT_UI_PROMPTS_AUTO, PORT_UI_DEVICE_NINTENDO),
             PORT_UI_PROMPTS_NINTENDO);
    /* a controller of no known kind: SDL's own layout, Xbox's */
    CHECK_EQ(port_UiPromptSet(PORT_UI_PROMPTS_AUTO, PORT_UI_DEVICE_OTHER),
             PORT_UI_PROMPTS_XBOX);
    /* one set held, whatever was pressed */
    CHECK_EQ(
        port_UiPromptSet(PORT_UI_PROMPTS_PLAYSTATION, PORT_UI_DEVICE_KEYBOARD),
        PORT_UI_PROMPTS_PLAYSTATION);

    port_UiGlyphOf(PORT_UI_PROMPTS_PLAYSTATION, PORT_UI_ACT_CONFIRM, &glyph);
    CHECK_EQ(glyph.shape, PORT_UI_SHAPE_CROSS);
    CHECK_EQ(glyph.button, PADRdown);
    port_UiGlyphOf(PORT_UI_PROMPTS_PLAYSTATION, PORT_UI_ACT_BACK, &glyph);
    CHECK_EQ(glyph.shape, PORT_UI_SHAPE_TRIANGLE);
    CHECK_EQ(glyph.button, PADRup);
    port_UiGlyphOf(PORT_UI_PROMPTS_XBOX, PORT_UI_ACT_CONFIRM, &glyph);
    CHECK_EQ(glyph.shape, PORT_UI_SHAPE_LETTER);
    CHECK(glyph.label[0] == 'A');
    port_UiGlyphOf(PORT_UI_PROMPTS_XBOX, PORT_UI_ACT_BACK, &glyph);
    CHECK(glyph.label[0] == 'B');
    CHECK_EQ(glyph.button, PADRright);
    /* Nintendo's by place: the bottom button, confirm, is its B */
    port_UiGlyphOf(PORT_UI_PROMPTS_NINTENDO, PORT_UI_ACT_CONFIRM, &glyph);
    CHECK(glyph.label[0] == 'B');
    port_UiGlyphOf(PORT_UI_PROMPTS_NINTENDO, PORT_UI_ACT_ALTERNATE, &glyph);
    CHECK(glyph.label[0] == 'Y');
    port_UiGlyphOf(PORT_UI_PROMPTS_XBOX, PORT_UI_ACT_R2, &glyph);
    CHECK_EQ(glyph.shape, PORT_UI_SHAPE_PILL);
    CHECK(glyph.label[0] == 'R' && glyph.label[1] == 'T');
    /* a key's cap, its binding found by the pad's button */
    port_UiGlyphOf(PORT_UI_PROMPTS_KEYBOARD, PORT_UI_ACT_MORE, &glyph);
    CHECK_EQ(glyph.shape, PORT_UI_SHAPE_KEYCAP);
    CHECK_EQ(glyph.button, PADselect);
}

void test_Main(void) {
    test_Sizes();
    test_Settings();
    test_Px();
    test_Anchors();
    test_FromGame();
    test_Names();
    test_Prompts();
}
