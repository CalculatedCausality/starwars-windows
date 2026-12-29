"""Build the changed native level files from modding/extracted."""
from os import linesep
from pathlib import Path
from struct import pack_into
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from level import Level
from level_names import PACKED_CAMPAIGN
from tripod import build_tripod
import droids
import models
import field
import formations
import gungans
import fronts
import geonosis
import units
import edit_mission
import campaign_missions

root = Path(__file__).resolve().parents[1]
ext = root / 'extracted'
pack = root / 'packs' / 'first-pack'
out = root / 'built'


def quest(level):
    """E by the stationary astromech calls supplies without opening dialogue."""
    script = level.add_script((pack / 'stranded-droid.script').read_text(encoding='utf-8'), {})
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
    brains = droids.upgrade(level, original, brain, reinforcements=False)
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


def campaign_script(name, level, destination):
    script = campaign_missions.build(name, level)
    if script:
        # Match the original Path.write_text bytes. Existing --keep records
        # made by Windows Python include CRLF in their base fingerprints.
        data = script.replace('\n', linesep).encode('ascii')
        edit_mission.write_pack_script(destination / f'{name}.MIS', data)


def campaign_level(name, original, brain, destination):
    level = Level(original)
    # FEDSHIP script 3 sets world[3] = 2 on proximity, releasing
    # Qui-Gon's gas-room wait even before the commander has a clear shot.
    # In FINAL, 27's patrol turns just inside a cabinet. An eastward
    # offset from 28 crosses the wall, beyond the edge of the floor.
    spots = {27: (5504, 2880, -22272), 28: (5248, 3200, -22272)} if name == 'FINAL' else {}
    report = droids.upgrade(level, original, brain, preserve=(3,) if name == 'FEDSHIP' else (),
                            spots=spots)
    if name == 'FEDSHIP':
        quest(level)
        exits(level)
    campaign_script(name, level, destination)
    (destination / f'{name}.LVL').write_bytes(level.finish())
    print(name, report, len(level.table), 'spawns')


def build_levels():
    brain = droids.brain_source(pack)
    for name in PACKED_CAMPAIGN:
        original = (ext / f'{name}.LVL').read_bytes()
        if name == 'GARDEN':
            battle(original, brain)
            (out / 'GARDEN.VRM').write_bytes((ext / 'GARDEN.VRM').read_bytes())
        campaign_level(name, original, brain, out)
    # These overlays use the unchanged level and artwork from extracted/.
    for name in campaign_missions.AUTHORS.keys() - set(PACKED_CAMPAIGN):
        campaign_script(name, Level((ext / f'{name}.LVL').read_bytes()), out)
    fronts.build(ext, pack, out, brain)
    geonosis.build(ext, pack, out, brain)
    units.build(out)
    build_tripod(ext, out)


def build():
    out.mkdir(exist_ok=True)
    with edit_mission.pack_lock(out):
        # Do not reset earlier levels' active edits only to stop at a player's
        # standalone script later in the same build.
        for name in (*campaign_missions.AUTHORS, 'BATTLE'):
            edit_mission.check_pack_script(out / f'{name}.MIS')
        build_levels()
        edit_mission.apply_overrides(out)


if __name__ == '__main__':
    build()
