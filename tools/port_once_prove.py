#!/usr/bin/env python3
"""Proves the frame on show drawn once (docs/PORT.md, "The frame on show
drawn once"): with each frame's own picture set aside as it comes and
drawn again from what was written down of it where it is shown, every
picture is the one drawn before, pixel for pixel.

    python tools/port_once_prove.py [--gpu card|llvmpipe]
            [--plans port_game,port_other_fight] [--scale 2] [--every 7]
            [--cases plain,dressed,phases] [--mods FOLDER] [--out build/once]
            [--keep] [--reuse]

For each play test's plan and each case it runs build/port-gl/rebushido-gl
twice, as it is and with --gl-once, writing the picture on show every
`--every` blanks, and holds the two runs' pictures to each other byte for
byte (the program's PNGs are written alike for the same pixels), and the
two traces line for line. The cases:

  - plain: the provers' settings (the stage's mesh, the game's shadows);
  - dressed: the stage's dressing, its lights and the fight's, the sky,
    shadows cast from the fighters' models with the sun's maps, the
    reflections, from the mods in `--mods` (the main checkout's `mods/`
    where it is there; the case is left out where there are none);
  - phases: plain, with every frame drawn as five pictures between frames
    (--gl-tween 5) and the strip of them kept, every one of which is held
    to its fellow too.

Only the pictures that differ are kept (`--keep` keeps all: some 10 GB a
plan). A run's log says how many frames' own pictures were set aside, how many
were drawn again and how many could not be (`lost`, which must be 0).
No emulator is started and no window is opened. Exits 1 where a picture,
a trace or a count is not as it must be.
"""
import argparse
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))

import port_gl_prove as gl  # noqa: E402
import port_png  # noqa: E402

PLANS = ['port_game', 'port_other_fight']
CASES = ['plain', 'dressed', 'phases']
MAIN_MODS = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(ROOT))), 'mods')
# the strip of the phases' case: well into the fight, as port_fps_prove's
STRIP_AT = 3000
STRIP_BLANKS = 12


def default_mods():
    """The mods to dress the stage with: this tree's `mods/`, or the main
    checkout's from a worktree of it."""
    for folder in (os.path.join(ROOT, 'mods'), MAIN_MODS):
        if os.path.isdir(os.path.join(folder, 'dressing')):
            return folder
    return None


def case_options(case, mods, scale, every):
    """The program's options for a case, beside the plan's."""
    options = ['--graphics', 'remastered', '--gl-scale', str(scale), '--gl-every', str(every)]
    if case == 'dressed':
        options += ['--mods', mods, '--dressing', 'on', '--sky', 'night', '--stage-lights', 'on',
                    '--effect-lights', 'on', '--lights', 'on', '--shadows', 'cast',
                    '--fighter-models', os.path.join(mods, 'fighters', 'models')]
    if case == 'phases':
        options += ['--gl-tween', '5', '--gl-strip', '%d,%d' % (STRIP_AT, STRIP_BLANKS)]
    return options


def once_of(log):
    """The run's count of frames set aside, drawn again and lost."""
    with open(log, encoding='utf-8', errors='replace') as f:
        for line in f:
            m = re.search(r'gl run once aside (\d+) own (\d+) lost (\d+)', line)
            if m:
                return {'aside': int(m.group(1)), 'own': int(m.group(2)), 'lost': int(m.group(3))}
    return None


def trace_of(log):
    """The game's own trace lines of a run (gl.trace_of's)."""
    return gl.trace_of(log)


def compare(one, two):
    """The two folders' PNGs held to each other: (pictures, the same, a
    list of (name, pixels apart, the most a channel is apart) of the
    others, names one of them has and the other not)."""
    names = sorted(n for n in os.listdir(one) if n.endswith('.png'))
    others = set(n for n in os.listdir(two) if n.endswith('.png'))
    same = 0
    apart = []
    for name in names:
        if name not in others:
            continue
        with open(os.path.join(one, name), 'rb') as f:
            a = f.read()
        with open(os.path.join(two, name), 'rb') as f:
            b = f.read()
        if a == b:
            same += 1
            continue
        wa, ha, pa = port_png.read_png(os.path.join(one, name))
        wb, hb, pb = port_png.read_png(os.path.join(two, name))
        if (wa, ha) != (wb, hb):
            apart.append((name, -1, -1))
            continue
        pixels = 0
        most = 0
        for i in range(0, len(pa), 3):
            d = max(abs(pa[i] - pb[i]), abs(pa[i + 1] - pb[i + 1]), abs(pa[i + 2] - pb[i + 2]))
            if d:
                pixels += 1
                most = max(most, d)
        apart.append((name, pixels, most))
    missing = sorted(set(names) ^ others)
    return len(names), same, apart, missing


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('--image', default='Bushido Blade 2 (USA).cue')
    parser.add_argument('--gpu', choices=('card', 'llvmpipe'),
                        default='card' if os.name == 'nt' else 'llvmpipe')
    parser.add_argument('--plans', default=','.join(PLANS))
    parser.add_argument('--cases', default=','.join(CASES))
    parser.add_argument('--scale', type=int, default=2)
    parser.add_argument('--every', type=int, default=7)
    parser.add_argument('--mods', default=None)
    parser.add_argument('--out', default=os.path.join('build', 'once'))
    parser.add_argument('--control', action='store_true',
                        help='both runs as they are, without --gl-once: how far two runs of '
                             'the same program are apart by themselves')
    parser.add_argument('--keep', action='store_true',
                        help='keep every picture and snapshot, not only the pictures that differ')
    parser.add_argument('--reuse', action='store_true',
                        help="hold the runs already made (with --keep), run nothing")
    args = parser.parse_args()
    os.chdir(ROOT)
    why = gl.missing_program(args.gpu)
    if why is not None:
        print('port-once: %s' % why)
        return 1
    if not os.path.isfile(args.image):
        print('port-once: no %s: --image names your own image of the disc' % args.image)
        return 1
    program = gl.use_gpu(args.gpu)
    mods = args.mods or default_mods()
    cases = args.cases.split(',')
    if 'dressed' in cases and mods is None:
        print('port-once: no mods with a dressing: the dressed case is left out')
        cases.remove('dressed')
    failed = False
    rows = []
    for name in args.plans.split(','):
        for case in cases:
            folder = os.path.join(args.out, name, case)
            os.makedirs(folder, exist_ok=True)
            plan = gl.write_plan(name, os.path.join(folder, 'plan.txt'))
            runs = {}
            for which in ('as-it-was', 'once'):
                shots = os.path.join(folder, which)
                os.makedirs(shots, exist_ok=True)
                log = os.path.join(folder, which + '.log')
                if not args.reuse:
                    for old in os.listdir(shots):
                        if old.endswith('.png'):
                            os.remove(os.path.join(shots, old))
                    command = [gl.command(program), '--image', args.image, '--plan', plan,
                               '--out', shots, '--gl-shots', shots, '--trace']
                    command += case_options(case, mods, args.scale, args.every)
                    if which == 'once' and not args.control:
                        command.append('--gl-once')
                    print('%s, %s: %s' % (name, case, which))
                    gl.run(command, log, quiet=True)
                runs[which] = log
            pictures, same, apart, missing = compare(os.path.join(folder, 'as-it-was'),
                                                     os.path.join(folder, 'once'))
            traces_same = trace_of(runs['as-it-was']) == trace_of(runs['once'])
            if not args.keep:
                # a run's pictures come to gigabytes: only the pairs that
                # differ are kept, to be looked at
                keep = set(picture for picture, _, _ in apart)
                for which in ('as-it-was', 'once'):
                    shots = os.path.join(folder, which)
                    for old in os.listdir(shots):
                        if old not in keep and os.path.isfile(os.path.join(shots, old)):
                            os.remove(os.path.join(shots, old))
            counts = once_of(runs['once'] + '.err')
            ok = (pictures > 0 and not apart and not missing and traces_same and
                  (args.control or (counts is not None and counts['lost'] == 0 and counts['aside'] > 0)))
            failed = failed or not ok
            rows.append((name, case, pictures, same, apart, missing, traces_same, counts, ok))
    print()
    print('%-18s %-8s %9s %9s %6s %s' % ('plan', 'case', 'pictures', 'the same', 'trace', 'set aside / drawn again / lost'))
    for name, case, pictures, same, apart, missing, traces_same, counts, ok in rows:
        print('%-18s %-8s %9d %9d %6s %s%s'
              % (name, case, pictures, same, 'same' if traces_same else 'APART',
                 '%d / %d / %d' % (counts['aside'], counts['own'], counts['lost']) if counts else 'no count',
                 '' if ok else '   FAILS'))
        for picture, pixels, most in apart[:10]:
            print('    %s: %s' % (picture, 'another size' if pixels < 0
                                   else '%d pixels apart, by %d levels at most' % (pixels, most)))
        if len(apart) > 10:
            print('    ... and %d more' % (len(apart) - 10))
        if missing:
            print('    in one run and not the other: %s' % ', '.join(missing[:10]))
    print('port-once: %s' % ('FAILS' if failed else 'OK'))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
