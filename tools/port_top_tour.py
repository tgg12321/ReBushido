#!/usr/bin/env python3
"""ReBushido's main menu walked on the native port (docs/PLAYING.md, "The
main menu"; docs/PORT.md, "ReBushido's main menu";
include/port_top_menu.h): one plan of the play tests' kind with
`--menu rebushido`, on both sizes of the port (build/port/,
build/port32/), whose traces must be the same line for line and whose
checkpoints hold the page and each page's cursor after every press:

- the top page, Singleplayer, Multiplayer and Options, the cursor down
  and up over them (the three empty places between passed over);
  Multiplayer's page, Versus, Online Play, Tournament and Back, and Back;
  Singleplayer's page, Story, Vs. CPU, Training, Group Battle (Slash shut
  on an empty save) and Back; Training's page under it, Training,
  Classic Training, Training Options and Back; Triangle from it to
  Singleplayer's page, Back from it the same, Triangle to the top page;
- Vs. CPU chosen, Triangle on its battle type page: back on the
  Singleplayer page, the cursor on Vs. CPU;
- Versus chosen from Multiplayer's page, a fight, the pause's Return to
  Main Menu: back on the Multiplayer page, the cursor on Versus;
- the menu left alone until the opening plays, and the title pressed
  through: the top page again, its cursor on Multiplayer.

With --pictures FOLDER the plan is played again in the window's program
(build/port-sdl/linux/rebushido, `make port-sdl`; no window shown: SDL's
offscreen driver and software OpenGL) and the window's own pixels kept at
each page's checkpoints, as PNGs in FOLDER.

    python3 tools/port_top_tour.py [--out FOLDER] [--pictures FOLDER]

In WSL, with the programs `make port` builds and the player's disc. Exits
1 if anything fails.
"""
import argparse
import os
import shutil
import subprocess
import sys
import threading
import time

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(REPO, 'tools'))
from port_stage_select import HEAD, Report, run_plan, window_raw  # noqa: E402
from port_match import RB_ARGS, RB_OPENING, RB_START  # noqa: E402

# the pages (port_top_menu.h, PORT_TOP_PAGE_...)
TOP, SINGLE, TRAINING, MULTI = 0, 1, 2, 3
CURSORS = {TOP: 'port_top_cursor_top', SINGLE: 'port_top_cursor_single', TRAINING: 'port_top_cursor_training',
           MULTI: 'port_top_cursor_multi'}
# A press every STEP blanks from the menu's checkpoint, PRESS_IN after a
# checkpoint; each checkpoint STEP after the one before.
STEP = 30
PRESS_IN = 10
# The walk over the pages: (the press, the page after it, its cursor
# after it, the picture's name or None). The first is no press: the menu
# as it comes up.
WALK = [
    (None, TOP, 0, 'top-singleplayer'),
    ('DOWN', TOP, 1, 'top-multiplayer'),
    ('DOWN', TOP, 5, 'top-options'),
    ('UP', TOP, 1, None),
    ('CROSS', MULTI, 0, 'multi-versus'),
    ('DOWN', MULTI, 1, 'multi-online'),
    ('DOWN', MULTI, 2, 'multi-tournament'),
    ('DOWN', MULTI, 5, 'multi-back'),
    ('CROSS', TOP, 1, None),
    ('UP', TOP, 0, None),
    ('CROSS', SINGLE, 0, 'single-story'),
    ('DOWN', SINGLE, 1, 'single-vscpu'),
    ('DOWN', SINGLE, 2, 'single-training'),
    ('DOWN', SINGLE, 4, 'single-group'),
    ('DOWN', SINGLE, 5, 'single-back'),
    ('UP', SINGLE, 4, None),
    ('UP', SINGLE, 2, None),
    ('CROSS', TRAINING, 0, 'training-training'),
    ('DOWN', TRAINING, 1, 'training-classic'),
    ('DOWN', TRAINING, 2, 'training-options'),
    ('DOWN', TRAINING, 5, 'training-back'),
    ('TRIANGLE', SINGLE, 2, None),
    ('CROSS', TRAINING, 5, None),
    ('CROSS', SINGLE, 2, None),
    ('TRIANGLE', TOP, 0, None),
    ('CROSS', SINGLE, 2, None),
    ('UP', SINGLE, 1, None),
]
# then Cross: Vs. CPU, whose battle type page Triangle leaves


def walk_text():
    presses = []
    checks = []
    for i, (press, page, cursor, _) in enumerate(WALK):
        if press is not None:
            presses.append('"menu+%d %s"' % (STEP * i + PRESS_IN, press))
        checks.append('''
[[checkpoint]]
name = "s%d"
after = %d
shot = false
expect = ["port_top_page == %d", "%s == %d", "port_top_covered == 0"]
''' % (i, STEP, page, CURSORS[page], cursor))
    presses.append('"menu+%d CROSS"' % (STEP * len(WALK) + PRESS_IN))
    return presses, ''.join(checks)


WALK_PRESSES, WALK_CHECKS = walk_text()

# Versus's fight (tools/port_menus_test.py's): Single fight, both pick
# what is under the cursor, the stage; paused at its 60th blank, Return to
# Main Menu (the pause's third row).
AFTER = '''
[[checkpoint]]
name = "rule"
when = "port_match_rule_page == 1 && menu_page == MENU_PAGE_SELECT"
within = 1500
shot = false

[[checkpoint]]
name = "back1"
when = "screen == SCREEN_MENU_UPDATE && menu_page == MENU_PAGE_TOP && screen_frames >= 30"
within = 1500
shot = false
expect = ["port_top_page == 1", "port_top_cursor_single == 1"]

[[checkpoint]]
name = "rule2"
when = "port_match_rule_page == 1 && config_mode == 4 && menu_page == MENU_PAGE_SELECT"
within = 1500
shot = false

[[checkpoint]]
name = "grid"
when = "port_match_rule_page == 0"
within = 1000
shot = false

[[checkpoint]]
name = "fight"
when = "screen == SCREEN_FIGHT_UPDATE && winner == FIGHT_NOBODY"
within = 6000
shot = false
expect = ["mode == 4"]

[[checkpoint]]
name = "back2"
when = "screen == SCREEN_MENU_UPDATE && menu_page == MENU_PAGE_TOP && screen_frames >= 30"
within = 3000
shot = false
expect = ["port_top_page == 3", "port_top_cursor_multi == 0", "port_top_cursor_top == 1"]

[[checkpoint]]
name = "movie2"
when = "screen == SCREEN_MOVIE"
within = 4000
shot = false

[[checkpoint]]
name = "menu2"
when = "screen == SCREEN_MENU_UPDATE && menu_page == MENU_PAGE_TOP && screen_frames >= 60"
within = 4000
shot = false
expect = ["port_top_page == 0", "port_top_cursor_top == 1", "port_top_cursor_multi == 0"]
'''
AFTER_PRESSES = [
    '"rule+30 TRIANGLE"',
    '"back1+20 TRIANGLE"', '"back1+50 DOWN"', '"back1+80 CROSS"', '"back1+110 DOWN"', '"back1+140 CROSS"',
    '"rule2+30 CROSS"', '"grid+60 CROSS"', '"grid+70 P2 CROSS"', '"grid+260 CROSS"', '"grid+300 P2 CROSS"',
    '"grid+860 CROSS"',
    '"fight+60 START"', '"fight+100 DOWN"', '"fight+130 DOWN"', '"fight+170 CROSS"',
    '"movie2+300 START"', '"movie2+600 CROSS"', '"movie2+900 START"',
]
PICTURES_AFTER = {'back1': 'back-from-vscpu', 'back2': 'back-from-versus-fight', 'menu2': 'after-the-opening'}

TEXT = 'about = "ReBushido\'s main menu: its pages and the ways back (tools/port_top_tour.py)"\n' + \
    HEAD.replace('limit = 9000', 'limit = 16000') + 'input = [%s,\n    %s,\n    %s,\n]\n' % (
        ', '.join(RB_OPENING), ', '.join(WALK_PRESSES), ', '.join(AFTER_PRESSES)) + RB_START + WALK_CHECKS + AFTER

WINDOW_PROGRAM = os.path.join('build', 'port-sdl', 'linux', 'rebushido')
WINDOW_SIZE = '1280x960'
# how often the window's pixels are kept: a checkpoint's picture is the
# last kept at or before it, which is past the press before it (a step's
# press is STEP - PRESS_IN before its checkpoint, a way back's
# checkpoint waits for the menu's 30 frames)
WINDOW_TAP_EVERY = 10


def wanted_pictures(trace):
    """{blank: picture's name} from the 64-bit run's trace."""
    names = {'s%d' % i: picture for i, (_, _, _, picture) in enumerate(WALK) if picture}
    names.update(PICTURES_AFTER)
    blanks = {}
    for line in trace.splitlines():
        word = line.split()
        if len(word) > 2 and word[0] == 'cp' and word[1] in names:
            blank = int(word[2])
            blanks[blank - blank % WINDOW_TAP_EVERY] = names[word[1]]
    return blanks


def window_pictures(playtest, report, out, trace, folder):
    """The plan again in the window's program, its pictures into `folder`."""
    program = os.path.join(REPO, WINDOW_PROGRAM)
    if not report.check(os.path.isfile(program), 'the window\'s program is built (%s)' % WINDOW_PROGRAM):
        return
    blanks = wanted_pictures(trace)
    work = os.path.join(out, 'window')
    if os.path.isdir(work):
        shutil.rmtree(work)
    tap = os.path.join(work, 'tap')
    os.makedirs(tap)
    toml = os.path.join(work, 'plan.toml')
    with open(toml, 'w', encoding='utf-8', newline='\n') as f:
        f.write(TEXT)
    playtest.PORT_PROGRAM = program
    playtest.PORT_SYMBOLS = program + '.sym'
    test = playtest.Test(toml)
    disc = playtest.Disc('port')
    test.set_discs([disc])
    _, lines = test.plan(disc, playtest.header_names(), 1)
    plan = os.path.join(work, 'plan.txt')
    with open(plan, 'w', encoding='utf-8', newline='\n') as f:
        f.write('\n'.join(lines) + '\n')
    config = os.path.join(work, 'rebushido.cfg')
    with open(config, 'w', encoding='utf-8', newline='\n') as f:
        f.write('fullscreen = off\nupdates = off\nfps = off\n')
    cmd = [program, '--image', playtest.RETAIL_CUE] + RB_ARGS + [
        '--plan', plan, '--no-cards', '--fast', '--no-fps', '--window', WINDOW_SIZE, '--config', config,
        '--out', work, '--frames', str(max(blanks) + WINDOW_TAP_EVERY), '--log', os.path.join(work, 'log.txt'),
        '--tap-window', tap, '--tap-every', str(WINDOW_TAP_EVERY)]
    env = dict(os.environ, SDL_VIDEODRIVER='offscreen', SDL_AUDIODRIVER='dummy', LIBGL_ALWAYS_SOFTWARE='1')
    wanted = set('window-%06d.raw' % blank for blank in blanks)
    done = threading.Event()

    def sweep():
        # the pictures not wanted, let go as they come
        while True:
            stop = done.wait(0.5)
            for entry in os.listdir(tap):
                if entry not in wanted:
                    try:
                        os.remove(os.path.join(tap, entry))
                    except OSError:
                        pass
            if stop:
                return
    sweeper = threading.Thread(target=sweep, daemon=True)
    sweeper.start()
    began = time.time()
    with open(os.path.join(work, 'trace.txt'), 'wb') as o:
        subprocess.run(cmd, cwd=REPO, env=env, stdout=o, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL,
                       timeout=3600)
    done.set()
    sweeper.join()
    os.makedirs(folder, exist_ok=True)
    kept = 0
    for blank, name in sorted(blanks.items()):
        path = os.path.join(tap, 'window-%06d.raw' % blank)
        if not report.check(os.path.isfile(path), 'window: the picture `%s` (blank %d)' % (name, blank)):
            continue
        w, h, rgb = window_raw(path)
        playtest.write_png(os.path.join(folder, '%02d-%s.png' % (kept, name)), w, h, rgb)
        os.remove(path)
        kept += 1
    print('port_top_tour: window: %d pictures in %s (%.0f s)' % (kept, folder, time.time() - began), flush=True)


def main(argv):
    parser = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    parser.add_argument('--out', default=os.path.join(REPO, 'build', 'top_tour'))
    parser.add_argument('--pictures', default=None, help='the window\'s pictures of the pages, into this folder')
    args = parser.parse_args(argv[1:])
    import playtest
    report = Report()
    out = os.path.abspath(args.out)
    os.makedirs(out, exist_ok=True)
    traces = run_plan(playtest, report, out, 'top_tour', TEXT, RB_ARGS, None)
    if traces is None:
        return 1
    if args.pictures:
        window_pictures(playtest, report, out, traces[64], os.path.abspath(args.pictures))
    print('port_top_tour: %s' % ('every check held' if not report.failed else '%d failed' % report.failed))
    return 1 if report.failed else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
