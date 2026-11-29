#!/usr/bin/env python3
"""The native port's replays held to the fights they were recorded from
(docs/PORT.md, "Replays"; include/port_replay.h), in both sizes of the
program:

    python3 tools/port_replay.py [--out FOLDER] [--only PLAN...]
    python3 tools/port_replay.py --show FILE...     what replays say
    python3 tools/port_replay.py --window           a window's replay on builds whose window differs

Each plan is run on both programs `make port` builds with `--replays`
into a folder of the plan's own: port_game's (power on, versus, a fight to
the kill, the game's own replay, the menu) and the plans of
tools/port_stage_select.py, whose fights are won on the stage select's
kinds of stage, an arena, versus the CPU through two fights, and training;
and fight_chosen's, a run begun with a fight chosen (`--fight ...
--fight-cpu`), whose lead-in keeps the fight; and weapon_chosen's, runs
begun with a mod's weapon or arena chosen (`--weapon 1=kanabo`,
`--arena`, `--fight` on an arena), whose files name the choice and are
played by programs begun without it; and bugfixes', port_game's plan with
the settings menu's Bug fixes turned on at the select screen (a plan's
`bugfixes` line, as the window's menu asks it), which the game takes with
an input and the lead-in keeps (TAKE). Every fight is a file. Then every file is played back headlessly by both
programs with `--replay-check`: the program that recorded it must play it
from its start to its end with every state hash the one recorded, and
again from power on (`--replay-from-boot`, its lead-in) with every hash;
the other, a build of another size of pointer and so of another core,
must play it from power on to its end with every console hash the one
recorded where the file has its lead-in, and refuse it as another
build's where it has none (a plan that pokes the game's memory). The two
sizes must have recorded as many fights, each as long and with the same
inputs. What each file holds is printed: its frames, its size and its
start's.

And for port_game's first fight: played from power on with one input
changed (`--replay-differ`, as a game that went otherwise would), it must
stop at the first hash that differs and say that the game went otherwise
there, with exit 1 and no crash; the file with its lead-in taken out (as
a replay of before 2026-11-26 is) must still play on its own build and be
refused by the other.

`--window` records port_game's fight with the window's program (the
Linux one, or from Windows' Python the Windows one) and plays it with two
programs that differ from it in the window alone (`make port-sdl
PADDED=1`: room linked between the game's object and the window's
files): a little room moves the window's code and none of the game's,
and the replay plays with every hash the one recorded; much moves the
game's variables too, and the replay is refused as another build's. A
start holds the game's stack, whose frames return into the game's code:
a build that moved that code took the start and crashed (2026-11-25).

An online session's replays, from both machines, are tools/port_net.py's
(`session`): the two files of each fight must have the same inputs and
hashes, and each must play back.

It needs the retail disc's image (REBUSHIDO_RETAIL, or the .cue at the
checkout's root), in WSL; no emulator. Without the image it says so and
passes. Exit 0 if every check passes, 1 if one fails."""
import argparse
import os
import shutil
import struct
import subprocess
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(REPO, 'tools'))

import playtest  # noqa: E402
import port_rollback  # noqa: E402
import port_stage_select  # noqa: E402

PROGRAMS = {64: 'build/port/rebushido', 32: 'build/port32/rebushido'}
SECONDS = 1800
MAGIC = b'RBREPLAY'


def read_replay(path):
    """A replay's chunks ({tag: bytes}) and its META ({key: value})."""
    with open(path, 'rb') as f:
        data = f.read()
    if data[:8] != MAGIC:
        raise ValueError('%s is not a replay' % path)
    chunks = {}
    at = 12
    while at + 8 <= len(data):
        tag, size = data[at:at + 4].decode('ascii'), struct.unpack('<I', data[at + 4:at + 8])[0]
        chunks[tag] = data[at + 8:at + 8 + size]
        at += 8 + size
    meta = {}
    for line in chunks.get('META', b'').decode('utf-8', 'replace').splitlines():
        key, _, value = line.partition(' ')
        meta[key] = value
    return chunks, meta


def describe(path):
    """A line of what a replay holds."""
    chunks, meta = read_replay(path)
    start = len(chunks.get('STRT', b''))
    runs = struct.unpack('<I', chunks['DISC'][:4])[0] if 'DISC' in chunks else 0
    return ('%s: %s frames (kill at %s), mode %s, stage %s, winner %s; %d bytes: the start %d, '
            'the inputs %d, the hashes %d, %d runs of the disc'
            % (os.path.basename(path), meta.get('frames'), meta.get('kill'), meta.get('mode'),
               meta.get('stage'), meta.get('winner'), os.path.getsize(path), start,
               len(chunks.get('INPT', b'')), len(chunks.get('HASH', b'')), runs))


def check_replay(program, path, extra, env=None, from_boot=None):
    """`--replay-check` of one file: (exit code, what it said last). With
    `from_boot` a list, whether it was played from power on is appended
    to it."""
    cmd = [program, '--image', playtest.RETAIL_CUE, '--no-cards'] + extra + ['--replay-check', path]
    done = subprocess.run(cmd, cwd=REPO, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE,
                          stdin=subprocess.DEVNULL, timeout=SECONDS, env=env)
    said = [line for line in done.stderr.decode('utf-8', 'replace').splitlines() if line.startswith('replay:')]
    if from_boot is not None:
        from_boot.append(any(': from power on (' in line for line in said))
    return done.returncode, said[-1] if said else '(nothing said)'


# The command line's switches a replay's lead-in holds (its setup): the
# other build plays from power on without them, as a player with other
# settings would. The gameplay mods (--mods) stay: they are held to be the
# same, not held.
SETUP_SWITCHES = {'--stage-select': 0, '--unlock-all': 0, '--fight-music': 1, '--match': 1, '--teams': 1,
                  '--time-of-day': 1, '--menu': 1,
                  # the fight a run was begun with (LEAD_FIGHT)
                  '--fight': 3, '--fight-cpu': 0, '--fight-2p': 0, '--partners': 2,
                  # the mods' weapon and arena it was begun with (META's
                  # weapon0, weapon1, arena_asked)
                  '--weapon': 1, '--arena': 1}


def without_setup(extra):
    """`extra` but for the switches a lead-in's setup holds."""
    out, i = [], 0
    while i < len(extra):
        if extra[i] in SETUP_SWITCHES:
            i += 1 + SETUP_SWITCHES[extra[i]]
            continue
        out.append(extra[i])
        i += 1
    return out


def has_lead(path):
    """Whether a replay keeps its run from power on (its lead-in)."""
    return read_replay(path)[1].get('lead') == '1'


def check_online_lead(program, path, extra=()):
    """An online fight's replay across builds (docs/PORT.md, "Across
    builds: the lead-in"): it keeps its session's run from power on, which
    `program` plays from there (--replay-from-boot) to the fight's end with
    every console hash the one recorded, and so does the other size of
    `program` where there is one (another build's core, which can play it
    from power on alone). The problems found, a line each."""
    problems = []
    base = os.path.basename(path)
    if not has_lead(path):
        return ['%s keeps no lead-in (%s)' % (base, read_replay(path)[1].get('lead_why'))]
    programs = [(program, ['--replay-from-boot'])]
    for bits, own in PROGRAMS.items():
        other = PROGRAMS[32 if bits == 64 else 64]
        if os.path.abspath(program) == os.path.abspath(os.path.join(REPO, own)) and \
                os.path.exists(os.path.join(REPO, other)):
            programs.append((os.path.join(REPO, other), []))
    for runner, more in programs:
        from_boot = []
        code, said = check_replay(runner, path, list(extra) + more, from_boot=from_boot)
        if code != 0 or not from_boot[0] or 'DESYNC' in said:
            problems.append('%s: %s%s did not play it from power on to its end (exit %d%s): %s'
                            % (base, os.path.basename(os.path.dirname(runner)), ' ' + ' '.join(more) if more else '',
                               code, '' if from_boot[0] else ', not from power on', said))
    return problems


def strip_lead(path, out):
    """A copy of a replay without its lead-in, as a file of before it."""
    with open(path, 'rb') as f:
        data = f.read()
    parts, at = [data[:12]], 12
    while at + 8 <= len(data):
        tag, size = data[at:at + 4], struct.unpack('<I', data[at + 4:at + 8])[0]
        if tag == b'META':
            body = data[at + 8:at + 8 + size].replace(b'\nlead 1\n', b'\nlead 0\nlead_why taken out\n')
            parts.append(tag + struct.pack('<I', len(body)) + body)
        elif tag not in (b'LEAD', b'CARD'):
            parts.append(data[at:at + 8 + size])
        at += 8 + size
    with open(out, 'wb') as f:
        f.write(b''.join(parts))
    return out


def record_port_game(report, out):
    """port_game's plan on both sizes, recording: the folder of replays."""
    folder = os.path.join(out, 'port_game')
    replays = os.path.join(folder, 'replays')
    if os.path.isdir(folder):
        shutil.rmtree(folder)
    os.makedirs(replays)
    for bits, program in sorted(PROGRAMS.items()):
        program = os.path.join(REPO, program)
        run = os.path.join(folder, '%d' % bits)
        os.makedirs(run)
        plan = port_rollback.write_plan(program, 'port_game', run)
        cmd = [program, '--image', playtest.RETAIL_CUE, '--plan', plan, '--no-cards', '--out', run,
               '--replays', replays]
        with open(os.path.join(run, 'rec.out'), 'wb') as o, open(os.path.join(run, 'rec.err'), 'wb') as e:
            code = subprocess.run(cmd, cwd=REPO, stdout=o, stderr=e, stdin=subprocess.DEVNULL,
                                  timeout=SECONDS).returncode
        report.check(code == 0, 'port_game: the %d-bit port ran the plan to its end (exit %d)' % (bits, code))
    return replays


def check_window(report, out):
    """A replay of the window's program played by builds whose window
    alone differs (tools/port_sdl_build.py --padded: room between the
    game's object and the window's files): with a little, every hash the
    one recorded; with much, which moves the game's variables, played from
    power on (its lead-in) to its end, every console hash the one
    recorded, never a crash. Windows' program from Windows, the Linux one
    elsewhere; the three are built first (make port-sdl PADDED=1, through
    tools/build.sh)."""
    windows = os.name == 'nt'
    folder = os.path.join(REPO, 'build', 'port-sdl', 'windows' if windows else 'linux')
    exe = '.exe' if windows else ''
    build = (['wsl'] if windows else []) + ['bash', 'tools/build.sh',
                                            'port-sdl-windows' if windows else 'port-sdl', 'PADDED=1']
    code = subprocess.run(build, cwd=REPO, stdin=subprocess.DEVNULL).returncode
    if not report.check(code == 0, "window: the window's program and the two padded beside it were built (exit %d)"
                        % code):
        return 0
    program = os.path.join(folder, 'rebushido' + exe)
    env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy')
    run = os.path.join(out, 'window')
    replays = os.path.join(run, 'replays')
    if os.path.isdir(run):
        shutil.rmtree(run)
    os.makedirs(replays)
    plan = port_rollback.write_plan(program, 'port_game', run)
    cmd = [program, '--image', playtest.RETAIL_CUE, '--plan', plan, '--no-cards', '--out', run,
           '--replays', replays]
    with open(os.path.join(run, 'rec.out'), 'wb') as o, open(os.path.join(run, 'rec.err'), 'wb') as e:
        code = subprocess.run(cmd, cwd=REPO, stdout=o, stderr=e, stdin=subprocess.DEVNULL, env=env,
                              timeout=SECONDS).returncode
    report.check(code == 0, "window: port_game's plan recorded by the window's program (exit %d)" % code)
    files = sorted(os.path.join(replays, f) for f in os.listdir(replays) if f.endswith('.rbr'))
    report.check(files != [], 'window: fights were recorded (%d files)' % len(files))
    for path in files:
        print('    ' + describe(path), flush=True)
        for name, boot in (('', False), ('-pad-small', False), ('-pad-large', True)):
            from_boot = []
            code, said = check_replay(os.path.join(folder, 'rebushido' + name + exe), path, [], env, from_boot)
            print('    rebushido%s: exit %d%s: %s' % (name, code, ' from power on' if from_boot[0] else '', said),
                  flush=True)
            report.check(code == 0 and 'DESYNC' not in said and from_boot[0] == boot,
                         'window: %s: played by rebushido%s to its end %s, every hash the one recorded'
                         % (os.path.basename(path), name,
                            "from power on (its game's variables lie elsewhere)" if boot else 'from its start'))
    return len(files)


def check_folder(report, name, replays, extra):
    """Every replay of a folder played back by both sizes: by the one that
    recorded it from its start and again from power on, every hash the
    same; by the other from power on, every console hash the same, where
    the file keeps its lead-in, and refused where it does not; and as many
    fights of each size, alike."""
    files = sorted(os.path.join(replays, f) for f in os.listdir(replays) if f.endswith('.rbr'))
    report.check(files != [], '%s: fights were recorded (%d files)' % (name, len(files)))
    by_bits = {64: [], 32: []}
    for path in files:
        print('    ' + describe(path), flush=True)
        lead = has_lead(path)
        base = os.path.basename(path)
        played = []
        for bits, program in sorted(PROGRAMS.items()):
            from_boot = []
            code, said = check_replay(os.path.join(REPO, program), path, extra, from_boot=from_boot)
            if from_boot[0] and without_setup(extra) != extra:
                # ... and without the recording's switches, which its
                # setup holds
                from_boot = []
                code, said = check_replay(os.path.join(REPO, program), path, without_setup(extra),
                                          from_boot=from_boot)
            print('    %d-bit%s: exit %d: %s' % (bits, ' from power on' if from_boot[0] else '', code, said))
            if code == 0 and not from_boot[0]:
                played.append(bits)
                if lead:
                    again, said_again = check_replay(os.path.join(REPO, program), path,
                                                     extra + ['--replay-from-boot'])
                    print('    %d-bit from power on, asked: exit %d: %s' % (bits, again, said_again))
                    report.check(again == 0 and 'DESYNC' not in said_again,
                                 '%s: %s: played from power on by the program that recorded it, every hash the '
                                 'same' % (name, base))
            elif lead:
                report.check(code == 0 and from_boot[0] and 'DESYNC' not in said,
                             "%s: %s: the %d-bit port, another build, plays it from power on to its end, every "
                             "console hash the one recorded" % (name, base, bits))
            else:
                report.check(code == 1 and 'another build' in said,
                             "%s: %s: the %d-bit port refuses it as another build's: it keeps no lead-in (%s)"
                             % (name, base, bits, read_replay(path)[1].get('lead_why')))
        report.check(len(played) == 1 and 'DESYNC' not in said,
                     '%s: %s: played to its end by the program that recorded it, every hash the same'
                     % (name, base))
        if len(played) == 1:
            by_bits[played[0]].append(path)
    report.check(len(by_bits[64]) == len(by_bits[32]),
                 '%s: both sizes recorded as many fights (%d, %d)' % (name, len(by_bits[64]), len(by_bits[32])))
    for first, second in zip(by_bits[64], by_bits[32]):
        a, b = read_replay(first)[0], read_replay(second)[0]
        report.check(a['INPT'] == b['INPT'], '%s: %s and %s: the same inputs'
                     % (name, os.path.basename(first), os.path.basename(second)))
    return len(files)


# A run begun with a fight chosen (--fight, the CPU's on both sides): its
# lead-in keeps the fight (LEAD's second word LEAD_FIGHT) and a playback
# from power on starts it as the run did.
FIGHT_CHOSEN = ['--fight', 'tatara-shrine', 'kannuki', 'mikado:nodachi', '--fight-cpu']
FIGHT_CHOSEN_FRAMES = '4000'
LEAD_FIGHT = 2


def check_fight_chosen(report, out, port_game_replays):
    """A run begun with --fight, recorded on both sizes and every fight
    played back as check_folder plays any (from power on by a program
    begun without --fight too); and port_game's first fight, a plain
    run's, played from power on by a program begun with --fight, which
    holds no fight for it."""
    folder = os.path.join(out, 'fight_chosen')
    replays = os.path.join(folder, 'replays')
    if os.path.isdir(folder):
        shutil.rmtree(folder)
    os.makedirs(replays)
    for bits, program in sorted(PROGRAMS.items()):
        cmd = [os.path.join(REPO, program), '--image', playtest.RETAIL_CUE, '--no-cards'] + FIGHT_CHOSEN + \
            ['--frames', FIGHT_CHOSEN_FRAMES, '--replays', replays]
        with open(os.path.join(folder, 'rec%d.err' % bits), 'wb') as e:
            code = subprocess.run(cmd, cwd=REPO, stdout=subprocess.DEVNULL, stderr=e, stdin=subprocess.DEVNULL,
                                  timeout=SECONDS).returncode
        report.check(code == 0, 'fight_chosen: the %d-bit port ran its fights (exit %d)' % (bits, code))
    files = sorted(os.path.join(replays, f) for f in os.listdir(replays) if f.endswith('.rbr'))
    for path in files:
        chunks, meta = read_replay(path)
        lead = chunks.get('LEAD', b'')
        report.check(has_lead(path) and len(lead) >= 8 and struct.unpack('<I', lead[4:8])[0] == LEAD_FIGHT,
                     'fight_chosen: %s keeps its lead-in, with the fight its run was begun with (%s)'
                     % (os.path.basename(path), meta.get('lead_why', 'whole')))
    count = check_folder(report, 'fight_chosen', replays, FIGHT_CHOSEN)
    plain = sorted(f for f in os.listdir(port_game_replays) if f.endswith('.rbr')) \
        if port_game_replays and os.path.isdir(port_game_replays) else []
    if plain:
        path = os.path.join(port_game_replays, plain[0])
        for bits, program in sorted(PROGRAMS.items()):
            code, said = check_replay(os.path.join(REPO, program), path, FIGHT_CHOSEN + ['--replay-from-boot'])
            print('    port_game\'s %s, %d-bit begun with --fight, from power on: exit %d: %s'
                  % (plain[0], bits, code, said))
            report.check(code == 0 and 'DESYNC' not in said,
                         'fight_chosen: port_game\'s %s played from power on by the %d-bit port begun with '
                         '--fight, every hash the same (its own fight not started)' % (plain[0], bits))
    return count


# Runs begun with a mod's weapon or arena chosen on the command line, each
# with the kanabo (src/port/mods/kanabo, turned on) and the sample arena:
# the file names the choice (META's weapon0, arena_asked) beside the mods
# alone, and a playback holds it, whatever its program was begun with.
# `plain` is `weapon`'s fight without the kanabo; `arena_fight` has both,
# the kanabo the second side's.
CHOSEN_RUNS = [
    ('weapon', ['--fight', 'tatara-shrine', 'tatsumi:katana', 'mikado:nodachi', '--fight-cpu',
                '--weapon', '1=kanabo'], {'weapon0': 'kanabo'}),
    ('plain', ['--fight', 'tatara-shrine', 'tatsumi:katana', 'mikado:nodachi', '--fight-cpu'], {}),
    ('arena', ['--arena', 'courtyard', '--fight', 'abandoned-station', 'kannuki', 'mikado:nodachi', '--fight-cpu'],
     {'arena_asked': 'courtyard'}),
    ('arena_fight', ['--fight', 'courtyard', 'kannuki', 'tatsumi:katana', '--fight-cpu', '--weapon', '2=kanabo'],
     {'arena_asked': 'courtyard', 'weapon1': 'kanabo'}),
]
FNV_OFFSET = 0xCBF29CE484222325
FNV_PRIME = 0x100000001B3
MASK64 = (1 << 64) - 1


def make_chosen_mods(out):
    """The kanabo, turned on, and the sample arena: a folder of mods."""
    mods = port_stage_select.make_mods(os.path.join(out, 'weapon_chosen'))
    kanabo = os.path.join(mods, 'kanabo')
    if os.path.isdir(kanabo):
        shutil.rmtree(kanabo)
    shutil.copytree(os.path.join(REPO, 'src', 'port', 'mods', 'kanabo'), kanabo)
    path = os.path.join(kanabo, 'mod.txt')
    with open(path, encoding='utf-8') as f:
        text = f.read().replace('\nenabled = no\n', '\nenabled = yes\n')
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write(text)
    return mods


def rewrite_meta(path, out, change):
    """A copy of a replay with its META's lines changed by `change` (a
    function of the dict of them, in their order)."""
    with open(path, 'rb') as f:
        data = f.read()
    parts, at = [data[:12]], 12
    while at + 8 <= len(data):
        tag, size = data[at:at + 4], struct.unpack('<I', data[at + 4:at + 8])[0]
        if tag == b'META':
            meta = {}
            for line in data[at + 8:at + 8 + size].decode('utf-8').splitlines():
                key, _, value = line.partition(' ')
                meta[key] = value
            change(meta)
            body = ''.join('%s %s\n' % item for item in meta.items()).encode('utf-8')
            parts.append(tag + struct.pack('<I', len(body)) + body)
        else:
            parts.append(data[at:at + 8 + size])
        at += 8 + size
    with open(out, 'wb') as f:
        f.write(b''.join(parts))
    return out


def as_before(meta):
    """META as a replay of before 2026-11-29 had it: no `chosen`, and the
    run's --weapons summed into "mods" (port_WeaponsSessionHash), its
    lead-in left out as a run begun with --weapon then had none."""
    mods = int(meta['mods'], 16)
    for side in (0, 1):
        key = meta.pop('weapon%d' % side, None)
        if key:
            one = ((FNV_OFFSET ^ (side + 1)) * FNV_PRIME) & MASK64
            for byte in key.encode('ascii'):
                one = ((one ^ byte) * FNV_PRIME) & MASK64
            mods = (mods + one) & MASK64
            meta['lead'] = '0'
            meta['lead_why'] = '--weapon'
    meta.pop('chosen', None)
    meta['mods'] = '%016X' % mods


def check_weapon_chosen(report, out):
    """Each run of CHOSEN_RUNS recorded on both sizes, its file keeping
    its lead-in and naming its choice, played as check_folder plays any;
    and by both programs begun with the mods alone (from its start by the
    one that recorded it, from power on by the other), every hash the
    same. The kanabo's fight is not the plain one, so the playbacks
    without --weapon held it. The plain fight played by programs begun
    with --weapon, which hold none. And the files rewritten as replays of
    before: the plain one plays with and without --weapon, the kanabo's
    with it alone, as it always did."""
    folder = os.path.join(out, 'weapon_chosen')
    if os.path.isdir(folder):
        shutil.rmtree(folder)
    mods = make_chosen_mods(out)
    only_mods = ['--mods', mods]
    count = 0
    recorded = {}
    own_bits = {}
    for name, extra, said in CHOSEN_RUNS:
        replays = os.path.join(folder, name)
        os.makedirs(replays)
        for bits, program in sorted(PROGRAMS.items()):
            cmd = [os.path.join(REPO, program), '--image', playtest.RETAIL_CUE, '--no-cards'] + only_mods + \
                extra + ['--frames', FIGHT_CHOSEN_FRAMES, '--replays', replays]
            with open(os.path.join(folder, '%s%d.err' % (name, bits)), 'wb') as e:
                code = subprocess.run(cmd, cwd=REPO, stdout=subprocess.DEVNULL, stderr=e, stdin=subprocess.DEVNULL,
                                      timeout=SECONDS).returncode
            report.check(code == 0, 'weapon_chosen: %s: the %d-bit port ran its fights (exit %d)' % (name, bits, code))
        files = sorted(os.path.join(replays, f) for f in os.listdir(replays) if f.endswith('.rbr'))
        for path in files:
            meta = read_replay(path)[1]
            names = {key: meta.get(key) for key in ('weapon0', 'weapon1', 'arena_asked') if key in meta}
            report.check(has_lead(path) and meta.get('chosen') == '1' and names == said,
                         'weapon_chosen: %s: %s keeps its lead-in and names its run\'s choice (%s)'
                         % (name, os.path.basename(path), names or 'none'))
        count += check_folder(report, 'weapon_chosen: ' + name, replays, only_mods + extra)
        for path in files:
            ways = []
            for bits, program in sorted(PROGRAMS.items()):
                from_boot = []
                code, said_last = check_replay(os.path.join(REPO, program), path, only_mods, from_boot=from_boot)
                print('    %d-bit begun with the mods alone%s: exit %d: %s'
                      % (bits, ' from power on' if from_boot[0] else '', code, said_last))
                report.check(code == 0 and 'DESYNC' not in said_last,
                             'weapon_chosen: %s: %s played by the %d-bit port begun with the mods alone, every hash '
                             'the one recorded' % (name, os.path.basename(path), bits))
                ways.append(from_boot[0])
                if not from_boot[0]:
                    own_bits[path] = bits
            report.check(sorted(ways) == [False, True],
                         'weapon_chosen: %s: %s: from its start by its own size, from power on by the other'
                         % (name, os.path.basename(path)))
        recorded[name] = files
    weapon, plain = recorded.get('weapon', []), recorded.get('plain', [])
    if not report.check(len(weapon) == 2 and len(plain) == 2,
                        'weapon_chosen: a fight of each size with the kanabo and without'):
        return count
    for with_it, without in zip(weapon, plain):
        (a, meta_a), (b, meta_b) = read_replay(with_it), read_replay(without)
        report.check(meta_a['start_hash'] == meta_b['start_hash'] and a['HASH'] != b['HASH'],
                     'weapon_chosen: %s and %s: the same start, and the kanabo\'s fight goes otherwise'
                     % (os.path.basename(with_it), os.path.basename(without)))
    weapon_args = ['--weapon', '1=kanabo']
    for path in plain:
        for bits, program in sorted(PROGRAMS.items()):
            for more in ([], ['--replay-from-boot']):
                code, said_last = check_replay(os.path.join(REPO, program), path, only_mods + weapon_args + more)
                print('    plain, %d-bit begun with --weapon%s: exit %d: %s'
                      % (bits, ' ' + more[0] if more else '', code, said_last))
                report.check(code == 0 and 'DESYNC' not in said_last,
                             'weapon_chosen: %s played by the %d-bit port begun with --weapon%s, every hash the one '
                             'recorded (none held)' % (os.path.basename(path), bits, ' from power on' if more else ''))
    # as replays of before: by the program that recorded each
    before = os.path.join(folder, 'before')
    os.makedirs(before)
    for path, ways in ((plain[0], ((only_mods, 0), (only_mods + weapon_args, 0))),
                       (weapon[0], ((only_mods + weapon_args, 0), (only_mods, 1)))):
        old = rewrite_meta(path, os.path.join(before, os.path.basename(path)), as_before)
        bits = own_bits.get(path, 64)
        for extra, expected in ways:
            code, said_last = check_replay(os.path.join(REPO, PROGRAMS[bits]), old, extra)
            print('    %s as before, %d-bit %s: exit %d: %s'
                  % (os.path.basename(path), bits, ' '.join(extra[2:]) or 'without --weapon', code, said_last))
            report.check(code == expected and 'DESYNC' not in said_last and
                         (expected == 0 or 'other gameplay mods' in said_last),
                         'weapon_chosen: %s as a replay of before, %s: %s'
                         % (os.path.basename(path), ' '.join(extra[2:]) or 'without --weapon',
                            'played, every hash the one recorded' if expected == 0
                            else 'refused, recorded with other gameplay mods'))
    return count


# The settings menu's Bug fixes asked at the select screen (the plan's
# fourth checkpoint), as the window's menu asks it (port_top_menu.h): the
# game takes it with an input, which the lead-in keeps (TAKE).
BUGFIXES_LINE = 'bugfixes 4 20 1'
TAKE_BUGFIXES = 1
LEAD_TAKES = 0x100


def takes_of(path):
    """A replay's TAKE: (the link's side, [(input, kind, answer, word, word)])."""
    take = read_replay(path)[0].get('TAKE')
    if take is None:
        return None, []
    side, count = struct.unpack('<iI', take[:8])
    out = []
    for i in range(count):
        at, kind, w0, w1 = struct.unpack('<IIii', take[8 + 16 * i:24 + 16 * i])
        out.append((at, kind & 0xFF, kind >> 8, w0, w1))
    return side, out


def without_takes(path, out):
    """A copy of a replay whose TAKE holds none of its takes, as a build
    that lost them would play it."""
    with open(path, 'rb') as f:
        data = f.read()
    parts, at = [data[:12]], 12
    while at + 8 <= len(data):
        tag, size = data[at:at + 4], struct.unpack('<I', data[at + 4:at + 8])[0]
        if tag == b'TAKE':
            body = data[at + 8:at + 12] + struct.pack('<I', 0)
            parts.append(tag + struct.pack('<I', len(body)) + body)
        else:
            parts.append(data[at:at + 8 + size])
        at += 8 + size
    with open(out, 'wb') as f:
        f.write(b''.join(parts))
    return out


def check_bugfixes(report, out):
    """port_game's plan with Bug fixes turned on in its select screen, on
    both sizes: the fight's replay keeps its lead-in, the change in TAKE
    at the input the game took it with, and plays as check_folder's do
    (from power on by both sizes, every hash). Without the take the
    program that recorded it, played from power on, finds the fight's
    start is not the one recorded."""
    folder = os.path.join(out, 'bugfixes')
    replays = os.path.join(folder, 'replays')
    if os.path.isdir(folder):
        shutil.rmtree(folder)
    os.makedirs(replays)
    for bits, program in sorted(PROGRAMS.items()):
        program = os.path.join(REPO, program)
        run = os.path.join(folder, '%d' % bits)
        os.makedirs(run)
        plan = port_rollback.write_plan(program, 'port_game', run)
        with open(plan, 'a', encoding='utf-8', newline='\n') as f:
            f.write(BUGFIXES_LINE + '\n')
        cmd = [program, '--image', playtest.RETAIL_CUE, '--plan', plan, '--no-cards', '--out', run,
               '--replays', replays]
        with open(os.path.join(run, 'rec.out'), 'wb') as o, open(os.path.join(run, 'rec.err'), 'wb') as e:
            subprocess.run(cmd, cwd=REPO, stdout=o, stderr=e, stdin=subprocess.DEVNULL, timeout=SECONDS)
    files = sorted(os.path.join(replays, f) for f in os.listdir(replays) if f.endswith('.rbr'))
    report.check(len(files) == 2, 'bugfixes: a fight recorded by each size (%d files)' % len(files))
    for path in files:
        chunks, meta = read_replay(path)
        side, takes = takes_of(path)
        kind = struct.unpack('<I', chunks['LEAD'][4:8])[0] if 'LEAD' in chunks else 0
        start = int(meta.get('start_count', 0))
        report.check(meta.get('bugfixes') == '1' and has_lead(path) and kind & LEAD_TAKES and side == -1 and
                     len(takes) == 1 and takes[0][1] == TAKE_BUGFIXES and takes[0][2] == 1 and takes[0][0] < start,
                     'bugfixes: %s: fought with Bug fixes on, its lead-in kept, the change at input %s of %d '
                     'before the fight (TAKE %s, LEAD %#x)'
                     % (os.path.basename(path), takes[0][0] if takes else '-', start, takes, kind))
    count = check_folder(report, 'bugfixes', replays, [])
    # port_game's fight is the same with Bug fixes as without (the console's
    # hashes are), and the game's own variables after its marks, the
    # setting's among them, are saved but not hashed: so the playback's
    # log says where it took the change, and without the take it takes none
    for path in files[:1]:
        lost = without_takes(path, os.path.join(folder, 'without_takes.rbr'))
        for bits, program in sorted(PROGRAMS.items()):
            for name, played in (('', path), (' without its take', lost)):
                cmd = [os.path.join(REPO, program), '--image', playtest.RETAIL_CUE, '--no-cards',
                       '--replay-from-boot', '--replay-check', played]
                done = subprocess.run(cmd, cwd=REPO, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE,
                                      stdin=subprocess.DEVNULL, timeout=SECONDS)
                took = [line for line in done.stderr.decode('utf-8', 'replace').splitlines()
                        if 'Bug fixes on with input' in line]
                want = ['with input %d,' % takes_of(path)[1][0][0]] if not name else []
                report.check(done.returncode == 0 and [w for w in want if any(w in t for t in took)] == want and
                             len(took) == len(want),
                             'bugfixes: %d-bit from power on%s: %s (exit %d)'
                             % (bits, name, 'Bug fixes taken with the input the run took it with'
                                if want else 'no Bug fixes taken', done.returncode))
    return count


def check_differ(report, out, replays):
    """port_game's first fight from power on with an input of the run
    changed (--replay-differ: as another game, which went otherwise
    there): the playback stops at the next hash and says so, exit 1, no
    crash. And the file without its lead-in, as one of before it: played
    by its own build, refused by the other."""
    files = sorted(os.path.join(replays, f) for f in os.listdir(replays) if f.endswith('.rbr'))
    if not files or not has_lead(files[0]):
        report.check(False, 'port_game: a fight with its lead-in to change')
        return
    path = files[0]
    start = int(read_replay(path)[1]['start_count'])
    for at, where in ((start // 2, 'before the fight'), (start + 100, 'at frame')):
        code, said = check_replay(os.path.join(REPO, PROGRAMS[64]), path,
                                  ['--replay-from-boot', '--replay-differ', str(at)])
        print('    input %d changed: exit %d: %s' % (at, code, said))
        report.check(code == 1 and 'went otherwise' in said and where in said,
                     'port_game: input %d of the run changed: the playback stops %s, the game gone otherwise, '
                     'exit 1' % (at, where))
    old = strip_lead(path, os.path.join(out, 'port_game', 'without_lead.rbr'))
    results = {}
    for bits, program in sorted(PROGRAMS.items()):
        results[bits] = check_replay(os.path.join(REPO, program), old, [])
        print('    without its lead-in, %d-bit: exit %d: %s' % ((bits,) + results[bits]))
    report.check(sorted(code for code, said in results.values()) == [0, 1] and
                 any('nothing from power on' in said for code, said in results.values()),
                 'port_game: without its lead-in: played by its own build, refused by the other')


def main(argv):
    parser = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    parser.add_argument('--out', default=os.path.join(REPO, 'build', 'replays'))
    parser.add_argument('--only', nargs='*', help='the plans: port_game, and those of tools/port_stage_select.py')
    parser.add_argument('--show', nargs='*', help='what these replay files hold, and nothing else')
    parser.add_argument('--window', action='store_true',
                        help="the window's program's replay played by builds whose window differs, and nothing else")
    args = parser.parse_args(argv[1:])
    if args.show:
        for path in args.show:
            print(describe(path))
        return 0
    if not os.path.isfile(playtest.RETAIL_CUE):
        print('port_replay: skipped: no %s (your own image of the retail disc; REBUSHIDO_RETAIL names it)'
              % playtest.RETAIL_CUE)
        return 0
    report = port_stage_select.Report()
    out = os.path.abspath(args.out)
    os.makedirs(out, exist_ok=True)
    if args.window:
        count = check_window(report, out)
        print('port_replay: window: %d replays, %d checks failed' % (count, report.failed))
        print('%s: port_replay --window' % ('FAILED' if report.failed else 'OK'))
        return 1 if report.failed else 0
    for program in PROGRAMS.values():
        if not report.check(os.path.isfile(os.path.join(REPO, program)), '%s is built (make port)' % program):
            return 1
    wanted = lambda name: not args.only or name in args.only  # noqa: E731
    count = 0
    replays = None
    if wanted('port_game'):
        replays = record_port_game(report, out)
        count += check_folder(report, 'port_game', replays, [])
        check_differ(report, out, replays)
    if wanted('fight_chosen'):
        count += check_fight_chosen(report, out, replays)
    if wanted('weapon_chosen'):
        count += check_weapon_chosen(report, out)
    if wanted('bugfixes'):
        count += check_bugfixes(report, out)
    mods = port_stage_select.make_mods(out)
    values = {'host': port_stage_select.ARENA_HOST, 'all': port_stage_select.ALL_UNLOCKS,
              'default': port_stage_select.DEFAULT_UNLOCKS, 'rooftop': port_stage_select.ROOFTOP}
    plans = [
        ('stage_select', port_stage_select.TOML, ['--mods', mods]),
        ('vscpu', port_stage_select.TOML_VSCPU, ['--mods', 'off', '--stage-select', '--unlock-all']),
        ('practice', port_stage_select.TOML_PRACTICE, ['--mods', 'off', '--stage-select']),
        ('vscpu_next', port_stage_select.TOML_VSCPU_NEXT,
         ['--mods', 'off', '--stage-select', '--unlock-all', '--fight-music', 'stage']),
    ]
    # a Crew match of versus (tools/port_match.py): two fights, the second
    # of the winner and the loser's next fighter, loaded afresh (no draw:
    # the plans' draws are written into memory, which no replay holds)
    import port_match
    values.update(port_match.VALUES, opening=', '.join(port_stage_select.OPENING),
                  presses=port_stage_select.fight_presses(),
                  presses_crew=port_stage_select.fight_presses(port_match.CREW_ROUNDS), **port_match.rb_values())
    plans.append(port_match.CREW_REPLAY_PLAN)
    # and the rule-first Crew and Stock matches whose first fight's winner
    # comes into the second wounded (the pads' presses alone)
    plans += port_match.WOUND_PLANS
    for plan in plans:
        name, text, extra = plan[:3]
        pokes = plan[3] if len(plan) > 3 else ()
        if not wanted(name):
            continue
        folder = os.path.join(out, name)
        replays = os.path.join(folder, 'replays')
        if os.path.isdir(folder):
            shutil.rmtree(folder)
        os.makedirs(replays)
        if port_stage_select.run_plan(playtest, report, folder, name, text % values,
                                      extra + ['--replays', replays], None, pokes) is None:
            return 1
        count += check_folder(report, name, replays, extra)
    print('port_replay: %d replays, %d checks failed' % (count, report.failed))
    print('%s: port_replay' % ('FAILED' if report.failed else 'OK'))
    return 1 if report.failed else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
