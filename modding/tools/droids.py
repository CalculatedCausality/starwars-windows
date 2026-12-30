"""Build squad scripts for the bonus maps from GARDEN's battle droid models."""
import os
from scripts import Level as Decoded, OPS

# Exclude story scripts when selecting combat animations and shots.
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


def add_brains(level, data, brain):
    """Return the squad script ID for each model used by bonus spawns."""
    dec = Decoded(data)
    droids = [a for a in level.actors if battle(a['name'])]
    ops = {n: {OPS.get(s[2], ('',))[0] for s in dec.steps(n)[0][1:]} for n in {a['script'] for a in droids}}
    plain = {n for n, o in ops.items() if 'SHOOT' in o and not o & STORY}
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
        # gungans.battle identifies its two donor templates by squad script ID.
        if model in ('baron', 'baroncom'):
            donor = next(a for a in droids if a['name'] == model and a['script'] in plain)
            level.set_script(donor['id'], brains[model])

    return brains


def brain_source(pack):
    return open(os.path.join(pack, 'droid.script')).read()
