"""Focused validation checks for offline emitter, rock and dust edits."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from edit_mission import validate_export


def check_rocks():
    block = 'piece slab 0 64 0 64 -100 -50 1 1 0 0 0\r\n'
    tag = 'rock slab\r\n'
    plain = block.replace('slab', 'wall')
    extra = block.replace('slab', 'chip') + 'rock chip\r\n'
    dust = 'do 12 dust\t-32768  0 32767 512\r\n'
    rules = 'when\r\nif start\r\n' + dust + 'do 0 blast 1 2 3\r\nwhen\r\nif start\r\ndo 0 shake 4'
    base = block + tag + plain + rules
    for replay in (False, True):
        def validate(text):
            validate_export(base, text, 1, replay=replay, source_map='CANYON')

        validate(base)
        validate(base.replace('0 64', '-64 96').replace(rules, extra + rules)
                 .replace(dust, 'do 0 dust 1 2 3 1\r\n' + dust))
        for candidate in [
                base.replace(tag, ''), base.replace(tag, tag * 2),
                block + plain + 'rock wall\r\n' + rules, base.replace(plain, plain + 'rock wall\r\n'),
                base.replace(tag, 'button slab\r\n' + tag), base.replace(tag, tag + 'button slab\r\n'),
                base.replace(block, block[:-3] + '1\r\n'), tag + base.replace(tag, ''),
                base.replace(tag, tag.strip() + ' extra\r\n'), base.replace(tag, '') + '\r\n' + tag,
                base.replace('shake 4', 'shake 5'), base.replace('blast 1', 'blast 0'),
                base.replace(dust, dust.replace('do 12', 'do -1')),
                base.replace(dust, dust.replace('do 12', 'do 2147483648')),
                base.replace(dust, dust.replace('\t', '\u00a0')),
                base.replace(dust, '') + '\r\n' + dust,
                *(base.replace(dust, f'do 12 dust {args}\r\n') for args in (
                    '1 2 3', '1 2 3 4 5', '1 2 3 0', '1 2 3 513', '1.5 2 3 4',
                    '32768 0 0 1', '0 -32769 0 1', '0 0 32768 1'))]:
            try:
                validate(candidate)
            except ValueError:
                continue
            raise AssertionError(candidate)
    print('Rock and dust validation passed for saved edits and replay')


def check():
    smoke = 'smoke -32768 32767 -10 1 32767 0xAbC\r\n'
    embers = 'embers 0 0 0 32767 0 ffffff\r\n'
    legacy = 'embers 1 2 3 4 9 ff\r\n'
    header = 'overlay\r\nfuture  unchanged\t\r\n'
    opaque = 'smoke 1\u00a02 3 4 5 ff\r\n'
    base = header + smoke + legacy + opaque
    for replay in (False, True):
        def validate(text):
            validate_export(base, text, 1, replay=replay, source_map='RELAY')

        validate(base)
        validate(base.replace('0xAbC', '0') + embers * 61)
        for changed in [base + embers * 62, base.replace(smoke, embers), base.replace(legacy, embers),
                        base.replace(opaque, opaque.replace('5 ff', '6 ff')), base + opaque,
                        base + 'embers 1 2 3\u00a04 0 ff\r\n', base + 'smoke 1 2\u20033 4 5 ff\r\n',
                        base.replace('unchanged', 'changed'), base + legacy,
                        *(base + smoke.replace('0xAbC', s) for s in ['#ccc', '1000000', 'xyz', 'a b', '']),
                        *(base + f'smoke {args} ff\n' for args in [
                            '32768 0 0 1 1', '0 -32769 0 1 1', '0 0 0.5 1 1', '0 0 0 0 1',
                            '0 0 0 32768 1', '0 0 0 1 0', '0 0 0 1 32768'])]:
            try:
                validate(changed)
            except ValueError:
                continue
            raise AssertionError(changed)
    print('Emitter validation passed for saved edits and replay')


if __name__ == '__main__':
    check()
    check_rocks()
