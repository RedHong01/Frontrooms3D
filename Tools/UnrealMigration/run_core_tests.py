#!/usr/bin/env python3
"""Build and run the plain C++ tests of the portable rules, without Unity or Unreal.

    python3 Tools/UnrealMigration/run_core_tests.py                 # every Migration/UnrealCore/frontrooms_*_test.cpp
    python3 Tools/UnrealMigration/run_core_tests.py goldens relay   # those with one of these words in the name

``frontrooms_rule_goldens_test`` compares the rules, record for record, with what Unity's editor exported
(``Migration/UnrealCore/Goldens``). The flags keep every multiplication and addition apart, as the game build does:
with fast floating point a few floors no longer come out as Unity's.

Uses Visual Studio's compiler on Windows and ``$CXX``, ``clang++`` or ``g++`` elsewhere. Exits non-zero when a test
fails or does not compile.
"""

from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path


CORE = Path(__file__).resolve().parents[2] / "Migration" / "UnrealCore"
PREFIX, SUFFIX = "frontrooms_", "_test"

# These replay a capture from Unity that is not in the repository and refuse to run without its path.
NEED_CAPTURE = {"furniture_pile", "phone_hand", "title_lamp_timing", "title_light"}


def visual_studio() -> dict[str, str]:
    """The environment of the newest installed x64 toolchain."""
    where = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio" / "Installer" / "vswhere.exe"
    found = subprocess.run(
        [where, "-latest", "-products", "*", "-requires", "Microsoft.VisualStudio.Component.VC.Tools.x86.x64", "-property", "installationPath"],
        capture_output=True, text=True, check=True).stdout.strip()
    if not found:
        raise SystemExit("Visual Studio's C++ tools are not installed.")
    setup = Path(found) / "VC" / "Auxiliary" / "Build" / "vcvars64.bat"
    listing = subprocess.run(f'"{setup}" >nul 2>nul && set', shell=True, capture_output=True, text=True, errors="replace", check=True).stdout
    return dict(line.split("=", 1) for line in listing.splitlines() if "=" in line)


def compile_command(source: Path, folder: Path, compiler: str) -> tuple[list[str], Path]:
    program = folder / (source.stem + (".exe" if os.name == "nt" else ""))
    if os.name == "nt":
        return [compiler, "/nologo", "/std:c++20", "/O2", "/EHsc", "/W3", "/utf-8", "/fp:precise", str(source),
                f"/Fe:{program}", f"/Fo:{folder / source.stem}.obj"], program
    return [compiler, "-std=c++20", "-O2", "-Wall", "-ffp-contract=off", "-pthread", str(source), "-o", str(program)], program


def main() -> int:
    parser = argparse.ArgumentParser(description="Build and run the plain C++ tests of Migration/UnrealCore.")
    parser.add_argument("words", nargs="*", help="only tests with one of these words in the name")
    parser.add_argument("--jobs", type=int, default=min(4, os.cpu_count() or 1), help="how many at a time (default %(default)s)")
    options = parser.parse_args()

    tests = {path.stem[len(PREFIX):-len(SUFFIX)]: path for path in sorted(CORE.glob(f"{PREFIX}*{SUFFIX}.cpp"))}
    chosen = [name for name in tests if not options.words or any(word in name for word in options.words)]
    if not chosen:
        raise SystemExit("No test has that name.")
    environment = visual_studio() if os.name == "nt" else dict(os.environ)
    compiler = shutil.which("cl", path=environment.get("Path", environment.get("PATH"))) if os.name == "nt" \
        else os.environ.get("CXX") or shutil.which("clang++") or shutil.which("g++")
    if not compiler:
        raise SystemExit("No C++ compiler found.")

    failed: list[str] = []
    with tempfile.TemporaryDirectory(prefix="frontrooms-core-tests-") as temporary:
        def run(name: str) -> str:
            command, program = compile_command(tests[name], Path(temporary), compiler)
            built = subprocess.run(command, cwd=CORE, env=environment, capture_output=True, text=True, errors="replace")
            if built.returncode:
                failed.append(name)
                return f"{name}: does not compile\n{(built.stdout + built.stderr).strip()}"
            if name in NEED_CAPTURE:
                return f"{name}: compiles; it needs a Unity capture that is not in the repository"
            start = time.monotonic()
            ran = subprocess.run([program], cwd=CORE, capture_output=True, text=True, errors="replace")
            said = (ran.stdout + ran.stderr).strip()
            if ran.returncode:
                failed.append(name)
                return f"{name}: FAILED\n{said}"
            return f"{name}: passed in {time.monotonic() - start:.1f} s"

        with ThreadPoolExecutor(max(1, options.jobs)) as pool:
            for report in pool.map(run, chosen):
                print(report, flush=True)
    print(f"{len(chosen)} tests, {len(failed)} failed" + (": " + ", ".join(sorted(failed)) if failed else ""))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
