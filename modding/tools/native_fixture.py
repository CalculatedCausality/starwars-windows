"""Stage verified native resources for private test runs."""
import os
from hashlib import sha256
from pathlib import Path
from shutil import copyfileobj
import sys
from tempfile import TemporaryDirectory

PROJECT = Path(__file__).resolve().parents[2]
ASSETS = Path('native/build/assets')
sys.path.insert(0, str(PROJECT / 'web'))
import records
import world_data

# Only replace an archive created by this process in the same scratch tree.
_worlds = {}


def _scratch(root):
    root = Path(root).absolute()
    if (not root.is_dir() or root.resolve() != root or root.samefile(PROJECT)
            or root.is_relative_to(PROJECT / ASSETS)
            or (root / ASSETS).resolve() != root / ASSETS):
        raise ValueError(f'Expected a private fixture directory: {root}')
    return root


def _identity(path):
    info = path.lstat()
    if path.resolve() != path or not path.is_file() or info.st_nlink != 1:
        raise ValueError(f'Expected a regular file with a single link: {path}')
    return info.st_dev, info.st_ino, info.st_size, info.st_mtime_ns


def _stage(root, names):
    folder = _scratch(root) / ASSETS
    folder.mkdir(parents=True, exist_ok=True)
    for name in names:
        source = PROJECT / ASSETS / name
        target = folder / name
        _identity(source)
        records.check(source)
        with source.open('rb') as src, target.open('xb') as dest:
            copyfileobj(src, dest)
        _identity(target)
        records.check(target)
    return folder


def stage_audio(root):
    _stage(root, ('speech.tpa', 'music.tpa', 'effects.tpa'))


def installed_level(archive, level):
    """Read a campaign handoff's LVL from the same pinned archive as the recorder."""
    if archive.is_symlink() or not archive.is_file():
        raise ValueError('Missing world.tpr. Run python3 -IB web/records.py --windows')
    with archive.open('rb') as f:
        raw = f.read(32 * 1024 * 1024 + 1)
    if sha256(raw).hexdigest() != records.RECORDS['world.tpr']:
        raise ValueError('Incorrect world.tpr. Run python3 -IB web/records.py --windows')
    key = f'modding/extracted/{level}.LVL'.encode()
    header, entry, ref = world_data.HEADER, world_data.ENTRY, world_data.REF
    _, _, _, count, _, _ = header.unpack_from(raw)
    base = header.size + count * entry.size
    for name, length, crc, first, n in entry.iter_unpack(raw[header.size:base]):
        if name.rstrip(b'\0') != key:
            continue
        # Only terrain textures need rearranging; level sections are in order.
        sections = raw[base + first * ref.size:base + (first + n) * ref.size]
        data = b''.join(raw[offset:offset+amount] for _, offset, amount in ref.iter_unpack(sections))
        if len(data) == length and world_data.crc32(data) == crc:
            return data
        break
    raise ValueError(f'Missing or damaged level in world.tpr: {level}')


def stage_assets(root, audio=False):
    folder = _stage(root, ('game.tpr', 'world.tpr'))
    if audio:
        stage_audio(root)
    world = folder / 'world.tpr'
    _worlds[world] = _identity(world)


def rebuild_world(root):
    """Publish only the canonical world members supplied by this fixture."""
    root = _scratch(root)
    world = root / ASSETS / 'world.tpr'
    if world not in _worlds or _identity(world) != _worlds[world]:
        raise ValueError(f'Expected the staged fixture archive: {world}')
    inputs = records.world_inputs(root / 'modding/extracted', root / 'modding/built')
    files = {}
    for logical, path in inputs.items():
        if logical.endswith('.MIS') or not path.is_file():
            continue
        if not path.is_relative_to(root):
            raise ValueError(f'Outside fixture: {path}')
        _identity(path)
        files[logical] = path
    with TemporaryDirectory(dir=world.parent) as temp:
        target = Path(temp) / world.name
        world_data.convert(files, target)
        if _identity(world) != _worlds[world]:
            raise ValueError(f'Fixture archive changed: {world}')
        os.replace(target, world)
        _worlds[world] = _identity(world)
