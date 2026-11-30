#!/usr/bin/env python3
"""The training mode driven on the native port (docs/PORT.md, "Training";
ROADMAP 26; include/port_training.h): plans of the play tests' kind on
both sizes of the port (build/port/, build/port32/), with ReBushido's
main menu (--menu rebushido), whose traces must be the same line for line
and whose checkpoints must hold what training did.

- train: the main menu's Training, its page's Training; both sides'
  fighters and weapons picked by the first pad (the dummy's after its
  own), no rule page, the stage page; a fight of versus with training on.
  With Select held: Cross records the dummy, the first pad driving it (a
  change of stance, a step), Cross again stops; L1 keeps the moment;
  Circle plays the slot back, the dummy (which stands) given the same
  buttons at the same frames of the slot; Triangle freezes (no frame of
  the fight while held), Square steps one frame, Triangle runs on; L2
  slow motion (half the frames in the same time), L2 again; R1 puts the
  moment back (the fight's count of frames where it was kept, the
  recording kept, the plan going on). Then the first fighter strikes
  until the dummy falls: two seconds on both start again, still in the
  fight, with no replay and nobody fallen, the count of restarts one;
  the pause menu's Return to Main Menu leaves, training off, to the
  Training page it was chosen on.
- train_guard: --training-dummy guard: the first fighter walks in and
  strikes; the guard looks ahead at each blow (the fight run on unseen,
  the dummy standing): those from afar reach nothing and are let by, the
  first that would land is answered, the dummy given the guard's button
  (Circle or Cross) as it comes. Each blow's sweep is noted for the hit
  areas as the hit test made it (a katana's: two or four triangles).
- train_guard_stand: the same blows at a dummy that stands: the first to
  wound it is the one the guard answered, a few frames on (the two runs
  are the same fight until the answer).
- train_guard_far: --training-dummy guard: the first fighter steps back
  and swings where he starts, out of reach, and the dummy lets every
  blow go by (the guard's looks see none reach it).
- train_thrown: the first side Mikado throws a sub-weapon (R2, Circle)
  at a dummy that stands, which it wounds; its step is noted for the hit
  areas as object_HitFighters tests it.
- train_guard_thrown: the same throw at a dummy that guards: the guard
  looks ahead at the thing's flight (the fight run on unseen, the dummy
  standing), sees it land, and meets it with the frontal attack a frame
  before, which beats it aside: unhurt.
- train_guard_thrown_far: Mikado steps back far before he throws; the
  look sees the thing fall short, and the dummy lets it by.
- train_dirt: a handful of dirt on loose ground (R2, Cross), its reach
  noted as object_DirtHitFighters measures it.
- train_playback: --training-dummy playback: a recording, then the dummy
  plays it round and round by itself, the slot's frames counted again
  from the start each time round.

    python3 tools/port_training.py [--out FOLDER] [--shots FOLDER]
                                   [--only PLAN...] [--rollback]

With --rollback, `train`, `train_guard` and `train_guard_thrown` are run by
tools/port_rollback.py instead: the state saved, put back and run again
every 24 frames across the whole of each, on both sizes, the moments
training keeps and puts back among them and the guard's looks ahead (run
again, and quietly, as the self-test runs its frames).

In WSL, with the programs `make port` builds and the player's disc (as
tools/port_stage_select.py finds them). Exit 0 if every check passes."""
import argparse
import os
import re
import subprocess
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(REPO, 'tools'))
from port_stage_select import HEAD, Report, fight_presses, run_plan  # noqa: E402
from port_match import RB_ARGS, RB_OPENING, RB_START  # noqa: E402

COMPARE = 'compare = ["screen", "stage", "mode", "winner", "port_training_on", "port_training_frames", ' \
          '"port_training_restarts", "port_training_frozen", "port_training_slow", "port_training_recording", ' \
          '"port_training_playing", "port_training_record_at", "port_training_play_at", "port_training_holds", ' \
          '"port_training_p1_shown", "port_training_p2_shown", "p1_defeated", "p2_defeated"]\n'

# The main menu's Singleplayer, its page's third row, Training, and that
# page's first, Training; then the first pad picks its fighter and weapon
# and the dummy's, each under its cursor, and the stage under the stage
# page's.
MENU = '''"menu+30 CROSS", "menu+60 DOWN", "menu+80 DOWN", "menu+110 CROSS", "menu+170 CROSS",
    "select+300 CROSS", "select+340 CROSS", "select+520 CROSS", "select+560 CROSS",
    "stages+40 CROSS"'''

START = RB_START + '''
[[checkpoint]]
name = "select"
when = "menu_page == MENU_PAGE_SELECT"
within = 1500
shot = false
expect = ["port_training_on == 1", "port_match_rule_page == 0"]

[[checkpoint]]
name = "stages"
when = "port_on_stages == 1"
within = 1500
shot = false
expect = ["port_training_on == 1"]

[[checkpoint]]
name = "fight"
when = "screen == SCREEN_FIGHT_UPDATE && winner == FIGHT_NOBODY"
at_frame = true
within = 3000
expect = ["mode == 4", "port_training_on == 1", "port_match_rule == 0", "p2_cpu == 0",
          "port_training_frames <= 2"]
'''

# Select held, and a button under it: one of training's presses.
def chord(at, button):
    """Select held from `at` (a checkpoint and its offset, blanks or `f`
    frames), and `button` pressed a little after."""
    point, _, offset = at.partition('+')
    frames = offset.endswith('f')
    number = int(offset.rstrip('f'))
    unit = 'f' if frames else ''
    return '"%s+%d%s SELECT hold %s", "%s+%d%s %s"' % (
        point, number, unit, '6f' if frames else '14', point, number + (1 if frames else 3), unit, button)


SQUARE = 0x80
CIRCLE = 0x20

TRAIN = 'about = "Training: record, keep the moment, play back, freeze, step, slow, put back, a kill, leave ' \
    '(tools/port_training.py)"\n' + HEAD.replace('limit = 9000', 'limit = 16000') + '''input = [%(opening)s,
    %(menu)s,
    %(record)s, "fight+40f SQUARE", "fight+60f LEFT hold 10f", "fight+80f SQUARE", %(record_stop)s,
    %(keep)s,
    %(play)s,
    %(freeze)s,
    %(step)s,
    %(run_on)s,
    %(slow)s,
    %(slow_off)s,
    %(put_back)s,
    %(strikes)s,
    "fresh+20 START", "fresh+50 DOWN", "fresh+70 DOWN", "fresh+100 CROSS",
]
''' + COMPARE + START + '''
[[checkpoint]]
name = "rec"
when = "port_training_recording == 1"
at_frame = true
within = 300
shot = false
expect = ["port_training_record_at <= 1"]

[[checkpoint]]
name = "rec_square"
when = "port_training_recording == 1 && port_training_p2_shown == %(square)d"
at_frame = true
within = 300
shot = false
expect = ["port_training_p1_shown == 0"]

[[checkpoint]]
name = "recorded"
when = "port_training_recording == 0"
at_frame = true
within = 600
shot = false
expect = ["port_training_record_at > 60"]

[[checkpoint]]
name = "kept"
frames = 30
shot = false

[[checkpoint]]
name = "playing"
when = "port_training_playing == 1"
at_frame = true
within = 600
shot = false
expect = ["port_training_played_slot == 0", "port_training_dummy == 2"]

[[checkpoint]]
name = "play_square"
when = "port_training_playing == 1 && port_training_p2_shown == %(square)d"
at_frame = true
within = 600
shot = false

[[checkpoint]]
name = "played"
when = "port_training_playing == 0"
at_frame = true
within = 600
shot = false
expect = ["port_training_dummy == 0"]

[[checkpoint]]
name = "frozen"
when = "port_training_frozen == 1 && port_training_holding == 1"
within = 600

[[checkpoint]]
name = "frozen2"
after = 40
shot = false
expect = ["port_training_holding == 1"]

[[checkpoint]]
name = "stepped"
after = 40
shot = false
expect = ["port_training_frozen == 1", "port_training_holding == 1"]

[[checkpoint]]
name = "running"
when = "port_training_frozen == 0 && port_training_holding == 0"
within = 200
shot = false

[[checkpoint]]
name = "normal"
after = 120
shot = false

[[checkpoint]]
name = "slow"
when = "port_training_slow == 2"
within = 200
shot = false

[[checkpoint]]
name = "slow2"
after = 120
shot = false

[[checkpoint]]
name = "unslow"
when = "port_training_slow == 0"
within = 300
shot = false

[[checkpoint]]
name = "back"
when = "port_training_frames < 200"
at_frame = true
expect = ["port_training_recording == 0", "port_training_playing == 0", "port_training_slow == 0",
          "port_training_frozen == 0"]

[[checkpoint]]
name = "fell"
when = "p2_defeated != 0"
within = 9000
expect = ["(port_training_p1_shown & 12) == 0"]

[[checkpoint]]
name = "restart"
when = "port_training_restarts == 1 && screen == SCREEN_FIGHT_UPDATE"
within = 400
expect = ["mode == 4", "port_training_on == 1"]

[[checkpoint]]
name = "fresh"
frames = 30
expect = ["screen == SCREEN_FIGHT_UPDATE", "p1_defeated == 0", "p2_defeated == 0", "port_training_restarts == 1",
          "winner == FIGHT_NOBODY"]

[[checkpoint]]
name = "top"
when = "screen == SCREEN_MENU_UPDATE && menu_page == MENU_PAGE_TOP"
within = 1500
expect = ["port_training_on == 0", "port_top_page == 2", "port_top_cursor_training == 0"]
'''

# The first fighter walks in and strikes: the blows from afar reach
# neither the dummy's body nor its blade, and are let by; the first that
# would land is guarded. Each blow's sweep is noted as the hit test made it
# (a katana's blade: two or four triangles, no shaft, no off hand).
GUARD_COMPARE = COMPARE.replace('"p1_defeated"', '"port_training_guards", "port_training_let_by", "fight_distance", "p2_leg_wounds", '
                                '"p2_arm_wounds", "p2_body_wounds", '
                                '"p1_defeated"')
GUARD = 'about = "Training: the dummy guards a blow that would land (tools/port_training.py)"\n' + HEAD + \
    '''input = [%(opening)s,
    %(menu)s,
    %(strikes_fight)s,
]
''' + GUARD_COMPARE + START + '''
[[checkpoint]]
name = "swept"
when = "port_training_sweep_blade_p1 != 0"
at_frame = true
within = 3000
shot = false
expect = ["port_training_sweep_shaft_p1 == 0", "port_training_sweep_off_p1 == 0",
          "port_training_sweep_blade_p1 == 2 || port_training_sweep_blade_p1 == 4",
          "port_training_sweep_p1 == port_training_sweep_blade_p1"]

[[checkpoint]]
name = "guard"
when = "port_training_p2_shown != 0"
at_frame = true
within = 3000
expect = ["port_training_dummy == 1", "port_training_p2_shown == 32 || port_training_p2_shown == 64",
          "port_training_guards > 0", "port_training_let_by > 0"]
'''
# The same blows at a dummy that stands: unhurt at the frame the guard
# answered at (`answered`, from train_guard's run), and wounded or killed
# by that blow a few frames on. The two runs are the same fight until the
# guard's answer.
GUARD_STAND = 'about = "Training: the guarded blows at a dummy that stands (tools/port_training.py)"\n' + HEAD + \
    '''input = [%(opening)s,
    %(menu)s,
    %(strikes_fight)s,
]
''' + GUARD_COMPARE + START + '''
[[checkpoint]]
name = "answered"
when = "port_training_frames >= %(answered)d"
at_frame = true
within = 3000
shot = false
expect = ["port_training_guards == 0", "port_training_let_by == 0", "p2_leg_wounds == 0", "p2_arm_wounds == 0",
          "p2_body_wounds == 0", "p2_defeated == 0"]

[[checkpoint]]
name = "struck"
when = "port_training_frames >= %(answered_on)d"
at_frame = true
within = 300
shot = false
expect = ["p2_leg_wounds != 0 || p2_arm_wounds != 0 || p2_body_wounds != 0 || p2_defeated != 0"]
'''
# The guard weighs the distance: the first fighter swings where he
# starts, stepping back before each, out of reach, and the dummy lets
# every blow go by.
GUARD_FAR = 'about = "Training: the dummy lets a blow out of reach go by (tools/port_training.py)"\n' + HEAD + \
    '''input = [%(opening)s,
    %(menu)s,
    %(swings_fight)s,
]
''' + COMPARE.replace('"p1_defeated"', '"port_training_guards", "port_training_let_by", "fight_distance", '
                      '"p1_defeated"') + START + '''
[[checkpoint]]
name = "let_by"
when = "port_training_let_by > 0"
at_frame = true
within = 3000
shot = false
expect = ["port_training_guards == 0", "port_training_p2_shown == 0"]
[[checkpoint]]
name = "swung"
after = 600
expect = ["port_training_guards == 0", "port_training_let_by >= 8", "p2_defeated == 0"]
'''

# The sweeps of other blades, as the hit test makes them: a pole arm's
# blade and its shaft (the first side's weapon the naginata, the weapon
# page's cursor moved on to it), and a second sword's in the two-sword
# stance (the first side Tatsumi, his stances changed through until the
# off hand's blade is out in a blow).
SWEEP_COMPARE = COMPARE.replace('"p1_defeated"', '"p1_character", "p1_weapon", "port_training_sweep_p1", '
                                '"port_training_sweep_blade_p1", "port_training_sweep_shaft_p1", '
                                '"port_training_sweep_off_p1", "p1_defeated"')
# (the weapon page runs from the naginata on the left to the yari on the
# right, the katana in the middle; the fighters' list down from Kannuki,
# Mikado, Tatsumi)
POLE_MENU = MENU.replace('"select+520 CROSS"', '"select+495 LEFT", "select+505 LEFT", "select+520 CROSS"')
TWO_SWORDS_MENU = MENU.replace('"select+300 CROSS"', '"select+270 DOWN", "select+282 DOWN", "select+300 CROSS"')
POLE = 'about = "Training: a pole arm\'s blade and shaft swept (tools/port_training.py)"\n' + HEAD + \
    '''input = [%(opening)s,
    %(pole_menu)s,
    %(strikes_fight)s,
]
''' + SWEEP_COMPARE + START + '''
[[checkpoint]]
name = "shaft"
when = "port_training_sweep_shaft_p1 != 0"
at_frame = true
within = 3000
expect = ["p1_weapon == 4", "port_training_sweep_blade_p1 == 2 || port_training_sweep_blade_p1 == 4",
          "port_training_sweep_shaft_p1 == 2 || port_training_sweep_shaft_p1 == 4",
          "port_training_sweep_off_p1 == 0",
          "port_training_sweep_p1 == port_training_sweep_blade_p1 + port_training_sweep_shaft_p1"]
'''
TWO_SWORDS = 'about = "Training: a second sword\'s blade swept (tools/port_training.py)"\n' + HEAD + \
    '''input = [%(opening)s,
    %(two_swords_menu)s,
    %(stance_strikes)s,
]
''' + SWEEP_COMPARE + START + '''
[[checkpoint]]
name = "off_hand"
when = "port_training_sweep_off_p1 != 0"
at_frame = true
within = 4000
expect = ["p1_character == 1", "port_training_sweep_off_p1 == 2 || port_training_sweep_off_p1 == 4",
          "port_training_sweep_shaft_p1 == 0",
          "port_training_sweep_p1 == port_training_sweep_blade_p1 + port_training_sweep_off_p1"]
'''

# A gun's shot, its line as the hit test casts it: the first side Tsubame,
# whose weapon is the long gun (every fighter open, --unlock-all; the
# list's second column, its last).
GUN_MENU = MENU.replace('"select+300 CROSS"', '"select+190 RIGHT", "select+210 DOWN", "select+222 DOWN", '
                        '"select+234 DOWN", "select+246 DOWN", "select+300 CROSS"')
GUN = 'about = "Training: a gun\'s shot (tools/port_training.py)"\n' + HEAD + \
    '''input = [%(opening)s,
    %(gun_menu)s,
    %(strikes_fight)s,
]
''' + SWEEP_COMPARE.replace('"p1_defeated"', '"port_training_shots_p1", "p1_defeated"') + START + '''
[[checkpoint]]
name = "shot"
when = "port_training_shots_p1 != 0"
at_frame = true
within = 3000
expect = ["p1_weapon == 6 || p1_weapon == 7", "port_training_shots_p1 == 1"]
'''

# Things thrown, their steps as object_HitFighters tests them: the first
# side Mikado (the list's second), who carries two sub-weapons, throws one
# where he starts (R2 crouches, the frontal button throws: the game's CPU's
# g_cpu_script_throw). At a dummy that stands it lands; at one that
# guards, the guard's look at the thing thrown sees it land and meets it
# with an attack begun as it comes, which beats it aside, unhurt.
THROWN_COMPARE = COMPARE.replace('"p1_defeated"', '"p1_character", "port_training_thrown_p1", '
                                 '"port_training_thrown_guards", "port_training_thrown_let_by", '
                                 '"port_training_guards", "fight_distance", "p2_leg_wounds", "p2_arm_wounds", '
                                 '"p2_body_wounds", "p1_defeated"')
THROWN_MENU = MENU.replace('"select+300 CROSS"', '"select+282 DOWN", "select+300 CROSS"')
THROW = '"fight+%(at)df R2 hold 14f", "fight+%(throw)df CIRCLE"'
# how long Mikado steps back before the throw that falls short
BACK_FRAMES = 300
THROWN = 'about = "Training: a thing thrown, at a dummy that stands (tools/port_training.py)"\n' + HEAD + \
    '''input = [%(opening)s,
    %(thrown_menu)s,
    %(throw)s,
]
''' + THROWN_COMPARE + START + '''
[[checkpoint]]
name = "thrown"
when = "port_training_thrown_p1 != 0"
at_frame = true
within = 600
expect = ["p1_character == 2", "port_training_thrown_p1 == 1", "port_training_thrown_guards == 0"]

[[checkpoint]]
name = "flying"
frames = 4

[[checkpoint]]
name = "landed"
when = "port_training_thrown_p1 == 0"
at_frame = true
within = 300
expect = ["p2_leg_wounds != 0 || p2_arm_wounds != 0 || p2_body_wounds != 0 || p2_defeated != 0",
          "object0_kind == 2", "object0_can_hit == 0"]
'''
GUARD_THROWN = 'about = "Training: the dummy guards a thing thrown (tools/port_training.py)"\n' + HEAD + \
    '''input = [%(opening)s,
    %(thrown_menu)s,
    %(throw)s,
]
''' + THROWN_COMPARE + START + '''
[[checkpoint]]
name = "thrown"
when = "port_training_thrown_p1 != 0"
at_frame = true
within = 600
expect = ["p1_character == 2", "port_training_thrown_p1 == 1"]

[[checkpoint]]
name = "met"
when = "port_training_thrown_guards != 0"
at_frame = true
within = 300
expect = ["port_training_p2_shown == 32", "port_training_thrown_p1 == 1",
          "p2_leg_wounds == 0", "p2_arm_wounds == 0", "p2_body_wounds == 0"]

[[checkpoint]]
name = "aside"
when = "port_training_thrown_p1 == 0"
at_frame = true
within = 300
expect = ["object0_kind == 2", "object0_can_hit == 0", "object0_stuck == 0"]

[[checkpoint]]
name = "after"
frames = 60
expect = ["p2_leg_wounds == 0", "p2_arm_wounds == 0", "p2_body_wounds == 0", "p2_defeated == 0",
          "port_training_thrown_guards <= 2", "port_training_guards == 0"]
'''

# Thrown from far off: Mikado steps back first, and what he throws falls
# short; the guard's look sees it reach nothing, and the dummy lets it by.
GUARD_THROWN_FAR = 'about = "Training: the dummy lets a thing thrown that falls short go by ' \
    '(tools/port_training.py)"\n' + HEAD + \
    '''input = [%(opening)s,
    %(thrown_menu)s,
    "fight+5f LEFT hold %(back)df", %(throw_far)s,
]
''' + THROWN_COMPARE + START + '''
[[checkpoint]]
name = "thrown"
when = "port_training_thrown_p1 != 0"
at_frame = true
within = 1200
expect = ["p1_character == 2", "port_training_thrown_p1 == 1"]

[[checkpoint]]
name = "let_by"
when = "port_training_thrown_let_by != 0"
at_frame = true
within = 100
expect = ["port_training_thrown_guards == 0"]

[[checkpoint]]
name = "fallen"
when = "object0_can_hit == 0"
at_frame = true
within = 300
expect = ["port_training_thrown_guards == 0", "port_training_p2_shown == 0", "object0_stuck == 0",
          "p2_leg_wounds == 0", "p2_arm_wounds == 0", "p2_body_wounds == 0", "p2_defeated == 0"]
'''

# A handful of dirt (R2, then the reverse button, on loose ground: the
# stage page's cursor moved on twice), its reach as
# object_DirtHitFighters measures it.
DIRT_MENU = MENU.replace('"stages+40 CROSS"', '"stages+20 RIGHT", "stages+35 RIGHT", "stages+70 CROSS"')
DIRT = 'about = "Training: a handful of dirt (tools/port_training.py)"\n' + HEAD + \
    '''input = [%(opening)s,
    %(dirt_menu)s,
    "fight+30f R2 hold 14f", "fight+36f CROSS",
]
''' + COMPARE.replace('"p1_defeated"', '"port_training_dirt_p1", "port_training_thrown_p1", "p1_defeated"') + \
    START + '''
[[checkpoint]]
name = "dirt"
when = "port_training_dirt_p1 != 0"
at_frame = true
within = 200
expect = ["port_training_dirt_p1 == 1", "port_training_thrown_p1 == 0"]

[[checkpoint]]
name = "dirt_on"
frames = 3
expect = ["port_training_dirt_p1 == 1"]
'''

PLAYBACK ='about = "Training: the dummy plays its slot back round and round (tools/port_training.py)"\n' + \
    HEAD + '''input = [%(opening)s,
    %(menu)s,
    %(record)s, "fight+40f SQUARE", %(record_stop)s,
]
''' + COMPARE + START + '''
[[checkpoint]]
name = "recorded"
when = "port_training_recording == 0 && port_training_record_at > 0"
at_frame = true
within = 600
shot = false
expect = ["port_training_record_at == 30"]

[[checkpoint]]
name = "round1"
when = "port_training_playing == 1 && port_training_play_at == 29"
at_frame = true
within = 300
shot = false
expect = ["port_training_dummy == 2"]

[[checkpoint]]
name = "round2"
when = "port_training_playing == 1 && port_training_play_at == 2"
at_frame = true
within = 300
shot = false
expect = ["port_training_dummy == 2", "port_training_played_slot == 0"]

[[checkpoint]]
name = "round2_square"
when = "port_training_p2_shown == %(square)d"
at_frame = true
within = 300
shot = false
'''


def values():
    return dict(opening=', '.join(RB_OPENING), menu=MENU, square=SQUARE,
                record=chord('fight+30f', 'CROSS'), record_stop=chord('fight+100f', 'CROSS'),
                keep=chord('fight+130f', 'L1'), play=chord('fight+160f', 'CIRCLE'),
                freeze=chord('played+20f', 'TRIANGLE'), step=chord('frozen2+4f', 'SQUARE'),
                run_on=chord('stepped+4f', 'TRIANGLE'), slow=chord('normal+4f', 'L2'),
                slow_off=chord('slow2+4f', 'L2'), put_back=chord('unslow+10f', 'R1'),
                strikes=fight_presses().replace('"fight+', '"back+'), strikes_fight=fight_presses(),
                swings_fight=fight_presses(rounds=14, pattern=[(5, 'LEFT hold 15f'), (40, 'CIRCLE')]),
                pole_menu=POLE_MENU, two_swords_menu=TWO_SWORDS_MENU, gun_menu=GUN_MENU,
                thrown_menu=THROWN_MENU, throw=THROW % dict(at=30, throw=36),
                back=BACK_FRAMES, throw_far=THROW % dict(at=BACK_FRAMES + 15, throw=BACK_FRAMES + 21),
                dirt_menu=DIRT_MENU,
                stance_strikes=fight_presses(rounds=24, every=80, pattern=[
                    (0, 'SQUARE'), (20, 'RIGHT hold 20f'), (45, 'CIRCLE'), (60, 'CROSS')]))

# The guard's look must not change what is heard (the fight run on
# unseen leaves the sound chip, the remastered mix and the music where
# they were): train_guard_far's blows, none of which the dummy guards,
# with the dummy guarding and standing, run ahead a frame and the sound
# remastered as a player hears it, give the same trace and the same
# sound, sample for sample (--wav).
SOUND = GUARD_FAR.split('\n[[checkpoint]]\nname = "let_by"')[0] + '''
[[checkpoint]]
name = "swung"
after = 600
shot = false
'''
SOUND_ARGS = ['--sound', 'remastered', '--run-ahead', '1']
SOUND_PLANS = ('train_sound_guard', 'train_sound_stand')


PLANS = [
    ('train', TRAIN, RB_ARGS + ['--match', 'single']),
    ('train_guard', GUARD, RB_ARGS + ['--match', 'single', '--training-dummy', 'guard']),
    ('train_guard_stand', GUARD_STAND, RB_ARGS + ['--match', 'single', '--training-dummy', 'stand']),
    ('train_pole', POLE, RB_ARGS + ['--match', 'single']),
    ('train_two_swords', TWO_SWORDS, RB_ARGS + ['--match', 'single']),
    ('train_gun', GUN, RB_ARGS + ['--match', 'single', '--unlock-all']),
    ('train_guard_far', GUARD_FAR, RB_ARGS + ['--match', 'single', '--training-dummy', 'guard']),
    ('train_thrown', THROWN, RB_ARGS + ['--match', 'single', '--training-dummy', 'stand']),
    ('train_guard_thrown', GUARD_THROWN, RB_ARGS + ['--match', 'single', '--training-dummy', 'guard']),
    ('train_guard_thrown_far', GUARD_THROWN_FAR, RB_ARGS + ['--match', 'single', '--training-dummy', 'guard']),
    ('train_dirt', DIRT, RB_ARGS + ['--match', 'single']),
    ('train_playback', PLAYBACK.replace('%(record_stop)s', '%(record_stop_short)s'),
     RB_ARGS + ['--match', 'single', '--training-dummy', 'playback']),
    ('train_sound_guard', SOUND, RB_ARGS + ['--match', 'single', '--training-dummy', 'guard'] + SOUND_ARGS),
    ('train_sound_stand', SOUND, RB_ARGS + ['--match', 'single', '--training-dummy', 'stand'] + SOUND_ARGS),
]


def reached(out, name, bits, trace):
    """Each checkpoint's values, by name, as the trace has them."""
    with open(os.path.join(out, '%s-plan%d.txt' % (name, bits)), encoding='utf-8') as f:
        order = [line.split()[1] for line in f if line.startswith('var ')]
    found = {}
    for line in trace.splitlines():
        word = line.split()
        if len(word) > 3 and word[0] == 'cp' and word[1] != '(failure)':
            found[word[1]] = dict(zip(order, (int(v) for v in word[3:])))
    return found


def check_train(report, cps):
    """What `train`'s checkpoints hold beside one another."""
    need = ['rec_square', 'play_square', 'frozen', 'frozen2', 'stepped', 'running', 'normal', 'slow', 'slow2',
            'kept', 'unslow', 'back']
    if not all(n in cps for n in need):
        report.check(False, 'train: every checkpoint for the checks beside one another reached')
        return
    frames = lambda n: cps[n]['port_training_frames']  # noqa: E731
    report.check(cps['play_square']['port_training_play_at'] == cps['rec_square']['port_training_record_at'],
                 'train: the dummy was given Square at the frame of the slot it was recorded at (%d, %d)'
                 % (cps['play_square']['port_training_play_at'], cps['rec_square']['port_training_record_at']))
    report.check(frames('frozen2') == frames('frozen'),
                 'train: no frame of the fight while frozen (%d, %d)' % (frames('frozen'), frames('frozen2')))
    report.check(cps['frozen2']['port_training_holds'] > cps['frozen']['port_training_holds'] + 10,
                 'train: the frozen fight held frame after frame (%d, %d)'
                 % (cps['frozen']['port_training_holds'], cps['frozen2']['port_training_holds']))
    report.check(frames('stepped') == frames('frozen2') + 1,
                 'train: a step is one frame (%d, %d)' % (frames('frozen2'), frames('stepped')))
    normal = frames('normal') - frames('running')
    slow = frames('slow2') - frames('slow')
    report.check(normal >= 55 and abs(2 * slow - normal) <= 4,
                 'train: slow motion has half the frames in the same time (%d, then %d in 120 blanks)'
                 % (normal, slow))
    report.check(abs(frames('back') - frames('kept')) <= 30 and frames('back') < frames('unslow'),
                 'train: the moment put back takes the fight back to where it was kept (%d kept near %d, '
                 'back to %d from %d)' % (frames('kept') - 30, frames('kept'), frames('back'), frames('unslow')))


# The guard's looks ahead, as the run's log says them at its end: how many
# blows it looked at, and of them how many would land on the dummy, meet its
# blade or reach neither; what the plan's blows must give.
# The frames from the guard's answer to its blow's last frame of hitting:
# a dummy that stands has been struck by then.
ANSWER_TO_BLOW = 8
LOOKS = {
    'train_guard': lambda looks, body, blade, short, given_up: body == 1 and short >= 1 and given_up == 0,
    'train_guard_far': lambda looks, body, blade, short, given_up: looks >= 4 and short == looks,
}
# The same of the looks at a thing thrown.
THROWN_LOOKS = {
    'train_guard_thrown': lambda looks, lands, short, given_up: looks == 1 and lands == 1 and given_up == 0,
    'train_guard_thrown_far': lambda looks, lands, short, given_up: looks >= 1 and lands == 0 and short == looks,
}
THROWN_LOOK_LINE = re.compile(r'training: the guard looked ahead at (\d+) flights of a thing thrown: (\d+) would '
                              r'land, (\d+) would not reach it \((\d+) looks given up\)')
LOOK_LINE = re.compile(r'training: the guard looked ahead at (\d+) blows: (\d+) would land, (\d+) would meet '
                       r"the dummy's blade, (\d+) would not reach it \((\d+) looks given up\)")


# What --rollback runs: training's moments, and the guard's looks ahead (a
# frame run again finds the look its first run made).
ROLLED_BACK = ('train', 'train_guard', 'train_guard_thrown')


def check_sound(report, out, traces):
    """The guard's looks ahead changed nothing of the fight nor of what
    is heard (SOUND)."""
    guard, stand = SOUND_PLANS
    with open(os.path.join(out, '%s-log64.txt' % guard), encoding='utf-8', errors='replace') as f:
        found = LOOK_LINE.search(f.read())
    report.check(found is not None and int(found.group(1)) >= 4,
                 '%s: the guard looked ahead at the blows (%s)' % (guard, found.group(1) if found else 'no looks'))
    def fight(trace):
        # the checkpoints where they were reached (their values hold the
        # guard's own counts and the dummy's setting), and every press of
        # the sound chip's keys; not the wav's own name
        return [' '.join(line.split()[:3]) if line.startswith('cp ') else line
                for line in trace.splitlines() if not line.startswith('sound wav ')]

    report.check(fight(traces[guard]) == fight(traces[stand]),
                 '%s: the same fight and the same keys of the sound chip as %s' % (guard, stand))
    wavs = []
    for name in SOUND_PLANS:
        path = os.path.join(out, name + '.wav')
        with open(path, 'rb') as f:
            wavs.append(f.read())
    report.check(len(wavs[0]) > 44 * 1000 and wavs[0] == wavs[1],
                 '%s: the same sound as %s, sample for sample (%d and %d bytes)'
                 % (guard, stand, len(wavs[0]), len(wavs[1])))


def check_looks(report, out, name, bits):
    """The guard looked ahead at the plan's blows, and saw where they went."""
    with open(os.path.join(out, '%s-log%d.txt' % (name, bits)), encoding='utf-8', errors='replace') as f:
        found = LOOK_LINE.search(f.read())
    seen = [int(v) for v in found.groups()] if found else [0, 0, 0, 0, 0]
    report.check(found is not None and LOOKS[name](*seen),
                 '%s: %d-bit: the guard looked ahead at %d blows: %d would land, %d meet its blade, %d not reach it '
                 '(%d given up)' % ((name, bits) + tuple(seen)))


def check_thrown_looks(report, out, name, bits):
    """The guard looked ahead at the plan's throws, and saw where they went."""
    with open(os.path.join(out, '%s-log%d.txt' % (name, bits)), encoding='utf-8', errors='replace') as f:
        found = THROWN_LOOK_LINE.search(f.read())
    seen = [int(v) for v in found.groups()] if found else [0, 0, 0, 0]
    report.check(found is not None and THROWN_LOOKS[name](*seen),
                 '%s: %d-bit: the guard looked ahead at %d flights of a thing thrown: %d would land, %d not reach it '
                 '(%d given up)' % ((name, bits) + tuple(seen)))


def main(argv):
    parser = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    parser.add_argument('--out', default=os.path.join(REPO, 'build', 'training'))
    parser.add_argument('--shots', default=None)
    parser.add_argument('--only', nargs='*',
                        help='the plans to run (train, train_guard, train_guard_stand, train_pole, '
                             'train_two_swords, train_gun, train_guard_far, train_thrown, train_guard_thrown, '
                             'train_guard_thrown_far, train_dirt, train_playback, train_sound_guard, train_sound_stand)')
    parser.add_argument('--rollback', action='store_true',
                        help='train, train_guard and train_guard_thrown through tools/port_rollback.py '
                             'instead, rolled back '
                             'every 24 frames')
    args = parser.parse_args(argv[1:])
    import playtest
    report = Report()
    out = os.path.abspath(args.out)
    os.makedirs(out, exist_ok=True)
    vals = dict(values(), record_stop_short=chord('fight+60f', 'CROSS'))
    sounds = {}
    plans = PLANS
    if args.only:
        plans = [plan for plan in plans if plan[0] in args.only]
    if args.rollback:
        code = 0
        for name, text, extra in [plan for plan in plans if plan[0] in ROLLED_BACK]:
            toml = os.path.join(out, '%s-rollback.toml' % name)
            with open(toml, 'w', encoding='utf-8', newline='\n') as f:
                text = re.sub(r'^shot = .*\n', '', text % vals, flags=re.M)
                f.write(re.sub(r'^(name = .*)$', r'\1\nshot = false', text, flags=re.M))
            code |= subprocess.run([sys.executable, os.path.join(REPO, 'tools', 'port_rollback.py'), '--test', toml,
                                    '--out', os.path.join(out, 'rollback-' + name)]
                                   + ['--with=' + arg for arg in extra], cwd=REPO).returncode
        return code
    for name, text, extra in plans:
        if name == 'train_guard_stand' and 'answered' not in vals:
            report.check(False, 'train_guard_stand: train_guard run first, for the frame its guard answered at')
            continue
        if name in SOUND_PLANS:
            extra = extra + ['--wav', os.path.join(out, name + '.wav')]
        traces = run_plan(playtest, report, out, name, text % vals, extra, args.shots)
        if traces is None:
            return 1
        if name in SOUND_PLANS:
            sounds[name] = traces[64]
            if len(sounds) == len(SOUND_PLANS):
                check_sound(report, out, sounds)
        if name == 'train':
            for bits in (64, 32):
                check_train(report, reached(out, name, bits, traces[bits]))
        if name in LOOKS:
            for bits in (64, 32):
                check_looks(report, out, name, bits)
        if name in THROWN_LOOKS:
            for bits in (64, 32):
                check_thrown_looks(report, out, name, bits)
        if name == 'train_guard':
            # the frame the guard answered at, which train_guard_stand's
            # dummy is struck after
            guard = reached(out, name, 64, traces[64]).get('guard')
            if guard is not None:
                vals.update(answered=guard['port_training_frames'],
                            answered_on=guard['port_training_frames'] + ANSWER_TO_BLOW)
    return 1 if report.failed else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
