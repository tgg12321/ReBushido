# The CPU

ROADMAP item 27: levels of the CPU that play as a real player would, only
making better decisions. The owner (2026-11-26): "I don't want the AI to
'cheat', ideally they play like real players would, just making better
decisions." This file is first a study of the game's own CPU (what it
decides from, what it reads that a player cannot see, how its level works,
how quickly it answers), then the port's CPU built beside it, and how the
levels were measured.

## 1. How the original CPU decides

All of it is `src/main/cpu.c` (header `include/cpu.h`, tables
`src/main/cpu_data.c`). A fighter the CPU plays is an ordinary fighter with
`Fighter.is_cpu` set; `fighter_ReadPad` (`src/main/fighter_pad.c`) gives it
`cpu_BuildPad`'s pad in place of a pad's. `cpu_Init` sets it up as a fight
begins (`cpu_InitFighters`, `fighter.c`; the port's two on two and its
takeovers call it too, `src/port/duo.c`: `port_DuoTakeOver` sets `is_cpu`
and calls `cpu_Init` at the match's level when an online player of a fight
of four leaves).

Each frame `cpu_BuildPad`:

1. **Looks.** It works out the angle to the opponent (for one of the two
   fighters each frame, turn about), and sets `Fighter.cpu_flags` from the
   two fighters' move kinds (standing, walking, running, down, the
   opponent attacking) and from dice thrown against its level: *eager* (it
   may attack this frame), *impatient*, *alert* (it will answer a threat),
   *sharp* (it will pick the right guard). It counts how long it has been
   off the distance it likes, whether the opponent is above or below, its
   setbacks, and probes the ground round it (`cpu_ProbeGround`, two of
   eight probes a frame).
2. **Threats.** The frame the opponent's move becomes an attack, it
   notices it: which motion, the frame its blade begins to hit
   (`hit_start_frames`), how far it reaches (`cpu_AttackReach`: the
   motion's own reach, the weapon's and the opponent's size), and so
   whether it will land near, mid or not at all. If it has met that motion
   often enough (`cpu_known_attacks`, a count per motion, halved between
   rounds) it *knows* it, and is then alert and sharp. Something thrown, or
   dirt, is a threat while it flies at it.
3. **An opening**: the opponent recovering from an attack that is over and
   has no next move asked for, reloading, hurt, staggered, beaten aside,
   crouching, throwing; an "opportunist" profile takes more.
4. **The buttons**: a pad script that is playing (a few presses and waits:
   guards, steps, the attacks of the motion file's list), or `cpu_Decide`,
   in order of urgency: a threat (the guard pressed the frame before the
   blade, the right button if sharp or known, else the wrong one; a step
   back from one that only just reaches, a side step round one that can be
   stepped round), down or locked or caught, getting to the opponent
   (walking or running, round the stage's obstacles by their chains of
   corners), footwork picked by the profile's weights, an attack that suits
   the distance picked at random by the profile's weights, and standing in
   its stance (turning to face, reloading, striking a fallen opponent,
   changing stance after enough setbacks).

### Its level

`Fighter.cpu_level`, 0 to `CPU_LEVEL_MAX` (0x1000), and a profile per
character (`g_cpu_profiles`: how far into its reach it likes to stand, its
footwork and attack weights, its setback limit). Versus and the port's
`--fight` give `g_fight_config.cpu_levels`, 0x800 by default; versus the
CPU starts at a quarter and rises 3/16 every five opponents to 13/16;
practice rises with the wins; chanbara along its ladder; a story boss
follows the chapter's plan (`g_cpu_story_limits`). The game's own
Difficulty option, Easy (`cpu_IsEasy`), takes the level to 11/16 and stops
it learning attacks and following up. What the level changes, all of it in
`cpu_BuildPad` and `cpu_Decide`:

| Of the level (L of 4096) | |
|---|---|
| eager, a frame | L/8 of 4096 (one frame in eight at the full level) |
| alert, a frame | L of 4096 (every frame at the full level), and always in its first L/8 frames |
| sharp, a frame | L/2 of 4096, and always in its first L/16 frames |
| an attack known after | 17 − L/256 meetings (1 at the full level) |
| a threat guessed wrong though sharp | one in L/256 + 2 |
| an attack picked as if at half its level | one in L/256 + 2 |
| the margin on an attack's distances | 2100 at level 0 down to −400 |
| a blade lock's strike | every 18 − L/256 frames |
| before striking a fallen opponent | 16 − L/256 frames (`cpu_reaction_delay`, its only delay) |
| breaking out of a paired move | L less a sixteenth a wound |

### What it reads that a player cannot see

It never reads the other's pad (only the practice dummy reads the first
pad's Select, which is the player telling the dummy to change stance). But:

1. **The same frame, before it is drawn.** `fight_Update`
   (`src/main/fight.c`) reads the first fighter's pad and moves him, then
   reads the second's and moves him. A CPU in the second place sees the
   first fighter's attack in the frame it begins, before any picture of it
   exists, and can answer in that frame; in the first place it sees the
   second's a frame later. It has no reaction time: from noticing to
   answering is no frames (`cpu_reaction_delay` is used only for a blow at
   a fallen opponent).
2. **The attack's own numbers, at once.** On the attack's first frame it
   knows the exact frame the blade will begin to hit
   (`other->hit_start_frames`, `hit_end_frames`) and presses its guard on
   the frame before it (`other->move_frame + 1 >= cpu_threat_hit_frame`,
   `cpu_Decide`, "1. a threat"). A player learns roughly when a blade
   comes; the CPU knows to the frame from the first.
3. **Which button began the attack.** The right guard is
   `other->attack_kind & 1`, "which of the two attack buttons the attack
   was begun with" (`include/fighter.h`): read the frame the attack
   begins. A player can tell the two apart only from the motion once it
   shows, which takes time.
4. **The move asked for and not begun.** Its test for an opening reads
   `other->queued_move`: whether the opponent, in the middle of a move,
   has already pressed for the next one (a move with `MOVE_QUEUES` keeps
   the command until its last command frame). That is the other's input
   before it shows; the CPU uses it to know whether a recovering attack is
   really open.
5. **Perfect sight.** The exact distance (`g_fight_distance`), the angles,
   every thrown thing's position and the way it moves, the opponent's
   reach in each stance worked out from his motion file, every frame. A
   player sees all of these, but not to the unit and not at once.

Of these, 1 to 4 are what makes it feel unfair: a guard that comes on the
right frame with the right button, for an attack that began a fifth of a
second before.

### How quickly it answers (measured)

`tools/port_cpu_react.py` reads the logs the port writes with
`--cpu-log` (a line a fighter a frame: his move, its motion and frame, the
frame his blade begins to hit, the button that began it, his place, his
wounds, his pad, and the pad script the CPU is playing). An attack is
counted where one fighter's move becomes an attack with the other standing
or walking within 6000; its frame is the frame the attacker's update began
it. The fight runs at 30 frames a second. Two measures were taken: first
the defender's first new press of an attack button or of the direction
away (a guard or a step back, but also any press that happens to fall
there), then, once the log carried it, the frame the CPU *begins* a guard
or a step (its pad script), which is the answer itself. (The game's guard
script is pressed and ended within the frame it is begun, so the second
measure sees only its steps; the first sees its guards.)

The original CPU against itself, 24 fights (`tools/port_cpu_bench.py 0 0
--fights 24 --log`; 188 attacks met):

| | first place | second place |
|---|---|---|
| attacks met, answered within a second | 106, 80 | 82, 67 |
| frames to the answer: least, quartiles | 1; 4 / 8 / 10 | 0; 4 / 7 / 12 |
| answered in the same frame (0), the next (1) | 0, 9 | 5, 5 |
| answered in under a fifth of a second (< 6 frames) | 31 | 29 |
| the attacks' frames to the blade's first | 2 to 20; median 8 | 3 to 19; median 8.5 |
| its guards: frames before the blade's first (quartiles) | 0 / 1 / 1 | 1 / 2 / 2 |

By the second measure, 32 fights: the original's steps out of an
attack's way were begun least 1 frame after the attack began, quartiles
1 / 3 / 5 in the first place and 2 / 3 / 7 in the second; 45 of its 59
steps under a fifth of a second.

So the attacks of this game reach their first frame of cutting a quarter
of a second (eight frames) after they begin; the original CPU sees them in
the frame they begin (the second place in the same frame, the first a
frame later), and puts its guard down one or two frames before the blade,
the right one when it is sharp. A person's reaction to a seen thing is a
fifth to a quarter of a second (six to eight of these frames) before he
can even press: against the quick attacks, a guard of the original's is
one no player could make.

### What it would take to make better decisions without cheating

- **See as a player sees**: what is drawn, a reaction time later; not
  this frame's state. Keep a short record of what was seen each frame and
  decide from the one a reaction time back.
- **Know what a player knows**: the move list (what a motion reaches, when
  its blade comes, which guard meets it), but by sight of the motion, not
  by reading the button; a lesser player misreads more, and less for an
  attack he has met before in the match.
- **Press a pad**: only the buttons a pad has, through the same reader
  as a player's (no pseudo-buttons), with presses and releases as a thumb
  makes them.
- **Better choices, not quicker hands**: stand just off the opponent's
  reach, so his attacks must come from where they can be seen and stepped
  from; strike into what can be seen to be open (an attack that missed and
  has frames to go, a stagger, a reload), with an attack whose own reach
  fits; few blind strikes; learn which of its own attacks land and how
  readily the opponent strikes at a fighter at the edge of his reach, and
  draw him out if he does.
- **Stay in the state**, so a fight against it replays, rolls back and
  plays online: its memory and its dice in the game's state, seeded from
  the game's own as the fight begins.

## 2. The port's CPU

`src/port/cpu.c` (header `include/port_cpu.h`), with `src/port/cpu_run.c`
for the run's own (the seed asked for, the log). The game's CPU stays as it
is and stays the default; the window's `cpu` setting (or `--cpu`) picks one
of four levels instead: **Novice, Adept, Veteran, Master**. With
ReBushido's top menu the select screen asks too, where its opponent is the
CPU: a **CPU** row on Vs. CPU's rule page, and a page of that row alone
before the story's and Slash's grid (`src/port/match.c`, the rule page;
`port_MatchCpuLevel`). The page starts at the setting's level and its
choice holds for the fights that select screen begins; it is the game's
state (`PortMatch.page_cpu`, `cpu_taken`), chosen by the pads, so a replay
and a session (the host's pad) see the same. The original's practice
partner that only stands there is always the game's.

How it is joined to the game, under `RB_PORT`:

- `cpu_Init` ends by calling `port_CpuInit`: if the select screen's page
  or the run asked for a level for that place (`port_MatchCpuLevel`,
  `port_GetCpuLevel`, `src/port/play_switches.c`), the
  port's CPU takes the fighter, its memory set up and its dice seeded from
  the game's `rand()` (and `--cpu-seed`). Its memory is each fighter's,
  not each place's: in a fight of four (`src/port/duo.c`) the duo passes
  the four fighters through the game's two places, and the port's CPU
  keeps a `PortCpuMind` for each of the four (`port_DuoInSlot` says who
  is in a place), so it plays any of them: the CPU's partners, the CPU's
  team, and a player's fighter it takes over online. A fighter stepped
  after the one he faces (the second place; of the four, the higher
  number) looks a frame further back, as the second place does in a fight
  of two.
- `fighter_ReadPad` gives such a fighter `port_CpuBuildPad`'s pad in place
  of `cpu_BuildPad`'s.
- `cpu.c` lends it two of its own: the ground probes (`cpu_PortProbeGround`)
  and an attack's reach (`cpu_PortAttackReach`), as a player sees the
  ground and knows the moves.

What it reads, and when:

- **The opponent, a reaction time late.** Each frame it writes down what
  can be seen of the opponent (`PortCpuSeen`: his place, the motion he is
  in and its frame, the motion's reach and blade frames and which button
  meets it, his stance, his wounds) in a ring of 16 frames, and decides
  from the one its reaction time back: 9 frames for the novice down to 6
  for the master (0.3 to 0.2 s), with a frame or so at random, never under
  5. The second place looks a frame further back, so that both places see
  the other's frame only after it was drawn.
- **Itself, now**, as a player knows his own fighter.
- **Never** the other's pad, the move he asked for and has not begun,
  the game's dice, or the opponent's CPU memory.

What it does, each frame (`port_CpuDecide`): what it cannot help (getting
up or rolling away, pushing in a blade lock, struggling when caught); a
threat (an attack seen coming that will reach: a step back if there is
time, otherwise the guard as the blade comes, the button the motion calls
for if it reads the motion right: of 256, `read` plus `read_gain` for every
time it has seen that motion in the match); an opening (an attack seen to
have missed with frames still to go, a stagger, a reload, getting up: a
strike, if one of its attacks fits the distance); the distance it likes
(just past the opponent's reach, by its level's margin and spread, walking
to it and facing him; where one of the stage's obstacles lies across the
way to where it saw him, round it by its corners, the way the game's CPU
plans: `cpu_PortFindObstacle`, `cpu_PortPlanDetour` and
`cpu_PortSteerTo`, lent by `src/main/cpu.c`, the obstacles a player
sees); now and then a strike of its own. Its attacks are
the motion file's list (the moves a player knows, each with its
distances), pressed as the list's pad script; from the adept up, picked by
how each has done in the match. From the veteran up it counts how often
the opponent strikes when it stands within his reach; the master stands at
the edge of a hasty opponent's reach to draw him, and goes in on a patient
one. Since 2026-11-28 the master also knows its attacks' speeds, weighs
its ways in and reads how he answers ("The master's better choices") and
times its guard from his crouching steps ("Reading his steps") and,
since 2026-11-29, from the dash or the blow that leads into the next of
his strings ("His strings"), and
every level uses the game's means from afar and at an edge ("From afar,
and at an edge").

### Committing (2026-11-28)

Before this, two of the port's CPUs could stand off each other for the
whole fight: each stood just past the other's reach and struck first
only inside its own, so where neither came in nothing happened (a
master's first strike was 2 in 1,024 a frame). Measured (below,
"Fights to the clock"), a fight of two masters went past three minutes
in 23 of 48, and the tournament's judges (PORT.md, "A local tournament")
decided 11 of its 34 matches of two CPUs. The logs
(`--cpu-log`) showed three ways it stalled: both standing still, each in
the place it liked, for minutes; each standing "in its reach" by the
motion's numbers (`attack_reach`) where no attack of its list was meant
for that distance, so every strike it tried found none; and two
fighters on two levels of a terraced stage, the lower one's way blocked
by the step and the upper one's by the drop, sidling side to side for
ever. Now it commits as a player does, from what it can see:

- **A patience that runs out.** It counts the frames since anything
  happened, as it saw it (`PortCpuMind.quiet`, `port_CpuNoteQuiet`): a
  wound of either begins the count again; an attack begun, his or its
  own, halves it. Past its level's `patience` it presses, all it will
  after `ramp` frames more (`port_CpuPressure`, of 256): ahead on wounds
  in half the hurry, behind more for each wound it has more than it saw
  him to have (64 each); and more as the fight goes on, ahead or not
  (from a minute, all by two and a half: an opponent who will not come to
  it, a person who stands there, is gone to in the end; an online
  takeover's master ahead on wounds against two players who had stopped
  pressing stood off them for good before this). Pressing, the place it likes
  comes in from past his reach to within its own, and its chance to
  strike first rises by its level's `aggression` (of 1,024 a frame),
  walking in as well as standing.
- **Its reach is its attacks' reach.** It counts itself in reach where an
  attack of its list is meant for the distance (`port_CpuListReach`),
  not where the motion's numbers say.
- **Approach and pokes.** Pressing, from just past its reach (1,500) it
  may lunge: a quick step in and a blow (`lunge`). A lesser level,
  pressing, swings from as far as it misjudges (its `slack`).
- **Meeting him.** As he is seen to walk, run or step into its reach, it
  meets him with a blow (`meet`, of 256, once each time he comes in):
  the adept now and then, the master nearly always. A player who walks
  in on a master pays for it.
- **Feints**, from the veteran up: pressing but not all out, standing
  just past his reach, a step into it and straight back out
  (`feint`), to draw a blow that misses, which it then punishes (an
  opening, as before).
- **Heights.** On its way to him, where the ground ahead is a drop or a
  step (`CPU_FOUND_DROP`, `CPU_FOUND_BLOCKED_STEP`), it walks on: down
  off it, or up it with R1 at its edge (`fighter_FindLedge`), as the
  game's CPU climbs.

The levels: the novice's patience runs out soonest (40 frames, 1.3 s;
all out after 4 s more) and it swings carelessly, as a beginner does; the
adept's after 3.3 s; the veteran's after 8 s, the master's after 10 s,
each all out after 8 s more: the better player waits for an opening
longer and makes one (a feint, meeting him as he comes in) before he
forces one. The master, pressing, stays just outside his reach (200
past it, `outside`) and goes in by lunges rather than walking into a
veteran's blow (57% over the veteran of 192 fights with it, 55% of 288
without). Its reaction times are as before; nothing it does is
quicker or sees more.

Its pad is a pad's: the fighter's own directions and buttons, held,
pressed and released as a thumb does them; the stick buttons as the game's
reader turns them into R1 and the first attack; never Start or Select.

### The master's better choices (2026-11-28)

After committing, the master beat the veteran 56% of 288 fights, about
the noise. The log says why each script began now (`--cpu-log`'s last
field, cpu.c's `WHY_...`: an opening, meeting him, a lunge, a strike of
its own, a guard, a step back, a feint, a dodge, a throw, dirt, a leap, a
shot), and read with it (288 fights, the master against the veteran) the
master's wounds came mostly while an attack of its own was under way and
the veteran's guard met it: of its 223 blows meeting him as he walked in,
30 landed and 51 got it hurt; of its 387 strikes of its own, 73 and 59;
of its 1,437 blows at an opening, 306 and 78. The veteran's guard is
pressed as the blade comes, a reaction time after he saw the attack
begin, so what lands on a man free to answer is what comes too quickly
to be seen and answered; and the list's attacks are of two speeds. One
that crouches first (R2 in its pad script: a crouching step in, then the
blow) brings its blade some 24 frames after the press, the others 16 to
23. Into a free opponent the slow ones landed 11 to 16% and got the
master hurt as often; the quick ones 30% and more, hurt a third as
often.

So the master knows its moves, and chooses by what it sees of him:

- **Quick blows at a man free to answer** (`quick`, 22 frames): meeting
  him, striking first and the blow after a lunge's step are made only
  with an attack whose blade comes within that, as the master has seen
  each of its own do in the match (`PortCpuMind.blade_frames`, counted
  from the press to the blade's first frame as the attack begins), or,
  before it has used one, by its buttons (`port_CpuBladeFrames`: one that
  crouches first is taken as 24, the others as 16). A player knows which
  of his moves are slow. It stands off him by the reach of all its blows,
  and pressing goes in to where its quick ones reach (`port_CpuListReach`
  with the limit); pressing hard (three quarters and more), it strikes
  first with any blow that reaches, and no longer waits outside his reach
  (`outside`): before that, two masters each just outside the other's
  reach, by blows they would not use, stood off each other to the limit
  in half their fights.
- **Its ways in weighed** (`weighs_tactics`): meeting him, striking first,
  lunging and an opening each keep what they came to against him in the
  match (landed, or hurt in it: `tactic_tried`, `tactic_landed`,
  `tactic_hurt`), and each one's chance is weighed by (landed + 1) /
  (hurt + 1), from a quarter to twice.
- **How he answers it** (`reads_answers`, `port_CpuReadAnswers`): whether
  he strikes at it as it comes into his reach (more often than not, of
  two or more: he "meets"; then it feints at him four times as readily,
  stepping in and back out to make him miss, at any pressure), and
  whether he goes on from an attack that missed straight into another (he
  "follows"; then his miss is struck at only with six frames more of it
  to go).
- **Its record of what lands**, for every level that learns: an attack
  that crouches first was counted as over as the crouching step began
  (its script ends there), before its blade was out, so that none of
  them was ever counted landed. Now an attack is waited for (30 frames)
  to begin, and counted as it ends.

Tried and left off (each 288 fights, the master against the veteran):
letting an attack go by that it judged would fall short, ready to punish
the miss (`holds`), 39%: the reach as seen is not close enough to stand
in front of a blade on; striking at an opening only with an attack whose
blade it knows to come before he is over it (`times_openings`), 56 to
59% against the same without: a little worse. Its lunges (a step in, the
blow after it), pressing or at an opening just out of its reach (the
master's, `rushes`), seldom land on a man who sees the step (of 28 in 105
fights, none, and 13 got it hurt), but taken out (with the master's dirt
and throws changed as well) the master came to 59% of the same 105
fights against 65% with them: within the noise, they stay.

### From afar, and at an edge (2026-11-28)

The game's other means, as a player uses them (`port_CpuFromAfar`,
`port_CpuDodge`), from what it sees, a reaction time late:

- **A sub-weapon thrown** (`throws`, of 1,024 a frame; the game's
  `g_cpu_script_throw`, R2 and the frontal button, with a walk let go of
  first, since R2 crouches only from a stand): standing or walking, facing
  him within an eighth of a quarter turn, on his level, nothing of the
  stage between, from between 2,500 and 7,000 off where none of its own
  blows reaches, at a man standing, walking or seen busy (an opening, or
  a miss with 12 frames to go); not a second sword it fights with (the
  game's rule), not sheathed, not with a hanging arm. The levels that
  rush throw eight times as readily at one busy. A thrown blade is deadly
  in this game (`g_object_kinds`: most of them reach a core): between the
  veteran and the master some three in five thrown hit.
- **Dirt** (`dirt`; `g_cpu_script_throw_dirt`): on loose ground, from
  2,000 to 4,500 off, at a man standing or walking. It staggers him; the
  levels that rush go in on him after it. Between two CPUs it comes to
  little (of the master's 25 handfuls in 288 fights against the veteran,
  none was followed by a wound within two seconds): a trick, as a player
  plays it now and then.
- **The leap** (`leap`; `g_cpu_script_leap`, a jump forward): from the
  game's own distances (3,000 to 5,000), facing him, ground ahead; the
  lesser levels when pressing (and now and then, as a beginner leaps in),
  the levels that rush only at a man seen busy for 24 frames more.
- **A gun** (the gun-carrying weapons): it fires from any distance, as the
  game's CPU has its gun, standing or walking, facing him within an
  eighth of a quarter turn, nothing between, from out of his reach (at
  once at a man seen busy), keeps 2,000 past his reach, and reloads with
  the stance button out of his reach when it is empty.
- **Dodging** (`dodge`, of 256): a thing thrown seen coming straight at it
  (a sub-weapon in flight that has touched nothing, or a handful of dirt,
  near its height: `PortCpuSeen.projectile`, the frames till it arrives,
  less the frames since it was seen), a throw seen begun from 2,500 off
  or further, or a gun seen raised at it: a step aside to whichever side
  is clear if there are four frames or more; a thrown thing that is
  nearly there is met with the guard (an attack just begun beats a thrown
  thing aside).
- **Rushing** (`rushes`, the master): an opening seen just out of its
  reach with 14 frames or more of it to go, a step in and the blow after
  it; one further off (a miss far off, his stagger at its dirt, a reload,
  getting up) run in on, so that the opening's blow can be struck there;
  and, pressing, one just out of its reach run in on as well: before that
  an opponent who swung at it from too far, over and over, stood off a
  master that never came in for the blow (one fight of 288 to the limit).
- **An edge** (`circles`, from the adept up): crowded, in his reach with
  the ground behind it gone or walled (a drop, no floor, a wall to a side),
  it circles round him for 24 frames along whichever side is clear, as
  the game's CPU plans its circling (`cpu_PlanCircling`), so that it is
  not the one left with its back to the drop (since round three only
  pressing less than three quarters: "The clock, at an edge"); and with
  his back to a drop or a wall (`CPU_PROBE_PAST_OPPONENT`) it goes in on
  him, where he cannot step back from a blow.

The levels: the novice throws (4), throws dirt (3) and leaps (6) the most
readily and dodges least (40 of 256), as a beginner does; the adept 3, 2,
4 and 100; the veteran 2, 2, 2 and 170; the master 2, 3, 1 and 220, and
rushes.

### Reading his steps (2026-11-28, round three)

The idea left over from round two was that the master read where and when
the veteran strikes first and stepped out before his blows came. The log
(now with what each CPU decided by: `--cpu-log`'s last four fields, where
it wanted to stand, his reach as it stood off it, its own reach, its
pressure) said why that is not where the master was losing. Both stand off
each other's motion reach (`attack_reach`, some 4,400 to 4,800), further
than any first strike of the veteran's begins, so standing off where his
first strikes come from changed nothing: the master's estimate of it (the
far side of the distances his first strikes were seen to begin at) never
came out beyond his reach, and not one of 288 fights went otherwise. What
the veteran does from there is walk in and strike, and most of his strikes
(927 of the 1,305 he made at a master free to answer, in 288 fights) begin
with a **crouching step** (`MOVE_KIND_CROUCH_STEP`, the R2 of the list's
slower attacks): a dash of some 1,000 in ten frames from 3,700 to 4,300
off, then a blow whose blade comes four or five frames into it. The
master saw the step, and only answered the blow, a reaction time after
it began: its guard came at the blade or after it (of all his blows after
a step, a guard two frames late let 31 of 162 through, and none at all 149
of 458), and of those it was free to answer 71 landed on it, against 60
it turned into a wound of his.

A player answers that from the step: he sees the dash begin and knows the
blow follows, and how soon, from having seen it already. So the master
(`reads_steps`, 250 of 256) now:

- **learns his steps** (`port_CpuNoteSteps`): for each crouching step it
  sees begin, the attack that follows it (within six frames of its end),
  the frames from the step's first frame to that attack's blade, and which
  guard meets it; kept for each step's motion (`PortCpuStep`, six of them)
  and for all, as the soonest the blade has come (down at once to a
  sooner, up an eighth of the way to a later: a guard a little early is
  safe, one late is not);
- **times its guard from the step** as it sees one begun coming in (from
  6,000 off or nearer, the distance closing): the guard is planned for
  the frame its blade has come soonest, plus `step_guard_late` (1) less
  the frame a guard seen coming is pressed before, with the button that
  has met that step most (its read as for any other guard, `read`; before
  it has seen one, 16 frames, the soonest any did in the bench, and a
  guess of the button). It stands while it waits; an attack seen in time
  is guarded as before, and anything else it starts gives the plan up.

Measured against the blade (288 fights, the veteran's attacks after a step
at the master, the frame its guard was pressed less the blade's first
frame): before, 303 at the blade, 189 a frame after, 162 two frames after
(31 of them landed) and 458 with no guard (149 landed); after, most from
six frames before to the blade (a guard as early as that still meets it),
39 two frames after (11 landed), 200 with none (65 landed). The veteran's
blows after a step at a free master: 927 (71 landed, 60 hurt him) before,
672 (38, 86) after.

With it the master is struck at less often to no purpose, and the place
where its quick blows reach, the one it goes in to (`quick`), was worth
taking in: at 26 frames 60% of 288 fights, at 22 (as before) 63% of 576,
at 18 64% of 864, at 16 every fight as at 18 (no blow of the bench's
fighters is learned or guessed at 17 or 18).
At 18 frames it meets him, strikes first and lunges only with its quickest
blows (none that crouches first), and stands off the reach of those: its
strikes of its own came to 122 in 288 fights (21 landed, 22 got it hurt)
from 228 (31, 49).

Tried and left off (each 288 fights, the master against the veteran, 60%
before; "the same" is within two standard errors, some six points):

- standing off where his first strikes begin (above): the further of that
  and his reach, no fight changed; that alone, nearer, 61%;
- stepping back from his crouching step as it is seen (128 or 250 of
  256): 59% and 55%; the step back did not carry it out of the dash and
  its blow, and it gave up the counter its guard gets;
- the reach of his move read by his move's own table (`cpu_PortBlowReach`,
  where the game's CPU reads the table of the move it is in itself):
  60%;
- a man seen crouching or throwing taken for no opening (the master struck
  at 18 throwers in 288 fights, hurt in 11 of them): 60%, 69 fights went
  otherwise, as many each way;
- meeting him at the reach of its quick blows, not of all of them: 57%;
- its quick blows always at an opening and a slow one only into an
  opening long enough for it: 59%;
- reading which of his attacks he chains into another (a combination, its
  first blow's miss no opening): 64% against 64% without;
- with the timed guard: never stepping back from an attack (`evade` 0)
  63% to 66%, an opening struck at with six frames of it to go (not ten)
  65%, both and `quick` 18 together 62% of 864, standing nearer (`margin`
  -200) 62%, pressing less and no lunges 64%.

### His strings (2026-11-29, round four)

Round three left the master over the veteran at 64% of 864. Read by
fighters, that rate was an average of very different fights: the bench
draws a fight's two fighters and weapons from its number (18 pairings,
each with the same side the master), and the master won 96% and 98% of
some and 21% and 19% of others (Tatsumi with a katana against Utsusemi's
nodachi, Red Shadow's broadsword against Gengoro's). The logs of those
(`--cpu-log`, 864 fights) said what the master lost by there: blows that
come straight out of another, which no reaction can guard from their own
first frames.

- **A string.** Many of the list's attacks go on into the next if the
  button is pressed in time (the move's commands; a move that queues
  begins the next as soon as it takes no more): Utsusemi's nodachi
  m136, m137, m138, m139, m140, each blow's blade three to six frames
  into its motion; Tatsumi's katana m20 to m24. Of the veteran's blows
  that came out of another at a master free to answer, 83 of 148
  landed, and blows of a string or a dash's slash were 189 of the
  master's 714 wounds.
- **A dash.** Some come at the end of a dash in (`MOVE_KIND_MOVE`, a
  step): Utsusemi's m135, 45 frames from some 4,200 off, ends in m136;
  Mikado's naginata m94 in m101, Tsubame's and Jo's m9 in m13 or m16.
- **Guarding late.** A guard is a blow of its own (the attack button
  pressed as his blade comes: the two meet while its own is in its first
  eight frames, `FIGHTER_CLASH_FRAMES`, and the clash decides), so a
  guard pressed for a blade that had gone by, or for one that fell
  short, was a blow struck into the next of his string: of the master's
  guards, those whose blade came 3,000 off or further were followed by a
  wound of its own 24 times in 237, of his 12; and a guard planned from
  his crouching step was often pressed a second time as the attack it
  was for came into sight, after the first had met it.

A player who knows the game knows which blow of a string follows which
and how soon at the soonest, and which dash ends in a slash; he does not
know whether this time the next button will be pressed. So the master
(`reads_leads`, `reads_moves`, 250 of 256 each):

- **reads the move list** (`port_CpuFollowBlade`): of the move it sees
  him in (an attack, a dash, a step), the soonest blade of an attack it
  may go on into, by the move's commands and its next move (the motion's
  marks of that attack, `port_CpuMoveBlade`; a move that queues lets it
  begin once it takes no more commands), and that attack's kind (the
  button that begins it: which guard meets it). Only the moves' tables,
  as a player knows the moves: never what he has pressed for
  (`queued_move`), nor his pad. Each frame it is written down with the
  rest of what it saw (`PortCpuSeen.follow`), and read a reaction time
  late;
- **learns his leads** (`port_CpuNoteLeads`): for each dash, step or
  attack of his seen begun, how often it went straight on into an
  attack, and how soon that attack's blade came after the lead's first
  frame (a running median: a frame towards each new one), and which
  guard met it (`PortCpuLead`, twelve of them);
- **times its guard from the lead** as it sees one begun within his
  reach and 1,500: by what it learned where the lead has gone on more
  often than not (`lead_guard_late` 0: pressed a frame before the blade
  has come, the median), or, where it has not seen it go on yet, by the
  move list's soonest (`moves_guard_late` 0), unless it has seen that
  lead not go on more often than it did. The guard's eight frames cover
  a blade a little later than the soonest;
- **gives the guard up as it comes** if what it sees of him then says the
  lead did not go on (`lead_busy`): seen standing or walking, or still in
  the lead past the last frame that takes a command with no next move of
  its own (`port_CpuLeadGoesOn`), or out of his reach and the threat's
  margin;
- **guards a blow once** (`guards_once`): an attack seen that began
  before the guard it last pressed is the one that guard was for, and is
  not guarded again.

Measured ("Round four measured"): the master over the veteran from 64% to
68% of the bench's 864 fights. In the first 288 (logged), the veteran's
blows straight out of another at a master free to answer came to 16 (9
landed) from 46 (31): the master is in its guard, timed from the blow
before, as the next comes.

Tried and left off (288 fights each, the master against the veteran, 66%
for the program before on those seeds, 190 to 98):

- the guards from the move list alone, without learning the leads: 67%
  (194 to 94); with them, 69% (199 to 89), and of the next 576 fights 68%
  (394 to 182, the program before 361 to 215); with `lead_busy` as well,
  68% and 68% (197, 393): `guards_once` with them made the rest, 73% of
  the first 288 (209 to 79);
- `guards_once` alone: 183 to 99 of 282 against 185 to 97 (12 fights
  went otherwise one way, 10 the other): what it saves is the second
  guard of a planned one, and the leads plan most of them;
- a guard not pressed for a blade seen too late, its frames over before
  a guard could meet it (`skips_past`): 66% (190 to 98, 21 fights
  otherwise each way); with the guards learned from the leads 65%, with
  those and the move list's 66%;
- a guard not pressed where he would be 3,000 or 2,700 off as its blade
  comes, by where it saw him and how fast it saw him close
  (`guard_far`): 62% of 249 and 63% of 231 (65% and 67% before on those
  seeds): a blow seen to close fast lands from further than it looks;
- its guard from a crouching step a frame or two earlier
  (`step_guard_late` 0 and -1): 63% of 288 and 57% of 167;
- the guards by the move list a frame earlier or later
  (`moves_guard_late` -1, 1, with the leads learned): 66% and 67%;
- an attack of its own after whose end it was hurt within 20 frames
  counted as hurt by it, and each attack of its list picked the less for
  it (`own_after` 20): 69%, as without.

### The clock, at an edge

A fight of two CPUs went to the clock in 1 of 960 fights of every pairing
on all 31 stages (48 a pairing, twice; below): two adepts on the castle
rooftop's ridge, each crowded by the drops to its sides, circled each
other along it to the limit (24,000 blanks), the log said `WHY_CIRCLE`
the whole fight, all out by their pressure: circling off an edge came
before any strike. Now a level circles off an edge only pressing less than
three quarters (`CIRCLE_PRESSURE_MOST`, 192 of 256), as a player who has
waited long enough, or sees the clock running down, fights from where he
is: the same fight ends in 526 frames.

### The state

Everything it keeps (`g_port_cpu`, four `PortCpuMind`s, one a fighter: level, dice, frames,
the ring of what it saw, its script, what it learned) is in a file of the
state group (`config/port_state.txt`), so a load puts it back and a
rollback runs it again alike; the level asked for rides in the gameplay
switches (`port_PlaySwitchBits`, bits 8 to 13), which replays keep in their
setup and a session holds to the host's. The game takes the level in when
a mode begins and when a select screen loads (`PortMatch.cpu_setting`,
`src/port/match.c`), before the fight loads: a replay that keeps no
lead-in (a run begun in a fight, say) starts at the boundary before the
fight's load, where the switches are not its own, and before 2026-11-27
it set the fight's CPU up from the playing program's setting and went
otherwise from its first hash.

**Online, a player who leaves** (NETPLAY.md, section 19): his fighter is
taken over at the level of the **host's `cpu` setting**, the one the
session's welcome carries among the gameplay switches and every machine
holds (or, in a session whose Battle type page had the CPU row, the
host's choice there, which is the game's state); where it is Original,
the game's own CPU takes him, as before. That level, not the leaver's own setting nor each machine's, so
that every machine sets up the same CPU at the same frame and the
rollback and the hashes stay alike; no new word was needed in the
session. `--cpu-seed`, `--cpu-log` and
`--cpu-tune` are the run's own, outside the state. But `--cpu-log`
writes its lines from the game's step, on the game's stack, which is
console memory and hashed: a run with it hashes otherwise than one
without, and its replays play back alike only
with `--cpu-log` too (found 2026-11-27; `tools/port_duo.py`'s `levels`
records without it, `levels_log` logs).

## 3. Measuring the levels

`tools/port_cpu_bench.py A B --fights N` plays N fights headless, CPU
against CPU, each fight one program run by a plan (the play tests' kind):
on eight open stages, nine fighters with six blades, by the fight's number;
A and B change places every other fight; the fight's seed is `--seed` plus
its number. `--log` keeps each fight's `--cpu-log`; `--tune` tries numbers
of a level (`--cpu-tune`). `--check` holds determinism: one fight twice on
each size of the port, the trace and the log the same byte for byte.

288 fights a pair, 2026-11-27 (`--fights 288`; a draw is a fight that
reached the limit, 24,000 blanks, with both standing; the rate is of the
fights decided):

| A against B | A won | B won | draws | A's rate |
|---|---|---|---|---|
| Novice against the original | 111 | 175 | 2 | 39% |
| Adept against the original | 133 | 150 | 5 | 47% |
| Veteran against the original | 174 | 112 | 2 | 61% |
| Master against the original | 184 | 101 | 3 | 65% |
| Adept against Novice | 190 | 94 | 4 | 67% |
| Veteran against Adept | 164 | 116 | 8 | 59% |
| Master against Veteran | 160 | 99 | 29 | 62% |
| Veteran against Novice | 203 | 84 | 1 | 71% |
| Master against Adept | 160 | 83 | 45 | 66% |
| Master against Novice | 209 | 59 | 20 | 78% |

With some 280 fights decided a rate is good to about six points either
way (two standard errors): each level beats the one below it by more than
that (the thinnest, the veteran over the adept, 59%: 53% to 65%), each
beats every level below it by more the further down it is, and the
veteran and the master beat the game's own CPU (at its versus level,
0x800) while seeing it a reaction time late; the original stands between
the adept and the veteran.

The first measure (96 fights a pair, 2026-11-26) had the adept over the
novice at 53%, within the noise. What separated them (`--tune`, 192
fights each, the adept against the novice): the novice's reaction from 9
to 11 frames (11 to 14 with its jitter, 0.37 to 0.47 s, a beginner's
time to make out an attack and answer it), 67%; the adept not learning
which of its attacks land, 55%; the adept keeping inside its attacks'
reach (`slack` 0), 54%; stepping back from more attacks (`evade` 190),
55%: none of the adept's choices alone moved it outside the noise, the
novice's slower eye did. Before, at 96 fights: novice against the
original 34%, adept 46%, veteran 61%, master 67%; the veteran over the
adept 60%, the master over the veteran 62%, over the novice 73%.

Walking round the stage's obstacles (below, 2026-11-27) came after that
table; the same fights again with it (288 a pair, the same seeds): of
the novice against the original 17 of the first 208 fights went
otherwise, and the totals came to the same, 39%; the adept over the
novice 67% (189 to 93, 2 draws; 4 runs lost to the disc's link being
replaced under them), the veteran over the adept 59% (165 to 117), the
master over the veteran 61% (159 to 100, 29 draws), the master against
the original 64% (183 to 101): the order stands, each step outside the
noise. The bench's stages are open ground, and its CPUs stand near each
other; the detour is for the stages where a house, a rock or a fence
comes between them.

How quickly the port's answers, by the same tool (32 fights of the
master against the original): it begins its guards and steps at quartiles
8 / 10 / 10.75 frames after the attack began in the first place and
7 / 8 / 11 in the second (least 7 there: six and the frame the second
place looks further back), and its guards are decided one frame before
the blade (quartiles 1 / 1 / 1), as a player's practised timing; the
novice at 11 / 12 / 13 and 12 / 13 / 14. A few answers in the first place
come sooner than its reaction (least 2): those are answers to what it saw
before the attack (an attack before it, still on its way in what it saw),
which by construction is all it reads.

What decided the numbers (`--tune`, 96 fights each, the master against
the original): backing away while it waits to guard lost (57% with,
67% without); standing off the opponent's farthest attack rather than his
plain ones changed nothing (66%); never striking first, with that, changed nothing
(67%); so the master strikes first rarely and wins by its openings. Early
versions lost most by striking from beyond their attack's reach, and
fixed it by keeping inside it (`slack`) and giving an attack up when the
opponent has stepped out of it before it begins.

The determinism check, `tools/port_cpu_bench.py 4 3 --check`: the fight
(Tatara Shrine, Tatsumi with a katana against Utsusemi with a nodachi, the
master against the veteran) twice on each size, the traces and the
per-frame logs the same byte for byte. And the rollback self-test on such
a fight (`tools/port_rollback.py --test` the bench's plan
`--with=--fight --with=lumberyard ... --with=--cpu --with=master,veteran`):
72 rounds of 8 frames run twice, the same, on both sizes, plainly and
quietly.

### Fights to the clock (2026-11-28)

`tools/port_cpu_bench.py` prints each fight's length in the fight's
frames and how many went past 5,400 (three minutes, where a tournament
judges a fight of two CPUs). Every pairing of the levels, before the CPU
committed (48 fights a pair, the limit 12,000 blanks, about 5,800
frames) and after (96 a pair; the master over the veteran 288):

| Pairing | past three minutes, before | after | A's rate, before | after |
|---|---|---|---|---|
| Novice against Novice | 1 of 48 | 0 of 96 | | |
| Adept against Novice | 0 of 48 | 0 of 96 | 75% | 59% |
| Adept against Adept | 3 of 48 | 0 of 96 | | |
| Veteran against Novice | 0 of 48 | 0 of 96 | 69% | 65% |
| Veteran against Adept | 2 of 48 | 0 of 96 | 54% | 59% |
| Veteran against Veteran | 5 of 48 | 0 of 96 | | |
| Master against Novice | 3 of 48 | 0 of 96 | 73% | 68% |
| Master against Adept | 8 of 48 | 0 of 96 | 71% | 69% |
| Master against Veteran | 8 of 48 | 0 of 288 | 65% | 56% |
| Master against Master | 23 of 48 | 0 of 96 | | |

So 53 of 480 fights (11%) went to the clock before, none of 1,152 after;
half the fights now end within 250 to 670 frames (8 to 22 s) and three
quarters within 1,330. The tournament's `cpu8` and `byes` (PORT.md, "A
local tournament") had 4 of 15 and 2 of 4 judged; now none. Each level
still beats each below it (with 96 fights a rate is good to about ten
points, with 288 to six: the master over the veteran, 162 to 126, is
the one step near the noise), and by more the further down it is; the
same levels against each other come to about half (46% to 53%). The
novice is beaten by every level and by the game's own CPU (39%). Against
the original (96 fights each): the novice 39%, the adept 40%, the
veteran 53%, the master 60% (65% before): committing costs more against
a CPU that sees an attack the frame it begins.

How it was found and tuned (`--tune`, 96 fights): with the first
pressing alone the veteran beat the novice only 54% and the master the
veteran 50%: pressing made every fight a few blind swings. What gave the
order back: the higher levels' patience made longer (the veteran over
the novice 69% with it), the novice's made shorter with more blows
(71%), and meeting him as he walks in. What did not move the master over
the veteran (each 96 fights, 50% to 57%): more feints, longer patience,
more or less aggression, meeting him always, the veteran meeting him
less or feinting not at all.

Unchanged where the setting is Original: the game's own CPU's fights
(four of the bench's fights, the game's CPU on both sides, and a person
who presses nothing against it with `--cpu original`) traced at a
checkpoint every 30 frames for 5,400 frames, positions, wounds, the
game's dice and all the plans' values, byte for byte the same before and
after (the port's CPU is never set up there: `port_CpuInit` returns at
`PORT_CPU_ORIGINAL`, and none of its code runs). The determinism check
(`--check`, the master against the veteran) and the rollback self-test
of the tournament's `rollback` case pass.

### The master's choices, and the means from afar, measured (2026-11-28)

The same bench, every level with the means from afar and the edge
(above), the master with its better choices: 288 fights of the master
against the veteran, 96 of the steps below it and of the master against
the original, 48 of the rest (a rate is good to about six points with
288, ten with 96, fourteen with 48). The pairings without the master
were played by the build before the master's last three changes (which
touch no other level: the same fights came out the same, fight for
fight, by both). Before: "Fights to the clock"'s 96-fight table and its
288 of the master against the veteran.

| A against B | before: A's rate | after: A won, B won | A's rate | past three minutes |
|---|---|---|---|---|
| Novice against the original | 39% | 17, 31 (48) | 35% | 0 |
| Adept against the original | 40% | 22, 26 (48) | 46% | 0 |
| Veteran against the original | 53% | 49, 47 | 51% | 0 |
| Master against the original | 60% | 55, 41 | 57% | 1 |
| Adept against Novice | 59% | 62, 34 | 65% | 0 |
| Veteran against Adept | 59% | 58, 38 | 60% | 0 |
| Master against Veteran | 56% (288) | 174, 114 (288) | 60% | 0 |
| Veteran against Novice | 65% | 63, 33 | 66% | 0 |
| Master against Adept | 69% | 31, 17 (48) | 65% | 0 |
| Master against Novice | 68% | 37, 11 (48) | 77% | 0 |
| Novice against Novice | | 22, 26 (48) | 46% | 0 |
| Adept against Adept | | 25, 23 (48) | 52% | 0 |
| Veteran against Veteran | | 20, 28 (48) | 42% | 0 |
| Master against Master | | 27, 21 (48) | 56% | 0 |

Each level beats the one below it and every level below by more the
further down it is; the master over the veteran went from 56% to 60%
(174 to 114: 54% to 66% at two standard errors), short of the 65% asked
for. None of the fights of the port's levels went past three minutes;
one of the master against the game's own CPU did. The master's fights
are longer than before (against the veteran a median of 839 frames, 612
before; of two masters 1,127): it waits for what it can take.

The master's blows came to (288 fights against the veteran, before and
after): meeting him as he walked in, 223 blows (30 landed, 51 hurt it)
before, 23 (4, 3) after; striking first, 387 (73, 59) and 241 (33, 23);
at an opening, 1,437 (306, 78) and 1,439 (336, 75); its guards, 967 (105,
41) and 1,435 (128, 55); after, its lunges' steps 25 (three followed by
a wound of his within two seconds, 12 by one of its own), its throws 43
(16 of them hit) and 23 steps aside from his. Hurt in its own blows 236
times before, 171 after; it landed 549 before, 553 after, and it fell 126
times before, 116 after, the veteran 162 and 174. What it no longer
gives away is most of the step; the rest is the veteran's guard and his
first strikes (a sixth of the master's wounds came standing or walking at
a strike of his it did not answer in time), both as quick as a reaction
allows on either side, against a veteran whose own record of what lands
was mended too and who has the means from afar as well.

On stages with edges (snake cliff, castle rooftop, building rooftop,
lighthouse, lost bridge, water tower dam; 24 fights, the master against
the veteran, 12 to 12) the crowded fighter circled off an edge 370 times
(`WHY_CIRCLE`, some 15 a fight) and nobody dropped from a height: those
stages' edges are walls or rails to a fighter, not drops. With a gun on
one side and a blade on the other (`--weapons long-gun short-gun
--second-weapons katana nodachi yari`, 32 fights), the gun won 29 of 31
decided, fights of a median 162 frames; the blade side stepped aside from
a shot 24 times. The game's own CPUs the same way: the gun 15 of 16. A
gun is that game's strongest weapon whoever holds it.

The determinism check (`--check`, the master against the veteran) passes
on both sizes; the game's own CPU's fights (`--cpu original`: both places
the game's, and a person pressing nothing against it, four of the bench's
fights each) are the same, frame by frame (positions, moves, wounds, both
pads) and in their traces, by the program before and after
(`tools/port_cpu_bench.py 0 0 --fights 4 --same-as OLD --person`, OLD a
copy of the program from before the change).

### Round three measured (2026-11-28)

The master reading his steps with `quick` 18, and every level's circling
given up pressing hard ("Reading his steps", "The clock, at an edge"),
against the program before (the same seeds, `--first` 0, 288 and 576).
With 864 fights a rate is good to about three and a half points either way
(two standard errors), with 288 to six, with 96 to ten:

| A against B | before | after |
|---|---|---|
| Master against Veteran, 864 | 503, 361: 58% | 551, 313: 64% |
| (its thirds) | 174, 114; 170, 118; 159, 129 | 190, 98; 180, 108; 181, 107 |
| Master against Adept, 96 (before 48) | 31, 17: 65% | 72, 24: 75% |
| Master against Novice, 96 (before 48) | 37, 11: 77% | 69, 27: 72% |
| Master against the original, 96 | 55, 41: 57% | 57, 39: 59% |
| Veteran against Adept, 96 | 58, 38: 60% | 57, 39: 59% |

The master over the veteran from 58% to 64% (54.9% to 61.6% and 60.5% to
67.1% at two standard errors; fight for fight, 167 fights it lost before
it now wins and 119 the other way, nearly three standard errors from a
coin's), short of the 65% asked for by a point, within the noise of it.
The first 288 (the seeds round two measured, 60% then) come to 66%. Its
fights are shorter (a median of 608 to 658 frames a third against 820 to
846 before): it was wounded in the legs 90 times in the first 288 fights,
170 before, and fell 100 times, 116 before. Only the master changed
(beside the circling, which comes in at an edge and pressing hard): of 96
fights of the veteran against the adept, 5 went otherwise, 57 to 39
against 58 to 38.

Every pairing of the levels on all 31 stages of the game (not the bench's
eight open ones: `--stages` every stage but the team, chanbara and
practice ones, 96 fights a pairing, as two runs of 48 from `--first` 0
and 48):

| Pairing | before: A won, B won, draws | past three minutes | after | past three minutes | longest after (frames) |
|---|---|---|---|---|---|
| Novice against Novice | 46, 50, 0 | 0 | 46, 50, 0 | 0 | 2,449 |
| Adept against Novice | 60, 36, 0 | 0 | 61, 35, 0 | 0 | 3,026 |
| Adept against Adept | 50, 45, 1 | 1 | 50, 46, 0 | 0 | 2,608 |
| Veteran against Novice | 55, 41, 0 | 0 | 54, 42, 0 | 0 | 2,019 |
| Veteran against Adept | 57, 39, 0 | 0 | 56, 40, 0 | 0 | 3,542 |
| Veteran against Veteran | 44, 52, 0 | 0 | 47, 49, 0 | 0 | 2,822 |
| Master against Novice | 68, 28, 0 | 0 | 65, 31, 0 | 0 | 3,072 |
| Master against Adept | 59, 37, 0 | 0 | 64, 32, 0 | 0 | 4,504 |
| Master against Veteran | 59, 37, 0 | 0 | 61, 35, 0 | 0 | 3,844 |
| Master against Master | 45, 51, 0 | 0 | 49, 47, 0 | 0 | 5,122 |

So of 960 fights of two of the port's CPUs on every stage, one went past
three minutes before (the adepts circling on the castle rooftop, to the
limit) and none after; five went past two minutes after, two before. The
tournament's own (`tools/port_tournament.py`'s `cpu8`, `byes` and `crew`,
on its open stages: 22 matches of two CPUs) had none judged before this
round and none after (nor `rollback`, after, its rollback self-test the
same tournament as without): the third of the matches the
judges decided (PORT.md, "A local tournament") was before the CPU
committed (round one). Each level still beats each below it on all the
stages, the veteran by the least (over the novice 54 to 42, over the
adept 56 to 40; 57 to 39 on the open stages), and a level against itself
comes to about half (46 to 50, 50 to 46, 47 to 49, 49 to 47).

The determinism check (`--check`, the master against the veteran) passes
on both sizes; the game's own CPU's fights (`0 0 --fights 4 --same-as OLD
--person`) are the same, frame by frame and in their traces, by the
program before and after.

### Round four measured (2026-11-29)

The master knowing his strings ("His strings"), against the program
before (round three's, the same seeds; with 864 fights a rate is good to
about three points either way, with 96 to ten):

| A against B | before | after |
|---|---|---|
| Master against Veteran, 864 | 551, 313: 64% | 591, 273: 68% |
| (its thirds) | 190, 98; 180, 108; 181, 107 | 209, 79; 188, 100; 194, 94 |
| Master against Adept, 96 | 72, 24: 75% | 70, 26: 73% |
| Master against Novice, 96 | 69, 27: 72% | 70, 26: 73% |
| Master against the original, 96 | 57, 39: 59% | 62, 34: 65% |

The master over the veteran from 64% to 68% (65.2% to 71.6% at two
standard errors); fight for fight, 99 fights it lost before it now wins
and 59 the other way (three standard errors from a coin's). None of the
864 went past three minutes (8 past two, 14 before; a median of 699
frames, 618 before, the longest 4,210). The 18 pairings of fighters it
was worst at gained most: Tatsumi's katana against Utsusemi's nodachi 10
of 48 to 16, Kannuki's katana against Tatsumi's 19 to 28, Mikado's katana
against Tsubame's naginata 22 to 28. Only the master changed: of the
veteran against the adept and the novice (four fights each) and the
game's own CPU (`0 0 --fights 4 --same-as OLD --person`), every log and
trace the same as the program before.

Every pairing with the master on all 31 stages (96 a pairing, two runs of
48 from `--first` 0 and 48; the pairings without it play as before):

| Pairing | before: A won, B won | after | past three minutes | longest after (frames) |
|---|---|---|---|---|
| Master against Novice | 65, 31 | 66, 30 | 0 | 2,285 |
| Master against Adept | 64, 32 | 67, 29 | 0 | 5,228 |
| Master against Veteran | 61, 35 | 58, 38 | 0 | 4,014 |
| Master against Master | 49, 47 | 49, 47 | 0 | 5,172 |

On all the stages the master over the veteran gained nothing: of 384
fights (`--first` 0 to 383) 235 to 149 before, 236 to 148 after, 38
fights going otherwise one way and 37 the other. The strings it reads are
most likely the open ground's (not measured further): a dash from some
4,000 off and a string that closes 2,000 more in three blows, which a
stage's walls, rails, obstacles and heights would break up before they
reach. Each level still beats each below it on every stage,
and none of the port's fights went to the clock.

The determinism check (`--check`, the master against the veteran) passes
on both sizes; the rollback self-test (`port-rollback`) passes.

### Walls and heights (2026-11-30, round five)

Round four left it that the master's better choices did not show on the
stages with walls and heights. Measured again with many more fights, they
do, and the walls and the heights are not what keeps the master's lead
there a little smaller. Nothing of the CPU changed in this round; what was
tried is below.

**The fights.** The 23 stages of the 31 that are not the bench's open
eight (`--stages shainto-hq bus-stop lost-bridge tatara-shrine-path
future-dump-site snake-cliff castle-rooftop under-lost-bridge
under-railway water-tower-dam lighthouse kabuki-stage abandoned-ship
ferry-dock shainto-gate purple-cavern abandoned-station railway
abandoned-tunnel abandoned-shipyard building-rooftop building-parking-lot
shainto-cemetery`), the master against the veteran. A fight's fighters,
weapons, places and seed come from its number alone, so fight k on these
stages is fight k of the open bench on another stage, a pairing of its
own:

| The master against the veteran | master won, veteran won | rate |
|---|---|---|
| the 23 stages, fights 0 to 2,303 | 1,487, 817 | 64.5% |
| the 23 stages, fights 2,304 to 4,607 | 1,474, 830 | 64.0% |
| the 23 stages, all 4,608 | 2,961, 1,647 | 64.3% |
| the open eight, fights 0 to 863 | 591, 273 | 68.4% |
| the 23 stages, fights 0 to 863 | 556, 308 | 64.4% |

Of the 864 fights played on both, 178 the master won on the open ground
and lost on the other stage, 143 the other way: a gap of some four points,
two standard errors. With 4,608 fights a rate is good to about a point and
a half either way.

**Round four there.** Its four switches off (`--tune
4:reads_leads=0,4:reads_moves=0,4:lead_busy=0,4:guards_once=0`, round
three's master), the same 864 fights on the 23 stages come to 530 (61.3%)
against 556 (84 fights went otherwise one way, 110 the other), and fights
2,304 to 4,607 to 1,421 (61.7%) against 1,474 (216 and 269, two and a half
standard errors). Its strings help on the walled stages, by some three
points, about as much as on the open ground (64% to 68%); the 384 fights
of "Round four measured" (61% before and after) were too few to see
three points.

**Where the ground comes into it.** `--cpu-log` now ends each line with
the ground (`src/port/cpu_run.c`): the fighter's height and the ground's
under him, the CPU's eight probes and the corners left of its way round an
obstacle. Over the 864 fights on the 23 stages, of the frames of the
fights:

- either fighter was going round an obstacle 0.1% of the time (the kabuki
  stage 6%, Shainto cemetery 3.5%, the rest none or nearly);
- the two stood more than 1,000 apart in height 0.1% of the time (on the
  open eight 0.8%: the terraced and the orange-tree fields);
- the master's way back was not clear 16.8% of the time, on the open eight
  17.1%, and it circled off an edge 7.4% of the time, 6.9% there;
- of its circles, more than half begin with the arena's bound behind it
  and to a side (`CPU_FOUND_BLOCKED_NO_FLOOR`) on both kinds of stage.

The bench's fighters begin a fight close together in the middle of the
stage and its fights are short (a median of 658 frames, 22 seconds), so
the walls, the ledges and the heights seldom come between them. Stage by
stage (about 100 fights each, a rate good to ten points) the master's
rate has nothing to do with any of those: on the castle rooftop, circling
off its drops 55% of the time, 65%; on the abandoned ship, its back to a
rail 36% of the time, 70%; the worst, Shainto cemetery (55%) and the
abandoned tunnel (59%), are not the most walled. The open eight range as
widely, from Kimigaura coast (56%) to the bamboo thicket (80%): three of
them (the bamboo thicket, the orange-tree and the terraced fields, 77% to
80%) make the open bench's lead, the other five come to 63%, as the 23
do. (The bench's open eight also give each stage one place for the master
and one weapon for the first fighter, since the stage is the fight's
number by eight: `fight_args`' first weapon is katana or broadsword by
the number's evenness.)

**What does differ, wound by wound** (the same 864 fights): the veteran
was hurt 853 times on the 23 stages and 952 on the open ground, the master
682 and 618. Most of the difference is the master's blows at an opening
(631 of the veteran's wounds against 723): fewer falls of his to strike
at as he gets up (406 such blows against 465), landing less (42% against
50%), and its blows at an opening whose man is free again before its blade
comes and sidles round it off an edge (of 211 such, 1.4% landed; about
10% on the open ground). Those are of every stage; the walled ones only
have them a little more often.

Every opening's blow by the distance it was struck from (all 2,304
fights; at a man who by then was walking, standing or getting up): from
1,500 to 2,500 off, 43% to 56% of those at a man walking or getting up
landed; from 2,500 to 3,000, 12% to 44%; from 3,000 and further, 4% to
14%, with the master hurt 8% to 14% of the time. Those far ones are the blows that crouch first, slow, and
seen coming.

Tried and left off (the 864 fights on the 23 stages, 556 before; within
two standard errors is within some 20 fights either way):

- the opening judged and its blow picked by where he will be as the blade
  comes, by how it saw him moving, 8, 16 and 24 frames ahead (a man
  getting up slides as he rises): 560, 547, 553;
- an opening struck at only with a blow it knows to come before he is
  free (`times_openings`, with 4 frames' grace and with 6): 58% of the
  first 359 against 65%, and 527;
- an opening from 2,500 off or further gone in on first by a step and the
  blow after it: 228 against 256 of 401; from 3,000 or further let go: 486
  against 500 of 777; walked in on first when there are 12 frames or more
  of it to go: 564, and on fights 864 to 1,250 253 against 254;
- never circling off an edge (`circles` 0): 564, on fights 864 to 2,303
  947 against 931; on the open eight 344 against 367 of 533 (three
  standard errors worse): circling there is worth it. Circling only off a
  drop or the floor's end, not a wall: on the open eight 392 against 401
  of 581;
- not going in on a man with his back to a wall or a drop: 558;
- down near him with the way back walled, rolling to a clear side, not up
  towards him: 562, and on fights 864 to 2,303 932 against 931;
- a man seen sidling across its front met with a quick blow, as one who
  walks into its reach is: 543;
- a thing thrown stepped aside from only once it is seen in flight, not
  as the throw is wound up (of the veteran's throws at it a step aside
  was followed by a hit 54% of the time, none 29%, but that is which
  throws are aimed): 1,473 against 1,487 of 2,304, and the veteran's
  throws hit it 87 times of 168 against 69 of 166: the step at the
  wind-up is in time, the one at the flight is not;
- its level's numbers: `aggression` 32 and 96, 561 and 561; `margin` 0
  and 300, 560 and 532; `punish_frames` 6 and 14, 561 and 558; `lunge` 0,
  two fights otherwise of 383.

## 4. What is left

- Getting about: it walks round the stage's obstacles, on over a drop or
  a step between them, circles off an edge that crowds it (not pressing
  hard) and goes in on a man with his back to one (2026-11-28); none of
  the bench's stages drops a fighter from an edge, so what a fall would do
  is not measured.
- The master over the veteran: 68% of 864 (64% before round four, 58%
  before round three, on the same fights), and 64% of 4,608 on the 23
  stages that are not the bench's open ones, where round four gained three
  points as well ("Walls and heights"): there the walls and heights seldom
  come between them, and the bench's open eight are lifted by three stages
  where the master wins 77% to 80%. What the master still loses most by:
  its blows at an opening the veteran recovers from and guards (the
  veteran's guard a blow that kills), a guard of the wrong kind against a
  crouching step that leads to one of two blows (it staggers), the
  veteran's quick blows from a stand that no reaction can guard, and his
  blows when it is down or getting up; and what was tried and did not
  move it is listed under "Reading his steps" and "His strings". A level
  learned from replays of real players is still the larger idea.
- Dirt between two CPUs comes to little; a gun wins nearly every fight
  against a blade, for the game's CPU too: a gun's fight is another game,
  as the bench's comment had it.
- Levels learned from replays of real players (item 23's files hold every
  input of a fight).
- A person's hands on it: the bench measures CPU against CPU; how each
  level feels to fight is the owner's to say.
