# SPDX-License-Identifier: MIT
# Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
"""glTF 2.0 files (.glb) of a game's models: meshes, materials, pictures, skeletons, skins and motions, for Blender and
the other tools that read glTF. Nothing here knows a game: a port reads its own game's files and hands over what it
found. The files are the player's, made on their PC from their own disc: never part of the engine, a port or a release.

  g = Gltf('MyPort tools/export.py')
  top = g.node('model', scale=(0.01, 0.01, 0.01))                    # glTF is Y up, in metres
  hip = g.node('hip', top, rotation=(x, y, z, w), translation=(x, y, z))
  skin = g.material('skin', g.picture('skin', width, height, rgba), alpha='MASK')
  body = g.mesh('body', [Primitive(positions, triangles, normals, uvs, colours, weights, skin)])
  g.place('body', body, skin=g.skin('body', [hip, ...], [inverse bind matrix, ...]))
  walk = g.motion('walk')
  walk.track(hip, 'rotation', seconds, quaternions)
  g.write(path)

A mesh's shapes (morph targets, Blender's shape keys: a face's smile, a closed eye) are what each vertex moves by at the
full amount, and a motion's 'weights' how much of each is on:

  face = g.mesh('face', [Primitive(..., shapes=[{vertex: ((dx, dy, dz), (nx, ny, nz)), ...}, ...])], shapes=['smile', ...])
  head = g.place('face', face)
  walk.track(head, 'weights', seconds, [(0.0, ...), (1.0, ...)])   # one a shape, 1 = all of it

Matrices are 3 rows of 4 (rotation and scale, then the translation) of a column-vector transform. Quaternions are
x y z w and turn as glTF's do; a game whose own turn the other way needs them conjugated. A vertex's weights are a list
of (joint, weight), the joint counted in its skin's list; the four heaviest are kept and made to add up to 1.

What glTF readers refuse or draw wrong raises GltfError with the name of the thing: a triangle past the vertices, a
weight outside the skeleton, key times that do not rise, a value that is not a number. skin_problems() looks for skins
that are valid but torn apart, the usual sign of bind matrices or weights read from the wrong place.
"""
import json
import math
import struct
import zlib

FLOAT, U8, U16, U32 = (5126, 'f'), (5121, 'B'), (5123, 'H'), (5125, 'I')
VERTICES, INDICES = 34962, 34963
IDENTITY = ((1.0, 0.0, 0.0, 0.0), (0.0, 1.0, 0.0, 0.0), (0.0, 0.0, 1.0, 0.0))


class GltfError(ValueError):
    pass


# --- matrices, quaternions ---

def matrix(rotation=(0.0, 0.0, 0.0, 1.0), translation=(0.0, 0.0, 0.0), scale=(1.0, 1.0, 1.0)):
    x, y, z, w = rotation
    r = ((1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)),
         (2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)),
         (2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)))
    return tuple((r[i][0] * scale[0], r[i][1] * scale[1], r[i][2] * scale[2], translation[i]) for i in range(3))


def product(a, b):
    return tuple(tuple(sum(a[i][k] * b[k][j] for k in range(3)) + (a[i][3] if j == 3 else 0.0) for j in range(4)) for i in range(3))


def unit(q):
    """The quaternion at length 1; no rotation when it has no length to speak of."""
    length = math.sqrt(sum(c * c for c in q))
    return tuple(c / length for c in q) if 1e-6 < length < 1e6 else (0.0, 0.0, 0.0, 1.0)


def slerp(a, b, t):
    c = sum(x * y for x, y in zip(a, b))
    if c < 0:
        b, c = tuple(-x for x in b), -c
    if c > 0.9999:
        return unit([x + (y - x) * t for x, y in zip(a, b)])
    angle = math.acos(c)
    p, r, s = math.sin((1 - t) * angle), math.sin(t * angle), math.sin(angle)
    return unit([(x * p + y * r) / s for x, y in zip(a, b)])


def _column_major(m):
    return tuple(float(m[i][j]) if i < 3 else float(j == 3) for j in range(4) for i in range(4))


def png(width, height, rgba):
    """An RGBA picture (8 bits each, alpha 255 = opaque) as a PNG."""
    if width <= 0 or height <= 0 or len(rgba) != 4 * width * height:
        raise GltfError(f'picture of {width} x {height}: {len(rgba)} bytes')
    rows = b''.join(b'\0' + bytes(rgba[4 * width * y:4 * width * (y + 1)]) for y in range(height))

    def chunk(name, data):
        return struct.pack('>I', len(data)) + name + data + struct.pack('>I', zlib.crc32(name + data))
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>2I5B', width, height, 8, 6, 0, 0, 0)) +
            chunk(b'IDAT', zlib.compress(rows, 9)) + chunk(b'IEND', b''))


# --- what a model is made of ---

class Primitive:
    """The triangles of a mesh that share a material. triangles: three vertices each, the front counter-clockwise.
    normals, uvs, colours (0..255, RGBA) and weights ([(joint, weight), ...]) are one a vertex, or None. shapes: for each
    shape of the mesh the vertices it moves, {vertex: (what its position changes by, what its normal does or None)}."""

    def __init__(self, positions, triangles, normals=None, uvs=None, colours=None, weights=None, material=None, shapes=None):
        self.positions, self.triangles, self.normals, self.uvs = positions, triangles, normals, uvs
        self.colours, self.weights, self.material, self.shapes = colours, weights, material, shapes

    def joints(self):
        """Four joints and four weights a vertex."""
        joints, weights = [], []
        for listed in self.weights:
            four = sorted((p for p in listed if p[1]), key=lambda p: -p[1])[:4]
            total = sum(w for _, w in four)
            if total <= 0:
                four, total = [(listed[0][0] if listed else 0, 1.0)], 1.0
            four += [(0, 0.0)] * (4 - len(four))
            joints.append(tuple(j for j, _ in four))
            weights.append(tuple(w / total for _, w in four))
        return joints, weights


class Motion:
    """One animation. Times are seconds."""
    PATHS = {'translation': 'VEC3', 'rotation': 'VEC4', 'scale': 'VEC3', 'weights': 'SCALAR'}

    def __init__(self, gltf, name):
        self.gltf, self.name, self.channels, self.samplers, self.taken = gltf, name, [], [], set()

    def track(self, node, path, times, values, tangents=None, step=False):
        """Moves a node's rotation, translation or scale, or the weights of the shapes of the mesh it draws (each value one
        number a shape). tangents: (into the key, out of it) for each key, by the second, for a cubic spline. A key
        repeated at one time is a jump, of which the last one stays."""
        what = f'motion {self.name}, {path} of node {node}'
        if path not in self.PATHS:
            raise GltfError(f'{what}: no such path')
        if not 0 <= node < len(self.gltf.nodes):
            raise GltfError(f'{what}: no such node')
        if (node, path) in self.taken:
            raise GltfError(f'{what}: moved twice')
        if path == 'weights':
            mesh = self.gltf.nodes[node].get('mesh')
            shapes = len(self.gltf.meshes[mesh].get('weights', ())) if mesh is not None else 0
            if not shapes or any(len(row) != shapes for row in [*values, *(side for pair in tangents or () for side in pair)]):
                raise GltfError(f'{what}: values that are not one for each of its mesh\'s {shapes} shapes')
        if not times or len(times) != len(values) or (tangents is not None and len(tangents) != len(times)):
            raise GltfError(f'{what}: {len(times)} times, {len(values)} values')
        if times[0] < 0 or any(b < a for a, b in zip(times, times[1:])):
            raise GltfError(f'{what}: times do not rise')
        # As the file has them: two times apart by less than a float shows are one there too.
        times = struct.unpack(f'<{len(times)}f', struct.pack(f'<{len(times)}f', *times))
        keep = [i for i in range(len(times)) if i + 1 == len(times) or times[i] < times[i + 1]]
        times, values = [times[i] for i in keep], [tuple(values[i]) for i in keep]
        how = 'STEP' if step else 'LINEAR'
        if path == 'rotation':
            if tangents is None:
                values = [unit(v) for v in values]
                for i in range(1, len(values)):   # the short way round
                    if sum(a * b for a, b in zip(values[i - 1], values[i])) < 0:
                        values[i] = tuple(-c for c in values[i])
        if tangents is not None and len(times) > 1:
            how = 'CUBICSPLINE'
            values = [row for i, v in zip(keep, values) for row in (tuple(tangents[i][0]), v, tuple(tangents[i][1]))]
        if path == 'weights':
            values = [w for row in values for w in row]
        g = self.gltf
        self.samplers.append({'input': g._add(what, times, 'SCALAR', bounds=True), 'interpolation': how,
                              'output': g._add(what, values, self.PATHS[path])})
        self.channels.append({'sampler': len(self.samplers) - 1, 'target': {'node': node, 'path': path}})
        self.taken.add((node, path))


class Gltf:
    def __init__(self, generator):
        self.generator, self.blob, self.views, self.accessors = generator, bytearray(), [], []
        self.nodes, self.roots, self.meshes, self.primitives, self.skins, self.motions = [], [], [], [], [], []
        self.pictures, self.materials, self.parents, self.binds, self.placed = [], [], [], [], []

    # --- bytes ---

    def _view(self, data, target=None):
        self.blob += bytes(-len(self.blob) % 4)
        self.views.append({'buffer': 0, 'byteOffset': len(self.blob), 'byteLength': len(data), **({'target': target} if target else {})})
        self.blob += data
        return len(self.views) - 1

    def _add(self, what, rows, kind, component=FLOAT, target=None, bounds=False, normalized=False):
        width = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4, 'MAT4': 16}[kind]
        flat = list(rows) if width == 1 else [c for r in rows for c in r]
        if len(flat) != width * len(rows) or not flat:
            raise GltfError(f'{what}: {len(flat)} numbers for {len(rows)} {kind}')
        if component is FLOAT and not all(map(math.isfinite, flat)):
            raise GltfError(f'{what}: not a number')
        try:
            data = struct.pack(f'<{len(flat)}{component[1]}', *flat)
        except (struct.error, OverflowError) as error:
            raise GltfError(f'{what}: {error}') from None
        a = {'bufferView': self._view(data, target), 'componentType': component[0], 'count': len(rows), 'type': kind}
        if normalized:
            a['normalized'] = True
        if bounds:
            flat = struct.unpack(f'<{len(flat)}f', data)   # as the file has them
            a['min'], a['max'] = [min(flat[c::width]) for c in range(width)], [max(flat[c::width]) for c in range(width)]
        self.accessors.append(a)
        return len(self.accessors) - 1

    # --- the model ---

    def node(self, name, parent=None, rotation=None, translation=None, scale=None, matrix=None):
        """A node under parent (None: at the top); the parent has to be there already. matrix instead of the other
        three, for a node no motion moves."""
        if parent is not None and not 0 <= parent < len(self.nodes):
            raise GltfError(f'node {name}: no parent {parent}')
        if matrix is not None and (rotation or translation or scale):
            raise GltfError(f'node {name}: a matrix and its parts')
        n = {'name': name}
        if matrix is not None:
            n['matrix'] = list(_column_major(matrix))
        if rotation is not None:
            n['rotation'] = [float(c) for c in unit(rotation)]
        if translation is not None:
            n['translation'] = [float(c) for c in translation]
        if scale is not None:
            n['scale'] = [float(c) for c in scale]
        if not all(math.isfinite(c) for v in n.values() if isinstance(v, list) for c in v):
            raise GltfError(f'node {name}: not a number')
        self.nodes.append(n)
        self.parents.append(parent)
        (self.roots if parent is None else self.nodes[parent].setdefault('children', [])).append(len(self.nodes) - 1)
        return len(self.nodes) - 1

    def picture(self, name, width, height, rgba):
        self.pictures.append({'bufferView': self._view(png(width, height, rgba)), 'mimeType': 'image/png', 'name': name})
        return len(self.pictures) - 1

    def material(self, name, picture=None, alpha='OPAQUE', double_sided=False, cutoff=0.5):
        """alpha: OPAQUE, MASK (drawn or not, by the cutoff) or BLEND. Matt, as a console of the time draws."""
        if picture is not None and not 0 <= picture < len(self.pictures):
            raise GltfError(f'material {name}: no picture {picture}')
        if alpha not in ('OPAQUE', 'MASK', 'BLEND'):
            raise GltfError(f'material {name}: alpha {alpha}')
        m = {'name': name, 'pbrMetallicRoughness': {'metallicFactor': 0.0, 'roughnessFactor': 1.0}, 'doubleSided': bool(double_sided)}
        if picture is not None:
            m['pbrMetallicRoughness']['baseColorTexture'] = {'index': picture}
        if alpha != 'OPAQUE':
            m['alphaMode'] = alpha
        if alpha == 'MASK':
            m['alphaCutoff'] = cutoff
        self.materials.append(m)
        return len(self.materials) - 1

    def mesh(self, name, primitives, shapes=()):
        """shapes: the names of its shapes, none of them on at rest. Each primitive lists as many (shapes=[{}, ...] for
        one that a shape leaves alone)."""
        out, shapes = [], list(shapes)
        for p in primitives:
            count = len(p.positions)
            flat = [i for t in p.triangles for i in t]
            if not flat or any(len(t) != 3 for t in p.triangles) or min(flat) < 0 or max(flat) >= count:
                raise GltfError(f'mesh {name}: triangles outside its {count} vertices')
            for what, rows in (('normals', p.normals), ('uvs', p.uvs), ('colours', p.colours), ('weights', p.weights)):
                if rows is not None and len(rows) != count:
                    raise GltfError(f'mesh {name}: {len(rows)} {what} for {count} vertices')
            if p.material is not None and not 0 <= p.material < len(self.materials):
                raise GltfError(f'mesh {name}: no material {p.material}')
            a = {'POSITION': self._add(f'mesh {name}', p.positions, 'VEC3', target=VERTICES, bounds=True)}
            if p.normals is not None:
                a['NORMAL'] = self._add(f'mesh {name}', p.normals, 'VEC3', target=VERTICES)
            if p.uvs is not None:
                a['TEXCOORD_0'] = self._add(f'mesh {name}', p.uvs, 'VEC2', target=VERTICES)
            if p.colours is not None:
                a['COLOR_0'] = self._add(f'mesh {name}', p.colours, 'VEC4', U8, VERTICES, normalized=True)
            if p.weights is not None:
                joints, weights = p.joints()
                a['JOINTS_0'] = self._add(f'mesh {name}: joints', joints, 'VEC4', U16, VERTICES)
                a['WEIGHTS_0'] = self._add(f'mesh {name}', weights, 'VEC4', target=VERTICES)
            entry = {'attributes': a, 'indices': self._add(f'mesh {name}', flat, 'SCALAR', U32, INDICES)}
            if p.material is not None:
                entry['material'] = p.material
            if len(p.shapes or ()) != len(shapes):
                raise GltfError(f'mesh {name}: {len(p.shapes or ())} shapes in a primitive, {len(shapes)} names')
            if shapes:
                entry['targets'] = [self._shape(f'mesh {name}, shape {called}', p, moved) for called, moved in zip(shapes, p.shapes)]
            out.append(entry)
        if not out:
            raise GltfError(f'mesh {name}: empty')
        self.meshes.append({'name': name, 'primitives': out})
        if shapes:   # the names where Blender and three.js look for them
            self.meshes[-1].update(weights=[0.0] * len(shapes), extras={'targetNames': shapes})
        self.primitives.append(list(primitives))
        return len(self.meshes) - 1

    def _shape(self, what, primitive, moved):
        still, count = (0.0, 0.0, 0.0), len(primitive.positions)
        if any(not 0 <= v < count for v in moved):
            raise GltfError(f'{what}: moves a vertex outside the {count}')
        target = {'POSITION': self._add(what, [moved[v][0] if v in moved else still for v in range(count)], 'VEC3',
                                        target=VERTICES, bounds=True)}
        if primitive.normals is not None:
            target['NORMAL'] = self._add(what, [(moved[v][1] or still) if v in moved else still for v in range(count)], 'VEC3',
                                         target=VERTICES)
        return target

    def skin(self, name, joints, binds):
        """The nodes a mesh's weights count, and for each the matrix from the mesh's space to the node's at rest."""
        if not joints or len(joints) != len(binds):
            raise GltfError(f'skin {name}: {len(joints)} joints, {len(binds)} matrices')
        if any(not 0 <= j < len(self.nodes) for j in joints) or len(set(joints)) != len(joints):
            raise GltfError(f'skin {name}: a joint that is no node, or there twice')
        self.skins.append({'name': name, 'joints': list(joints),
                           'inverseBindMatrices': self._add(f'skin {name}', [_column_major(b) for b in binds], 'MAT4')})
        self.binds.append(list(binds))
        return len(self.skins) - 1

    def place(self, name, mesh, parent=None, matrix=None, skin=None):
        """A node that draws a mesh. A skinned one goes to the top: only its joints move it."""
        if not 0 <= mesh < len(self.meshes):
            raise GltfError(f'node {name}: no mesh {mesh}')
        weighted = [p.weights is not None for p in self.primitives[mesh]]
        if skin is None and any(weighted):
            raise GltfError(f'node {name}: weights without a skin')
        if skin is not None:
            if not 0 <= skin < len(self.skins) or parent is not None or matrix is not None or not all(weighted):
                raise GltfError(f'node {name}: a skin needs weights, and no parent or matrix')
            count = len(self.skins[skin]['joints'])
            if any(not 0 <= j < count for p in self.primitives[mesh] for v in p.weights for j, w in v if w):
                raise GltfError(f'node {name}: weight outside the skeleton ({count} joints)')
        at = self.node(name, parent, matrix=matrix)
        self.nodes[at]['mesh'] = mesh
        if skin is not None:
            self.nodes[at]['skin'] = skin
            self.placed.append((name, mesh, skin))
        return at

    def motion(self, name):
        self.motions.append(Motion(self, name))
        return self.motions[-1]

    # --- looking at it ---

    def world(self):
        """Each node's matrix at rest, parents included."""
        out = []
        for n, parent in zip(self.nodes, self.parents):
            m = n.get('matrix')
            m = (tuple(tuple(m[4 * j + i] for j in range(4)) for i in range(3)) if m else
                 matrix(n.get('rotation', (0, 0, 0, 1)), n.get('translation', (0, 0, 0)), n.get('scale', (1, 1, 1))))
            out.append(m if parent is None else product(out[parent], m))
        return out

    def skin_problems(self, times=4.0):
        """What looks torn: a skinned mesh whose rest pose is more than `times` as large as the mesh itself. The scale of
        what is above all of the skin's joints does not count."""
        world, out = self.world(), []
        for name, mesh, skin in self.placed:
            joints, top = self.skins[skin]['joints'], None
            chains = [self._chain(j) for j in joints]
            for step in zip(*chains):
                if len(set(step)) != 1 or step[0] in joints:
                    break
                top = step[0]
            scale = max(math.sqrt(sum(world[top][i][c] ** 2 for i in range(3))) for c in range(3)) if top is not None else 1.0
            pose = [product(world[j], b) for j, b in zip(joints, self.binds[skin])]
            low, high = [math.inf] * 6, [-math.inf] * 6
            for p in self.primitives[mesh]:
                for at, four, share in zip(p.positions, *p.joints()):
                    q = [sum(w * (sum(pose[j][i][k] * at[k] for k in range(3)) + pose[j][i][3]) for j, w in zip(four, share) if w)
                         for i in range(3)] + list(at)
                    low, high = [min(a, b) for a, b in zip(low, q)], [max(a, b) for a, b in zip(high, q)]
            size = [max(high[i + o] - low[i + o] for i in range(3)) for o in (0, 3)]
            if size[0] > times * scale * size[1] > 0:
                out.append(f'{name}: {size[0] / scale:.4g} across at rest, its mesh {size[1]:.4g}')
        return out

    def _chain(self, node):
        out = [node]
        while self.parents[out[-1]] is not None:
            out.append(self.parents[out[-1]])
        return out[::-1]

    # --- the file ---

    def document(self):
        d = {'asset': {'version': '2.0', 'generator': self.generator}}
        if self.roots:
            d.update(scene=0, scenes=[{'nodes': self.roots}])
        motions = [{'name': m.name, 'channels': m.channels, 'samplers': m.samplers} for m in self.motions if m.channels]
        # glTF has no empty lists: what a model does not have is not named.
        for name, rows in (('nodes', self.nodes), ('meshes', self.meshes), ('materials', self.materials), ('images', self.pictures),
                           ('skins', self.skins), ('animations', motions), ('accessors', self.accessors), ('bufferViews', self.views)):
            if rows:
                d[name] = rows
        if self.pictures:
            d['samplers'] = [{'wrapS': 10497, 'wrapT': 10497}]
            d['textures'] = [{'sampler': 0, 'source': i} for i in range(len(self.pictures))]
        if self.blob:
            d['buffers'] = [{'byteLength': len(self.blob)}]
        return d

    def encode(self):
        self.blob += bytes(-len(self.blob) % 4)
        text = json.dumps(self.document(), separators=(',', ':'), allow_nan=False).encode()
        text += b' ' * (-len(text) % 4)
        chunks = struct.pack('<I4s', len(text), b'JSON') + text
        if self.blob:
            chunks += struct.pack('<I4s', len(self.blob), b'BIN\0') + self.blob
        return struct.pack('<4sII', b'glTF', 2, 12 + len(chunks)) + chunks

    def write(self, path):
        data = self.encode()   # whole before the file is touched
        with open(path, 'wb') as f:
            f.write(data)
