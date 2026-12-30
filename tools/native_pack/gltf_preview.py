# SPDX-License-Identifier: MIT
# Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
"""A small picture of a model before it is written as glTF, for a list a player picks from: drawn here in plain Python (no
graphics card, nothing to install), at rest, seen from the front and a little from above, lit from the viewer's side.

  rgba = gltf_preview.draw(g, 256, 256)        # g: a gltf.Gltf with its meshes placed; None when it draws nothing
"""
import math
import struct
import zlib

from . import gltf


def _texels(data):
    """(width, height, rows of RGBA bytes) of a picture gltf.png made."""
    width, height = struct.unpack_from('>2I', data, 16)
    at, packed = 8, b''
    while at < len(data):
        size, = struct.unpack_from('>I', data, at)
        if data[at + 4:at + 8] == b'IDAT':
            packed += data[at + 8:at + 8 + size]
        at += 12 + size
    raw, stride = zlib.decompress(packed), 4 * width + 1
    return width, height, [raw[stride * y + 1:stride * (y + 1)] for y in range(height)]


def _placed(g):
    """(corner positions at rest, primitive) for everything the model draws."""
    world, out = g.world(), []
    for at, node in enumerate(g.nodes):
        if 'mesh' not in node:
            continue
        pose = None
        if 'skin' in node:
            pose = [gltf.product(world[j], b) for j, b in zip(g.skins[node['skin']]['joints'], g.binds[node['skin']])]
        for p in g.primitives[node['mesh']]:
            if pose is None:
                m = world[at]
                spots = [tuple(sum(m[i][k] * v[k] for k in range(3)) + m[i][3] for i in range(3)) for v in p.positions]
            else:
                spots = []
                for v, four, share in zip(p.positions, *p.joints()):
                    x = y = z = 0.0
                    for j, w in zip(four, share):
                        if w:
                            a, b, c = pose[j]
                            x += w * (a[0] * v[0] + a[1] * v[1] + a[2] * v[2] + a[3])
                            y += w * (b[0] * v[0] + b[1] * v[1] + b[2] * v[2] + b[3])
                            z += w * (c[0] * v[0] + c[1] * v[1] + c[2] * v[2] + c[3])
                    spots.append((x, y, z))
            out.append((spots, p))
    return out


def draw(g, width, height, turn=0.45, tilt=0.12, margin=0.06, leave=None):
    """RGBA bytes, clear where the model is not, or None when nothing shows. turn, tilt: radians the viewer goes round to
    the side and up. leave: material -> True for what is not to be drawn (a shadow under the feet)."""
    parts = [(s, p) for s, p in _placed(g) if not (leave and p.material is not None and leave(g.materials[p.material]))]
    ct, st, cu, su = math.cos(turn), math.sin(turn), math.cos(tilt), math.sin(tilt)
    seen, box = [], [math.inf, math.inf, -math.inf, -math.inf]
    for spots, p in parts:
        turned = []
        for x, y, z in spots:
            if not (abs(x) < 1e6 and abs(y) < 1e6 and abs(z) < 1e6):
                turned.append(None)
                continue
            across, back = x * ct - z * st, x * st + z * ct
            turned.append((across, y * cu - back * su, y * su + back * cu))
        for v in {i for t in p.triangles for i in t}:
            if turned[v]:
                box = [min(box[0], turned[v][0]), min(box[1], turned[v][1]), max(box[2], turned[v][0]), max(box[3], turned[v][1])]
        seen.append((turned, p))
    wide, tall = box[2] - box[0], box[3] - box[1]
    if not (wide >= 0 and tall >= 0 and max(wide, tall) > 0):
        return None
    scale = (1 - 2 * margin) * min(width / wide if wide else math.inf, height / tall if tall else math.inf)
    left, top = width / 2 - scale * (box[0] + box[2]) / 2, height / 2 + scale * (box[1] + box[3]) / 2
    out, depth, textures = bytearray(4 * width * height), [-math.inf] * (width * height), {}
    # What lets light through goes over what does not.
    for later in (False, True):
        for turned, p in seen:
            material = g.materials[p.material] if p.material is not None else {}
            blended = material.get('alphaMode') == 'BLEND'
            if blended != later:
                continue
            picture = material.get('pbrMetallicRoughness', {}).get('baseColorTexture', {}).get('index')
            if picture is not None and picture not in textures:
                view = g.views[g.pictures[picture]['bufferView']]
                textures[picture] = _texels(bytes(g.blob[view['byteOffset']:view['byteOffset'] + view['byteLength']]))
            texture = textures.get(picture) if p.uvs is not None else None
            least = max(1, 255 * material.get('alphaCutoff', 0.5)) if material.get('alphaMode') == 'MASK' else 1
            for a, b, c in p.triangles:
                pa, pb, pc = turned[a], turned[b], turned[c]
                if pa and pb and pc:
                    _triangle(out, depth, width, height, [(left + scale * q[0], top - scale * q[1], q[2]) for q in (pa, pb, pc)],
                              [p.uvs[i] for i in (a, b, c)] if texture else None, texture,
                              [p.colours[i] for i in (a, b, c)] if p.colours is not None else None, least, blended,
                              material.get('doubleSided', True), scale)
    return bytes(out) if any(out[3::4]) else None


def _triangle(out, depth, width, height, corners, uvs, texture, colours, least, blended, both, scale):
    (ax, ay, az), (bx, by, bz), (cx, cy, cz) = corners
    area = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay)
    if abs(area) < 1e-9 or (area > 0 and not both):   # on the screen, y down: a front goes round the other way
        return
    # The side's own light: it is brightest where it faces the viewer.
    zx = ((bz - az) * (cy - ay) - (cz - az) * (by - ay)) / area * scale
    zy = ((cz - az) * (bx - ax) - (bz - az) * (cx - ax)) / area * scale
    light = 0.55 + 0.45 / math.sqrt(1 + zx * zx + zy * zy)
    for y in range(max(0, math.ceil(min(ay, by, cy) - 0.5)), min(height - 1, math.floor(max(ay, by, cy) - 0.5)) + 1):
        for x in range(max(0, math.ceil(min(ax, bx, cx) - 0.5)), min(width - 1, math.floor(max(ax, bx, cx) - 0.5)) + 1):
            px, py = x + 0.5, y + 0.5
            u = ((bx - px) * (cy - py) - (cx - px) * (by - py)) / area
            v = ((cx - px) * (ay - py) - (ax - px) * (cy - py)) / area
            w = 1.0 - u - v
            if u < 0 or v < 0 or w < 0:
                continue
            at, z = y * width + x, u * az + v * bz + w * cz
            if z <= depth[at]:
                continue
            r = gr = bl = al = 255.0
            if texture:
                tw, th, rows = texture
                s = int((u * uvs[0][0] + v * uvs[1][0] + w * uvs[2][0]) * tw // 1) % tw
                t = int((u * uvs[0][1] + v * uvs[1][1] + w * uvs[2][1]) * th // 1) % th
                r, gr, bl, al = rows[t][4 * s:4 * s + 4]
            if colours:
                r, gr, bl, al = (q * (u * i + v * j + w * k) / 255 for q, i, j, k in zip((r, gr, bl, al), *colours))
            if al < least:
                continue
            o = 4 * at
            share = al / 255 if blended else 1.0
            for k, q in enumerate((r, gr, bl)):
                out[o + k] = min(255, int(q * light * share + out[o + k] * (1 - share)))
            out[o + 3] = max(out[o + 3], int(255 * share))
            if not blended:
                depth[at] = z
