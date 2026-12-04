#!/usr/bin/env python3
"""The gate's bench held to the last push, not to fixed numbers (BUILD.md,
"The bench against the last push"):

    python tools/bench_ab.py [REV] [--rounds N] [--case C ...] [--self]
                                   [--program EXE]

The owner's PC is never quiet (the owner plays while agents work), and
the bench's absolute limits (tools/port_bench.py, LIMITS, MET_LIMITS) are
over on a busy machine whatever the code. So the gate measures two
programs in the same run, turn about, on the same machine: REV's window
(the last push, `origin/main`, or the commit before it where this
checkout is it unchanged; written out and built once by
tools/bench_ref.py) and this checkout's (or --program's). Each case of
the budget (port_bench.BUDGET_CASES) is run by both, one after the
other, the order turned round each round and each case (ABBA...), for
--rounds rounds (3).

A load only ever adds time, so each side's measure is its least over its
runs, the nearest a busy machine comes to the program's own cost; and the
verdict is held only on the measures that stay put under the owner's
load (VERDICT: the medians of the step's thread, the window's thread and
the card, and the step's 95th centile). A measure fails where this
checkout's least over REV's is, all the cases together (the geometric
mean of their ratios), over twice its noise, or in one case over a gross
change and a floor in milliseconds; and the run fails where this
checkout has more than STALLS_MORE runs more than REV with a stall over
50 ms (port_bench's STALL_HARD_MS). The noise, --self, 2026-12-03, at 8
to 15% of the processors busy with the owner's game on the card: all the
cases together within 5% (the card 8%); one case within 17% (the card
22%, but training's card, which moved by 48% and is left out).

Stutter one can feel stays a failure (the owner's rule): on any
machine, a case's step_p99 or the paced run's missed refreshes grossly
over REV's in the same run (TAIL_GUARD, far past --self's spread); on a
quiet machine (every run under QUIET_BUSY per cent busy, nothing else of
ours running) the budget's met limits and stalls as port_bench.py
--budget --report-only held them, on the median of this checkout's
runs. Every run's numbers are kept in build/bench/ab-runs/.

Otherwise the tails (the 95th and 99th centiles, the worst blanks, the hitches, the
paced run's lag and missed refreshes, the first frame) move with the
machine's load by half again to six times on one program, and are
printed beside REV's, as is every absolute limit of the budget this
checkout's numbers are over, as warnings that fail nothing. --self
measures this checkout's program against itself, the noise the margins
are set from. Exit 0, 1 where worse, 3 where the bench could measure
nothing (no card, no build, no disc).
"""
import argparse
import glob
import json
import math
import os
import subprocess
import sys
import time

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(REPO, 'tools'))

import bench_ref  # noqa: E402
import port_bench  # noqa: E402

# The measures the verdict is held on: (the most this checkout's least may
# be over REV's, as a ratio, over all the cases together (their ratios'
# geometric mean); the most in any one case; the floor in ms under which
# one case's difference is never held). --self, 2026-12-03, at 8-15% of
# the processors busy with the owner's game on the card: all the cases
# together within 5% (the card 8%, with training's); one case within 17%
# (the card 22%, training's 48%). So all together hold a measure to twice
# its noise, and one case to a gross change alone.
VERDICT = {
    'step_p50': (1.10, 1.35, 0.30),
    'step_p95': (1.10, 1.35, 0.40),
    'cpu_p50': (1.10, 1.40, 0.40),
    'gpu_p50': (1.15, 1.45, 0.75),
}
# where a measure is left out of the verdict: training's card, which its
# window's pictures handed to the card make move with the card's other
# work (--self: by up to 48%)
NOT_HELD = {('ra1-training', 'gpu_p50'), ('ra1-training-guard', 'gpu_p50')}
# the runs with a stall over 50 ms, all the cases together, this checkout
# may have more of than REV (--self: one more)
STALLS_MORE = 2
# The tail guard on a loaded machine (the owner: stutter one can feel is
# a regression): a case's measure fails where this checkout's least is
# over REV's by this ratio and by the floor, far past --self's widest
# gap, so that only a gross stutter trips it: (ratio, floor).
TAIL_GUARD = {
    'step_p99': (1.60, 1.50),
    'missed_refreshes': (1.75, 10.0),
}
TAIL_GUARD_CASES = {'missed_refreshes': port_bench.PACED_CASES}
# On a quiet machine (every run under QUIET_BUSY per cent of the
# processors busy, nothing else of ours running) the budget's met limits
# and stalls are held as port_bench.py --budget --report-only held them,
# on the median of this checkout's runs.
QUIET_BUSY = 6.0
# the tails, said beside REV's and not held
SAID = ('cpu_p95', 'gpu_p95', 'settled_p99', 'worst', 'settled_worst', 'hitches', 'lag_shown_mean',
        'missed_refreshes', 'first_blank', 'dress_p95', 'light_p95')
STALL_KEY = 'settled_stalls'


def run_case(program, case, label):
    """One case measured with `program`: its numbers, or None (with the
    bench's exit code and what it said)."""
    cmd = [sys.executable, os.path.join(REPO, 'tools', 'port_bench.py'), '--program', program,
           '--label', label, '--case', case]
    out = subprocess.run(cmd, cwd=REPO, capture_output=True, text=True)
    if out.returncode != 0:
        return None, out.returncode, out.stdout[-1500:] + out.stderr[-1500:]
    # the newest of the label's (the commit's name in the folder's may
    # have moved on, a commit made while the bench ran)
    found = glob.glob(os.path.join(port_bench.cache_dir('*+' + label), 'results.json'))
    path = max(found, key=os.path.getmtime) if found else 'build/bench/*+%s/results.json' % label
    try:
        with open(path, encoding='utf-8') as f:
            return json.load(f)['cases'][case], 0, ''
    except (OSError, ValueError, KeyError):
        return None, 1, 'no numbers in %s' % path


def least(runs, case, key):
    values = [m[key] for m in runs[case] if isinstance(m.get(key), (int, float))]
    return min(values) if values else None


def median(runs, case, key):
    values = sorted(m[key] for m in runs[case] if isinstance(m.get(key), (int, float)))
    return values[len(values) // 2] if values else None


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('rev', nargs='?', default='origin/main')
    ap.add_argument('--rounds', type=int, default=3)
    ap.add_argument('--case', action='append')
    ap.add_argument('--self', action='store_true', help="this checkout's program against itself: the noise")
    ap.add_argument('--program', help="the candidate's window's build (this checkout's if not given)")
    args = ap.parse_args(argv[1:])
    cand = os.path.abspath(args.program) if args.program else port_bench.PROGRAM
    if not os.path.exists(cand):
        print("bench_ab: skipped: there is no window's Windows build (make port-sdl-windows)")
        return port_bench.SKIPPED
    if args.self:
        ref, ref_name = cand, 'itself'
    else:
        args.rev = bench_ref.reference(args.rev)
        folder = bench_ref.ensure(args.rev, ['windows'])
        if folder is None:
            print("bench_ab: FAILED: %s's window could not be built to be measured against" % args.rev)
            return 1
        ref = os.path.join(folder, bench_ref.TARGETS['windows'][1])
        ref_name = '%s (%s)' % (args.rev, os.path.basename(folder)[:9])
    cases = args.case or list(port_bench.BUDGET_CASES)
    print('bench_ab: %s against %s, %d rounds turn about, cases %s' % (
        os.path.relpath(cand, REPO), ref_name, args.rounds, ', '.join(cases)), flush=True)
    runs = {'ref': {c: [] for c in cases}, 'cand': {c: [] for c in cases}}
    for r in range(args.rounds):
        for n, case in enumerate(cases):
            # turned about by round and by case: ABBA, BAAB, ...
            order = ('ref', 'cand') if (r + n) % 2 == 0 else ('cand', 'ref')
            for side in order:
                numbers, code, said = run_case(ref if side == 'ref' else cand, case, 'ab-%s-%d' % (side, r))
                if numbers is None:
                    if code == port_bench.SKIPPED:
                        print('bench_ab: skipped: the bench measured nothing\n' + said)
                        return port_bench.SKIPPED
                    print('bench_ab: FAILED: %s of %s did not run (%s):\n%s' % (case, side, code, said))
                    return 1
                runs[side][case].append(numbers)
                busy = (numbers.get('load') or {}).get('busy')
                print('  round %d %-18s %-4s load %s' % (r + 1, case, side, '?' if busy is None else '%.0f%%' % busy),
                      flush=True)
    kept = os.path.join(port_bench.cache_dir('ab-runs'), time.strftime('%Y%m%d-%H%M%S') + '.json')
    os.makedirs(os.path.dirname(kept), exist_ok=True)
    with open(kept, 'w', encoding='utf-8', newline='\n') as f:
        json.dump({'ref': ref_name, 'cand': cand, 'runs': runs}, f, indent=1)
    print("bench_ab: every run's numbers in %s" % kept)
    worse = []
    print('bench_ab: held: the least of %d runs of each, this checkout against %s (ratio)' % (args.rounds,
                                                                                            ref_name))
    for key, (together, alone, floor) in VERDICT.items():
        ratios = []
        for case in cases:
            now, was = least(runs['cand'], case, key), least(runs['ref'], case, key)
            if now is None or was is None or not was or (case, key) in NOT_HELD:
                continue
            ratios.append(now / was)
            bad = now / was > alone and now - was > floor
            print('  %-18s %-9s %7.2f against %7.2f  x%.2f%s' % (case, key, now, was, now / was,
                                                                '  WORSE (over x%.2f)' % alone if bad else ''))
            if bad:
                worse.append('%s %s' % (case, key))
        if ratios:
            mean = math.exp(sum(math.log(r) for r in ratios) / len(ratios))
            bad = mean > together
            print('  %-18s %-9s x%.3f, all %d cases together (most x%.2f)%s' % (
                'ALL', key, mean, len(ratios), together, '  WORSE' if bad else ''))
            if bad:
                worse.append('%s, all the cases together' % key)
    mine = sum(1 for case in cases for m in runs['cand'][case] if m.get(STALL_KEY))
    theirs = sum(1 for case in cases for m in runs['ref'][case] if m.get(STALL_KEY))
    bad = mine > theirs + STALLS_MORE
    print('  runs with a stall over %.0f ms: %d, %s %d (most %d more)%s' % (
        port_bench.STALL_HARD_MS, mine, ref_name, theirs, STALLS_MORE, '  WORSE' if bad else ''))
    if bad:
        worse.append('stalls')
    print('bench_ab: the tail guard: a gross stutter against %s, a case at a time' % ref_name)
    for key, (ratio, floor) in TAIL_GUARD.items():
        for case in cases:
            if key in TAIL_GUARD_CASES and case not in TAIL_GUARD_CASES[key]:
                continue
            now, was = least(runs['cand'], case, key), least(runs['ref'], case, key)
            if now is None or was is None or not was:
                continue
            bad = now > was * ratio and now - was > floor
            print('  %-18s %-16s %7.2f against %7.2f  x%.2f (most x%.2f and %.1f more)%s' % (
                case, key, now, was, now / was, ratio, floor, '  WORSE' if bad else ''))
            if bad:
                worse.append('%s %s (stutter)' % (case, key))
    busy = [(m.get('load') or {}) for side in runs.values() for case in cases for m in side[case]]
    quiet = bool(busy) and all(b.get('busy') is not None and b['busy'] < QUIET_BUSY and not b.get('others')
                               for b in busy)
    most_busy = max((b.get('busy') or 0) for b in busy) if busy else 0
    if quiet:
        print('bench_ab: a quiet machine (every run under %.0f%% busy, at most %.1f%%): the met limits and the '
              "stalls held, on the median of this checkout's runs" % (QUIET_BUSY, most_busy))
        for case, key, most, what in port_bench.MET_LIMITS:
            value = median(runs['cand'], case, key)
            if value is None:
                continue
            bad = value > most * port_bench.MET_SLACK
            print('  %-18s %-16s %7.2f (at most %.2f, x%.2f slack)%s' % (case, key, value, most,
                                                                       port_bench.MET_SLACK,
                                                                       '  OVER' if bad else ''))
            if bad:
                worse.append('%s %s over its limit, on a quiet machine' % (case, key))
        for case, key, most, what in port_bench.HARD_LIMITS:
            value = median(runs['cand'], case, key)
            if value is None:
                continue
            bad = value > most
            print('  %-18s %-16s %7.0f (at most %d)%s' % (case, key, value, most, '  OVER' if bad else ''))
            if bad:
                worse.append('%s %s, on a quiet machine' % (case, key))
    else:
        print('bench_ab: a loaded machine (the busiest run %.1f%%, quiet under %.0f%%): the absolute limits '
              'are warnings' % (most_busy, QUIET_BUSY))
    print('bench_ab: said, not held (they move with the load): the least of each')
    for case in cases:
        line = []
        for key in SAID:
            now, was = least(runs['cand'], case, key), least(runs['ref'], case, key)
            if now is not None and was is not None and (now or was):
                line.append('%s %.2f/%.2f' % (key, now, was))
        if line:
            print('  %-18s %s' % (case, '  '.join(line)))
    limits = ([(c, k, m, w, 'target') for c, k, m, w in port_bench.LIMITS] +
              [(c, k, m, w, 'met') for c, k, m, w in port_bench.MET_LIMITS])
    over = [(c, k, least(runs['cand'], c, k), m, w, kind) for c, k, m, w, kind in limits
            if c in cases and least(runs['cand'], c, k) is not None and least(runs['cand'], c, k) > m]
    if over:
        print("bench_ab: the budget's absolute limits this checkout's least is over (warnings)")
        for case, key, value, most, what, kind in over:
            print('  WARNING %-18s %-16s %8.2f over %s %.2f: %s' % (case, key, value, kind, most, what))
    if worse:
        print('bench_ab: FAILED (against %s): %s' % (ref_name, ', '.join(worse)))
        return 1
    print('bench_ab: OK: nothing worse than %s past the noise' % ref_name)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
