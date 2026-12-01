#!/usr/bin/env python3
"""A stage's ground as a glTF scene, to be looked at in Blender or any
viewer: what is drawn and what is walked on, together (the review's
item 14; docs/formats/GROUND.md).

    python3 tools/stage_gltf.py GROUND OUT.gltf
    python3 tools/stage_gltf.py FOLDER OUTFOLDER

GROUND is a stage's ground file (`rebushido --dump-stages FOLDER` writes
s00.dat to s37.dat from the player's disc) or an `.arena`, whose ground
follows its `ground = BYTES` line; with a folder, every `s*.dat` and
`*.arena` in it. The scene has three meshes, each a node of its own:

- `ground`: every tile's faces as the game draws them, each tile placed
  at its cell's corner (stage.c, `(cell % 32) * 2000 - 32000`), a quad as
  two triangles; the faces' texture points are kept as TEXCOORD_0 in
  texels of their page (0 to 255), for a look at how they are laid, not
  for drawing (the pages are in video memory, not here).
- `collision`: the collision grid's faces (collision.c), each its outline
  in its plane's frame put back in the world, one primitive for each
  kind of surface, named for its number (`surface 3`).
- `obstacles`: a small marker at each thing a blade meets.

Props and pieces whose meshes are in other layouts (the bus stop's,
the lumberyard's) are not read and are counted in what it says. The
game's y is down; the scene's is up, and its z is turned with it so the
stage is not mirrored: a point (x, y, z) of the game is (x, -y, -z)
here, at a thousandth of a unit to the metre. Every material is
two-sided, as the console draws without culling the ground.

The JSON and its one buffer are one file (the buffer as a data URI), with
the standard library alone. Nothing of the player's disc is written into
the repository: the scene is written where it is asked for.
"""
import base64
import json
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import stage_ground  # noqa: E402

GRID_CELLS = stage_ground.GRID_CELLS
CELL_SIZE = stage_ground.CELL_SIZE
GRID_HALF = stage_ground.GRID_HALF
ONE = stage_ground.ONE
# a tile's record (gl_stage.c, RECORD_...)
RECORD_UV0 = 0x06
RECORD_TRI_CORNERS = 0x0C
RECORD_QUAD_CORNERS = 0x0E
# the scene's metre, in the game's units
UNITS_A_METRE = 1000.0
# an obstacle's marker: half its width and its height, in units
MARKER_HALF = 60
MARKER_HIGH = 600
# glTF's numbers
FLOAT = 5126
UNSIGNED_INT = 5125
ARRAY_BUFFER = 34962
ELEMENT_ARRAY_BUFFER = 34963
TRIANGLES = 4
# the surfaces' colours: a few, round again
SURFACE_COLOURS = [(0.55, 0.55, 0.55), (0.35, 0.6, 0.3), (0.3, 0.45, 0.75), (0.75, 0.6, 0.3),
                   (0.7, 0.35, 0.35), (0.6, 0.4, 0.7), (0.4, 0.7, 0.7), (0.8, 0.8, 0.4)]


def to_scene(x, y, z):
    """A point of the game's in the scene's axes (y up, not mirrored)."""
    return [float(x), float(-y), float(-z)]


def ground_bytes(path):
    """The ground file's bytes, of a stage's file or of an `.arena`."""
    with open(path, 'rb') as f:
        data = f.read()
    if not path.lower().endswith('.arena'):
        return data
    at = 0
    while True:
        end = data.index(b'\n', at)
        line = data[at:end].strip()
        at = end + 1
        if line.startswith(b'ground'):
            size = int(line.split(b'=')[1])
            return data[at:at + size]


class Scene:
    """The meshes' numbers, gathered into one buffer as they come."""

    def __init__(self):
        self.blob = bytearray()
        self.views = []
        self.accessors = []
        self.meshes = []
        self.materials = []
        self.nodes = []

    def _view(self, data, target):
        while len(self.blob) % 4:
            self.blob.append(0)
        self.views.append({'buffer': 0, 'byteOffset': len(self.blob), 'byteLength': len(data),
                           'target': target})
        self.blob += data
        return len(self.views) - 1

    def _floats(self, rows, width, kind):
        flat = [v for row in rows for v in row]
        view = self._view(struct.pack('<%df' % len(flat), *flat), ARRAY_BUFFER)
        accessor = {'bufferView': view, 'componentType': FLOAT, 'count': len(rows), 'type': kind}
        if width == 3:
            accessor['min'] = [min(r[i] for r in rows) for i in range(3)]
            accessor['max'] = [max(r[i] for r in rows) for i in range(3)]
        self.accessors.append(accessor)
        return len(self.accessors) - 1

    def _indices(self, indices):
        view = self._view(struct.pack('<%dI' % len(indices), *indices), ELEMENT_ARRAY_BUFFER)
        self.accessors.append({'bufferView': view, 'componentType': UNSIGNED_INT,
                               'count': len(indices), 'type': 'SCALAR'})
        return len(self.accessors) - 1

    def material(self, name, colour):
        self.materials.append({'name': name, 'doubleSided': True,
                               'pbrMetallicRoughness': {'baseColorFactor': list(colour) + [1.0],
                                                        'metallicFactor': 0.0, 'roughnessFactor': 1.0}})
        return len(self.materials) - 1

    def mesh(self, name, primitives):
        """A mesh of `primitives`, each (positions, indices, material, uvs
        or None), and its node; nothing if it has no triangle."""
        out = []
        for positions, indices, material, uvs in primitives:
            if not indices:
                continue
            attributes = {'POSITION': self._floats(positions, 3, 'VEC3')}
            if uvs is not None:
                attributes['TEXCOORD_0'] = self._floats(uvs, 2, 'VEC2')
            out.append({'attributes': attributes, 'indices': self._indices(indices),
                        'material': material, 'mode': TRIANGLES})
        if not out:
            return
        self.meshes.append({'name': name, 'primitives': out})
        self.nodes.append({'name': name, 'mesh': len(self.meshes) - 1})

    def gltf(self, name):
        scale = 1.0 / UNITS_A_METRE
        root = {'name': name, 'scale': [scale, scale, scale],
                'children': list(range(1, len(self.nodes) + 1))}
        return {
            'asset': {'version': '2.0', 'generator': 'ReBushido tools/stage_gltf.py'},
            'scene': 0,
            'scenes': [{'name': name, 'nodes': [0]}],
            'nodes': [root] + self.nodes,
            'meshes': self.meshes,
            'materials': self.materials,
            'accessors': self.accessors,
            'bufferViews': self.views,
            'buffers': [{'byteLength': len(self.blob),
                         'uri': 'data:application/octet-stream;base64,' +
                                base64.b64encode(bytes(self.blob)).decode('ascii')}],
        }


def ground_mesh(meshes, cells):
    """The tiles' faces in the world: (positions, indices, uvs), and how
    many tiles were not read (a mesh kept as bytes)."""
    positions = []
    uvs = []
    indices = []
    missed = 0
    for tile in cells['tiles']:
        mesh = meshes[tile['mesh']] if tile['mesh'] < len(meshes) else None
        if mesh is None or 'vertices' not in mesh:
            missed += 1
            continue
        corner_x = (tile['cell'] % GRID_CELLS) * CELL_SIZE - GRID_HALF
        corner_z = (tile['cell'] // GRID_CELLS) * CELL_SIZE - GRID_HALF
        for group in mesh['groups']:
            quad = (group['type'] >> stage_ground.GROUP_TYPE_SHIFT) == stage_ground.GROUP_QUADS
            corners = 4 if quad else 3
            for record in group['records']:
                data = bytes.fromhex(record)
                at = RECORD_QUAD_CORNERS if quad else RECORD_TRI_CORNERS
                first = len(positions)
                for i in range(corners):
                    x, y, z = mesh['vertices'][data[at + i]]
                    uv = struct.unpack_from('<H', data, RECORD_UV0 + 2 * i)[0]
                    positions.append(to_scene(corner_x + x, y, corner_z + z))
                    uvs.append([float(uv & 0xFF), float(uv >> 8)])
                # the console's quad is two triangles, 0 1 2 and 1 3 2
                indices += [first, first + 1, first + 2]
                if quad:
                    indices += [first + 1, first + 3, first + 2]
    return positions, indices, uvs, missed


def collision_meshes(collision):
    """The collision grid's faces in the world, by surface: {surface:
    (positions, indices)}."""
    by_surface = {}
    for cell, faces in collision['cells'].items():
        cell = int(cell)
        corner_x = (cell % GRID_CELLS) * CELL_SIZE - GRID_HALF
        corner_z = (cell // GRID_CELLS) * CELL_SIZE - GRID_HALF
        for face in faces:
            positions, indices = by_surface.setdefault(face['surface'], ([], []))
            origin, u, v = face['origin'], face['u'], face['v']
            outline = face['outline'][:-1] if face['outline'][-1] == face['outline'][0] else face['outline']
            first = len(positions)
            for pu, pv in outline:
                point = [origin[k] + (u[k] * pu + v[k] * pv) / ONE for k in range(3)]
                positions.append(to_scene(corner_x + point[0], point[1], corner_z + point[2]))
            for i in range(1, len(outline) - 1):
                indices += [first, first + i, first + i + 1]
    return by_surface


def obstacle_mesh(obstacles):
    """A thin box at each obstacle, from its place up."""
    positions = []
    indices = []
    box = [(0, 1, 2), (0, 2, 3), (4, 6, 5), (4, 7, 6), (0, 4, 5), (0, 5, 1),
           (1, 5, 6), (1, 6, 2), (2, 6, 7), (2, 7, 3), (3, 7, 4), (3, 4, 0)]
    for record in obstacles['records']:
        x, y, z = record['at']
        first = len(positions)
        for high in (0, -MARKER_HIGH):
            for dx, dz in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                positions.append(to_scene(x + dx * MARKER_HALF, y + high, z + dz * MARKER_HALF))
        for a, b, c in box:
            indices += [first + a, first + b, first + c]
    return positions, indices


def export(path, out):
    """The scene of one ground file; what it says of it."""
    ground = stage_ground.read(ground_bytes(path))
    kinds = {s['kind']: s for s in ground['sections']}
    if 'meshes' not in kinds or 'cells' not in kinds:
        raise stage_ground.GroundError('its meshes or its cells are not read whole')
    scene = Scene()
    grey = scene.material('ground', (0.8, 0.78, 0.72))
    positions, indices, uvs, missed = ground_mesh(kinds['meshes']['meshes'], kinds['cells'])
    scene.mesh('ground', [(positions, indices, grey, uvs)])
    faces = 0
    if 'collision' in kinds:
        by_surface = collision_meshes(kinds['collision'])
        primitives = []
        for surface in sorted(by_surface):
            pos, ind = by_surface[surface]
            faces += len(ind) // 3
            colour = SURFACE_COLOURS[surface % len(SURFACE_COLOURS)]
            primitives.append((pos, ind, scene.material('surface %d' % surface, colour), None))
        scene.mesh('collision', primitives)
    marks = 0
    if 'obstacles' in kinds:
        pos, ind = obstacle_mesh(kinds['obstacles'])
        marks = len(kinds['obstacles']['records'])
        scene.mesh('obstacles', [(pos, ind, scene.material('obstacle', (0.9, 0.2, 0.2)), None)])
    name = os.path.splitext(os.path.basename(path))[0]
    with open(out, 'w', encoding='utf-8', newline='\n') as f:
        json.dump(scene.gltf(name), f, separators=(',', ':'))
    return ('%s: %d triangles drawn, %d of collision, %d obstacles; %d tiles not read, %d pieces not '
            'drawn' % (name, len(indices) // 3, faces, marks, missed, len(kinds['cells']['pieces'])))


def main(argv):
    if len(argv) != 3:
        print(__doc__.strip())
        return 2
    source, out = argv[1], argv[2]
    if os.path.isdir(source):
        os.makedirs(out, exist_ok=True)
        names = sorted(n for n in os.listdir(source)
                       if (n.lower().startswith('s') and n.lower().endswith('.dat')) or n.lower().endswith('.arena'))
        jobs = [(os.path.join(source, n), os.path.join(out, os.path.splitext(n)[0] + '.gltf')) for n in names]
    else:
        jobs = [(source, out)]
    code = 0
    for path, target in jobs:
        try:
            print('stage_gltf: ' + export(path, target))
        except (stage_ground.GroundError, ValueError, IndexError, struct.error) as e:
            print('stage_gltf: %s: %s' % (path, e))
            code = 1
    return code


if __name__ == '__main__':
    sys.exit(main(sys.argv))
