"""Run the Microsoft x86 build tools under Wine or an explicit Wibo executable."""

from __future__ import annotations

import os
import shutil
import subprocess
from contextlib import contextmanager
from pathlib import Path
from tempfile import TemporaryDirectory
from uuid import uuid4

from .project import ROOT

VC = ROOT / ".local/toolchain/vc10"
SDK = ROOT / ".local/toolchain/winsdk71"
VC_RUNTIME = ("msvcr100.dll", "msvcp100.dll")


def win_path(path: str | Path) -> str:
    """Translate a host path using the mapping of / to Z:."""
    return "Z:" + str(Path(path).resolve()).replace("/", "\\")


def tool_path(tool: str, *, vc: Path = VC) -> Path:
    name = tool.removesuffix(".exe").lower()
    if name in {"rc", "midl", "mt"}:
        directory = SDK / "Bin"
    elif name in {"cl", "link", "lib", "dumpbin", "cvtres", "nmake", "ml"}:
        directory = vc / "bin"
    else:
        raise ValueError(f"Unsupported build tool: {tool}")
    for path in directory.iterdir():
        if path.name.lower() == name + ".exe":
            return path
    raise FileNotFoundError(f"Missing {name}.exe in {directory}")


def atlmfc_path(vc: Path) -> Path:
    # The SDK's SP1 compiler update supplies the CRT but omits ATL and MFC.
    installed = vc / "atlmfc"
    return installed if installed.is_dir() else VC / "atlmfc"


def include_paths(vc: Path) -> tuple[Path, ...]:
    return vc / "include", atlmfc_path(vc) / "include", SDK / "Include"


def library_paths(vc: Path) -> tuple[Path, ...]:
    return vc / "lib", atlmfc_path(vc) / "lib", SDK / "Lib"


def environment(vc: Path = VC) -> dict[str, str]:
    env = os.environ.copy()
    env["INCLUDE"] = ";".join(map(win_path, include_paths(vc)))
    env["LIB"] = ";".join(map(win_path, library_paths(vc)))
    # These variables can silently inject incompatible flags into every build.
    for name in ("CL", "_CL_", "LINK", "_LINK_"):
        env.pop(name, None)
    bins = (vc / "bin", SDK / "Bin")
    if env.get("WIBO"):
        env["WIBO_PATH"] = os.pathsep.join(map(str, bins))
        return env
    env["WINEPATH"] = ";".join(map(win_path, bins))
    env.setdefault("WINEPREFIX", str(ROOT / ".local/wine"))
    env.setdefault("WINEDEBUG", "-all")
    # VC10 uses the CRT demangler when writing CodeView names. Wine's
    # built-in CRT leaves static initializers decorated and drops guard prefixes.
    overrides = env.get("WINEDLLOVERRIDES", "")
    env["WINEDLLOVERRIDES"] = (
        overrides + ";" if overrides else ""
    ) + "msvcr100,msvcp100=n"
    return env


def runner_path() -> Path:
    wibo = os.environ.get("WIBO")
    runner = os.path.expanduser(wibo or os.environ.get("WINE", "wine"))
    executable = shutil.which(runner)
    if not executable:
        if wibo:
            raise FileNotFoundError(f"Cannot run WIBO executable {runner!r}.")
        raise FileNotFoundError(
            f"Cannot run {runner!r}. Install Wine or set WINE to its executable."
        )
    return Path(executable).absolute()


@contextmanager
def tool_executable(tool: str, vc: Path, env: dict[str, str]):
    executable = tool_path(tool, vc=vc)
    if tool != "link":
        yield executable
        return
    if env.get("WIBO"):
        # Parallel VC10 links must not share a PDB server.
        env.setdefault("_MSPDBSRV_ENDPOINT_", f"sp2-{uuid4().hex}")
        yield executable
        return
    # VC10's PDB server fails under Wine with LNK1101. Its in-process writer
    # exports the same interface. Keep the substitution local to this link
    # so concurrent RTM and SP1 builds never share DLLs or alter the SDK.
    with TemporaryDirectory(prefix="sp2-link-") as directory:
        linker = Path(directory) / "link.exe"
        shutil.copyfile(executable, linker)
        for dll in VC_RUNTIME:
            shutil.copyfile(vc / "bin" / dll, linker.with_name(dll))
        shutil.copyfile(vc / "bin/mspdbcore.dll", linker.with_name("mspdb100.dll"))
        yield linker


def run_tool(
    tool: str,
    args: list[str],
    *,
    cwd: Path | str,
    vc: Path = VC,
    stdout=None,
    stderr=None,
) -> subprocess.CompletedProcess:
    runner = runner_path()
    env = environment(vc)
    with tool_executable(tool, vc, env) as executable:
        return subprocess.run(
            [str(runner), win_path(executable), *args],
            cwd=cwd,
            env=env,
            stdout=stdout,
            stderr=stderr,
            check=False,
        )
