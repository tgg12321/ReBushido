"""The port's GTE on the probe's cases: one number an operation.

The play test gte_model runs the same cases (tests/play/probe/cases.h) on
the emulator's GTE and compares every case's registers with the model's.
That needs the emulator, so it is not among the checks. What is held here,
on every push, is that the model still makes of those cases what it made
when the emulator last agreed: the numbers of tests/port/agreed.txt, one
for the 2,000 cases of each instruction word, were written down then.

After a change to src/port/gte.c or to the cases: run the play
test (`wsl bash tools/build.sh playtest gte_model`); when it passes it
writes the new numbers into tests/port/agreed.txt itself
(tools/port_agreed.py), which is committed. They are never copied by
hand: a number the emulator did not agree to holds the C to nothing.
"""



import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'tools'))
import port_agreed  # noqa: E402  (tools/port_agreed.py)


def agreed():
    """The numbers of tests/port/agreed.txt, by instruction word."""
    return dict(line.split() for line in port_agreed.read('gte_vectors'))


def check(lines, checks):
    AGREED = agreed()
    seen = {}
    for line in lines:
        word, number = line.split()
        seen[word] = number
    checks.equal('the operations', sorted(seen), sorted(AGREED))
    for word in sorted(AGREED):
        if word in seen:
            checks.equal('the cases of %s' % word, seen[word], AGREED[word])
