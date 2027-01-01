"""Build the standalone bonus maps from modding/extracted."""
from pathlib import Path
from struct import pack_into
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from level import Level
from tripod import build_tripod
import droids
import models
import field
import formations
import gungans
import fronts
import river_level
import swamp_level
import edit_mission

root = Path(__file__).resolve().parents[1]
ext = root / 'extracted'
pack = root / 'packs' / 'first-pack'
out = root / 'built'


def battle(original, brain):
    level = Level(original)
    b = level.g
    # Keep the fixed-address model and audio pools. Drop the entire Garden
    # text and map tail. add_guard validates the original script table.
    del b[level.u32(3):]
    models.add_guard(level, (ext / 'GUNGA.LVL').read_bytes(), pos=field.START)
    models.write_guard_vrm(level, ext, out)
    pack_into('<3I', b, 8, 0, len(b), len(b))
    level.text_end = len(b)
    pack_into('<2I', b, 0x20, 0, 0)
    brains = droids.add_brains(level, original, brain)
    squad = gungans.army(level, [field.START], pack)
    gungans.battle(level, squad, brains, pack)
    # Erase donor spawns, scripts, triggers and ambient emitters in the
    # fixed-offset prefix. The two retained audio tables straddle emitters.
    for start, end in ((level.u32(84), level.u32(107)), (level.u32(109), level.u32(89))):
        b[start:end] = bytes(end-start)
    for at in (0x158, 0x1b0):
        pack_into('<2I', b, at, 0, 0)
    b[0x2c:0x14c] = bytes(0x120)
    pack_into('<3h', b, 0x2c, *field.START)
    pack_into('<h', b, 0x36, 3072)
    pack_into('<3h', b, 0x3c, -6310, -10240, field.FLOOR+397)
    level.pad()
    pack_into('<I', b, 0x14, len(b))
    b.extend(field.world_bytes(original))
    result = level.finish()
    field.check(result)
    verified = Level(result)
    assert len(verified.table) == 271 and verified.u32(86) == verified.u32(108) == 0
    assert all(a['script'] < verified.u32(8) for a in verified.actors)
    (out / 'BATTLE.VRJ').write_bytes(field.vrj((ext / 'GARDEN.VRJ').read_bytes()))
    (out / 'BATTLE.LVL').write_bytes(result)
    edit_mission.write_pack_script(out / 'BATTLE.MIS', gungans.orders(verified).encode('ascii'))
    print('BATTLE', len(verified.table), 'spawns')
    for count in formations.LARGE_COUNTS:
        (out / f'BATTLE{count}.LVL').write_bytes(formations.population(result, count))
        print(f'BATTLE{count}', count, 'spawns')


def build_levels():
    brain = droids.brain_source(pack)
    battle((ext / 'GARDEN.LVL').read_bytes(), brain)
    fronts.build(ext, pack, out, brain)
    build_tripod(ext, out)
    river_level.build(ext, out)
    swamp_level.build(ext, out)


def build():
    def check_scripts():
        for name in sorted(edit_mission.PROMOTED_MAPS):
            edit_mission.check_pack_script(out / f'{name}.MIS')

    edit_mission.reject_link(out)
    if out.exists() and not (out / '.pack.lock').exists():
        check_scripts()  # Leave older packs untouched, even the lock file.
    out.mkdir(exist_ok=True)
    with edit_mission.pack_lock(out):
        check_scripts()
        build_levels()
        edit_mission.apply_overrides(out)


if __name__ == '__main__':
    build()
