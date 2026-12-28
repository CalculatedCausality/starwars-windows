"""Build the changed native level files from modding/extracted."""
from pathlib import Path
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from level import Level
import droids
import models
import field
import gungans

root = Path(__file__).resolve().parents[1]
ext = root / 'extracted'
pack = root / 'packs' / 'first-pack'
out = root / 'built'


def quest(level):
    """The stranded astromech offers supplies; a second one patrols the wall."""
    t = level.add_texts(['(It whistles sadly and rolls closer.)\rI know where the guards keep their supplies!',
                         'Then show me, little one.', 'Not now. Stay out of trouble.',
                         '(It gives a happy whistle.)\rHere! And please... get me off this ship!'])
    script = level.add_script((pack / 'stranded-droid.script').read_text(encoding='utf-8'),
                              dict(ask=t[0], yes=t[1], later=t[2], thanks=t[3]))
    assert level.actors[89]['name'] == 'r2blk'
    supplies = level.add(73, [(-1750, 6900, -22016)], here=False)
    level.add(89, [(-1600, 6800, -22004)], script=script, others=[supplies], facing=2048)
    level.add(89, [(-1900, 7150, -22004), (-1900, 7000, -22004), (-1900, 7400, -22004)])


def exits(level):
    """Two astromechs link the start and the far hangar rooms."""
    script = level.add_script((pack / 'exit.script').read_text(encoding='utf-8'), {})
    there = level.add(89, [(3712, 12928, -22016)], here=False, facing=2048)
    back = level.add(89, [(-1400, 6700, -22016)], here=False, facing=2048)
    level.add(89, [(-1200, 7250, -22004)], script=script, others=[there], health=999)
    level.add(89, [(3712, 13500, -22016)], script=script, others=[back], health=999)


def build():
    out.mkdir(exist_ok=True)
    brain = droids.brain_source(pack)
    for name in ('FEDSHIP', 'SWAMP', 'GARDEN', 'QUEEN', 'ASSAULT', 'FINAL'):
        original = (ext / f'{name}.LVL').read_bytes()
        level = Level(field.lay(original) if name == 'GARDEN' else original)
        # FEDSHIP script 3 sets world[3] = 2 on proximity, releasing
        # Qui-Gon's gas-room wait even before the commander has a clear shot.
        report = droids.upgrade(level, original, brain, preserve=(3,) if name == 'FEDSHIP' else ())
        if name == 'GARDEN':
            spots = [(-4608, -10240, -24450), (-4608, -9728, -24450), (-4608, -10752, -24450),
                     (-4096, -10240, -24450), (-4096, -9728, -24450)]
            models.add_guard(level, (ext / 'GUNGA.LVL').read_bytes(), pos=spots[0])
            models.write_guard_vrm(level, ext, out)
            gungans.army(level, spots, pack)
            gungans.battle(level, (-7560, -10150, -24450), pack)
        elif name == 'FEDSHIP':
            quest(level)
            exits(level)
        (out / f'{name}.LVL').write_bytes(level.finish())
        print(name, report, len(level.table), 'spawns')


if __name__ == '__main__':
    build()
