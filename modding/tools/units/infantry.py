"""Three field kits on the squad's common two-handed rifle rig."""
from math import cos, sin, tau

from .paint import Paint
from .rig import Rig, add, ease, hinge, mul, rot, rotate, step

KITS = (('Rifleman', '#245987'), ('Heavy gunner', '#bc6327'), ('Squad leader', '#9c3033'))
SIDES = ((-1, 'L'), (1, 'R'))
UPPER, LOWER = .464, .461


def helmet(head, leader, heavy):
    # Half sections in millimetres, from the centre of the face to the nape.
    # Cutting the lens, sloping vents and cheek recesses into the profile keeps
    # them legible when a whole face is down to a handful of pixels.
    rim = [(0, 149, 10), (14, 148, 11), (57, 130, 19), (87, 102, 30),
           (114, 51, 41), (114, -44, 46), (74, -101, 45), (0, -123, 43)]
    jaw = [(0, 166, 93), (12, 164, 87), (49, 137, 65), (90, 104, 35),
           (128, 54, 55), (124, -45, 59), (77, -102, 60), (0, -128, 58)]
    bridge = [(0, 164, 112), (12, 161, 108), (49, 134, 78), (91, 107, 40),
              (121, 54, 84), (121, -48, 86), (77, -105, 81), (0, -130, 80)]
    cheeks = [(0, 158, 140), (23, 152, 140), (55, 135, 115), (91, 86, 91),
              (103, 49, 101), (107, -48, 99), (71, -105, 99), (0, -127, 99)]
    lens = [(0, 156, 147), (29, 149, 147), (61, 134, 155), (95, 104, 163),
            (109, 53, 165), (109, -51, 166), (72, -105, 166), (0, -129, 166)]
    brow = [(0, 151, 180), (29, 146, 180), (63, 132, 179), (96, 104, 177),
            (111, 54, 177), (110, -51, 178), (72, -106, 178), (0, -129, 178)]
    crown = [(0, 149, 201), (26, 146, 201), (63, 131, 200), (94, 103, 199),
             (111, 54, 198), (111, -51, 198), (72, -107, 198), (0, -130, 198)]

    def cap(width, z):
        return [(round(x*width), round((y-8)*width+8), z) for x, y, _ in crown]

    def band(s, a, b, tiles):
        for i, tile in enumerate(tiles):
            start, end = (a[i], a[i+1]), (b[i], b[i+1])
            if s < 0:
                start, end = start[::-1], end[::-1]
            head.face([(s*x/1000, y/1000, z/1000) for x, y, z in (*start[::-1], *end)], tile)

    line = [(x, y+1, z+6) for x, y, z in brow]
    seal = [(round(x*.83), round(y*.82), 4) for x, y, _ in rim]
    for s, _ in SIDES:
        band(s, seal, rim, ('rim',)*7)
        bottom = [(s*x/1000, y/1000, z/1000) for x, y, z in seal][::s]
        head.face(bottom, 'boot', [(.5+x*4, .46+y*3.5) for x, y, _ in bottom])
        band(s, rim, jaw, ('bone', 'bone', 'bone', 'chalk', 'chalk', 'chalk', 'chalk'))
        band(s, jaw, bridge, ('iron', 'breather', 'iron', 'bone', 'vents', 'bone', 'bone'))
        band(s, bridge, cheeks, ('visor', 'bone', 'chalk', 'rim', 'rim', 'rim', 'chalk'))
        band(s, cheeks, lens, ('visor', 'bone', 'bone', 'chalk', 'chalk', 'bone', 'backband'))
        band(s, lens, brow, ('visor', 'visor', 'visor', 'bone', 'bone', 'rim', 'rim'))
        band(s, brow, line, ('bone',)*7)
        band(s, line, crown, ('signal' if heavy else 'black',)*7)
        dome = ('signal', 'bone', 'bone', 'bone', 'bone', 'bone', 'bone')
        band(s, crown, cap(.89, 244), dome)
        band(s, cap(.89, 244), cap(.60, 278), dome)
        band(s, cap(.60, 278), cap(.26, 291), dome)
        top = [(s*x/1000, y/1000, z/1000) for x, y, z in cap(.26, 291)][::-s]
        head.face(top, 'bone', [(.5+x*14, .39+y*10) for x, y, _ in top])
        # A short vertical ear cover follows the recessed side wall.
        head.loft([(.078, .024, .046, .001, s*.107), (.159, .03, .049, .003, s*.112),
                   (.205, .017, .031, -.002, s*.11)], ['chalk', 'bone'], caps=('rim', 'bone'))
        head.cylinder((s*.119, .004, .149), (s*.131, .004, .149), .017, 'chalk', 6, 'ear')
    head.loft([(.011, .028, .016, .144), (.034, .027, .016, .149)],
              ('chin', 'iron', 'black', 'iron'))
    # Raised spine, narrow at the brow and swept back above the crown.
    head.loft([(.268, .034, .195, -.018), (.297, .028, .219, -.022),
               (.325, .021, .113, -.083)], [('signal', 'bone', 'rear-lamp', 'bone'),
                                           ('signal', 'bone', 'rear-lamp', 'bone')],
              caps=('bone', 'signal'))
    if leader:
        head.box((-.123, -.008, .241), (.017, .025, .214), 'iron')
        head.box((-.123, .012, .349), (.037, .077, .039), 'receiver')


def cuirass(body):
    body.loft([(.032, .316, .224), (.247, .335, .243)],
              ('abdomen', 'bone', 'chalk', 'rim', 'backband', 'rim', 'chalk', 'bone'), 8, False)
    body.loft([(.148, .348, .25), (.266, .376, .289, .008), (.419, .419, .298),
               (.499, .38, .252), (.533, .232, .189)], ['chalk', 'bone',
              ('bone', 'bone', 'chalk', 'bone', 'back', 'bone', 'chalk', 'bone'), 'bone'],
              8, ('rim', 'rim'))
    # Meet the two halves of the raised breastplate at a central ridge.
    for s, _ in SIDES:
        def patch(points, tile):
            body.face([(s*x, y, z) for x, y, z in (points if s > 0 else points[::-1])], tile)
        a, b, c = (0, .166, .357), (.144, .147, .296), (.193, .075, .297)
        d, e, f = (0, .177, .375), (.142, .157, .323), (.203, .083, .317)
        g, h, i = (0, .138, .489), (.114, .132, .487), (.173, .083, .492)
        patch([b, a, d, e], 'rim')
        patch([c, b, e, f], 'rim')
        patch([e, d, g, h], 'chest' if s > 0 else 'bone')
        patch([f, e, h, i], 'bone')
        patch([h, g, (0, .078, .536), (.102, .084, .531)], 'bone')
        body.loft([(.414, .092, .274, 0, s*.141), (.523, .077, .175, -.011, s*.138)],
                  'chalk', 6, ('rim', 'bone'))
    body.loft([(.527, .171, .177), (.608, .154, .158, .015)], 'rib', 8, False)
    body.box((0, -.135, .349), (.224, .075, .203), ('bone', 'chalk', 'back', 'bone'))


def equipment(rig, leader, heavy):
    hip = rig.part('Pelvis')
    hip.loft([(-.092, .253, .176), (.007, .353, .244), (.112, .343, .252)],
             ['black', 'bone'], 8, ('boot', 'chalk'))
    hip.loft([(-.114, .095, .119, .074), (-.071, .13, .153, .067),
              (.042, .254, .233, .037)], ['chalk', 'bone'], 6, ('rim', 'chalk'))
    hip.loft([(-.09, .196, .077, -.076), (-.05, .328, .116, -.082),
              (.034, .356, .112, -.083)], ['chalk', 'bone'], 8, ('rim', 'bone'))
    hip.loft([(.029, .374, .282), (.108, .366, .276)],
             ('belt', 'bone', 'chalk', 'bone', 'belt', 'bone', 'chalk', 'bone'), 8, ('rim', 'bone'))
    for s, _ in SIDES:
        hip.loft([(-.008, .077, .063, .127, s*.112),
                  (.114, .081, .078, .127, s*.109)], ('pouch', 'chalk', 'rim', 'chalk'),
                 caps=('rim', 'bone'))
        hip.box((s*.179, .045, .056), (.063, .071, .109), 'chalk')
        hip.box((s*.18, -.048, .066), (.064, .085, .082), 'bone')
    hip.cylinder((-.127, -.148, .066), (.127, -.148, .066), .04, 'chalk', 6, 'vent')
    body = rig.part('Torso', 'Pelvis')
    cuirass(body)
    if heavy:
        body.loft([(.085, .303, .146, -.175), (.482, .362, .15, -.175),
                   (.556, .277, .118, -.164)],
                  [('iron', 'iron', 'tool', 'signal', 'back', 'signal', 'tool', 'iron'),
                   'iron'], 8, ('rim', 'vent'))
    if leader:
        # A single over-shoulder guard and a split tabard, clear of the knees.
        body.loft([(.404, .286, .347, 0, .229), (.506, .271, .331, 0, .213),
                   (.575, .162, .21, 0, .177)], 'signal', 8, ('boot', 'signal'))
        for s, tag in SIDES:
            panel = rig.part('Tabard.'+tag, 'Pelvis')
            panel.face(((s*.053, .094, -.348), (s*.053, -.207, -.389),
                        (0, -.126, .039), (0, .09, .039)), 'skirt')
    helmet(rig.part('Helmet', 'Torso'), leader, heavy)
    for s, tag in SIDES:
        thigh = rig.part('Thigh.'+tag, 'Pelvis')
        thigh.loft([(-UPPER-.025, .139, .15), (-.396, .165, .189),
                    (-.12, .209, .244), (-.022, .183, .209)],
                   ['black', ('thigh', 'bone', 'chalk', 'rim', 'chalk', 'bone'), 'bone'],
                   6, ('boot', 'boot'))
        shin = rig.part('Shin.'+tag, 'Thigh.'+tag)
        shin.loft([(-LOWER+.018, .113, .134), (-.166, .159, .197, -.012),
                   (-.066, .156, .175), (.02, .147, .157)],
                  [('shin', 'bone', 'chalk', 'rim', 'chalk', 'bone'), 'chalk', 'boot'],
                  6, ('boot', 'boot'))
        shin.loft([(-.109, .086, .074, .059), (.003, .165, .104, .078),
                   (.077, .14, .083, .067)], ['bone', 'knee'], 6, ('rim', 'bone'))
        foot = rig.part('Boot.'+tag, 'Shin.'+tag)
        foot.loft([(-.098, .143, .288, .055), (-.058, .146, .291, .055),
                   (-.015, .139, .274, .05), (.054, .121, .174, .008)],
                  ['boot', 'rim', 'chalk'], 8, ('boot', 'bone'))
        arm = rig.part('Bicep.'+tag, 'Torso')
        bulk = .218 if heavy else .19
        arm.loft([(-.341, .117, .126), (-.266, .133, .153), (-.089, .144, .16),
                  (.017, .137, .144)], ['black', 'bone', 'black'], 6, ('boot', 'boot'))
        arm.loft([(-.142, bulk*.53, bulk*.67, -.015, s*.054),
                  (-.073, bulk*.92, bulk*1.06, -.004, s*.036),
                  (.032, bulk, bulk*1.09), (.087, bulk*.56, bulk*.63, 0, -s*.032)],
                 ['bone', ('arm', 'bone', 'bone', 'arm', 'bone', 'bone'), 'signal'],
                 6, ('rim', 'signal'))
        forearm = rig.part('Vambrace.'+tag, 'Bicep.'+tag)
        forearm.loft([(-.27, .089, .101), (-.215, .107, .117),
                      (-.058, .15, .149), (.011, .109, .122)],
                     ['boot', ('gauntlet', 'bone', 'rim', 'chalk', 'rim', 'bone'), 'boot'],
                     6, ('boot', 'boot'))
        grip = rig.part('Glove.'+tag, 'Vambrace.'+tag)
        grip.loft([(-.052, .087, .093, -.012), (.009, .119, .116),
                   (.055, .106, .094, .006)], ['boot', 'knuckle'], 8, ('boot', 'boot'))
        grip.loft([(.006, .041, .089, -.007, s*.046),
                   (.068, .029, .053, .022, s*.043)], 'iron')

    gun = rig.part('Blaster', 'Torso')
    end = barrel_length(heavy, leader)
    gun.loft([(.003, .064, .382, .084), (.081, .081, .435, .083),
              (.102, .055, .402, .081)],
             [('iron', 'receiver', 'iron', 'receiver'), 'iron'], caps=('boot', 'boot'))
    gun.loft([(-.013, .046, .046, -.198), (.041, .055, .135, -.153),
              (.074, .047, .136, -.152)], ('boot', 'receiver', 'boot', 'receiver'))
    gun.loft([(-.117, .04, .053, -.023), (.016, .045, .066, .011)], 'boot')
    gun.box((0, .227, -.006), (.051, .112, .053), 'rib')
    gun.loft([(-.119, .057, .075, .143), (.016, .069, .084, .117)], 'rib')
    if heavy:
        gun.cylinder((-.092, .111, .021), (.092, .111, .021), .091, 'iron', 8, 'tool')
        gun.cylinder((0, .287, .051), (0, end-.111, .051), .064, 'receiver', 8, 'iron')
    else:
        gun.box((0, -.017, .112), (.026, .078, .037), 'iron')
        gun.cylinder((0, .28, .051), (0, end-.075, .051), .023, 'iron', 6)
        gun.cylinder((0, .263, .051), (0, .374 if leader else .572, .051), .037, 'cooling', 8)
        gun.box((.049, .067, .021), (.052, .067, .095), 'receiver')
        gun.box((0, end-.158, .094), (.021, .044, .06), 'iron')
        if not leader:
            gun.box((0, .41, .016), (.031, .106, .083), 'boot')
            gun.cylinder((0, .30, -.038), (0, .528, -.038), .025, 'iron', 6, 'lens')
    muzzle = rig.part('Barrel', 'Blaster')
    muzzle.cylinder((0, -.144, 0), (0, 0, 0), .069 if heavy else .034, 'rib', 6, 'bore')


def barrel_length(heavy, leader):
    return .77 if heavy else .491 if leader else .839


def animate(pose, t, mode, heavy, leader):
    run = mode == 'Run'
    stride = 2.26 if run else 1.21 if mode == 'Walk' else 0
    phase = t*tau
    moving = int(bool(stride))
    down = ease((t-.06)/.74) if mode == 'Fall' else 0
    aim = ease(t*5)*ease((1-t)*5) if mode == 'Fire' else 0
    impulse = 0
    if aim:
        for beat in ((.26, .39, .52, .65) if heavy else (.28, .58)):
            impulse += ease((t-beat)*45)*ease((beat+.114-t)*11)
    bob = -.056*cos(2*phase) if run else -.024*cos(2*phase) if moving else .004*sin(phase)
    hip = ((.029 if moving else .006)*sin(phase), -.434*down,
           (.806 if run else .9) + bob - (.67 if heavy else .691)*down - .035*aim
           + (.074 if not moving else 0)*(1-down)*(1-.6*aim))
    waist = rot(.15*down, 0, .11*sin(phase)*moving-.07)
    pose.put('Pelvis', hip, waist)
    torso = rot(-.236*run+.027*impulse-.068*aim+(1.61 if heavy else 1.735)*down, .032*sin(phase),
                -.13-.154*aim-.132*moving*sin(phase))
    centre = add(hip, (0, 0, .053))
    pose.put('Torso', centre, torso)
    neck = add(centre, rotate(torso, (0, .022, .563)))
    pose.put('Helmet', neck, rot(.014*cos(phase)-.06*aim+1.66*down,
                                 .05*sin(phase), .36*sin(phase)*(1-moving)*(1-aim)-.03))
    grip = add(centre, rotate(torso, (.109-.027*aim, .25-.061*impulse,
                                      .302+.097*aim-.038*heavy+.023*moving*cos(phase))))
    gun = mul(mul(torso, rot(-1.56*down)),
              rot(-.288*(1-down)+.329*aim+.143*run+.082*impulse, 0,
                  .93-.633*aim+.073*sin(phase)+.53*down))
    pose.put('Blaster', grip, gun)
    end = barrel_length(heavy, leader)
    pose.put('Barrel', add(grip, rotate(gun, (0, end-.065*impulse, .051))), gun)
    for s, tag in SIDES:
        if leader:
            # The flexible panels pivot at the belt as the legs kick out.
            pose.put('Tabard.'+tag, add(hip, rotate(waist, (.182*s, 0, 0))),
                     mul(waist, rot(1.55*down+.12*moving*sin(phase)*s)))
        if moving:
            y, z = step(t+(s<0)*.5, stride, .34 if run else .56, .257 if run else .116)
        else:
            y, z = -s*.1, 0
        ankle = (s*(.14 if moving else .158), y*(1-down)+.418*down, .098+z)
        pelvis = add(hip, rotate(waist, (.104*s, 0, 0)))
        knee = hinge(pelvis, ankle, UPPER, LOWER, (.202*s, 1, .15+down))
        pose.link('Thigh.'+tag, pelvis, knee)
        pose.link('Shin.'+tag, knee, ankle)
        pose.put('Boot.'+tag, ankle, rot(-z*.83, 0, -s*(.035 if moving else .144)))
        shoulder = add(centre, rotate(torso, (.239*s, .008, .461)))
        hand = add(grip, rotate(gun, (0, (.235 if s < 0 else 0), -.028)))
        elbow = hinge(shoulder, hand, .321, .292, (.79*s, -.51, -1))
        pose.link('Bicep.'+tag, shoulder, elbow)
        pose.link('Vambrace.'+tag, elbow, hand)
        pose.put('Glove.'+tag, hand, gun)


def soldier(index):
    name, accent = KITS[index]
    rig = Rig(name)
    heavy, leader = index == 1, index == 2
    equipment(rig, leader, heavy)
    for mode, frames, stride in [('Idle', 96, 0), ('Walk', 30, 1.21), ('Fire', 45, 0),
                                 ('Run', 20, 2.26), ('Fall', 35, 0)]:
        rig.clip(mode, frames, stride, lambda pose, t: animate(pose, t, mode, heavy, leader), mode != 'Fall')
    return rig, Paint(accent).infantry()
