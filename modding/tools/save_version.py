"""The active replay format is owned by the native writer."""
from pathlib import Path
import re

_header = (Path(__file__).resolve().parents[2] / 'native/save.h').read_text()
SAVE_VERSION = int(re.search(r'\bSAVE_VERSION=(0x[\da-f]+)', _header)[1], 16)
