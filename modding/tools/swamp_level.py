"""Private SWAMP actor tables and contact deck. Build the canopy at load time
to preserve vertex colours and keep foliage outside the 17-bit shape pool."""
from collections import defaultdict
from pathlib import Path
from struct import pack, pack_into, unpack_from
import sys
import subprocess
from tempfile import TemporaryDirectory
from math import sin, cos, tau, hypot

sys.path.insert(0, str(Path(__file__).resolve().parent))
from river_level import Scene, World, GROUND, WALL, FLOOR, Mission, fronts, place
from level import Level
import droids


def course():
    with TemporaryDirectory() as tmp:
        exe = Path(tmp)/'course'
        subprocess.run(['cc',Path(__file__).with_name('swamp_course.c'),'-lm','-o',exe],check=True)
        rows = subprocess.check_output([exe],text=True).splitlines()
    trees, scouts = [], []
    for row in rows:
        kind,a,b,c = row.split()
        x,y,r = int(a),int(b),int(c)
        if kind=='tree':
            trees.append((x,y,r))
            continue
        for j in range(49):
            u = x+(-1 if j%2 else 1)*((j+1)//2)*64
            if all(hypot(u-i,y-k)>=s+116 for i,k,s in trees):
                assert abs(u-x)+6*128+116<r
                scouts.append((u,y))
                break
    assert len(trees)==10 and len(scouts)==14
    return trees,scouts


class Channel(Scene):
    def encode(self, original):
        # Scene copies the palette but no glow records. SWAMP has a nonzero
        # record count immediately after the palette, unlike GARDEN.
        lights = World(original).lights
        return super().encode(original[:lights+512]+bytes(4)+original[lights+516:])

    def __init__(self, original, trees):
        self.cells = defaultdict(lambda: defaultdict(list))
        self.paint = self
        world = World(original)
        self.textures = original[world.textures:world.kinds]
        self.kinds = bytes(8) + pack('<4I', WALL, 0, GROUND, 0)
        self.ids = {('floor', GROUND): 2}
        for x,y,r in trees:
            rim = [(x+2*round(r*cos(tau*i/12)/2),y+2*round(r*sin(tau*i/12)/2)) for i in range(12)]
            for a,b in zip(rim,rim[1:]+rim[:1]):
                for z in (0,256):
                    self.panel(None,a,b,z,z+256)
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


def verify(data,scouts):
    level = Level(data)
    assert unpack_from('<3h',data,0x2c)==(0,0,FLOOR), 'Invalid boarding entrance'
    assert [a['name'] for a in level.actors[:2]]==['quiweap','jarjar']
    assert len(level.actors)==20
    positions = [(0,0),(0,499)]
    for i,a in enumerate(level.actors):
        x,y,z = a['pos']
        assert level.waypoints(i)==[a['pos']] and z==FLOOR
        assert a['flags']&1 and a['health']>0 and a['script']<level.u32(8)
        assert all(hypot(x-u,y-v)>=96 for u,v in positions), 'Overlapping spawn'
        positions.append((x,y))
        assert data[a['at']+24]==(2 if 2<=i<18 else 1)
        if i<2:
            assert (x,y)==((-174,174)[i],182*128), 'Invalid reunion'
        elif i<18:
            assert a['name']=='baron' and (x,y)==scouts[i-2], 'Invalid patrol'
        else:
            assert (x,y)==((-320,320)[i-18],320)
    # Check the encoded floor, including the dismount strip and both
    # approaches. A misplaced or missing cell must fail before export.
    world = World(data)
    deck = set()
    for x,y,z,_,word in world.blocks():
        for _,flags,_,points in world.faces(x,y,z,word):
            if flags==GROUND and set(points)=={(x+i,y+j,FLOOR) for i in (0,256) for j in (0,256)}:
                deck.add((x,y))
    assert all((x,y) in deck for x in range(-2560,2560,256)
               for y in range(-1536,24576,256)), 'Gap in channel deck'


def build(ext, out):
    original = (ext/'SWAMP.LVL').read_bytes()
    trees,scouts = course()
    scene = Channel(original,trees)
    level = fronts.garden(original)
    first = len(level.table)
    pack = Path(__file__).resolve().parents[1]/'packs/first-pack'
    brains = droids.add_brains(level,original,(pack/'channel.script').read_text())
    guards = droids.add_brains(level,original,droids.brain_source(pack))
    idle = level.add_script('RUN_STATE\nstate st\nSPEED 0\nEND\n', {})
    for name,x in [('quiweap',-174),('jarjar',174)]:
        place(level,name,idle,x,182*128,2048,999,1,0)
    scouts.extend([(-448,175*128),(448,175*128)])
    for x,y in scouts:
        place(level,'baron',(brains if y<170*128 else guards)['baron'],x,y,2048,7,2,0x1000)
    # The two groups are separated by the bends. Only the local party
    # should be active, so a stray shot cannot reach the distant reunion.
    for name,x in [('quiweap',-320),('jarjar',320)]:
        place(level,name,idle,x,320,2048,999,1,0)
    level.table = level.table[first:]
    for at in level.table:
        pack_into('<hh',level.g,at+0x14,6144,7680)
    data = fronts.assemble(level,original,scene,(0,0,FLOOR),0,(0,-730,FLOOR+570))
    verify(data,scouts)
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
