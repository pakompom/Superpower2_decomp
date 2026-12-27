"""Scan compared game functions for differences in API, string and scalar references."""

import argparse
import ast
import json
import re
from functools import cache

from .compare_functions import report_directory
from .pe import PeImage
from .project import targets

IMPORT = re.compile(
    r"\[(?:->)?([^\[\] ]+?\.dll)::([^\[\] ]+) \(IMPORT\)\]", re.IGNORECASE
)
LITERAL = re.compile(r"""("(?:[^"\\]|\\.)*"|'(?:[^'\\]|\\.)*') \((STRING|WIDECHAR)\)""")


def references_in_diff(diff, side, include_runtime, missing_literal):
    references = {}
    key = ("orig", "recomp")[side]
    for _, blocks in diff:
        for block in blocks:
            for entry in block.get(key, []) + block.get("both", []):
                # Shared entries store original address, assembly and rebuilt address.
                address = entry[2] if side == 1 and len(entry) == 3 else entry[0]
                assembly = entry[1].partition("\t")[0]
                if match := IMPORT.search(assembly):
                    dll, symbol = match.groups()
                    if include_runtime or dll.lower() not in (
                        "msvcp100.dll",
                        "msvcr100.dll",
                    ):
                        references.setdefault(f"{dll.lower()}::{symbol}", address)
                elif match := LITERAL.search(assembly):
                    literal, kind = match.groups()
                    if missing_literal(side, literal, kind):
                        references.setdefault(f"{kind} {literal}", address)
    return references


def scalar_reads(image, fixups, address, size):
    """Index direct scalar loads by instruction address and address-independent encoding."""
    from iced_x86 import (
        Decoder,
        InstructionInfoFactory,
        MemorySizeExt,
        OpAccess,
        OpKind,
        Register,
    )

    data = image.read_va(address, size)
    decoder = Decoder(32, data, ip=address)
    info = InstructionInfoFactory()
    iat, iat_size = image.data_directory(12)
    reads = {}
    for inst in decoder:
        if (
            inst.memory_displ_size != 4
            or inst.memory_base != Register.NONE
            or inst.memory_index != Register.NONE
            or inst.memory_segment != Register.DS
        ):
            continue
        fields = decoder.get_constant_offsets(inst)
        if (
            fields.displacement_size != 4
            or inst.ip + fields.displacement_offset not in fixups
        ):
            continue
        value = inst.memory_displacement
        width = MemorySizeExt.size(inst.memory_size)
        if width not in (1, 2, 4, 8):
            continue
        rva = value - image.image_base
        section = image.section_for_rva(rva)
        if (
            section is None
            or section.name not in (".rdata", ".data")
            or not section.contains_rva(rva + width - 1)
        ):
            continue
        # A load can cover part of an import slot or a relocated pointer.
        overlaps_iat = iat_size and rva < iat + iat_size and iat < rva + width
        if overlaps_iat or any(
            pos in fixups for pos in range(value - 3, value + width)
        ):
            continue
        access = info.info(inst)
        if not any(
            inst.op_kind(i) == OpKind.MEMORY and access.op_access(i) == OpAccess.READ
            for i in range(inst.op_count)
        ):
            continue
        start = inst.ip - address
        disp = start + fields.displacement_offset
        signature = data[start:disp], data[disp + 4 : start + inst.len]
        reads[inst.ip] = signature, value, image.read_va(value, width)
    return reads


def aligned_sites(row, original):
    if row["reloc_exact"]:
        delta = int(row["recomp"], 16) - int(row["original"], 16)
        for addr in original:
            yield addr, addr + delta
        return
    for _, blocks in row.get("diff") or []:
        for block in blocks:
            for a, _, b in block.get("both", []):
                if a and b:
                    yield int(a, 16), int(b, 16)
            # A different displayed constant can turn a single load into a replacement.
            left, right = block.get("orig", []), block.get("recomp", [])
            if len(left) == len(right) == 1 and left[0][0] and right[0][0]:
                yield int(left[0][0], 16), int(right[0][0], 16)


def scan_scalars(target, rows):
    from .bootstrap_matches import relocations

    stock, build = PeImage(target.original), PeImage(target.rebuilt)
    stock_fixups, build_fixups = relocations(stock), relocations(build)
    compared = covered = sites = differences = 0
    for row in rows:
        if row.get("ownership") != "game" or row["status"] != "compared":
            continue
        compared += 1
        original = scalar_reads(
            stock, stock_fixups, int(row["original"], 16), row["original_size"]
        )
        rebuilt = scalar_reads(
            build, build_fixups, int(row["recomp"], 16), row["rebuilt_size"]
        )
        before = sites
        for a, b in aligned_sites(row, original):
            if a not in original or b not in rebuilt or original[a][0] != rebuilt[b][0]:
                continue
            _, data_a, value_a = original[a]
            _, data_b, value_b = rebuilt[b]
            sites += 1
            if value_a != value_b:
                differences += 1
                if differences <= 10:
                    print(
                        f"{target.name} {row['name']}  original {a:#x} reads {value_a.hex()} "
                        f"at {data_a:#x}, rebuilt {b:#x} reads {value_b.hex()} at {data_b:#x}"
                    )
        covered += sites > before
    print(
        f"{target.name}  {sites} aligned scalar reads in {covered} of {compared} "
        f"compared game functions, {differences} differing initial values"
    )


def scan(target, include_runtime, *, scalars=False):
    report = report_directory(target.name) / "report.json"
    if scalars and any(
        image.stat().st_mtime_ns > report.stat().st_mtime_ns
        for image in (target.original, target.rebuilt)
    ):
        raise ValueError(
            f"{target.name} image is newer than its address report. "
            f"Refresh it with python3 build.py compare --no-build {target.name} before scanning scalar reads."
        )
    rows = json.loads(report.read_bytes())["data"]
    if scalars:
        scan_scalars(target, rows)
        return
    images = (target.original.read_bytes(), target.rebuilt.read_bytes())

    @cache
    def missing_literal(side, literal, kind):
        encoding = "utf-16le" if kind == "WIDECHAR" else "latin1"
        try:
            data = (ast.literal_eval(literal) + "\0").encode(encoding)
        except (SyntaxError, ValueError):
            return False
        return data in images[side] and data not in images[1 - side]

    scanned = candidates = 0
    for row in rows:
        if row.get("ownership") != "game" or not row.get("diff"):
            continue
        scanned += 1
        references = [
            references_in_diff(row["diff"], side, include_runtime, missing_literal)
            for side in (0, 1)
        ]
        if references[0].keys() == references[1].keys():
            continue
        candidates += 1
        print(f"{target.name} {row['original']}  {row['name']}")
        for side, label in enumerate(("original", "rebuilt")):
            for name in sorted(references[side].keys() - references[1 - side].keys()):
                print(f"  {label} {references[side][name]}  {name}")

    print(
        f"{target.name}  {candidates} candidate functions in {scanned} game-owned assembly diffs"
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("target", nargs="?", choices=("all", *targets()), default="all")
    modes = parser.add_mutually_exclusive_group()
    modes.add_argument(
        "--include-runtime",
        action="store_true",
        help="include VC10 CRT and STL imports",
    )
    modes.add_argument(
        "--scalar-reads",
        action="store_true",
        help="compare initial data behind aligned scalar reads, showing up to ten differences per target",
    )
    args = parser.parse_args()
    try:
        for target in targets().values():
            if args.target in ("all", target.name):
                scan(target, args.include_runtime, scalars=args.scalar_reads)
    except ModuleNotFoundError as error:
        parser.exit(1, f"{error}. Run this command with .local/venv/bin/python.\n")
    except (OSError, ValueError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
