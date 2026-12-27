"""Compile the LLVM indexer used to read VC10 debug symbols."""

from __future__ import annotations

import os
import shlex
import shutil
import subprocess
from pathlib import Path

from .project import BUILD

SOURCE = Path(__file__).with_name("native_pdb_index.cpp")
OUTPUT = BUILD / "tools/native_pdb_index"


def build(llvm_config: str | None = None, cxx: str | None = None) -> Path:
    llvm_config = (
        llvm_config or os.environ.get("LLVM_CONFIG") or shutil.which("llvm-config")
    )
    if not llvm_config and shutil.which("brew"):
        prefix = subprocess.check_output(
            ["brew", "--prefix", "llvm"], text=True
        ).strip()
        llvm_config = str(Path(prefix) / "bin" / "llvm-config")
    if not llvm_config:
        raise RuntimeError("Set LLVM_CONFIG to the installed llvm-config executable")
    cxx = cxx or os.environ.get("CXX") or shutil.which("clang++")
    if not cxx:
        raise RuntimeError("Set CXX to the host C++ compiler")

    def flags(*args: str) -> list[str]:
        return shlex.split(subprocess.check_output([llvm_config, *args], text=True))

    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    command = [
        cxx,
        *flags("--cxxflags"),
        "-Wall",
        "-Wextra",
        "-Wno-unused-parameter",
        str(SOURCE),
        "-o",
        str(OUTPUT),
        *flags("--ldflags", "--libs", "--system-libs"),
        "-Wl,-rpath,"
        + subprocess.check_output([llvm_config, "--libdir"], text=True).strip(),
    ]
    subprocess.run(command, check=True)
    return OUTPUT
