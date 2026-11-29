#!/usr/bin/env python3
"""A weapon's own bank of sounds for a mod (docs/MODS.md, "A mod's
weapon on the select screens", "Its own bank of sounds"): the VAB pack a mod's weapon names with `bank = KEY`, its
`sounds/KEY.se`, which the port loads in place of the fighter's bank of the
game's weapons' file (snd_LoadWeaponVabs, src/main/resource_weapon.c).

    python3 tools/weapon_bank.py list IMAGE.cue
    python3 tools/weapon_bank.py extract IMAGE.cue --kind 8 [--set 1] -o out.se
    python3 tools/weapon_bank.py retune in.se --notes -4 -o out.se
    python3 tools/weapon_bank.py check FILE.se

`list` says each of the game's weapon sound kinds (g_resource_weapon_sound_kinds,
src/main/fight_data.c: 16 of the first set, 8 of team battles' and
practice's): its bank's size, its samples and the note of each of its 16
sounds. `extract` writes a kind's bank, from the file of the pair of it
and itself (WEPaaaa, docs/formats/NDATA.md), as a file of its own: the
start of a bank of a mod's. `retune` moves every sound's note by so many
half tones (the key-on table's note, KEY_ON_NOTE in src/main/snd.c: lower
is deeper and longer, as the chip plays a sample slower). `check` says
whether a file is a bank the port takes (port_WeaponBankProblem,
src/port/weapons.c, whose rules are the same as here) and what is in it.

A bank is a VAB pack as docs/formats/SE.md has it: a head of four words
(the offsets of the sounds' table, the VH and the VB, and the VB's size),
the sounds' table (a word a sound: program, tone, note and fine tuning), the
VH (pBAV) and the VB. The fighter's weapon sounds are the table's first 16
(snd_data.c, `SND_VAB_WEAPON_1`); what stays in memory, the head, the table
and the VH, is 4,096 bytes at most (one or two programs), the samples 61,440
at most. tools/repack_vab.py takes one apart and puts it back together, to
change the samples themselves.

Nothing of the disc goes in a mod the program ships: a bank made from the
disc is made on the player's machine (tools/weapon_kanabo.py --sounds).
"""

import argparse
import os
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))

# the NDATA entries of the weapons' files (include/ndata.h) and the kinds
# of each set (include/resource.h)
NDATA_WEAPONS = (131, 268)
KINDS = (16, 8)
SOUNDS = 16
# the rooms (include/port_weapons.h)
KEPT_MAX = 0x1000
BODY_MAX = 0xF000
TAIL_MAX = 16
HEAD_BYTES = 16
VH_FIXED = 0x20 + 0x800 + 0x200
VH_PROGRAM = 0x200
# a key-on word (src/main/snd.c)
NOTE_SHIFT = 11
NOTE_MASK = 0x7F


def pair_index(kinds, lo, hi):
    """math_UnorderedPairIndex (resource_weapon.c)."""
    total = 0
    row = kinds
    for _ in range(lo):
        total += row
        row -= 1
    return total + hi - lo


def kind_bank(nd, weapon_set, kind):
    """The bank of a kind, from the file of the pair of it and itself:
    the file's last section is a table of its banks' offsets."""
    data = nd.read(NDATA_WEAPONS[weapon_set] + pair_index(KINDS[weapon_set], kind, kind))
    last = struct.unpack_from('<i', data, 0)[0]
    sounds = (struct.unpack_from('<i', data, 4 * (last - 1))[0] + 3) & ~3
    table = struct.unpack_from('<4i', data, sounds)
    if table[0] < 1:
        raise SystemExit('weapon_bank: kind %d of set %d has no bank' % (kind, weapon_set))
    pack = data[sounds + table[1]:sounds + table[2]]
    head = struct.unpack_from('<4I', pack, 0)
    return pack[:head[2] + head[3]]


def problem(pack):
    """What port_WeaponBankProblem says of the file: None, or why it is not
    a bank."""
    size = len(pack)
    if size < HEAD_BYTES:
        return "shorter than a bank's head"
    table, head, body, body_size = struct.unpack_from('<4I', pack, 0)
    if (table < HEAD_BYTES or table % 4 or head % 4 or body % 4 or
            head < table + SOUNDS * 4):
        return "its head's offsets are not a bank's"
    if body > KEPT_MAX or body > size or head + 0x14 > body:
        return "its sounds' table and VH are more than 4,096 bytes"
    if pack[head:head + 4] != b'pBAV':
        return 'no VH (pBAV) where its head says'
    programs = struct.unpack_from('<H', pack, head + 0x12)[0]
    if programs == 0 or head + VH_FIXED + programs * VH_PROGRAM > body:
        return 'its VH is not as long as its programs make it'
    if body_size == 0 or body_size > BODY_MAX:
        return 'its samples are more than 61,440 bytes, or none'
    if body + body_size > size or size > body + body_size + TAIL_MAX:
        return 'its samples are not the rest of the file'
    return None


def sounds_of(pack):
    """Each sound of the table: (program, tone, note, fine)."""
    table, head = struct.unpack_from('<2I', pack, 0)
    words = struct.unpack_from('<%dI' % ((head - table) // 4), pack, table)
    return [(w & 0x7F, (w >> 7) & 0xF, (w >> NOTE_SHIFT) & NOTE_MASK, (w >> 18) & 0x7F)
            for w in words]


def describe(pack):
    table, head, body, body_size = struct.unpack_from('<4I', pack, 0)
    programs, tones, samples = struct.unpack_from('<HHB', pack, head + 0x12)
    notes = ' '.join('%d' % note for _, _, note, _ in sounds_of(pack)[:SOUNDS])
    return ('%d bytes, %d kept, %d of samples (%d programs, %d tones, %d samples); notes %s'
            % (len(pack), body, body_size, programs, tones, samples, notes))


def retune(pack, notes):
    """Every sound's note moved by `notes` half tones."""
    out = bytearray(pack)
    table, head = struct.unpack_from('<2I', out, 0)
    for at in range(table, head, 4):
        word = struct.unpack_from('<I', out, at)[0]
        note = (word >> NOTE_SHIFT) & NOTE_MASK
        moved = note + notes
        if not 0 <= moved <= NOTE_MASK:
            raise SystemExit('weapon_bank: note %d moved by %d is not a note' % (note, notes))
        word = (word & ~(NOTE_MASK << NOTE_SHIFT)) | (moved << NOTE_SHIFT)
        struct.pack_into('<I', out, at, word)
    return bytes(out)


def disc(image):
    import fighter_export
    return fighter_export.Ndata(image)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    sub = ap.add_subparsers(dest='command', required=True)
    p = sub.add_parser('list', help="the game's weapon sound kinds and their banks")
    p.add_argument('image', help='the disc image (.cue or .bin)')
    p = sub.add_parser('extract', help="a kind's bank as a file")
    p.add_argument('image')
    p.add_argument('--kind', type=int, required=True)
    p.add_argument('--set', type=int, default=0, choices=(0, 1),
                   help="1: team battles' and practice's")
    p.add_argument('-o', '--out', required=True)
    p = sub.add_parser('retune', help="every sound's note moved")
    p.add_argument('file')
    p.add_argument('--notes', type=int, required=True, help='half tones, below 0 for deeper')
    p.add_argument('-o', '--out', required=True)
    p = sub.add_parser('check', help='whether a file is a bank the port takes')
    p.add_argument('file')
    args = ap.parse_args()

    if args.command == 'list':
        nd = disc(args.image)
        for weapon_set in (0, 1):
            for kind in range(KINDS[weapon_set]):
                print('set %d kind %2d: %s' % (weapon_set, kind,
                                              describe(kind_bank(nd, weapon_set, kind))))
        return 0
    if args.command == 'extract':
        if not 0 <= args.kind < KINDS[args.set]:
            ap.error('set %d has kinds 0 to %d' % (args.set, KINDS[args.set] - 1))
        pack = kind_bank(disc(args.image), args.set, args.kind)
    else:
        with open(args.file, 'rb') as f:
            pack = f.read()
        if args.command == 'retune':
            pack = retune(pack, args.notes)
    why = problem(pack)
    if args.command == 'check':
        print('weapon_bank: %s: %s' % (args.file, why or describe(pack)))
        return 1 if why else 0
    if why:
        raise SystemExit('weapon_bank: not a bank the port takes: %s' % why)
    os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
    with open(args.out, 'wb') as f:
        f.write(pack)
    print('weapon_bank: %s: %s' % (args.out, describe(pack)))
    return 0


if __name__ == '__main__':
    sys.exit(main())
