"""Build isolated verification projects with the workspace's Blood toolchain."""
from contextlib import contextmanager
from pathlib import Path
import json
import os
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


@contextmanager
def verification_project():
    # A generated package or workspace can hide the repository's toolchain pin.
    env = os.environ.copy()
    if not env.get("BLOOD_TOOLCHAIN"):
        info = subprocess.check_output(["blood", "--json", "--version"], cwd=ROOT)
        env["BLOOD_TOOLCHAIN"] = json.loads(info)["version"]

    # Blood 0.0.23 and newer require the store outside the checkout. Give each temporary
    # project a disposable store so each run doesn't leave a new cache.
    with (
        tempfile.TemporaryDirectory(dir=ROOT / "build") as directory,
        tempfile.TemporaryDirectory(prefix="raylib-blood-") as store,
    ):
        work = Path(directory)
        env["BLOOD_DB"] = store
        shutil.copytree(ROOT / "src", work / "src", ignore=shutil.ignore_patterns("*_tests.blood"))
        shutil.copy(ROOT / "package.blood", work)
        (work / "build").mkdir()
        shutil.copy(ROOT / "build/libraylib_backend.a", work / "build")
        yield work, env
