#!/usr/bin/env python3
"""The whole gate of a change to `main`, its steps side by side where
they share no output (BUILD.md, "The gate"):

    python tools/gate.py                 every step, and a summary
    python tools/gate.py --owner         and then the owner's copy of the
                                         window's build (tools/owner_copy.py)
    python tools/gate.py --owner --push  and then git push
    python tools/gate.py --changed REV   only the play tests what changed
                                         since REV reaches (tools/play/affected.py)
    python tools/gate.py --list          the steps, and what each waits for

From Windows or inside WSL; a step of the builds runs in WSL (`wsl -e`
from Windows), the play tests in Windows' Python, which runs the
emulator. The sources are copied to the build's copy of the checkout
once, by the first step (mirror: tools/mirror.sh in), and every step
that builds builds there and brings build/ back. The steps are the
eleven checks of tools/checks.sh, read from
it, so that the list is the one CI runs; the window's two builds; the
play tests' discs; `format.py --check --all`; port-rollback; port-stage-select;
port-top-tour (tools/port_top_tour.py: ReBushido's main menu walked, its
pages and the ways back);
port-net (tools/port_net.py all: every case on the 64-bit program, rollback
and a session on the 32-bit one too);
port-gl-prove (tools/port_gl_prove.py --quick: the remastered renderer's
prover on port_game, on the card from Windows and on llvmpipe elsewhere);
port-net-windows (tools/port_net_lobby.py windows: the Windows programs
playing each other directly and through a lobby server run here, the
menu's restart and every refusal on the screen; from Windows only);
port-update (tools/port_update_test.py: the Windows program's updater
against a release server and key of its own; from Windows only);
port-menus (tools/port_menus_test.py: the window's pages beside the
running game, the settings menu and the online pages over the main menu
and the pause, held to the game's music and menu sounds, and a fight
paused with them kept and played back as a replay);
bench-ref (tools/bench_ref.py origin/main: the last push's window, both
builds, made once a commit in build/ref/); port-budget
(tools/budget_ab.py over tools/port_budget.py: the window's processor
time for a fight with run-ahead) and port-bench (tools/bench_ab.py over
tools/port_bench.py: the Windows build on the real graphics card, the
processor's and the card's time of every case of the budget), each
measuring this checkout's window and the last push's turn about in the
same run and failing only where this checkout's is worse past the noise
measured on one program against itself, the absolute limits printed as
warnings but for a gross stutter against the last push, and on a quiet
machine the met limits and stalls as before (the owner's PC is never quiet: BUILD.md, "The bench against
the last push"); port-pause (tools/port_pause_prove.py: the pause menu on the
card at every run-ahead); and the play tests (tools/playtest.py -j). Each waits only for the
steps whose outputs it reads, and never runs beside one that writes
what it writes (WAITS).

Each step's output goes to build/gate/<step>.log, and the summary to
build/gate/summary.txt. At the first step that fails no step is started
any more; those running are let finish, and the summary says which were
not run. A step that could test nothing here (no disc, no card, not
Windows) exits SKIPPED and is shown as skipped, never as ok; a step left
out by --skip likewise. With --owner a skipped step fails the gate: the
owner's copy is made only from a gate that ran every step. Exits 1 if a
step failed.
"""
import argparse
import os
import re
import subprocess
import sys
import threading
import time
import zlib

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_DIR = os.path.join(REPO, 'build', 'gate')
CHECKS = os.path.join(REPO, 'tools', 'checks.sh')

# What a step that could test nothing exits with (tools/port_bench.py and
# the others say `skipped: ...` and exit 3).
SKIPPED = 3

# What each step waits for: the steps whose outputs it reads or whose
# outputs it writes too. A check of tools/checks.sh that is not here
# waits for every build (BUILDS). Every step that builds in tools/
# mirror.sh's copy waits for `mirror` as well (MIRRORED).
WAITS = {
    # the sources copied into the build's copy once, for every step
    'mirror': [],
    'counts': [],
    'lint': [],
    'modern': [],
    'test': [],
    'rb-modern': [],
    'format': [],
    # the matching build, then what reads its objects: the relink, and the
    # GTE probe (playtest-console), which links some of them
    'game': [],
    'overlay': [],
    'shift': ['game'],
    # the ReBushido build compiles quick boot's files into build/quickboot/,
    # where the quick-boot discs are built
    'rb-build': [],
    # the GTE probe's numbers are three of the host tests of
    # build/rebushido/tests/, which it builds again: not beside rb-test
    'rb-test': [],
    'discs': ['game', 'rb-build', 'rb-test'],
    'port': [],
    'port-sdl': [],
    'port-sdl-windows': [],
    'port-rollback': ['port'],
    # (port_duo.py's `trigger` is the window's program, make port-sdl)
    'port-stage-select': ['port', 'port-sdl'],
    # ReBushido's main menu walked (tools/port_top_tour.py), in
    # build/top_tour/
    'port-top-tour': ['port'],
    # the provers' programs build from the sources alone, beside the rest
    'port-gl': [],
    'port-gl-windows': [],
    # the renderer's prover, --quick: on the card (Windows) or llvmpipe
    'port-gl-prove': ['port-gl-windows'] if os.name == 'nt' else ['port-gl'],
    'port-net': ['port', 'port-sdl'],
    # the Windows programs meeting each other, by address and through a
    # lobby server run here, the menu's restart and the refusals
    # (tools/port_net_lobby.py windows); after port-net, not beside it:
    # the two together ran some fifty programs at once and timed out
    # under the load (2026-11-20)
    'port-net-windows': ['port-sdl-windows', 'port-net'],
    # the Windows program's updater against a release server of its own
    # (tools/port_update_test.py), in build/tests/port_update/
    'port-update': ['port-sdl-windows'],
    # the window's pages and their sound (tools/port_menus_test.py), in
    # build/tests/port_menus/: the Windows program from Windows, the
    # Linux one elsewhere
    'port-menus': ['port-sdl', 'port-sdl-windows'],
    # the last push's window, both builds, in build/ref/ (tools/bench_ref.py),
    # which the two timed steps measure this checkout's against
    'bench-ref': [],
    # the window's build timed: after every other step, alone on the
    # machine, so that its milliseconds are its own (ALONE)
    'port-budget': ['port-sdl', 'bench-ref'],
    # the Windows build on the card, alone as well
    'port-bench': ['port-sdl-windows', 'bench-ref'],
    # the pause menu on the card at every run-ahead: on the card the bench
    # measures, so after it and alone too
    'port-pause': ['port-sdl-windows'],
    'playtest': ['port', 'discs'],
}
# Steps that wait for every other step and run with nothing beside them,
# one after another in this order.
ALONE = ['port-budget', 'port-bench', 'port-pause']
# Steps that run what was built, in the checkout itself: the others build in
# tools/mirror.sh's copy of it.
IN_PLACE = ['mirror', 'port-rollback', 'port-stage-select', 'port-top-tour', 'port-net', 'port-net-windows',
            'port-update', 'port-menus', 'port-gl-prove', 'port-budget', 'port-bench', 'port-pause']
BUILDS = ['game', 'rb-build', 'discs', 'port', 'port-sdl', 'port-sdl-windows']
# The steps of the gate's own beside the checks: (name, command, where).
OWN = [
    # the sources into the build's copy, once: each step that builds then
    # builds there without copying them again (RB_MIRROR_SYNCED), and
    # brings build/ back. One copy for all, not one a step: seventeen steps
    # queued behind one another's copying (one lock a checkout), the pure
    # Python checks three minutes each
    ('mirror', ['bash', 'tools/mirror.sh', 'in'], 'wsl'),
    # from Windows by Windows' Python, which lists the files with the
    # checkout's own git and runs clang-format in WSL
    ('format', [None, 'tools/format.py', '--check', '--all'], 'host'),
    ('discs', ['make', '-j8', 'playtest-console'], 'wsl'),
    ('port-sdl', ['make', 'port-sdl'], 'wsl'),
    ('port-sdl-windows', ['make', 'port-sdl-windows'], 'wsl'),
    # the picture provers' programs (tools/port_gl_build.py), which no other
    # step builds: built only so a change cannot break them unseen (the
    # replays' code sum, 2026-11-26, broke their link and only the
    # baselines found it)
    ('port-gl', ['python3', 'tools/port_gl_build.py'], 'wsl'),
    ('port-gl-windows', ['make', 'port-gl-windows'], 'wsl'),
    # (port-gl-prove: steps_of, by the system)
    ('port-gl-prove', None, 'host'),
    ('port-rollback', ['make', 'port-rollback'], 'wsl'),
    ('port-stage-select', ['make', 'port-stage-select'], 'wsl'),
    ('port-top-tour', ['python3', 'tools/port_top_tour.py'], 'wsl'),
    ('port-net', None, 'wsl'),  # with its ports (net_base); not through make, which hides SKIPPED
    ('port-net-windows', None, 'host'),  # with its ports (net_base) and Windows' Python
    # skips itself off Windows
    ('port-update', [None, 'tools/port_update_test.py'], 'host'),
    ('port-menus', [None, 'tools/port_menus_test.py'], 'host'),
    ('bench-ref', [None, 'tools/bench_ref.py', 'origin/main'], 'host'),
    # the two timed steps held to the last push's numbers measured beside
    # theirs, turn about, not to fixed limits, which the owner's busy PC
    # is over whatever the code (BUILD.md, "The bench against the last
    # push"); the limits printed as warnings
    ('port-budget', ['python3', 'tools/budget_ab.py', 'origin/main'], 'wsl'),
    # skips itself where there is no card
    ('port-bench', [None, 'tools/bench_ab.py', 'origin/main'], 'host'),
    # skips itself where there is no card
    ('port-pause', [None, 'tools/port_pause_prove.py'], 'host'),
    ('playtest', None, 'host'),  # with its runs at once
]


def checks_of(path=CHECKS):
    """[(name, command)] of tools/checks.sh's `check NAME COMMAND...`
    lines, in its order."""
    found = []
    with open(path, encoding='utf-8') as f:
        for line in f:
            m = re.match(r'check\s+(\S+)\s+(.+?)\s*$', line)
            if m:
                found.append((m.group(1), m.group(2).split()))
    return found


# port-net-windows takes its ports this far below port-net's base (and
# tools/port_net.py's lobby cases LOBBY_BELOW, 20000): 9000 to 26999 for
# the forty-five bases, below the lobby cases' 27000 to 44999 and
# port-net's own 47000 to 64999, and below Windows' dynamic ports (49152
# up), which any program's socket of the moment may hold. (It was 10000
# below, 37000 to 54999: the main checkout's 54200 in the dynamic range.
# A precaution, not a proven cause of the Windows room cases' flakes of
# 2026-12-03.)
WINDOWS_BELOW = 38000


def reserved_ports():
    """[(first, last)] of the ports Windows keeps from programs (Hyper-V,
    WSL and others reserve ranges at boot, which a bind then fails on with
    WinError 10013), UDP and TCP both; nothing off Windows or if netsh
    cannot say."""
    if os.name != 'nt':
        return []
    found = []
    for protocol in ('udp', 'tcp'):
        try:
            out = subprocess.run(['netsh', 'int', 'ipv4', 'show', 'excludedportrange',
                                  'protocol=' + protocol],
                                 capture_output=True, text=True, timeout=20).stdout
        except (OSError, subprocess.SubprocessError):
            continue
        for m in re.finditer(r'^\s*(\d+)\s+(\d+)', out, re.M):
            found.append((int(m.group(1)), int(m.group(2))))
    return found


def net_base():
    """port-net's first UDP port: one of forty-five bases 400 apart from
    47000, chosen by the checkout's path, so that two checkouts' gates at
    once do not meet (tools/port_net.py takes 144 from its base: 24 for
    each of its six whats but the lobby's; port_net_lobby.py's windows
    cases about 350 from theirs, its four-player batches after the
    rest). A base whose ports, or
    port-net-windows' (WINDOWS_BELOW) or the lobby cases' (20000 below),
    meet a range Windows has reserved is passed over for the next."""
    first = zlib.crc32(REPO.replace('\\', '/').lower().encode()) % 45
    reserved = reserved_ports()
    for step in range(45):
        base = 47000 + 400 * ((first + step) % 45)
        spans = [(base - below, base - below + 399) for below in (0, WINDOWS_BELOW, 20000)]
        if not any(a <= hi and lo <= b for a, b in spans for lo, hi in reserved):
            return base
    return 47000 + 400 * first


def in_wsl(cmd, mirror=True):
    """The command as this program starts it, in WSL with the venv; a build
    where the build runs (tools/mirror.sh: a copy on WSL's own disk, the
    sources copied in by the mirror step, build/ brought back when the step
    ends), what runs the built programs here."""
    script = '[ -f .venv/bin/activate ] && source .venv/bin/activate; exec %s"$@"' % (
        'env RB_MIRROR_SYNCED=1 bash tools/mirror.sh run ' if mirror else '')
    if os.name == 'nt':
        return ['wsl', '-e', 'bash', '-c', script, 'gate'] + cmd
    return ['bash', '-c', script, 'gate'] + cmd


class Step:
    def __init__(self, name, cmd, where):
        self.name, self.cmd, self.where = name, cmd, where
        self.waits = WAITS.get(name, BUILDS)
        self.state = 'waiting'  # running, ok, FAILED, not run, skipped
        self.by_itself = False  # skipped: by itself (SKIPPED), not by --skip
        self.seconds = 0.0
        self.log = os.path.join(OUT_DIR, name + '.log')


def steps_of(args):
    # (the mirror's copy first, which every step that builds waits for)
    steps = [Step(name, cmd, where) for name, cmd, where in OWN if name == 'mirror']
    steps += [Step(name, cmd, 'wsl') for name, cmd in checks_of()]
    python = sys.executable if os.name == 'nt' else 'python3'
    for name, cmd, where in OWN:
        if name == 'mirror':
            continue
        if name == 'port-net':
            cmd = ['python3', 'tools/port_net.py', 'all', '--port-base', str(args.net_base)]
        elif name == 'port-gl-prove':
            if os.name == 'nt':
                cmd = [python, 'tools/port_gl_prove.py', '--quick', '--gpu', 'card']
            else:
                cmd, where = ['python3', 'tools/port_gl_prove.py', '--quick', '--gpu', 'llvmpipe'], 'wsl'
        elif name == 'port-net-windows':
            if os.name != 'nt':
                continue
            cmd = [python, 'tools/port_net_lobby.py', 'windows', '--port-base', str(args.net_base - WINDOWS_BELOW)]
        elif name == 'playtest':
            # --strict: no emulator or disc here is a failure, not a pass
            cmd = [python, 'tools/playtest.py', '--strict', '-j', str(args.jobs)]
            if args.changed:
                cmd += ['--changed', args.changed]
        else:
            cmd = [python if word is None else word for word in cmd]
        steps.append(Step(name, cmd, where))
    names = {s.name for s in steps}
    for step in steps:
        if step.name in ALONE:
            before = ALONE[:ALONE.index(step.name)]
            step.waits = [s.name for s in steps if s.name not in ALONE or s.name in before]
        elif step.where == 'wsl' and step.name not in IN_PLACE:
            step.waits = ['mirror'] + step.waits
        step.waits = [w for w in step.waits if w in names]
        if step.name in args.skip:
            step.state = 'skipped'
    return steps


def run_step(step):
    cmd = in_wsl(step.cmd, step.name not in IN_PLACE) if step.where == 'wsl' else step.cmd
    start = time.time()
    with open(step.log, 'wb') as log:
        log.write(('$ %s\n' % ' '.join(step.cmd)).encode())
        log.flush()
        code = subprocess.call(cmd, cwd=REPO, stdout=log, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL)
    step.seconds = time.time() - start
    return code


def tail(path, lines=25):
    with open(path, encoding='utf-8', errors='replace') as f:
        return f.read().splitlines()[-lines:]


def run_all(steps, say):
    """Runs the steps, each as soon as what it waits for has passed;
    after a failure starts none. Returns True if every step that was not
    skipped passed."""
    by_name = {s.name: s for s in steps}
    lock = threading.Condition()
    failed = []

    def worker(step):
        code = run_step(step)
        with lock:
            step.state = 'ok' if code == 0 else 'skipped' if code == SKIPPED else 'FAILED'
            step.by_itself = code == SKIPPED
            if step.state == 'FAILED':
                failed.append(step)
            lock.notify_all()
        say('%-17s %s (%ds)' % (step.name, step.state, step.seconds))
        if code != 0:
            say('\n'.join('    | ' + line for line in tail(step.log, 25 if code != SKIPPED else 3)))

    threads = []
    with lock:
        while True:
            if not failed:
                for step in steps:
                    if step.state != 'waiting':
                        continue
                    states = [by_name[w].state for w in step.waits]
                    if all(s in ('ok', 'skipped') for s in states):
                        step.state = 'running'
                        say('%-17s started' % step.name)
                        t = threading.Thread(target=worker, args=(step,))
                        t.start()
                        threads.append(t)
            if not any(s.state == 'running' for s in steps):
                break
            lock.wait()
    for t in threads:
        t.join()
    for step in steps:
        if step.state == 'waiting':
            step.state = 'not run'
    return not failed


def main():
    ap = argparse.ArgumentParser(description="The whole gate, its steps side by side where they can be.")
    ap.add_argument('--list', action='store_true', help='the steps and what each waits for, and stop')
    ap.add_argument('--jobs', '-j', type=int, default=4, help='play test runs at once (playtest.py -j; default 4)')
    ap.add_argument('--changed', metavar='REV', help='only the play tests what changed since REV reaches')
    ap.add_argument('--skip', action='append', default=[], metavar='STEP', help='a step not to run (again: more)')
    ap.add_argument('--net-base', type=int, default=net_base(),
                    help="port-net's first UDP port (default %d, from this checkout's path)" % net_base())
    ap.add_argument('--owner', action='store_true', help="then the owner's copy (tools/owner_copy.py)")
    ap.add_argument('--push', action='store_true', help='then git push')
    args = ap.parse_args()
    steps = steps_of(args)
    unknown = set(args.skip) - {s.name for s in steps}
    if unknown:
        ap.error('--skip: no step %s' % ', '.join(sorted(unknown)))
    if args.list:
        for step in steps:
            print('%-17s %-6s waits for %-28s %s' % (step.name, step.where, ', '.join(step.waits) or '-',
                                                    ' '.join(step.cmd)))
        return 0
    os.makedirs(OUT_DIR, exist_ok=True)
    printing = threading.Lock()

    def say(text):
        with printing:
            print(text, flush=True)

    start = time.time()
    say('gate: %d steps, logs in build/gate/' % len(steps))
    passed = run_all(steps, say)
    lines = ['', '  %-17s %-8s %s' % ('step', 'result', 'time')]
    lines += ['  %-17s %-8s %4ds%s' % (s.name, s.state, s.seconds, '  (by itself: it tested nothing here)'
                                      if s.by_itself else '') for s in steps]
    counts = dict((state, sum(1 for s in steps if s.state == state)) for state in ('ok', 'skipped'))
    lines.append('  %ds in all; %d ok, %d skipped' % (time.time() - start, counts['ok'], counts['skipped']))
    skipped = [s.name for s in steps if s.state == 'skipped']
    if passed and args.owner and skipped:
        # the owner's copy comes only from a gate that ran every step
        lines.append('  --owner: skipped, which the owner\'s gate needs: %s' % ', '.join(skipped))
        passed = False
    if passed and args.owner:
        code = subprocess.call([sys.executable, 'tools/owner_copy.py'], cwd=REPO)
        lines.append('  owner copy: %s' % ('ok' if code == 0 else 'FAILED'))
        passed = code == 0
    if passed and args.push:
        code = subprocess.call(['git', 'push'], cwd=REPO)
        lines.append('  push: %s' % ('ok' if code == 0 else 'FAILED'))
        passed = code == 0
    lines.append(('OK: the gate passes' + (', but %d steps tested nothing (skipped)' % len(skipped) if skipped else ''))
                 if passed else 'FAILED: see build/gate/<step>.log')
    say('\n'.join(lines))
    with open(os.path.join(OUT_DIR, 'summary.txt'), 'w', encoding='utf-8', newline='\n') as f:
        f.write('\n'.join(lines).lstrip('\n') + '\n')
    return 0 if passed else 1


if __name__ == '__main__':
    sys.exit(main())
