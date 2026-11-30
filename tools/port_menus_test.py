#!/usr/bin/env python3
"""The window's pages in the game's look, held to their sound (docs/PORT.md,
"The window's pages in the game's look"; docs/PLAYING.md, "The settings
menu", "Playing online").

    python tools/port_menus_test.py [--image CUE] [--only CASE,...]

On Windows (Windows' own Python), after `make port-sdl-windows`; from WSL
or Linux it runs the Linux window's program (`make port-sdl`). Each case
runs the window's program as a test runs it (no window shown, no sound:
SDL's dummy drivers, --hidden, --fast), with ReBushido's main menu
(--menu rebushido) and a plan of presses, keeps its sound (--wav) and
reads what it did from its log, its output and the WAV:

  menu     the main menu: Singleplayer and back (the game's own confirm
           and cancel), the cursor over the top page (the game's own
           cursor), Multiplayer, down to Online Play and Online Play:
           the online pages open beside the
           game, which runs on under them. On them down, down, up, Host a
           room, back, back; then Options: the settings menu, beside the
           game too, down, down, up, a group, back, close. Then Online
           Play again, Join by address, Host: the meeting, where the game
           is stopped at its boundary and its sound goes on
           (port_RunStoppedSound); given up after a while, and the message
           read. Held: the pages and the menu were open beside the game
           for the blanks their presses took; every press played the
           game's own sound -- the cursor's, the confirm's, the cancel's,
           the same voices the game's menus asked for with the same
           programs and tones -- and only those; the music never stopped
           (no silence of 0.1 s from the main menu's music on to the
           meeting's end) and was as loud under the pages as before them;
           the meeting's sound was made while the game stood still.
  pause    a versus fight paused, and the settings menu opened over the
           pause (beside the game, as at the main menu): down, down, up, a
           group, back, close; the fight resumed and fought to a kill.
           Held: its presses sounded, played by the game as it took its
           input (port_TakeInput); the fight was kept as a replay with the
           sounds in it (SOND), and `--replay-check` plays it back with
           every hash the same.
  rule     ReBushido's main menu, Versus: the battle type's page sat on and
           its rows and values turned. Held: the page's pixels were given
           to the card (here SDL's texture) at its changes and not at every
           picture (the log's `pages:` line), and the music never stopped.
  settings every row of every group of the settings menu stepped once
           and back in a fight (the updater's two left alone), F11 pressed
           in the menu first and Fullscreen stepped after it. Held: the
           program went on; each row stepped has its line in the file,
           which the program reads again with no line left unused; and
           Fullscreen wrote off, from the window F11 made full.
  folder   the program copied into a folder whose name has an accent,
           with a cue sheet naming the disc by its whole path and a
           settings file. Held: both are found and read.
  file     a settings file of more than 64 KB, a setting changed in the
           menu at the main menu and the menu closed. Held: the file was
           written again whole, its tail kept, and nothing of the write
           left beside it (it is written beside the file and put in its
           place).

The disc image: --image, REBUSHIDO_RETAIL, or the .cue at the repository's
root. Exits 1 if a case fails. The emulator is not used.
"""
import argparse
import glob
import os
import re
import shutil
import struct
import subprocess
import sys
import wave

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import playtest  # noqa: E402

WORK = os.path.join(ROOT, 'build', 'tests', 'port_menus')
RATE = 44100
PER_BLANK = 737 + 341 / 2500.0
RUN_SECONDS = 600
# a sample this small either side is silence; this long of it is a gap
QUIET = 8
GAP_SECONDS = 0.1
NO_CONTROLLERS = {'SDL_JOYSTICK_HIDAPI': '0', 'SDL_JOYSTICK_RAWINPUT': '0', 'SDL_XINPUT_ENABLED': '0',
                  'SDL_JOYSTICK_WGI': '0', 'SDL_DIRECTINPUT_ENABLED': '0', 'SDL_JOYSTICK_LINUX_CLASSIC': '0',
                  'SDL_JOYSTICK_DEVICE': ''}
CASES = ['menu', 'pause', 'rule', 'settings', 'folder', 'file']
# the settings menu's groups, in the menu's order (window.h, PORT_MENU_...)
SETTINGS_GROUPS = ['GAME', 'WINDOW', 'REMASTER', 'CONTROLS', 'MODS', 'TRAINING', 'TOURNAMENT']
SETTINGS_LEFT_ALONE = ('updates', 'update_channel')

TOP = '''
[[checkpoint]]
name = "movie"
when = "screen == SCREEN_MOVIE"
within = 3000
shot = false

[[checkpoint]]
name = "menu"
when = "screen == SCREEN_MENU_UPDATE && menu_page == MENU_PAGE_TOP && screen_frames >= 60"
within = 4000
shot = false
'''
FIGHT = '''
[[checkpoint]]
name = "rule"
when = "port_match_rule_page == 1"
within = 3000
shot = false

[[checkpoint]]
name = "grid"
when = "port_match_rule_page == 0"
within = 1000
shot = false

[[checkpoint]]
name = "fight"
when = "screen == SCREEN_FIGHT_UPDATE"
at_frame = true
within = 6000
shot = false

[[checkpoint]]
name = "kill"
when = "winner != FIGHT_NOBODY"
at_frame = true
within = 20000
shot = false
'''
BOOT = ["movie+300 START", "movie+600 CROSS", "movie+900 START"]
# the game's own sounds first: Singleplayer and back (confirm, cancel),
# the cursor down to Multiplayer, down to Options and up to Multiplayer
# again (the cursor), Multiplayer (confirm), down to Online Play and
# Online Play; after the pages, back to the top page, down to Options and
# Options; after the menu, up to Multiplayer, whose page has its cursor on
# Online Play still, and Online Play again
MENU_PRESSES = ["menu+20 CROSS", "menu+50 TRIANGLE", "menu+80 DOWN", "menu+100 DOWN", "menu+120 UP",
                "menu+160 CROSS", "menu+190 DOWN", "menu+220 CROSS", "menu+360 TRIANGLE", "menu+380 DOWN",
                "menu+400 CROSS", "menu+540 UP", "menu+560 CROSS", "menu+580 CROSS"]
# the game's own presses' sounds: (press's offset, sound)
GAME_SOUNDS = [(20, 'confirm'), (50, 'cancel'), (80, 'cursor'), (100, 'cursor'), (120, 'cursor'), (160, 'confirm'),
               (190, 'cursor'), (220, 'confirm')]
# on the pages: down, down, up (the cursor), Host a room (confirm), back,
# back (cancel); then, opened again, down to Join by address and Host:
# the meeting, given up after 300 of its turns, and the message read
ONLINE_KEYS = ('wait:30 down down up accept wait:10 back wait:10 back '
               'down down down accept wait:5 down down accept wait:300 back wait:20 back')
PAGES_SOUNDS = {'cursor': 3, 'confirm': 1, 'cancel': 2}
MENU_KEYS = 'wait:30 down down up accept wait:10 back wait:10 close'
MENU_SOUNDS = {'cursor': 3, 'confirm': 1, 'cancel': 2}
# the pause: versus, both take what is under the cursor; the fight of
# port_game (tests/play/port_game.toml); Start at its 120th frame, the menu
# over the pause (--menu-at), and Escape (the pause's Triangle) to go on,
# counted in blanks: the pause's frames are none of the plan's
# (ReBushido's main menu: the battle type's page first, Cross takes Single
# fight; docs/PORT.md, "Match rules")
VERSUS = ["menu+60 DOWN", "menu+100 CROSS", "menu+140 CROSS", "rule+30 CROSS", "grid+60 CROSS", "grid+70 P2 CROSS",
          "grid+260 CROSS", "grid+300 P2 CROSS", "grid+860 CROSS"]
# the battle type's page (ReBushido's main menu, Versus): sat on, and its
# rows and values turned, the page's pixels drawn again at each press and
# given to the card then, not at every picture (the owner, 2026-11-30:
# the music cut in and out on it)
RULE_PRESSES = VERSUS[:3] + \
    ["rule+%d %s" % (300 + 20 * i, word)
     for i, word in enumerate(['RIGHT', 'RIGHT', 'LEFT', 'DOWN', 'RIGHT', 'LEFT', 'UP', 'LEFT'])]
RULE_STAY = 900
STRIKES = ["fight+50f RIGHT hold 20f", "fight+50f P2 LEFT hold 10f"] + \
    ["fight+%df %s" % (72 + 30 * i, 'CIRCLE' if i % 2 == 0 else 'CROSS') for i in range(28)] + \
    ["fight+%df P2 CIRCLE" % (65 + 35 * i) for i in range(24)]
PAUSE_AT_FRAME = 120
MENU_AFTER_PAUSE = 120   # blanks after the pause began
RESUME_AFTER_PAUSE = 300
# the settings file: lines enough for more than 64 KB, the menu opened
# at the main menu, a group's first setting changed, closed
FILE_LINES = 2400
FILE_MENU_AT = 700
FILE_KEYS = 'wait:30 accept wait:10 right wait:10 close'
FILE_STAY = 900


def program_path():
    if os.name == 'nt':
        return os.path.join(ROOT, 'build', 'port-sdl', 'windows', 'rebushido.exe')
    return os.path.join(ROOT, 'build', 'port-sdl', 'linux', 'rebushido')


def write_plan(program, folder, presses, checks, stay):
    toml = os.path.join(folder, 'plan.toml')
    with open(toml, 'w', encoding='utf-8', newline='\n') as f:
        f.write('about = "port_menus"\ndiscs = ["port"]\nlimit = 40000\nseconds = %d\n' % RUN_SECONDS)
        f.write('input = [\n%s\n]\n' % ',\n'.join('    "%s"' % p for p in presses))
        f.write(checks)
        f.write('\n[[checkpoint]]\nname = "stay"\nafter = %d\nshot = false\n' % stay)
    playtest.PORT_PROGRAM = program
    playtest.PORT_SYMBOLS = program + '.sym'
    test = playtest.Test(toml)
    disc = playtest.Disc('port')
    test.set_discs([disc])
    _, lines = test.plan(disc, playtest.header_names(), 1)
    plan = os.path.join(folder, 'plan.txt')
    with open(plan, 'w', encoding='utf-8', newline='\n') as f:
        f.write('\n'.join(lines) + '\n')
    return plan


def run_window(program, image, folder, plan, more, settings=''):
    """The window's program on the plan: (exit code, its log, its output)."""
    cfg = os.path.join(folder, 'rebushido.cfg')
    with open(cfg, 'w', encoding='utf-8', newline='\n') as f:
        # no lobby server: nothing of a case's is asked of the project's own
        f.write('fullscreen = off\nupdates = off\nfps = off\nnet_listen = local\nnet_portmap = off\n'
                'net_lobby = 127.0.0.1:9\n' + settings)
    log = os.path.join(folder, 'run.log')
    cmd = [program, '--hidden', '--image', image, '--config', cfg, '--windowed', '--plan', plan,
           '--menu', 'rebushido', '--fast', '--log', log, '--wav', os.path.join(folder, 'sound.wav'),
           '--card1', os.path.join(folder, 'card1.mcd'), '--card2', os.path.join(folder, 'card2.mcd'),
           '--quick-loading', 'on'] + more
    env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy', **NO_CONTROLLERS)
    with open(os.path.join(folder, 'out.txt'), 'wb') as out, open(os.path.join(folder, 'err.txt'), 'wb') as err:
        try:
            code = subprocess.call(cmd, stdout=out, stderr=err, stdin=subprocess.DEVNULL, env=env,
                                   timeout=RUN_SECONDS)
        except subprocess.TimeoutExpired:
            code = None
    text = open(log, encoding='utf-8', errors='replace').read() if os.path.exists(log) else ''
    output = open(os.path.join(folder, 'out.txt'), encoding='utf-8', errors='replace').read()
    return code, text, output


def checkpoints(output):
    found = {}
    for line in output.splitlines():
        m = re.match(r'cp (\S+) (\d+) ', line)
        if m:
            found.setdefault(m.group(1), int(m.group(2)))
    return found


def asks(output):
    """{blank: set of (vab, program, tone, note)} of the voices the game's
    sound library was asked for (the run's `sound ask` lines)."""
    found = {}
    for line in output.splitlines():
        m = re.match(r'sound ask (\d+) voice \d+ vab (-?\d+) program (-?\d+) tone (-?\d+) note (-?\d+)', line)
        if m:
            found.setdefault(int(m.group(1)), set()).add(tuple(int(m.group(i)) for i in range(2, 6)))
    return found


def sound_near(found, blank, reach=8):
    """The voices asked for at the first blank from `blank` on that has
    any, within `reach`."""
    for b in range(blank, blank + reach):
        if b in found:
            return frozenset(found[b])
    return None


def count_sounds(found, first, last, signatures):
    """How many times each sound was asked for in blanks first..last, and
    the blanks of any other."""
    counts = {name: 0 for name in signatures}
    others = []
    for blank in sorted(found):
        if first <= blank <= last:
            names = [n for n, s in signatures.items() if frozenset(found[blank]) == s]
            if names:
                counts[names[0]] += 1
            else:
                others.append(blank)
    return counts, others


def read_wav(path):
    w = wave.open(path, 'rb')
    frames = w.getnframes()
    data = struct.unpack('<%dh' % (frames * 2), w.readframes(frames))
    return data[0::2], data[1::2]


def longest_quiet(left, right, first, last):
    """The longest run of silence, in samples, in first..last."""
    longest = run = 0
    for i in range(max(0, first), min(len(left), last)):
        if abs(left[i]) < QUIET and abs(right[i]) < QUIET:
            run += 1
            longest = max(longest, run)
        else:
            run = 0
    return longest


def rms(left, right, first, last):
    first = max(0, first)
    last = min(len(left), last)
    if last <= first:
        return 0.0
    total = sum(left[i] * left[i] + right[i] * right[i] for i in range(first, last))
    return (total / (2.0 * (last - first))) ** 0.5


def case_menu(program, image, folder):
    problems = []
    said = []
    plan = write_plan(program, folder, BOOT + MENU_PRESSES, TOP, 2460)
    code, log, output = run_window(program, image, folder, plan,
                                   ['--online-keys', ONLINE_KEYS, '--menu-keys', MENU_KEYS],
                                   # (above the ports of port-net and its
                                   # Windows cases, which run beside it)
                                   'net_port = %d\n' % (58000 + os.getpid() % 1000))
    if code != 0:
        problems.append('the program ended %s' % code)
    cps = checkpoints(output)
    if 'menu' not in cps:
        return problems + ['the main menu was not reached'], said
    menu = cps['menu']
    found = asks(output)
    signatures = {}
    for offset, name in GAME_SOUNDS:
        heard = sound_near(found, menu + offset)
        if heard is None:
            problems.append('the game played no sound for its own %s at the main menu (blank %d)'
                            % (name, menu + offset))
        elif name in signatures and signatures[name] != heard:
            problems.append('the game\'s own %s sounded two ways' % name)
        else:
            signatures[name] = heard
    if len(signatures) != 3:
        return problems, said
    said.append('the game\'s own sounds: %s' % ', '.join('%s %s' % (n, sorted(s)) for n, s in signatures.items()))
    opened = [int(b) for b in re.findall(r'online pages: open beside the game, which runs on under them; blank (\d+)',
                                         log)]
    closed = [int(b) for b in re.findall(r'online pages: closed after \d+ ms at blank (\d+)', log)]
    m_open = re.search(r'settings menu: open \(\d+ times now\) beside the game, which runs on under it; blank (\d+)',
                       log)
    m_close = re.search(r'settings menu: closed after \d+ ms; the game goes on from blank (\d+)', log)
    if not opened or not closed or not m_open or not m_close:
        return problems + ['the pages or the menu were not open beside the game (the log: %d opened, %d closed, '
                           'menu %s)' % (len(opened), len(closed), bool(m_open))], said
    spans = [('the online pages', opened[0], closed[0], PAGES_SOUNDS),
             ('the settings menu', int(m_open.group(1)), int(m_close.group(1)), MENU_SOUNDS)]
    for what, first, last, wanted in spans:
        if last - first < 40:
            problems.append('%s were open for %d blanks only: the game did not run beside them' % (what, last - first))
        # (the game's own confirm of the row that opened them sounds as they
        # open: their own presses begin after a wait)
        counts, others = count_sounds(found, first + 8, last + 6, signatures)
        if counts != wanted or others:
            problems.append('%s played %s and %d other sounds (blanks %s); wanted %s'
                            % (what, counts, len(others), others[:5], wanted))
        else:
            said.append('%s, beside the game for blanks %d to %d: %s, the game\'s own' % (what, first, last, counts))
    # the music: from the main menu's on to the end, never a gap, and under
    # the pages as loud as before them
    left, right = read_wav(os.path.join(folder, 'sound.wav'))
    start = int((menu + 30) * PER_BLANK)
    end = len(left)
    gap = longest_quiet(left, right, start, end)
    if gap >= GAP_SECONDS * RATE:
        problems.append('the music stopped: %.2f s of silence after the main menu came up' % (gap / RATE))
    before = rms(left, right, start, int((menu + 150) * PER_BLANK))
    for what, first, last, _ in spans:
        under = rms(left, right, int(first * PER_BLANK), int(last * PER_BLANK))
        if before <= 0 or under < 0.3 * before:
            problems.append('the music under %s was %.0f RMS, before them %.0f' % (what, under, before))
        else:
            said.append('the music under %s: %.0f RMS, before them %.0f' % (what, under, before))
    said.append('the longest silence from the main menu\'s music on: %.3f s' % (gap / RATE))
    # the meeting: sound made with the game stopped
    if 'online pages: open beside the game' not in log.split('netplay:')[-1] and len(opened) < 2:
        problems.append('the online pages did not open beside the game again after the meeting')
    last_blank = max(closed + [int(m_close.group(1))])
    extra = len(left) - int(last_blank * PER_BLANK)
    m_end = re.search(r'done (\d+)', output)
    if m_end:
        extra = len(left) - int(int(m_end.group(1)) * PER_BLANK)
    if 'could not play online' not in log and 'netplay:' not in log:
        problems.append('the meeting never began')
    elif extra < 200 * PER_BLANK:
        problems.append('the meeting made %.0f blanks of sound beyond the game\'s blanks: wanted 200 and more'
                        % (extra / PER_BLANK))
    else:
        said.append('the meeting: %.0f blanks of sound made with the game stopped at its boundary'
                    % (extra / PER_BLANK))
    return problems, said


def case_rule(program, image, folder):
    problems = []
    said = []
    plan = write_plan(program, folder, BOOT + RULE_PRESSES, TOP + FIGHT.split('[[checkpoint]]\nname = "grid"')[0],
                      RULE_STAY)
    code, log, output = run_window(program, image, folder, plan, [])
    if code != 0:
        problems.append('the program ended %s' % code)
    cps = checkpoints(output)
    if 'rule' not in cps:
        return problems + ['the battle type\'s page was not reached'], said
    m = re.search(r'pages: (\d+) pictures showed a page kept between pictures; its pixels given to the card (\d+) '
                  r'times', log)
    if m is None:
        return problems + ['the log does not say how often the pages\' pixels were given'], said
    shown, given = int(m.group(1)), int(m.group(2))
    if shown < RULE_STAY:
        problems.append('a kept page was shown in %d pictures only: wanted the page\'s %d blanks' % (shown, RULE_STAY))
    elif given > shown // 4:
        problems.append('the pages\' pixels were given to the card %d times in %d pictures: at a change, wanted, '
                        'not at every picture' % (given, shown))
    else:
        said.append('the pages\' pixels given %d times in %d pictures (the main menu\'s changes and the battle '
                    'type\'s %d presses)' % (given, shown, len(RULE_PRESSES) - 3))
    left, right = read_wav(os.path.join(folder, 'sound.wav'))
    # (the select screen's own music begins after its load, as the page
    # comes up)
    start = int((cps['rule'] + 60) * PER_BLANK)
    gap = longest_quiet(left, right, start, len(left))
    if gap >= GAP_SECONDS * RATE:
        problems.append('the music stopped: %.2f s of silence on the battle type\'s page' % (gap / RATE))
    else:
        said.append('the longest silence on the battle type\'s page, sat on and turned: %.3f s' % (gap / RATE))
    return problems, said


def case_pause(program, image, folder):
    problems = []
    said = []
    presses = BOOT + VERSUS + STRIKES + ["fight+%df START" % PAUSE_AT_FRAME]
    # a first run for the blank the pause begins at: to the fight, and on
    # into the pause
    plan = write_plan(program, folder, presses, TOP + FIGHT.split('[[checkpoint]]\nname = "kill"')[0], 600)
    code, log, output = run_window(program, image, folder, plan, [])
    m = re.search(r'game: the pause menu is up; blank (\d+)', log)
    if code != 0 or m is None:
        return ['the first run ended %s, the pause %s' % (code, 'up' if m else 'never up')], said
    paused = int(m.group(1))
    plan = write_plan(program, folder, presses, TOP + FIGHT, 900)
    replays = os.path.join(folder, 'replays')
    os.makedirs(replays, exist_ok=True)
    for old in glob.glob(os.path.join(replays, '*')):
        os.remove(old)
    code, log, output = run_window(program, image, folder, plan,
                                   ['--menu-at', str(paused + MENU_AFTER_PAUSE), '--menu-keys', MENU_KEYS,
                                    '--escape-at', str(paused + RESUME_AFTER_PAUSE), '--replays', replays])
    if code != 0:
        problems.append('the program ended %s' % code)
    m_open = re.search(r'settings menu: open \(\d+ times now\) beside the game, which runs on under it; blank (\d+)',
                       log)
    m_close = re.search(r'settings menu: closed after \d+ ms; the game goes on from blank (\d+)', log)
    if not m_open or not m_close:
        return problems + ['the settings menu did not open beside the paused game'], said
    found = asks(output)
    first, last = int(m_open.group(1)), int(m_close.group(1))
    heard = [b for b in found if first + 8 <= b <= last + 6]
    if len(heard) != sum(MENU_SOUNDS.values()):
        problems.append('the menu over the pause played %d sounds (blanks %s); wanted %d'
                        % (len(heard), heard, sum(MENU_SOUNDS.values())))
    else:
        said.append('the menu over the pause, blanks %d to %d: %d sounds' % (first, last, len(heard)))
    if 'kill' not in checkpoints(output):
        problems.append('the fight did not go on to its kill after the pause')
    # the fight with the pause in it, which keeps the menu's sounds (the
    # next is the second round's, as far as the run went)
    kept = [path for path in sorted(glob.glob(os.path.join(replays, '*.rbr')))
            if chunk_of(open(path, 'rb').read(), b'SOND') is not None]
    if not kept:
        return problems + ['no replay of the fight keeps the menu\'s sounds (SOND)'], said
    data = open(kept[0], 'rb').read()
    said.append('the replay %s keeps %d menu sounds (SOND)'
                % (os.path.basename(kept[0]), struct.unpack('<I', chunk_of(data, b'SOND')[:4])[0]))
    code = replay_check(program, image, os.path.join(folder, 'check'), kept[0])
    if code != 0:
        problems.append('--replay-check of %s ended %s' % (os.path.basename(kept[0]), code))
    else:
        said.append('it plays back with every hash the same')
    # and without them it would not: the same file with SOND taken out
    # differs from its recorded hashes, which hold the sound chip's state
    bare = os.path.join(folder, 'without-sond.rbr')
    with open(bare, 'wb') as f:
        f.write(without_chunk(data, b'SOND'))
    code = replay_check(program, image, os.path.join(folder, 'check-bare'), bare)
    if code == 0:
        problems.append('the replay without its SOND plays back the same: the menu\'s sounds were not held')
    else:
        said.append('without SOND the playback differs (ended %s): the sounds are what keeps it the same' % code)
    return problems, said


def menu_rows():
    """The settings menu's groups, each the names of its rows in order,
    from the one list of the settings (src/port/window/settings_list.h)
    as the menu orders them: by rank, then by the list's order."""
    text = open(os.path.join(ROOT, 'src', 'port', 'window', 'settings_list.h'), encoding='utf-8').read()
    found = []
    for m in re.finditer(r'PORT_SETTING(?:_CUSTOM)?\((.*?)\)\n\n', text, re.S):
        menu = re.search(r'\.menu = PORT_MENU_(\w+)', m.group(1))
        if menu and menu.group(1) != 'NONE':
            rank = re.search(r'\.rank = (\d+)', m.group(1))
            found.append((SETTINGS_GROUPS.index(menu.group(1)), int(rank.group(1)) if rank else 0, len(found),
                          re.search(r'\.name = "([^"]+)"', m.group(1)).group(1)))
    return [[name for g, _, _, name in sorted(found) if g == group] for group in range(len(SETTINGS_GROUPS))]


def case_settings(program, image, folder):
    """Every row of the settings menu stepped once each way in a fight
    (what each does as it changes, port_WindowApplyChoice), and F11 in
    the menu: the Fullscreen row then shows the window as it is and steps
    from it."""
    problems = []
    said = []
    groups = menu_rows()
    window = SETTINGS_GROUPS.index('WINDOW')
    # F11 (the window fills the screen), then Fullscreen stepped: from on
    # to off, which is what the file is to say
    keys = ['down'] * window + ['accept', 'f11', 'wait:5', 'right', 'back'] + ['up'] * window
    for group, names in enumerate(groups):
        keys += ['accept']
        for name in names:
            # (the updater's two would ask the network)
            keys += ['down'] if name in SETTINGS_LEFT_ALONE else ['right', 'wait:2', 'left', 'down']
        if SETTINGS_GROUPS[group] == 'CONTROLS':
            # the rows of the choices done, Player 1's buttons: its first
            # button bound to F2, which is the window's own and refused,
            # then to Space; its second to the key SDL calls `#`, which
            # the file keeps as Hash (a # would begin a comment)
            keys += ['accept', 'accept', 'key:F2', 'accept', 'key:Space', 'down', 'accept', 'key:#', 'back']
        keys += ['back', 'down']
    cfg = os.path.join(folder, 'rebushido.cfg')
    with open(cfg, 'w', encoding='utf-8', newline='\n') as f:
        f.write('fullscreen = off\nupdates = off\nfps = off\nnet_listen = local\nnet_portmap = off\n'
                'net_lobby = 127.0.0.1:9\n')
    log = os.path.join(folder, 'run.log')
    env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy', **NO_CONTROLLERS)
    cmd = [program, '--hidden', '--image', image, '--config', cfg, '--windowed', '--fast', '--no-cards',
           '--log', log, '--fight', '0', 'kannuki', 'mikado', '--fight-cpu', '--frames', '1200',
           '--menu-at', '700', '--menu-keys', ' '.join(keys)]
    with open(os.path.join(folder, 'out.txt'), 'wb') as out, open(os.path.join(folder, 'err.txt'), 'wb') as err:
        try:
            code = subprocess.call(cmd, stdout=out, stderr=err, stdin=subprocess.DEVNULL, env=env,
                                   timeout=RUN_SECONDS)
        except subprocess.TimeoutExpired:
            code = None
    text = open(log, encoding='utf-8', errors='replace').read() if os.path.exists(log) else ''
    errors = open(os.path.join(folder, 'err.txt'), encoding='utf-8', errors='replace').read()
    if code != 0:
        problems.append('the program ended %s' % code)
    if 'settings menu: closed' not in text:
        problems.append('the settings menu did not open and close')
    if 'no such press' in errors:
        problems.append('a press the menu does not know: %s' % re.findall(r'no such press: \S+', errors))
    written = {}
    for line in open(cfg, encoding='utf-8').read().splitlines():
        if '=' in line and not line.lstrip().startswith('#'):
            written[line.split('=')[0].strip()] = line.split('=', 1)[1].split('#')[0].strip()
    if written.get('fullscreen') != 'off':
        problems.append('after F11 in the menu, Fullscreen stepped to "%s", not off: the row did not show the '
                        'window as it was' % written.get('fullscreen'))
    bound = [key for key, value in written.items() if key.startswith('p1.')]
    if [written[key] for key in bound] != ['key Space', 'key Hash']:
        problems.append('player 1\'s first two buttons: the file says %s; wanted key Space (F2 refused) and '
                        'key Hash' % ['%s = %s' % (key, written[key]) for key in bound])
    if 'F2 is the window\'s own key' not in errors:
        problems.append('F2 was not refused as a button\'s key')
    stepped = [name for names in groups for name in names if name not in SETTINGS_LEFT_ALONE]
    missing = [name for name in stepped if name not in written]
    if missing:
        problems.append('rows stepped but not written to the file: %s' % ', '.join(missing))
    # the file read back by the program: every line of it taken
    proc = subprocess.run([program, '--hidden', '--image', image, '--config', cfg, '--fast', '--no-cards',
                           '--no-log', '--frames', '1'], capture_output=True, text=True, errors='replace',
                          stdin=subprocess.DEVNULL, env=env, timeout=RUN_SECONDS)
    unused = [line for line in proc.stderr.splitlines() if 'is not used' in line]
    if proc.returncode != 0 or unused:
        problems.append('the file the menu wrote, read again: ended %s; %s' % (proc.returncode, unused[:3]))
    if not problems:
        said.append('%d rows of %d groups stepped and put back in a fight; the file read back whole; F11 then '
                    'Fullscreen wrote off' % (len(stepped), len(groups)))
    return problems, said


def case_folder(program, image, folder):
    """The program as a player unpacks it: in a folder whose name has an
    accent, with a cue sheet beside it naming the disc's sectors by their
    whole path, unquoted where it can be, and a settings file. Held: the
    image beside it and the settings file are found and read (on Windows
    the program's folder was UTF-8 where the system's calls take the
    code page, and neither was)."""
    problems = []
    said = []
    if os.path.isdir(folder):
        shutil.rmtree(folder)  # (this case's own, under build/tests/port_menus/)
    place = os.path.join(folder, 'José ReBushido')
    os.makedirs(place)
    beside = os.path.dirname(program)
    names = [os.path.basename(program)] + [n for n in os.listdir(beside) if n.lower().endswith('.dll')]
    for name in names:
        shutil.copy(os.path.join(beside, name), place)
    sectors = os.path.join(os.path.dirname(os.path.abspath(image)), playtest_bin_of(image))
    with open(os.path.join(place, 'game.cue'), 'w', encoding='utf-8', newline='\n') as f:
        f.write('FILE "%s" BINARY\n  TRACK 01 MODE2/2352\n    INDEX 01 00:00:00\n' % sectors)
    # and a cue sheet left from another image, first by name, whose .bin
    # is gone: passed over
    with open(os.path.join(place, 'a-old.cue'), 'w', encoding='utf-8', newline='\n') as f:
        f.write('FILE gone.bin BINARY\n  TRACK 01 MODE2/2352\n    INDEX 01 00:00:00\n')
    with open(os.path.join(place, 'rebushido.cfg'), 'w', encoding='utf-8', newline='\n') as f:
        f.write('fullscreen = off\nupdates = off\nfps = off\n')
    env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy', **NO_CONTROLLERS)
    proc = subprocess.run([os.path.join(place, os.path.basename(program)), '--hidden', '--fast', '--no-cards',
                           '--graphics', 'original', '--frames', '300'], cwd=folder, capture_output=True,
                          stdin=subprocess.DEVNULL, env=env, timeout=RUN_SECONDS)
    errors = proc.stderr.decode('utf-8', 'replace')
    if proc.returncode != 0:
        problems.append('the program ended %s: %s' % (proc.returncode, errors.strip().splitlines()[-3:]))
    if not re.search(r'the disc image beside the program: .*game\.cue', errors):
        problems.append('the image beside the program was not found (or the stale a-old.cue was taken)')
    if not re.search(r'settings: .*rebushido\.cfg', errors):
        problems.append('the settings file beside the program was not read')
    if not problems:
        said.append('in "%s": the image (its cue naming the sectors by their whole path) and the settings read'
                    % os.path.basename(place))
    # no image beside it now, and the settings keeping the one chosen
    # before (`image`, as the window that asks for one writes it)
    kept = os.path.join(folder, 'kept.cue')
    os.replace(os.path.join(place, 'game.cue'), kept)
    # (the path in the code page the program's own calls take, as the
    # window that asks writes it)
    with open(os.path.join(place, 'rebushido.cfg'), 'ab') as f:
        f.write(b'image = %s\n' % kept.encode('mbcs' if os.name == 'nt' else 'utf-8'))
    proc = subprocess.run([os.path.join(place, os.path.basename(program)), '--hidden', '--fast', '--no-cards',
                           '--graphics', 'original', '--frames', '60'], cwd=folder, capture_output=True,
                          stdin=subprocess.DEVNULL, env=env, timeout=RUN_SECONDS)
    errors = proc.stderr.decode('utf-8', 'replace')
    if proc.returncode != 0 or 'the disc image the settings keep:' not in errors:
        problems.append('the image the settings keep (image = ...) was not played: ended %s; %s'
                        % (proc.returncode, errors.strip().splitlines()[-2:]))
    else:
        said.append('with none beside it, the image the settings keep played')
    shutil.rmtree(folder)
    return problems, said


def playtest_bin_of(cue):
    """The name the cue sheet gives its sectors."""
    with open(cue, encoding='utf-8', errors='replace') as f:
        m = re.search(r'FILE\s+"([^"]+)"', f.read())
    return m.group(1) if m else os.path.splitext(os.path.basename(cue))[0] + '.bin'


def chunk_of(data, tag):
    """The bytes of a replay's chunk `tag`, or None (docs/PORT.md,
    "Replays": a tag, a size and the bytes, after the 12 of the head)."""
    at = 12
    while at + 8 <= len(data):
        size = struct.unpack('<I', data[at + 4:at + 8])[0]
        if data[at:at + 4] == tag:
            return data[at + 8:at + 8 + size]
        at += 8 + size
    return None


def without_chunk(data, tag):
    out = [data[:12]]
    at = 12
    while at + 8 <= len(data):
        size = struct.unpack('<I', data[at + 4:at + 8])[0]
        if data[at:at + 4] != tag:
            out.append(data[at:at + 8 + size])
        at += 8 + size
    return b''.join(out)


def replay_check(program, image, folder, path):
    os.makedirs(folder, exist_ok=True)
    env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy', **NO_CONTROLLERS)
    with open(os.path.join(folder, 'out.txt'), 'wb') as out, open(os.path.join(folder, 'err.txt'), 'wb') as err:
        return subprocess.call([program, '--hidden', '--image', image, '--no-cards', '--fast', '--log',
                                os.path.join(folder, 'run.log'), '--replay-check', path],
                               stdout=out, stderr=err, stdin=subprocess.DEVNULL, env=env, timeout=RUN_SECONDS)


def case_file(program, image, folder):
    """The settings file the menu writes: one of more than 64 KB (a long
    tail of comments) has a setting changed in the menu and is closed.
    Held: the file has the change and the whole of its tail, it was put in
    place whole (no part of it left beside it), and the log says so."""
    problems = []
    said = []
    tail = ''.join('# a line of the file kept, %05d of %05d\n' % (i, FILE_LINES) for i in range(FILE_LINES))
    plan = write_plan(program, folder, BOOT, TOP, FILE_STAY)
    cfg = os.path.join(folder, 'rebushido.cfg')
    if os.path.exists(cfg + '.new'):
        os.remove(cfg + '.new')
    code, log, output = run_window(program, image, folder, plan,
                                   ['--menu-at', str(FILE_MENU_AT), '--menu-keys', FILE_KEYS], tail)
    if code != 0:
        problems.append('the program ended %s' % code)
    text = open(cfg, encoding='utf-8', errors='replace').read() if os.path.exists(cfg) else ''
    if 'settings menu: the settings are kept in' not in log:
        problems.append('the menu did not write the settings file')
    # (the setting changed, bugfixes, is a line added after them)
    if tail not in text or text.count('# a line of the file kept') != FILE_LINES:
        problems.append('the settings file lost its tail: %d of its %d lines kept'
                        % (text.count('# a line of the file kept'), FILE_LINES))
    else:
        said.append('a file of %d bytes written again whole, its %d lines of tail kept' % (len(text), FILE_LINES))
    if os.path.exists(cfg + '.new'):
        problems.append('the part written beside the file was left there')
    return problems, said


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('--image', default=playtest.RETAIL_CUE)
    parser.add_argument('--only', default=None)
    parser.add_argument('--program', default=program_path())
    args = parser.parse_args()
    if not os.path.exists(args.program):
        print('port_menus: %s is not built' % args.program)
        return 1
    if not os.path.exists(args.image):
        print('port_menus: no disc image (%s)' % args.image)
        return 1
    names = args.only.split(',') if args.only else CASES
    failed = 0
    for name in names:
        folder = os.path.join(WORK, name)
        os.makedirs(folder, exist_ok=True)
        problems, said = {'menu': case_menu, 'pause': case_pause, 'rule': case_rule, 'settings': case_settings, 'folder': case_folder, 'file': case_file}[name](args.program, args.image, folder)
        for line in said:
            print('port_menus: %s: %s' % (name, line), flush=True)
        if problems:
            failed += 1
            for line in problems:
                print('port_menus: %s: FAIL: %s' % (name, line), flush=True)
        else:
            print('port_menus: %s: ok' % name, flush=True)
    print('port_menus: %d of %d cases passed' % (len(names) - failed, len(names)))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
