"""Incremental Microsoft tool invocations with per-output logs and responses."""

from __future__ import annotations

import subprocess
import sys
from collections.abc import Callable
from pathlib import Path
from time import perf_counter

from .project import ROOT
from .toolchain import VC, include_paths, library_paths, run_tool, win_path

INCLUDE_PREFIX = "Note: including file:"
INCLUDE_TRACE_COMPLETE = "Build dependency trace complete"


def msvc_include_time(windows_path: str) -> int | None:
    """Translate an MSVC include trace entry through the Z: drive."""
    path = Path(windows_path[2:].replace("\\", "/"))
    if not windows_path.lower().startswith("z:") or not path.is_absolute():
        return None
    try:
        return path.stat().st_mtime_ns
    except (FileNotFoundError, NotADirectoryError):
        pass
    # Look up Windows filenames case-insensitively on Linux hosts.
    current = Path(path.anchor)
    try:
        for piece in path.parts[1:]:
            candidate = current / piece
            if not candidate.exists():
                candidates = [
                    p
                    for p in current.iterdir()
                    if p.name.casefold() == piece.casefold()
                ]
                if len(candidates) != 1:
                    return None
                candidate = candidates[0]
            current = candidate
        return current.stat().st_mtime_ns
    except (FileNotFoundError, NotADirectoryError):
        return None


def include_stamp(log: Path, include_time: Callable[[str], int | None]) -> int | None:
    if not log.is_file():
        return None
    lines = log.read_text(errors="replace").splitlines()
    if not lines or lines[-1] != INCLUDE_TRACE_COMPLETE:
        return None
    paths = {
        line[len(INCLUDE_PREFIX) :].strip()
        for line in lines
        if line.startswith(INCLUDE_PREFIX)
    }
    stamp = 0
    for path in paths:
        value = include_time(path)
        if value is None:
            return None
        stamp = max(stamp, value)
    return stamp


def run_step(
    tool: str,
    args: list[str],
    *,
    cwd: Path,
    output: Path,
    stamp: int,
    companions: tuple[Path, ...] = (),
    rebuild: bool = False,
    verbose: bool = False,
    label: str | None = None,
    vc: Path = VC,
    include_time: Callable[[str], int | None] | None = None,
) -> bool:
    output.parent.mkdir(parents=True, exist_ok=True)
    response = output.with_suffix(output.suffix + ".rsp")
    log = output.with_suffix(output.suffix + ".log")
    trace_includes = tool == "cl" and include_time is not None
    if trace_includes and "/showincludes" not in {arg.lower() for arg in args}:
        args = [*args, "/showIncludes"]
    # Record the alternate header and library paths as real compiler options.
    # A toolchain switch then invalidates the build even for older installed files.
    if vc != VC:
        if tool == "cl":
            args = [*args, *("/I" + win_path(path) for path in include_paths(vc))]
        elif tool == "link":
            args = [
                *args,
                *("/LIBPATH:" + win_path(path) for path in library_paths(vc)),
            ]
    command_text = "\n".join(subprocess.list2cmdline([arg]) for arg in args) + "\n"
    changed = not response.exists() or response.read_text() != command_text
    if changed:
        response.write_text(command_text)
    stamp = max(stamp, response.stat().st_mtime_ns)
    products = (output, *companions)
    incomplete = any(
        not path.is_file() or path.stat().st_size == 0 for path in products
    )
    if trace_includes and not (rebuild or changed or incomplete):
        dependencies = include_stamp(log, include_time)
        if dependencies is None:
            incomplete = True
        else:
            stamp = max(stamp, dependencies)
    if not (
        rebuild
        or changed
        or incomplete
        or min(path.stat().st_mtime_ns for path in products) < stamp
    ):
        return False
    if verbose:
        label = output.relative_to(ROOT) if output.is_relative_to(ROOT) else output
        print(f"{tool}: {label}", flush=True)
    command = args if tool == "rc" else ["@" + win_path(response)]
    if label:
        print(f"{label}...", flush=True)
    started = perf_counter()
    try:
        with log.open("wb") as stream:
            result = run_tool(
                tool, command, cwd=cwd, vc=vc, stdout=stream, stderr=subprocess.STDOUT
            )
        if result.returncode:
            diagnostics = log.read_text(errors="replace")
            if trace_includes:
                diagnostics = "\n".join(
                    line
                    for line in diagnostics.splitlines()
                    if not line.startswith(INCLUDE_PREFIX)
                )
            print(diagnostics, file=sys.stderr)
            raise RuntimeError(
                f"{tool} failed with exit status {result.returncode}; see {log}"
            )
        for path in products:
            if not path.is_file() or path.stat().st_size == 0:
                raise RuntimeError(f"{tool} did not produce {path}")
        if trace_includes:
            with log.open("ab") as stream:
                stream.write(("\n" + INCLUDE_TRACE_COMPLETE + "\n").encode("ascii"))
        if label:
            print(f"{label}: {perf_counter() - started:.1f}s", flush=True)
    except (RuntimeError, OSError):
        for path in products:
            path.unlink(missing_ok=True)
        raise
    return True
