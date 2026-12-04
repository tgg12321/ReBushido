#!/usr/bin/env python3
"""The gate's processor budget held to the last push, not to fixed numbers
(BUILD.md, "The bench against the last push"):

    python3 tools/budget_ab.py [REV] [--rounds N] [--self] [--program PROGRAM]

tools/port_budget.py's checks are milliseconds of a fight frame of the
Linux window on Mesa, three runs side by side; on the owner's busy PC
their times move with the machine's load whatever the code. So the gate
runs the budget for two programs, turn about (ABBA...): REV's (the last
push, `origin/main`: built once and kept by tools/bench_ref.py) and this
checkout's, three rounds. A time check fails only where the mean of
this checkout's runs is over REV's by more than the noise: AB_SHARE of
REV's value or AB_MS, whichever is more, or AB_RATIO for the ratios
(--self, 2026-12-03, on the loaded machine: the means within 0.5 ms and
0.01, the single runs of `run_ahead 1 over 0` from 0.92 to 2.30 ms,
over the fixed limit of 2.0 on one program). The counts (the cloth kept
out a frame, the colour tables sent), which the load does not move, are
held to their limits as before. The absolute
limits of the time checks are printed as warnings.

In WSL (as the gate runs port-budget). Exit 0, 1 where worse or a count
over its limit, 3 where the budget could measure nothing.
"""
import argparse
import json
import os
import statistics
import subprocess
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(REPO, 'tools'))

import bench_ref  # noqa: E402
import port_budget  # noqa: E402

# the margins over REV's mean a time check's mean may go: about twice the
# --self gap of the means on the loaded machine (0.5 ms; 0.01 for the
# ratio; BUILD.md, "The bench against the last push")
AB_SHARE = 0.20
AB_MS = 1.0
AB_RATIO = 0.10


def run(program, out):
    """The budget of `program`: its checks, or None."""
    cmd = [sys.executable, os.path.join(REPO, 'tools', 'port_budget.py'), '--program', program, '--json', out]
    done = subprocess.run(cmd, cwd=REPO, capture_output=True, text=True)
    if done.returncode == port_budget.SKIPPED:
        return 'skipped', done.stdout
    try:
        with open(out, encoding='utf-8') as f:
            return json.load(f)['checks'], done.stdout
    except (OSError, ValueError, KeyError):
        return None, done.stdout + done.stderr


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('rev', nargs='?', default='origin/main')
    ap.add_argument('--rounds', type=int, default=3)
    ap.add_argument('--self', action='store_true', help="this checkout's program against itself: the noise")
    ap.add_argument('--program', help="the candidate's window's Linux build (this checkout's if not given)")
    args = ap.parse_args(argv[1:])
    cand = os.path.abspath(args.program) if args.program else os.path.join(REPO, port_budget.PROGRAM)
    if not os.path.exists(cand):
        print("budget_ab: skipped: there is no window's Linux build (make port-sdl)")
        return port_budget.SKIPPED
    if args.self:
        ref, ref_name = cand, 'itself'
    else:
        args.rev = bench_ref.reference(args.rev)
        folder = bench_ref.ensure(args.rev, ['linux'])
        if folder is None:
            print("budget_ab: FAILED: %s's window could not be built to be measured against" % args.rev)
            return 1
        ref = os.path.join(folder, bench_ref.TARGETS['linux'][1])
        ref_name = '%s (%s)' % (args.rev, os.path.basename(folder)[:9])
    print('budget_ab: %s against %s, %d rounds turn about' % (os.path.relpath(cand, REPO), ref_name, args.rounds),
          flush=True)
    os.makedirs(os.path.join(REPO, port_budget.OUT_DIR), exist_ok=True)
    runs = {'ref': [], 'cand': []}
    for r in range(args.rounds):
        for side in (('ref', 'cand') if r % 2 == 0 else ('cand', 'ref')):
            out = os.path.join(REPO, port_budget.OUT_DIR, 'ab-%s-%d.json' % (side, r))
            checks, said = run(ref if side == 'ref' else cand, out)
            if checks == 'skipped':
                print('budget_ab: skipped: the budget measured nothing\n' + said)
                return port_budget.SKIPPED
            if checks is None:
                print('budget_ab: FAILED: the budget of %s did not run:\n%s' % (side, said[-2000:]))
                return 1
            runs[side].append(checks)
            print('  round %d %-4s %s' % (r + 1, side, ', '.join('%.2f' % c['value'] for c in checks)), flush=True)
    failed = []
    print('budget_ab: each check, the mean of %d runs of each' % args.rounds)
    for n, first in enumerate(runs['cand'][0]):
        mine = statistics.mean(run_[n]['value'] for run_ in runs['cand'])
        theirs = statistics.mean(run_[n]['value'] for run_ in runs['ref'])
        what, most, unit = first['what'], first['most'], first['unit']
        if first['timing']:
            room = max(AB_SHARE * abs(theirs), AB_MS) if unit == 'ms' else AB_RATIO
            bad = mine > theirs + room
            print('  %-66s %8.2f%s against %.2f (room %.2f)%s' % (what, mine, unit, theirs, room,
                                                                   '  WORSE' if bad else ''))
            if mine > most:
                print('  %-66s WARNING: over its limit %.2f (the machine\'s load decides it as much as the code)'
                      % ('', most))
        else:
            bad = max(run_[n]['value'] for run_ in runs['cand']) > most
            print('  %-66s %8.2f%s (at most %.2f)%s' % (what, mine, unit, most, '  FAILED' if bad else ''))
        if bad:
            failed.append(what)
    if failed:
        print('budget_ab: FAILED: %s' % '; '.join(failed))
        return 1
    print('budget_ab: OK: nothing worse than %s past the noise, the counts within their limits' % ref_name)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
