"""Private Across the river level. One metre is 128 game units."""
from collections import defaultdict
from pathlib import Path
from struct import pack, pack_into, unpack_from
import sys
import subprocess
from tempfile import TemporaryDirectory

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
        place(level,'baron',brains['baron'],x,y,2048,7,2,0x1000)
    battery = level.add_script((pack/'battery.script').read_text(),dict(shot=8,anim=1,reach=5400))
    # One clean launcher hit, like the surviving encounter. A barrel
    # obscured by the left plinth still spends a missile on the stone.
    place(level,'tank',battery,0,5888,2048,15,8,0x20)
    level.table = level.table[first:]
    return level


def theed(exe):
    subprocess.run(['cc',str(Path(__file__).with_name('theed_export.c')),'-lm','-o',exe],check=True)
    return exe


def verify(data):
    level = Level(data)
    assert [a['name'] for a in level.actors] == [
        'nguard','nguard','nrguard','pwrrckt1',*(['baron']*4),'tank']
    x,y,z = unpack_from('<3h',data,0x2c)
    assert z==FLOOR and -1792<x<1792 and -1024<y<3072, 'Entrance off the near bank'
    positions = [(x,y)]
    for i,a in enumerate(level.actors):
        assert level.waypoints(i)==[a['pos']] and a['pos'][2]==FLOOR
        assert bool(a['flags'] & 1)==(i!=3)
        assert data[a['at']+24]==(1,1,1,19,2,2,2,2,8)[i]
        assert a['script'] < level.u32(8)
        x,y,_ = a['pos']
        if a['name']=='tank':
            model = unpack_from('<I',data,level.u32(7)+4*a['model'])[0]
            radius = unpack_from('<h',data,model+0x28)[0]
            with TemporaryDirectory() as tmp:
                exe = theed(Path(tmp)/'theed')
                assert subprocess.run([exe,str(x),str(y),str(radius)]).returncode==0, 'Invalid tank ground'
        assert all((x-u)**2+(y-v)**2 >= 96**2 for u,v in positions)
        positions.append((x,y))
    check_ground(data,positions)


class Plaza(Scene):
    def __init__(self, original):
        self.cells = defaultdict(lambda: defaultdict(list))
        world = World(original)
        self.paint = self
        self.ids = {}
        self.textures = bytearray(original[world.textures:world.kinds])
        self.textures.extend(bytes(-len(self.textures)%24))
        self.kinds = bytearray(8) + pack('<4I', WALL, 0, GROUND, 0)
        self.ids['floor',GROUND] = 2
        self.crops = {}
        with TemporaryDirectory() as tmp:
            exe = theed(Path(tmp)/'theed')
            rows = subprocess.check_output([exe],text=True).splitlines()
        for row in rows:
            key,*args = row.split()
            if key=='cover':
                x,y,u,v,h = [4*round(float(q)*32) for q in args]
                for left in range(x,u,256):
                    for z in range(0,h,256):
                        self.box(left,y,min(256,u-left),v-y,z,min(256,h-z),None,'floor')
                continue
            top,bottom = map(int,args[:2])
            points = [tuple(float(q)*128 for q in args[i:i+3]) for i in range(2,14,3)]
            self.surface(int(key),points,top,bottom)
        # The engine uses tile zero for invisible collision. Retain the
        # original contact footprints, independent of decorative cutouts.
        for lo,hi in [(-1024,3072),(5248,7680)]:
            for x in range(-1792,1792,256):
                for y in range(lo//256*256,hi,256):
                    self.add('floor',[(x+i,j,0) for j in (max(lo,y),y+256) for i in (0,256)],GROUND)
                for y in (lo,hi):
                    self.panel(None,(x,y),(x+256,y),0,88 if y>0 else 256)
                    if y<0:
                        self.panel(None,(x,y),(x+256,y),256,512)
            for y in range(lo,hi,256):
                for x in (-1792,1792):
                    self.panel(None,(x,y),(x,y+256),0,108)
        assert len(self.textures)<=4096*24 and len(self.kinds)<=4096*8

    def surface(self, tile, points, top, bottom):
        """Cut authored quads to fit LVL vertex ranges, retaining UV orientation."""
        desc = self.textures[24*tile:24*(tile+1)]
        def cut(p, start=0., end=1.):
            # Preserve thin raised inlays above their paving after quantisation.
            # The flowers sit .012 m above the hedge, less than half
            # a vertical grid step. Keep their authored layer distinct.
            xyz = [(2*round(x/2),2*round(y/2),
                    4*(round((z-.012*128)/4)+1) if tile in (325,327) else 4*round(z/4))
                   for x,y,z,_,_ in p]
            if len(set(xyz))<3:
                return
            for axis,values in enumerate(zip(*xyz)):
                extent = (256*((max(values)-1)//256)-min(values) if axis==2
                          else max(values)-256*(min(values)//256))
                if extent <= (252 if axis==2 else 510):
                    continue
                a,b,c,d = p
                def mid(i,j):
                    return tuple((s+t)/2 for s,t in zip(i,j))
                if abs(a[axis]-b[axis])+abs(c[axis]-d[axis]) >= abs(a[axis]-c[axis])+abs(b[axis]-d[axis]):
                    cut((a,mid(a,b),c,mid(c,d)),start,end)
                    cut((mid(a,b),b,mid(c,d),d),start,end)
                else:
                    cut((a,b,mid(a,c),mid(b,d)),start,(start+end)/2)
                    cut((mid(a,c),mid(b,d),c,d),(start+end)/2,end)
                return
            uv = bytes(round(n) for v in p for n in v[3:])
            index = tile
            if uv!=desc[4:12]:
                if (tile,uv) not in self.crops:
                    self.crops[tile,uv] = len(self.textures)//24
                    self.textures.extend((desc[:4]+uv)*2)
                index = self.crops[tile,uv]
            # Keep RGB555 and encode the remaining falloff for this slice.
            # Restarting the full shade at every cut striped the arches.
            def shade(t):
                return [((top>>n)&255)*(1-t)+((bottom>>n)&255)*t for n in (0,8,16)]
            rgb = shade(start)
            tint = sum(round(c*31/255)<<(5*i) for i,c in enumerate(rgb))
            fade = max(0,min(31,round(64*(1-sum(shade(end))/sum(rgb)))))
            material = index | (tint<<12) | (fade<<27)
            if (material,0x80000000) not in self.ids:
                self.ids[material,0x80000000] = len(self.kinds)//8
                self.kinds.extend(pack('<II',0x80000000,material))
            self.add(material,xyz,0x80000000)
        cut([(*v,*desc[4+i*2:6+i*2]) for i,v in enumerate(points)])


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
