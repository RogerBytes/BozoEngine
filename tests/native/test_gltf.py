"""The glTF writer (tools/native_pack/gltf.py): the file read back by hand, and what it refuses."""
import json
import math
import pathlib
import struct
import sys
import unittest
import zlib

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[2] / 'tools'))
from native_pack import gltf  # noqa: E402
from native_pack.gltf import Gltf, GltfError, Primitive  # noqa: E402

SQUARE = [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (1.0, 1.0, 0.0), (0.0, 1.0, 0.0)]
FACES = [(0, 1, 2), (0, 2, 3)]


def parse(data):
    magic, version, size = struct.unpack_from('<4sII', data)
    assert (magic, version, size) == (b'glTF', 2, len(data))
    length, kind = struct.unpack_from('<I4s', data, 12)
    assert kind == b'JSON' and length % 4 == 0
    document, at, blob = json.loads(data[20:20 + length]), 20 + length, b''
    if at < len(data):
        length, kind = struct.unpack_from('<I4s', data, at)
        assert kind == b'BIN\0' and at + 8 + length == len(data)
        blob = data[at + 8:]
    return document, blob


def rows(document, blob, index):
    a = document['accessors'][index]
    v = document['bufferViews'][a['bufferView']]
    code, size = {5126: ('f', 4), 5121: ('B', 1), 5123: ('H', 2), 5125: ('I', 4)}[a['componentType']]
    width = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4, 'MAT4': 16}[a['type']]
    assert v['byteOffset'] % 4 == 0 and v['byteLength'] == size * width * a['count']
    flat = struct.unpack_from(f"<{width * a['count']}{code}", blob, v['byteOffset'])
    return [flat[i:i + width] for i in range(0, len(flat), width)]


def arm(bind=((1, 0, 0, 0), (0, 1, 0, -10), (0, 0, 1, 0))):
    """Two joints, the second 10 above the first, a square on each half; under a node that scales by 0.01."""
    g = Gltf('test')
    top = g.node('model', scale=(0.01,) * 3)
    low = g.node('low', top)
    high = g.node('high', low, translation=(0, 10, 0))
    p = Primitive([(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (1.0, 12.0, 0.0), (0.0, 12.0, 0.0)], FACES,
                  weights=[[(0, 1.0)], [(0, 1.0)], [(0, 1.0), (1, 3.0)], [(1, 1.0)]])
    g.place('arm', g.mesh('arm', [p]), skin=g.skin('arm', [low, high], [gltf.IDENTITY, bind]))
    return g, low, high


class Writing(unittest.TestCase):
    def test_mesh_and_picture(self):
        g = Gltf('test')
        texels = bytes(range(16))
        m = g.material('m', g.picture('p', 2, 2, texels), alpha='MASK', double_sided=True)
        mesh = g.mesh('square', [Primitive(SQUARE, FACES, [(0.0, 0.0, 1.0)] * 4, [(0.0, 0.0)] * 4, [(255, 0, 0, 128)] * 4, None, m)])
        g.place('square', mesh, matrix=gltf.matrix(translation=(1, 2, 3)))
        d, blob = parse(g.encode())
        p = d['meshes'][0]['primitives'][0]
        self.assertEqual(rows(d, blob, p['attributes']['POSITION']), SQUARE)
        self.assertEqual(rows(d, blob, p['attributes']['COLOR_0']), [(255, 0, 0, 128)] * 4)
        self.assertEqual([i for i, in rows(d, blob, p['indices'])], [0, 1, 2, 0, 2, 3])
        box = d['accessors'][p['attributes']['POSITION']]
        self.assertEqual((box['min'], box['max']), ([0, 0, 0], [1, 1, 0]))
        self.assertEqual(d['nodes'][0]['matrix'][12:], [1, 2, 3, 1])
        self.assertEqual((d['materials'][0]['alphaMode'], d['materials'][0]['doubleSided']), ('MASK', True))
        v = d['bufferViews'][d['images'][d['textures'][0]['source']]['bufferView']]
        png = blob[v['byteOffset']:v['byteOffset'] + v['byteLength']]
        at = png.index(b'IDAT')
        raw = zlib.decompress(png[at + 4:at + 4 + struct.unpack('>I', png[at - 4:at])[0]])
        self.assertEqual(raw, b'\0' + texels[:8] + b'\0' + texels[8:])

    def test_no_empty_lists(self):
        g = Gltf('test')
        g.place('square', g.mesh('square', [Primitive(SQUARE, FACES)]))
        g.motion('nothing moves')
        d, _ = parse(g.encode())
        self.assertFalse([k for k in d if d[k] == []])
        self.assertFalse({'materials', 'textures', 'images', 'samplers', 'skins', 'animations'} & set(d))
        parse(Gltf('nothing').encode())

    def test_skin(self):
        g, low, high = arm()
        d, blob = parse(g.encode())
        a = d['meshes'][0]['primitives'][0]['attributes']
        self.assertEqual(rows(d, blob, a['JOINTS_0'])[2], (1, 0, 0, 0))
        self.assertEqual(rows(d, blob, a['WEIGHTS_0'])[2], (0.75, 0.25, 0, 0))
        self.assertEqual(rows(d, blob, d['skins'][0]['inverseBindMatrices'])[1][12:], (0, -10, 0, 1))
        self.assertEqual(d['skins'][0]['joints'], [low, high])
        self.assertIn(d['nodes'].index(next(n for n in d['nodes'] if 'skin' in n)), d['scenes'][0]['nodes'])

    def test_heaviest_four(self):
        joints, weights = Primitive(SQUARE, FACES, weights=[[(0, 1), (1, 5), (2, 2), (3, 2), (4, 1)], [], [(3, 0.0)], [(2, 1)]]).joints()
        self.assertEqual((joints[0], weights[0]), ((1, 2, 3, 0), (0.5, 0.2, 0.2, 0.1)))
        self.assertEqual((joints[1:3], weights[1:3]), ([(0, 0, 0, 0), (3, 0, 0, 0)], [(1, 0, 0, 0)] * 2))

    def test_motion(self):
        g, low, high = arm()
        m = g.motion('m')
        m.track(high, 'translation', [0, 1, 1, 2], [(0, 0, 0), (1, 0, 0), (2, 0, 0), (3, 0, 0)])
        m.track(high, 'rotation', [0, 1], [(0, 0, 0, 2), (0, 0, 0, -1)])
        m.track(low, 'scale', [0, 1], [(1, 1, 1), (2, 2, 2)], tangents=[((0,) * 3, (5,) * 3), ((6,) * 3, (0,) * 3)])
        d, blob = parse(g.encode())
        move, turn, grow = d['animations'][0]['samplers']
        self.assertEqual(rows(d, blob, move['input']), [(0,), (1,), (2,)])
        self.assertEqual(rows(d, blob, move['output']), [(0, 0, 0), (2, 0, 0), (3, 0, 0)])
        self.assertEqual(rows(d, blob, turn['output']), [(0, 0, 0, 1)] * 2)
        self.assertEqual(grow['interpolation'], 'CUBICSPLINE')
        self.assertEqual(rows(d, blob, grow['output']), [(0,) * 3, (1,) * 3, (5,) * 3, (6,) * 3, (2,) * 3, (0,) * 3])

    def test_shapes(self):
        g = Gltf('test')
        parts = [Primitive(SQUARE, FACES, [(0.0, 0.0, 1.0)] * 4, shapes=[{2: ((0, 0, 5), (0, 1, 0)), 0: ((1, 0, 0), None)}, {}]),
                 Primitive(SQUARE, FACES, shapes=[{}, {3: ((0, -2, 0), None)}])]
        face = g.place('face', g.mesh('face', parts, ['smile', 'blink']))
        m = g.motion('m')
        m.track(face, 'weights', [0, 1], [(0, 0), (1, 0.5)])
        g.motion('n').track(face, 'weights', [0, 1], [(0, 0), (1, 0.5)], tangents=[((1, 2), (3, 4)), ((5, 6), (7, 8))])
        d, blob = parse(g.encode())
        mesh = d['meshes'][0]
        self.assertEqual((mesh['weights'], mesh['extras']), ([0, 0], {'targetNames': ['smile', 'blink']}))
        smile, blink = mesh['primitives'][0]['targets']
        self.assertEqual(rows(d, blob, smile['POSITION']), [(1, 0, 0), (0, 0, 0), (0, 0, 5), (0, 0, 0)])
        self.assertEqual(rows(d, blob, smile['NORMAL']), [(0, 0, 0), (0, 0, 0), (0, 1, 0), (0, 0, 0)])
        self.assertEqual(d['accessors'][smile['POSITION']]['max'], [1, 0, 5])
        self.assertEqual(rows(d, blob, blink['POSITION']), [(0, 0, 0)] * 4)
        self.assertEqual(rows(d, blob, mesh['primitives'][1]['targets'][1]['POSITION'])[3], (0, -2, 0))
        self.assertNotIn('NORMAL', mesh['primitives'][1]['targets'][1])
        line, curve = (a['samplers'][0] for a in d['animations'])
        self.assertEqual(d['animations'][0]['channels'][0]['target'], {'node': face, 'path': 'weights'})
        self.assertEqual(rows(d, blob, line['output']), [(0,), (0,), (1,), (0.5,)])
        self.assertEqual([v for v, in rows(d, blob, curve['output'])], [1, 2, 0, 0, 3, 4, 5, 6, 1, 0.5, 7, 8])

    def test_torn_skin(self):
        self.assertEqual(arm()[0].skin_problems(), [])
        self.assertEqual(len(arm(((1, 0, 0, 0), (0, 1, 0, 500), (0, 0, 1, 0)))[0].skin_problems()), 1)

    def test_maths(self):
        half = math.sqrt(0.5)
        turned = gltf.product(gltf.matrix((0, 0, half, half), (5, 0, 0)), gltf.matrix(translation=(1, 0, 0)))
        for a, b in zip([r[3] for r in turned], (5, 1, 0)):
            self.assertAlmostEqual(a, b)
        for a, b in zip(gltf.slerp((0, 0, 0, 1), (0, 0, -1, 0), 0.5), (0, 0, -half, half)):
            self.assertAlmostEqual(a, b)
        self.assertEqual(gltf.unit((0, 0, 0, 0)), (0, 0, 0, 1))


class Refusing(unittest.TestCase):
    def refuses(self, call, *args, **named):
        with self.assertRaises(GltfError):
            call(*args, **named)

    def test_refusals(self):
        g, low, high = arm()
        self.refuses(g.mesh, 'm', [Primitive(SQUARE, [(0, 1, 4)])])
        self.refuses(g.mesh, 'm', [Primitive(SQUARE, [])])
        self.refuses(g.mesh, 'm', [])
        self.refuses(g.mesh, 'm', [Primitive(SQUARE, FACES, uvs=[(0, 0)])])
        self.refuses(g.mesh, 'm', [Primitive([(0, 0, math.nan)] * 4, FACES)])
        self.refuses(g.mesh, 'm', [Primitive(SQUARE, FACES, colours=[(256, 0, 0, 0)] * 4)])
        self.refuses(g.mesh, 'm', [Primitive(SQUARE, FACES, material=0)])
        self.refuses(g.skin, 's', [low, low], [gltf.IDENTITY] * 2)
        self.refuses(g.skin, 's', [low], [])
        self.refuses(g.node, 'n', 99)
        self.refuses(g.picture, 'p', 2, 2, bytes(15))
        far = g.mesh('far', [Primitive(SQUARE, FACES, weights=[[(2, 1.0)]] * 4)])
        self.refuses(g.place, 'far', far, skin=0)
        self.refuses(g.place, 'far', far)
        self.refuses(g.mesh, 'm', [Primitive(SQUARE, FACES, shapes=[{}])])
        self.refuses(g.mesh, 'm', [Primitive(SQUARE, FACES)], ['smile'])
        self.refuses(g.mesh, 'm', [Primitive(SQUARE, FACES, shapes=[{4: ((0, 0, 0), None)}])], ['smile'])
        m = g.motion('m')
        plain = g.place('plain', g.mesh('plain', [Primitive(SQUARE, FACES)]))
        face = g.place('face', g.mesh('face', [Primitive(SQUARE, FACES, shapes=[{}])], ['smile']))
        self.refuses(m.track, plain, 'weights', [0], [()])
        self.refuses(m.track, high, 'weights', [0], [(1,)])
        self.refuses(m.track, face, 'weights', [0], [(1, 1)])
        self.refuses(m.track, high, 'rotation', [1, 0], [(0, 0, 0, 1)] * 2)
        self.refuses(m.track, high, 'rotation', [-1, 0], [(0, 0, 0, 1)] * 2)
        self.refuses(m.track, high, 'rotation', [], [])
        m.track(high, 'rotation', [0], [(0, 0, 0, 1)])
        self.refuses(m.track, high, 'rotation', [0], [(0, 0, 0, 1)])


if __name__ == '__main__':
    unittest.main()
