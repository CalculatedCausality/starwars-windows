"""Check custom world exits, including override staging and replay on copied levels."""
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
from edit_mission import apply_overrides, generate, keep, validate_export, write_pack_script
from mission import Mission, after, enter, exit_targets, exit_to, start, win
from level_names import CUSTOM, BATTLE_VARIANTS


def reject(fn, *args, **kwargs):
    try:
        fn(*args, **kwargs)
    except ValueError:
        return
    raise AssertionError(args)


def check():
    base = ('piece pad 0 128 0 128 -10 0 1 1 0 0 0\r\n'
            'when\r\nif start\r\ndo 0 say Ready\r\n'
            'when\r\nif stand pad\r\ndo 2 shake 3\r\ndo 30 win\r\n')
    linked = base.replace('win', 'exit BATTLE512')
    extra = 'when\r\nif enter 0 128 0 128\r\ndo 0 exit RELAY\r\n'
    for replay in (False, True):
        def validate(text, source='CANYON', original=base):
            validate_export(original, text, 1, source_map=source, replay=replay)

        validate(base)
        validate(linked + extra)
        validate(base, original=linked)
        validate(extra, 'BATTLE', '')
        reject(validate, base, 'GARDEN')
        old = base.replace('30 win', '1 win\r\ndo 4 say Done')
        validate(old, original=old)
        for bad in ('do 1 dust 0 0 0 32\r\ndo 0 win', 'do 0 win\r\ndo 0 dust 0 0 0 32'):
            second = base + extra.replace('do 0 exit RELAY', bad)
            reject(validate, second)
            reject(validate, second, original=base + extra)
        for src in CUSTOM:
            for dest in CUSTOM + BATTLE_VARIANTS:
                text = base.replace('win', 'exit ' + dest)
                if src == dest or (src == 'BATTLE' and dest in BATTLE_VARIANTS):
                    reject(validate, text, src)
                else:
                    validate(text, src)
        for src in [None, 'GARDEN', 'UNKNOWN', *BATTLE_VARIANTS]:
            reject(validate, linked, src)
        for bad in ['exit', 'exit RELAY extra', 'exit relay', 'exit GARDEN', 'exit UNKNOWN',
                    'exit\u00a0RELAY', 'win extra', 'exit RELAY\r\ndo 30 win', 'win\r\ndo 30 exit RELAY']:
            reject(validate, base.replace('win', bad))
        for bad in [linked.replace('30 exit', '0 exit'), linked.replace('shake 3', 'shake 2'),
                    base + extra.replace('0 exit', '-0 exit'),
                    linked.replace('do 30 exit BATTLE512\r\n', ''), linked + extra * 2,
                    linked + extra.replace('enter 0 128 0 128', 'stand pad'),
                    linked + extra.replace('enter 0 128 0 128', 'start'),
                    linked.replace('do 0 say', 'do 0 exit RELAY\r\ndo 0 say'),
                    linked.replace('do 30 exit', 'do 0 say Hi\r\n' * 254 + 'do 30 exit')]:
            reject(validate, bad)
    assert not exit_targets('GARDEN')
    m = Mission({})
    action = exit_to('RELAY', 'BATTLE1024')
    m.when(enter((0, 128, 0, 128)), then=[after(30, action)])
    assert m.text().endswith('do 30 exit BATTLE1024\n')
    reject(exit_to, 'BATTLE', 'BATTLE512')
    reject(m.when, start(), then=[action])
    reject(m.when, enter((0, 1, 0, 1)), then=[win(), action])


def roundtrip(folder):
    with TemporaryDirectory() as tmp:
        out = Path(tmp) / 'built'
        out.mkdir()
        script, editor, export = out / 'CANYON.MIS', out / 'CANYON.html', out / 'edit.MIS'
        script.with_suffix('.LVL').write_bytes((folder / 'CANYON.LVL').read_bytes())
        base = (folder / script.name).read_text().replace('\n', '\r\n').encode()
        assert b'do 0 win\r\n' in base, 'Use an unedited CANYON build'
        write_pack_script(script, base)
        for target in (b'exit BATTLE1024', b'exit BATTLE2048', b'exit RELAY', b'win'):
            generate(script, editor, strict=True)
            export.write_bytes(base.replace(b'do 0 win', b'do 0 exit CANYON'))
            reject(keep, script, editor, export)
            edited = base.replace(b'do 0 win', b'do 0 ' + target)
            export.write_bytes(edited)
            keep(script, editor, export)
            write_pack_script(script, base)
            apply_overrides(out)
            assert script.read_bytes() == edited
        area = base + b'when\r\nif enter 0 128 0 128\r\ndo 0 exit RELAY\r\n'
        generate(script, editor, strict=True)
        export.write_bytes(area)
        keep(script, editor, export)
        write_pack_script(script, base)
        apply_overrides(out)
        assert script.read_bytes() == area
        generate(script, editor, strict=True)
        second = area.replace(b'do 0 exit RELAY', b'do 1 dust 0 0 0 32\r\ndo 0 win')
        export.write_bytes(second)
        reject(keep, script, editor, export)
        write_pack_script(script, base)
        apply_overrides(out)
        assert script.read_bytes() == area
        corrected = second.replace(b'do 1 dust', b'do 0 dust')
        export.write_bytes(corrected)
        keep(script, editor, export)
        write_pack_script(script, base)
        apply_overrides(out)
        assert script.read_bytes() == corrected


if __name__ == '__main__':
    check()
    if len(sys.argv) > 1:
        roundtrip(Path(sys.argv[1]))
    print('Custom exit checks passed')
