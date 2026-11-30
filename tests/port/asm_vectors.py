"""The C beside the assembly on the probe's cases: one number a routine.

The play test gte_model calls the routines themselves, the listings of
asm/funcs/ as the game links them, on the emulator with the cases of
tests/play/probe/routines.h, and compares what each wrote and the GTE's
registers after it with what the port's C wrote. That needs the emulator,
so it is not among the checks. What is held here, on every push, is that
the C still makes of those cases what it made when the emulator last
agreed: the numbers of tests/port/agreed.txt, one for the 500 cases of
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
ROUTINES = os.path.join(HERE, '..', 'play', 'probe', 'routines.h')



def sources():
    """Sony's modules that have the port's C (each compiled apart, as the
    library's modules are), their two tables, and the port's GTE."""
    modules = []
    for path in sorted(glob.glob('src/main/psxsdk/libgte/*.c')):
        with open(path, encoding='utf-8') as f:
            if '#if RB_PORT' in f.read():
                modules.append(path)
    return modules + ['src/main/psxsdk/libgte/cstbl.c', 'src/main/psxsdk/libgte/sqrtbl.c', 'src/port/gte.c']


def names():
    with open(ROUTINES, encoding='utf-8') as f:
        return re.findall(r'^\s*X\((\w+)\)', f.read(), re.M)


def agreed():
    """The numbers of tests/port/agreed.txt, by routine."""
    order = names()
    return {order[int(index)]: number for index, number in (line.split() for line in port_agreed.read('asm_vectors'))}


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
