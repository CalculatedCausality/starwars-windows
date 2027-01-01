"""Private Across the river level. One metre is 128 game units."""
from collections import defaultdict
from pathlib import Path
from struct import pack, pack_into
import sys

sys.path.insert(0,str(Path(__file__).resolve().parent))

from field import FLOOR, WALL
from front_terrain import Scene, GROUND
from map import World
import droids
import fronts
from level import Level
from mission import Mission, after, dead, enter, wake, win


def place(level, name, script, x, y, facing, hp, side, flags, active=True):
    src = next(a['id'] for a in level.actors if a['name']==name)
    slot = level.add(src, [(x,y,FLOOR)], script=script, facing=facing, health=hp)
    at = level.record(slot)
    pack_into('<IBB', level.g, at, flags | active, 0, 0)
    pack_into('<hhB', level.g, at+0x14, 20000, 24000, side)
    level.g[at+0x19:at+0x34] = bytes(27)
    level.g[at+0x50:at+0x62] = bytes(18)


def people(level):
    idle = level.add_script('RUN_STATE\nstate st\nSPEED 0\nEND\n', {})
    place(level,'nguard',idle,-218,512,2048,999,1,0)
    place(level,'nguard',idle,256,640,2048,999,1,0)
    place(level,'nrguard',idle,-1280,2432,3072,999,1,0)
    # This is a real slot-four pickup. Enable contact only after the briefing.
    place(level,'pwrrckt1',idle,-1132,2458,0,999,19,0x20,False)


def forces(original, pack):
    level = fronts.garden(original)
    first = len(level.table)
    brains = droids.add_brains(level, original, droids.brain_source(pack))
    people(level)
    # The first left rifle is just outside the corner of the flower bed.
    for x,y in ((-976,2048),(-512,2560),(1280,2432),(640,2816)):
        place(level,'baron',brains['baron'],x,y,2048,7,2,0x1000,False)
    battery = level.add_script((pack/'battery.script').read_text(),dict(shot=8,anim=1,reach=5400))
    place(level,'tank',battery,0,5888,2048,50,8,0x20,False)
    level.table = level.table[first:]
    return level


def verify(data):
    level = Level(data)
    assert [a['name'] for a in level.actors] == [
        'nguard','nguard','nrguard','pwrrckt1',*(['baron']*4),'tank']
    positions = [(0,0)]
    for i,a in enumerate(level.actors):
        assert level.waypoints(i)==[a['pos']] and a['pos'][2]==FLOOR
        assert bool(a['flags'] & 1)==(i<3)
        assert data[a['at']+24]==(1,1,1,19,2,2,2,2,8)[i]
        assert a['script'] < level.u32(8)
        x,y,_ = a['pos']
        assert all((x-u)**2+(y-v)**2 >= 96**2 for u,v in positions)
        positions.append((x,y))
    check_ground(data,positions)


class Plaza(Scene):
    def __init__(self, original):
        self.cells = defaultdict(lambda: defaultdict(list))
        world = World(original)
        self.paint = self
        self.ids = {}
        self.textures = original[world.textures:world.kinds]
        self.kinds = bytearray(8) + pack('<II', WALL, 0)
        for tile in (6, 7, 11, 15, 17, 18, 33, 36, 41, 103, 130, 313, 325, 327, 330, 406, 426):
            assert 24*(tile+1) <= len(self.textures)
            for flags in (WALL, GROUND):
                self.ids[tile, flags] = len(self.kinds)//8
                self.kinds.extend(pack('<II', flags, tile))

        for x in range(-2560, 2560, 256):
            for y in range(-1024, 7168, 256):
                water = 3072 <= y < 5248
                edge = x in (-1792, 1536) or y == 2816
                tile = (7 if water else 130 if y >= 5248 else 18 if abs(x+128)>1792
                        else 36 if edge else 325 if abs(x+128)<384 and 1024<=y<1536 else 33)
                z = -224 if water else 0
                if water:
                    self.add(6, [(x+i,y+j,-304) for j in (0,256) for i in (0,256)], GROUND)
                self.add(tile, [(x+i, y+j, z) for j in (0, 256) for i in (0, 256)], GROUND)
            for y in (3072, 5376):
                self.panel(103, (x,y), (x+256,y), -304, 0)
                self.panel(41, (x,y), (x+256,y), 0, 88)
            self.gallery((x,7168), (x+256,7168), (0,256))
            self.gallery((x,-1024), (x+256,-1024), (0,-256))
        for sign in (-1,1):
            for y in range(-1024,7168,256):
                x = sign*2560
                self.gallery((x,y), (x,y+256), (sign*256,0))
                if 3072<=y<5376:
                    self.panel(103,(x,y),(x,y+256),-304,0)
                if y < 3072:
                    x = sign*1792
                    self.panel(41, (x,y), (x,y+256), 0, 108)
            for end,dy in ((7168,256),(-1024,-256)):
                x = sign*2560
                self.panel(426,(x,end),(x,end+dy),128,512)
                self.panel(426,(x,end),(x+sign*256,end),128,512)
            for x,y,h in ((640,1152,296),(896,2816,256)):
                x = sign*x-128
                self.box(x,y-128,256,256,0,40,313,11)
                self.box(x+32,y-96,192,192,40,h-80,330,11)
                self.box(x,y-128,256,256,h-40,40,17,11)
            for x,y,width,depth,h in ((896,384,512,204,160),(1024,1536,512,204,180),
                                      (448,2048,384,192,152)):
                for dx in range(0,width,width//2):
                    u = sign*(x+dx) - (width//2 if sign<0 else 0)
                    self.box(u,y,width//2,depth,0,52,103,11)
                    self.box(u,y,width//2,depth,52,h-52,18,327)

    def gallery(self, a, b, offset):
        # Recess the windows behind the transparent parts of the arch.
        c,d = [(x+offset[0],y+offset[1]) for x,y in (a,b)]
        self.panel(103,a,b,0,128)
        self.panel(406,a,b,128,512)
        self.panel(426,c,d,128,512)
        self.panel(17,a,b,512,568)
        self.panel(41,b,a,568,712)
        self.panel(103,c,d,512,768)
        self.add(15,[(*c,768),(*d,768),(*a,568),(*b,568)])


def check_ground(data, positions):
    world = World(data)
    deck = set()
    for x,y,z,_,word in world.blocks():
        for _,flags,tile,pts in world.faces(x,y,z,word):
            a,b,c = zip(*pts)
            if flags == GROUND and min(c)==max(c)==FLOOR:
                assert tile != 7
                deck.add((min(a),min(b)))
            if flags == WALL and min(c)<=FLOOR<max(c):
                for u,v in positions:
                    assert not (min(a)-48<u<max(a)+48 and min(b)-48<v<max(b)+48), (u,v,pts)
    assert all((x,y) in deck for x in range(-1792,1792,256) for y in range(-768,3072,256))
    assert all((x//256*256,y//256*256) in deck for x,y in positions)


def build(ext, out):
    original = (ext/'GARDEN.LVL').read_bytes()
    scene = Plaza(original)
    level = forces(original, Path(__file__).resolve().parents[1]/'packs'/'first-pack')
    data = fronts.assemble(level,original,scene,(0,0,FLOOR),0,(0,-680,FLOOR+416))
    verify(data)
    mission = Mission(scene.ids)
    mission.group('patrol',range(4,8))
    mission.group('armour',[8])
    # Both conversations on the south side finish in safety. Either flank
    # reaches the same battle when the player leaves the soldiers behind.
    mission.when(enter((-2560,2560,1024,3072)),then=[wake('patrol'),wake('armour')])
    mission.when(dead('armour'),then=[after(47,win())])
    out.mkdir(parents=True,exist_ok=True)
    for suffix in ('VRM','VRJ'):
        (out/f'RIVERBANK.{suffix}').write_bytes((ext/f'GARDEN.{suffix}').read_bytes())
    (out/'RIVERBANK.LVL').write_bytes(data)
    (out/'RIVERBANK.MIS').write_bytes(mission.text().encode('ascii'))
    print('RIVERBANK: verified deck, spawn clearance, scripts and nine placements')


if __name__=='__main__':
    root = Path(__file__).resolve().parents[1]
    ext = Path(sys.argv[1]) if len(sys.argv)>1 else root/'extracted'
    build(ext,root/'built')
    if len(sys.argv)>2:
        # A separate test archive keeps the public Pages inventory pinned.
        sys.path.insert(0,str(root.parent/'web'))
        import records
        import world_data
        files = records.world_inputs(ext,ext.parent/'built')
        for suffix in ('LVL','VRJ','VRM'):
            name = f'modding/built/RIVERBANK.{suffix}'
            files[name] = root.parent/name
        world_data.convert(files,Path(sys.argv[2]),campaign=True)
