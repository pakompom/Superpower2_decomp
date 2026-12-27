#!/usr/bin/env python3
"""Build the SuperPower 2 reconstruction and compare its functions."""

from __future__ import annotations

import argparse
from pathlib import Path

from tools.build.project import BUILD, TARGET_GROUPS, get_target, target_names, targets
from tools.build.sdk import DEFAULT_JOBS, build

GROUPS = ("all", *TARGET_GROUPS)


def doctor(*, compare: bool = False) -> int:
    from tools.build.import_libraries import DEFINITIONS, IMPORT_LIBRARIES
    from tools.build.project import ROOT
    from tools.build.toolchain import (
        SDK,
        VC,
        VC_RUNTIME,
        atlmfc_path,
        runner_path,
        tool_path,
    )

    required = {
        "VC10 resource converter runtime": VC / "bin/MSVCR100_CLR0400.dll",
        "Windows SDK": SDK / "Include/Windows.h",
        "Unicode compatibility library": SDK / "Lib/unicows.lib",
        "Steamworks headers": ROOT / "src/SteamSDK/public/steam/steam_api.h",
        "D3DX9 headers": ROOT / ".local/toolchain/directx-d3dx/Include/d3dx9.h",
        "D3DX9 library": ROOT / ".local/toolchain/directx-d3dx/Lib/x86/d3dx9.lib",
        "DirectShow base classes": ROOT / "src/Client/BaseClasses/renbase.cpp",
        "DirectShow GUIDs": SDK / "Lib/strmiids.lib",
        "Static zlib source": ROOT / "vendor/zlib-1.1.4/zlib.h",
    }
    for name in sorted(IMPORT_LIBRARIES):
        required[f"{name} imports"] = DEFINITIONS / f"{name}.def"
    for vc in dict.fromkeys(t.visual_cpp or VC for t in targets().values()):
        required[f"{vc.name} compiler headers"] = vc / "include/stdio.h"
        required[f"{vc.name} compiler libraries"] = vc / "lib/libcmt.lib"
        required[f"{vc.name} ATL/MFC headers"] = atlmfc_path(vc) / "include/atlbase.h"
        for dll in (*VC_RUNTIME, "mspdb100.dll", "mspdbcore.dll"):
            required[f"{vc.name} {dll}"] = vc / "bin" / dll
    if compare:
        from tools.build.compare_functions import VENV

        required["Comparison Python"] = VENV / "bin/python"
    missing = []
    try:
        runner_path()
    except FileNotFoundError as error:
        missing.append(str(error))
    for name in ("cl", "link", "lib", "rc", "cvtres"):
        try:
            required[name] = tool_path(name)
        except FileNotFoundError as error:
            if error.filename:
                required[name] = Path(error.filename) / f"{name}.exe"
            else:
                missing.append(str(error))
    for target in targets().values():
        if vc := target.visual_cpp:
            required[f"{target.name} compiler"] = vc / "bin/cl.exe"
            required[f"{target.name} linker"] = vc / "bin/link.exe"
        required[f"{target.name} source project"] = target.project
        if not compare:
            continue
        required[f"{target.name} original"] = target.original
        required[f"{target.name} function map"] = target.map
        required[f"{target.name} original inventory"] = target.map.with_name(
            f"{target.name}-inventory.csv"
        )
    for name, path in required.items():
        if not path.is_file():
            location = path.relative_to(ROOT) if path.is_relative_to(ROOT) else path
            missing.append(f"{name}: {location}")
    if missing:
        print("Missing inputs (see docs/build.md)")
        for item in missing:
            print(f"  {item}")
        return 1
    scope = "Build and comparison" if compare else "Build"
    print(f"{scope} inputs found for all {len(targets())} components.")
    return 0


def add_target_argument(parser: argparse.ArgumentParser, *, zlib: bool = False) -> None:
    modules = tuple(targets()) + (("zlib",) if zlib else ())
    parser.add_argument(
        "target",
        nargs="?",
        default="all",
        choices=(*GROUPS, *modules),
        metavar="TARGET",
        help=(
            "all components (default), gameplay (Client and Server), recovery, "
            f"or one of {', '.join(modules)}"
        ),
    )


def add_build_options(parser: argparse.ArgumentParser) -> None:
    parser.add_argument(
        "--jobs",
        type=int,
        default=DEFAULT_JOBS,
        help=f"compiler worker budget across modules (default: {DEFAULT_JOBS})",
    )
    parser.add_argument("--output", type=Path, help="use a separate output tree")
    parser.add_argument("--verbose", action="store_true", help="show build steps")


def build_selected(groups, args) -> int:
    options = {
        "jobs": args.jobs,
        "rebuild": args.rebuild,
        "output": args.output,
        "verbose": args.verbose,
    }
    if args.command == "build":
        options.update(
            native=args.native,
            source=args.source,
            compile_only=args.compile_only,
            cxxflag=args.cxxflag,
        )
    for name, gameplay in groups:
        source_only = gameplay and not args.sdk_archives
        if status := build(name, source_only=source_only, **options):
            return status
    return 0


def compare_selected(groups, args) -> int:
    from tools.build.compare_functions import report_directory, run_comparison

    reports = {}
    for name, gameplay in groups:
        output = args.output
        if output is None and gameplay and args.sdk_archives:
            output = BUILD / "release"
        if status := run_comparison(name, args.selectors, output=output):
            return status
        if args.target == "all":
            for module in target_names(name):
                reports[module] = report_directory(module, output) / "report.json"
    if reports:
        from tools.build.coverage import summarize_comparison

        summarize_comparison(
            reports,
            update_document=(
                args.output is None and not args.sdk_archives and not args.no_build
            ),
        )
    return 0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    compile_parser = commands.add_parser(
        "build", help="build all components from source by default"
    )
    add_target_argument(compile_parser, zlib=True)
    add_build_options(compile_parser)
    compile_parser.add_argument(
        "--native", action="store_true", help="disable LTCG for native COFF experiments"
    )
    profiles = compile_parser.add_mutually_exclusive_group()
    profiles.add_argument("--source-only", action="store_true", help=argparse.SUPPRESS)
    profiles.add_argument(
        "--sdk-archives",
        action="store_true",
        help="build Client and Server with the supplied SDK game-code archives",
    )
    compile_parser.add_argument(
        "--source", help="compile one project .cpp basename without linking"
    )
    compile_parser.add_argument(
        "--compile-only", action="store_true", help="compile without linking"
    )
    compile_parser.add_argument(
        "--rebuild", action="store_true", help="recompile and relink selected targets"
    )
    compile_parser.add_argument(
        "--cxxflag",
        action="append",
        default=[],
        help="extra compiler flag, e.g. --cxxflag=/GS-",
    )
    compare_parser = commands.add_parser(
        "compare",
        help="compare functions, write JSON reports and refresh README coverage",
    )
    add_target_argument(compare_parser)
    add_build_options(compare_parser)
    compare_parser.add_argument(
        "selectors", nargs="*", help="function names or original virtual addresses"
    )
    compare_parser.add_argument(
        "--sdk-archives",
        action="store_true",
        help="use the SDK archive profile for Client and Server",
    )
    build_mode = compare_parser.add_mutually_exclusive_group()
    build_mode.add_argument(
        "--no-build", action="store_true", help="compare existing build products"
    )
    build_mode.add_argument(
        "--rebuild", action="store_true", help="recompile and relink before comparing"
    )
    doctor_parser = commands.add_parser("doctor", help="check local build inputs")
    doctor_parser.add_argument(
        "--compare",
        action="store_true",
        help="also check comparison inputs and original images",
    )
    args = parser.parse_args(argv)
    if args.command == "doctor":
        return doctor(compare=args.compare)
    if args.jobs < 1:
        parser.error("--jobs must be positive")
    if args.output is not None:
        args.output = args.output.resolve()
    if args.target == "zlib":
        if (
            args.native
            or args.source_only
            or args.sdk_archives
            or args.source
            or args.compile_only
            or args.cxxflag
        ):
            parser.error("module compiler options are unavailable for zlib")
        from tools.build.dependencies import build_zlib

        build_zlib(args.output, rebuild=args.rebuild, verbose=args.verbose)
        return 0

    names = TARGET_GROUPS if args.target == "all" else (args.target,)
    groups = []
    for name in names:
        gameplay = name == "gameplay" or (
            name != "recovery" and not get_target(name).recovery
        )
        groups.append((name, gameplay))
        if not gameplay and len(names) == 1:
            if args.sdk_archives:
                parser.error("--sdk-archives applies to Client and Server")
            if args.command == "build" and args.source_only:
                parser.error("--source-only applies to Client and Server")
    if args.command == "build":
        if args.target in GROUPS and args.source:
            parser.error("choose an individual module when compiling a source file")
        return build_selected(groups, args)
    if args.target in GROUPS and args.selectors:
        parser.error("choose an individual module when selecting functions")
    if not args.no_build and (status := build_selected(groups, args)):
        return status
    return compare_selected(groups, args)


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (RuntimeError, OSError, ValueError) as error:
        raise SystemExit(str(error)) from error
