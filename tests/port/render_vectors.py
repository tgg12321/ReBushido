"""The renderer's C on the probe's cases: one number a routine.

The play test gte_model runs the renderer's listings, as the game links
them, on the emulator with the made-up meshes of
tests/play/probe/render_cases.h, and compares everything each left (the
ordering tables, the primitives, the mesh, the scratchpad, the cursors and
the GTE's registers) with what the port's C left. That needs the emulator,
so it is not among the checks. What is held here, on every push, is that
the C still makes of those cases what it made when the emulator last
agreed: the numbers of tests/port/agreed.txt, one for the 200 cases of
each routine, were written down then.

After a change to that C, to src/port/gte.c or to the cases: run the play
test (`wsl bash tools/build.sh playtest gte_model`); when it passes it
writes the new numbers into tests/port/agreed.txt itself
(tools/port_agreed.py), which is committed. They are never copied by
hand: a number the emulator did not agree to holds the C to nothing.
"""
import glob
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
import port_agreed  # noqa: E402  (tools/port_agreed.py)
CASES = os.path.join(HERE, '..', 'play', 'probe', 'render_cases.h')



def sources():
    """Sony's modules that have the port's C (the renderer calls their
    products of matrices), their two tables, and the port's GTE."""
    modules = []
    for path in sorted(glob.glob('src/main/psxsdk/libgte/*.c')):
        with open(path, encoding='utf-8') as f:
            if '#if RB_PORT' in f.read():
                modules.append(path)
    return modules + ['src/main/psxsdk/libgte/cstbl.c', 'src/main/psxsdk/libgte/sqrtbl.c', 'src/port/gte.c']


def names():
    """The routines in the order of the list: the handlers' table, then
    the others."""
    with open(CASES, encoding='utf-8') as f:
        text = f.read()
    emits = re.findall(r'^\s*X\((render_\w+),', text, re.M)
    others = re.findall(r'^\s*X\((\w+)\)', text, re.M)
    return emits + others


def agreed():
    """The numbers of tests/port/agreed.txt, by routine."""
    order = names()
    return {order[int(index)]: number for index, number in (line.split() for line in port_agreed.read('render_vectors'))}


def check(lines, checks):
    AGREED = agreed()
    order = names()
    seen = {}
    for line in lines:
        index, number = line.split()
        seen[order[int(index)]] = number
    checks.equal('the routines', sorted(seen), sorted(AGREED))
    for name in sorted(AGREED):
        if name in seen:
            checks.equal('the cases of %s' % name, seen[name], AGREED[name])
