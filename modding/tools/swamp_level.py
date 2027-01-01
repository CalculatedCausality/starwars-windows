"""Private SWAMP actor tables and contact deck. The engine builds the canopy
from lostSwampBuild because its foliage exceeds the 17-bit LVL shape pool."""
from collections import defaultdict
from pathlib import Path
from struct import pack, unpack_from
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from river_level import Scene, World, GROUND, WALL, FLOOR, Mission, fronts, place
from level import Level


class Channel(Scene):
    def encode(self, original):
        # Scene copies the palette but no glow records. SWAMP has a nonzero
        # record count immediately after the palette, unlike GARDEN.
        lights = World(original).lights
        return super().encode(original[:lights+512]+bytes(4)+original[lights+516:])

    def __init__(self, original):
        self.cells = defaultdict(lambda: defaultdict(list))
        self.paint = self
        world = World(original)
        self.textures = original[world.textures:world.kinds]
        self.kinds = bytes(8) + pack('<4I', WALL, 0, GROUND, 0)
        self.ids = {('floor', GROUND): 2}
        for x in range(-2560,2560,256):
            for y in range(-1536,24576,256):
                self.add('floor',[(x+i,y+j,0) for j in (0,256) for i in (0,256)],GROUND)
            for y in (-1280,896,21888,24320):
                for z in range(0,512,256):
                    self.panel(None,(x,y),(x+256,y),z,z+256)
        for x in (-1152,1152):
            for y in range(-1536,24576,256):
                if y<896 or y>=21760:
                    for z in range(0,512,256):
                        self.panel(None,(x,y),(x,y+256),z,z+256)


def verify(data):
    level = Level(data)
    assert unpack_from('<3h',data,0x2c)==(0,0,FLOOR), 'Invalid boarding entrance'
    assert [a['name'] for a in level.actors[:2]]==['quiweap','jarjar']
    for i,a in enumerate(level.actors):
        x,y,z = a['pos']
        assert level.waypoints(i)==[a['pos']] and z==FLOOR
        if i<2:
            assert (x,y)==((-174,174)[i],182*128), 'Invalid reunion'


def build(ext, out):
    original = (ext/'SWAMP.LVL').read_bytes()
    scene = Channel(original)
    level = fronts.garden(original)
    first = len(level.table)
    idle = level.add_script('RUN_STATE\nstate st\nSPEED 0\nEND\n', {})
    for name,x in [('quiweap',-174),('jarjar',174)]:
        place(level,name,idle,x,182*128,2048,999,1,0)
    level.table = level.table[first:]
    data = fronts.assemble(level,original,scene,(0,0,FLOOR),0,(0,-730,FLOOR+570))
    verify(data)
    mission = Mission(scene.ids)
    out.mkdir(parents=True,exist_ok=True)
    for suffix in ('VRM','VRJ'):
        (out/f'CHANNEL.{suffix}').write_bytes((ext/f'SWAMP.{suffix}').read_bytes())
    (out/'CHANNEL.LVL').write_bytes(data)
    (out/'CHANNEL.MIS').write_text(mission.text(),encoding='ascii')


if __name__=='__main__':
    root = Path(__file__).resolve().parents[1]
    ext = Path(sys.argv[1])
    build(ext,root/'built')
    sys.path.insert(0,str(root.parent/'web'))
    import records, world_data
    files = records.world_inputs(ext,ext.parent/'built')
    for suffix in ('LVL','VRJ','VRM'):
        name = f'modding/built/CHANNEL.{suffix}'
        files[name] = root.parent/name
    target = Path(sys.argv[2])
    target.parent.mkdir(parents=True,exist_ok=True)
    world_data.convert(files,target,campaign=True)
