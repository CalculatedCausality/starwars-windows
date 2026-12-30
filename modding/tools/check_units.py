"""Read-only regression checks. Run with -B; --export DIR also checks existing GLBs."""
import argparse
from math import acos, degrees, dist, isfinite
from pathlib import Path
from struct import pack, unpack
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import units
from units.rig import add, cross, dot, length, mul, rotate, sub, unit
from units.transport_paint import PAD, PANELS


def check(condition, where):
    if not condition:
        raise ValueError(where)


def transport_panels(atlas):
    """Map each occupied 64px block to one padded region of the texture."""
    blocks = {}
    for name, (x, y, cols, rows) in PANELS.items():
        for i in range(x, x+cols):
            for j in range(y, y+rows):
                check(0 <= i < 16 and 0 <= j < 16 and (i, j) not in blocks, name+' overlap/bounds')
                blocks[i, j] = name
        left, top, right, bottom = x*64, y*64, (x+cols)*64, (y+rows)*64
        for i in (left, right-1):
            for j in (top, bottom-1):
                inner = (i+PAD if i == left else i-PAD, j+PAD if j == top else j-PAD)
                check(atlas.getpixel((i, j)) == atlas.getpixel(inner), name+' unpadded corner')
        if name in ('thigh', 'shin', 'greave', 'belly', 'hub'):
            tile = atlas.crop((left+PAD, top+PAD, right-PAD, bottom-PAD))
            check(min(tile.size) >= 100 and tile.getcolors(32) is None, name+' detail lost')
    return blocks


def geometry(rig, atlas):
    large = rig.name == 'AT-AT'
    size = 1024 if large else 256
    check(atlas.mode == 'RGB' and atlas.size == (size, size), rig.name+' atlas')
    blocks = transport_panels(atlas) if large else None
    expected = {'Hull': {'belly', 'axle', 'fore', 'aft', 'door'},
                'Thigh': {'thigh', 'brace'}, 'Shin': {'shin', 'greave', 'rod', 'hub', 'drum'},
                'Foot': {'hub', 'ankle', 'tread', 'collar'}}
    points = {}
    for i, part in enumerate(rig.parts):
        check(part.name not in points and (-1 == part.parent if not i else 0 <= part.parent < i),
              f'{part.name}: duplicate or invalid parent {part.parent}')
        vertices = part.vertices
        check(vertices and len(vertices) % 3 == 0, part.name)
        points[part.name] = set()
        panels = set()
        for j in range(0, len(vertices), 3):
            tri = vertices[j:j+3]
            where = f'{part.name} triangle {j//3}'
            a, b, c = tri
            normal = cross(sub(b[:3], a[:3]), sub(c[:3], a[:3]))
            check(length(normal) > 1e-9, where+' collapsed')
            u, v = sub(b[6:], a[6:]), sub(c[6:], a[6:])
            check(abs(u[0]*v[1]-u[1]*v[0]) > 1e-9, where+' collapsed UV')
            tiles = set()
            for p in tri:
                check(len(p) == 8 and all(map(isfinite, p)) and
                      all(.5 <= x*size <= size-.5 for x in p[6:]) and
                      dist(unit(normal), p[3:6]) < 1e-5, where+' normal/UV/position')
                if large:
                    s, t = p[6]*size, p[7]*size
                    name = blocks.get((int(s)//64, int(t)//64))
                    check(name is not None, where+' unused block')
                    x, y, cols, rows = PANELS[name]
                    check(PAD+.5 <= s-64*x <= 64*cols-PAD-.5 and
                          PAD+.5 <= t-64*y <= 64*rows-PAD-.5, where+' UV in padding')
                    tiles.add(name)
                else:
                    tiles.add((int(p[6]*8), int(p[7]*8)))
                points[part.name].add(p[:3])
            check(len(tiles) == 1, where+' crosses texture regions')
            panels.update(tiles)
        if large:
            check(expected.get(part.name.split('.')[0], set()) <= panels, part.name+' missing artwork')
    return points


def world_pose(parts, frame):
    world = {}
    for part, key in zip(parts, frame):
        p, q = key[:3], key[3:]
        if part.parent >= 0:
            origin, base = world[parts[part.parent].name]
            p, q = add(origin, rotate(base, p)), mul(base, q)
        world[part.name] = p, q
    return world


def helmet_shape(rig, atlas):
    """Check the actual exported silhouette and lens coverage in local space."""
    head = rig.parts[rig.index['Helmet']].vertices
    # The visor is a dark, wide lens with a narrow stem below. A uniform band
    # around a round helmet (the old silhouette) must fail this check.
    dark = []
    for i in range(0, len(head), 3):
        tri = head[i:i+3]
        u, v = (int(sum(a[j] for a in tri)*256/3) for j in (6, 7))
        if max(atlas.getpixel((u, v))) < 65:
            dark.extend((x, z) for x, y, z, *_ in tri if y > .10)
    eye = [abs(x) for x, z in dark if .145 < z < .181]
    stem = [abs(x) for x, z in dark if .105 < z < .142]
    check(eye and stem and max(eye) > .09 and .01 < max(stem) < .03,
          rig.name+' visor profile')
    fin = [(x, y) for x, y, z, *_ in head if z > .31 and abs(x) < .09]
    check(fin and max(abs(x) for x, y in fin) < .018 and min(y for x, y in fin) < -.12,
          rig.name+' dorsal fin')


def floor(points, at, q):
    x, y, z, w = q
    a, b, c = 2*(x*z-w*y), 2*(y*z+w*x), 1-2*(x*x+y*y)
    return at[2]+min(a*i+b*j+c*k for i, j, k in points)


def motion(model, rig, points, clip):
    mode, keys, stride, loop = clip
    large, small = model == 'atat', model == 'atst'
    assault = model == 'assault'
    human = not (large or small)
    run = mode == 'Run'
    expected = (8.24 if large else 4.062 if small else 1.21) if mode == 'Walk' else 2.26 if run else 0
    check(stride == expected and loop == (mode not in ('Fall', 'Kneel')), mode+' metadata')
    frames = len(keys)-1
    check(frames > 1 and all(len(k) == len(points) for k in keys), mode+' samples')
    if loop:
        check(max(map(dist, keys[0], keys[-1])) < 1e-5, mode+' seam')
    # Distances in metres. Test serialized precision, including halfway between keys.
    tracks = {p.name: [] for p in rig.parts if p.name.startswith(('Barrel', 'Cannon.'))}
    feet = [name for name in points if name.startswith(('Foot.', 'Boot.'))]
    check(len(feet) == (4 if large else 2) and len(tracks) == (1 if human else 2), mode+' limbs')
    contact = .75 if large else .576 if small else .34 if run else .56
    lift = 1.21 if large else .648 if small else .257 if run else .116
    limits = {'ground m': .005 if human else .02, 'plant m': .005 if human else .02,
              'turn deg/frame': 30, 'grip m': .01}
    peaks = {}
    yaw = []

    def record(metric, value, name):
        if value > peaks.get(metric, (0,))[0]:
            peaks[metric] = value, name, frame

    samples = [[unpack('<7f', pack('<7f', *k)) for k in row] for row in keys]
    previous = None
    for tick in range(2*frames+1):
        frame = tick/2
        row = samples[tick//2]
        if tick % 2:
            row = [(*((x+y)/2 for x, y in zip(a[:3], b[:3])), *unit(add(a[3:], b[3:])))
                   for a, b in zip(row, samples[tick//2+1])]
        world = world_pose(rig.parts, row)
        if assault and mode == 'Idle' and not tick:
            def highest(name):
                p, q = world[name]
                return max(p[2]+rotate(q, v)[2] for v in points[name])
            # The reference has the head recessed in the shoulders and the
            # gun raised above it. Measure the crown, not the tip of the gun.
            height = highest('Sensor')
            check(2.13 <= height <= 2.17 and 0 < height-highest('Torso') < .055,
                  f'B2 head and shoulder heights {height} / {highest("Torso")}')
            check(.08 < highest('Barrel')-height < .2, 'B2 raised wrist')
            rim = [p for p in points['Barrel'] if p[1] == 0]
            check(len(rim) == 16 and max(p[1] for p in points['Barrel']) == 0 and
                  all(abs(dist((abs(x), z), (.034, 0))-.031) < 1e-6 for x, _, z in rim),
                  'B2 twin muzzle origin')
        if assault and mode == 'Fire':
            at, q = world['Barrel']
            check(frames == 45, 'assault fire duration')
            if frame in (12, 18, 24):
                check(.32 < at[0] < .45 and at[1] > .95 and 1.8 < at[2] < 2.05 and
                      dist(rotate(q, (0, 1, 0)), (0, 1, 0)) < 1e-5, 'assault shot aim')
            if not tick % 2:
                recoil = (.06, .06*20/27, .06*7/27)
                travel = sum(recoil[int(frame-shot)-1] for shot in (12, 18, 24)
                             if 1 <= frame-shot <= 3)
                check(abs(row[rig.index['Barrel']][1]-(.57-travel)) < 1e-5,
                      f'assault recoil @{frame}')
        if mode == 'Scan':
            yaw.append(rotate(world['Head' if large else 'Cab'][1], (0, 1, 0))[0])
        for part, key in zip(rig.parts, row):
            name = part.name
            at, q = world[name]
            where = f'{mode} {name} @{frame:g}'
            check(all(map(isfinite, key)) and abs(length(q)-1) < 1e-5, where+' transform')
            record('ground m', -floor(points[name], at, q), name)
            if previous and not tick % 2:
                for a, b in ((previous[name][1], q), (samples[tick//2-1][rig.index[name]][3:], key[3:])):
                    check(dot(a, b) >= 0, where+' quaternion flip')
                    record('turn deg/frame', degrees(2*acos(min(1, dot(a, b)))), name)
            if name in tracks:
                tracks[name].append(key[1])
                check(dist(key[3:], (0, 0, 0, 1)) < 1e-5 and
                      dist(key[:3:2], samples[0][rig.index[name]][:3:2]) < 1e-5, where+' barrel axis')
            if name.startswith('Glove.'):
                grip, gun = world['Blaster']
                target = add(grip, rotate(gun, (0, .235 if name.endswith('L') else 0, -.028)))
                record('grip m', dist(at, target), name)
            if name.startswith(('Shin.', 'Foot.', 'Boot.', 'Vambrace.', 'Glove.', 'Forearm.')) or (
                    small and name.startswith('Thigh.')):
                parent = rig.parts[part.parent].name.split('.')[0]
                size = {'Thigh': 6.03 if large else 2.67 if small else .54 if assault else .464,
                        'Shin': 5.81 if large else 2.61 if small else .55 if assault else .461,
                        'Crank': 1.42, 'Bicep': .321, 'Vambrace': .292, 'Arm': .418}[parent]
                check(dist(key[:3], (0, 0, -size)) < 1e-5, where+' joint detached')
        if not tick % 2:
            previous = world
        for foot in feet:
            at, q = world[foot]
            side = 1 if foot.endswith('R') else -1
            fore = 1 if 'Front' in foot else -1
            offset = (.5*(side > 0)+.25*(fore > 0)) if large else .5*(side < 0)
            phase = (frame/frames+offset) % 1
            sole = 1.32 if large else .465 if small else .12 if assault else .098
            if stride and phase <= contact+1e-9:
                # Exclude half samples straddling takeoff or landing.
                if tick % 2 and min(phase, contact-phase) < .5/frames-1e-9:
                    continue
                target = (side*(2.64 if large else 1.01 if small else .222 if assault else .14),
                          (fore*5.17 if large else 0)+stride*(contact/2-phase), sole)
                record('plant m', dist(at, target), foot)
                record('plant m', abs(floor(points[foot], at, q)), foot)
            elif stride and abs(phase-(1+contact)/2) <= .25/frames:
                check(abs(at[2]-sole-lift) < lift*.04, f'{mode} {foot} peak lift @{frame}')
            elif not stride:
                record('plant m', abs(floor(points[foot], at, q)), foot)
    if yaw:
        check(min(max(yaw), -min(yaw)) > (.43 if large else .8), mode+' yaw range')
    for name, track in tracks.items():
        depth = .06 if assault else .065 if human else .19*(3.32 if large else 1.48)
        hits = [i for i, (a, b) in enumerate(zip(track, track[1:])) if a >= track[0]-depth/2 > b]
        count = (3 if assault else 4 if model == 'gunner' else 2 if human else 1) if mode == 'Fire' else 0
        check(len(hits) == count and abs(max(track)-min(track)-depth*bool(count)) < depth*.15,
              f'{mode} {name} recoil {hits=} travel={max(track)-min(track):.4f}')
        if count and not human:
            beat = .32 if name.endswith('L') else .55
            check(abs(hits[0]/(2*frames)-beat) < .03, name+' firing order')
    if mode == 'Fall':
        names = ('Pelvis', 'Torso', 'Sensor', 'Forearm.R') if assault else ('Pelvis', 'Torso', 'Helmet', 'Blaster')
        if assault:
            check(floor(points['Torso'], *world['Torso']) < .02, 'assault back above ground')
        print('  Final clearances (mm):', ', '.join(
            f'{name} {1000*floor(points[name], *world[name]):.1f}' for name in names))
    if mode in ('Fall', 'Kneel'):
        drop = keys[0][0][2]-keys[-1][0][2]
        check(drop > (4 if large else 1.5 if small else .65), mode+' insufficient drop')
    failures = [f'{name} @{frame:g} {metric}={value:.6g} (limit {limits[metric]})'
                for metric, (value, name, frame) in peaks.items() if value > limits[metric]]
    print(f'  {mode}: {frames+1} keys, max turn {peaks["turn deg/frame"][0]:.2f}°, '
          f'plant error {1000*peaks.get("plant m", (0,))[0]:.2f} mm')
    return failures


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--built', type=Path, default=Path(__file__).resolve().parents[1]/'built')
    parser.add_argument('--export', type=Path)
    args = parser.parse_args()
    faults = []
    seen = []
    for model, rig, atlas in units.units():
        seen.append(model)
        raw = units.native(rig, atlas)
        check(raw[:4] == (b'U3D2' if model == 'atat' else b'U3D1'), model+' format')
        files = [(args.built/f'{model}.unit', raw)]
        if args.export:
            files.append((args.export/f'{model}.glb', units.glb(rig, atlas)))
        for path, expected in files:
            if not path.is_file() or path.read_bytes() != expected:
                faults.append(f'{path}: missing or bytes differ')
        print(model, len(rig.parts), 'parts,', sum(len(p.vertices)//3 for p in rig.parts), 'triangles')
        points = geometry(rig, atlas)
        if 'Helmet' in points:
            helmet_shape(rig, atlas)
        modes = ['Idle', 'Walk', 'Fire']+(['Scan', 'Kneel'] if model in ('atat', 'atst') else ['Run', 'Fall'])
        check([clip[0] for clip in rig.clips] == modes, model+' clip list')
        for clip in rig.clips:
            faults.extend(f'{model}/{clip[0]}: {msg}' for msg in motion(model, rig, points, clip))
    check(seen == ['rifleman', 'gunner', 'leader', 'atat', 'atst', 'assault'], 'unit list')
    if faults:
        raise SystemExit('\n'.join(faults))
    print('All requested bytes, geometry and motions passed.')


if __name__ == '__main__':
    main()
