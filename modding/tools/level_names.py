"""Keep the builder, editor and timing tools in sync with the native loader."""
from pathlib import Path
import re


def _levels(table):
    header = Path(__file__).resolve().parents[2] / 'native' / 'progression.h'
    source = header.read_text(encoding='utf-8')
    match = re.search(rf'\b{table}\s*\[\s*\]\s*=\s*\{{([^}}]+)\}}', source)
    if not match:
        raise ValueError(f'Missing {table} in {header}')
    return re.findall(r'"([A-Z0-9_]+)"', match[1])


CAMPAIGN = _levels('campaignLevels')
CUSTOM = _levels('customLevels')
PACKED_CAMPAIGN = _levels('packedCampaign')
EXTRACTED_CAMPAIGN = set(CAMPAIGN).difference(PACKED_CAMPAIGN)
