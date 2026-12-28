"""Three original field kits on a common two-handed rifle rig."""
from math import cos, sin, tau

from .paint import Paint
from .rig import Rig, add, ease, hinge, mul, rot, rotate, step

KITS = (('Rifleman', '#30618d'), ('Heavy gunner', '#bd6828'), ('Squad leader', '#a23532'))
SIDES = ((-1, 'L'), (1, 'R'))
UPPER, LOWER = .464, .461


def helmet(head, leader, heavy):
    # The visor wraps the brow. The cheek facets narrow towards the filter.
    head.loft([(.015, .192, .194, .033), (.117, .278, .283, .021),
               (.205, .282, .293, .013), (.274, .238, .248), (.315, .138, .164, -.014)],
              [('breather', 'rim', 'bone', 'rim', 'rim', 'rim', 'bone', 'rim'),
               ('visor', 'boot', 'ear', 'rim', 'rim', 'rim', 'ear', 'boot'),
               ('crest', 'bone', 'bone', 'bone', 'crest', 'bone', 'bone', 'bone'),
               ('crest', 'bone', 'bone', 'bone', 'crest', 'bone', 'bone', 'bone')],
              8, ('boot', 'crest'))
    if leader:
        head.box((-.154, -.008, .259), (.025, .035, .227), 'iron')
        head.box((-.154, .012, .367), (.046, .092, .051), 'receiver')
    if heavy:
        head.loft([(.196, .308, .198, .086), (.233, .296, .201, .073)], 'signal')


def equipment(rig, leader, heavy):
    hip = rig.part('Pelvis')
    hip.loft([(-.10, .302, .21), (.096, .366, .255)], 'belt')
    body = rig.part('Torso', 'Pelvis')
    body.loft([(.048, .312, .219), (.265, .347, .245)], ('abdomen', 'rib', 'back', 'rib'))
    body.loft([(.239, .365, .28), (.456, .491, .343, .016), (.553, .335, .246)],
              [('chest', 'bone', 'boot', 'bone', 'back', 'bone', 'boot', 'bone'),
               ('bone', 'bone', 'bone', 'rim', 'rim', 'rim', 'bone', 'bone')],
              8, ('rim', 'rim'))
    body.box((0, 0, .569), (.172, .157, .1), 'rib', caps=False)
    if heavy:
        body.box((0, -.175, .313), (.326, .15, .473), ('iron', 'tool', 'back', 'tool'), ('rim', 'vent'))
    if leader:
        # A single over-shoulder guard and a split tabard, clear of the knees.
        body.loft([(.445, .294, .363, 0, .219), (.579, .237, .29, 0, .206)],
                  'signal', caps=('boot', 'signal'))
        for s, tag in SIDES:
            panel = rig.part('Tabard.'+tag, 'Pelvis')
            panel.face(((s*.053, .094, -.348), (s*.053, -.207, -.389),
                        (0, -.126, .039), (0, .09, .039)), 'skirt')
    helmet(rig.part('Helmet', 'Torso'), leader, heavy)
    for s, tag in SIDES:
        thigh = rig.part('Thigh.'+tag, 'Pelvis')
        thigh.loft([(-UPPER-.025, .128, .153), (-.364, .16, .17), (-.038, .191, .214)],
                   ['boot', ('bone', 'rim', 'rim', 'bone')], 4, ('boot', 'boot'))
        shin = rig.part('Shin.'+tag, 'Thigh.'+tag)
        shin.loft([(-LOWER+.018, .11, .134), (-.155, .156, .177), (.02, .16, .164, .024)],
                  [('shin', 'rim', 'bone', 'rim'), ('arm', 'bone', 'rib', 'bone')], 4, ('boot', 'bone'))
        foot = rig.part('Boot.'+tag, 'Shin.'+tag)
        foot.loft([(-.098, .143, .288, .055), (-.058, .146, .291, .055),
                   (.054, .121, .204, .012)], ['boot', 'rim'], 4, ('boot', 'bone'))
        arm = rig.part('Bicep.'+tag, 'Torso')
        bulk = .196 if heavy else .164
        arm.loft([(-.341, .114, .112), (-.256, .128, .132), (-.121, bulk, bulk), (.061, bulk*.92, bulk*.9)],
                 ['boot', 'bone', 'arm'], caps=('boot', 'signal'))
        forearm = rig.part('Vambrace.'+tag, 'Bicep.'+tag)
        forearm.loft([(-.272, .086, .093), (-.045, .143, .128), (.011, .106, .101)],
                     [('gauntlet', 'bone', 'rim', 'gauntlet'), 'boot'], caps=('boot', 'boot'))
        grip = rig.part('Glove.'+tag, 'Vambrace.'+tag)
        grip.box((0, 0, 0), (.095, .114, .102), ('boot', 'tool', 'boot', 'tool'))

    gun = rig.part('Blaster', 'Torso')
    end = .77 if heavy else .491 if leader else .67
    gun.loft([(-.012, .072, .402, .083), (.102, .081, .435, .083)],
             ('iron', 'receiver', 'iron', 'receiver'), caps=('boot', 'iron'))
    gun.box((0, -.207, .045), (.068, .206, .079), 'boot')
    gun.box((0, .085, -.045), (.068, .078, .123), 'rib')
    if heavy:
        gun.cylinder((-.099, .101, .025), (.099, .101, .025), .129, 'iron', 8, 'tool')
        gun.cylinder((0, .29, .051), (0, end-.111, .051), .083, 'receiver', 8, 'iron')
    else:
        gun.box((0, .023, .127), (.054, .174, .064), 'receiver')
        gun.cylinder((0, .28, .051), (0, end-.075, .051), .029, 'iron', 5)
    muzzle = rig.part('Barrel', 'Blaster')
    muzzle.cylinder((0, -.144, 0), (0, 0, 0), .098 if heavy else .044, 'rib', 6, 'bore')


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
           (.806 if run else .9) + bob - (.67 if heavy else .691)*down - .035*aim)
    waist = rot(.15*down, 0, .11*sin(phase)*moving-.07)
    pose.put('Pelvis', hip, waist)
    torso = rot(-.236*run+.027*impulse-.068*aim+(1.61 if heavy else 1.735)*down, .032*sin(phase),
                -.13-.154*aim-.132*moving*sin(phase))
    centre = add(hip, (0, 0, .053))
    pose.put('Torso', centre, torso)
    neck = add(centre, rotate(torso, (0, .022, .56)))
    pose.put('Helmet', neck, rot(.014*cos(phase)-.06*aim+1.66*down,
                                 .05*sin(phase), .36*sin(phase)*(1-moving)*(1-aim)-.03))
    grip = add(centre, rotate(torso, (.109-.027*aim, .25-.061*impulse,
                                      .302+.097*aim-.038*heavy+.023*moving*cos(phase))))
    gun = mul(torso, rot(-.233+.274*aim+.106*run+.082*impulse, 0,
                         .831-.534*aim+.084*sin(phase)))
    pose.put('Blaster', grip, gun)
    end = .77 if heavy else .491 if leader else .67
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
        ankle = (s*(.14 if moving else .171), y*(1-down)+.418*down, .098+z)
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
