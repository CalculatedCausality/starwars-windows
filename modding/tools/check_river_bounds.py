"""Mutate the actual entry and both copies of the tank placement in memory."""
from pathlib import Path
from struct import pack_into
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
from river_level import verify, Level, FLOOR


def check(data):
    verify(data)
    tank = Level(data).actors[8]['at']
    for offsets,y,reason in [([0x2c],4000,'Entrance off the near bank'),
                             ([tank+0x44,tank+0x64],5400,'Invalid tank ground')]:
        broken = bytearray(data)
        for offset in offsets:
            pack_into('<3h',broken,offset,0,y,FLOOR)
        try:
            verify(broken)
        except AssertionError as error:
            assert str(error)==reason, error
            print(reason,y)
        else:
            raise AssertionError(f'accepted y={y}')


if __name__=='__main__':
    check((Path(__file__).resolve().parents[1]/'built/RIVERBANK.LVL').read_bytes())
