#!/usr/bin/env python3
"""Runs the tests, all at once: about 15 seconds. The ROM must have been built.

  tests/run.py [names]"""

import os
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / "build/llvm-mos/release/MusicTime"
TESTS = ["play", "browse", "seek", "files", "steady"]


def run(name, folder):
    if name == "compiler":
        cmd = [sys.executable, ROOT / "tools/check_flags.py", BUILD / "MusicTime.elf"]
    else:
        cmd = [sys.executable, ROOT / "tests" / f"{name}.py", BUILD / "MusicTime.rp6502", "--save-file", f"{folder}/{name}.sav"]
    env = dict(os.environ, RP6502_EMU=str(BUILD / "rp6502-emu"), PYTHONPATH=str(ROOT / "tools"))
    r = subprocess.run(cmd, env=env, capture_output=True, text=True, timeout=300)
    print("ok  " if r.returncode == 0 else "FAIL", name, flush=True)
    return "" if r.returncode == 0 else f"\n== {name}\n{r.stdout}{r.stderr}"


with tempfile.TemporaryDirectory() as folder, ThreadPoolExecutor(6) as pool:
    failed = "".join(pool.map(lambda n: run(n, folder), sys.argv[1:] or TESTS + ["compiler"]))
print(failed)
sys.exit(bool(failed))
