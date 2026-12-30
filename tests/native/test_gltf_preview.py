"""The small picture of a model (tools/native_pack/gltf_preview.py)."""
import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[2] / 'tools'))
from native_pack import gltf, gltf_preview  # noqa: E402
from native_pack.gltf import Gltf, Primitive  # noqa: E402

FRONT = [(0, 1, 2), (0, 2, 3)]


def square(z=0.0, size=1.0):
    return [(-size, -size, z), (size, -size, z), (size, size, z), (-size, size, z)]


def at(picture, width, x, y):
    return tuple(picture[4 * (y * width + x):4 * (y * width + x) + 4])


class Preview(unittest.TestCase):
    def draw(self, *primitives, materials=(), **named):
        g = Gltf('test')
        for m in materials:
            m(g)
        g.place('m', g.mesh('m', list(primitives)))
        return gltf_preview.draw(g, 40, 40, turn=0, tilt=0, **named)

    def test_front_and_edges(self):
        red = self.draw(Primitive(square(), FRONT, colours=[(255, 0, 0, 255)] * 4))
        self.assertEqual(at(red, 40, 20, 20), (255, 0, 0, 255))
        self.assertEqual(at(red, 40, 0, 0), (0, 0, 0, 0))
        self.assertEqual(sum(1 for a in red[3::4] if a), 36 * 36)   # the margin: 2.4 of 40 on each side

    def test_nearest_wins(self):
        far, near = [(0, 0, 255, 255)] * 4, [(0, 255, 0, 255)] * 4
        for order in (1, -1):
            two = [Primitive(square(-1), FRONT, colours=far), Primitive(square(1, 0.5), FRONT, colours=near)][::order]
            picture = self.draw(*two)
            self.assertEqual((at(picture, 40, 20, 20), at(picture, 40, 5, 5)), ((0, 255, 0, 255), (0, 0, 255, 255)))

    def test_back_is_not_drawn(self):
        back = [(0, 2, 1), (0, 3, 2)]
        one = lambda both: (lambda g: g.material('m', double_sided=both))
        self.assertIsNone(self.draw(Primitive(square(), back, material=0), materials=[one(False)]))
        self.assertIsNotNone(self.draw(Primitive(square(), back, material=0), materials=[one(True)]))

    def test_texture_the_right_way_up(self):
        texels = bytes([255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 9, 9, 9, 0])   # red, green / blue, clear
        picture = self.draw(Primitive(square(), FRONT, uvs=[(0, 1), (1, 1), (1, 0), (0, 0)], material=0),
                            materials=[lambda g: g.material('m', g.picture('p', 2, 2, texels), 'MASK')])
        self.assertEqual([at(picture, 40, x, y) for x, y in ((10, 10), (30, 10), (10, 30), (30, 30))],
                         [(255, 0, 0, 255), (0, 255, 0, 255), (0, 0, 255, 255), (0, 0, 0, 0)])

    def test_cutoff(self):
        for cutoff, there in ((0.004, 255), (0.5, 0)):
            picture = self.draw(Primitive(square(), FRONT, uvs=[(0, 0)] * 4, material=0),
                                materials=[lambda g: g.material('m', g.picture('p', 1, 1, bytes([255, 255, 255, 60])), 'MASK', cutoff=cutoff)])
            self.assertEqual(picture and at(picture, 40, 20, 20)[3], there or None)

    def test_skin_at_rest(self):
        g = Gltf('test')
        bone = g.node('bone', g.node('model', scale=(0.01,) * 3), translation=(100, 0, 0))
        p = Primitive(square(), FRONT, weights=[[(0, 1.0)]] * 4)
        g.place('m', g.mesh('m', [p]), skin=g.skin('s', [bone], [gltf.IDENTITY]))
        self.assertEqual(at(gltf_preview.draw(g, 40, 40, turn=0, tilt=0), 40, 20, 20), (255, 255, 255, 255))

    def test_nothing(self):
        self.assertIsNone(gltf_preview.draw(Gltf('test'), 8, 8))
        self.assertIsNone(self.draw(Primitive(square(), FRONT, material=0), materials=[lambda g: g.material('SHADOW')],
                                    leave=lambda m: m['name'] == 'SHADOW'))


if __name__ == '__main__':
    unittest.main()
