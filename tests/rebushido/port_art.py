"""The art mod's learned upscaler (tools/port_art.py): where the textures were, the pictures put back together, which kind goes to the model, and the way without it

Held without the disc, the model or a graphics card: the dump's log lines
of where each texture was (`wrote` and `had`) are read into where.txt,
sorted, whatever order the runs said them in; a 4-bit texture's place
across video memory is counted in its own texels; two tiles that go on
from each other are one canvas, two laid side by side that do not (the
top menu's moon) and two that do not touch are not, and two that overlap
and disagree are on canvases of their own; a texture of one ramp of one
hue is kept to today's way and a painting of more is the model's; an
upscaler that fails gives nothing, with why, so that build makes those
textures as it always did; and `off` finds none (docs/MODS.md, "The art
mod")."""
import os
import shutil
import stat

import support
import port_art


def tile(seed, w=8, h=8):
    """An opaque texture of many colours that runs smoothly across: a
    piece of a painting."""
    import numpy as np

    y, x = np.mgrid[0:h, 0:w]
    rgba = np.zeros((h, w, 4), np.uint8)
    rgba[:, :, 0] = (seed + x * 7) % 256
    rgba[:, :, 1] = (seed * 3 + y * 5) % 256
    rgba[:, :, 2] = (x * y + seed) % 256
    rgba[:, :, 3] = 255
    return rgba


def run(checks):
    import numpy as np

    log = ('mods: wrote d/64x64-4-00000000000000aa.png (page 832 256, at 64 0, table 0 508)\n'
           'something else\n'
           'mods: had d/64x64-4-00000000000000bb.png (page 832 256, at 0 0, table 0 508)\n')
    lines = port_art.where_lines(log)
    checks.equal('both kinds of line are read', sorted(lines), [
        '64x64-4-00000000000000aa 832 256 64 0 0 508', '64x64-4-00000000000000bb 832 256 0 0 0 508'])

    work = os.path.join(support.ROOT, 'build', 'tests', 'port_art')
    if os.path.isdir(work):
        shutil.rmtree(work)
    os.makedirs(work)
    try:
        port_art.add_where(work, {lines.pop()})
        port_art.add_where(work, lines)
        with open(os.path.join(work, port_art.WHERE), encoding='utf-8') as f:
            text = f.read()
        checks.true('where.txt is sorted, whatever order it was said in',
                    text.splitlines()[1:] == sorted(text.splitlines()[1:]) and len(text.splitlines()) == 3)
        where = port_art.read_where([work])
        checks.equal('a 4-bit texture\'s place is in its own texels', where['64x64-4-00000000000000aa'],
                     [(4, 0, 508, 832 * 4 + 64, 256)])

        left = tile(10)
        right = tile(10)
        y, x = np.mgrid[0:8, 0:8]
        right[:, :, 0] = (10 + (x + 8) * 7) % 256
        right[:, :, 2] = ((x + 8) * y + 10) % 256
        textures = {'a': left, 'b': right, 'far': tile(20), 'moon-top': tile(40), 'moon-bottom': 255 - tile(40)}
        where = {'a': [(4, 0, 0, 0, 0)], 'b': [(4, 0, 0, 8, 0)], 'far': [(4, 0, 0, 40, 40)],
                 'moon-top': [(4, 1, 0, 0, 0)], 'moon-bottom': [(4, 1, 0, 8, 0)]}
        laid = port_art.canvases(textures, sorted(textures), where)
        members = sorted(sorted(n for n, _, _ in m) for _, _, _, _, m in laid)
        checks.equal('tiles that go on are one canvas; the others are each their own', members,
                     [['a', 'b'], ['far'], ['moon-bottom'], ['moon-top']])
        joined = [c for c in laid if len(c[4]) == 2][0]
        checks.equal('the canvas of two is both tiles wide', joined[2:4], (16, 8))

        other = tile(99)
        laid = port_art.canvases({'a': left, 'c': other}, ['a', 'c'], {'a': [(4, 0, 0, 0, 0)], 'c': [(4, 0, 0, 4, 0)]})
        checks.equal('two that overlap and disagree are apart', len(laid), 2)

        ramp = np.zeros((32, 32, 4), np.uint8)
        steps = np.linspace(0, 1, 32)[None, :, None] * np.ones((32, 1, 1))
        ramp[:, :, :3] = (np.array([0, 0, 49]) + steps * np.array([120, 160, 121])).astype(np.uint8)
        ramp[:, :, 3] = 255
        checks.equal('a soft shape of one hue is kept to today\'s way', port_art.kind_of('32x32-4-0', ramp),
                     'lettering')
        palette = np.array([[(i * 37) % 256, (i * 91) % 256, (i * 151) % 256, 255] for i in range(12)], np.uint8)
        y, x = np.mgrid[0:32, 0:32]
        painting = palette[(x * 5 + y * 3 + (x * y) % 7) % 12]
        checks.equal('an opaque texture of many hues is a painting', port_art.kind_of('32x32-4-1', painting),
                     'painting')
        checks.equal('a painting falls back to the way it always had', port_art.FALLBACK_OF['painting'], 'lettering')

        checks.equal('off finds no upscaler', port_art.find_upscaler('off'), None)
        fake = os.path.join(work, 'upscaler')
        os.makedirs(os.path.join(fake, 'models'))
        checks.equal('a folder without its models is no upscaler', port_art.find_upscaler(fake), None)
        for model in set(port_art.MODEL_OF.values()):
            open(os.path.join(fake, 'models', model + '.bin'), 'wb').close()
        exe = os.path.join(fake, port_art.UPSCALER + ('.exe' if os.name == 'nt' else ''))
        if os.name != 'nt':
            # a card with no Vulkan: the program says so and writes nothing
            with open(exe, 'w', newline='\n') as f:
                f.write('#!/bin/sh\necho "invalid gpu device" >&2\nexit 255\n')
            os.chmod(exe, os.stat(exe).st_mode | stat.S_IEXEC)
            checks.equal('a folder with the program and its models is found', port_art.find_upscaler(fake),
                         os.path.abspath(fake))
            made, why = port_art.upscale_by_model(fake, {'a': (left, port_art.MODEL_OF['picture'])}, 6,
                                                  os.path.join(work, 'model'))
            checks.true('an upscaler that fails gives nothing, and says why',
                        made == {} and why is not None and 'invalid gpu device' in why)

        # a built-in mod's texture is not the art's to make
        mods = os.path.join(work, 'mods')
        os.makedirs(os.path.join(mods, 'ui', 'textures'))
        open(os.path.join(mods, 'ui', 'textures', '8x4-4-0000000000000001.png'), 'wb').close()
        checks.equal("the built-in mods' keys, the package's beside its program",
                     port_art.shipped_keys([mods]), {'8x4-4-0000000000000001'})

        # the ui mod's lettering over the art's own picture of a piece (the
        # weapons' names beside their blades): the game's letters taken out
        # of its rectangles and a texel round them, the rest the art's
        over = port_art.over_art()
        checks.true("the ui mod's lettering over the art's pictures: the weapons' twelve pieces", len(over) == 12)
        if over:
            import sys

            # Pillow imports tempfile, which wants the library's random, not
            # tests/random.py: the tests' folder out of the path meanwhile
            tests = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
            path = list(sys.path)
            sys.path[:] = [p for p in sys.path if os.path.abspath(p or '.') != tests]
            try:
                from PIL import Image as PilImage
            finally:
                sys.path[:] = path

            key, (path, boxes) = sorted(over.items())[0]
            w, h = (int(n) for n in key.split('-')[0].split('x'))
            s = 6
            art = PilImage.new('RGBA', (w * s, h * s), (200, 0, 0, 255))
            laid = np.asarray(port_art.lay_over(art, path, boxes, s))
            letters = np.asarray(PilImage.open(path).convert('RGBA').resize((w * s, h * s), PilImage.LANCZOS))
            x0, y0, x1, y1 = boxes[0]
            inside = laid[y0 * s:y1 * s, x0 * s:x1 * s]
            gone = letters[y0 * s:y1 * s, x0 * s:x1 * s, 3] == 0
            checks.true("over the art: the game's letters gone where the ui mod's have none",
                        bool(gone.any()) and (inside[:, :, 3][gone] == 0).all())
            keep = np.ones((h * s, w * s), bool)
            for a, b, c, d in boxes:
                keep[max(0, b * s - s):d * s + s, max(0, a * s - s):c * s + s] = False
            keep &= letters[:, :, 3] == 0
            checks.true("over the art: the art's picture kept away from the letters",
                        bool(keep.any()) and (laid[keep] == (200, 0, 0, 255)).all())

        # the tours: each a plan, its checkpoints in order, its pokes of
        # values it can name
        import tomllib

        for mode in port_art.MODES:
            plan = tomllib.loads(port_art.plan_text(mode))
            names = [c['name'] for c in plan['checkpoint']]
            checks.true('%s: a plan whose presses are timed from its own checkpoints' % mode,
                        all(p.split('+')[0] in names or p.split()[0].isdigit() for p in plan['input']))
            for checkpoint, _, _, value, _ in port_art.tour_pokes(mode):
                checks.true('%s: its poke of %s at a checkpoint of its own' % (mode, value), checkpoint in names)
                checks.true('%s: %s a value it names' % (mode, value),
                            value in plan.get('state', {}) or value in ('screen', 'p2_defeated', 'winner'))
        checks.true('the options are the seventh row with the slash mode shut, the slash mode the seventh open',
                    port_art.OPTIONS_ROW == 6 and port_art.MODE_ROWS['slash'] == 6 and
                    'menu+%d DOWN' % (30 + 30 * 5) in port_art.plan_text('setup') and
                    'menu+%d DOWN' % (30 + 30 * 6) not in port_art.plan_text('setup'))
        checks.true("the slash mode is opened by the save's unlocks, written as the menu begins",
                    ('movie', 10, 1, 'unlocks', port_art.ALL_UNLOCKS) in port_art.tour_pokes('slash') and
                    port_art.tour_args('slash') == [])
        checks.equal('the endings, eight tours of the ten', sorted(port_art.ENDINGS.values()), list(range(8)))
        # the runs played to their end: a fight won for each, and the
        # screen the run ends on
        for mode, (_, fights, screen, _, _) in port_art.END_RUNS.items():
            plan = tomllib.loads(port_art.plan_text(mode))
            names = [c['name'] for c in plan['checkpoint']]
            checks.true('%s: a fight and its fall for each of its %d, then its %s' % (mode, fights, screen),
                        all('fight-%d' % n in names and 'won-%d' % n in names for n in range(1, fights + 1)) and
                        plan['checkpoint'][-2]['when'] == 'screen == %s' % screen)
            checks.equal('%s: the fall written at each fight' % mode,
                         sum(1 for p in port_art.tour_pokes(mode) if p[3] == 'p2_defeated'), fights)
        # the other fighters' stories: each a run of its own to the ending,
        # its fighter written into the settings' first pick through the
        # select screens
        for name, (fighter, fights) in port_art.STORIES.items():
            mode = 'story-end-' + name
            checks.true("%s: a story to its ending, the fighter's pick (%d) held through the select screens" % (
                mode, fighter), mode in port_art.MODES and mode in port_art.PLAYER_MODES and
                port_art.END_RUNS[mode][:3] == ('story', fights, 'SCREEN_ENDING_UPDATE') and
                ('menu', port_art.STORY_PICK_FROM, port_art.STORY_PICK_BLANKS, 'pick', fighter)
                in port_art.tour_pokes(mode) and 'g_game_settings+0:u8' in port_art.plan_text(mode))
        checks.equal("the stories: the seventeen fighters' besides the first",
                     len(port_art.STORIES), 17)
        # Gengoro's, written out as the play test that holds the port past
        # the original's overwritten primitives: the tour's presses, pokes
        # and checkpoints, whatever the tour becomes
        import tomllib
        with open(os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'play',
                               'gengoro_story.toml'), 'rb') as f:
            written = tomllib.load(f)
        tour = tomllib.loads(port_art.plan_text('story-end-gengoro'))
        pokes = ['%s+%d %s=%d%s' % (cp, after, name, value, ' hold %d' % hold if hold > 1 else '')
                 for cp, after, hold, name, value in port_art.tour_pokes('story-end-gengoro')]
        checks.true("tests/play/gengoro_story.toml: the tour story-end-gengoro's presses, pokes and checkpoints",
                    written['input'] == tour['input'] and written['poke'] == pokes and
                    [cp['name'] for cp in written['checkpoint']] == [cp['name'] for cp in tour['checkpoint']] and
                    written['state'] == tour['state'] and written['limit'] == tour['limit'])
        # Jo's with the broadsword, the one that held the 64-bit port to the
        # henchmen's shouts: the tour with the weapon written beside the pick
        with open(os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'play',
                               'jo_story.toml'), 'rb') as f:
            written = tomllib.load(f)
        tour = tomllib.loads(port_art.plan_text('story-end-jo'))
        pokes = []
        for cp, after, hold, name, value in port_art.tour_pokes('story-end-jo'):
            pokes.append('%s+%d %s=%d%s' % (cp, after, name, value, ' hold %d' % hold if hold > 1 else ''))
            if name == 'pick':
                pokes.append('%s+%d weapon=3 hold %d' % (cp, after, hold))
        checks.true("tests/play/jo_story.toml: the tour story-end-jo's presses, pokes and checkpoints, the broadsword written",
                    written['input'] == tour['input'] and written['poke'] == pokes and
                    [cp['name'] for cp in written['checkpoint']] == [cp['name'] for cp in tour['checkpoint']] and
                    written['state'] == dict(tour['state'], weapon='g_game_settings+1:u8') and
                    written['limit'] == tour['limit'])
        checks.true('the cards: the card tour has a new card in each slot, the start after it the card it saved on',
                    port_art.tour_args('card', 'W')[1] == os.path.join('W', 'card-card1.mcd') and
                    port_art.tour_args('card-boot', 'W')[1] == os.path.join('W', 'card-card1.mcd') and
                    port_art.AFTER['card-boot'] == 'card' and
                    port_art.MODES.index('card') < port_art.MODES.index('card-boot'))
        # the best times written into the save: all ten digits on the slash
        # mode's page, and on the table after the run, where the run's own
        # time (00'02"00) puts the third out
        def shown(frames):
            return '%02d%02d%02d' % (frames // 1800, frames // 30 % 60, frames % 30 * 100 // 30)

        times = [shown(t) for t in port_art.BEST_TIMES]
        checks.equal('the best times: all ten digits on the page', set(''.join(times)), set('0123456789'))
        checks.equal('the best times: all ten digits after the run', set('000200' + ''.join(times[:2])),
                     set('0123456789'))
        checks.true('the slash mode won fast goes on to the ending of no continue',
                    ('fight', 60, 1, 'clean_unlock', 1) in port_art.tour_pokes('ending-6'))
    finally:
        shutil.rmtree(work)
