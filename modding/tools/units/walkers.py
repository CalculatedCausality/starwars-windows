"""Articulated walker meshes. Local +Y is forwards, +Z up, distances in metres."""
from math import cos, sin, tau

from .paint import Paint, RUST
from .rig import Rig, add, ease, hinge, mul, rot, rotate, step

SIDES = ((-1, 'L'), (1, 'R'))
LEGS = ((-1, 'Rear'), (1, 'Front'))


def hub(mesh, at, width, radius):
    x, y, z = at
    mesh.cylinder((x-width/2, y, z), (x+width/2, y, z), radius, 'iron', 8, 'hub')


def battery(rig, parent, width, reach, radius):
    gun = rig.part('Gun carriage', parent)
    gun.box((0, -.2*reach, 0), (width*2.9, reach*.66, radius*4.1),
            ('dark', 'rail', 'vent', 'rail'))
    for _, label in SIDES:
        barrel = rig.part('Cannon.'+label, 'Gun carriage')
        barrel.cylinder((0, -1.24*reach, 0), (0, -.16*reach, 0), radius, 'iron', 6)
        barrel.cylinder((0, -.29*reach, 0), (0, 0, 0), radius*1.4, 'rib', 6, 'bore')


def fire(p, base, q, width, reach, t, mode):
    firing = mode == 'Fire'
    aim = -.16*ease(t*6)*ease((1-t)*6) if firing else -.04
    mount = mul(q, rot(aim))
    p.put('Gun carriage', base, mount)
    for s, tag in SIDES:
        beat = .32+.23*(s > 0)
        kick = ease((t-beat)*42)*ease((beat+.21-t)*5.8) if firing else 0
        tip = add(base, rotate(mount, (s*width, reach*(1-.19*kick), 0)))
        p.put('Cannon.'+tag, tip, mount)


def transport(rig):
    hull = rig.part('Hull')
    # Faceted lower sill; three armoured bays over a recessed chassis.
    hull.loft([(-.64, 4.34, 13.6), (.91, 5.36, 14.7), (1.46, 5.9, 15.4)],
              ['iron', ('vent', 'rail', 'vent', 'rail')], caps=('deck', 'dark'))
    for y, d, h in ((-5.63, 5.54, 8.67), (0, 5.64, 8.19), (5.63, 5.54, 8.67)):
        side = 'door' if y else 'dark'
        hull.loft([(1.27, 5.68, d-.75, y), (2.68, 6.8, d, y),
                   (h-1.6, 6.94, d, y), (h, 5.2, d-.58, y)],
                  ['dark', ('plate', side, 'deck', side), 'light'], caps=('iron', 'plate'))
        for s, _ in SIDES:
            hull.box((s*3.505, y, 2.62), (.148, d-.146, .43), 'dark')
            if not y:
                hull.box((s*3.53, .08, 4.47), (.23, 4.13, 2.94),
                         ('dark', 'deck', 'dark', 'deck'))
            else:
                hull.box((s*3.519, y-1.62, 5.95), (.15, 1.22, 1.01),
                         ('dark', 'vent', 'dark', 'vent'))
    hull.box((0, -8.44, 4.1), (4.76, .31, 2.82), 'vent')
    hull.box((0, -3.97, 8.65), (3.57, 3.73, .45), 'deck')
    for forward, end in LEGS:
        hull.box((0, 5.17*forward, -.35), (5.86, 3.28, 1.16), 'rail')
        for s, flank in SIDES:
            name = end+'.'+flank
            hub(hull, (2.62*s, 5.17*forward, 0), 2.06, 1.42)
            thigh = rig.part('Thigh.'+name, 'Hull')
            thigh.loft([(-6.03, .99, 1.47), (-1.65, 1.31, 2.48), (-.25, 1.41, 2.68)],
                       [('dark', 'strut', 'iron', 'strut'), 'plate'], caps=False)
            lower = rig.part('Shin.'+name, 'Thigh.'+name)
            hub(lower, (0, 0, 0), 1.63, 1.18)
            lower.loft([(-5.81, 1.21, 1.28), (-4.89, 1.28, 1.47), (-.41, 1.04, 1.63)],
                       ['rail', ('strut', 'plate', 'rail', 'plate')], caps=False)
            lower.box((s*.565, -.18, -3.13), (.26, .42, 3.66), 'iron', caps=False)
            foot = rig.part('Foot.'+name, 'Shin.'+name)
            hub(foot, (0, 0, .07), 1.6, .82)
            foot.loft([(-1.32, 3.66, 3.66), (-.84, 3.65, 3.65), (-.33, 2.87, 2.87),
                       (.066, 2.24, 2.24)], ['tread', 'plate', 'dark'], 8, ('boot', 'dark'))
    neck = rig.part('Neck', 'Hull')
    neck.cylinder((0, -.78, 0), (0, 4.58, 0), 1.39, 'neck', 8)
    head = rig.part('Head', 'Neck')
    head.loft([(-1.64, 3.17, 3.64, 1.31), (-.99, 4.35, 4.62, 1.45),
               (.82, 4.05, 4.83, 1.45), (1.66, 3.53, 4.59, 1.19)],
              ['dark', ('plate', 'plate', 'door', 'iron', 'deck', 'iron', 'door', 'plate'),
               ('port', 'dark', 'light', 'dark', 'plate', 'dark', 'light', 'dark')],
              8, ('iron', 'light'))
    head.box((0, 3.67, -.55), (2.75, .36, .68), ('vent', 'dark', 'dark', 'dark'))
    head.box((0, 3.65, 1.65), (3.31, .89, .21), 'light')
    for s, _ in SIDES:
        hub(head, (s*2.01, 1.03, .08), .74, 1.01)
        head.cylinder((s*2.26, 1.1, -.03), (s*2.26, 4.21, -.03), .21, 'iron', 6, 'bore')
    battery(rig, 'Head', .72, 3.32, .192)


def march(p, t, mode):
    walk = mode == 'Walk'
    phase = t*tau
    fall = ease((t-.15)/.77) if mode == 'Kneel' else 0
    root = (.171*sin(phase)*walk, 0, 12.35+.071*cos(phase*4)*walk-4.1*fall)
    base = rot(.009*sin(phase*2)-.075*fall, .018*sin(phase)*walk)
    p.put('Hull', root, base)
    for fore, end in LEGS:
        for s, flank in SIDES:
            tag = end+'.'+flank
            hip = add(root, rotate(base, (2.62*s, 5.17*fore, 0)))
            cycle = t+.5*(s > 0)+.25*(fore > 0)
            dy, dz = step(cycle, 8.24, .75, 1.21) if walk else (s*fore*.71, 0)
            ankle = (s*2.64, fore*5.17+dy, 1.32+dz)
            knee = hinge(hip, ankle, 6.03, 5.81, (0, fore, 0))
            p.link('Thigh.'+tag, hip, knee)
            p.link('Shin.'+tag, knee, ankle)
            p.put('Foot.'+tag, ankle)
    turn = sin(phase)*(.49 if mode == 'Scan' else .09)
    collar = add(root, rotate(base, (0, 7.99, 3.44)))
    neck = mul(base, rot(-.079+.039*cos(phase), 0, turn*.54))
    p.put('Neck', collar, neck)
    pivot = add(collar, rotate(neck, (0, 4.09, 0)))
    head = mul(neck, rot(.055+.061*sin(phase)-.249*fall, 0, turn*.46))
    p.put('Head', pivot, head)
    fire(p, add(pivot, rotate(head, (0, 2.51, -1.63))), head, .72, 3.32, t, mode)


def scout(rig):
    frame = rig.part('Chassis')
    frame.loft([(-.4, 1.32, 1.86), (.07, 2.07, 2.38), (.48, 1.86, 2.1)],
               ['dark', 'deck'], caps=('iron', 'dark'))
    frame.cylinder((0, 0, .37), (0, 0, .88), .71, 'rib', 8)
    for s, flank in SIDES:
        hub(frame, (s*.91, 0, 0), .63, .59)
        crank = rig.part('Crank.'+flank, 'Chassis')
        crank.loft([(-1.42, .37, .55), (-.17, .51, .76)], 'strut', caps=False)
        thigh = rig.part('Thigh.'+flank, 'Crank.'+flank)
        hub(thigh, (0, 0, 0), .61, .457)
        thigh.loft([(-2.67, .31, .369), (-.24, .427, .632)], 'dark', caps=False)
        thigh.box((.19*s, -.149, -1.29), (.13, .19, 1.86), 'rail', caps=False)
        shin = rig.part('Shin.'+flank, 'Thigh.'+flank)
        hub(shin, (0, 0, 0), .528, .373)
        shin.loft([(-2.61, .216, .268), (-.94, .318, .382), (-.24, .393, .53)],
                  ['strut', 'iron'], caps=False)
        shin.box((0, .206, -1.97), (.36, .113, .67), 'light')
        foot = rig.part('Foot.'+flank, 'Shin.'+flank)
        hub(foot, (0, 0, 0), .518, .28)
        foot.loft([(-.465, 1.09, 1.68, .176), (-.253, 1.02, 1.6, .134),
                   (-.039, .637, .761)], ['tread', 'plate'], 8, ('boot', 'dark'))
        for side in (-1, 1):
            foot.loft([(-.448, .162, .808, .778, .358*side),
                       (-.119, .192, .332, .621, .358*side)], 'iron')
    cab = rig.part('Cab', 'Chassis')
    cab.loft([(-.065, 1.96, 2.17, .165), (.599, 2.54, 2.994, .212),
              (2.769, 3.066, 2.722, -.074), (2.944, 2.89, 2.49, -.101)],
             ['dark', ('plate', 'plate', 'door', 'plate', 'deck', 'plate', 'door', 'plate'), 'light'],
             8, ('iron', 'light'))
    cab.cylinder((0, -.4, 2.92), (0, -.4, 3.069), .6, 'dark', 8, 'door')
    cab.box((0, -1.445, 1.565), (1.32, .273, 1.137), 'vent')
    for s, tag in SIDES:
        x = .477*s
        # The viewports sit on the raked front face, under raised shutters.
        cab.face(((x+.383, 1.541, 1.614), (x-.383, 1.541, 1.614),
                  (x-.383, 1.382, 2.374), (x+.383, 1.382, 2.374)), 'glass')
        cab.loft([(2.363, .848, .14, 1.357, x), (2.573, .878, .606, 1.588, x)], 'dark')
        hub(cab, (1.38*s, .077, .992), .69, .494)
        if s > 0:
            cab.cylinder((1.661, .14, .992), (1.661, 1.492, .992), .269, 'rib', 8, 'bore')
        else:
            for z in (.862, 1.123):
                cab.cylinder((-1.667, .159, z), (-1.667, 1.859, z), .098, 'iron', 5, 'bore')
    battery(rig, 'Cab', .229, 1.48, .099)


def stride(p, t, mode):
    walking = mode == 'Walk'
    angle = tau*t
    fall = ease((t-.1)/.8) if mode == 'Kneel' else 0
    root = (.168*sin(angle)*walking, 0, 5.048-.116*cos(2*angle)*walking-1.57*fall)
    base = rot(.032*cos(2*angle), .037*sin(angle)*walking)
    p.put('Chassis', root, base)
    for s, flank in SIDES:
        hip = add(root, rotate(base, (.923*s, 0, 0)))
        dy, dz = step(t+(s<0)*.5, 4.062, .576, .648) if walking else (-.376*s, 0)
        ankle = (s*1.01, dy, .465+dz)
        r = .754+dy*.173+.115*fall
        joint = add(hip, (0, 1.42*sin(r), -1.42*cos(r)))
        knee = hinge(joint, ankle, 2.67, 2.61, (0, -1, 0))
        p.link('Crank.'+flank, hip, joint)
        p.link('Thigh.'+flank, joint, knee)
        p.link('Shin.'+flank, knee, ankle)
        p.put('Foot.'+flank, ankle, rot(-.195*dz, 0, -.07*s))
    yaw = (.976 if mode == 'Scan' else .17)*sin(angle)
    head = add(root, rotate(base, (0, 0, .76)))
    cab = rot(.032*sin(2*angle)-.282*fall, .019*sin(angle), yaw)
    p.put('Cab', head, cab)
    fire(p, add(head, rotate(cab, (0, 1.593, .473))), cab, .229, 1.48, t, mode)


def walker(small):
    rig = Rig('AT-ST' if small else 'AT-AT')
    (scout if small else transport)(rig)
    animator = stride if small else march
    for name, frames, distance in [('Idle', 135, 0), ('Walk', 51 if small else 174, 4.062 if small else 8.24),
                                   ('Fire', 64, 0), ('Scan', 160, 0), ('Kneel', 91, 0)]:
        rig.clip(name, frames, distance, lambda p, t: animator(p, t, name), name != 'Kneel')
    return rig, Paint(RUST).machinery()
