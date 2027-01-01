"""Host only: python3 -IB web/bonus_test.py [data root]."""
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'modding/tools'))
import benchmark_native
from edit_mission import apply_overrides, generate, keep, level_names, material_limit, validate_export
from formations import population
from level_names import CAMPAIGN, CUSTOM


def check(root, source):
    built, ext = root/'modding/built', root/'modding/extracted'
    built.mkdir(parents=True)
    ext.mkdir()
    assert len(set(CAMPAIGN)) == 11 and level_names() == CUSTOM and set(CAMPAIGN).isdisjoint(CUSTOM)
    with patch.object(benchmark_native, 'ROOT', root):
        for name in CAMPAIGN:
            expected = {ext/f'{name}.{suffix}' for suffix in ('LVL', 'VRJ', 'VRM')}
            for path in expected | {built/f'{name}.MIS'}:
                path.touch()
                (built/path.name).write_bytes(b'invalid')
            assert set(benchmark_native.pack_files(name)) == expected
    base = (source/'BATTLE.LVL').read_bytes()
    for count in (271, 512, 1024, 2048):
        name = 'BATTLE' if count == 271 else f'BATTLE{count}'
        assert population(base, count) == (source/f'{name}.LVL').read_bytes(), name
    for suffix in ('MIS', 'LVL', 'VRM', 'VRJ'):
        name = f'CANYON.{suffix}'
        (built/name).write_bytes((source/name).read_bytes())
    mission, editor, export = built/'CANYON.MIS', built/'CANYON.html', root/'choice.MIS'
    generate(mission, editor, strict=True)
    old = mission.read_bytes()
    assert old.count(b'do 0 win') == old.count(b'if stand exit') == 1
    export.write_bytes(old.replace(b'if stand exit', b'if hold exit 45').replace(b'do 0 win', b'do 0 exit BATTLE1024'))
    keep(mission, editor, export)
    assert mission.read_bytes() == old
    apply_overrides(built)
    assert mission.read_bytes() == export.read_bytes()
    overlay = (ROOT/'web/lift.MIS').read_text().replace('\n', '\r\n')
    validate_export(overlay, overlay.replace('stand solid1', 'hold solid1 60'),
                    material_limit((built/'CANYON.LVL').read_bytes()), source_map='CANYON')


if __name__ == '__main__':
    with TemporaryDirectory() as tmp:
        check(Path(tmp), (Path(sys.argv[1]) if len(sys.argv)>1 else ROOT)/'modding/built')
