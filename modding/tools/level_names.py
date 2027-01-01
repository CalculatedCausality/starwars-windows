"""Keep the builder, editor and timing tools in sync with the native loader."""
from pathlib import Path
import re


def _levels(table, pattern=r'"([A-Z0-9_]+)"'):
    header = Path(__file__).resolve().parents[2] / 'native' / 'levels.h'
    source = header.read_text(encoding='utf-8')
    match = re.search(rf'\b{table}\s*\[\s*\]\s*=\s*\{{([^}}]+)\}}', source)
    if not match:
        raise ValueError(f'Missing {table} in {header}')
    return re.findall(pattern, match[1])


CAMPAIGN = _levels('campaignLevels')
PICTURE_COUNTS = [int(n) for n in _levels('pictureCounts', r'\d+')]
FIXED = _levels('fixedLevels')
_custom = _levels('customLevels')
# Army sizes share BATTLE's artwork and mission editor.
BATTLE_VARIANTS = [name for name in _custom if re.fullmatch(r'BATTLE\d+', name)]
CUSTOM = [name for name in _custom if name not in BATTLE_VARIANTS]
