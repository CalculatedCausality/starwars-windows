"""Build native model files and optional standalone glTFs from the same poses."""
from io import BytesIO
from json import dumps
from math import isfinite
from struct import pack

from .assault import assault
from .infantry import soldier
from .rig import length, rot
from .walkers import walker

FILES = ('rifleman', 'gunner', 'leader', 'atat', 'atst', 'assault')
FPS = 30


def units():
    for index, filename in enumerate(FILES):
        if filename == 'assault':
            rig, paint = assault()
        else:
            rig, paint = soldier(index) if index < 3 else walker(index == 4)
        atlas = paint.finish()
        for part in rig.parts:
            assert part.vertices and not len(part.vertices) % 3
            part.vertices = [(*p, *normal, *paint.uv(tile, uv)) for p, normal, tile, uv in part.vertices]
        for _, keys, _, _ in rig.clips:
            for frame in keys:
                for key in frame:
                    assert all(map(isfinite, key)) and abs(length(key[3:])-1) < 1e-6
        yield filename, rig, atlas


def native(rig, atlas):
    # Fixed-size records. Parts are in parent-first order. Last sample is
    # always retained, even when it coincides with the first on a loop.
    # The record layout is unchanged. U3D2 carries a larger RGB atlas for
    # the transport; keep existing packs and the five smaller units intact.
    assert atlas.mode == 'RGB'
    magic = {(256, 256): b'U3D1', (1024, 1024): b'U3D2'}[atlas.size]
    out = bytearray(pack('<4sII32s', magic, len(rig.parts), len(rig.clips), rig.name.encode()))
    out.extend(atlas.tobytes())
    for part in rig.parts:
        out.extend(pack('<iI24s', part.parent, len(part.vertices), part.name.encode()))
        for vertex in part.vertices:
            out.extend(pack('<8f', *vertex))
    for name, keys, stride, loop in rig.clips:
        out.extend(pack('<16sIfI', name.encode(), len(keys), stride, loop))
        for frame in keys:
            for key in frame:
                out.extend(pack('<7f', *key))
    return out


def glb(rig, atlas):
    """glTF 2.0, rigid node animation. No external files or extensions."""
    data, views, accessors, nodes, meshes, clips = bytearray(), [], [], [], [], []

    def view(block):
        views.append(dict(buffer=0, byteOffset=len(data), byteLength=len(block)))
        data.extend(block)
        data.extend(bytes(-len(data) % 4))
        return len(views)-1

    def floats(values, bounds=False):
        width = len(values[0])
        block = b''.join(pack(f'<{width}f', *v) for v in values)
        a = dict(bufferView=view(block), count=len(values), componentType=5126,
                 type='SCALAR' if width == 1 else f'VEC{width}')
        if bounds:
            a.update(min=list(map(min, zip(*values))), max=list(map(max, zip(*values))))
        accessors.append(a)
        return len(accessors)-1

    image = BytesIO()
    atlas.save(image, format='PNG')
    bitmap = view(image.getvalue())
    nodes.append(dict(name=rig.name, rotation=rot(x=-1.5707963267948966)))
    for j, part in enumerate(rig.parts):
        attr = dict(POSITION=floats([v[:3] for v in part.vertices], True),
                    NORMAL=floats([v[3:6] for v in part.vertices]),
                    TEXCOORD_0=floats([v[6:8] for v in part.vertices]))
        start = rig.clips[0][1][0][j]
        nodes[part.parent+1].setdefault('children', []).append(j+1)
        nodes.append(dict(name=part.name, mesh=j, translation=start[:3], rotation=start[3:]))
        meshes.append(dict(name=part.name, primitives=[dict(attributes=attr, material=0)]))
    for name, keys, stride, loop in rig.clips:
        times = floats([(i/FPS,) for i in range(len(keys))], True)
        channels, samplers = [], []
        for j, track in enumerate(zip(*keys)):
            for path, section in (('translation', slice(3)), ('rotation', slice(3, 7))):
                values = [key[section] for key in track]
                channels.append(dict(sampler=len(samplers), target=dict(node=j+1, path=path)))
                samplers.append(dict(input=times, output=floats(values), interpolation='LINEAR'))
        clips.append(dict(name=name, channels=channels, samplers=samplers,
                          extras=dict(strideMetres=stride, loop=loop)))
    pbr = dict(baseColorTexture=dict(index=0), metallicFactor=0, roughnessFactor=.86)
    doc = dict(asset=dict(version='2.0', generator='Native units'), scene=0,
               scenes=[dict(nodes=[0])], nodes=nodes, meshes=meshes, animations=clips,
               materials=[dict(doubleSided=True, pbrMetallicRoughness=pbr)],
               textures=[dict(source=0, sampler=0)], samplers=[dict(magFilter=9729, minFilter=9729)],
               images=[dict(bufferView=bitmap, mimeType='image/png')], accessors=accessors,
               bufferViews=views, buffers=[dict(byteLength=len(data))])
    header = dumps(doc, separators=(',', ':'), allow_nan=False).encode()
    header += b' '*(-len(header) % 4)
    return (pack('<4sIII4s', b'glTF', 2, len(header)+len(data)+28, len(header), b'JSON')
            + header + pack('<I4s', len(data), b'BIN\0') + data)


def build(folder, export=None):
    folder.mkdir(parents=True, exist_ok=True)
    if export:
        export.mkdir(parents=True, exist_ok=True)
    for name, rig, atlas in units():
        (folder / f'{name}.unit').write_bytes(native(rig, atlas))
        if export:
            (export / f'{name}.glb').write_bytes(glb(rig, atlas))
        print(rig.name, sum(len(p.vertices)//3 for p in rig.parts), 'triangles,',
              len(rig.parts), 'joints,', len(rig.clips), 'animations')
