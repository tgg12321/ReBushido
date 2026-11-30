#!/usr/bin/env python3
"""The numbers the emulator agreed to: tests/port/agreed.txt.

The host tests tests/port/{gte,asm,render}_vectors hold the port's GTE and
the C beside the assembly to one number for each operation's or routine's
cases. Those numbers are only worth something where the play test
gte_model has run the same cases on the emulator and found the port's C
the same; so they are written by that run alone, never copied by hand:

    python3 tools/port_agreed.py numbers HOST_DIR   (make gte-probe) what
        the host tests make now, beside build/probe/expected.h, the
        table the probe is compiled with, and that table's sum
    python3 tools/port_agreed.py take                (tools/playtest.py,
        when gte_model passes) those numbers into tests/port/agreed.txt,
        if the probe the run used was built from that very table

A change to src/port/gte.c, to the cases or to the C beside the assembly
that changes what it makes fails the host tests until gte_model has run
and passed (`wsl bash tools/build.sh playtest gte_model`); then commit
tests/port/agreed.txt.
"""
import hashlib
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
AGREED = os.path.join(ROOT, 'tests', 'port', 'agreed.txt')
NUMBERS = os.path.join(ROOT, 'build', 'probe', 'numbers.txt')
EXPECTED = os.path.join(ROOT, 'build', 'probe', 'expected.h')
PROBE = os.path.join(ROOT, 'build', 'play', 'GteProbe.exe')
TESTS = ['gte_vectors', 'asm_vectors', 'render_vectors']
HEAD = ('# The numbers the play test gte_model found the emulator agreeing to\n'
        '# (tools/port_agreed.py): written by that test as it passes, never by hand.\n')


def sum_of(path):
    with open(path, 'rb') as f:
        return hashlib.sha1(f.read()).hexdigest()


def write_numbers(host):
    """What each host test prints, under its name, and the table's sum."""
    out = ['expected %s\n' % sum_of(EXPECTED)]
    for test in TESTS:
        proc = subprocess.run([os.path.join(host, test)], capture_output=True, check=False)
        lines = proc.stdout.decode('utf-8', 'replace').splitlines()
        out.append('[%s]\n' % test)
        out += ['%s\n' % line for line in lines if line and not line.startswith(('checks ', 'FAIL '))]
    with open(NUMBERS, 'w', encoding='utf-8', newline='\n') as f:
        f.writelines(out)
    return 0


def take():
    """build/probe/numbers.txt into tests/port/agreed.txt, if the probe was
    built from the table they were written beside."""
    if not os.path.exists(NUMBERS) or not os.path.exists(EXPECTED) or not os.path.exists(PROBE):
        print('port_agreed: no numbers of the probe\'s build (make gte-probe)')
        return 1
    with open(NUMBERS, encoding='utf-8') as f:
        lines = f.read().splitlines()
    if not lines or lines[0] != 'expected %s' % sum_of(EXPECTED):
        print('port_agreed: build/probe/numbers.txt is not of the table the probe has: not taken')
        return 1
    if os.path.getmtime(PROBE) < os.path.getmtime(EXPECTED):
        print('port_agreed: the probe is older than its table: not taken')
        return 1
    text = HEAD + ''.join('%s\n' % line for line in lines[1:])
    old = open(AGREED, encoding='utf-8').read() if os.path.exists(AGREED) else ''
    if old == text:
        return 0
    with open(AGREED, 'w', encoding='utf-8', newline='\n') as f:
        f.write(text)
    print('port_agreed: the emulator agreed to new numbers: tests/port/agreed.txt written; commit it')
    return 0


def read(test):
    """The lines agreed for one host test."""
    lines = []
    section = None
    with open(AGREED, encoding='utf-8') as f:
        for line in f.read().splitlines():
            if not line or line.startswith('#'):
                continue
            if line.startswith('[') and line.endswith(']'):
                section = line[1:-1]
            elif section == test:
                lines.append(line)
    return lines


def main():
    if len(sys.argv) == 3 and sys.argv[1] == 'numbers':
        return write_numbers(sys.argv[2])
    if len(sys.argv) == 2 and sys.argv[1] == 'take':
        return take()
    print(__doc__)
    return 2


if __name__ == '__main__':
    sys.exit(main())
