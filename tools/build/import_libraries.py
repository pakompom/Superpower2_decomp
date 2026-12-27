"""Build x86 import libraries for the external DLLs used by the game."""

from __future__ import annotations

import re
from pathlib import Path

from .process import run_step
from .project import SOURCE
from .toolchain import tool_path, win_path

IMPORT_LIBRARIES = frozenset({"fbclient_ms", "steam_api", "xerces-c_2"})
DEFINITIONS = SOURCE / "imports"


def build_import_libraries(
    output: Path, names: set[str], *, rebuild: bool = False, verbose: bool = False
) -> None:
    """Create the requested .lib files directly in output."""
    unknown = names - IMPORT_LIBRARIES
    if unknown:
        raise ValueError(f"Unknown import libraries: {', '.join(sorted(unknown))}")

    def build(definition: Path, library: Path, symbols: Path | None = None) -> None:
        inputs = [definition, tool_path("lib")]
        args = [
            "/NOLOGO",
            "/MACHINE:X86",
            "/DEF:" + win_path(definition),
            "/OUT:" + win_path(library),
        ]
        if symbols is not None:
            inputs.append(symbols)
            # The symbol archive is deliberately the only input to LIB besides
            # the definition. LNK4001 reports that no objects were supplied.
            args.extend(["/IGNORE:4001", win_path(symbols)])
        run_step(
            "lib",
            args,
            cwd=output,
            output=library,
            stamp=max(path.stat().st_mtime_ns for path in inputs),
            rebuild=rebuild,
            verbose=verbose,
        )

    for name in sorted(names):
        definition = DEFINITIONS / f"{name}.def"
        library = output / f"{name}.lib"
        if name != "fbclient_ms":
            build(definition, library)
            continue

        # Firebird exports plain names. LIB needs the decorated x86 symbols
        # to infer each stdcall suffix, which a first pass supplies without
        # compiling stubs. The two variadic cdecl entries have no suffix.
        symbols = output / "obj" / "fbclient_abi.lib"
        build(definition, symbols)
        exports = output / "obj" / "fbclient.def"
        plain = re.sub(r"(?m)@\d+$", "", definition.read_text())
        if not exports.is_file() or exports.read_text() != plain:
            exports.write_text(plain)
        build(exports, library, symbols)
