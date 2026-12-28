"""Rebuild just the five animated units. --export DIR also writes portable GLBs."""
import argparse
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import units


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--export', type=Path)
    args = parser.parse_args()
    units.build(Path(__file__).resolve().parents[1] / 'built', args.export)
