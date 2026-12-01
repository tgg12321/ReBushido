# Playing the port

The native port is ReBushido as a program for a PC: the game's own code,
built for Windows or Linux, in a window, with sound, played with the
keyboard or with controllers. How it is made and what is proved about
it is in [`PORT.md`](PORT.md), "The window".

**Nobody has played it yet.** It has been built and run only with
nothing shown and nothing sounded, and checked by numbers: it plays the
same fights, draws the same pictures and makes the same sound as the
build that is held to the emulator. Whether the window looks right and
the sound is right in a room is for the first person who starts it to
say.

## What you need

- **Your own image of the Bushido Blade 2 disc** (the North American
  one, SLUS-00663), as a `.cue` and its `.bin`. The game is read from
  it; nothing of the game is in this repository or in the program.
- **Windows:** a 64-bit Windows 10 or 11. **Linux:** an x86-64 system
  with SDL 2 (`libsdl2-2.0-0` on Ubuntu).
- **The program.** For Windows it comes as a package,
  `ReBushido-PC-<version>-<commit>.zip`: unpack it anywhere you can
  write to and read its `README.txt`. It holds the program, `SDL2.dll`,
  the shipped mods and the licences, and nothing of the game
  ([`BUILD.md`](../BUILD.md), "The port's package", makes one). Or it is
  built from this repository ([`BUILD.md`](../BUILD.md), "The port with
  a window"), into `build/port-sdl/`:

  | | |
  |---|---|
  | Windows | `windows/rebushido.exe`, with `SDL2.dll` and `rebushido.exe.sym` beside it |
  | Linux | `linux/rebushido`, with `rebushido.sym` beside it |

  The `.sym` file is the program's names: with it a crash says where it
  was.

## Starting it

**Windows.** Put your `.cue` and `.bin` in the folder with
`rebushido.exe` and double-click `rebushido.exe`. A console window opens
with it and says which keys are which. If there is no image beside the
program, it asks for one with a file dialog, and keeps the one you choose
in `rebushido.cfg` (`image = ...`), so the next start does not ask
again. Or, from a terminal:

```
rebushido.exe --image "C:\Games\Bushido Blade 2 (USA).cue"
```

The first time it starts with your disc, the package's program first
makes the remastered art, the stages' textures and the fighters from it,
in about three and a half minutes, which Escape skips ("The first
start", under "Mods" below).

**Linux.**

```
build/port-sdl/linux/rebushido --image "Bushido Blade 2 (USA).cue"
```

It starts filling the screen; F11 or Alt+Enter, or `--windowed`, puts
it in a window. `rebushido --help` lists the rest.

**Straight into a fight**, with no opening or menu:

```
rebushido.exe --fight tatara-shrine kannuki mikado:nodachi
```

The stage, then the two fighters, by the game's names in any case and
with or without spaces or dashes (`"Tatara Shrine"`, `tatara-shrine`,
`STAGE_TATARA_SHRINE` and `3` are one stage); a fighter's weapon after a
colon, a katana if none. The second fighter is the CPU's; `--fight-2p`
gives it to the second pad. A name the game does not have lists the
ones it does. The fight starts with the settings the game starts with:
the memory card is not read on the way. After it, the game's own menu
comes up and the game goes on as ever. Its fights are kept as replays
like any others, and play on another build too.

## The keys

| | Player one | Player two | A controller |
|---|---|---|---|
| Up, Down, Left, Right | the arrow keys | I, K, J, L | the direction pad or the left stick |
| Cross, Circle | Z, X | G, H | A, B |
| Square, Triangle | A, S | T, Y | X, Y |
| L1, R1 | Q, W | R, U | the shoulder buttons |
| L2, R2 | 1, 2 | 5, 6 | the triggers |
| Start, Select | Enter, Right Shift | P, O | Start, Back |

On a controller the four buttons are the PlayStation's by where they
are: Cross is the lowest. The first controller plugged in is player
one's and the second player two's; they can be plugged in and pulled
out while the game runs.

**F1** opens the settings menu (below), and so does a controller's
guide button. **Escape** pauses a fight (it is Start there), closes
the pause menu, skips a story's cutscene, and goes back from any menu
or screen of the game (it is Triangle there); it never ends the
program. **Closing the window** does, and so does **Quit ReBushido** at
the foot of the settings menu. **F11** or
**Alt+Enter** fills the screen and comes back. **F3** shows and hides
the counter in the corner: `59.8/30.0 100%` is the pictures shown a
second, the game's own frames a second (30 in a fight and 60 in the
main menu are full speed), and the speed against the console's.
Online, **F5** resyncs a game that has fallen out of step with the
other player's ("Playing online", below); on a controller, **hold
Select** (Back) a second. Select is the resync's only while the games
are out of step, and holding it then is not pressed in the game; it is
whatever key or button your settings make Select (`p1.select`, below),
Right Shift on the keyboard unless you change it. In a fight offline,
**F4** is photo mode ("Photo mode", below).

**F9 keeps a report of a problem**: press it when something looked or
sounded wrong, or the game stuttered, and a folder
`logs/report-YYYYMMDD-HHMMSS-N/` beside the program holds the picture
on the screen, where the time went in the last ten seconds (the
processor's work and the graphics card's, part by part, and when each
picture went up), the session's log, your `rebushido.cfg`, and what the
PC is (the card and its driver, the screen, the sound card). Send the
folder: it says where the time goes on your PC. The log says where it
went.

**F12 keeps a picture of the window**, exactly the pixels on the screen
at that moment, as a PNG in a `screenshots/` folder beside the program
(`shot-20261115-162200-000.png`: the date, the time of day, and a
number for pictures taken in the same second). The session's log says
where each one went, and whether it was the game's own frame or one of
the pictures drawn between two of them. Nothing is scaled or cut: a
window of 2,560 by 1,369 gives a picture of 2,560 by 1,369, with the
black bands at its sides or top if the picture does not fill it.

With the **Frame rate** setting at `display`, the window shows more
pictures a second than the game has frames (docs/PORT.md, "More
pictures a second"), and F12 keeps the last picture of the blank it is
pressed in -- which is usually one of those, and is what is on the
screen when you press it. That is the picture to send when something
looks wrong only while the game is moving.

## The main menu

The program goes straight to the game's opening: ReBushido's options
page, which the PlayStation disc shows first, is not shown, and its
setting, Bug fixes, is in the settings menu with the rest. A memory card
with the game's save on it is loaded without asking. Then the main menu,
in the game's own look (its title says MAIN MENU where the game's said
TOP MENU), with three rows:

| The row | What it is |
|---|---|
| **Singleplayer** | a page of its own (below) |
| **Multiplayer** | a page of its own (below) |
| **Options** | the settings menu (below), in place of the game's own options page and in its look |

The **Singleplayer** page:

| The row | What it is |
|---|---|
| **Story** | the game's story |
| **Vs. CPU** | one fighter against the CPU's, one after another |
| **Training** | a page of its own: **Training**, a fight against a dummy ("Training", below), the game's own **Classic Training** (either kind of practice), **Training Options** and **Back** (to the Singleplayer page) |
| **Slash** | once it is won, as in the original |
| **Group Battle** | the game's team battle (the second team on the second pad) |
| **Back** | to the main menu |

The **Multiplayer** page:

| The row | What it is |
|---|---|
| **Versus** | two players, the second on the second pad |
| **Online Play** | the online pages, a page of the game's own look: Quick Match, host a room, browse rooms, join by code or by address ("Playing online"); Back on them comes back here |
| **Tournament** | a local tournament of up to eight players and CPUs ("Tournament", below); while one is on, its bracket |
| **Back** | to the main menu |

Up and down choose, Cross takes the row, Triangle goes back to the page
above (from the main page, to the opening, as the game's does). Back
from a mode -- its own page left, the pause's **Return to Main Menu**, a
match's end -- the menu comes up on the page the mode was chosen on,
with the cursor on its row; after the opening has played, on the main
page. Every fight is seen from
the side: the game's first person's view (POV) is not offered, and the
link cable's mode is Online Play. What the game's options page had --
Difficulty, Music and Monitor -- are settings of the settings menu's
first group, *The game*; its Memory Card and Key Configuration are not
needed (the cards are files kept beside the program, written whenever
the game saves; the keys and buttons are in *Controls*).

In a fight the pause menu's rows are **Continue**, **Return to
Character Select** and **Return to Main Menu**, and the menu after a
fight's **Rematch** and the same two (the game's own lettering says
"Return to Sub Menu" and "Return to Top Menu"); the training page and
the Group Battle page say **Return to Main Menu** too. In Classic
Training, Return to Character Select goes back to its own page first, as
the game's did.

`menu = original` in `rebushido.cfg` (or *Menus* in *The game*) puts
the game's own menus back, the options page at boot included, with the
game's own words, the next time the program starts. A test's run (`--plan`, `--frames`) has the
original's unless `--menu rebushido` says otherwise.

## The settings menu

Every setting of `rebushido.cfg` below and the buttons of both players
are in a menu of the program's own: one panel in the game's slate with
its gold hairline and corner studs, the rows in the game's dull gold and
the cursor's in its glowing yellow, in the port's typeface at the
window's own size (the `ui_scale` setting makes it larger or smaller),
and the game's own menu sounds as you move, take a row and go back.
**Options** on the main menu opens it, and **F1** or a controller's
**guide button** anywhere; **Select** opens it on the screens where the
game has no use for Select: the main menu, the options page at boot
(`menu = original`) and the fight's pause menu (Start, then Select).

Over the main menu and over the pause the game goes on under it: the
main menu's night sky, clouds and moon stay, the music plays on as the
game plays it, and the game is given no press while it is open (and
none still held as it closes). Over the pause the fight's picture is
darkened under the menu's panel, as under a game's own pause page;
while the cursor is on a setting of the picture (its size, pixels,
monitor, and the remastered picture's), the panel and the darkening are
lighter, so that its change is seen as it is made.

The page has two columns. On the left: a row for each group of
settings -- **The game**, **Display**, **The remastered picture**,
**Controls**, **Mods**, **Training** and **Tournament** (what a
tournament's page begins with, "Tournament" below) -- then **Replays**,
**Stats** (your record, "Stats" below), **Play online**, **Updates**,
**Back to the game** and **Quit ReBushido**. On the right, the settings
of the group under the cursor, each with its value; Cross or Right goes
into them, and Back or Left (on a row with no value) comes out. A value
that is not the one built in is gold. At the panel's foot a box says
what the cursor's row does and the value built in ("Built in: Hard");
under the panel the buttons for what can be done, in the look of the
pad last pressed (or keys; the `prompts` setting, under Controls, holds
one kind).

| | The keyboard | A controller |
|---|---|---|
| choose a line, change its value | the arrow keys | the direction pad or the left stick |
| open (a player's buttons), bind | Enter | Cross (the lowest of the four) |
| the group before or after, from anywhere | Page Up, Page Down | L1, R1 |
| back, or close | Escape, Backspace | Circle, Triangle |
| a setting to the value built in; a button back to the layout's own | Delete | Square |
| close | F1 | Start, Back, guide |

The menu's own keys are always these, whatever the players' are. Its
last line, **Quit ReBushido**, keeps the settings and ends the program.

**Anywhere else** -- F1 in the middle of a fight, on a load, at the
opening -- **the game is stopped while it is open**, at the end of the
vertical blank where it has just shown a frame, and goes on from there
when it closes as if no time had passed: nothing of the game runs in
between, and a key or a button still held as the menu closes is not
given to the game until it is let go. There the sound runs out and
comes back, and the menu is silent.

What changes at once: the full screen, the picture's size and its
pixels, waiting for the display, the counter and its corner, quick
loading, run-ahead and low latency, the stage select in every mode and
unlocking everything (each at the next screen that reads it), the bug
fixes, the game's Difficulty, Music and Monitor, Graphics
(as F2), the resolution, the ground as one mesh, the shadows, smooth
lighting, the effects, the dead zone, and the buttons. What waits for the program to start again is said
on its line, `(after a restart)`: antialiasing, the draw distance, the
shape, the frame rate, the menus (`menu`), the English main menu, the sharp menus and the
mods.

**Player 1's buttons** and **Player 2's buttons** list each of the
PlayStation's buttons with the keys and the controller's buttons that
press it. Enter or Cross on one waits for a key, a controller's button,
or a stick or a trigger pushed far, and binds it, as a `pN.BUTTON` line
of the file would (below); Escape leaves it as it was, Delete gives it
back the layout's own.

**Bug fixes**, in *The game*, is the game's own setting, the one the
options page at boot has on the PlayStation: the menu changes it at once
and keeps it in `rebushido.cfg`, and the program starts with it. With
`menu = original` the options page at boot sets it from the memory card
instead. **Difficulty** (Hard, which the game starts with, or Easy),
**Music** and **Monitor** (Color, or black and white) are the game's
own options, taken at the next frame of the main menu and written into
the game's save as its options page did. **Sound** and **Headphones**,
beside them, are the program's own: the sound remastered or the chip's
("The sound: Original and Remastered", below), at once.

**CPU**, in *The game*, picks who plays the CPU's fighters: **Original**
(the game's own CPU, as it is, and what the program starts with), or one
of ReBushido's four levels, **Novice**, **Adept**, **Veteran** and
**Master**. The four play as a person would: they see the fight only
after it is drawn, answer it a fifth to a third of a second later (the
master quickest, never quicker than a sixth), read your attacks from
your fighter's motion rather than from your buttons, and press a pad's
buttons. What makes a higher level harder is its choices: where it
stands, when and with what it strikes, which guard it picks, and, from
the veteran up, what it learns of your habits during the match (strike
too readily at the edge of its reach and the master will draw you out).
The game's own Difficulty does not change them. It takes effect from the
next mode chosen or select screen (the game takes it in there, so that
a replay plays it alike); `cpu = master` in `rebushido.cfg`, or `--cpu master` on the
command line (`--cpu novice,master` gives the two places their own).
Online the host's holds, and a replay keeps it. With ReBushido's main
menu the CPU can also be chosen before the character select: Vs. CPU's
**Battle type** page has a **CPU** row, and Story and Slash open on an
**Opponent** page of that row alone (Left and Right the level, Cross on);
it starts at the setting's and holds for the fights that select screen
begins, without changing the setting. Group Battle, which has a select
screen of its own, plays the setting's; the original Training's partner
that only stands there is always the game's. In two on two the level
plays the CPU's partners and team as well (the Battle type page has the
**CPU** row once its Fighters row is Two on two, CPU partners), and
online the host's level plays on for a player who leaves. How they were made and
measured: [CPU.md](CPU.md).

**The menu writes `rebushido.cfg`** as it closes, if anything was
changed: the file beside the program, or the one `--config` named, made
if it is not there. Only the lines of what was changed are touched -- a
value is changed where its line is, with the comment after it kept in
its column, a line it does not have is added at the end, a button bound
again has its lines of that kind replaced -- and everything else of the
file, comments and lines it does not know included, is left as you
wrote it.

## Updates

The Windows package updates itself from the project's GitHub releases
([docs/PORT.md](PORT.md), "Updates"). At a start, at most once a day,
it asks in the background for the newest release (never during a fight,
in a session of online play or on its pages, and never holding up the
start: a PC with no network starts as ever). If it is newer, the top
menu says so under the caption, and the settings menu's first page has
**Updates**, whose page has:

- **Check for updates now**: asks at once, whatever the setting.
- **Update now to X**: downloads it into `update\` beside the program,
  holding the zip and every file in it to the release's signed manifest;
  then **Restart and install X** ends the program, puts the new files in
  place, and starts it again.
- **Later**: the main menu's notice is not shown again for that version.
- **What's new in X**: the release's notes, signed with it.

Nothing of yours is touched: `rebushido.cfg`, the memory cards, `logs\`,
`screenshots\`, the disc image, the mods made from it (`made-from-disc.txt`)
and any mod of your own. A file the new version no longer has is taken
away only if it is still what the old version shipped. If the new
program does not start, every file is put back and the old program is
started again; it says so on the main menu and does not offer that
version by itself again. What the step did is in `update\apply.log`.

| setting | values | |
|---|---|---|
| `updates` | `ask`, `auto`, `off` | ask: the notice; auto: downloaded by itself and installed at the next start; off: asked only by Check for updates now |
| `update_channel` | `release`, `beta` | beta takes prereleases too |

A release is refused unless its manifest is signed with the release key
the program was built with, and a file unless its SHA-256 is the
manifest's: HTTPS alone is not trusted. A trial build (`-dev`, the
repository's own) asks only when told to. Both players of an online
session need the same build, so updating keeps friends in step.

## Changing the keys and the picture

Make a text file `rebushido.cfg` beside the program, or let the
settings menu make it. A line is
`name = value`; what follows a `#` is a comment. For example:

```
scale = integer          # fit (as large as fits), integer, or stretch
filter = linear          # nearest (each pixel a block) or linear
fullscreen = off         # start in a window (on, filling the screen, is built in)
fps = off                # no counter in the corner (F3 brings it back)
run_ahead = 2            # 0, 1 or 2 frames run ahead (1 is the default)
low_latency = off        # let the driver queue pictures (on is the default)
late_input = off         # read the keys only as a frame begins (on is the default)
cpu_prefer = off         # never ask for the larger-cache cores (auto is the default)
graphics = remastered    # original (the console's picture) or remastered
resolution = 3           # how many times the console's; 0 = the window's
draw_distance = far      # original, far, or max: how much of the stage
antialiasing = 2         # off, 2 or 4: the scene's edges smoothed
aspect = 4:3             # the console's shape; 16:9 is the default
stage_mesh = off         # the game's own tiles; on is the default
stage_props_mesh = off   # railings and walls from the game's own faces
shadows = map            # original (the game's black ones), soft, cast or map
lights = on              # a stage's torches and lanterns, blades meeting
reflections = on         # polished floors reflect the fighters and the sky
ambient_occlusion = on   # the ground darkened softly in its corners
bloom = on               # torches, lamps and a clash's flash glow
tonemap = on             # bright light rolls off instead of clipping
smooth_light = on        # the game's lights worked out at each pixel
joints = blended         # the models' joints bend as one skin (rigid: the game's)
effects = smooth         # original (the default), exact or smooth
frame_rate = display     # display (the default), original, or a number
menu = original          # the game's own menus and the options page at boot
bugfixes = on            # the original's bugs fixed (off is the default)
difficulty = easy        # the CPU weaker (hard, the game's own default)
music = off              # no music, the sounds alone
monitor = bw             # the game's picture in black and white
mods = off               # none of the mods in mods/ (on is the default)
disc_mods = off          # never make the art, stages and fighters from the disc
english = off            # the main menu in Japanese (on is the default)
ui = off                 # the menus' own lettering (on is the default)
music_mods = off         # the game's own music (on is the default)
quick_loading = off      # every blank of a load at the console's pace
stage_select_everywhere = off  # versus the CPU and training pick their own stage
unlock_all = on          # every hidden fighter and slash mode, the save untouched
p1.cross = key Space     # Space is player one's Cross, and Z no longer
p1.circle = key Left Ctrl
p2.start = pad a         # on player two's controller, A is Start
p1.select = none         # nothing presses it
```

`rebushido --help` prints the whole file as it is when you have none,
to copy lines from, and says how keys and controller buttons are named.
A line the program cannot use is named in the console window as it
starts.

### Remapping the keys and buttons

Each of the PlayStation's buttons of each player is a line `pN.BUTTON
= ...`: `p1` or `p2`, then `up`, `down`, `left`, `right`, `cross`,
`circle`, `square`, `triangle`, `l1`, `r1`, `l2`, `r2`, `start` or
`select`. What follows the `=` is one of:

| | |
|---|---|
| `key NAME` | a key of the keyboard, as SDL names it: `Z`, `Space`, `Return`, `Left Shift`, `Keypad 4` |
| `pad NAME` | a button of that player's controller: `a`, `b`, `x`, `y`, `back`, `start`, `leftshoulder`, `rightshoulder`, `dpup`, `dpdown`, `dpleft`, `dpright` |
| `pad +AXIS`, `pad -AXIS` | a stick or a trigger of that player's controller pushed one way: `leftx`, `lefty`, `rightx`, `righty`, `lefttrigger`, `righttrigger` (a stick counts from `deadzone`, a trigger from 30 in 100 of its pull; either is let go only once back under 60 in 100 of that) |
| `none` | nothing presses it |

A key line takes that button's built-in keys away and a `pad` line its
built-in controller buttons; either takes its own key or button away from
whatever that pressed as built in. A second line for the same button adds
a second key. Several buttons joined by `+` are pressed together by one
key or button:

```
p1.cross = key Space         # Space is Cross; Z is nothing now
p1.cross = key Keypad 0      # ... and so is Keypad 0
p2.l1+r1 = key Right Ctrl    # one key for L1 and R1 at once
p1.r2 = pad +righttrigger    # player one's right trigger is R2
p2.select = none
```

The file starts from a layout, `controls = original`, which is the one
in the table above and the only one so far; a `controls` line goes before
the file's own `pN` lines. Each player's keys are their own, and so is
each controller: the first plugged in is player one's.

`filter` is about **the console's own picture**, whose pixels are
blocks. The remastered picture is drawn at as many times the console's
resolution as the window asks for, rounded up, so it is almost always
larger than the window and is always smoothed where it is made smaller,
whatever `filter` says: taking one pixel of it for each pixel of the
window would throw the others away and leave the distance crawling.

## The picture: Original and Remastered

**Graphics**, in the settings menu's *The remastered picture*, is
**Original** or **Remastered**. Original is the PlayStation's own
picture, pixel for pixel. Remastered
draws the scene again with the graphics card, at the window's
resolution: the corners where the camera really put them instead of on
whole pixels, textures in perspective instead of sliding, true colours
instead of the chip's five bits and its dither, and the menus, the
fonts and the HUD crisp at the window's size (`PORT.md`,
"Remastered").

**F2 changes picture while the game runs**, at once and as often as you
like, and `--graphics original` or `--graphics remastered` starts it
either way; with neither, the window follows `graphics` (`follow`
follows the options page at boot, with `menu = original`). The
window needs a graphics card that does OpenGL 3.3, which anything since
about 2010 does. If it cannot get one it says so in the session's log
and draws the console's picture instead, and F2 then does nothing.

**The settings of the remastered picture** are a run's: they are read
once as it starts, and changing one means starting it again. Each does
nothing at all while Graphics is Original.

| | | |
|---|---|---|
| `resolution` | `0`, or `1` and up | How many times the console's resolution the scene is drawn at (`--resolution N`). `0`, which is the default, takes the window's own size, so the picture is as sharp as the window is large. |
| `draw_distance` | `original`, `far`, `max` | How much of the stage is drawn, and how far out its fog is placed. The console draws a disc of about 26,000 units about the camera and its fog ends there, so the ground fades into the distance; `far` draws about twice as much, and `max` draws the stage to its own far edge with the fog pushed out four times as far. The fog's colours are not touched, so a night stage stays as dark as it was. **`max` with nothing said**: it is the only one of the three that draws the same cells whichever way the camera looks, so nothing of the stage comes and goes as the camera turns. |
| `antialiasing` | `off`, `2`, `4` | The scene drawn that many times over each way and averaged down, which smooths its edges. The HUD, the fonts and the menus are left exactly as crisp as they were. It costs fill rate and nothing else: four times over is sixteen times the pixels. `2` with nothing said. |
| `aspect` | `4:3`, `16:9`, any `W:H` | The shape of the picture. A wider one is a **wider view of the same scene**, not a stretched picture: the camera keeps its height and gains width. Use it with `draw_distance max`, which fills the sides. `16:9` with nothing said; the fight's counters, clocks and points are drawn at the new edges, while the menus, the select screens and the loading pictures keep the console's shape in the middle ([`PORT.md`](PORT.md), "A wider picture"). |
| `shadows` | `original`, `soft`, a number, `cast`, `cast:N`, `map` | What a fighter's shadow is. **`map`, with nothing said**, is the stage's sun casting real shadows: everything with a place in the world -- the fighters, their swords, the stage's walls, pillars, fences and terraces -- casts onto the ground, the walls, the steps and the fighters themselves, with an edge as soft as the distance from what casts it makes it. In a shadow a surface loses the sun's light and keeps the rest of the stage's, so a shadow takes as much of a sunlit floor as `cast` does (68 hundredths) and the stage keeps its colours. A stage whose ground is the game's own tiles (`stage_mesh = off`) has `cast`'s shadows instead. The rest of this row is the older choices. `original`, the default, is the game's own: the fighter's shape flattened onto the ground and painted **black**, which hides the ground under it. `soft` **darkens** the ground under that same shape instead, by 55 hundredths, so the ground keeps its texture through the shadow; the edge is softened by about three pixels of the picture, two shadows that cross are no darker than one, and **a fighter standing in a shadow is never darkened** -- its own feet and legs are exactly as lit as they are with the setting off. A number says how much of the ground a shadow takes, in hundredths, for trying another. `cast` does the same with a shadow cast from the fighter's **own body** -- every polygon of him, his sword and his scabbard, flattened onto the ground along the stage's sun -- in place of the game's coarse shadow shape, so it has his hands and his blade and does not twitch while he stands still; it takes 68 hundredths, and `cast:N` takes N. **`original` with nothing said**: nobody has looked at the soft ones on a screen yet ([`PORT.md`](PORT.md), "The shadows"). |
| `stage_mesh` | `on`, `off` | The stage's ground drawn from **one mesh of the whole stage**, built when the stage loads, instead of from the tiles the console builds again every frame. Nothing of the ground comes and goes as the camera turns, its detail never steps, the fog runs on instead of stepping in bands across a long floor, a piece of ground between the camera and a fighter veils him again, and a picture drawn between two of the game's frames has only to move the camera. **`on` with nothing said.** Every one of the game's 38 stages was measured against the console's own tiles, and a stage the measurements did not hold would keep the tiles whatever the setting says; the log says which path each stage took ([`PORT.md`](PORT.md), "The ground as one mesh"). |
| `stage_props_mesh` | `on`, `off` | What **stands on the ground** -- the railings, the fences, the walls, the posts, the roofs -- drawn from meshes of its own, built when the stage loads from the stage's own pieces and drawn with the ground's mesh and the same camera, instead of from the faces the console projects again every frame. A railing then stands still where the camera is still, its corners no longer wobble by a pixel, and in a picture drawn between two of the game's frames it is moved by the camera alone, so nothing of it is held and then jumps. A piece the game moves or changes -- a bamboo cut down, a sign that falls -- and a face that mixes with what is behind it stay the game's own. It needs Graphics Remastered and `stage_mesh`, and changes nothing the game computes. **`on` with nothing said**; a stage the measurements did not hold would keep the game's own faces, and the log says which path each stage's pieces took ([`PORT.md`](PORT.md), "The stage's pieces as meshes"). |
| `lights` | `on`, `off` | The lights of a stage's own and of a fight -- torches, lanterns, the flash where blades meet (`stage_lights`, `effect_lights`) -- lighting the ground, the walls and the fighters at each pixel, the strongest four casting shadows of their own. `off` leaves the stage's own lighting alone. **On with nothing said.** |
| `reflections` | `on`, `off` | **Polished floors reflect**: the boards of the halls and dojos, the kabuki stage, the castle's glazed tiles, the parking lot's sealed floor, wet concrete at night -- each stage its own strength and roughness, only what lies level, nothing on earth, grass, sand or stone. They show the fighters, the pillars and the railings standing on them, and the sky where the picture shows it. Worked out on the picture itself (screen-space), so something off the picture is not reflected. Graphics Remastered only; changes nothing the game computes. **`on` with nothing said.** |
| `ambient_occlusion` | `on`, `off` | **The ground darkened softly** where it meets a wall, a step or a fighter's feet, and only the share of a stage's light that comes from all about, not the sun's: a sunlit stage takes a little, a night stage more. Graphics Remastered only. **`on` with nothing said.** |
| `bloom` | `on`, `off` | **Lights glow**: a torch, a lamp, the flash where blades meet and the sparks, each a soft halo of its own colour where nothing stands in front of it. It is the lights' own glow, not every bright pixel's, so a white wall or the HUD never blooms; with `lights = off` there is none. Graphics Remastered only. **`on` with nothing said.** |
| `tonemap` | `on`, `off` | Where the lights of a stage or a fight make a surface **brighter than white, it rolls off towards white** and keeps its colour, instead of clipping to a flat patch. The stage's own lighting is untouched, so with the lights off the picture is exactly what it was. Graphics Remastered only. **`on` with nothing said.** |
| `joints` | `blended`, `rigid` | Where a fighter is drawn from a model of his own (`mods/fighters/`, Remastered), his **shoulders, elbows, waist, hips and knees bend as one skin**: near each joint his two parts are carried by a turning mix of the two bones, so the seam neither opens, creases nor passes through itself as he moves. His head, hands (which hold the sword) and feet stay rigid on their own bones, and nothing the game computes changes -- not a hitbox, not a frame. `rigid` puts each part back on its own bone, as the PlayStation drew it. **`blended` with nothing said** ([`PORT.md`](PORT.md), "The joints blended"). |
| `smooth_light` | `off`, `on` | The game's **own lights** -- each stage's three lights and its colour of the dark, the same ones the console uses -- worked out **at every pixel** of the ground and of the fighters' own models, instead of once a face of the ground and once a corner of a model. A slope of the ground is shaded as a slope instead of in flat facets, and a wall still meets the floor at an edge; a flat floor keeps exactly the colour it had, so a stage keeps its colours and its mood. **`off` with nothing said**: the owner has not looked at it yet ([`PORT.md`](PORT.md), "Lighting"). |
| `effects` | `original`, `exact`, `smooth` | How blood, sparks, flashes, dust, splashes, footprints, the stage's flames and the surf are drawn. `original`, the default, is where the console put them, on whole pixels of its own screen. `exact` draws each where the camera's projection really put it, its size without the console's rounding, and moves it smoothly between two frames with `frame_rate`; `smooth` also reads its texture smoothed, so a spark or a drop of blood has a soft round edge instead of the console's square texels. Their colours, their timing and how they mix with what is behind them are the console's either way, and none is ever hidden behind the ground, as on the console. **`original` with nothing said** until the owner has looked ([`PORT.md`](PORT.md), "The effects"). |
| `sky` | `night`, `original` | What is above a stage that is open to the sky. The console has no sky: a fight's picture begins as one flat colour, the stage's colour of the distance, black or a dark blue on every stage, and that is what shows wherever the stage does not cover it. `night` paints a **night sky of the port's own** there: a gradient that is the stage's own colour of the distance at the horizon, so that the ground's fog runs into it with no seam, lifting a little towards the stage's own ambient colour; stars; a few thin clouds; and a moon where the stage's light comes from. It turns with the camera and never moves as the camera moves. The halls, the dojos, the parking garage and the cavern keep the flat colour, and the castle rooftop its own painted sky and moon. A mod can give a stage a picture of its own sky ([`MODS.md`](MODS.md), "Skies"). It needs Graphics Remastered, and changes nothing the game computes. **`night` with nothing said** -- the owner's call, not yet seen on a real screen ([`PORT.md`](PORT.md), "The sky"). |
| `see_through` | `on`, `off` | The stage's walls, terraces and the rock of the cavern **thinned where they stand between the camera and a fighter**, so that he can always be seen, as modern fighting and action games do: a soft hole through the wall the size of the fighter, a dither that `antialiasing` smooths into a fade. The floor someone may stand on is never thinned, and nothing far behind a fighter or beside him is. The game does this itself for a few tiles a stage marks (half-transparent while a fighter is behind them); this does it for every face of the ground's mesh. It needs Graphics Remastered and `stage_mesh`, and changes nothing the game computes. **`on` with nothing said** -- the owner's call ([`PORT.md`](PORT.md), "Seeing the fighters through the stage"). |
| `stage_lights` | `on`, `off` | The stage's own **torches, fires and lanterns light what is about them**: the ground, the walls and the fighters. They come from the light files of the mods: the program ships one (`mods/lights/`) with the game's own flames lit on the nine stages that have them and the lamps, lit windows and doors of more, and a mod of yours can add lights, move them or put them out ([`MODS.md`](MODS.md), "Lights"). Graphics Remastered only; changes nothing the game computes. **`on` with nothing said.** |
| `dressing` | `on`, `off` | A **Remastered Classic stage's dressing**: grass, bushes, reeds and flowers that sway in the stage's wind and are pushed aside by the fighters and the sweep of a blade near the ground; water that reflects the sky, the stage and the fighters, foams along its shore and ripples where a fighter wades; rain and puddles on the building's roof and in its garage; candle smoke, sea spray, shafts of light with the dust hanging in them through the halls' doors and windows; dust kicked up by steps, leaves and petals falling, embers rising from the fires, fireflies at night. Every stage has some (the program ships them, `mods/dressing/`); a mod of yours can add to them or change them ([`MODS.md`](MODS.md), "Dressing"). It grows from the stage's own ground and takes its colours from the stage's own textures, is lit by the stage's light, the sun's shadows, the stage's lamps and the time of day, and never touches the fight: a fight, a replay and a game online are the same with it and without it. Graphics Remastered only; nothing on a Classic stage; turned on in a fight, it shows from the next stage loaded. **`on` with nothing said.** |
| `stage_edge` | `on`, `off` | **The ground carried on past the stage's edge.** A stage's ground is an island that ends in a line, which the whole stage drawn, the wide picture and the free camera bring into view; on a Remastered Classic stage it now goes on as level land in the floor's own texture, fading into the sky as the stage's fog closes, and the stages by the water (the coast, the lighthouse, the ship, the ferry dock, the shipyard, the lost bridge's river) have their water carried out to the distance instead, which is their dressing's (`dressing`). The picture's alone; Graphics Remastered only; nothing on a Classic stage. **`on` with nothing said** ([`PORT.md`](PORT.md), "The far edge of the ground"). |
| `effect_lights` | `on`, `off` | **The flash where blades meet**, of a hit and of a shot, and the glow of the sparks, as short lights of their own colours that light the fighters and the ground about them for the few frames the game lights the fighters itself. Graphics Remastered only; changes nothing the game computes. **`on` with nothing said.** |
| `movies` | `enhanced`, `smooth`, `original` | How the **opening movie** is shown: `enhanced`, the frames cleaned of the decoder's blocks, colour stairs and ringing and made larger on the graphics card, with nothing made up; `smooth`, stretched smooth; `original`, the console's frames as `filter` says ([`PORT.md`](PORT.md), "The movie made better"). Whichever, the film, which is sixteen by nine, fills a wide screen instead of sitting boxed in black (`PORT.md`, "The film's own shape"). |

## The sound: Original and Remastered

`sound` in `rebushido.cfg` (the settings menu's **Sound**, in *The
game*; `--sound` on the command line) is what you hear:

- **`remastered`, with nothing said**: the game's own sounds, played
  better. Each sound is brought to the speakers' rate by a finer
  resampler than the PlayStation's sound chip has, so the swords, steps
  and voices keep their top and lose the chip's faint ringing; each stage
  has a **reverb of its own** -- the dojo a wooden room, the halls and
  the Kabuki stage larger rooms, the Purple Cavern a long echoing cave,
  the tunnel, the dam, the garage and the station hard and long, the
  courtyards a little, the bamboo a short bright thicket, the fields, the
  coast and the rooftops only a faint, distant answer; and the loudest
  moments, which the console cuts off flat, are turned down for an
  instant instead. Out of a fight (the menus, the select screens) there
  is no reverb but the game's own, as on the console;
- **`original`**: the sound chip's own sound, exactly as the program made
  it before, to the bit.

`headphones` (the menu's **Headphones**; `--headphones on`) places the
remastered sound **for headphones**: each sound comes from where its
left and right put it, as a head hears it -- the ear away from it hears
it a little later, softer and darker -- and the music is two speakers in
front of you instead of one in each ear. **Off with nothing said**: on
speakers, which place the sound themselves, leave it off. It changes
nothing of `sound = original`.

Neither changes the game: a fight, a replay and a game online are the
same whichever you choose, and two players online may each have their
own ([`PORT.md`](PORT.md), "The sound remastered").

## Kinds of stage

Each stage of the select screen can be fought two ways, and a mod's
arenas a third ([`ROADMAP.md`](ROADMAP.md), item 16):

- **Remastered Classic**: the disc's stage, the same ground and the same
  walls, dressed -- its own torches, fires and lanterns lit
  (`stage_lights`), the stages' pages made larger if you made the
  `stages-hd` mod, the night sky (`sky`), and its dressing (`dressing`:
  grass, bushes, water, dust, leaves, embers);
- **Classic**: the disc's stage as it is, with only what the engine and
  the renderer improve for every stage (the resolution, the wide
  picture, the draw distance, the frame rate, the shadows, the walls
  seen through, the new lighting);
- **a custom arena**: a stage a mod brings ([`MODS.md`](MODS.md),
  "Custom arenas").

On a **stage page** of versus or link mode (and of versus the CPU and
training: "A stage in every mode", below), a panel under the scroll
has a column for each choice the page makes, its value over the button
that changes it: **Style** (Square), **Time** (L1 and R1), **Music** (L2
and R2) and, when a mod brings any, **Arenas** (Select).
**Square** switches the stage under the cursor between Classic and
Remastered Classic, and it stays so for as long as the program runs.
**Select** opens the page of the **custom arenas**, a page of the stage
select like the others: the arenas' names on the scroll, three rows of
two as the stages' are, the one under the cursor in white and its
picture where the map is, and the page's number under them (`( Arenas
)`). The d-pad moves among them as on the stages; with more than six,
**L1** and **R1**, or Left and Right past the page's side (the arrows
on the scroll), turn a page of six, round from the last to the first;
**Cross** fights on the one under the cursor; **Triangle** or Select
goes back to the stages. The panel under the scroll says the arena
chosen and what the buttons do; every press has the game's own sound,
and the select screen's music plays on. On the
stages' grid **L1** and **R1** turn the stage's
time of day ("The time of day", below), **L2** and **R2** choose the
fight's music ("Music on the stage select", below). On the keyboard
Square is A, Select is Right Shift, L1 and R1 are Q and W and L2 and R2
are 1 and 2 for player one ("The keys").

`stage_kind = remastered` (the default) or `classic` in `rebushido.cfg`,
the settings menu's "Stages", is what every stage starts as, and what
the modes with no stage page (story, chanbara, group battle, and versus
the CPU and training with `stage_select_everywhere = off`) fight on.
None of it is the game's play: Classic and Remastered Classic are the
same fight. In the Original picture (F2) a stage looks as the console's
whichever kind it is, and the panel and the page are still laid over it.
Online, both players choose on the same screen as on a couch, so the
kind and the arena are the same for both, and the kind the stages start
as is the host's.

## The time of day

Every stage of the disc is set at night. A **Remastered Classic** stage
(and an arena) can be fought at another time ([`ROADMAP.md`](ROADMAP.md),
item 20): on a stage page **L1** and **R1** (Q and W for player one on
the keyboard) turn the time of the stage under the cursor through
**the stage's own** (the game's lighting, as it always was), **dawn**,
**day**, **dusk** and **night**; the panel's Time says which.
A Classic stage keeps the game's own light ("The game's light" in the
panel), and so does the Original picture (F2).

- **Dawn** and **dusk**: the sun low over the horizon, gold or deep
  orange, the shadows long, the sky coloured on the sun's side;
- **day**: a high white sun, a blue sky with clouds, a light haze in the
  distance;
- **night**: not the stage's own night made darker but a night of its
  own -- a weak, cool moon with soft shadows, real darkness between the
  lights, and the stage's own torches, lanterns and lamps brighter and
  glowing more, the main light of the scene; stars and a moon in the
  sky.

The sun's way, the shadows, the sky, the fog's colour, the light on the
fighters and the glow of the lights all follow the time. A hall, a
cave or a garage keeps its own sun's way and no sky, and takes half the
time's colour, as light through its doors. Nothing of it touches the
fight.

`time_of_day = stage` (the default), `dawn`, `day`, `dusk` or `night` in
`rebushido.cfg`, the settings menu's "Time of day", is the time every
stage starts at and the one the modes with no stage page fight at.
Online the host's holds for both, as the kind does, and the presses on
the stage pages are both players'.

## A stage in every mode

In the original, versus the CPU and training choose their stage
themselves: versus the CPU fights each opponent on that opponent's own
stage, and training is in the dojo of its own. With
**`stage_select_everywhere = on`** (the default; the settings menu's
"Stage select in every mode", among the mods' lines) both go on, after
the crossed weapons, to the **same stage pages versus mode has**: the
game's own three pages of six stages, left and right across them, Cross
to choose, Triangle back to the weapons. Player 1 drives them alone; no
second controller is needed. Square switches the stage under the cursor
between Classic and Remastered Classic and Select opens the custom
arenas, as in versus mode ("Kinds of stage").

- **Versus the CPU**: main menu, Vs. CPU, a fighter, a weapon, then the
  stage pages. Every opponent of the run is fought on the stage chosen.
- **Training**: main menu, Training, either kind of practice, a fighter
  and the weapons, then the stage pages. The fight is on the stage
  chosen, the ninja or the opponent and the pause menu's options as
  before; "Return to Character Select" (the game's own "Return to Character Select") comes back to training's own page, and
  from there through the select screen to the stage pages again.

`stage_select_everywhere = off` gives both modes back their own stages,
as the original has them. Online, the host's setting holds for both
players (the session always plays versus mode, which has the pages
anyway).

## Music on the stage select

The original plays music over a fight only in versus mode (the stage's
own piece), practice and chanbara (pieces of their own); story, versus
the CPU and group battle have none, only the stage's own sounds of wind,
water and birds. In the port **every fight has its stage's music**,
and the stage select lets you choose any other piece for it.

On a **stage page**, the panel's Music says what the fight will play.
**L2** and **R2** (1 and 2 on the keyboard for player one) go back and
forward through:

- **Stage's own** (where the row starts): the piece versus mode plays on
  that stage, in every mode; a mod's arena's own piece on an arena.
  Practice and chanbara keep the pieces they have in the original. A
  music mod may give a stage a piece of its own (`music/stage07.ogg`:
  [`MODS.md`](MODS.md), "A stage's own piece"), and the panel then reads
  **Stage's own: mod**. Online it is heard only where both players have
  the same stages' pieces; otherwise both hear the game's;
- every piece the game has, by where the game plays it: Tatara Shrine
  (most stages', and the narration's), Select screen, Snake Cliff,
  Bamboo Thicket, Meikyokan Dojo, **Unheard I** and **Unheard II** (two
  pieces on the disc that the game never plays), Title menu, Chanbara:
  Narukagami, Chanbara: Shainto, Practice round, Practice and Staff
  roll;
- any piece a music mod brings under a name of its own (`music/my
  piece.ogg`: [`MODS.md`](MODS.md), "Music"), by that name;
- **None**: no music, the stage's own sounds instead.

The choice is the fight's, and in versus the CPU every opponent's of the
run, since they are all fought on the stage chosen; the row starts again
from the setting the next time the select screen opens. Whenever a fight
plays music the stage's own sounds are left out, and with None they are
heard, as versus mode has them with the music on and off. The options'
own music setting off still silences all of it.

**`fight_music`** in `rebushido.cfg` (the settings menu's "Fight music",
among the mods' lines) is where the row starts and what the modes with
no stage page play (story, group battle, chanbara, and versus the CPU
and training with `stage_select_everywhere = off`):

- `stage` (the default): the stage's own piece in every mode, as above;
- `original`: the game's own rule, no music in story, versus the CPU and
  group battle; the row's first place then reads "Game's own";
- `none`: no music in any fight; the row starts at None.

Online, the host's setting holds for both players, and both choose the
piece on the same page; a mod's own pieces are not offered online,
since the two players' mods may differ.

## Match rules

A fight in Bushido Blade is usually one kill. For versus (two players,
online too) and versus the CPU the port adds three **matches** of
several fights:

- **Single fight**: the game's own, one fight and its menu (the
  default);
- **Stock N** (1 to 9): each player has N lives, shown as pips at the top
  of the screen; a fight lost takes one. The next fight is on the same
  stage with the same fighters, each keeping the lives left, until one
  player has none;
- **First to N** (1 to 9): fights until one player has won N; the pips
  at the top fill as fights are won;
- **Crew N** (2 to 8, five to begin with): each player picks a crew of N
  fighters, each with a weapon, in order; they are his N lives (see
  "Crew" below).

**Choosing the battle type.** With ReBushido's main menu (`menu =
rebushido`, as the program comes), Versus, Vs. CPU and Online open on a
**Battle type** page before the character select: **Left** and
**Right** change the rule (Single fight, Stock, First to, Crew) or its
number, **Up** and **Down** go between the two, **Cross** goes on to the
Character Select and **Triangle** goes back. Online, player 1 (the host)
chooses and the other player sees it; in a room of several the room's
rule is played and the page is not shown. The stage page then shows the
rule and leaves it as chosen; to change it, go back to the main menu and
in again.

With `menu = original`, on a **stage page** the panel's Match says what the fight will be:
**Circle** (X on the keyboard for player one) turns the rule, Single
fight, Stock, First to, Crew, and **Start** (Return) its number. The
page keeps what you left it at; the settings menu's **Match rule** and
**Match count** (`match_rule = single|stock|first_to|crew` and
`match_count = N` in `rebushido.cfg`) are where it starts, and what
versus the CPU plays when it has no stage page (`stage_select_everywhere
= off`). The page keeps the crew's size apart from the number of Stock
and First to: Crew starts at five, unless `match_rule = crew`, when
`match_count` is the crew's size.

Inside each fight everything is the game's own: the kill, the replay,
the winner's view. Over the fight there is only a little: each player's
lives, wins or fighters left as small pips at the top, where the game
shows its count of wins. Then, in place of the menu after a fight, a card
says who took the fight and the score, and the next fight starts by
itself a couple of seconds later where the fighters stand, as Rematch
starts one (Cross makes the card go sooner).

**Wounds.** In **Stock** and **Crew** the winner of a fight goes into
the next one with the wounds he had at its end: a wounded leg or sword
arm, a lost off arm, wounds to the body, slowing and weakening him as
they did. The player who lost a life (Stock) comes back unhurt, a crew's
next fighter comes in unhurt, and after a draw both start unhurt. The
card between fights says who stays wounded. In **First to N** every
fight starts unhurt, as in a single fight. When the match is decided
a card names the winner, and then (a **Crew** match always goes back to
the main menu, below):

- in **versus** on one PC, the card asks what next: **Cross** a **Rematch** (the
  same fighters, weapons and stage, the match afresh, straight to the
  fight), **Square** the **character select**, **Triangle** the **main
  menu**; left alone, it goes to the stage select as online does;
- **online**, the **stage select**, the fighters and weapons kept:
  choose the next stage (and, with `menu = original`, the rule) and
  fight, or **Triangle** to go back to the weapons and the characters;
- in **versus the CPU** each opponent is a match of its own: win it and
  the game goes on to the next opponent, whose match starts afresh;
  lose it and the game's own menu after a defeat comes up, whose
  Rematch is a new match against the same opponent.

**Draws.** A fight where both fighters fall is a draw. In Stock it
takes a life from each, except when both are on their last life: then
neither loses it and the next fight decides, so a Stock match always
has a winner. In First to N a draw scores nothing. A surrender (the
kaishaku) is the surrenderer's lost fight. There is no clock in versus,
so a fight never ends on time.

Online the **host's** `match_rule` and `match_count` are where both
players' stage pages start; either player's Circle and Start change it
there, as on one console, and both PCs keep the same score.

### Crew

A crew battle: each player picks a crew of fighters and weapons, and
they are his lives. The first to put every fighter of the other's crew
down wins.

**Picking the crew.** Choose Crew and its size on the Battle type page;
then the character select comes up once for each place of your crew,
first to last, the cursor where you left it, with a strip at the foot of
the screen showing both crews so far and the place being picked: pick a
fighter and a weapon each time. **Every fighter of a crew is a different
character**: one your crew already has cannot be picked (Cross only
sounds), and the select shows it dimmed, or locked when both crews have
it. Weapons may repeat. A crew is no bigger than the characters you can
pick (six on a new save; more as you win them, or with "Unlock
everything"). After the last place, the stage (where the mode has a
stage page), and the first fight. Triangle on the character select,
before you have picked for that place, goes back to the place before;
on the stage page, back to the last place's weapon.

With `menu = original` the crew is picked after the stage page, as
before: your first fighter and weapon are the crew's first, and the
character select comes back for each place left; the fighters are all
different there too.

**The fights.** Each fight is the two crews' fighters in play: the
first of each to begin with. The fighter who falls is out, and the next
of his crew comes in. The winner stays, with the same fighter and
weapon and the wounds he ended the fight with, and starts the next fight
at the stage's own starting places, as any fight starts; the fighter who
comes in is unhurt. A draw (both fall) puts a fighter
out of each crew. A surrender (the kaishaku) is the surrenderer's lost
fight.

**Winning.** The match ends when a crew has no fighter left; if both
run out at once (a draw on both last fighters) the match is drawn.

**On the screen.** Over the fight, a pip for each fighter left in each
crew, at the top. After each fight a card shows both crews in full,
those out struck through, who took the fight, who comes in and who stays
wounded; at the end, whose crew won (or the draw).

**After the match** the result's card, and then the **main menu**: a
crew battle is a whole session. **Versus the CPU** is one crew match
against the CPU's crew, led by the game's own first opponent, the rest
of it drawn at random from the run's opponents, all different
characters, with a weapon each as the game would give them; win or
lose, the main menu after it.

**Online** the host's rule holds, and each player picks his own crew on
his own PC, as on one console. When the match is over, both go back to
their main menu and the session ends; in a room of several, back to the
room for the next match.

## Two on two

Versus, Vs. CPU and online can be fought **two on two**: four fighters,
two teams, **each fighter a character and weapon of his own**. Each side
picks its fighter and weapon on the character select as for one on one,
then the grid comes up again (the strip under it says *pick the
partner*) and each side picks its **partner** and his weapon: any
fighter, the same as the first or another. The second of each team is
the CPU's, or played from the **third and fourth pads** (the third
controller plugged in is player three's, the team of player one; the
fourth is player four's, with player two), and then players three and
four pick their own fighters on that second grid. Versus the CPU, the
CPU's partner is drawn from the run's opponents. The partner's voice is
his first's, the one thing of his that is not his own.

**Choosing it.** On the Battle type page before the character select
(ReBushido's main menu) the third row, **Fighters**: One on one, Two on
two (CPU partners), or Two on two (four players); Up and Down go between
the rows, Left and Right change one. It goes with Single fight, Stock and
First to (each fight is the teams'); not with Crew, whose row is not
shown. The settings menu's **Teams** (`teams = one|cpu|pads` in
`rebushido.cfg`) is where the page starts, and what a mode with no page
plays. Versus the CPU, the CPU's team is the opponent and a partner of
another character, and your partner the CPU's or player three's.

**Fighting.** Each fighter has an enemy he faces and walks towards, as
in one on one; **R2 turns him to the other enemy** (a controller's
right trigger, pulled a third of the way; remapped as every button is:
`p1.r2 = ...`, or the settings menu's Controls), and he turns to face
him at once, standing or walking, and runs (L1) by him. When his enemy
falls, or is held in a blade lock or a throw by your partner, he turns
to the free one by himself; the CPU turns to the nearer one. Every blow, guard and one-hit kill works on either enemy,
and a swing meets whoever it reaches; team mates' blades pass through
each other (no friendly fire), and team mates do not stand in each
other. A blade lock or a throw is between two: while it lasts neither
of them strikes or is struck by anyone else. There is no giving up
(Select) in two on two. The camera keeps all four in view. Fighters
start every fight unhurt (Stock does not keep wounds in two on two).

**On the screen**, light: under the counter at the top, each team's
fighters (1P and 3P, 2P and 4P, or CPU) with a pip that empties as one
falls; over each fighter's head a small tag of his number in his team's
colour, and under it the numbers of the players who have him as their
target. A **team loses when both its fighters have fallen**; then, as in
one on one, the replay (of the last to fall and his enemy), the
winner's view and the menu, or the match's card.

**Online** the host's choice holds, and the partners are picked at the
second grid as offline. In a session of two players each player's
partner is the CPU's (each picks his own); in a session of **four players** (four
PCs, or two on each of two: "Four players online" below) every fighter is
a player's, players 1 and 3 one team and 2 and 4 the other. In a room of
several the matches are the room host's, and spectators watch all four.

## Training

**Training** on the main menu's Singleplayer page is a page of its own:
**Training**, a fight
against a dummy; **Classic Training**, the game's own training (its two
kinds of practice, as the original has them); **Training Options**, the
settings menu's *Training* page; and **Back**, to the Singleplayer
page.

Training is a versus fight with nothing of the fight changed: the same
moves, wounds and kills. Pick your fighter and weapon, then the dummy's
(the first pad picks both; Triangle with nothing of the dummy's picked
takes your own pick back), then the stage. There is no match rule, and
the fight never ends by itself: two seconds after a kill both fighters
start again where they stand, as a fresh round, and the wins are
counted. Leave by the pause menu (Start): **Return to Character Select**
or **Return to Main Menu**.

The dummy is the second fighter, played only by what training gives the
second pad, as a player's pad would be. **Dummy** in the settings says
what it does: **Stands**; **Guards**, pressing the attack button the
game's CPU answers that kind of attack with a frame before your blow can
land (as the game has it, a blade met by a blade), but only a blow that
would reach it: before it answers, the fight is played on unseen to see
where your blade goes, and a blow that would touch neither its body nor
its blade (swung from too far off) it lets go by. What you throw at it
it meets the same way: the thing's flight is played on unseen, and one
that would land it meets with an attack begun as it arrives, which beats
it aside; one that falls short it lets go by. Or **Plays back** what you
recorded for it, round and round.

Hold **Select** (Right Shift on the keyboard, Back on a controller) and
press:

| | |
|---|---|
| **Cross** | record the dummy: your pad now plays the dummy's side and is kept in the slot (up to a minute); Cross again stops |
| **Circle** | play the slot back from its start (once, if the dummy stands or guards) |
| **L1** | keep this moment |
| **R1** | put the kept moment back: both fighters, the dummy's playback, everything of the fight, as it was |
| **L2** | slow motion on and off |
| **Triangle** | freeze the fight, and run on |
| **Square** | a step of one frame (it freezes first) |

Nothing you press with Select held reaches your fighter. While the fight
is frozen or slowed, what you press is kept for its next frame, and
Start still pauses. The recordings and the kept moment last until the
program closes; a recording is kept in the slot the settings say.

Over the fight: both pads' presses, newest on top, each with the frames
it was held, the direction as an arrow and the buttons as their shapes
(**Input display**); a line at the foot of what training is doing; and
the **Hit areas**: every point of each body as a disc where a blade
wounds, with a red core where it kills (the head, the chest, the hips),
the arms and legs in their own colours, and each weapon's blade from the
hand to its point (and a second sword's), red while it is in its frames
of hitting, with what it was tested by that frame: the game tests a blade
not where it is but over the stretch it swept since the frame before,
two triangles (four where its point moved far), and those are drawn
shaded as the test made them (a pole arm's shaft in grey, a second
sword's in violet), and a gun's shot as a yellow line. What is thrown
too: a thrown weapon's stretch since the frame before, which the game
tests against the discs, as a pink line with a dot where it is now, and a
handful of dirt as a sand-coloured disc of how near it catches the other
fighter (it grows as it flies), with a dot at the point of his it is
measured to.

The *Training* page of the settings menu (from Training Options, or the
pause menu's Select):

| Setting | Values | What it does |
|---|---|---|
| `training_dummy` | `stand`, `guard`, `playback` | What the dummy does |
| `training_slot` | `1` to `4` | The slot recorded into and played back |
| `training_random` | `off`, `on` | Playback plays a random slot of those recorded, a new one each time round |
| `training_slow` | `2` to `8` | Slow motion shows each frame so many times |
| `training_inputs` | `on`, `off` | The input display |
| `training_hit_areas` | `on`, `off` | The hit areas |

No replay is kept of a training fight, and training is not offered
online.

## Tournament

**Tournament** on the main menu's Multiplayer page runs a local
tournament on one PC: two
to eight entrants, each a player or the CPU, in a bracket of single or
double elimination, every match played under one of the match rules.

**Its page** (in the settings menu's look) has the tournament's four
settings and then a row for each entrant:

| Row | Values | What it does |
|---|---|---|
| Entrants | 2 to 8 | how many (`tournament_entrants`); where they do not fill the bracket (3, 5, 6, 7) the top seeds have byes, a first round they do not play |
| Elimination | Single, Double | out at the first loss, or at the second (`tournament_elimination`) |
| Seeding | Drawn, In order | the seeds drawn at random, or the entrants' order, the first the top seed (`tournament_seeding`) |
| Each match | One fight, First to 2, First to 3, Stock 2, Stock 3, Crew 2, Crew 3, Crew 5, 2 on 2 (one fight, First to 2 or 3, Stock 2 or 3) | each match's rule (`tournament_match`); "One fight" is fought again on a draw, so every match has a winner; Crew N is a crew battle of N fighters a side, and 2 on 2 makes each entrant a team of two (both below) |
| 1. ..., 2. ... | | each entrant: **Left** and **Right** say who plays it (Player 1's to Player 4's pad, or the CPU: the game's own, Novice, Adept, Veteran, Master); **Cross** opens its own page |
| Begin the tournament | | draws the bracket (a tournament kept, below, is let go) |
| Resume | | only where one was left unfinished when the program closed: its bracket as it was (above the entrants) |

An entrant's page has its **Name** (Cross, then type; Enter keeps it),
**Played by**, and for a CPU its **Fighter** and **Weapon**: one of the
fighters with blades, or Any (drawn for each match from the six a new
save has), one of the six blades or Any. A player always picks his
fighter and weapon at the select screen. Two entrants cannot be played
by the same pad.

**Between matches** the bracket is shown: each round's matches, the
winners in white, the next match lit, the line from each match to where
its winner goes, and the champion's box; with double elimination the
winners' bracket on top with the grand finals beside it, the losers'
bracket under it. **Play the next match** plays it; **Leave the
tournament** (press it twice) ends it there, and nothing of it is kept
(closing the program instead keeps it, to be resumed).
Escape or Circle goes to the main menu's Multiplayer page, whose
Tournament brings the
bracket back; choosing another mode there leaves the tournament.

**A match** with a player in it goes to the select screen of versus:
each player picks with his own pad (a player is always the first side
against the CPU), the CPU's side is picked for it, and a player picks the
stage. A match of two CPUs goes straight to its fight, on one of the open
stages the CPU's levels were measured on; Start on any pad pauses it, and
the pause menu's Return to Main Menu leaves the match unplayed (it is
offered again). Each match is a match of the rule chosen (the lives or
the score over the fight, the card between fights), and when it is
decided the game goes back to the main menu and the bracket.

**Crew** (Crew 2, 3 or 5): each match is a crew battle (Match rules,
"Crew"). A player picks his crew at the select screen, place by place,
no character twice; the CPU's crew is picked for it on the same screen,
its set fighter and weapon first and the rest drawn, no character twice.
A match of two CPUs goes straight to its fights with both crews drawn.
Where both crews' last fighters fall together, nobody is out: the two
fight again, as often as it takes (sudden death), so a crew match always
has a winner.

**2 on 2** (one fight, First to 2 or 3, Stock 2 or 3): each entrant is a
team of two, and every fight is two on two (Two on two, above). An
entrant's page has a **Partner, played by** row as well (a pad, or the
CPU at a level, with its own **Partner's fighter** and **Partner's
weapon**); the entrant's row shows both, and a team without a name is
called "Player 1 and 3", "Player 1 and CPU" or "CPU N". No pad may play
two of the fighters. At the select screen each team's first picks at the
grid, then the grid comes up again for the partners: a player partner
picks with his own pad, a CPU partner is picked for. In the fight each
player plays with the pad the page gave him. A match of two
CPU teams goes straight to its fight of four. A team with a player and a
CPU has the player first. Not in a room's tournament.

**Kept and resumed**: a tournament not finished is kept in
`rebushido-tournament.txt` beside your settings each time a match is
decided. Close the program in the middle (even in a fight) and the
Tournament page offers **Resume** the next time: the
bracket, the results, the entrants and the dice as they were; a match
that was being played is played again from its start. Leaving the
tournament, finishing it or beginning a new one lets the kept one go.

**Double elimination**: a first loss sends an entrant to the losers'
bracket, a second loss is out. The grand final is the winners' bracket's
champion against the losers' bracket's; if the losers' champion wins it,
the winners' champion has his first loss and a second grand final (the
reset) decides it, so nobody is out without losing twice.

**The places**: the champion first, the final's loser second; in single
elimination the semifinals' losers third, the quarterfinals' fifth; in
double elimination the losers' final's loser third, the round before
fourth, then fifth and seventh in pairs.

**The record**: when a tournament is over, it is kept in your record
(Options, **Stats**, **Tournaments**): when, how many, the rule, the
champion, and every entrant's place. The fights you play in it count in
your record as any versus fight does (also under **By mode**,
*Tournament*); a match of two CPUs counts nothing there, but is a match
of the tournament's result. A match between two players counts in each
one's record (Player 1's, Player 2's, ...: the pad he plays with; "Stats"
below). A tournament left (Leave) is not kept; one the program closed on
is (above, "Kept and resumed").

### A tournament in a room

A **room of several** (Online Play, below) can hold a tournament too.
Its host chooses, on the room's page:

| Row | What it does |
|---|---|
| Begin a tournament | the room's players (everyone in it who plays, not the spectators) and the CPUs below, seeded at random, in a bracket; the bracket's page comes up |
| Its bracket | single elimination with one fight a match, First to 2 or Stock 2; or double elimination with one fight or First to 2 |
| Its CPUs | none, or as many as fill the bracket's eight: each at Adept, its fighter and weapon drawn for each match |

Once it is on, the row is **Tournament** for everyone, and shows the next
match or the champion; Cross on it shows the bracket (the same page as a
local tournament's). Each match is played by its two entrants, one
after another, while everyone else in the room watches it, live, as the
room's spectators watch any match; nothing has to be pressed between
matches. A match against a CPU is played against the host's PC, which
plays the CPU (or another member's, where the host is the CPU's
opponent); you pick your fighter and the stage as against the CPU on one
PC. A fight with the CPU in it that goes on three minutes with neither
fallen is judged (the less wounded wins), as two CPUs' are on one PC:
the room waits on each match.

**Leaving**: a player who leaves his match in the middle (F1 or Escape
twice), or the room, loses that match; one who has left the room is out
of the tournament, and each of his later matches is won by the other
without a fight. A match that could not be met is played again. If the
host leaves the room, the tournament ends there.

When it is over, the champion is shown on the room's page and the
bracket's, and the tournament is kept in each player's record, as a
local one is, and in a spectator's (Options, **Stats**, **Tournaments**:
"a room's:", and your place where you played); the fights you played
in it are counted as the room's, under *Tournament* too. A match of the
CPU's that your PC only carries (it plays the CPU's side for others)
counts nothing in your record.

**Two on two.** In a room opened with *Room for: several, matches of
four*, the tournament is of teams: Begin pairs the room's players in the
room's order (the first with the second, the third with the fourth, one
left over with a CPU at Adept), and each of *Its CPUs* is a team of two
CPUs. Each match is a fight of four, one PC each, the two teams' four
players (and, for a CPU, a member who is not in the match, whose PC plays
it), the rest watching. You and your partner are always on one side,
whichever places the room gave you; each picks his own fighter at the
grid, the first of a team first. If one of a team leaves the match or
the room, the team loses that match (the CPU does not play on for him),
and each of its later matches is won by the other team without a fight.
A match of four needs four members in the room.

## Everything unlocked

**`unlock_all = on`** (the settings menu's "Unlock everything"; off with
nothing said, and `--unlock-all` on the command line) opens everything
the game keeps behind its progress, for trying every fighter:

- every hidden fighter on the select screens: the fourteen of the twenty
  named fighters an empty save has not won, in every mode that offers
  them (the two gunners among them, Tsubame and Katze, are offered by
  versus, group battle and link mode only, as in the original), and the
  two clans' last fighters, the crests beside the grid, in versus mode,
  the only mode that has them;
- versus the CPU's full run: the gunners and the clan's last fighter
  among the opponents, and the ending after the twentieth;
- **slash mode** on the main menu's Singleplayer page, which the game
  opens once all six
  stories have been finished.

The weapons are not behind any progress: each fighter has his clan's
five, or his gun, whatever the save says. **Nothing of it is written to
the memory card**: the game reads the save as if everything were won, and
the save itself keeps only what you have won, so a save made with the
setting on (after a story, a chanbara run, or from the game's own options page)
writes your own progress and nothing more, and turning the setting off
puts everything back as your card has it. It takes effect at the next
screen that reads it: a select screen as it opens, and the main menu the
next time it is shown. Online, the host's setting is both players'.
## More pictures a second

The game steps 30 times a second in a fight and 60 in the menus, as the
console does, and it has to go on doing exactly that: it is the same
game. So a higher frame rate is **more pictures of the same frames**,
not more frames. The renderer keeps the scene of the frame on show and
the scene of the frame after it — which the game has already worked out,
because the console shows a frame one blank after it is drawn — and
draws the scene again at any point between the two, every corner moved
part of the way as the camera's own projection would move it. The HUD,
the clock and the menus stay at the game's own rate, where they belong.
**Nothing is guessed ahead and nothing is held back: a picture is never
later than the port's frame on show**, so this adds no input lag of its
own; what lag there is, and what cuts it, is the next section.

| | | |
|---|---|---|
| `frame_rate` | `original`, `display`, a number | `original`, which is the default, draws one picture a vertical blank — the console's 59.83 a second, exactly as the window did before. `display` draws as many pictures a second as your screen shows, so 144 on a 144 Hz screen. A number asks for that many. `--frame-rate original|display|N` says it on the command line. It needs Graphics Remastered; with Original it does nothing. |

The counter in the corner (F3) shows both rates: `143.8/30.0` is 143.8
pictures a second of a game stepping 30 times a second.

**Why `original` is still the default.** Everything about it has been
measured and nothing about it has been *seen*: the pictures between two
frames were written to files and held to the two they lie between, but
nobody has yet watched them move on a screen ([`PORT.md`](PORT.md),
"More pictures a second"). Turn it on and tell the owner how it looks.
What may show: a weapon or a spark that appears or vanishes between two
frames waits for the next frame rather than fading in, and a camera cut
shows the console's own picture until the cut is over.

The lighting Remastered has is the game's own, worked out at each pixel
where `smooth_light` asks for it, and the fighters' shadows where
`shadows` asks for them (above); new lights of its own it does not add
([`ROADMAP.md`](ROADMAP.md), item 7).

## Loading

The port reads your disc image as fast as the PC reads a file, so a
load is not the drive's time but the game's own way of waiting for it:
a fixed number of the console's blanks for each file, about 0.6 seconds
a file at the console's pace, eleven files before a fight.

| | | |
|---|---|---|
| `quick_loading` | `on`, `off` | `on`, which is the default: the blanks in which the game waits for the disc behind its loading picture (the map and the title, or a black screen) are **hurried through**, not shown one by one at the console's 60 a second; a fight's load is then a blink rather than six seconds. A loading screen you read -- story mode's card of the next stage, the team battle's scores -- stays up two seconds before its load is hurried. The fighters' own models (Remastered) are read during the load too, not at the fight's first frame. `off` shows every blank, as the console's pace. **Nothing the game computes changes** either way: it is the same game, its fades and its timings are its own, and online both players still meet at every load. `--quick-loading on|off` says it on the command line. |

## Input lag

From a press to the picture that shows it, the window now takes about
two of the game's frames less than it did, and less than the console
itself ([`PORT.md`](PORT.md), "Input lag"). Three things do it, and all
three are on with nothing said:

- **The keys and controllers are read again just before the game takes
  its input**, not only at the vertical blank before it. Nothing to set:
  in a fight the press is taken a blank (17 ms) sooner, in the menus most
  of one.
- **`run_ahead`**, `0`, `1` or `2` (`1` with nothing said; the settings
  menu's window page, "Run ahead", at once): before each of the game's
  frames the port runs the next one or two, with what you hold, keeps the
  picture they leave, and puts the game back where it was; then the
  frame runs as it always did, heard and paced, and that picture is what
  is shown meanwhile. The game puts a frame on the screen two of its
  frames after it reads the pads (a fight's frame is two blanks), and
  the port draws a frame at once, where the console takes the frame's
  time to draw it: so the picture shown is **never a guess**, it is the
  frame the game will show, earlier. Each frame ahead is 33 ms sooner in
  a fight and 17 ms in the menus. **What the game computes is exactly
  the same** with it on or off: the sound is the game's own as it was,
  a memory card is written only by the game's own frame, and online play
  turns it off (it has its own way with time). What it costs is the
  processor's time, the game's work done two or three times a frame;
  with the pictures between frames on, at `2` the second frame ahead is
  what they move towards, and that one is a guess: where you press,
  the picture moves to the frame with the press in it when it comes.
  If the counter (F3) shows the speed under 100% on your PC, `1` costs
  half as much.
- **`low_latency`**, `on` or `off` (`on` with nothing said; "Low
  latency", at once): each picture waits for the graphics card to have
  drawn it and the swap to be made before the next is begun, so no
  picture waits in the driver's queue behind another. `off` lets the
  driver queue them, which may be smoother on a PC that is only just
  fast enough.
- **`late_input`**, `on` or `off` (`on` with nothing said; "Late
  input", at once): where a frame's first picture would be ready before
  the screen's refresh that shows it, the port waits out the difference
  first and reads the keys and controllers again just before the frame
  is worked out, so a press made meanwhile is in that picture. The
  picture comes at the same refresh as before, and the game is the same;
  in a fight about 1 to 3 ms sooner (measured at 60 and 144 Hz), in the
  menus up to 4. It needs `run_ahead` 1 or 2,
  `vsync` and `low_latency` on. About one frame in a hundred is then a
  refresh late for its picture, a picture held once more; `off` if that
  is ever seen.
- **`cpu_prefer`**, `auto` or `off` (`auto` with nothing said; "Larger-cache
  cores", the next start): on a processor whose cores are on two dies
  and only one of them has the larger cache (AMD's Ryzen 9 7950X3D,
  7900X3D, 9950X3D and 9900X3D: 3D V-Cache on one die), the game's own
  work runs on that die's cores, where it is quicker. On any other
  processor (one die, two dies alike, Intel's P and E cores) nothing is
  changed and the system decides as ever; the log says what was found.
  Where the game runs changes how soon a frame is ready, never what it
  computes.

What only your screen and PC decide, and what helps there:

- **Full screen (F11), not a window.** A window, a maximized one
  included (2,560 by 1,369 on a 2,560 by 1,440 screen is one), is
  composed with the desktop by Windows, which can hold each picture for
  a refresh of the screen. Full screen lets the driver put the picture
  up itself.
- **`vsync = on`** waits for the screen's refresh, and is the one to
  use. A step of the game that runs long no longer waits for the screen
  as well: a blank more than a refresh late shows no picture of its
  own, so a slow moment costs a refresh of the picture and not the
  game's pace or the sound (on the owner's RTX 3090 at 85 Hz, with the
  processor's work near a blank, a fight let time go 2 times in 40
  seconds with `on` and 19 times with `off`; [`PORT.md`](PORT.md),
  "Pacing on a real display"). `adaptive` waits too, but shows a picture
  that missed its refresh at once, torn, where the driver can; `off`
  shows each picture as soon as it is drawn, sooner by up to a refresh,
  and tears every one.
- A screen's own processing (its "game mode") and the graphics driver's
  own low-latency setting are outside the program.

## Mods

A folder `mods/` beside the program holds mods: each a folder of its
own, whose files stand in for the game's. The program comes with two,
drawn by Graphics Remastered. `mods/english/`: **the main menu in
English** (Story Mode, Vs. CPU Mode and the rest in place of 決戦の間 and
the others); `english = off` leaves it out ([`MODS.md`](MODS.md), "The
English menu"). `mods/ui/`: **the sharp menus**, the pause menu, the
menu after a fight, the main menu's captions, the select screens' titles
and the group battle's page lettered again in a font, sharp at any size;
`ui = off` leaves it out ("The sharp menus").

**Every other screen at a higher resolution, the stages' textures and
the fighters** are mods made from your own disc, since they are the
game's own pictures and models made anew and are not the project's to
give. The package for Windows makes them itself the first time it starts
with your disc ("The first start", below): `mods/art/` (the menus, the
select screens' portraits, the loading screens, the captions and the
fight's counters, every 2D texture six times larger, the pictures and
the painted backgrounds and maps by a learned upscaler, Real-ESRGAN, on
your graphics card where it has Vulkan, and by plain smoothing where it
has not), `mods/stages-hd/`
(every stage's textures four times larger) and `mods/fighters/`
(every fighter's model with his elbows and crossing layers mended). From the
repository the same three are made by `tools/port_art.py`,
`tools/port_stage_hd.py` and `tools/port_models/` ([`MODS.md`](MODS.md),
"The art mod", "The stages' pages made larger"), into `tmp/mods/`, to be
copied into `mods/` beside the program. The first kind is
**replacement textures** for Graphics Remastered: the menus, the pause,
the fight's counters and the boot logo redrawn at any size.
`--dump-textures FOLDER` writes the game's textures out as PNGs to make
them from; `--mods FOLDER` reads them from somewhere else, and `--mods
off` or `mods = off` runs without. How to make one, and how a texture
is named: [`MODS.md`](MODS.md).

A mod's **music** (`music/`, `.ogg` or `.wav`) is heard in place of a
piece of the game's, faded and stopped as the game fades and stops its
own; `--dump-music FOLDER` writes each piece as it plays, named as a
replacement must be, and `music_mods = off` (the settings menu's
"Mods' music", at once) plays the game's own. A mod's **stage files**
(`stages/`) are read in place of the disc's: `--dump-stages FOLDER`
writes them all from your disc to begin from. A stage mod can change
how fights play on it, so both players of a netplay session need the
same ones. [`MODS.md`](MODS.md), "Music" and "Stages".

A mod's **weapons** (`weapons/`) are new weapons on one of the game's:
on the weapon select, **L1** and **R1** on a weapon go round it and the
mods' weapons made on it, a line under the row saying which, and Cross
picks it. A weapon may have its own model in the remastered picture and
a motion file of its own. The program ships one to try, a studded war
club on the katana: set `enabled = yes` in `mods/kanabo/mod.txt`. Both
players of an online session need the same weapon mods, or the session
is refused and the page says why. [`MODS.md`](MODS.md), "A mod's weapon
on the select screens".

### The first start

The first time the package's `rebushido.exe` starts with a disc, before
the game's window opens, it makes those three mods from the disc, with a
screen of how far it has come ("Preparing the remastered art from your
disc... 1/3", the step, a bar and the time). It plays the game itself
with no window shown to see every texture (so the graphics card works
and a fan may spin up), then makes each larger with the Python the
package carries in `prepare/`: nothing is installed and nothing is
downloaded. It takes about three and a half minutes on the PC it was measured on
and needs about 500 MB free while it works. **Escape** (or B on a
controller) skips it and the game starts with what is done; the next
start goes on from there. Once made, the mods are made again only for
another disc image or another version of the program; a folder of
`mods/` deleted is made again at the next start, and one of your own
(a `mod.txt`, no `made-from-disc.txt`) is never written over.
`disc_mods = off` (the settings menu's Mods page, "Mods made from your
disc") never makes them, and `rebushido.exe --prepare-only` makes them
and ends. [`MODS.md`](MODS.md), "Made from your disc".

## Playing online

Two players on two PCs play versus over the internet or a home network,
with **rollback netcode**: your own presses count at once (after a
delay of a frame or two you choose), the other player's are guessed
until they arrive, and where a guess was wrong the game puts itself
right in a moment ([`NETPLAY.md`](NETPLAY.md), sections 12 and 13). Both
players need the **same build of ReBushido** (the same version, for the
same system, 64-bit with 64-bit) and an image of **the same disc**; the
two programs check both before anything starts, and say what differs.
The way the two PCs reach each other is the program's to find: a room
at the lobby is all either player has to choose.

**Online Play** on the main menu's Multiplayer page opens the online
pages, pages of the
game's own look (its Option Menu's, as the settings menu's), with the
main menu's music playing on under them and the game's own menu sounds.
Up and Down choose, Enter or Cross takes a row, Escape or Circle goes
back; a controller's buttons work as on the main menu. While you wait
for the other player the music goes on too. Nothing starts again: the session begins in the program
you are playing, and when it ends you are back where you were.

- **Quick Match** joins the first open room at the lobby that is your
  kind (the same setup code) and has no password, or opens a room of
  your own and waits if there is none. Two players who both take Quick
  Match meet.
- **Host a room**: a room at the **lobby** (a small server of the
  project's; the owner's is built in, and the settings menu's Play
  online page has *Lobby server*), its name (yours if you give none)
  and, if you like, a password; then *Open the room*. The page says
  **Waiting for a player**, with the room's **code** in large letters
  for a player who would rather type it, and what your router said of
  its port.
  *Room for* makes it a **room of several** (below), and *Rotation*
  says who plays next in it.
- **Browse rooms** lists the rooms: the room's name, its host, its
  players (of eight in a room of several, marked `[several]`), whether
  it is locked, its **ping** (about the round trip between you and the
  host: yours to the lobby and the host's, added), how long it has been
  open, and, for a room you cannot join, why (another version, build,
  disc image or gameplay mods). Enter joins one, asking first for a
  locked room's password. *Look again* asks the lobby again.
- **Join by code**: the six letters and digits the host reads out.
- **Join by address** (advanced): no lobby; type the host's address
  and port, or *Host here* at your port (below).
- **Ranked**: matches the lobby finds you, rated on a ladder ("Ranked",
  below).
- **Your name**: what the lobby and the other player see (and the ladder).

Anything typed is typed on the keyboard, or, with a pad, on the
keyboard drawn on the page: Cross types the key under the cursor,
Square deletes, Triangle changes between capitals and small letters,
Start (or the key *Done*) keeps it, Circle leaves it.

**The lobby before the fight.** Once the two have met and the host's
memory cards have come, both pages show **Ready to fight**: both
players' names, which of you is player 1, and that your setup codes
match. Each says *Ready* (or *Leave*); when both are ready the game
starts from power on on both PCs and goes by itself to the versus
select screen. *Leave* in the lobby, or Escape while you wait, takes
you back to the online pages, and the other player is told.

The password is kept only while the program runs and never goes over
the network: the host's program gives the lobby a salted hash of it,
and the joining one proves it knows it by answering a fresh challenge
(NETPLAY.md, section 14).

The settings menu's *Play online* page (F1) has the same ways with
every advanced choice (the port, the delay, the router, the lobby
server); its *Open the room now*, *Host now* and *Join now* begin the
session in the program too.

**The way between you is found by itself.** Once the lobby has
introduced you, both programs try every way at once and take the best
that works: IPv6 directly, the host's router port it opened, a hole
punched through both routers, or, in the last resort, the lobby passing
the game's datagrams on (a little more delay). The line at the top of
the window says which, with the round trip. No VPN or other program is
needed.

**By address, the advanced way:** the online pages' *Join by address*,
or the settings menu's page. *Host by address* waits at a port of
your PC (7845 if you change nothing), asking the router to open it as a
room does; *Join by address* types the host's address and port (Enter
on the row, then type; `203.0.113.7:7845`, or IPv6 as
`[2001:db8::7]:7845`; Enter again keeps it). *Your address for the
other player* asks the router (or the lobby) what the internet sees you
at. Where neither router can be opened, both can still punch through:
each sends the other their address, the host types the joiner's into
*The other player's address*, and both start at once.

Or from the command line:

```
rebushido --lobby 135.181.108.74:7845 --room "Tatara" --room-password sesame
rebushido --lobby 135.181.108.74:7845 --join KGGRRY --room-password sesame
rebushido --host 0.0.0.0:7845                 by address: the host
rebushido --join 203.0.113.7:7845             ... and the other player
rebushido --lobby 135.181.108.74:7845 --room "Fours" --players 4
                                              four players, a PC each
```

**Check you can meet first:** `rebushido --check-online` prints your
**setup code**, as `P10-RN1C-NYZ2-3ER0` (the protocol, then the build,
the disc and the gameplay mods); the online pages show it in their
corner, and the settings menu's Play online page on
its last row. Send each other your codes by message: the same code
means you can play. A disc image is told by its contents, not its file:
two dumps of the one disc have the same code however they were made
(NETPLAY.md, section 14).

**Turned away?** The window says why, in words, on both screens:
another build, version, disc image or gameplay mods (with your setup
code to compare), a wrong password, a full or closed room, an
incompatible room, nobody answering at the address, a lobby that does
not answer, or a player who stopped answering. The online pages say
it and stay up; OK, and you try again or go back to the main menu. The
log has it too. (A session started from the command line, below, shows
the message and then ends, as before.)

`--net-delay N` on the host's line sets the delay, 0 to 8 frames (2 if
nothing says); it is both players'. *Through: This PC alone* on the
page, or `--host 127.0.0.1:7845`, is for trying it with two windows on
one PC.

**The firewall.** The first time you host or join, Windows Defender
Firewall asks whether rebushido.exe may use the network: allow it on
Private networks (and Public, if Windows has yours marked public).

**Then:** the host's memory cards are sent to the other player, and
both play on them: the fighters the host has unlocked, the host's
button layouts in the game's own options, the host's ReBushido settings
(Bugfixes among them), and the host's `unlock_all` and
`stage_select_everywhere`. Nothing of the session is saved to either
player's cards. The game starts from the beginning on both PCs and goes
by itself to **versus character select**, where you both choose at
once, as on one console; the host picks the stage. After a fight the
game's menu offers a **rematch**, the select screen again, or the main
menu, or plays a Stock or First to match (the host's `match_rule`;
"Match rules" above), which goes from fight to fight by itself and
back to the stage select. **The main menu leaves**: going back to the main menu after a
fight (or Triangle on the select screen before either has chosen) ends
the session for both players at the same moment, and each is back at
their own main menu, with their own memory cards, unlocks and settings,
where they were before they went online; the online pages say the
session is over. In a fight Start does nothing: there is no pause
online. The opening movie is skipped.

You play with your own keys or controller, whichever player's they are
in your settings: the host is player 1 and the other player 2 in the
game. A line at the top of the window says who you are, the **ping**
(the round trip to the other PC), the longest **rollback** of the last
seconds (frames the game went back and ran again) and the **delay**; or
that it is waiting for the other player. **To leave in the middle of a
fight**, press **F1** (or Escape, or a controller's guide button): the
line says *Press F1 or Escape again to leave the fight*, and a second
press within three seconds leaves it. The other player wins it, both of
you are back at your own games, and the online pages (or the room's
page, in a room of several) say so. Closing the window
leaves too; the other player is told and is back at their own main menu
(in a session started from the command line, they play on alone). If
nothing is heard from the other PC for 15 seconds, the session ends the
same way, and the pages say why.

**If the two games fall out of step** (a desync: the two PCs' games
have come to differ, which should not happen, and each of you would see
a fight of his own), the session goes on and the line at the top says
*The game fell out of step with the other player's | F5 or hold Select:
resync now | by itself in 3 s*. Press **F5** or **hold Select** a second
(on a controller, Back), either of you (or anyone's, with four players),
or wait three seconds: the game stops a moment (*Resyncing:
the host's game is coming*, with how much of it has come, a second or
two; a few through the lobby's relay), the host's game is put on every
PC, and the fight goes on from there, *Back in step* on the line. If it
falls out of step again within twenty seconds it waits for F5 or
Select. Only if the host's game cannot reach you (nothing of it for 15
seconds) does the session end, as before. A spectator who falls out of
step with the players waits for the same and watches on, in a fight of
four as in one of two. The fight's replay keeps the resync and plays to
its end. A spectator who comes into a fight of four after its resync
watches it from the fight's start, through the resync.
The settings menu cannot be opened during a session (the other
player's game would have to stop too).

The draw distance is the console's online, whatever `draw_distance`
says, and the two games keep the faces the wider of your two pictures
shows: the two have to compute the same frame, whichever picture each
of you looks at. F2 still changes your own picture.

### Rooms of several

A **room of several** holds up to eight members, players and spectators
(NETPLAY.md, section 16). *Host a room* with *Room for: several* opens
one; *Browse rooms* or *Join by code* enters one. Its page shows every
member (who plays, who watches, who is in a match now, their wins and
their round trip to the lobby), the match now and the last result.

- **The rotation.** The lobby picks the matches from the members who
  play, in the order they came: with **a fixed turn**, A+B, then B+C,
  then C+A, and round again; with **the winner staying**, the winner of
  each match plays the next member waiting, and the loser waits at the
  end. The room's host sets it (*Rotation* on the room's page; *none*
  for matches beside it alone). When it is your match the page says so
  and the match begins by itself a moment later: no lobby, no Ready.
  A match is one fight, or the host of the match's Stock or First to
  match ("Match rules"); it ends where it is decided, and you are back
  on the room's page.
- **Watching.** Whoever is not in the match watches it live, from the
  start of its fight, as its players play it, a moment behind them; a
  member who comes in the middle of a fight sees it from that fight's
  beginning, run quickly up to where the players are. *Watch the
  matches* turns it off; F1 twice stops watching one. *Play in the
  rotation: no* makes you a spectator only.
- **A match beside the room's**: on the room's page, *A match beside*
  opens one of your own, and another member who is not playing takes it
  with *Join a match beside*. It is played as the rotation's are, while
  the rotation goes on, and can be watched too.
- **A tournament**: the host's *Begin a tournament* puts the room's
  players (and CPUs) in a bracket, and the rotation follows it until its
  champion ("Tournament", "A tournament in a room"). Meanwhile the
  rotation's own choice and *Play in the rotation* are the tournament's,
  and the host's page shows a match beside the room's of its own,
  waiting: that is the bracket's board, which nobody joins.
- *Leave the room* takes you back to the online pages; Escape on the
  room's page goes to that row, so that nobody leaves by a slip.

Each match is the host of the match's (its first player's) cards,
unlocks and settings, as any session is.

### Four players online

Four players play two on two, **each on a PC of their own** or **two on
each of two PCs** (a team a PC, as on a couch), every fighter a player's
(NETPLAY.md, section 18). The host is player 1 and its team mate player
3; on four PCs the others are 2, 3 and 4 in the order they come in (in a
room of several, the order of the match). The host's PC passes everyone's
presses on to the others, so each other player needs only a way to the
host, found as for two.

- **Host a room**, *Room for*: **four players, a PC each**, or **four
  players, two on each of two PCs**; then *Open the room*. Up to three
  others join it from *Browse rooms* (marked `[four]`, with how many of
  four are in) or by its code; the lobby before the fight shows how many
  are here, and the game starts once all are and everyone has said
  *Ready*. On a PC of two, the first controller (or the first player's
  keys) plays the first of its players and the second the other.
- **Quick Match** with *Room for* set to four players on four PCs joins a
  room of four that has room, or opens one.
- **A room of several** with *Room for: several, matches of four*: its
  rotation takes the first four who play, the first and third a team
  against the second and fourth, and the others watch.
- From the command line: `rebushido --lobby 135.181.108.74:7845 --room
  Fours --players 4` (or `--players 2x2`), the others `--join CODE`; by
  address, `--host 0.0.0.0:7845 --players 4` waits at 7845 and the two
  ports after it, and the others all `--join` the first (a second guest
  is sent on to the next port by itself).

The line at the top says `Online: player 3 of 4` (or `player 1 and 3 of
4`) and the worst ping among the PCs. **A player who leaves** the
fight, or stops answering for 15 seconds, on four PCs: the CPU plays
his fighter on (his tag says `CPU`, and the line says *Player 4 has
left: the CPU plays his fighter* for a few seconds), the fight and the
match go on for the other three, and the session ends for all at the
match's end; in a room's match the result is the match's as it was
played out. The same between the fights of a match of several (Stock,
First to): the card goes on without him and his fighter is the CPU's
from the next fight's start. If the host's player leaves, or it is
before the match's first fight (the select screen, the partners, the
stage) or on the menus after its last, or he was the last other player,
the session ends for everyone as before, and in a room's match the
leaver's team loses it. Of two on each of two
PCs, either leaving ends it. Everyone needs the same setup code, as for
two.

### Ranked

**Ranked** on the Online Play pages plays matches the lobby finds you and
rates them on a ladder (NETPLAY.md, section 17). Its page shows your
name, your rating and your place, your wins and losses, and what is
happening.

- **Find a ranked match** puts you in the queue. The lobby pairs you with
  a player near your rating and with a good connection, of the same
  setup code; the wider it looks the longer you wait. When it has, the
  page says who, and the match begins by itself a moment later.
- **The rule is fixed**: First to 3, on a stage the lobby draws for the
  match (the stage pages take it as they open), whatever your own
  settings. Fighters and weapons are yours to choose.
- **Who leaves loses**: leaving in the middle (F1 or Escape twice), closing
  the program or losing the network counts as a loss.
- **The result**: when the match is decided both programs tell the lobby,
  each signed with its player's identity. If the two agree the match is
  rated and the page shows your new rating. If they do not, the match is
  **disputed** and not rated, and your program sends the lobby the
  match's replays for the project's owner to check.
- **The rating** is Glicko-2: everyone starts at 1500, and a new player's
  rating moves a lot at first and settles (a `?` beside it means it is
  still provisional, about the first ten matches). It moves more against a
  stronger player and less against a weaker one.
- **The ladder** shows the top players, those around you, your last
  matches and everyone's (*Showing*; *The next eight* goes down the list).
- The same two players are rated against each other at most three times
  a day, and two players of one address are never paired.

**Your identity.** There are no accounts and no passwords: the first time
you open Ranked, the program makes your **identity**, a key kept in the
file `rebushido-identity.key` beside `rebushido.cfg`. The ladder knows you
by it, and your name with it; no other player can take a name you hold
(or one too like it).

- **Keep a copy.** *Back up your identity* writes a copy beside it,
  `rebushido-identity-backup-DATE.key`; put a copy somewhere else too (a
  USB stick, your cloud storage). Moving to another PC: copy the file
  beside its `rebushido.cfg`.
- **Lose the file and its copies, and your rating and name are gone**:
  the program makes a new identity, a new player at 1500. Nobody, not even
  the project, can give the old one back.
- **Give it to nobody**: whoever has the file can play as you.
- A damaged identity file is never replaced: the page says so; put your
  copy back, or move the damaged file away to begin again.

The lobby keeps your identity's public half, your name, your rating and
record and your matches' results for two years after you last play, and a
disputed match's replays for 60 days; never your address
(NETPLAY.md, section 17).

Online play has been tried on one PC between Windows programs and
between Linux ones, through every way of the lobby, and through the
owner's lobby server across the internet (NETPLAY.md, section 14); a
room of several of six programs on one PC (section 16); ranked matches
between programs on one PC (section 17); not yet between two players'
PCs.

## Replays

**Every fight is kept** as a replay, by itself: versus, versus the CPU,
the story, training, chanbara, team battles and online matches (from your
own machine; the other player keeps theirs). They go into `replays/`
beside the program, one file a fight, named by its date and its mode
(`2026-11-20_143005_vs.rbr`), about 220 KB each: the game's state as the
fight began, and every press of both players after it, so that the fight
is played again rather than filmed. Keep replays (the settings menu, the
game's page; `replays = off` in `rebushido.cfg`) turns it off.

**Watching one**: the settings menu (F1, or Options on the main menu),
Replays. The newest is at the top, with its date, both fighters and their
weapons, the mode, the stage and how long it was. Enter or Cross plays it
(from a menu, not in the middle of a fight), from the fight's loading
picture on, in your own picture settings (Remastered or Original, the lights, the
resolution); when it ends, or when you stop it, the game goes on where it
was when you opened the menu. While it plays:

| Key | Controller | What it does |
|---|---|---|
| Space, Enter or P | Cross, Start | pause, and go on |
| Right or `.` | D-pad right, R1 | one frame on (and pause) |
| Up or `=` | D-pad up | twice as fast, up to eight times |
| Down or `-` | D-pad down | half as fast, down to an eighth |
| R or Home | Square | from the start |
| K or End | Triangle | to a moment before the first cut |
| Escape or Backspace | Circle, Back | stop, back to the game |

The line at the top says where it is, the speed, and the keys. F1, F2, F3
and F12 are the window's as ever.

**From the command line**: `rebushido --replay FILE` plays one and ends
there; `--replay-check FILE` plays it as fast as it runs, showing and
playing nothing, and says whether it played the same as it was recorded
and who won the fight.

**A replay of another build** (a newer release, say) plays too, from the
same disc image and with the same gameplay mods (stages, weapons,
motions, arenas): a replay keeps the whole session from power on to its
fight, and another build plays that session again first, unseen (the line
says how far it is), then the fight. Where the new build's game differs
from the one that recorded it, the fight may go otherwise; the replay
then stops at the first moment it does and says so, rather than show a
fight that never happened. A fight of a session begun with a fight
already chosen, an online fight, or one after Bug fixes was changed in the
settings menu plays only on the build that recorded it. The Replays page
says why one cannot be played, and marks one of another build's. Each replay notes the state of the
game every second as it was recorded and the playback holds itself to
it; a difference (a "desync", which must never happen) stops it and says
so on the line and in the log.

**How many**: Replays kept (`replays_keep`, the newest 200) and Replays'
room (`replays_megabytes`, 500 MB) take the oldest away as new ones come;
0 keeps them all. Copy a replay out of the folder to keep it for good.

A fight that the program ended in the middle of is kept as far as it
went. A fight online is kept once both players' presses up to its end
are known; one the other player left in the middle of is not kept. A
fight in which the settings menu's Bug fixes was changed is not kept:
that changes the game without a press.

**A film of a replay, to share**: on the Replays page, Square (or Delete)
on a replay. The program plays it again by itself, with no window shown
and as fast as your PC goes, and writes the fight, picture and sound, as
a film into `films/` beside the program, named as the replay is. A row
at the top of the page says how far it is (and so does the line over the
picture once the menu is closed); Cross on that row stops it. The game
you were playing goes on meanwhile, untouched. Two rows under the
replays choose the film:

| Row | Setting | What it does |
|---|---|---|
| Film size | `film_size` | 1920 x 1080 (built in), 1280 x 720, 2560 x 1440 or 3840 x 2160 |
| Film picture | `film_picture` | Remastered, as your picture settings draw it (built in), or Original, the console's own |

On Windows the film is an **.mp4** (H.264 and AAC, made by Windows' own
encoders): it plays as it is in Windows' Media Player, in every browser
and in Discord. A fight of 16 seconds at 1920 x 1080 is about 20 MB, made
in about ten seconds. Elsewhere (Linux, or a Windows N edition without
its media pack) it is an **.avi** (Motion JPEG and the sound as it is),
which VLC and mpv play; it is large (about 430 MB for those 16 seconds at
1920 x 1080), and `ffmpeg -i film.avi -c:v libx264 -crf 20 -c:a aac
film.mp4` makes it an .mp4 to share.

The film is the fight: from its first frame to the end of the replay,
without the load before it and without the line of keys. Each frame is
one of the console's vertical blanks (59.83 a second, the rate the game
and its sound keep), so its sound is the fight's own, frame for frame.

From the command line: `rebushido --replay FILE --export OUT.mp4` (or
`.avi`, or `.gif`), with `--window 1280x720` for another size and
`--graphics original` for the console's picture.

## The replay theatre

A replay played from the Replays page is a theatre as well: besides the
keys above, the camera can be let loose, the HUD hidden, the time of day
turned, the fight gone to any frame, a still kept and a clip made. None
of it changes the fight: every frame is played as it was recorded and
held to the recording, and the picture is the fight drawn again from
where you put the camera.

| Key | Controller | What it does |
|---|---|---|
| C | left stick pressed | the free camera on (from where the game's was), or the game's camera again |
| W, S, A, D | left stick | the free camera forward, back, left, right (along the ground) |
| E, Q | | up, down |
| the arrows, or the mouse with its left button held | right stick | turn round the point looked at (while the free camera is on; otherwise Right is a frame on as above) |
| the mouse with its right button held | | slide the camera sideways and up |
| Z, X, or the mouse's wheel | the triggers | nearer, farther |
| N, M, or the mouse's wheel with Ctrl held | L1 held and the triggers | the field of view narrower, wider (20 to 100 degrees; the game's own is 45) |
| Shift held | | four times as fast |
| H | right stick pressed | the HUD hidden or shown (the game's and the window's own: the match strip, training's lines) |
| T | | the time of day: dawn, day, dusk, night, the stage's own, and back to the fight's |
| V | | a still: the picture alone, at the window's full size, as a PNG in `screenshots/` (`still-...png`) |
| `,` (or Left with the free camera off) | | a frame back (and pause) |
| `.` | D-pad right, R1 | a frame on (and pause) |
| Page Up, Page Down | | five seconds back, on |
| 1 to 9, 0 | | a tenth of the way on each, 0 the start |
| `[`, `]` | | the clip's first frame, its last |
| G | | a clip of the frames marked (or five seconds from the frame on show) |
| J (or Insert) | L1 held and Cross | a key of the camera at the frame on show: the free camera as it is, with its field of view |
| U (or Delete) | L1 held and Square (and Circle: every key) | the key nearest the frame on show cleared; with Shift, every key |
| O | L1 held and Triangle | the camera on its keys, or let go of them (to fly freely while it plays) |
| the mouse on the seek bar | | a click goes to that frame; dragging along it seeks under the mouse |
| Tab | | the line of keys hidden or shown |

On a controller, **L1** is the theatre's alone: while it is held the
triggers turn the field of view instead of the distance, and Cross,
Square, Circle and Triangle are the camera's keys (above) and not the
replay's own (pause, from the start, stop, to the first cut); let go of
L1 and they are the replay's again. In photo mode L1 and the triggers
turn the field of view too.

The free camera moving a fight that plays shows it from there as it
goes; paused, it is the frame on show seen from wherever you turn. Going
back is quick: the theatre keeps the fight's state every five seconds as
it passes, and a frame back runs on from the nearest of those. The time
of day changes a **Remastered Classic** stage or an arena (as on the
stage page) in the Remastered picture.

**The seek bar.** Across the bottom of the picture, in the game's menu
look: the time on show at its left, the replay's length at its right,
the part played in gold, the frames marked for a clip brighter between
two white marks, the camera's keys in green under it and the frame on
show in the menu cursor's yellow. It is there while the HUD is (H, or
Tab for the line, hides it), and for a few seconds whenever the mouse
moves. A click on it goes to that frame, and dragging along it keeps
seeking under the mouse; a click anywhere else is the camera's, as
before.

**A camera that moves.** Pause where a shot begins, put the free camera
where it should be (its field of view too, N and M) and press **J**: a
key. Go on to where the shot ends (the bar, a frame on, Page Down), move
the camera and press **J** again; as many keys as you like, up to 64.
Played or sought, the camera then flies through the keys: a smooth curve
through each (eased out of the first and into the last), the turns taken
the short way round with the horizon kept level, and a zoom (the
distance or the field of view) even. Before the first key and after the
last it stays at that key. A move of the camera by hand while it is on
its keys lasts until the frame changes, so that a key can be set from it
(J on a key's frame replaces it); **O** lets go of the keys to fly freely
while it plays, **U** clears the nearest. The line says how many keys
there are, and a clip (G) follows them.

**A clip** (G) is made beside the game, as a film is: another run of the
program plays the replay from the clip's first frame to its last, in the
theatre's view as it is when G is pressed (the free camera where it is,
the HUD as it is), and writes it into `films/` beside the program, named
by the replay and its frames (`...-clip-200-350.gif`). The settings
menu's Replays page, **Theatre's clip** (`clip`): **GIF** (built in), 640
pixels across, the fight's own 30 frames a second and no sound, which
every chat and browser shows; or **Film**, an .mp4 (Windows) or .avi as
"A film of a replay" above makes, of `film_size` and with the sound. The
line says when it is made.

From the command line: `--export OUT.gif` (or .mp4, .avi) `--export-from
F --export-to F` makes a clip of those frames, and `--theatre-view
free,x,y,z,pitch,yaw,roll,distance,hud,time` (ten numbers) puts the
camera there; an eleventh is the screen's distance, the field of view
(320 / tan of half of it: 772 is the game's 45 degrees; 0 the game's).
`--theatre-path F,x,y,z,pitch,yaw,roll,distance,screen;...` gives the
camera's keys (nine numbers each, between semicolons), which it follows:
G gives a clip's run its keys so.

## Photo mode

In a fight, **F4** stops the fight where it is, for a picture: the game
waits, nothing of it moves, and the keys are the theatre's (above): the
free camera (W A S D, Q E, the arrows or the mouse, Z X, N M the field
of view, Shift), **H**
the HUD, **T** the time of day, **V** a still into `screenshots/`. **F4**
or **Escape** (or a controller's B or Back) and the fight goes on from
exactly where it stopped, as if nothing had happened: the free camera,
the HUD and the time go back to the fight's own. It is there to show the
stages' skies and dressing: with Remastered and a Remastered Classic
stage, turn the time to dawn or dusk and the camera to the sky.

Not online (the other player would not wait), nor over a link cable;
in a replay the theatre's keys are the same.

## Stats

**Your record**: every fight and every match you finish is kept by the
program, and the settings menu's **Stats** (F1, or Options on the main
menu; the row under Replays) counts it up. Training is not counted, nor
a replay you watch, nor a match you only watch as a spectator, nor a
fight the CPU plays on both sides.

Its first page has the totals: fights and matches won, lost and drawn,
the longest run of fights won (and the run you are on), kills given and
taken, wounds given and taken (legs, sword arm, body, the off arm lost),
the time fought, and, once the ladder has rated you, your ladder rating
as Ranked shows it (the ladder keeps its own ratings; this only shows
yours). Under them a row opens each list.

**Two players at one PC**: in a fight of two people at the same PC
(versus, a local tournament's match between two players, two on two
with a player on each side) each keeps his own record: Player 1's and
Player 2's (in a tournament the player of the pad he plays with, Player
1 to 4), each the same fight seen from his side. Once the record has a
second player's fights, the first row of Stats is **Whose record**:
**Left** and **Right** (or Enter) change the player, and the totals and
every list but Tournaments are his; the title says whose. A fight
against the CPU, Story, Slash and every fight online are Player 1's,
whichever pad plays them. In two on two with four players the third and
fourth pads' partners keep theirs too, Player 3's and Player 4's (a
CPU's partner keeps none), and each line is the player's own fighter's:
his team's win or loss, the kills he struck and took himself, and as
his opponent the enemy beside him (the other team's first for a first,
its second for a second).

| Row | What it lists |
|---|---|
| By fighter | your record as each fighter, and against each fighter |
| By weapon | as each of your weapons |
| By stage | on each stage |
| By mode | Story, Vs. CPU, Slash, Versus, Group Battle, the link cable, Online, Ranked, and Two on two and Tournament besides |
| By opponent | each CPU level (the game's own CPU, Novice, Adept, Veteran, Master), each player beside you (Player 2, ...), and each player online by name |
| Kills | the blows that killed, by what struck (a strike, a running or leaping strike, from a climb, the second sword, a thrown weapon, a shot, a paired move) and where (head, chest, hips, ...), from behind; and the fights by how they ended: a kill, a surrender, on points, on the clock |
| Match history | every fight (the newest 255), the newest first: who won, the fighters, how long; under them when, the mode and the match (Stock 3, fight 2, the match won), the opponent, how it was decided, the stage and the weapons |
| Tournaments | every tournament over, at this PC or in a room you were in, the newest first: when, how many entrants (or teams), the elimination and the rule, the champion ("a room's: Chie won, you 2." for a room's, your place where you played); the line under the rows has every entrant's place |

On the history, **Enter** or **Cross** plays a fight's replay where one
was kept (Keep replays on; a replay the folder has let go of, or one of
another build's, says why it does not play). A match is a match of the
rules (Stock, First to, Crew; Group Battle's battle); a fight with no
rule is a match of its own. Slash counts a run as one fight (won if you
cut down all hundred). In versus on one PC each player has his record
(above); online it is yours, whichever side you are.

The record is the file `rebushido-stats.txt` beside `rebushido.cfg`, a
line a fight and a line a tournament, written again after each one (into a new file first, which
then takes the old one's place, so a crash or a full disc never leaves
half a file). A file the program cannot read (a newer version's, or one
spoiled) is not written over: it is renamed
`rebushido-stats.txt.broken-DATE` and kept, and a new record begun with
whatever fights could be read from it. To start your record again, move
the file away. Tests' runs keep none unless `--stats FILE` says where.

## Where the saves are

ReBushido saves what the game saves, in the same way: **memory card
files**, written in the PlayStation's own card format. There are two of
them, and the game never touches ReBushido's:

| The file | What it holds |
|---|---|
| `BASLUS-00663BUSHIDO2` | the game's own save: the fighters unlocked, chanbara's best times and the game's options. One block |
| `BASLUS-00663REBUSHI` | ReBushido's settings, which the options page sets (`menu = original`; ReBushido's main menu keeps them in `rebushido.cfg`). One block |

On a PlayStation, and in an emulator, they are on the memory card in slot
1, as any save is. In the port each slot is a file on the computer: an
ordinary raw memory card image of 128 KB, the same thing an emulator's
card file is. So a card tool or an emulator opens the port's card, and a
card file from an emulator works here.

- Slot 1 is `card1.mcd` and slot 2 is `card2.mcd`, **beside the
  program**, unless `--card1 FILE` or `--card2 FILE` says otherwise.
- A file that is not there is made the first time the game looks at that
  slot: formatted and empty, as a new card is.
- `--no-cards` leaves both slots empty, as a console with no card in it.
- What the game has been told is saved is on the disc before the message
  goes away: every write goes through to the file at once.

`tools/card.py` lists, checks and opens up a card image, whoever wrote it
(`python tools/card.py list card1.mcd`).

Your ranked identity is not a save of the game's: it is the file
`rebushido-identity.key` beside `rebushido.cfg` ("Ranked", above). Keep a
copy of it.
Your record of fights is beside it too, `rebushido-stats.txt` ("Stats",
above).

## The opening movie

The opening plays, with its sound, and **cross skips it** -- only cross,
at any moment. It is the game's own player, decoded by the port
([`PORT.md`](PORT.md), "The movie"): 3,320 frames of 320 by 240 at 29.97
a second, about a minute and fifty, and then the title picture is held
for ten seconds and fades.

## What does not work yet

- **No link cable.**
- The sound has not been heard by anybody yet, and what the port makes
  of the hardware's filters is not the console's to the last sample.
- Nobody has yet looked at the remastered picture on a real graphics
  card: it has been drawn only by software drivers, with no window on
  screen ([`PORT.md`](PORT.md), "Remastered in the window").
- Online play has not been played between two PCs, nor on Windows
  ("Playing online").
- Nobody has watched the pictures between the game's frames move either,
  which is why `frame_rate` is `original` until someone does. On a
  machine with no card at all there is no room to draw a frame twice:
  the fight slowed to about half speed in the one run that was made.

## If something is wrong

**Every session writes a log**: the folder `logs` beside the program,
one file a session, named for its date and time
(`rebushido-20261115-203000.log`); the newest twenty are kept. It has
everything the program said, what it ran on, where the game was (each
screen, each fight with its fighters and stage) and a line every ten
seconds. If the game stops by itself, a box says so and names the log,
and the log's last lines say where it stopped: that file is what to
send. A line in it that begins `rebushido: stopped:` is the game's own
code failing, with where. Where the game stuttered or the sound broke
up, the log says why each time: `pace: blank N was 106 ms late ...; the
blank before took 39.7 ms, 27.6 of it work: TWEEN 5.6 AHEAD 5.4 ...`
and `sound: ran out before blank N: ...` name the parts that took the
time. **F9** (above) keeps all of that with the last ten seconds' times
and a picture, in one folder. A
picture or a sound that is wrong is worth reporting with what was on the
screen: this is the first time anyone looks.
