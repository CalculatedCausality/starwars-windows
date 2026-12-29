"""Build and run the in-memory editor checks. Set SANITIZE=1 for ASan/UBSan."""
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def main():
    root = Path(__file__).resolve().parents[2]
    scratch = Path("/tmp/opencode/show/phantom/native-editor/records")
    scratch.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=scratch) as tmp:
        exe = Path(tmp) / "records"
        flags = ["-std=c11", "-O1", "-Wall", "-Wextra", "-Wno-unused-function"]
        if os.environ.get("SANITIZE") == "1":
            flags += ["-g", "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
                      "-fno-omit-frame-pointer"]
        env = dict(os.environ, TMPDIR=tmp)
        subprocess.run([os.environ.get("CC", "cc"), *flags, "-Inative",
                        "modding/tools/editor_records_test.c", "-lm", "-o", exe],
                       cwd=root, env=env, check=True)
        subprocess.run([exe], cwd=root, env=env, check=True)


if __name__ == "__main__":
    main()
