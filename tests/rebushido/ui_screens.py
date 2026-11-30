"""The sharp menus' blocks of the screens the art's tours reached last (tools/port_ui.py): the options' pages, the slash mode, the staff roll, a fight begun again, the memory card with a card in, the runs played to their end, the best times' digits, the schools' names, the endings' pictures, the story's stage cards, the weapons' names, the brushed titles and the kill count's digits

tools/port_ui.py's table has a section for each of those screens (between
`# -- NAME --` and `# -- end of NAME --`), measured from the textures the
tours of tools/port_art.py dumped. Read from the source alone, with no disc
and no Pillow: every piece lies inside its block and is a picture of the
mod eight pixels a texel; no key is a piece of two blocks of the whole
table; every text lies inside its block and every piece holds a text's
letters, a rule or a panel; the staff roll's pieces are each a name or a heading of their own,
as STAFF.BIN cuts them, each holding one text whole (or the end of one the
sheet wraps to its next row); the gold of the
options' rows under the cursor is cut where the white is; and the italic
of the roll's Lightweight staff leans, the rest stand up. The endings'
pictures are tiles of 64 laid as the screen lays them, the stage cards'
names pieces of 64 across a strip with its rule; the weapons' names are
lettering laid over the art's picture (OVER_ART): a picture of each piece
in the mod's over-art/, listed with its rectangles, and none in its
textures/; and every Japanese character the tables draw is one the
port's cut of its typeface keeps (tools/port_fonts.py, KANJI)."""
import ast
import os
import re
import struct

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
PORT_UI = os.path.join(ROOT, 'tools', 'port_ui.py')
TEXTURES = os.path.join(ROOT, 'src', 'port', 'mods', 'ui', 'textures')
SCALE = 8
SECTIONS = {
    "the options' pages (setup)": 11,
    'the slash mode (slash)': 8,
    'the staff roll (ending-0)': 13,
    'a fight begun again (story)': 1,
    'the memory card with a card in (card, card-boot)': 2,
    'the runs played to their end (group-end, vscpu-end, story-end)': 5,
    "the best times' digits (slash)": 2,
    'the Japanese titles (group-end)': 1,
    "the endings' pictures (ending-0 to ending-7)": 9,
    "the story's stage cards (story-end, story-end-*)": 30,
    'the brushed titles (group, group-end, story, vs, training)': 11,
    "the kill count's digits (vscpu-end)": 1,
}
BRUSHED = 'the brushed titles (group, group-end, story, vs, training)'
KILLS = "the kill count's digits (vscpu-end)"
PORT_BRUSH = os.path.join(ROOT, 'tools', 'port_brush.py')
ENDINGS = "the endings' pictures (ending-0 to ending-7)"
CARDS = "the story's stage cards (story-end, story-end-*)"
WEAPONS = "the weapons' names (story, vs, story-end)"
OVER_ART = os.path.join(ROOT, 'src', 'port', 'mods', 'ui', 'over-art')
PORT_FONTS = os.path.join(ROOT, 'tools', 'port_fonts.py')
TIMES = "the best times' digits (slash)"
STAFF = 'the staff roll (ending-0)'
SETUP = "the options' pages (setup)"


def evaluate(source):
    """Blocks of port_ui.py's source, each (size, [(words, boxes, slant,
    drawn)], [(key, x, y)], [every rectangle anything is drawn in])."""
    tree = ast.parse(source, mode='eval')
    names = {n.id for n in ast.walk(tree) if isinstance(n, ast.Name)}
    space = {name: {} for name in names}
    space['block'] = lambda size, texts, pieces: (size, [t for t in texts if t[0] is not None], pieces,
                                                  [r for t in texts for r in t[3]])
    # a text, and what it draws: its rectangles and its panel's
    space['text'] = lambda words, boxes, *args, **kwargs: (
        words, boxes, kwargs.get('slant', 0.0), boxes + ([kwargs['panel']] if kwargs.get('panel') else []))
    space['rule'] = lambda box, colour: (None, None, 0.0, [box])
    # a brushed title: its name, and the rectangle its ink and rim fill
    space['brushed'] = lambda name, box, *args, **kwargs: ('brush:' + name, [box], 0.0, [box])
    return eval(compile(tree, PORT_UI, 'eval'), space)


def sections(source):
    out = {}
    for name in SECTIONS:
        begin = source.index('    # -- %s --\n' % name)
        end = source.index('    # -- end of %s --\n' % name)
        out[name] = evaluate('[\n' + source[begin:end] + ']')
    return out


def all_blocks(source):
    tree = ast.parse(source)
    node = next(n for n in tree.body if isinstance(n, ast.Assign) and n.targets[0].id == 'BLOCKS')
    return evaluate(ast.get_source_segment(source, node.value))


def png_size(path):
    if not os.path.exists(path):
        return None
    with open(path, 'rb') as f:
        head = f.read(24)
    if head[:8] != b'\x89PNG\r\n\x1a\n':
        return None
    return struct.unpack('>II', head[16:24])


def size_of(key):
    return tuple(int(n) for n in key.split('-')[0].split('x'))


def meets(a, b):
    return a[0] < b[2] and b[0] < a[2] and a[1] < b[3] and b[1] < a[3]


def run(checks):
    with open(PORT_UI, encoding='utf-8') as f:
        source = f.read()
    found = sections(source)
    owners = {}
    for block in all_blocks(source):
        for key, _, _ in block[2]:
            owners[key] = owners.get(key, 0) + 1
    for name, want in SECTIONS.items():
        blocks = found[name]
        checks.equal('%s: its blocks' % name, len(blocks), want)
        for (w, h), texts, pieces, drawn in blocks:
            for words, boxes, _, _ in texts:
                checks.true('%s: "%s" lies inside its block, %d by %d' % (name, words, w, h),
                            all(0 <= x0 < x1 <= w and 0 <= y0 < y1 <= h for x0, y0, x1, y1 in boxes))
            for key, x, y in pieces:
                pw, ph = size_of(key)
                rect = (x, y, x + pw, y + ph)
                checks.true('%s: %s lies inside its block' % (name, key), 0 <= x and 0 <= y and x + pw <= w and y + ph <= h)
                checks.equal('%s: %s is a piece of one block of the table' % (name, key), owners.get(key), 1)
                checks.true('%s: %s holds letters, a rule or a panel' % (name, key),
                            any(meets(rect, box) for box in drawn))
                checks.equal("%s: %s's picture in the mod, eight pixels a texel" % (name, key),
                             png_size(os.path.join(TEXTURES, key + '.png')), (pw * SCALE, ph * SCALE))
    # the staff roll: a text for each piece, whole within it, or the end of
    # a text wrapped from the row before (Localization Director, Associate
    # Producer), the rest of its letters
    for (w, h), texts, pieces, _ in found[STAFF]:
        boxes = [box for t in texts for box in t[1]]
        checks.equal("the staff roll: a text, or a text's end, for each piece (%s)" % texts[0][0],
                     len(boxes), len(pieces))
        for key, x, y in pieces:
            pw, ph = size_of(key)
            inside = [b for b in boxes if x <= b[0] and b[2] <= x + pw and y <= b[1] and b[3] <= y + ph]
            checks.equal('the staff roll: %s holds one text, or its end, whole' % key, len(inside), 1)
    words = {t[0]: t[2] for block in found[STAFF] for t in block[1]}
    checks.true("the staff roll: the Lightweight staff's names lean",
                all(words[n] > 0 for n in ('KUNIHIKO', 'Director', 'Motion Capturing', 'TETSUYA')))
    checks.true("the staff roll: Square's stand up",
                all(words[n] == 0 for n in ('Executive', 'Jonathan Williams', 'Special Thanks to')))
    # the gold of the cursor's row: cut where the white is
    white, gold = found[SETUP][-2], found[SETUP][-1]
    white_cuts = set((x, y, size_of(k)[0]) for k, x, y in white[2])
    checks.true("the options' rows: the gold under the cursor cut where the white is",
                white[0] == gold[0] and all((x, y, size_of(k)[0]) in white_cuts for k, x, y in gold[2]))
    checks.true("the options' rows: the gold's own colour", re.search(r"\(209, 209, 33\)", source) is not None)
    # the best times' digits: all ten of each sheet, in order, each in its
    # own piece of 24 texels
    for (w, h), texts, pieces, _ in found[TIMES]:
        checks.equal("the best times' digits: 0 to 9 (%d high)" % h, [t[0] for t in texts], list('0123456789'))
        checks.true("the best times' digits: each in its own piece (%d high)" % h,
                    [x for _, x, _ in pieces] == [24 * d for d in range(10)] and
                    all(24 * d <= t[1][0][0] and t[1][0][2] <= 24 * d + 24 for d, t in enumerate(texts)))
    # the endings' pictures: tiles of 64 on the screen's grid of two strips
    for (w, h), texts, pieces, _ in found[ENDINGS]:
        checks.true("the endings: a picture of 512 by 128, its tiles of 64 on its grid (%s)" % texts[0][0],
                    (w, h) == (512, 128) and all(size_of(k) == (64, 64) and x % 64 == 0 and y % 64 == 0
                                                 for k, x, y in pieces))
    # the stage cards: pieces of 64 along a strip of 256 by 22, a rule under
    for (w, h), texts, pieces, drawn in found[CARDS]:
        checks.true("the stage cards: %s on a strip of 256 by 22 in pieces of 64, with its rule" % texts[0][0],
                    (w, h) == (256, 22) and len(drawn) > len(texts) and
                    all(size_of(k) == (64, 22) and x % 64 == 0 and y == 0 for k, x, y in pieces))
    # the weapons' names: over the art's picture, not in textures/
    begin = source.index('    # -- %s --\n' % WEAPONS)
    end = source.index('    # -- end of %s --\n' % WEAPONS)
    weapons = evaluate('[\n' + source[begin:end] + ']')
    checks.equal("the weapons' names: one page", len(weapons), 1)
    listed = {}
    if os.path.exists(os.path.join(OVER_ART, 'over-art.txt')):
        with open(os.path.join(OVER_ART, 'over-art.txt'), encoding='ascii') as f:
            for line in f:
                words = line.split()
                if words and not words[0].startswith('#'):
                    listed[words[0]] = [tuple(int(n) for n in w.split(',')) for w in words[1:]]
    for (w, h), texts, pieces, drawn in weapons:
        for key, x, y in pieces:
            pw, ph = size_of(key)
            checks.true("the weapons' names: %s inside its page and holding letters" % key,
                        x + pw <= w and y + ph <= h and any(meets((x, y, x + pw, y + ph), b) for b in drawn))
            checks.equal("the weapons' names: %s's picture in over-art/, eight pixels a texel" % key,
                         png_size(os.path.join(OVER_ART, key + '.png')), (pw * SCALE, ph * SCALE))
            checks.true("the weapons' names: %s listed with its rectangles, inside it" % key,
                        bool(listed.get(key)) and all(0 <= a < c <= pw and 0 <= b < d <= ph
                                                      for a, b, c, d in listed[key]))
            checks.true("the weapons' names: %s not in the mod's textures/ (the art's picture is under it)" % key,
                        not os.path.exists(os.path.join(TEXTURES, key + '.png')))
    checks.equal("the weapons' names: over-art.txt lists the pieces and no other",
                 sorted(listed), sorted(k for block in weapons for k, _, _ in block[2]))
    # the brushed titles: each painted from strokes port_brush.py has, in a
    # block of its strokes' size; and the kill count's ten digits, two
    # across and five down in pieces of 32 by 40, each in its own
    with open(PORT_BRUSH, encoding='utf-8') as f:
        brush_source = f.read()
    for (w, h), texts, pieces, _ in found[BRUSHED]:
        for words, _, _, _ in texts:
            if words.startswith('brush:'):
                name = words[len('brush:'):]
                there = re.search(r"\n    '%s': \(\((\d+), (\d+)\)" % re.escape(name), brush_source)
                there = there or re.search(r"STROKES\['%s'\] = scaled\('[\w-]+', \((\d+), (\d+)\)[,)]" % re.escape(name),
                                           brush_source)
                checks.true('the brushed titles: %s, painted from its strokes, %d by %d' % (name, w, h),
                            there is not None and (int(there.group(1)), int(there.group(2))) == (w, h))
    (w, h), texts, pieces, _ = found[KILLS][0]
    checks.equal("the kill count's digits: 0 to 9", [t[0] for t in texts], list('0123456789'))
    checks.true("the kill count's digits: each in its own piece of 32 by 40, as g_hud_large_digit_cells lays them",
                [(x, y) for _, x, y in pieces] == [(32 * (d % 2), 40 * (d // 2)) for d in range(10)] and
                all(size_of(k) == (32, 40) for k, _, _ in pieces) and
                all(32 * (d % 2) <= t[1][0][0] and t[1][0][2] <= 32 * (d % 2) + 32 and
                    40 * (d // 2) <= t[1][0][1] and t[1][0][3] <= 40 * (d // 2) + 40 for d, t in enumerate(texts)))
    # the Japanese the tables draw, in the font's cut
    with open(PORT_FONTS, encoding='utf-8') as f:
        fonts = ast.parse(f.read())
    kept = next(ast.literal_eval(n.value) for n in fonts.body
                if isinstance(n, ast.Assign) and getattr(n.targets[0], 'id', '') == 'KANJI')
    drawn_chars = set()
    for node in ast.walk(ast.parse(source)):
        if isinstance(node, ast.Call) and getattr(node.func, 'id', '') == 'text' and node.args:
            words = node.args[0]
            if isinstance(words, ast.Constant) and isinstance(words.value, str):
                drawn_chars |= set(c for c in words.value if ord(c) > 0xFF)
    checks.true("the Japanese the tables draw is all in the font's cut (%d characters)" % len(drawn_chars),
                bool(drawn_chars) and drawn_chars <= set(kept))
