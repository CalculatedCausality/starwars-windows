"""Run the native checks against a private copy of the game."""
import os
import subprocess


def run(exe, *args, expected=0):
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith('TPM_')}
    env.update(LOCALAPPDATA='.', WSLENV='LOCALAPPDATA/w')
    result = subprocess.run([str(exe), *args], env=env, timeout=90, text=True,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    print(*args, 'exit', result.returncode, flush=True)
    if result.returncode != expected or 'Mechanics test:' in result.stdout:
        raise RuntimeError(result.stdout[-2000:])
    return result.stdout
