"""B2, proportioned from the supplied front view. Metres, +Y forward, +Z up."""
from math import cos, sin, tau

from .paint import Paint
from .rig import Rig, add, ease, hinge, mul, rot, rotate, step

SIDES = ((1, 'R'), (-1, 'L'))


def finish():
    paint = Paint('#ff2418')
    paint.wear = .66
    # Broad highlights follow the curvature of the casting. No bright trim:
    # the only coloured detail on the front is the little port-side lamp.
    for name, base, light, shade in (
            ('shell', '#777b86', '#a3a7ab', '#535966'),
            ('cheek', '#626571', '#808793', '#3e414c'),
            ('graphite', '#34353b', '#555962', '#1d2025'),
            ('nickel', '#89898b', '#bbb9af', '#53555c')):
        box, poly, _ = paint.tile(name, base)
        poly(light, (3, 0), (12, 0), (7, 17), (4, 29))
        poly(shade, (29, 0), (31, 0), (31, 31), (3, 31), (21, 27))
        box(13, 29, 24, 30, shade)
    box, poly, _ = paint.tile('spine', '#29292c')
    for y in range(0, 32, 4):
        for x, end in ((0, 15), (31, 16)):
            poly('#101115', (x, y), (end, y+2), (end, y+3), (x, y+1))
            poly('#454548', (x, y+2), (end, y+3), (end, min(31, y+3)), (x, y+3))
    box(15, 0, 16, 31, '#1a1b20')
    box, poly, _ = paint.tile('strut', '#41424a')
    box(5, 1, 26, 24, '#15171c')
    box(9, 1, 22, 24, '#74777f')
    box(10, 2, 12, 22, '#b4b2b0')
    poly('#323338', (13, 24), (22, 3), (23, 24))
    box, poly, _ = paint.tile('mask', '#666974')
    poly('#959aa2', (3, 0), (11, 0), (7, 28), (4, 24))
    poly('#8c8d96', (27, 6), (29, 4), (27, 23), (24, 28))
    poly('#1c1e25', (3, 31), (8, 22), (12, 20), (20, 20), (24, 22), (29, 31))
    _, _, disc = paint.tile('axle', '#1c1c22')
    for r, colour in ((14, '#55565a'), (11, '#222429'), (9, '#3d3d43'), (5, '#484850')):
        disc(r, colour)
    _, _, disc = paint.tile('lamp', '#6b0b0a')
    disc(14, '#d41409')
    disc(9, '#ff3721')
    disc(4, '#ffb884')
    return paint


def breastplate(body):
    """Wrap rings around the waist. Raise just the front of each lower lip
    into an arch, leaving a second, recessed plate visible underneath."""
    spokes = [(sin(-i*tau/12), cos(i*tau/12)) for i in range(12)]

    def ring(z, width, depth, centre=0, arch=0):
        return [(x*width, centre+y*depth, z+arch*max(0, y)) for x, y in spokes]

    def band(a, b, tile):
        for j in range(12):
            k = (j+1) % 12
            # A quarter-circumference per tile avoids a seam on every facet.
            u = (j % 3)/3
            body.face((a[j], a[k], b[k], b[j]), tile,
                      ((u, .96), (u+1/3, .96), (u+1/3, .04), (u, .04)))

    waist = ring(.055, .132, .117)
    mid = ring(.235, .16, .148)
    ribs = ring(.455, .207, .175, .004)
    band(waist, mid, 'spine')
    band(mid, ribs, 'spine')
    under = ring(.298, .213, .186, .006, .147)
    lower = ring(.31, .223, .196, .006, .157)
    seam = ring(.345, .234, .204, .007, .218)
    lip = ring(.35, .243, .215, .009, .22)
    band(under, lower, 'black')
    band(lower, seam, 'cheek')
    band(seam, lip, 'black')
    belly = ring(.57, .267, .224, .002, .092)
    chest = ring(.709, .255, .205, .008, .015)
    collar = ring(.856, .185, .148, -.008)
    crown = ring(.927, .074, .101, -.022)
    band(lip, belly, 'shell')
    band(belly, chest, 'shell')
    band(chest, collar, 'shell')
    band(collar, crown, 'shell')
    body.face(crown, 'cheek', [(.5+.48*x, .5+.48*y) for x, y in spokes])
    body.loft([(.433, .12, .052, .185), (.475, .097, .055, .187),
               (.535, .024, .026, .194)], ['graphite', 'shell'], caps=('black', 'cheek'))
    body.loft([(.354, .205, .079, -.148), (.684, .272, .079, -.174),
               (.829, .17, .087, -.113)], [('graphite', 'cheek', 'receiver', 'cheek'), 'cheek'],
              caps=('graphite', 'cheek'))
    for s, _ in SIDES:
        # Cast shoulder yokes taper inward towards the recessed head.
        body.loft([(.61, .095, .219, .042, .245*s), (.737, .212, .306, .03, .203*s),
                   (.84, .19, .253, .005, .152*s), (.914, .078, .18, -.011, .082*s)],
                  ['cheek', 'shell', 'cheek'], 8, ('graphite', 'cheek'))
    body.cylinder((-.218, .157, .75), (-.218, .19, .75), .019, 'graphite', 8, 'lamp')


def chassis(rig):
    hip = rig.part('Pelvis')
    hip.cylinder((-.188, 0, 0), (.188, 0, 0), .068, 'rib', 8, 'axle')
    hip.loft([(-.128, .046, .076), (-.045, .105, .147), (.087, .31, .243)],
             ['black', 'graphite'], caps=('black', 'iron'))
    hip.loft([(.025, .089, .198, .024), (.106, .322, .253)],
             'cheek', 8, ('graphite', 'graphite'))
    body = rig.part('Torso', 'Pelvis')
    breastplate(body)
    # A single short cowl nested in the shoulder arch, with a dark chin.
    sensor = rig.part('Sensor', 'Torso')
    sensor.loft([(-.159, .108, .113, .078), (-.147, .126, .161, .069),
                 (.037, .143, .17, .035), (.081, .127, .147, .013)],
                ['graphite', ('mask', 'cheek', 'graphite', 'graphite', 'graphite',
                              'graphite', 'graphite', 'cheek'), 'graphite'], 8, ('black', 'cheek'))
    sensor.loft([(.027, .098, .146, .056), (.066, .118, .173, .036),
                 (.111, .094, .159, .019), (.132, .052, .112, .01)],
                ['graphite', 'cheek', 'shell'], 8, ('graphite', 'cheek'))
    for s, tag in SIDES:
        arm = rig.part('Arm.'+tag, 'Torso')
        arm.loft([(-.117, .124, .136), (-.026, .166, .213), (.06, .154, .177),
                  (.112, .075, .098, 0, -.016*s)],
                 ['graphite', 'cheek', 'graphite'], 8, ('graphite', 'cheek'))
        arm.loft([(-.447, .082, .101, .019), (-.319, .139, .145, .003),
                  (-.235, .124, .148), (-.069, .104, .131)],
                 ['graphite', 'cheek', ('strut', 'cheek', 'strut', 'cheek')],
                 caps=('boot', 'graphite'))
        arm.cylinder((-.069, 0, -.418), (.069, 0, -.418), .069, 'graphite', 6, 'axle')
        fore = rig.part('Forearm.'+tag, 'Arm.'+tag)
        # Local +Y points down the forearm, along the twin wrist barrels.
        fore.cylinder((0, 0, 0), (0, .309, 0), .073, 'graphite', 8, 'axle', .8)
        fore.loft([(-.078, .087, .178, .22), (-.014, .157, .249, .213),
                   (.083, .159, .265, .193), (.114, .117, .16, .212)],
                  ['graphite', ('cheek', 'cheek', 'graphite', 'cheek'), 'cheek'],
                  caps=('graphite', 'cheek'))
        fore.cylinder((0, .287, 0), (0, .382, 0), .056, 'rib')
        fore.loft([(-.08, .092, .111, .437), (.041, .156, .177, .414),
                   (.085, .127, .141, .403)], ['graphite', 'cheek'], caps=('black', 'cheek'))
        for n in (-1, 0, 1):
            fore.box((.041*n, .475, -.02), (.036, .073, .107), 'graphite')
        fore.box((-.077*s, .415, -.04), (.049, .114, .056), 'boot')
        if tag == 'R':
            fore.box((0, .319, .092), (.143, .262, .074), ('iron', 'strut', 'boot', 'strut'))
            gun = rig.part('Barrel', 'Forearm.R')
            for x in (-.034, .034):
                gun.cylinder((x, -.177, 0), (x, -.046, 0), .026, 'iron', 6)
                gun.cylinder((x, -.049, 0), (x, 0, 0), .031, 'graphite', 8, 'bore')
        thigh = rig.part('Thigh.'+tag, 'Pelvis')
        thigh.cylinder((-.069, 0, 0), (.068, 0, 0), .093, 'rib', 8, 'axle')
        thigh.loft([(-.544, .098, .133, .01, .021*s), (-.308, .119, .14, -.01, .034*s),
                    (-.113, .119, .171, -.011, .022*s), (.046, .087, .132)],
                   ['cheek', 'shell', 'cheek'], 6, ('boot', 'cheek'))
        thigh.cylinder((-.014*s, .026, -.034), (-.013*s, .047, -.318), .024, 'strut', 5, 'iron', .65)
        shin = rig.part('Shin.'+tag, 'Thigh.'+tag)
        shin.cylinder((-.071, 0, 0), (.071, 0, 0), .086, 'graphite', 8, 'axle')
        shin.loft([(-.556, .097, .098), (-.45, .057, .077), (-.286, .082, .118, -.014),
                   (-.054, .122, .17, -.018)], ['cheek', 'cheek', 'shell'], 6, ('boot', 'boot'))
        shin.loft([(-.341, .057, .073, -.021, -.023*s), (-.119, .102, .163, -.046, -.073*s),
                   (-.068, .041, .081, -.049, -.047*s)], ['cheek', 'graphite'], caps=('boot', 'cheek'))
        foot = rig.part('Foot.'+tag, 'Shin.'+tag)
        foot.loft([(-.12, .157, .321, .079), (-.085, .162, .324, .076),
                   (-.038, .144, .219, .036), (.036, .097, .121, -.004)],
                  ['graphite', 'cheek', 'shell'], 8, ('black', 'graphite'))


def animate(pose, t, mode, stride):
    run = mode == 'Run'
    wave = sin(t*tau)
    swing = cos(t*tau)*bool(stride)
    down = ease((t-.08)/.73) if mode == 'Fall' else 0
    aim = ease(t*5)*ease((1-t)*4) if mode == 'Fire' else 0
    kick = 0
    if mode == 'Fire':
        for shot in (12, 18, 24):
            dt = t*45-shot
            kick += ease(dt)*ease((4-dt)/3)
    if stride:
        height = (1.044 if run else 1.134) - (.042 if run else .027)*cos(2*t*tau)
    else:
        height = 1.194+.004*wave*(1-aim)*(1-down)-.048*aim-.972*down
    hip = (.034*wave*bool(stride), -.51*down, height)
    pose.put('Pelvis', hip)
    body = rot(1.571*down-.134*run-.052*aim+.022*kick,
               .032*wave*bool(stride), -.097*swing)
    pose.put('Torso', hip, body)
    pose.put('Sensor', add(hip, rotate(body, (0, .115, .826))),
             mul(body, rot(-.035*aim, 0, .135*wave*(mode == 'Idle'))))
    for s, tag in SIDES:
        if stride:
            y, z = step(t+.5*(s < 0), stride, .34 if run else .56, .257 if run else .116)
        else:
            y, z = -s*(.048+.091*aim)*(1-down)+.49*down, 0
        ankle = (.222*s, y, .12+z)
        socket = add(hip, (.175*s, 0, 0))
        knee = hinge(socket, ankle, .54, .55, (.12*s, 1, .15+down))
        pose.link('Thigh.'+tag, socket, knee)
        pose.link('Shin.'+tag, knee, ankle)
        pose.put('Foot.'+tag, ankle, rot(-.69*z, 0, -(.083 if stride else .273)*s))
        shoulder = add(hip, rotate(body, (.346*s, -.012, .735)))
        # The right elbow leads, the wrist lowers to fire, then the gun
        # recovers upright. The trailing arm balances the weight of each step.
        if s > 0:
            arm = rot(.999+.531*aim-.061*kick-.22*swing+.24*down, -.19-.55*down)
            wrist = rot(1.244*(1-aim)-.29*swing+.07*kick-.76*down)
        else:
            arm = rot(-.05+.44*swing+.23*aim+1.31*down, .354+.33*down)
            wrist = rot(-1.36+.43*swing+.49*aim+1.91*down, .14, -.064)
        pose.put('Arm.'+tag, shoulder, arm)
        elbow = add(shoulder, rotate(arm, (0, 0, -.418)))
        pose.put('Forearm.'+tag, elbow, wrist)
        if s > 0:
            pose.put('Barrel', add(elbow, rotate(wrist, (0, .57-.06*kick, .11))), wrist)


def assault():
    rig = Rig('B2 super battle droid')
    chassis(rig)
    for mode, frames, stride in [('Idle', 96, 0), ('Walk', 36, 1.21), ('Fire', 45, 0),
                                 ('Run', 20, 2.26), ('Fall', 39, 0)]:
        rig.clip(mode, frames, stride, lambda pose, t: animate(pose, t, mode, stride), mode != 'Fall')
    return rig, finish()
