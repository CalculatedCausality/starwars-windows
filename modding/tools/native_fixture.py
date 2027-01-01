"""Stage verified native resources for private test runs."""
import os
from pathlib import Path
from shutil import copyfileobj
import sys
from tempfile import TemporaryDirectory

PROJECT = Path(__file__).resolve().parents[2]
ASSETS = Path('native/build/assets')
sys.path.insert(0, str(PROJECT / 'web'))
import records
import world_data
from records import installed_level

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
        digest = records.check(source, allow_legacy=True)
        with source.open('rb') as src, target.open('xb') as dest:
            copyfileobj(src, dest)
        _identity(target)
        if records.check(target, allow_legacy=True) != digest:
            raise ValueError(f'Changed resource during staging: {source}')
    return folder


def stage_audio(root):
    _stage(root, ('speech.tpa', 'music.tpa', 'effects.tpa'))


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
