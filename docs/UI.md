# The interface: a review and a design

The owner, 2026-11-30: "basically all custom UI elements look terrible
... Look into how real, more modern fighting games do things, but we
also want to keep the simple, retro charm of the original. I want the
functionality of a modern fighting game without all the fluff. Then I
want the game's UI to look and feel like a polished, released product.
Not a hack job. ... custom UI elements are especially bad in-game during
fights, as they aren't properly anchoring to the sides of the screen and
are just floating awkwardly in places. ... support different resolutions
and [make sure] our UI scales and transforms properly."

This is phase one: what the port draws today and why it looks the way it
does, what released fighting games do, and a design to build, split into
pieces that agents can build side by side. No code ships with it.
Pictures of today's interface at six window sizes, and mockups of the
design laid over the game's own pictures, are in the main checkout's
`tmp/ui-review/` (not committed; "The pictures" at the end).

## 1. What is wrong, in short

1. **Everything the window draws is placed in a 4:3 box in the middle
   of the picture.** Every overlay goes through `port_DrawOverlay`
   (`sdl_window.c`), which gives it the "look area" (`port_GetLookArea`):
   the largest 4:3 rectangle inside the picture. Each overlay then places
   itself in the game's own 640 by 240 screen. On the 16:9 remastered
   picture (the default, `aspect = 16:9`), that box leaves a band of
   about 240 pixels each side at 1080p, so the match's lives sit about
   400 pixels in from the left edge and the 2v2 band, training's input
   columns, the replay bar and the stage pages' panel all hang inside an
   invisible frame. The game's own fight HUD does not have this problem:
   since "The HUD's own edges" (PORT.md) its WINS counters and clock are
   anchored to the picture's edges. So in a 2v2 fight the game's
   `時間 00` sits in the corner and the window's `1P ● CPU ●` floats 400
   pixels in, under nothing (`sheet-duo.jpg`).
2. **There is no layout system, only per-file arithmetic.** About
   fifteen files each set their own places (`#define ..._X 72` in the
   game's 640-wide units), their own colours (`COLOR_TEXT 0xFFEDEDF2` is
   written out in three files), sizes, margins and panels. Two
   exceptions do something else again: the netplay line is placed
   against the *window* (top centre, `window_h / 34` tall), and the frame
   counter against the *picture*'s corners. Nothing knows about a safe
   area, a UI scale, or 21:9.
3. **Size follows the 4:3 box's height and nothing else.** That box is
   the picture's height, so the letters are the right size on 16:9 and
   on 21:9. But in a 5:4 or 4:3 window the 16:9 picture is letterboxed
   and everything shrinks with it: at 1280 by 1024 the HUD is drawn as
   for a 720-line screen, with 300 empty lines around it. No setting lets
   a player make the interface bigger (a TV across a room) or smaller.
4. **The pages look like a debug overlay that has been dressed up, not
   like a product.** The settings menu, online pages, rooms, stats and
   tournament share the game's Option Menu look (`page_look.c`), which
   is right in spirit. But:
   - one flat panel holds a long list with "..." on every row;
   - the controls are a grey sentence of keyboard keys at the foot
     ("Cross / Enter: choose   Left, Right: change   Circle / Escape:
     back   F1: close"), and there are no button glyphs for any pad;
   - the panel is translucent over the game's pause panel, whose words
     show through it (`sheet-menu_over_pause.jpg`);
   - no category is ever visible beside its contents;
   - nothing previews.

   In the pictures of every group (`sheet-settings00.jpg` to
   `settings10`):
   - the panel is a light, see-through violet over the backdrop's
     clouds, so the gold rows sit on a busy ground at low contrast;
   - the moon stands behind every page's title;
   - "Back" is a row of every list instead of a button;
   - a short group (Controls, Tournament) leaves two thirds of the panel
     empty and a long one ends in "more below";
   - names and values are 900 px apart at 1080p, with nothing to lead
     the eye between them;
   - the page keeps to the 4:3 box with black either side at 16:9 and
     21:9.

   The online pages (`sheet-online00.jpg` to `online03`) do the same
   things another way:
   - their values start at a fixed column in the panel's middle, not
     right-aligned as the settings menu's are;
   - a message ("The lobby server did not answer") is a line at the top
     with OK alone 300 px below it;
   - the rooms list's column headings ("Name host players open for")
     are written under the panel, at the picture's foot, apart from the
     list they head.
5. **The fight HUD is not designed, it is accreted.** Plain dots by
   "1P"/"2P" for the lives, a second band of "1P ● CPU ●" for 2v2, boxed
   tags over heads and the targeters' numbers. Each is legible, but they
   do not share a grid, a type size or an edge. The game's `時間` clock
   in a team fight is still the console's flat blue box.
6. **Notices have no home.** The netplay line is a black bar across the
   top centre written as a status sentence ("Online: player 1 | direct
   | ping 42 ms | rollback 2 | delay 1"). F12 and F9 say nothing on
   screen: the log alone says where the picture went. There is no toast.
7. **The game's own 4:3 pages shrink in a squarer window, and their
   bands are black.** The main menu, character select and the battle
   type page are drawn inside the 16:9 picture, so in a 5:4 window
   (1280 by 1024) the 4:3 page is 960 by 720 with 300 black lines round
   it, when 1280 by 960 would fit. On 16:9 and 21:9 the bands beside
   them are plain black (`sheet-mainmenu.jpg`). On the battle type page
   the select grid's names read through the panel. The keys' line sits
   on the picture's bottom edge in letters about 13 px tall at 1080p
   (`sheet-rulepage.jpg`).
8. **Training's overlays are placed for a 4:3 TV.** The input columns
   are 10 units in from the 4:3 box's sides and the status line is in
   its foot (`training_page.c`, `COLUMN_X_1 10`, `STATUS_Y`), so on 16:9
   both float in from the edges. The worst picture of the review is this
   one (`shots/training_1920x1080.png`):
   - the game's WINS 00 has gone to the corners while the input columns'
     headed boxes start where the 4:3 box does, so player one's box runs
     into the WINS rule;
   - the dummy's column is a tall translucent slab down the right third
     of the fight;
   - the hit areas are opaque red and green discs over the fighters;
   - there is no frame data.

What is right and should be kept: the one typeface (Shippori Mincho)
drawn at the window's own resolution; the game's own colours for rows
and cursor and its pulse; the game's own menu sounds; the window's pages
running beside the game so its music goes on; everything drawn outside
the game's video memory, so no test of the picture sees it; and the
game's HUD anchors.

## 2. What the port draws: the inventory

Every element the window adds or redraws, where its code is, and the
space it is placed in today. "4:3 box" is `port_GetLookArea` (the
largest 4:3 rectangle of the picture), placed in the game's 640 by 240
units; "window" is the whole window; "picture" is the scene's rectangle
(`port_PicturePlace`). "Game" means the game draws it into video memory
and the remastered renderer places it.

| Element | Code | Placed in | Today |
|---|---|---|---|
| Main menu rows and captions, "MAIN MENU" | `top_page.c` | 4:3 box, over the game's page | fine: it is the game's page |
| Settings menu (every group, Controls, Mods, Replays, Stats) | `menu.c`, `sdl_menu.c`, `menu_stats.c`, `menu_replays.c`, `page_look.c` | 4:3 box, panel 63..577 by 48..224 | panel pillarboxed in the 4:3 box; long list; keyboard words for prompts |
| Training's page, Training Options | `training_page.c` (page), `menu.c` group | 4:3 box | as above |
| Tournament setup, entrants, bracket | `tournament_page.c` | 4:3 box | as above; bracket of eight is cramped |
| Online pages, keyboard, rooms, lobby list, meeting | `online_pages.c`, `menu_online.c` | 4:3 box | as above, plus status text in the panel |
| Battle type (match rules) page | `match_page.c` (`port_MatchRulePage`) | 4:3 box over the select screen darkened twice | fine in itself; `<`/`>` beside the value only |
| Crew pick strip on the select grid | `match_page.c` (`CREW_PICK_Y 202`) | 4:3 box, foot | under the game's grid, fine at 4:3 only |
| Match lives / wins / crew left (the "match strip", in place of WINS 00) | `match_page.c` (`LIGHT_LEFT 72`, `LIGHT_RIGHT 568`, `LIGHT_Y 24`) | 4:3 box | **floats**: about 330 px in from each edge at 1920x1080 (`sheet-fight_stock.jpg`) |
| Score card after a fight, Crew report, result | `match_page.c` (`CARD_X 150`, `CREW_CARD_X 120`) | 4:3 box, centre | centred, so placed right; looks like a debug box |
| 2v2 band (each team's two, a pip each) | `match_page.c` (`DUO_BAND_Y 38`, `_CPU 58`) | 4:3 box | **floats** under a game clock that has gone to the edge |
| 2v2 head tags and targeters' numbers | `match_page.c` (`port_DuoTagPixels`) | the game's screen point of the head | follows the head; a boxed label; clipped to the 4:3 box, so a fighter in the wide bands loses his tag |
| Mods' weapons on the weapon select | `match_page.c` (`PICK_Y 214`) | 4:3 box | on the game's page: fine |
| Training input display | `training_page.c` (`COLUMN_X_1 10`, `COLUMN_W 104`) | 4:3 box | **floats** in from the edges |
| Training status line (recording, playing, frozen, slow) | `training_page.c` (`STATUS_Y`) | 4:3 box, foot | centred, so placed right; a plain box |
| Training hit areas | `training_page.c` | the game's screen points | follows the fighters; clipped to the 4:3 box |
| Stage select's kinds of stage, arenas page | `stage_page.c` | 4:3 box, over the game's page | on the game's page: fine |
| Pause's and after-fight's renamed rows | `top_page.c` (`port_PanelRowsPixels`) | the game's rows | fine: they are the game's panel |
| Replay theatre seek bar, keys | `sdl_theatre.c` (`BAR_X` = the panel's 63, `BAR_Y 205`) | 4:3 box | **floats** above the picture's foot, narrower than it |
| Photo mode (HUD hidden, free camera) | `sdl_theatre.c` | none drawn but the bar | no on-screen help at all |
| Netplay line (who, ping, rollback, delay; waits; the other left) | `sdl_net.c` (`port_DrawNetLine`) | window, top centre | a black bar of text across the top, over the game's HUD |
| Resync notice ("F5 or hold Select ...") | `sdl_net.c` | the same line | the same, in orange |
| A session's setting up, failure panel | `sdl_net.c` | window | a panel of its own style |
| Frame counter (F3) | `sdl_window.c` (`port_DrawCounter`) | picture corner | fine; a debug readout |
| F12 picture, F9 report | `sdl_window.c`, `sdl_report.c` | none | **nothing on screen**: only the log says it worked |
| Settings menu opened with the game stopped (F1 mid-fight, loads) | `sdl_window.c` (`port_ShowMenu`) | window, dimmed | the same page |
| Updates notice on the main menu | `top_page.c` (`port_UpdateNotice`) | 4:3 box | one more line style |
| First start's "making the mods from your disc" | `prepare.c` | window, its own renderer | its own look |
| The game's fight HUD (WINS, clock, team points, kill count) | game (`hud.c`) + `gl_draw.c` anchors | picture edges (remastered), console's place (original) | anchored: right; the kill count and team table stay 4:3, centred |
| The game's menus, select screens, pause panel, captions | game + `src/port/mods/ui` (sharp lettering, brushed titles) | 4:3, pillarboxed | right: the game's own pages stay 4:3 |

## 3. What released games do

The research, with sources. Where nothing could be found it says so.

**The fight HUD.**
- Street Fighter 6 has no 21:9 in a fight: it pillarboxes to 16:9 and
  keeps its HUD in that frame
  ([Sportskeeda](https://sportskeeda.com/gaming-tech/best-street-fighter-6-ultrawide-settings),
  [TechRadar](https://www.techradar.com/computing/monitors/i-love-my-ultrawide-display-but-im-sick-of-modders-having-to-fix-21-9-and-32-9-support-in-pc-games-why-dont-more-devs-include-it)).
- Guilty Gear Strive reportedly does the same; this comes from secondary
  sources only.
- Tekken 8 runs 21:9 but is reported to show bars at 32:9
  ([VideoGamer](https://www.videogamer.com/tech/does-tekken-8-support-ultrawide)).
- The norm is a fight framed for 16:9, with a HUD in a 16:9 safe frame.
- SF6's pause menu turns the upper and lower HUD off separately
  ([GGRecon](https://www.ggrecon.com/guides/street-fighter-6-photo/)),
  and Tekken 8 1.11 hides the whole UI with R3
  ([patch notes](https://bandainamcoent.com/news/tekken-8-patch-notes-v1-11)).
- Samurai Shodown (2019) has a HUD switch in training
  ([manual](https://www.snk-corp.co.jp/webmanual/samuraispirits/eng/gamemode5.php)),
  and its look is brush-painted after Japanese hand-drawn art
  ([Unreal interview](https://www.unrealengine.com/en-US/developer-interviews/unreal-engine-provided-robust-artistic-tools-that-empowered-snk-to-make-the-most-beautiful-samurai-shodown-yet)).
- SF6 added retro HUD skins (2025-12,
  [Push Square](https://www.pushsquare.com/news/2025/12/street-fighter-6s-new-battle-hud-setting-on-ps5-ps4-is-so-simple-yet-so-fun)):
  nostalgia is worth a setting.
- Ghost of Tsushima's team removed markers to keep the player "looking
  into the world, not at UI"
  ([GDC 2021](https://gdconf.com/news/see-how-ghost-tsushima’s-guiding-wind-came-life-gdc-2021)).
  That is Bushido Blade's philosophy too, and the reason to add nothing to
  a fight that a player does not need.

**Menus and prompts.**
- The PS5 made Cross confirm everywhere, Japan included
  ([GameSpot](https://www.gamespot.com/articles/sony-makes-a-big-ps5-change-in-japan-swapping-the-circle-and-x-buttons-functions/1100-6482928)).
  Confirm is the bottom face button, back the right one, and a swap is a
  setting.
- Steam Input gives each action's glyph for the pad in hand
  ([Steamworks](https://partner.steamgames.com/doc/api/isteaminput)).
  A prompt should show the pad's own button, never a sentence of key
  names.
- Microsoft's accessibility guideline 101 makes glyphs scale with the
  text ([XAG 101](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/101)).
- SF6 puts ranked and casual matchmaking in plain menus, searchable from
  training
  ([Infil](https://words.infil.net/w04-sf6review-p6.html)).
- Strive's 2021 avatar lobby was so disliked it delayed the launch
  ([PC Gamer](https://pcgamer.com/gorgeous-anime-fighter-guilty-gear-strive-delayed-due-to-reviled-lobby-system)),
  and by 1.48 it had added a menu-based ranked match and a wired or
  wireless icon
  ([patch notes](https://www.guiltygear.com/ggst/en/update/2559/)).
  Menus beat lobbies for players who want to fight.

**Training.**
- SF6's frame meter is a row of coloured cells: startup, active,
  recovery, and the advantage.
- Strive added frame data (total, active, advantage) in 1.46, 2025
  ([patch](https://www.guiltygear.com/ggst/en/upd-img/2472)), and frame
  counts in the input history.
- Tekken 8 shows "Frame Info", blue for plus and red for minus
  ([Prima](https://primagames.com/gaming/how-to-find-and-read-tekken-8-frame-data)).
- Fatal Fury: City of the Wolves documents the cleanest pause menu:
  seven tabs (Display, Parameters, Dummy, Recordings with five slots and
  their lengths, Reversals, Basic, Environment)
  ([manual](https://www.snk-corp.co.jp/webmanual/fatalfury-cotw/training/?lang=en-US)).
- Samurai Shodown has four slots and a random playback
  ([manual](https://www.snk-corp.co.jp/webmanual/samuraispirits/eng/gamemode5.php)).

**Online.**
- SF6 chooses the input delay by ping: 0 frames under 100 ms, 1 up to
  199 ms, 2 above
  ([Infil](https://words.infil.net/w04-sf6review-p5.html)).
- What players are shown of a connection is a quality mark (bars, or a
  wired or wireless icon). No source shows a live rollback count during
  a fight. Rollback and delay are numbers for a details view, not the
  HUD.

**Results.**
- Tekken 8 lets a player rematch straight from the result screen
  ([PC Gamer](https://www.pcgamer.com/games/fighting/tekken-8-has-finally-reinstated-the-time-honoured-tradition-of-deathmatching-your-foes-for-hours-on-end)).
- Since 2.02 it locks the buttons for a moment, so a press meant for the
  fight does not choose
  ([patch notes](https://www.bandainamcoent.com/news/tekken-8-patch-notes-v2-02)).

**Settings and preview.**
- Capcom Fighting Collection added a live preview of the screen while
  its filter and size change
  ([Xbox Wire](https://news.xbox.com/en-us/2022/09/26/update-for-capcom-fighting-collection-with-more-features-available-now/amp/)).
- Its PC graphics menu was still called "as meager as they come"
  ([PC Gamer](https://www.pcgamer.com/capcoms-treasure-trove-of-classic-fighting-games-deserves-much-better-graphics-options)).
- Cowabunga Collection and Atari 50 offer Original 4:3, Full and Stretch,
  with art borders for the bands
  ([Shacknews](https://www.shacknews.com/article/132060/tmnt-the-cowabunga-collection-review-turtles-across-the-ages)).

**Resolution independence.**
- Xbox's title-safe area is the inner 90% (1720 by 1000 at 1080p), its
  action-safe about 93%
  ([Xbox docs](https://devdocs.xbox.com/build/core-features/graphics/overviews/screen-areas)).
- Unreal scales by the shortest side, so a UI is authored at 1920 by 1080
  ([DPI scaling](https://dev.epicgames.com/documentation/en-us/unreal-engine/dpi-scaling-in-unreal-engine)),
  and has a SafeZone widget
  ([UMG safe zones](https://dev.epicgames.com/documentation/en-us/unreal-engine/umg-safe-zones-in-unreal-engine)).
- Unity's Canvas Scaler scales from a reference resolution and, for a
  landscape HUD across 4:3 to 21:9, matches height
  ([Canvas Scaler](https://docs.unity3d.com/2022.2/Documentation/Manual/script-CanvasScaler.html)).

**Type and motion.**
- XAG 101: text at least 26 px at 1080p on a TV (18 on a PC monitor),
  scalable to 200%, sentence case, and lines of at most 80 characters.
- 28 px is the 10-foot figure Amazon and an EA talk give
  ([Game Developer](https://gamedeveloper.com/design/legible-font-still-one-of-the-biggest-accessibility-issues-in-games)).
- Material's motion guidance: short, functional, never "so slow that
  users feel as though they're waiting"
  ([Material](https://m1.material.io/motion/duration-easing.html)).
- Atlassian uses 150 ms in and 200 ms out
  ([Atlassian](https://atlassian.design/foundations/motion/applying-motion)).

## 4. Principles

1. **The fight is the picture.** During a fight the screen shows the
   two fighters and almost nothing else, as the original did: who is
   who, the lives or wins of a match, and nothing that moves unless
   something happened. No bars, no meters, no boxes behind HUD text.
2. **Everything has an edge it belongs to.** Every element is anchored
   to a corner, an edge or the centre of a named frame (below), never
   placed at a number of the console's 640 units. The frame decides
   where it goes; the scale decides how big it is.
3. **One look, the game's.** The night-sky slate, the dull gold rows, the
   yellow pulsing cursor, the white chosen value, mincho letters with a
   dark shadow down and to the right. One panel, one set of colours, one
   type ramp, one prompt bar, defined once and used by every page.
4. **Show the pad in the hand.** Prompts are the buttons of the pad the
   player last pressed (PlayStation shapes, Xbox letters, Nintendo
   letters, or keycaps), drawn as glyphs at the size of the text beside
   them.
5. **Fast and calm.** A page appears in 120 ms and leaves in 100 ms, with
   a fade and a few pixels of rise, nothing that bounces. A press is
   answered on the frame it is read. The game's own sounds, no new ones.
6. **Modern function, no fluff.** Take what players use: a rematch from
   the result, frame data in training, pad glyphs, a live preview of
   picture settings, quality bars for a connection, HUD off, a UI size.
   Leave out what they do not: avatars, animated backgrounds behind
   every page, banners, currencies, tips over the fight.
7. **The game's own screens stay the game's.** Character select, the
   stage select, the pause panel, the story's captions and the main
   menu's backdrop are the console's 4:3 pages. They stay 4:3 and
   centred, with art in the bands. The port lays its words over them in
   their places, as it does now. Only what is the port's own follows the
   new layout.

## 5. The layout system

### The frames

Each picture the window shows has five rectangles, worked out once per
picture by one function (`port_UiFrame`, below) from the window's size,
the picture's place and three settings:

| Frame | What it is | Who is placed in it |
|---|---|---|
| **window** | the whole window | the dimming under a page; full-screen notices |
| **picture** | where the scene is (`port_PicturePlace`): 16:9 in a 21:9 window (pillarboxed), 16:9 letterboxed in a 4:3 or 5:4 window, 4:3 with `aspect = 4:3` or the original picture | the HUD's frames are made from it |
| **console** | the largest 4:3 box of the picture (today's `port_GetLookArea`) | the port's words laid over the game's own pages, at the game's places: main menu rows, stage pages, battle type page, the renamed pause rows, weapon picks, crew strip |
| **safe** | the picture inset by a margin of 48 reference pixels on every side, plus the `safe_area` share for a TV that crops its edges | the toast stack, the prompt bar of a HUD screen |
| **hud** | the safe frame, held to its centre 16:9 where the picture is wider (`hud_width = 16:9`, as built in), or all of the safe frame (`hud_width = full`) | the fight's marks: lives, wins, 2v2 rows, training's columns and strip, the replay bar, the net mark |
| **page** | the window inset by the margin (window, not picture: a page uses the letterbox bands) | the settings menu, online pages, rooms, stats, tournament, replays page |

Numbers at the six sizes the review shot, plus 4K
(`tmp/ui-review/uilayout.py` holds the arithmetic):

| Window | picture | hud | HUD scale | page scale |
|---|---|---|---|---|
| 1280x720 | 0,0 1280x720 | 32,32 1216x656 | 0.667 | 0.667 |
| 1920x1080 | 0,0 1920x1080 | 48,48 1824x984 | 1.000 | 1.000 |
| 2560x1440 | 0,0 2560x1440 | 64,64 2432x1312 | 1.333 | 1.333 |
| 3440x1440 (21:9 picture) | 0,0 3440x1440 | 504,64 2432x1312 | 1.333 | 1.333 |
| 1280x1024 | 0,152 1280x720 | 32,184 1216x656 | 0.667 | 0.889 |
| 640x480 | 0,60 640x360 | 16,76 608x328 | 0.333 | 0.444 |
| 3840x2160 | 0,0 3840x2160 | 96,96 3648x1968 | 2.000 | 2.000 |

At 21:9 the program today pillarboxes the 16:9 picture (columns 442 to
2997 of 3440 are scene). The `hud` frame is held to 16:9 either way, so
with a wider picture later (`aspect = 21:9`), the HUD stays where the
eyes are, which is what SF6 and Strive do. `hud_width = full` puts it at
the far edges for those who want it.

### Scale

The interface is designed at **1920 by 1080**; every size in this
document is in those reference pixels. A frame's scale is

```
scale = min(frame_h / 1080, frame_w / 1440) * ui_scale
```

That is by height, as Unreal's shortest side and Unity's match-height
do. Where the frame is narrower than 4:3 it goes by width, so nothing
falls off a 5:4 screen. The HUD scales with the **picture**, so it
grows and shrinks with the scene it marks. Pages scale with the
**window**, so a page on a 5:4 monitor uses its full height (0.889 at
1280x1024, not 0.667). `ui_scale` is a setting (75% to 150%, as built
100%).

Below a scale of 0.5 the type ramp's smallest sizes are held at 13 real
pixels, and a page drops its description line to keep its rows.

**Pixel snapping.** Every size and position is rounded to whole window
pixels after scaling (`port_UiPx`). Lines are at least one pixel. A
panel's 9-slice edges are drawn at whole pixels. Text is drawn at its
own pixel size by stb_truetype, as now, with its baseline on a whole
pixel. Nothing is drawn at a reference size and then scaled as a
picture: that is what makes today's 5x7 counter and the console's
lettering soft.

**Anchors.** A box is placed by an anchor of a frame (nine: the corners,
the edges' middles and the centre), an inward offset and its size, all
in reference pixels: `port_UiPlace(&frame->hud, PORT_UI_TOP_LEFT, dx, dy,
w, h)`. Elements that follow a point of the scene (head tags, hit areas,
the target mark) are given in the game's screen units and turned into
picture pixels by one function that knows the wide picture's band
(`port_UiFromGame`). They are not clipped to the console box, so a
fighter in the band keeps his tag.

### Drawing

Every element still draws into pixels of its own at the window's
resolution and is laid over the picture through the card or SDL, as
`port_DrawOverlay` does now. What changes is the box it is given:
`port_DrawOverlay` takes a `PortUiBox` (the frame and the box in window
pixels) in place of the 4:3 area, and the element draws in window pixels
from a `PortUiFrame` instead of in 640 by 240 units.

Shared drawing, in one file (`ui_draw.c`):

- `port_UiPanel(canvas, box, kind)`: the one panel, drawn as a 9-slice
  at whole pixels. Kinds: page, card, strip, toast.
- `port_UiText(canvas, x, baseline, text, PortUiType)`: the type ramp
  over `font.c`.
- `port_UiGlyph(canvas, x, y, action, pad)`: a button glyph.
- `port_UiPrompts(canvas, box, items)`: the prompt bar.
- `port_UiRule(canvas, x0, x1, y)`: the game's title rule.

## 6. The visual language

### Colours

The game's own colours, named once in `ui_style.h`, replace the copies in
`match_page.c`, `training_page.c`, `sdl_net.c`, `stage_page.c` and
`menu.h`.

| Token | Value | Use |
|---|---|---|
| `INK` | 10, 12, 20 | shadows, the darkening under a page (at 0xD0) |
| `PANEL` | 18, 20, 34 at 77% | a panel's wash: the game's slate (76, 76, 108 at 50%) darkened so text over a bright stage is legible |
| `GOLD_LINE` | 214, 186, 112 at 60% | a panel's inner hairline and corner ticks; rules |
| `ROW` | 174, 174, 74 | a row not under the cursor (the game's) |
| `CURSOR` | 255, 255, 49 pulsing (`MENU_PULSE`) | the row under the cursor (the game's) |
| `WHITE` | 246, 244, 238 | titles, chosen values, the HUD's names |
| `GREY` | 172, 172, 180 | help, prompts' words |
| `DIM` | 120, 122, 138 | what cannot be chosen, the built-in value |
| `SIDE_1`, `SIDE_2` | 232, 160, 90 and 122, 180, 240 | the two sides, as now (orange, light blue) |
| `SEAL` | 178, 46, 38 | the one accent: recording, a lost connection, a warning. Never more than one on screen |
| `GOOD`, `WARN` | 140, 216, 140 and 240, 168, 72 | a connection's bars, a plus frame / a minus frame |

### Type

One family, Shippori Mincho, three weights as now, and this ramp (in
reference pixels, the letter's full height as `font.c` measures it):

| Style | Face | Size | Use |
|---|---|---|---|
| Display | ExtraBold | 64 | a page's title over the game's backdrop |
| Title | ExtraBold | 46 | a card's headline ("Kannuki takes the fight") |
| Heading | Bold | 36 | a group's name, a panel's header |
| Body | Bold | 30 | rows of a menu |
| Text | Regular | 30 | a description, a paragraph |
| Small | Regular | 26 | prompts, notes, a toast, values in a list's second line |
| HUD | Bold / ExtraBold | 26 | names, "1P", the net mark; the smallest anything is drawn |

26 is XAG's minimum for a TV at 1080p, and `ui_scale` takes it to 200%.
Sentence case everywhere. The game's own capitals ("MAIN MENU") are kept
where they stand in for its lettering. All text has the shadow down and
right (1/14 of its size). A HUD text over the scene also has an edge of
1/12 of its size in `INK` at 60%, so it reads over a bright floor without
a box.

### Panels

One panel (`port_UiPanel`), drawn as a 9-slice:

- the wash;
- a soft shadow, 10 px blurred, 6 and 8 px down and right;
- a gold hairline inset 5 px;
- L-shaped corner ticks 18 px long.

The ticks echo the game's own pause panel, whose corners have small gold
studs. The corners are not rounded: the game's panels are square. A
HUD strip uses the same panel at 60% wash with no shadow. There are no
other boxes: today's black net bar, the training status box and the
match card's box become this panel.

### Focus

The row under the cursor:

- is drawn in the game's pulsing yellow;
- has a band of white at 9% behind it, across the panel or column;
- has a gold bar 5 px wide at its left.

A row's value shows ◂ ▸ beside it only when that row has the cursor.
Nothing else moves. A list longer than its panel scrolls with the cursor
kept three rows from either end, with a fading edge rather than "more
below".

### Button prompts

- **Glyph sets.** PlayStation (the four shapes in their colours, L1 R1
  L2 R2 Start Select), Xbox (A B X Y in colour, LB RB LT RT Menu View),
  Nintendo (B A Y X by place, letters in grey), and keyboard (keycaps
  with the bound key's name, from the layout).
- **The pad's own.** The set follows the last device pressed:
  `SDL_GameControllerGetType` for a controller, the keyboard after a key.
  The `prompts` setting (`auto`, as built, or one set) holds one.
- **The actions behind them.** They are the game's: confirm (Cross /
  A), back (Triangle, which the game uses, and Circle / B), alternate
  (Square / X), more (the game's Select / View, or Start / Menu to
  close). A glyph names the action's button through the layout, so a
  rebound pad shows its own button.
- **The bar.** Prompts sit in one bar on the bottom edge of a page's
  panel, right-aligned, glyph then word ("Ⓐ Choose  Ⓑ Back  Ⓧ Default
  Ⓨ Close"). On a HUD screen (theatre, training) the bar is in the strip
  at the foot of the `hud` frame.
- **The atlas.** Glyphs are drawn by a tool into an atlas at 4 sizes
  (`tools/port_glyphs.py` → `src/port/window/glyphs.c`), as the fonts
  are, and picked by size.

### Motion and sound

- A page fades in over 120 ms (8 blanks at 60, today's
  `PORT_LOOK_FADE_FRAMES`, kept) and rises 6 reference px.
- A page leaves over 100 ms.
- A toast slides 12 px in from its edge over 150 ms and fades out over
  200 ms after 3 s.
- The cursor's pulse is the game's.
- Nothing animates during a fight but a toast and the net mark's colour.
- Sounds stay the game's own three (cursor, confirm, cancel) through
  `port_PageSound`; a toast is silent.

## 7. The screens

Each with what is wrong today, the design, and the mockup (in
`tmp/ui-review/mockups/`).

### 7.1 The fight HUD

Today: the match strip's dots and "1P"/"2P" in the 4:3 box, 330 px in
from the edges at 1080p, over the scene with no shadow
(`sheet-fight_stock.jpg`).

Design (`mock-hud_*.jpg`):

- **Top left of `hud`:** "1P" in its side's colour (HUD style,
  ExtraBold), then the fighter's name in white.
- **Under it** the match: Stock as lives (filled pips, 18 px, 26 apart,
  hollow once lost); First to N as N pips filled by wins; Crew as the
  crew's fighters left, the current one a ring.
- **Top right:** the mirror of it.
- **Nothing else.** Where the match has no rule (a single fight) there
  are no pips; the game's own WINS counters stay as the game anchors
  them.
- **Where the game's WINS or clock is drawn**, the port's marks go under
  it on the same edge, with the game's anchor margin, so the two line
  up.
- **The kill count, the team battle table and the game's captions** stay
  the game's, 4:3 and centred.
- **HUD off:** `hud = on | off`. Photo mode's "HUD hidden" already
  hides both the game's HUD and the port's.

### 7.2 Two on two

Today: a second band of "1P ● CPU ●" in the 4:3 box, a boxed tag over
every head, and the targeters' numbers in it (`sheet-duo.jpg`).

Design (`mock-hud2v2_*.jpg`):

- Each side's corner gets a second, smaller line: the partner's tag and
  name ("CPU Tatsumi"), dimmed to `DIM` when he falls.
- Over each head, the tag is just "1P" (or "CPU") in the side's colour
  with an edge, no box. It is fixed in size and fades out after 2 s of
  the fight, coming back for a second whenever targets change.
- The **target mark** is a small down-pointing chevron in the targeter's
  colour over the enemy he has. It is drawn only for this PC's players
  (online, only your own target), always.
- It is placed by `port_UiFromGame` from the head's screen point, so a
  fighter in the wide band keeps it.
- The game's 時間 clock box is the game's; giving it the sharp `ui`
  mod's treatment is ROADMAP 11's (a texture), not this design's.

### 7.3 After a fight: the score card, the Crew report, the result

Today: a box in the 4:3 box with the score.

Design (`mock-result_*.jpg`): one card in the panel, centred in `hud`
above the middle.

- A small header names the rule ("Stock · three lives").
- A Title line: "Kannuki takes the fight", or for the match "Kannuki
  wins the match".
- Under it, each side's fighter and their pips, side by side.
- For Crew, each crew's names, struck through as they fall (as now).
- The prompt bar: "Ⓐ Next fight", or at the match's end "Ⓐ Rematch
  Ⓧ Character select Ⓑ Main menu".
- Its buttons take nothing for the first 20 blanks, as Tekken 8 does, so
  a press meant for the fight does not choose.
- **Rematch** keeps both fighters and weapons and goes straight to the
  stage's loading, as today's Cross on the stage select does.

### 7.4 Training

Today: input columns 10 units in from the 4:3 box, a status box at its
foot, and no frame data.

Design (`mock-training_*.jpg`):

- **Input history:** two columns at `hud`'s left and right edges, from
  110 px down (under the HUD's names).
  - A line is the frames held, right-aligned in grey, then the
    direction as an arrow, then the buttons as the pad's glyphs at Small
    size (today's PlayStation shapes in their colours, or the pad in
    hand).
  - The newest line is on top; lines fade with age; at most twelve.
- **The state strip:** a HUD strip at the bottom centre of `hud`. The
  seal-red dot and REC while recording, PLAY while playing, the slot and
  the time, the dummy's mode, the speed. It shows only when something is
  on, and is gone otherwise.
- **Frame data (new, later):**
  - one line under player one's column: the last blow's advantage on
    guard or on hit ("+4 on guard"), in `GOOD` or `WARN`;
  - with `training_frames = meter`, a meter of cells across the foot
    above the strip, as SF6's, from the frames the game's step already
    counts.
  - Bushido Blade has no health and one-blow kills, so the value is in
    startup and recovery, not damage; it is the one modern training
    feature worth adding.
- **The training menu** keeps today's groups but takes the page layout
  of 7.6, with SNK's order for the tabs: Display (inputs, hit areas,
  frame data, HUD), Dummy, Recording (slots with their lengths in
  frames, random), Speed, Position.

### 7.5 The pause and the window's pages over a fight

Today: the window's page draws its own translucent panel over the game's
pause panel, whose words show through it (`sheet-menu_over_pause.jpg`).

Design:

- Over the pause, the game's pause panel is not drawn while a page is
  up. The game already leaves out the main menu's rows when covered
  (`g_port_top_menu.covered`); the pause gets the same flag.
- The page's wash is opaque enough (77%) that nothing reads through it.
- The pause itself is the game's; its renamed rows are kept as they are.

### 7.6 The settings menu and every page like it

Today: a single list of groups in one 4:3 panel, every row "...", a
description line, and a sentence of keys (`sheet-settings.jpg`).

Design (`mock-settings*_*.jpg`), a page in the `page` frame:

- **Title** top left ("Options", Display style) over the game's backdrop,
  and the group's name top right in gold.
- **One panel, two columns.** On the left the groups (The game, Display,
  Remastered picture, Sound, Controls, Training, Online, Mods, Replays,
  Stats, About). On the right the rows of the group under the cursor,
  with their values right-aligned. Left and right on a group move
  between the columns; L1 and R1 change group from anywhere.
- **The description** sits in a fixed box at the panel's foot: what the
  row does, and its built-in value in `DIM` ("Built in: 100%"). The
  version moves to About.
- **The prompt bar** is under the panel.
- **Live preview:** a picture setting that takes effect at once
  (`PORT_TAKES_NOW`) is applied while the cursor is on its value, with
  the game's picture behind the page. A picture row lightens the wash to
  45% so the change shows, as Capcom Fighting Collection's filter page
  does.
- **The panel's size** is at most 1500 by 820 reference, centred in
  `page`, so at 21:9 it is a centred panel, not stretched.
- **Pages of the same layout:** Online (the online pages' rows), Rooms
  (the list in the right column, a room's details in the description
  box), Stats (lists in the right column), Tournament setup, Replays
  (two-line rows), Controls (each button a row with its glyph and key).

**The tournament bracket** is its own picture
(`sheet-bracket00.jpg`). Today a bracket of four uses about a fifth of
its panel, the names are Small type in boxes 120 px wide, and the next
match is a mustard block. Design:
- the bracket fills the panel's upper two thirds, with columns as wide
  as the longest name allows;
- names in Body type, each match a pair of rows in a thin gold frame
  joined by gold rules to the next round;
- the next match is drawn with the cursor's band and gold bar;
- the winner of a match is in white and the loser struck through in
  `DIM`;
- the champion's place is a seal-red frame;
- under the bracket, the two rows ("Play the next match", "Leave") and
  the prompt bar.

### 7.7 Online: rooms, lobby, the connection in a fight

Today: the online pages in the panel; a fight's netplay line is a black
bar of text across the window's top centre.

Design:

- **Rooms and the lobby list** take 7.6's layout. A room is a row: its
  name, players (2/4), rule, the host's ping as four bars, and a lock if
  it has a password. A room's own page shows the players' list, each
  with their bars, and Ready.
- **In a fight, the net mark:** a small mark at the top centre of `hud`.
  - It shows four bars in `GOOD` (three or four) or `WARN` (two) or
    `SEAL` (one), "1P" and the ping in Small.
  - The delay and rollback show only while Select (View) is held, or
    always with `net_details = on`.
  - Waits, a resync, the other player leaving: the mark becomes a
    one-line toast at the top centre ("Waiting for the other player
    2.4 s"; "Out of step: hold Select to resync"), in `WARN`, until it
    clears.
- **Delay:** the setting stays; its row says what SF6's rule would pick
  for the measured ping.

### 7.8 Toasts and notices

There is no toast today. One stack, `ui_toast.c`:

- at the bottom right of `safe`, newest at the bottom, at most three;
- each a strip of one line with an icon glyph;
- 3 s, then 200 ms out.

Used for:

- F12 ("Picture kept: screenshots/…");
- F9 ("Report kept: logs/report-…");
- a controller plugged in or pulled out ("Player 2: Xbox controller");
- settings written;
- an update ready (today's main menu line).

Online notices stay at the top centre (7.7). Nothing shows during a
fight but connection notices and F12/F9.

### 7.9 The replay theatre and photo mode

Today: a seek bar in the 4:3 box 35 units above its foot, as wide as the
pages' panel; photo mode has no help on screen.

Design (`mock-theatre_*.jpg`): a strip along the foot of `hud`, as wide
as it.

- The time played on the left and the length on the right, the track
  between them in gold up to the head.
- The kept keys as small paper triangles.
- The prompt bar inside the strip: Pause, Free camera, Hide HUD, Leave.
- The strip hides after 2.5 s without input (as `BAR_MOUSE_MS` does
  now).
- Photo mode shows the same strip with its own prompts (Move, Turn,
  Time of day, Still, Hide all) and hides it with the HUD.

### 7.10 The main menu, character select, stage select, battle type

These are the game's own pages, kept 4:3 and centred as principle 7
says. The port's words over them stay in the `console` frame, at the
game's places.

- **Their prompts** become a bar of glyphs under the game's page, at the
  foot of `page` and not of the 4:3 box: the battle type page's keys,
  the stage pages' Square / L1 R1 / L2 R2 / Select.
- **The battle type page** takes the focus style of 6 (◂ ▸ on the
  cursor's value only, as now). Its panel is the opaque one, sized to
  its rows instead of the whole wide panel.
- **In a squarer window** the game's 4:3 pages are placed in the window
  (the largest 4:3 it holds), not in the 16:9 picture. At 1280 by 1024
  that is 1280 by 960, not 960 by 720. The fight's picture stays 16:9
  letterboxed. That is `port_PicturePlace`'s choice for screens that are
  not a fight, in chunk 8.
- **The bands beside the game's 4:3 menus** show the game's backdrop
  carried out: the night sky, its clouds and the moon, drawn wide by
  `gl_sky`'s night where the remastered picture is on. Where the
  original picture is on, plain ink.
- **The main menu** is being restructured by another agent
  (Singleplayer, Multiplayer, Options); this design does not change its
  rows.

### 7.11 Loading and the first start

- **The first start's progress** (`prepare.c`) gets the panel, a gold
  progress rule and the prompt "Ⓑ Skip". It cannot use `ui_draw.c`'s
  window functions (it runs before the window's renderer), so it calls
  the same drawing into pixels.
- **The game's loading pictures** stay the game's.

## 8. The plan

**Built so far.** Chunk 1, the layout core (2026-12-01):
`src/port/window/ui_layout.c` and `ui_layout.h` (the six frames, the
two scales as 16.16 fixed point, `port_UiPx`, `port_UiPlace`,
`port_UiFromGame`), held by `tests/port/ui_layout.c` to the table of 5
and more; the settings `ui_scale`, `safe_area`, `hud_width` (16:9 as
built), `hud` and `prompts` in `rebushido.cfg` (not in the settings menu
until a chunk makes each do something); `port_UiFrameNow` in
`sdl_window.c`, whose console frame is `port_GetLookArea`'s box, so
nothing has moved; `--ui-boxes FILE`, which writes each picture's frames
and every overlay's box (all in the console frame until their chunks);
and `tools/port_ui_shots.py`.

Chunk 2, style and drawing (2026-12-01): `ui_style.h` (the colours,
the ramp, the panel's and the focus's measures, the buttons'
colours); `ui_draw.c` (`port_UiText` by the ramp with its shadow and
the HUD's edge, `port_UiPanel`, `port_UiRule`, `port_UiFocus`,
`port_UiGlyph`, `port_UiPrompts`); the buttons of each set and the
set shown (`port_UiPromptSet`, `port_UiGlyphOf` in `ui_layout.c`,
held by `tests/port/ui_layout.c`); the last device pressed, told from
SDL's controller types at the top of the event reader, whatever takes
the event; and `--ui-test-page`, every piece over the game in the page
frame (`port_ui_shots.py test_page`). The buttons are drawn as shapes
from their distance to each pixel, at the window's own size, rather
than from an atlas at four sizes: no tool or table to keep, and sharp
at every size. Back is the game's Triangle on PlayStation and the
right face button on the others (one table in `ui_layout.c`).

Chunk 3, the fight HUD, two on two and the card (2026-12-01):
`match_page.c` draws a match's marks at the `hud` frame's two top
corners (versus the CPU under the game's count of opponents): the
side's tag in its colour and the fighter's name, the pips under,
hollow once lost; two on two's partners on a line under them (both of
each team with no match), dimmed when fallen; a tag over each head with
no box, and a chevron in the targeter's colour for each player who has
him, placed by `port_UiFromGame` (a head in the band keeps it); and the
score card as one panel above the middle of `hud` (the rule and fight,
the title line, each side's tag, name and pips, the wounds, the prompt).
`hud = off` (the settings menu's Fight marks) hides the marks, band and
tags. Still to do of 7.1 to 7.3: the tags' fade after two seconds, a
partner's name on the band, the Crew card in the new look, and the
result's Rematch / Character select / Main menu (the card's twenty
blanks before a press counts are the match's own already).

Chunk 4, training, first part (2026-12-01): the input columns at the
`hud` frame's left and right edges, 110 reference pixels down (under
the game's count of wins, which they now line up with), and the line
of what training does at the frame's foot in the middle; drawn as
before, only placed (`port_TrainingPlace`). Still to do: the columns'
buttons as the pad in hand's glyphs, lines fading with age, the strip
in the new look, frame data (4b).

Chunk 6, the connection, first part (2026-12-01): the netplay line is
now the mark at the top middle of `hud`: four bars of the ping's
quality (`GOOD` at three or four, `WARN` at two, `SEAL` at one: past
60, 100 and 160 ms), the player's tag in his side's colour and the ping
in a strip; a wait, a resync, a leaving or a replay's line is one line
of words in the same strip, in `WARN`. Still to do: the delay and
rollback while Select is held, the toasts (`ui_toast.c`).

Chunk 7, the theatre's bar (2026-12-01): a strip along the foot of
`hud`, as wide as it, drawn in its own pixels of the window's size: the
time on show and the length either side of the track, the part played
in gold, the clip in the cursor's yellow with white ends, the camera's
keys as small triangles under it, the frame on show pulsing.
`tools/port_theatre.py` passes whole (its `bar` case reads the new
place from the log). Still to do: the prompt bar in the strip, photo
mode's own prompts.

Chunk 5, the settings page (2026-12-01): the menu (`menu.c`) is drawn
in the page frame in the one look (`port_MenuDrawUi`, given its pixels
by `sdl_menu.c` at a change, as before): the title, "Options", over the
panel at its left and the group's name at its right in gold; the panel
at most 1500 by 820, centred; on the left the first page's rows, on the
right the group under the cursor's settings (on the first page, quieter,
as they are), or the page a row opened, which takes the focus; a page
opened by itself (Online Play, Training Options, the tournament's setup)
alone in the panel. The cursor's row has the band and gold bar and its
value's pointers; a list longer than its column keeps the cursor three
rows from either end and fades the rows at an edge with more beyond.
The description box at the panel's foot: what the row does in two lines
at most, then a note or "Built in: ..." in `DIM`, the version on the
first page (there is no About group). The prompts under the panel name
the menu's own keys on the keyboard (Enter, Esc, Del, F1, PgUp, PgDn).
Right goes into a row's page, Left on a row with no value comes back;
L1 / R1 (Page Up / Down) change group from anywhere; Square (Delete)
puts a setting back to its built-in value. A picture setting under the
cursor (by name, `g_menu_preview_settings`) lightens the wash to 45% and
the darkening under the page. Over ReBushido's main menu the game draws
its Option Menu's backdrop alone under the page, not its wide panel
(`PORT_TOP_COVER_OWN_PANEL`, taken in with the input as the cover was);
the online pages and the bracket keep it. `prompts` is now in the menu
(Controls).
`port_ui_shots.py` has the scenarios `settings`, `settings_group`,
`settings_preview`, `settings_buttons`, `settings_replays`,
`settings_stats` and `settings_ps`. Still to do: 5b (the online pages,
rooms, the tournament's bracket in the new look; the bracket is still
the 4:3 page), a button's glyph on its Controls row, and the pause's
panel under the page (chunk 8).

Chunk 8, first part, the pause's cover (2026-12-01): a page with a
panel of its own (the settings menu) over the fight's pause asks the game
to leave out the pause's panel (`hud_DrawPanel` returns at once under
`RB_PORT`), through the top menu's cover (`PORT_TOP_COVER_OWN_PANEL`),
which the game takes in with its input and a replay keeps; not in a
session's fight. The picture is still darkened under the page.

Chunk 8, second part (2026-12-01): the battle type page (`match_page.c`)
in the one look, in the page frame of a canvas the window's size: the
select screen darkened, "Battle type" over a panel sized to its rows,
the rows by `port_UiRow` (the focus's band, the value between pointers
on the cursor's row), the words under a rule, the prompts under the
panel in the pad's own glyphs (the game's keys on a keyboard). On the
game's menus (`is_menus`) the remastered picture is the console's 4:3
alone, its margins left out (`port_GlShowPicture`'s `is_middle`), so
that in a window squarer than 16:9 the game's pages are the largest 4:3
it holds (1280 by 960 at 1280 by 1024, was 960 by 720); the fight keeps
its shape. Since: the stage pages' panel is the one look's strip and its
keys the prompt bars' glyphs in the pad or keyboard in hand
(`port_UiGlyph`; a key's side word kept short on a cap, R Shift).
The bands' night sky (7.10), first part: where the remastered picture
is on, each band carries the game's backdrop out from its edge (the
edge's colour row by row, smoothed and going into the night's dark over
the band) with small still stars where the sky is dark
(`g_gl_band_fragment_text`, `port_GlShowBands`); the original picture's
bands stay plain. Second part: past the edge the band is `gl_sky`'s own
night (`port_GlSkyMenuPicture`): its clouds lit by a moon up and to the
right, its stars and Milky Way, the horizon low, from a fixed eye looking
a little up, the backdrop's deep blue as the distance; the moon's disc is
left out (the backdrop has its own). It is drawn once for a window's
size, all its quarters marched at once, and a fight's sky starts its
clouds afresh after it; the renderer's and the stages' provers are
unchanged by it.

Chunk 9, the first start (2026-12-01): `prepare.c` draws its screen
with `ui_draw.c` into its own pixels (960 by 540, the interface at 150%):
the title and the mod's number, a panel with the mod's name, what the
tool is doing, a gold rule of how far it has come with the per cent and
the time, why it is made, and under the panel "Skip" in the buttons of
the pad last pressed (its events go through `port_UiNoteEvent`).
`--prepare-picture FILE` draws it with a made-up state and ends.

The toasts (7.8, 2026-12-01): `ui_toast.c`, one stack at the bottom
right of `safe`, newest at the bottom, three at most, each a strip of
one line with a gold mark, sliding 12 px in over 150 ms, 3 s, then out
over 200 ms (SDL's clock). Said by F12 ("Picture kept: screenshots/..."),
F9 ("Report kept: ..."), a controller plugged in or pulled out, and the
settings menu's file written; the last two not over a fight.
`--toast-at N` says two at blank N (`port_ui_shots.py toasts`). An
update downloaded and ready, or a download that failed, is said once as
the updater's status turns to it (`port_ToastWatchUpdate`). The
connection's waits, a resync and a leaving are the net mark's one line
at the top centre of `hud` in `WARN` until they clear (`sdl_net.c`,
`port_NetWords`), as 7.7 asks: not toasts of this stack.

The open bits, first pass (2026-12-01): two on two's band names each
partner after his tag ("CPU Tatsumi", dimmed when he falls; the roster
in `PortDuoShown`); the tags' words over the heads fade out after 2 s of
the fight and come back for a second when the targets change, the
chevrons staying (SDL's clock). Training's input columns fade their
older lines (whole for the newest four, to 30% at the twelfth), and show
the face buttons in the look of the pad in hand (Xbox's and Nintendo's
letters by place, `port_UiFaceButton`); its strip at the foot is the
HUD strip with a gold line, REC by a seal-red dot, PLAY, the dummy and
the speed, and is gone when nothing is on. The net mark shows the delay
and the rollback while Select is held, or always with `net_details = on`.
The theatre's strip has its prompts over the track (Pause, Free camera,
Hide HUD, Leave; three more actions for them: Circle as such and the
two sticks), and photo mode has a strip of its own keys at the foot of
`hud`. Since: the Crew card in the one look's panel with a gold rule
(`port_ui_shots.py card_crew`), the toasts (below), and the result of a
match of versus on one PC: Cross Rematch (the same fighters, weapons and stage, the
match afresh, no select screen), Square Character select, Triangle Main
menu, the stage select as before if left to time out
(`port_MatchHasChoices`; `port_match.py` vs_rematch, vs_characters,
vs_main_menu). Still open: frame data (4b).

Chunk 5b, first part (2026-12-01): every page still drawn in the
game's 4:3 (the online pages, the tournament's setup and bracket) has
the one look's panel where the game's wide panel was (`port_LookPanel`
over a canvas of the look's pixels), its title in the display style at
the panel's left over it, and on the online pages the focus's band and
gold bar on the cursor's row (`port_LookFocus`); over ReBushido's main
menu the game draws its backdrop alone under any page
(`PORT_TOP_COVER_OWN_PANEL`). `port_ui_shots.py` has `online` and
`online_rooms`. The rooms' list: a padlock after a locked room's name
and its host's ping as four bars at the row's end, in the net mark's
colours and steps (`port_NetBars`). Their keys are a prompt bar under the
panel in the pad's or the keyboard's glyphs (`port_LookPrompts`; the
keyboard page's Type, Delete, a/A, Done and Leave in place of its
sentence), and the setup code sits over the panel's right
(`port_ui_shots.py online_keyboard`). The rooms' page is two columns, as
7.6 lays a page out: the list on the left (name, lock, bars), the room
under the cursor told on the right (its host, players, ping, how long
open, its password, why it cannot be joined), a faint line between.
The online pages are laid in the `page` frame, as the settings page is:
their places of the game spread across the frame's width and their
letters as tall as its height (`port_PagePixels`, `port_PageFrame`), so
the panel is the settings panel's width on a wide window.

Each chunk below is a branch of its own, and names the files it owns.
Where two chunks touch the same file it says which goes first. Every
chunk is proved headless:

- **Picture tests.** A tool, `tools/port_ui_shots.py` (chunk 1, from
  this review's `tmp/ui-review/shoot.py`), shoots a scenario at the six
  sizes on the card and writes a contact sheet for the owner.
- **Box checks.** With `--ui-boxes FILE` the window writes every element
  it laid this picture: its name, frame, anchor and box in window
  pixels. The tool holds them to the spec at each size: inside its
  frame; its distance from its anchored edge equal to the spec's,
  scaled, to the pixel; no two overlapping; nothing smaller than the
  smallest type.
- **Host tests** of the arithmetic (`tests/port/ui_layout.c`): the
  frames, the scale and the anchors at the seven sizes of 5, worked out
  by hand.
- **What stays the same.** None of this is in the game's video memory
  or state. The play tests (`port_picture` holds video memory, not the
  window), `port_menus_test.py`, port-rollback and the provers stay as
  they are and must pass unchanged.

| # | Chunk | Owns | Needs | Proved by |
|---|---|---|---|---|
| 1 | **The layout core**: `PortUiFrame`, scale, anchors, `port_UiPx`, `port_UiFromGame`; the settings `ui_scale`, `safe_area`, `hud_width`, `hud`, `prompts`; `--ui-boxes`; `tools/port_ui_shots.py` | new `src/port/window/ui_layout.c`, `ui_layout.h`, `tests/port/ui_layout.c`, `tools/port_ui_shots.py`; entries in `settings_list.h`; `port_DrawOverlay` and `port_GetLookArea` in `sdl_window.c` (a `PortUiBox` passed through; the old area kept as the `console` frame, so no element moves yet) | nothing; **first** | host tests at seven sizes; `tests/run.py --rebushido port/settings`; a run at the six sizes whose pictures equal today's (nothing moved) |
| 2 | **Style and drawing**: `ui_style.h` (the tokens), `ui_draw.c` (panel 9-slice, text by the ramp, rule, prompts), glyph atlas and pad detection | new `ui_style.h`, `ui_draw.c`, `glyphs.c`, `tools/port_glyphs.py`; `font.c` (sizes by the ramp); the last-device tracking in `sdl_window.c`'s event reader (one function) | 1 | a test page drawn at the six sizes (`--ui-test-page`), its boxes checked; host test of the glyph choice per controller type |
| 3 | **Fight HUD and 2v2** (7.1, 7.2, 7.3) | `match_page.c` (the light, duo band and tags, cards) | 1, 2; after the 2v2 targeting agent (R2) merges, as it may touch the tags' data | box checks: the marks at `hud`'s corners at all sizes, 21:9 inside the 16:9 HUD; `port_match.py`, `port_duo.py` unchanged; pictures of stock, first-to, crew, 2v2, the cards |
| 4 | **Training overlays** (7.4; frame data a later chunk 4b) | `training_page.c`; `src/port/training.c` only for 4b's numbers (state: port-rollback) | 1, 2; after the training-speed agent merges (`training.c`, the strip's speed) | box checks; `port_training.py`; pictures with recording, playback, slow |
| 5 | **Pages** (7.6; then 7.7's lists): the two-column page, descriptions, prompts, preview | `page_look.c`, `menu.c`, `menu.h`, `sdl_menu.c`, `choices.c` (group order); then `online_pages.c`, `menu_online.c`, `menu_stats.c`, `menu_replays.c`, `tournament_page.c` as 5b | 1, 2; **after the main menu agent** (Singleplayer / Multiplayer / Options) and the menus' audio-stutter agent merge, both of which touch `sdl_menu.c` / `menu.c` | `port_menus_test.py` (sounds, beside the game) unchanged; `tests/port/settings.c`; pictures of every group and page at the six sizes; box checks (nothing outside `page`, no row cut) |
| 6 | **Net mark and toasts** (7.7's fight part, 7.8) | `sdl_net.c` (the line becomes the mark), new `ui_toast.c`; the F12/F9 hooks in `sdl_window.c`, `sdl_report.c` (one call each) | 1, 2 | `port-net` and the lobby test unchanged; pictures from a local session (`--host`/`--join` on one PC) and `--report-at`; box checks |
| 7 | **Theatre and photo mode** (7.9) | `sdl_theatre.c` (bar), `theatre_path.c` if the keys' marks move | 1, 2 | `tools/port_theatre.py` (its `bar`, `click`, `drag` cases hold the new geometry); pictures |
| 8 | **The game's pages' bands and prompts** (7.10), the pause cover (7.5) | `top_page.c`, `stage_page.c`, `match_page.c`'s rule page (after 3), `src/port/top_menu.c` and the game's `hud_DrawPanel` (`hud.c`, under `RB_PORT`) for the pause's covered flag; the band's sky in `gl_sky.c` | 1, 2; after 3 and 5; the band's art after the picture-flicker agent, and with the movie-aspect agent's fullscreen work in mind (`gl_movie.c` stays theirs) | `port_menus_test.py`; port-rollback (the flag is the window's, `OUTSIDE_STATE`); pictures |
| 9 | **First start** (7.11) | `prepare.c` | 2 | a `--prepare-only` run's pictures |

What can run at once: 1 alone; then 2; then 3, 4, 6, 7 and 9 side by
side (their files do not meet); 5 when the main menu and audio agents
have merged; 8 last. Chunks 3 to 9 each delete their file's own colour
and position constants, so `tools/lint.py`'s counts can only go down.

**What other agents are changing now** (2026-11-30), and how the plan
goes round them:

- **The main menu becomes Singleplayer / Multiplayer / Options**
  (`top_menu.c`, `top_page.c`, `menu_pages.c`, `sdl_menu.c`). Chunk 5
  and 8 wait for it.
- **2v2's targeting and R2** (`duo.c`, perhaps `match_page.c`'s tags).
  Chunk 3 waits for it.
- **Training's speed and performance** (`training.c`, the guard's look
  ahead). Chunk 4 waits.
- **The menus' audio stutter** (`sdl_menu.c`, `page_look.c`'s per-blank
  drawing perhaps). Chunk 5 waits. Note: chunk 5 must keep each page's
  drawing cheap; redraw only on change, as the stage pages do.
- **Picture flicker** (`gl_edge.c`, `gl_draw.c`). No chunk touches the
  renderer but 8's band art, which waits.
- **The movie's aspect in fullscreen** (`gl_movie.c`). Not touched.

**Owner's choices this design asks for** (each has a default that is
built, so nothing waits on them):

1. `hud_width` built in as 16:9 (the HUD in the middle 16:9 of a 21:9
   picture) or `full`.
2. Frame data in training (4b): worth it for Bushido Blade?
3. The pause's page covering the game's pause panel entirely (7.5).
4. The bands beside the game's 4:3 menus: the night sky carried out, or
   plain ink.

## 9. The pictures

In the main checkout's `tmp/ui-review/` (not committed):

- `sheet-*.jpg`: today's interface at 1280x720, 1920x1080, 2560x1440,
  3440x1440, 1280x1024 and 640x480, one sheet per scene. Drawn over
  each picture:
  - in red, the 4:3 box that today's overlays are placed in;
  - in green, this design's `hud` frame.
- `mockups/mock-*.jpg`: the design, laid by `uilayout.py` (the
  arithmetic of 5) over the game's own pictures at several sizes.
  - The fight mockups are drawn over photo mode's picture with the HUD
    hidden.
  - The pages are drawn over the main menu as it is today, so its rows
    show faintly through. In the program the main menu draws only its
    backdrop while a page covers it.
  - The mockups are drawn by Pillow, not by the program's renderer:
    their letters are close to `font.c`'s but not the same pixels.
- `shots/`: a few full-size pictures of the worst cases.
- `tools/`: the scripts that made them, which chunk 1 starts from:
  - `shoot.py`: fights by `--fight`, one `--shot-at` a run;
  - `shoot_menus.py`: menus by a plan with `--menu-keys` /
    `--online-keys` and `shot`;
  - `sheet.py`, `uilayout.py`, `mockup.py`.

  They run the Windows window build on the card with `--hidden`,
  holding `tools/card_lock.py` as a prover does.
