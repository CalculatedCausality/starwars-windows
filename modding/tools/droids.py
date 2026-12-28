"""Give a level's battle droids the squad brain and bring more of them. Works on any level that has droids."""
import os
from scripts import Level as Decoded, OPS

# A script using any of these moves the story on: its droid keeps it.
STORY = {'DONE_ON', 'DONE_OFF', 'DONE_SET', 'MAKE', 'TRIGGER', 'CAMERA', 'SCENE', 'TALK', 'PLAYER_ACT',
         'FACES', 'FACES_ON', 'FACES_OFF', 'PART', 'PART_ON', 'PART_OFF', 'SET_SIDE', 'EMITTER', 'SPECIAL'}
# Speech IDs address the shared disc archive, even in levels without these subtitles.
BARKS = {'spot': (2276, 'Get them!'), 'down': (2275, 'Security breach!'), 'attack': (2274, 'Shoot to kill!')}


def battle(name):
    return name.startswith('baron') and name != 'baronbaz'


def kit(dec, scripts):
    """The shot (kind, spread, target, animation), aiming animation and death animation this model already uses."""
    shot, aim, death = None, None, None
    for n in scripts:
        steps = dec.steps(n)[0]
        for k, (i, other, op, d) in enumerate(steps):
            name = OPS.get(op, ('',))[0]
            if name == 'SHOOT' and shot is None:
                shot = d
            if name == 'ANIM' and d and d[1]:
                after = [OPS.get(x[2], ('',))[0] for x in steps[k + 1:k + 3]]
                before = [OPS.get(x[2], ('',))[0] for x in steps[max(0, k - 4):k]]
                if 'DIE' in after and death is None:
                    death = d[1]
                elif 'SHOOT' in before and aim is None:
                    aim = d[1]
    return shot, aim if aim is not None else 9, death if death is not None else 6


def upgrade(level, data, brain, *, preserve=(), reinforcements=True, spots=None):
    """Give each new squad mate a position keyed by its original actor, or use a patrol point."""
    dec = Decoded(data)
    droids = [a for a in level.actors if battle(a['name'])]
    ops = {n: {OPS.get(s[2], ('',))[0] for s in dec.steps(n)[0][1:]} for n in {a['script'] for a in droids}}
    plain = {n for n, o in ops.items() if 'SHOOT' in o and not o & STORY}
    plain.difference_update(preserve)
    models = sorted({a['name'] for a in droids})
    if not plain:
        return None

    lines = level.texts()
    say, missing = {}, []
    for key, (number, _) in BARKS.items():
        hit = [i for i, (id_, _) in enumerate(lines) if id_ == number]
        if hit:
            say[key] = hit[0]
        else:
            missing.append(key)
    if missing:
        say.update(zip(missing, level.add_texts([BARKS[key] for key in missing])))

    brains = {}
    for model in models:
        mine = sorted({a['script'] for a in droids if a['name'] == model and a['script'] in plain})
        shot, aim, death = kit(dec, mine or sorted(plain))
        shot = shot or [1, 0, 1, 4]
        brains[model] = level.add_script(brain, dict(say, aim=aim, death=death,
                                                     k0=shot[0], k1=shot[1], k2=shot[2], k3=shot[3]))

    rewired = added = rollers = 0
    for a in droids:
        if a['script'] in plain:
            level.set_script(a['id'], brains[a['name']])
            rewired += 1
    if not reinforcements:
        return brains
    for a in level.actors:
        wheel = a['name'].startswith('destroyr')
        if not (battle(a['name']) or wheel) or not a['flags'] & 1 or a['flags'] & 0x2000:
            continue
        if spots and a['id'] in spots:
            spot = spots[a['id']]
        else:
            here = a['pos']
            far = [w for w in level.waypoints(a['id']) if 120 <= abs(w[0] - here[0]) + abs(w[1] - here[1]) <= 1400]
            spot = max(far, key=lambda w: abs(w[0] - here[0]) + abs(w[1] - here[1])) if far else (here[0] + 190, here[1], here[2])
        if wheel:
            level.add(a['id'], [spot], health=max(1, a['health'] // 2))
            rollers += 1
        else:
            # QUEEN's tank operator has 900 health because its script reacts
            # to a single hit. Its squad mate uses the ordinary combat script.
            health = a['health']
            if 'SHOOT' not in ops[a['script']]:
                health = min(health, max((d['health'] for d in droids if d['name'] == a['name']
                                          and d['script'] in plain), default=health))
            level.add(a['id'], [spot], script=brains[a['name']], health=health)
            added += 1
    return f'{rewired} droids rewired, {added} battle droids and {rollers} droidekas added'


def brain_source(pack):
    return open(os.path.join(pack, 'droid.script')).read()
