"""Compare selected stock functions with a scratch link of their source files."""

from __future__ import annotations

import argparse
import json
import subprocess
from difflib import SequenceMatcher
from functools import cache
from pathlib import Path

from capstone import CS_ARCH_X86, CS_MODE_32, Cs
from pydemumble import demangle

from .bootstrap_matches import direct_control, instruction_mask, relocations
from .compare_functions import read_target_map, validate_pdb
from .pdb import OUTPUT as PDB_INDEX
from .pdb import SOURCE as PDB_SOURCE
from .pdb import build as build_pdb_index
from .pe import PeImage
from .process import run_step
from .project import BUILD, get_target, targets
from .sdk import (
    build,
    common_sources,
    object_path,
    project_sources,
    recovery_preview_objects,
    select_sources,
)
from .target_map import executable, original_extent
from .toolchain import VC, tool_path, win_path

FUNCTION_TYPES = {"function", "library", "template", "synthetic"}


def select_functions(image, rows, selectors):
    entries = {
        address
        for address, row in rows.items()
        if row["type"].lower() in FUNCTION_TYPES
    }
    selected = []
    for selector in selectors:
        if selector.startswith("0x") and "=" in selector:
            text, symbol = selector.split("=", 1)
            address = int(text, 16)
            if not symbol or not executable(image, address):
                raise ValueError(f"invalid preview selector {selector!r}")
            if address in entries:
                size = int(rows[address]["size"], 0)
            else:
                extent = original_extent(image, address, entries)
                size = extent.size
                if not size:
                    raise ValueError(f"could not bound 0x{address:x}: {extent.reason}")
            selected.append((address, size, symbol))
            continue
        query = selector.casefold()
        try:
            address = int(selector, 0)
        except ValueError:
            address = None
        if address is not None:
            matches = [address] if address in entries else []
        else:
            names = ("name", "symbol")
            matches = [
                va
                for va in entries
                if any(query == rows[va][name].casefold() for name in names)
            ] or [
                va
                for va in entries
                if any(query in rows[va][name].casefold() for name in names)
            ]
        if len(matches) != 1:
            if not matches:
                raise ValueError(
                    f"no mapped function for {selector!r}; use 0xADDRESS=SYMBOL for an unmapped body"
                )
            options = ", ".join(
                f"0x{va:x} {rows[va]['symbol']}" for va in sorted(matches)[:5]
            )
            raise ValueError(f"ambiguous preview selector {selector!r}: {options}")
        va = matches[0]
        if not rows[va]["symbol"]:
            raise ValueError(
                f"missing decorated symbol for 0x{va:x}; use 0xADDRESS=SYMBOL"
            )
        selected.append((va, int(rows[va]["size"], 0), rows[va]["symbol"]))
    return list(dict.fromkeys(selected))


def preview_symbols(image, index):
    def address(row):
        return (
            image.image_base
            + image.sections[row["section"] - 1].virtual_address
            + row["offset"]
        )

    def present(row):
        return 1 <= row["section"] <= len(image.sections)

    publics = {}
    symbols = {}
    for row in index["publics"]:
        if present(row):
            va = address(row)
            symbols[row["name"]] = va
            publics.setdefault(va, row["name"])
    sizes = {}
    for row in index["functions"]:
        if present(row) and row["size"]:
            va = address(row)
            if "THUNK" not in row["type"] or va not in sizes:
                sizes[va] = row["size"]
    return symbols, sizes, publics


@cache
def label(symbol):
    return demangle(symbol) or symbol


def instructions(image, start, size, names, fixups):
    decoder = Cs(CS_ARCH_X86, CS_MODE_32)
    decoder.detail = True
    decoder.skipdata = True
    keys, lines, offsets = [], [], {}
    for instruction in decoder.disasm(image.read_va(start, size), start):
        raw = instruction.bytes
        operand_names = []
        mask = instruction_mask(instruction, fixups)
        if mask is None:
            mask = bytearray(len(raw))
        for offset, kind in enumerate(mask):
            if kind and (not offset or not mask[offset - 1]):
                address = int.from_bytes(raw[offset : offset + 4], "little")
                if address in names:
                    operand_names.append(label(names[address]))
        branch = None
        if instruction.id and direct_control(instruction):
            address = instruction.operands[0].imm & 0xFFFFFFFF
            offset, width = instruction.imm_offset, instruction.imm_size
            mask[offset : offset + width] = b"\2" * width
            if start <= address < start + size:
                branch = address
                operand_names.append(f"loc_{address - start:x}")
            elif address in names:
                operand_names.append(label(names[address]))
        key = bytes(value if not kind else 0 for value, kind in zip(raw, mask))
        offsets[instruction.address] = len(keys)
        keys.append((key, bytes(mask), branch))
        operands = instruction.op_str
        suffix = f"  <{', '.join(operand_names)}>" if operand_names else ""
        lines.append(
            f"+{instruction.address - start:05x}  "
            f"{raw.hex(' '):<29} {instruction.mnemonic:<7} {operands}{suffix}".rstrip()
        )
    keys = [(key, mask, offsets.get(branch, branch)) for key, mask, branch in keys]
    return keys, lines


def print_diff(left, right, context):
    left_keys, left_lines = left
    right_keys, right_lines = right
    if left_keys == right_keys:
        print("Instruction encodings agree after masking address fields.")
        return
    matcher = SequenceMatcher(
        None,
        [key[:2] for key in left_keys],
        [key[:2] for key in right_keys],
        autojunk=False,
    )
    # Match same instructions across changed-length regions before checking
    # that a local jump still reaches the corresponding instruction.
    corresponding = {
        block.a + offset: block.b + offset
        for block in matcher.get_matching_blocks()
        for offset in range(block.size)
    }
    left_keys = [
        (key, mask, corresponding.get(branch, -1) if branch is not None else None)
        for key, mask, branch in left_keys
    ]
    matcher.set_seqs(left_keys, right_keys)
    for group in matcher.get_grouped_opcodes(context):
        print(f"@@ stock instruction {group[0][1] + 1}, preview {group[0][3] + 1} @@")
        for kind, a, b, c, d in group:
            if kind == "equal":
                print("\n".join("  " + line for line in left_lines[a:b]))
            if kind in {"delete", "replace"}:
                print("\n".join("- " + line for line in left_lines[a:b]))
            if kind in {"insert", "replace"}:
                print("\n".join("+ " + line for line in right_lines[c:d]))


def preview(args):
    target = get_target(args.target)
    original = PeImage(target.original)
    rows = read_target_map(target.map)
    selected = select_functions(original, rows, args.selectors)
    sources = select_sources(
        target,
        [args.source, *args.with_source],
        project_sources(target) + ([] if target.recovery else common_sources()),
    )
    base = args.output.resolve() if args.output else BUILD / "preview" / sources[0].stem
    out = base / target.source.name
    build(
        target.name,
        source=[path.name for path in sources],
        cxxflag=args.cxxflag,
        output=base,
        verbose=args.verbose,
    )
    if target.recovery:
        objects = recovery_preview_objects(target, out, sources)
    else:
        pch = out / "golem_pch.obj"
        objects = list(
            dict.fromkeys([pch, *(object_path(out, path) for path in sources)])
        )
    image_path = out / "preview.dll"
    pdb = out / "preview.pdb"
    vc = target.visual_cpp or VC
    run_step(
        "link",
        [
            "/NOLOGO",
            "/DLL",
            "/NOENTRY",
            "/MACHINE:X86",
            "/INCREMENTAL:NO",
            "/NODEFAULTLIB",
            "/FORCE:UNRESOLVED",
            "/OPT:REF",
            "/OPT:ICF",
            "/DEBUG",
            "/LTCG",
            "/OUT:" + win_path(image_path),
            "/PDB:" + win_path(pdb),
            *("/INCLUDE:" + symbol for _, _, symbol in selected),
            *map(win_path, objects),
        ],
        cwd=target.source,
        output=image_path,
        companions=(pdb,),
        stamp=max(
            path.stat().st_mtime_ns for path in [*objects, tool_path("link", vc=vc)]
        ),
        label="Linking preview",
        verbose=args.verbose,
        vc=vc,
    )
    if (
        not PDB_INDEX.exists()
        or PDB_INDEX.stat().st_mtime_ns < PDB_SOURCE.stat().st_mtime_ns
    ):
        build_pdb_index()
    index = json.loads(
        subprocess.check_output([str(PDB_INDEX), "--no-types", str(pdb)])
    )
    validate_pdb(image_path, index)
    image = PeImage(image_path)
    symbols, sizes, names = preview_symbols(image, index)
    original_names = {
        address: row["symbol"] or row["name"] for address, row in rows.items()
    }
    original_fixups, fixups = relocations(original), relocations(image)
    print(
        "Isolated link preview. Cross-module optimization and external targets may differ."
    )
    missing = False
    for address, size, symbol in selected:
        rebuilt = symbols.get(symbol)
        if rebuilt not in sizes or not executable(image, rebuilt):
            print(f"{symbol}: preview body unavailable. Link log: {image_path}.log")
            missing = True
            continue
        print(
            f"\n{symbol}  (0x{address:08x}, {size} stock bytes, {sizes[rebuilt]} preview bytes)"
        )
        print_diff(
            instructions(original, address, size, original_names, original_fixups),
            instructions(image, rebuilt, sizes[rebuilt], names, fixups),
            args.context,
        )
    return int(missing)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("target", choices=targets())
    parser.add_argument(
        "source", help="project .cpp basename containing the selected functions"
    )
    parser.add_argument(
        "selectors",
        nargs="+",
        metavar="FUNCTION",
        help="mapped name/address, or 0xADDRESS=SYMBOL",
    )
    parser.add_argument(
        "--with-source",
        action="append",
        default=[],
        metavar="CPP",
        help="include an additional project .cpp file",
    )
    parser.add_argument(
        "--cxxflag",
        action="append",
        default=[],
        help="extra compiler flag, e.g. --cxxflag=/GS-",
    )
    parser.add_argument(
        "--output", type=Path, help="use a separate scratch output tree"
    )
    parser.add_argument(
        "--context",
        type=int,
        default=2,
        help="instructions of context around each difference",
    )
    parser.add_argument("--verbose", action="store_true", help="show build steps")
    try:
        return preview(parser.parse_args())
    except (OSError, RuntimeError, ValueError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    raise SystemExit(main())
