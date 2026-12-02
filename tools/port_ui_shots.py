#!/usr/bin/env python3
"""The window's interface shot at the six window sizes of docs/UI.md, for
the eye and for its boxes (docs/UI.md, "The plan").

    python tools/port_ui_shots.py SCENARIO[,SCENARIO...] [--sizes 1280x720,...]
                                  [--out DIR] [--sheet] [--against DIR]
                                  [--program DIR] [--no-boxes]
    python tools/port_ui_shots.py --list

Each scenario at each size is a run of the Windows window build
(build/port-sdl/windows/rebushido.exe, `wsl bash tools/build.sh
port-sdl-windows`) on the card with a window never shown (--hidden),
holding tools/card_lock.py as a prover does: one picture of it
(--shot-at, F12's PNG) and the frames and elements of that picture
(--ui-boxes), kept in DIR (build/ui-shots/ as built in) as
NAME_SIZE.png and NAME_SIZE.boxes.

Every run's boxes are held to the layout: each element inside the window
and inside the frame it says it is laid in, none of no size, and the frames
nested (console, safe and hud inside the picture; page inside the window).
--against DIR holds each picture to the one of the same name in DIR, pixel
for pixel, and says how many differ: chunk 1 of the plan moves nothing,
so its pictures are a run of main's. --sheet writes a contact sheet per
scenario, the sizes side by side with the frames drawn over them (red the
console, green the hud, blue the page). --program DIR runs the
rebushido.exe built in DIR instead (a checkout of main's, for --against),
and --no-boxes asks no boxes of it (a build from before --ui-boxes).
Exits 1 where a box or a picture is not as it must be.
"""
import argparse
import glob
import os
import shutil
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))

BUILT = os.path.join(ROOT, 'build', 'port-sdl', 'windows')
SIZES = ['1280x720', '1920x1080', '2560x1440', '3440x1440', '1280x1024', '640x480']
OUT = os.path.join(ROOT, 'build', 'ui-shots')
CUE = os.path.join(ROOT, 'Bushido Blade 2 (USA).cue')
MODS = os.path.join(ROOT, 'mods')

CFG = '''fullscreen = off
updates = off
fps = off
net_listen = local
net_portmap = off
net_lobby = 127.0.0.1:9
unlock_all = on
disc_mods = off
'''

FIGHT = ['--fight', 'tatara-shrine', 'kannuki', 'mikado:nodachi']
MENU = FIGHT + ['--match', 'stock:3', '--escape-at', '700', '--menu-at', '800']

# name: (the run's words, the blank shot, more of rebushido.cfg)
SCENARIOS = {
    'fight_stock': (FIGHT + ['--match', 'stock:3'], 900, ''),
    'fight_plain': (FIGHT, 900, ''),
    'fight_4x3': (FIGHT + ['--match', 'stock:3', '--aspect', '4:3'], 900, ''),
    'fight_original': (FIGHT + ['--match', 'stock:3', '--graphics', 'original'], 900, ''),
    'fight_crew': (FIGHT + ['--match', 'crew:3'], 900, ''),
    'duo': (FIGHT + ['--teams', 'cpu', '--partners', 'tatsumi:nodachi', 'utsusemi:yari'], 900, ''),
    'pause': (FIGHT + ['--match', 'stock:3', '--escape-at', '800'], 900, ''),
    'menu_over_pause': (FIGHT + ['--match', 'stock:3', '--escape-at', '700', '--menu-at', '800'], 880, ''),
    # a fight of training with the input display (docs/UI.md, 7.4): the
    # bench's plan (tools/port_bench.py, ra1-training) through ReBushido's
    # menus; its blank is the plan's end (TRAINING)
    'training': (['--menu', 'rebushido'], 0, 'training_inputs = on\n'),
    # the score card after a fight of CPUs (docs/UI.md, 7.3)
    'card': (FIGHT + ['--match', 'stock:3', '--fight-cpu'], 6000, ''),
    # a Crew match's card between its fights
    'card_crew': (FIGHT + ['--match', 'crew:3', '--fight-cpu'], 4420, ''),
    # a versus match's result: Rematch, Character select, Main menu
    'result': (FIGHT + ['--match', 'stock:1', '--fight-cpu'], 4420, ''),
    'duo_hud': (FIGHT + ['--match', 'stock:2', '--teams', 'cpu', '--partners', 'tatsumi:nodachi',
                         'utsusemi:yari'], 900, ''),
    # every piece of the one look over a fight (docs/UI.md, chunk 2)
    'test_page': (FIGHT + ['--ui-test-page'], 600, ''),
    'test_page_ps': (FIGHT + ['--ui-test-page'], 600, 'prompts = playstation\n'),
    # two notices over a fight (docs/UI.md, 7.8, ui_toast.c)
    'toasts': (FIGHT + ['--match', 'stock:3', '--toast-at', '560'], 600, ''),
    # the settings menu over the pause (docs/UI.md, 7.6), its presses
    # (--menu-keys) and a wait past the picture, as the words' end closes it
    'settings': (MENU + ['--menu-keys', 'wait:200'], 880, ''),
    'settings_group': (MENU + ['--menu-keys', 'wait:4,down,accept,wait:4,down,wait:200'], 880, ''),
    'settings_preview': (MENU + ['--menu-keys', 'wait:4,down,down,accept,wait:200'], 880, ''),
    'settings_buttons': (MENU + ['--menu-keys', 'wait:4,down,down,down,accept,up,up,accept,wait:4,down,wait:200'],
                         880, ''),
    'settings_replays': (MENU + ['--menu-keys', 'wait:4,up,up,up,up,up,up,accept,wait:200'], 880, ''),
    'settings_stats': (MENU + ['--menu-keys', 'wait:4,up,up,up,up,up,accept,wait:200'], 880, ''),
    # ... opened by Options on ReBushido's main menu, which the game draws
    # under it: a plan to the top page and Options, the page's picture
    # its own (--menu-shots); its blank the run's length
    'settings_top': (['--menu', 'rebushido', '--menu-keys', 'wait:40,shot,wait:60'], 1500, ''),
    # the online pages over the main menu (Multiplayer, Online Play), the
    # first page and the rooms' list (docs/UI.md, 7.7)
    'online': (['--menu', 'rebushido', '--online-keys', 'wait:40,shot,wait:60'], 1500, ''),
    'online_rooms': (['--menu', 'rebushido', '--online-keys', 'wait:40,down,accept,wait:60,shot,wait:60'], 1500,
                     ''),
    # the keyboard of a name (Host a room, Room's name)
    'online_keyboard': (['--menu', 'rebushido', '--online-keys',
                         'wait:40,down,accept,wait:30,accept,wait:30,shot,wait:30'], 1500, ''),
    'settings_ps': (MENU + ['--menu-keys', 'wait:4,down,accept,wait:200'], 880, 'prompts = playstation\n'),
    # the software GPU's picture, the same run after run: what --against
    # holds a change that is to move nothing to
    'menu_original': (FIGHT + ['--match', 'stock:3', '--graphics', 'original', '--escape-at', '700',
                               '--menu-at', '800'], 880, ''),
    'duo_original': (FIGHT + ['--teams', 'cpu', '--partners', 'tatsumi:nodachi', 'utsusemi:yari', '--graphics',
                              'original'], 900, ''),
}

# ReBushido's top page: down to Multiplayer, down to Options, Options
TOP_OPTIONS = ['menu+60 DOWN', 'menu+80 DOWN', 'menu+100 CROSS']
# ... down to Multiplayer, Multiplayer, down to Online Play, Online Play
TOP_ONLINE = ['menu+60 DOWN', 'menu+100 CROSS', 'menu+140 DOWN', 'menu+180 CROSS']

# the bench's case whose plan the training scenario plays, and how many
# blanks before its end the picture is taken
TRAINING = 'ra1-training'
TRAINING_BEFORE_END = 60

# frame: the frame it must lie in
NESTED = {'console': 'picture', 'safe': 'picture', 'hud': 'picture', 'picture': 'window', 'page': 'window'}


def read_boxes(path):
    """({frame: (x, y, w, h)}, [(name, frame, anchor, (x, y, w, h))]) of
    a --ui-boxes file."""
    frames, boxes = {}, []
    with open(path, encoding='utf-8') as f:
        for line in f:
            words = line.split()
            if words and words[0] == 'frame':
                frames[words[1]] = tuple(int(v) for v in words[2:6])
            elif words and words[0] == 'box':
                boxes.append((words[1], words[2], words[3], tuple(int(v) for v in words[4:8])))
    return frames, boxes


def inside(inner, outer):
    x, y, w, h = inner
    ox, oy, ow, oh = outer
    return x >= ox and y >= oy and x + w <= ox + ow and y + h <= oy + oh


def check_boxes(path):
    """What is wrong with a run's boxes: a list of sentences."""
    frames, boxes = read_boxes(path)
    problems = []
    for name in ('window', 'picture', 'console', 'safe', 'hud', 'page'):
        if name not in frames:
            problems.append('no %s frame' % name)
    for name, parent in NESTED.items():
        if name in frames and parent in frames and not inside(frames[name], frames[parent]):
            problems.append('the %s frame %s is not inside the %s frame %s' % (name, frames[name], parent,
                                                                              frames[parent]))
    for name, frame, anchor, box in boxes:
        if box[2] <= 0 or box[3] <= 0:
            problems.append('%s has no size: %s' % (name, box))
        elif frame not in frames:
            problems.append('%s is in a frame not written, %s' % (name, frame))
        elif not inside(box, frames['window']):
            problems.append('%s %s is outside the window' % (name, box))
        elif not inside(box, frames[frame]):
            problems.append('%s %s is outside its %s frame %s (%s)' % (name, box, frame, frames[frame], anchor))
    return problems


def run(name, size, out, bin_dir, with_boxes=True):
    """One picture of a scenario at a size: (PNG or None, boxes or None)."""
    words, shot, extra = SCENARIOS[name]
    folder = os.path.join(out, 'runs', '%s_%s' % (name, size))
    os.makedirs(folder, exist_ok=True)
    if name == 'training':
        import port_bench
        port_bench.PROGRAM = os.path.join(bin_dir, 'rebushido.exe')
        plan = os.path.join(folder, 'plan.txt')
        port_bench.write_plan(plan, case=TRAINING)
        shot = port_bench.frames_of(TRAINING) - TRAINING_BEFORE_END
        words = ['--plan', plan, '--out', folder] + words
    menu_shots = None
    if name in ('settings_top', 'online', 'online_rooms', 'online_keyboard'):
        import port_menus_test
        menu_shots = os.path.join(folder, 'menu-shots')
        shutil.rmtree(menu_shots, ignore_errors=True)
        plan = port_menus_test.write_plan(os.path.join(bin_dir, 'rebushido.exe'), folder,
                                          port_menus_test.BOOT + (TOP_OPTIONS if name == 'settings_top'
                                                                  else TOP_ONLINE),
                                          port_menus_test.TOP, 300)
        words = ['--plan', plan, '--menu-shots', menu_shots] + words
    cfg = os.path.join(folder, 'rebushido.cfg')
    with open(cfg, 'w', encoding='utf-8', newline='\n') as f:
        f.write(CFG + extra)
    shots = os.path.join(bin_dir, 'screenshots')
    for old in glob.glob(os.path.join(shots, '*.png')):
        os.remove(old)
    boxes = os.path.join(out, '%s_%s.boxes' % (name, size))
    if os.path.exists(boxes):
        os.remove(boxes)
    env = dict(os.environ, SDL_AUDIODRIVER='dummy')
    cmd = [os.path.join(bin_dir, 'rebushido.exe'), '--hidden', '--image', CUE, '--config', cfg, '--no-cards',
           '--no-log', '--mods', MODS, '--fast', '--no-vsync', '--window', size, '--shot-at', str(shot),
           '--frames', str(shot + 4)] + (['--ui-boxes', boxes] if with_boxes else []) + words
    started = time.time()
    with open(os.path.join(folder, 'out.txt'), 'wb') as said:
        code = subprocess.call(cmd, stdout=said, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL, env=env,
                               cwd=folder, timeout=600)
    got = sorted(glob.glob(os.path.join(menu_shots or shots, '*.png')))
    picture = os.path.join(out, '%s_%s.png' % (name, size))
    if os.path.exists(picture):
        os.remove(picture)
    if got:
        shutil.move(got[-1], picture)
    print('port_ui_shots: %s %s: exit %s, %.1f s%s%s' % (name, size, code, time.time() - started,
                                                         '' if got else ', no picture',
                                                         '' if os.path.exists(boxes) else ', no boxes'),
          flush=True)
    return (picture if got else None), (boxes if os.path.exists(boxes) else None)


def same_picture(a, b):
    """How many pixels of two pictures differ, or None where their sizes do."""
    from PIL import Image, ImageChops
    one, two = Image.open(a).convert('RGB'), Image.open(b).convert('RGB')
    if one.size != two.size:
        return None
    diff = ImageChops.difference(one, two).convert('L').point(lambda v: 255 if v else 0)
    return diff.histogram()[255]


def sheet(name, sizes, out):
    """A contact sheet of a scenario's pictures, the frames drawn over."""
    from PIL import Image, ImageDraw
    row_h = 300
    tiles = []
    for size in sizes:
        picture = os.path.join(out, '%s_%s.png' % (name, size))
        boxes = os.path.join(out, '%s_%s.boxes' % (name, size))
        if not os.path.exists(picture):
            continue
        image = Image.open(picture).convert('RGB')
        scale = row_h / image.size[1]
        tile = image.resize((max(1, int(image.size[0] * scale)), row_h), Image.LANCZOS)
        draw = ImageDraw.Draw(tile)
        if os.path.exists(boxes):
            frames, _ = read_boxes(boxes)
            for frame, colour in (('console', (255, 40, 40)), ('hud', (40, 220, 40)), ('page', (60, 120, 255))):
                if frame in frames:
                    x, y, w, h = frames[frame]
                    draw.rectangle([x * scale, y * scale, (x + w) * scale - 1, (y + h) * scale - 1],
                                   outline=colour)
        draw.rectangle([0, 0, 90, 14], fill=(0, 0, 0))
        draw.text((3, 2), size, fill=(255, 255, 255))
        tiles.append(tile)
    if not tiles:
        return None
    rows = [tiles[:3], tiles[3:]]
    width = max(sum(t.size[0] for t in r) + 8 * (len(r) - 1) for r in rows if r)
    page = Image.new('RGB', (width, (row_h + 8) * len([r for r in rows if r]) + 20), (24, 24, 28))
    draw = ImageDraw.Draw(page)
    draw.text((4, 4), '%s (red: console, green: hud, blue: page)' % name, fill=(230, 230, 230))
    y = 20
    for r in rows:
        x = 0
        for tile in r:
            page.paste(tile, (x, y))
            x += tile.size[0] + 8
        y += row_h + 8
    path = os.path.join(out, 'sheet-%s.jpg' % name)
    page.save(path, quality=85)
    return path


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('scenarios', nargs='?')
    ap.add_argument('--list', action='store_true')
    ap.add_argument('--sizes', default=','.join(SIZES))
    ap.add_argument('--out', default=OUT)
    ap.add_argument('--sheet', action='store_true')
    ap.add_argument('--against', help='a folder of pictures of the same names to hold these to')
    ap.add_argument('--program', default=BUILT, help='the folder of the rebushido.exe run')
    ap.add_argument('--no-boxes', action='store_true', help='ask no --ui-boxes of the program')
    args = ap.parse_args()
    if args.list or not args.scenarios:
        print('\n'.join('%-16s %s' % (name, ' '.join(words)) for name, (words, _, _) in SCENARIOS.items()))
        return 0
    if os.name != 'nt':
        print('port_ui_shots: the Windows build on the card: run it with Windows\' Python')
        return 3
    names = args.scenarios.split(',')
    for name in names:
        if name not in SCENARIOS:
            sys.exit('port_ui_shots: no scenario %s (--list)' % name)
    sizes = args.sizes.split(',')
    out = os.path.abspath(args.out)
    bin_dir = os.path.join(out, 'bin')
    os.makedirs(bin_dir, exist_ok=True)
    for f in ('rebushido.exe', 'rebushido.exe.sym', 'SDL2.dll'):
        shutil.copy2(os.path.join(args.program, f), bin_dir)
    import card_lock
    card_lock.hold(False, 'port_ui_shots')
    problems = []
    for name in names:
        for size in sizes:
            picture, boxes = run(name, size, out, bin_dir, not args.no_boxes)
            if picture is None:
                problems.append('%s %s: no picture' % (name, size))
            if args.no_boxes:
                pass
            elif boxes is None:
                problems.append('%s %s: no boxes' % (name, size))
            else:
                problems += ['%s %s: %s' % (name, size, p) for p in check_boxes(boxes)]
            if args.against and picture is not None:
                other = os.path.join(args.against, os.path.basename(picture))
                if not os.path.exists(other):
                    problems.append('%s %s: no picture in %s to hold it to' % (name, size, args.against))
                else:
                    differ = same_picture(picture, other)
                    if differ is None:
                        problems.append('%s %s: not the size of %s' % (name, size, other))
                    elif differ:
                        problems.append('%s %s: %d pixels differ from %s' % (name, size, differ, other))
                    else:
                        print('port_ui_shots: %s %s: the same as %s' % (name, size, other))
        if args.sheet:
            path = sheet(name, sizes, out)
            if path:
                print('port_ui_shots: %s' % path)
    for problem in problems:
        print('port_ui_shots: FAILED: %s' % problem)
    print('port_ui_shots: %s' % ('%d problems' % len(problems) if problems else 'OK'))
    return 1 if problems else 0


if __name__ == '__main__':
    sys.exit(main())
