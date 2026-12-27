"""Compare functions using reccmp, target maps and rebuilt PDB symbols."""

from __future__ import annotations

import argparse
import csv
import gc
import json
import os
import struct
import subprocess
import sys
from bisect import bisect_left, bisect_right
from collections import Counter, defaultdict
from dataclasses import replace
from pathlib import Path
from types import SimpleNamespace

from .pe import PeImage
from .project import ROOT, TARGET_GROUPS, get_target, target_names, targets

VENV = ROOT / ".local/venv"


def run_comparison(
    target: str,
    selectors: list[str],
    *,
    output: Path | None = None,
) -> int:
    if target in TARGET_GROUPS and selectors:
        raise ValueError("Choose an individual module when selecting functions")
    python = VENV / "bin/python"
    if not python.is_file():
        raise FileNotFoundError("Create .local/venv and install -e vendor/reccmp first")
    if Path(sys.prefix).resolve() != VENV.resolve():
        return subprocess.call(
            [str(python), "-m", "tools.build.compare_functions", target, *selectors]
            + (["--output", str(output)] if output else []),
            cwd=ROOT,
        )
    # Reference counting releases temporary instructions immediately. Avoid
    # repeatedly scanning the live PDB/type graph for cycles during this batch.
    collect_cycles = gc.isenabled()
    gc.disable()
    try:
        if target not in TARGET_GROUPS:
            return compare(target, selectors, output=output)
        for name in target_names(target):
            print(f"\n{name}:", flush=True)
            if result := compare(name, [], output=output):
                return result
        return 0
    finally:
        if collect_cycles:
            gc.enable()


def report_directory(target: str, output: Path | None = None) -> Path:
    if output is not None:
        base = output.resolve()
    else:
        settings = get_target(target)
        base = ROOT / "build" if settings.recovery else settings.rebuilt.parent.parent
    return base / "reccmp" / target


def inventory_for_map(map_path: Path, target_name: str) -> Path:
    name = f"{target_name}-inventory.csv"
    companion = map_path.with_name(name)
    return companion if companion.is_file() else ROOT / "target" / name


def union_size(ranges) -> int:
    size, end = 0, 0
    for start, stop in sorted(ranges):
        size += max(0, stop - max(start, end))
        end = max(end, stop)
    return size


OWNERSHIP = ("game", "library", "unclassified")


def load_ownership_inventory(path, original_functions, original_bytes):
    def spans(value):
        return [tuple(int(x, 16) for x in item.split("-")) for item in value.split()]

    categories, function_ranges, events = {}, {}, []
    with path.open(encoding="utf-8", newline="") as stream:
        for row in csv.DictReader(stream):
            address, category = int(row["address"], 16), row["category"]
            ranges = spans(row["ranges"])
            excluded = spans(row.get("excluded_ranges", row.get("eh_ranges", "")))
            if (
                category not in OWNERSHIP
                or address in categories
                or not ranges
                or ranges[0][0] != address
                or any(a >= b for a, b in ranges + excluded)
                or any(not any(a <= x < y <= b for a, b in ranges) for x, y in excluded)
            ):
                raise ValueError(
                    f"Invalid function inventory row at 0x{address:x} in {path}"
                )
            categories[address] = category
            function_ranges[address] = []
            for start, end in ranges:
                cursor = start
                for left, right in sorted(excluded):
                    if start <= left < right <= end:
                        if cursor < left:
                            function_ranges[address].append((cursor, left))
                            events.extend(((cursor, category, 1), (left, category, -1)))
                        events.extend(((left, "library", 1), (right, "library", -1)))
                        cursor = max(cursor, right)
                if cursor < end:
                    function_ranges[address].append((cursor, end))
                    events.extend(((cursor, category, 1), (end, category, -1)))
    ranges = {category: [] for category in OWNERSHIP}
    active = Counter()
    previous = 0
    for address, category, delta in sorted(events):
        owned = [name for name, count in active.items() if count > 0]
        if owned and previous < address:
            owner = owned[0] if len(owned) == 1 else "unclassified"
            ranges[owner].append((previous, address))
        active[category] += delta
        previous = address
    if (
        len(categories) != original_functions
        or sum(map(union_size, ranges.values())) != original_bytes
    ):
        raise ValueError(f"Original function inventory totals do not match {path}")
    return categories, ranges, function_ranges


def intersect_ranges(left, right):
    left = iter(sorted(left))
    right = iter(sorted(right))
    a, b = next(left, None), next(right, None)
    while a is not None and b is not None:
        start, stop = max(a[0], b[0]), min(a[1], b[1])
        if start < stop:
            yield start, stop
        if a[1] <= b[1]:
            a = next(left, None)
        else:
            b = next(right, None)


def merged_ranges(ranges):
    merged = []
    for start, end in sorted(ranges):
        if merged and start <= merged[-1][1]:
            merged[-1] = (merged[-1][0], max(end, merged[-1][1]))
        else:
            merged.append((start, end))
    return merged


def range_checker(ranges):
    code = merged_ranges(ranges)
    starts = [start for start, _ in code]

    def covered(owned):
        for start, end in owned:
            index = bisect_right(starts, start) - 1
            if index < 0 or end > code[index][1]:
                return False
        return True

    return covered


def ownership_coverage(rows, inventory, exact_ranges, instruction_ranges, fuzzy_ranges=()):
    categories, ranges, function_ranges = inventory
    exactly_covered = range_checker(exact_ranges)
    fuzzy_covered = range_checker([*exact_ranges, *fuzzy_ranges])
    functions = Counter(categories.values())
    paired = Counter()
    exact = Counter()
    fuzzy = Counter()
    full_exact = []
    full_fuzzy = []
    for row in rows:
        address = int(row["original"], 16) if row.get("original") else None
        if owner := categories.get(address):
            row["ownership"] = owner
            if row.get("recomp") and row["status"] in (
                "compared",
                "library anchor",
                "rebuilt source provenance unavailable",
            ):
                paired[owner] += 1
            owned = function_ranges[address]
            row["ownership_reloc_exact"] = row["reloc_exact"] and exactly_covered(owned)
            row["ownership_fuzzy_match"] = (
                row["reloc_exact"] or row.get("fuzzy_match", False)
            ) and fuzzy_covered(owned)
            if row["ownership_reloc_exact"]:
                exact[owner] += 1
                full_exact.extend(owned)
            if row["ownership_fuzzy_match"]:
                fuzzy[owner] += 1
                full_fuzzy.extend(owned)
    return {
        owner: {
            "original_functions": functions[owner],
            "paired_functions": paired[owner],
            "exact_functions": exact[owner],
            "fuzzy_functions": fuzzy[owner],
            "original_bytes": union_size(ranges[owner]),
            "exact_bytes": union_size(intersect_ranges(full_exact, ranges[owner])),
            "fuzzy_bytes": union_size(intersect_ranges(full_fuzzy, ranges[owner])),
            "matching_instruction_bytes": union_size(
                intersect_ranges(exact_ranges + instruction_ranges, ranges[owner])
            ),
        }
        for owner in OWNERSHIP
    }


def source_backed_coverage(rows, inventory):
    categories, ranges, function_ranges = inventory
    candidates = {
        address
        for row in rows
        if row["status"] == "compared"
        and row.get("source_backed_pair")
        and row.get("recovered_source")
        and row.get("original")
        and categories.get(address := int(row["original"], 16)) == "game"
    }
    paired_ranges = [
        span for address in candidates for span in function_ranges[address]
    ]
    return {
        "paired_functions": len(candidates),
        "original_functions": sum(owner != "library" for owner in categories.values()),
        "paired_bytes": union_size(intersect_ranges(paired_ranges, ranges["game"])),
        "original_bytes": union_size(ranges["game"] + ranges["unclassified"]),
    }


def coverage_fraction(count, total):
    return f"{count:,} / {total:,} ({count / total:.2%})" if total else "0 / 0"


def ownership_summary(coverage):
    game, unknown, library = (
        coverage[owner] for owner in ("game", "unclassified", "library")
    )

    return (
        "Paired original functions, all owners: "
        + coverage_fraction(
            sum(group["paired_functions"] for group in coverage.values()),
            sum(group["original_functions"] for group in coverage.values()),
        )
        + "\nPaired game-owned functions:          "
        + coverage_fraction(game["paired_functions"], game["original_functions"])
        + "\nGame-owned relocation-exact functions: "
        + coverage_fraction(game["exact_functions"], game["original_functions"])
        + "\nGame-owned relocation-exact bytes:     "
        + coverage_fraction(game["exact_bytes"], game["original_bytes"])
        + "\nGame-owned fuzzy functions (incl. exact): "
        + coverage_fraction(game["fuzzy_functions"], game["original_functions"])
        + "\nGame-owned fuzzy bytes (incl. exact):     "
        + coverage_fraction(game["fuzzy_bytes"], game["original_bytes"])
        + "\nGame-owned matching instruction bytes: "
        + coverage_fraction(game["matching_instruction_bytes"], game["original_bytes"])
        + f"\nUnclassified: {unknown['original_functions']:,} functions, {unknown['original_bytes']:,} bytes"
        + f"\nLibrary/compiler exclusions: {library['original_functions']:,} functions, {library['original_bytes']:,} bytes"
        + "\nConservative game function coverage: "
        + coverage_fraction(
            game["exact_functions"],
            game["original_functions"] + unknown["original_functions"],
        )
        + "\nConservative game byte coverage:     "
        + coverage_fraction(
            game["exact_bytes"], game["original_bytes"] + unknown["original_bytes"]
        )
    )


def source_backed_summary(coverage):
    return (
        "Source-backed paired functions: "
        + coverage_fraction(
            coverage["paired_functions"], coverage["original_functions"]
        )
        + "\nSource-backed paired bytes:     "
        + coverage_fraction(coverage["paired_bytes"], coverage["original_bytes"])
        + "\nThese pairs identify compiled implementation candidates. Strict exact matches appear below."
        + "\nCoverage uses original game-owned code ranges and a denominator that includes unclassified code."
    )


def return_only_body(function):
    """Recognize empty bodies and constant-return replacements for the source count."""
    from iced_x86 import Decoder, Mnemonic, OpKind, Register

    if function.relocations or function.unresolved_relocations or function.size > 24:
        return False
    code = [
        instruction
        for instruction in Decoder(32, function.normalized_data)
        if instruction.mnemonic != Mnemonic.NOP
    ]
    if not code or code.pop().mnemonic != Mnemonic.RET:
        return False
    if (
        len(code) >= 3
        and code[0].mnemonic == Mnemonic.PUSH
        and code[0].op0_register == Register.EBP
        and code[1].mnemonic == Mnemonic.MOV
        and code[1].op0_register == Register.EBP
        and code[1].op1_register == Register.ESP
        and code[-1].mnemonic == Mnemonic.POP
        and code[-1].op0_register == Register.EBP
    ):
        code = code[2:-1]
    if not code:
        return True
    if len(code) != 1 or code[0].op0_register not in (
        Register.EAX,
        Register.AX,
        Register.AL,
    ):
        return False
    instruction = code[0]
    if instruction.mnemonic == Mnemonic.XOR:
        return instruction.op0_register == instruction.op1_register
    return instruction.mnemonic == Mnemonic.MOV and (
        instruction.op1_kind
        in (OpKind.IMMEDIATE8, OpKind.IMMEDIATE16, OpKind.IMMEDIATE32)
        or instruction.op1_register == Register.ECX
    )


def coverage_summary(
    rows: list[dict], original_functions: int, byte_coverage: dict
) -> str:
    paired = [row for row in rows if row["status"] == "compared"]
    compared = [row for row in paired if row.get("ownership") in OWNERSHIP]
    count = len(compared)
    exact = sum(row["ownership_reloc_exact"] for row in compared)
    mean_similarity = (
        sum(row["matching"] for row in paired) / len(paired) if paired else 0
    )
    total_bytes = byte_coverage["original_function_bytes"]
    exact_bytes = byte_coverage["exact_function_bytes"]
    agreement = byte_coverage["matching_instruction_bytes"]
    return (
        f"Compared:                   {count:,} / {original_functions:,} ({count / original_functions:.2%})\n"
        f"Relocation-exact functions: {exact:,} / {original_functions:,} ({exact / original_functions:.2%})\n"
        f"Relocation-exact bytes:     {exact_bytes:,} / {total_bytes:,} ({exact_bytes / total_bytes:.2%})\n"
        f"Matching instruction bytes: {agreement:,} / {total_bytes:,} ({agreement / total_bytes:.2%})\n"
        f"Paired similarity:          {mean_similarity:.2%}"
    )


def read_target_map(path: Path) -> dict[int, dict]:
    if not path.is_file():
        raise FileNotFoundError(f"Missing frozen target map: {path}")
    with path.open(encoding="utf-8", newline="") as stream:
        reader = csv.DictReader(
            (
                line
                for line in stream
                if line.strip() and not line.lstrip().startswith(("#", "//"))
            ),
            escapechar="\\",
            doublequote=False,
        )
        result = {}
        for row in reader:
            address = int(row["address"], 16)
            if address in result:
                raise ValueError(f"Duplicate original address 0x{address:x} in {path}")
            if row["type"].lower() in {
                "function",
                "library",
                "template",
                "synthetic",
            } and (not row.get("size") or int(row["size"], 0) <= 0):
                raise ValueError(
                    f"Missing independent original size for 0x{address:x} in {path}"
                )
            result[address] = row
    return result


def source_location(compare, address: int | None) -> str:
    if address is None:
        return ""
    location = compare._lines_db.find_line_of_recomp_address(address)
    if location is None:
        return ""
    path, line = location
    name = str(path).replace("\\", "/")
    if "/src/" in name.lower():
        name = "src/" + name[name.lower().index("/src/") + 5 :]
    return f"{name}:{line}"


def recovery_special_member(symbol):
    from .original_inventory import qualified_name

    name, _, parameters = qualified_name(symbol).partition("(")
    if symbol.startswith(("??_E", "??_G")):
        return name.replace(" deleting dtor'", " deleting destructor'")
    owner, _, method = name.rpartition("::")
    class_name = owner.rsplit("::", 1)[-1]
    if owner and parameters == "void)":
        if symbol.startswith("??0") and method == class_name:
            return name
        if symbol.startswith("??1") and method == f"~{class_name}":
            return name
    if symbol.startswith(("??0", "??4")) and owner and method in (class_name, "operator="):
        argument = parameters.removeprefix("class ").removeprefix("struct ")
        if argument in (f"{owner} const &)", f"{owner} &)"):
            return name
    return None


def recovery_source_locations(index, image, target):
    """Find recovery procedures with authored lines or a sole emitting object."""
    from .sdk import project_files, project_sources, recovery_object
    from .toolchain import win_path

    def windows_name(path):
        return str(path).replace("/", "\\").casefold()

    linked_sources = project_sources(target, linked_only=True)
    objects = {
        windows_name(
            win_path(recovery_object(target, target.rebuilt.parent, source))
        ): path.relative_to(ROOT)
        for source in linked_sources
        if (path := source.resolve()).is_relative_to(ROOT / "src")
    }
    modules = {
        item["id"]: objects[windows_name(item["obj"])]
        for item in index["modules"]
        if item["lib"] is None and windows_name(item["obj"]) in objects
    }
    owned, other = defaultdict(list), defaultdict(list)
    contributions = defaultdict(list)
    for item in index["section_contributions"]:
        start, size = item["offset"], item["size"]
        if size > 0:
            section, module = item["section"], item["module"]
            bucket = owned if module in modules else other
            bucket[section].append((start, start + size))
            contributions[section].append((start, start + size, module))
    owned = {section: merged_ranges(spans) for section, spans in owned.items()}
    other = {section: merged_ranges(spans) for section, spans in other.items()}

    whole_objects = {}
    for section, spans in contributions.items():
        spans.sort()
        previous_end = -1
        for i, (start, end, module) in enumerate(spans):
            if (
                module in modules
                and previous_end <= start
                and (i + 1 == len(spans) or spans[i + 1][0] >= end)
            ):
                whole_objects[section, start, end, module] = str(modules[module])
            previous_end = max(previous_end, end)

    specials = defaultdict(list)
    for item in index.get("publics", ()):
        symbol = item["name"]
        if (
            item["flags"] & 2
            and symbol.startswith(("??0", "??1", "??4", "??_E", "??_G"))
            and (name := recovery_special_member(symbol))
        ):
            specials[item["section"], item["offset"]].append((symbol, name))

    source_files = {
        windows_name(win_path(path)): path.relative_to(ROOT)
        for source in (*linked_sources, *project_files(target, "ClInclude"))
        if (path := source.resolve()).is_relative_to(ROOT / "src")
    }
    lines = defaultdict(list)
    for item in index["lines"]:
        if path := source_files.get(windows_name(item["file"])):
            lines[item["section"]].extend(
                (offset, f"{path}:{line}") for line, offset in item["pairs"] if line > 0
            )
    for entries in lines.values():
        entries.sort()

    result, emitted = {}, {}
    for proc in index["functions"]:
        section, start, size = proc["section"], proc["offset"], proc["size"]
        if size <= 0 or not 1 <= section <= len(image.sections) or section not in owned:
            continue
        end = start + size
        spans = owned[section]
        i = bisect_right(spans, (start, float("inf"))) - 1
        if i < 0 or spans[i][1] < end:
            continue
        foreign = other.get(section, ())
        i = bisect_left(foreign, (end,)) - 1
        if i >= 0 and foreign[i][1] > start:
            continue
        entries = lines.get(section, ())
        i = bisect_left(entries, (start,))
        va = image.image_base + image.sections[section - 1].virtual_address + start
        if i < len(entries) and entries[i][0] < end:
            result[va, size] = entries[i][1]
        elif path := whole_objects.get((section, start, end, proc.get("module"))):
            for symbol, name in specials.get((section, start), ()):
                if proc["name"].partition("(")[0] == name:
                    emitted[va, size, symbol] = path
    return result, emitted


def folded_export_sources(original_exports, rebuilt_exports, emitted):
    """Track the sole source object when ICF changes the surviving special member."""
    original = {(e.name, e.ordinal): e.address for e in original_exports}
    groups = defaultdict(set)
    for entry in rebuilt_exports:
        address = original.get((entry.name, entry.ordinal))
        if address is not None and entry.name.startswith("??4"):
            groups[address, entry.address].add(entry.name)

    # Both images must fold the same exported assignment operators. The PDB
    # still has to identify the emitting object for this entire procedure.
    sources = {}
    for (before, after), names in groups.items():
        if len(names) < 2:
            continue
        providers = [
            (size, path) for (va, size, name), path in emitted.items()
            if va == after and name in names
        ]
        if len(providers) == 1:
            size, path = providers[0]
            for name in names:
                sources[before, after, size, name] = path
    return sources


def resolve(selectors: list[str], entities: list) -> list:
    functions = entities
    result = []
    for selector in selectors:
        try:
            address = int(selector, 0)
        except ValueError:
            address = None
        if address is not None:
            found = [entity for entity in functions if entity.orig_addr == address]
        else:
            query = selector.casefold()
            found = [
                entity
                for entity in functions
                if query
                in {
                    str(entity.best_name() or "").casefold(),
                    str(entity.get("symbol") or "").casefold(),
                }
            ]
            if not found:
                found = [
                    entity
                    for entity in functions
                    if query in str(entity.best_name() or "").casefold()
                    or query in str(entity.get("symbol") or "").casefold()
                ]
            mapped = [entity for entity in found if entity.orig_addr is not None]
            if mapped:
                found = mapped
        if len(found) != 1:
            choices = "; ".join(
                f"{entity.best_name()} (original={hex(entity.orig_addr) if entity.orig_addr else 'unmapped'}, rebuilt={hex(entity.recomp_addr) if entity.recomp_addr else 'missing'})"
                for entity in found[:12]
            )
            raise ValueError(
                f"{selector!r}: {'ambiguous' if found else 'unknown'} function"
                + (f": {choices}" if choices else "")
            )
        if found[0] not in result:
            result.append(found[0])
    return result


def validate_pdb(binary: Path, index: dict) -> None:
    image = PeImage(binary)
    rva, size = image.data_directory(6)
    expected = bytes(index["guid_bytes"]), index["age"]
    for offset in range(0, size, 28):
        record = struct.unpack("<IIHHIIII", image.read_file_rva(rva + offset, 28))
        if record[4] == 2 and record[5] >= 24:
            data = image.data[record[7] : record[7] + record[5]]
            if (
                data[:4] == b"RSDS"
                and (data[4:20], struct.unpack_from("<I", data, 20)[0]) == expected
            ):
                return
    raise ValueError("Rebuilt binary and PDB GUID/age differ")


def compare(
    target_name: str,
    selectors: list[str],
    *,
    output: Path | None = None,
) -> int:
    from .pdb import OUTPUT, build

    target = get_target(target_name)
    if output:
        directory = output.resolve() / target.source.name
        target = replace(
            target,
            rebuilt=directory / target.rebuilt.name,
            pdb=directory / target.pdb.name,
        )
    for path in (target.original, target.rebuilt, target.pdb):
        if not path.is_file():
            raise FileNotFoundError(path)
    frozen = read_target_map(target.map)
    function_addresses = {
        address
        for address, row in frozen.items()
        if row["type"].lower() in {"function", "library", "template", "synthetic"}
    }
    if (
        not OUTPUT.exists()
        or OUTPUT.stat().st_mtime
        < (Path(__file__).parent / "native_pdb_index.cpp").stat().st_mtime
    ):
        build()
    os.environ["RECCMP_NATIVE_PDB_INDEX"] = str(OUTPUT)
    os.environ["RECCMP_PDB_CACHE"] = str(ROOT / "build/pdb-cache")
    sys.path.insert(0, str(ROOT / "vendor/reccmp"))
    from reccmp.compare import Compare
    from reccmp.compare.db import ReccmpEntity, ReccmpMatch
    from reccmp.compare.diff import raw_diff_to_udiff
    from reccmp.compare.match_msvc import remap_private_scopes
    from reccmp.compare.report import ReccmpStatusReport, serialize_reccmp_report
    from reccmp.cvdump.native import _load_index
    from reccmp.types import EntityType, ImageId
    from reccmp.utils import print_combined_diff

    from .bootstrap_matches import (
        ExceptionGraphReader,
        apply_caller_owned_data,
        apply_cleanup_tail_pairs,
    )
    from .crt_matches import apply_crt_pairs, apply_singleton_pairs
    from .fuzzy import fuzzy_differences
    from .object_match import (
        PeFunctionReader,
        bind_folded_callback,
        bind_folded_calls,
        bind_verified_call_alias,
        folded_handler_pair,
        stock_switch_slots,
        verified_folded_call_aliases,
        verified_folded_symbols,
        verified_pair_assignment_aliases,
    )

    index = _load_index(target.pdb, include_types=False)
    validate_pdb(target.rebuilt, index)
    rebuilt_image = PeImage(target.rebuilt)
    recovery_sources, recovery_objects = (
        recovery_source_locations(index, rebuilt_image, target)
        if target.recovery
        else ({}, {})
    )
    settings = SimpleNamespace(
        original_path=target.original,
        recompiled_path=target.rebuilt,
        recompiled_pdb=target.pdb,
        source_paths=[target.source],
        data_sources=[target.map],
        target_id=target.name.upper(),
        encoding="latin1",
        marker_aliases={},
    )
    from .target_map import folded_rtti_methods, named_exports, original_chunk_sizes, rtti_vtables

    folded_sources = {}
    if recovery_objects:
        folded_sources = folded_export_sources(
            named_exports(PeImage(target.original)), named_exports(rebuilt_image), recovery_objects
        )
    vtable_sizes = {
        table.address: len(table.methods) * 4
        for tables in rtti_vtables(rebuilt_image).values()
        for table in tables
    }
    comparison = Compare.from_target(
        settings, include_types=True, recompiled_vtable_sizes=vtable_sizes
    )
    # Cleanup labels can also refer to a PDB symbol in the evidence column.
    if comparison.private_scopes:
        for row in frozen.values():
            for key in ("symbol", "evidence"):
                if "?A0x" in row[key]:
                    row[key] = remap_private_scopes(row[key], comparison.private_scopes)
    apply_crt_pairs(comparison, frozen)
    apply_singleton_pairs(comparison, frozen)
    apply_caller_owned_data(comparison, frozen)
    inventory_path = inventory_for_map(target.map, target.name)
    inventory = load_ownership_inventory(
        inventory_path, target.original_function_count, target.original_function_bytes
    )
    primary_sizes = {}
    original_names = {}
    with inventory_path.open(encoding="utf-8", newline="") as stream:
        for entry in csv.DictReader(stream):
            start, stop = (
                int(value, 16) for value in entry["ranges"].split()[0].split("-")
            )
            primary_sizes[start] = stop - start
            original_names[start] = entry["name"]
    cleanup_ranges = apply_cleanup_tail_pairs(
        comparison, frozen, original_chunk_sizes(inventory_path)
    )
    cleanup_tails = dict(cleanup_ranges)
    stock_slots = stock_switch_slots(frozen)
    original_reader = PeFunctionReader(
        comparison._db, comparison.orig_bin, ImageId.ORIG, switch_slots=stock_slots
    )
    rebuilt_reader = PeFunctionReader(
        comparison._db, comparison.recomp_bin, ImageId.RECOMP, switch_slots=stock_slots
    )
    exceptions = ExceptionGraphReader(comparison._db, (original_reader, rebuilt_reader))
    original_reader.exceptions = rebuilt_reader.exceptions = exceptions
    readers = original_reader, rebuilt_reader
    folded_calls = verified_pair_assignment_aliases(frozen, readers)
    call_aliases = (
        verified_folded_call_aliases(
            frozen,
            readers,
            comparison.cvdump_analysis.nodes,
            primary_sizes,
            inventory[2],
        )
        if target.recovery
        else {}
    )
    folded_methods = folded_rtti_methods(comparison, frozen, inventory_path, readers)
    folded_symbols = verified_folded_symbols(
        frozen, readers, comparison.cvdump_analysis.nodes, inventory[2]
    )
    folded_methods.update(folded_symbols)
    with comparison._db.batch() as batch:
        for address in function_addresses:
            entity = comparison._db.get(ImageId.ORIG, address, exact=True)
            if entity is not None and entity.entity_type in (
                EntityType.THUNK,
                EntityType.IMPORT_THUNK,
            ):
                # The general import pass marks thunks skipped. A frozen source
                # function mapping explicitly requests comparison of this body.
                batch.set(
                    ImageId.ORIG, address, skip=False, name=frozen[address]["name"]
                )
    entities = [
        folded_methods.get(item.orig_addr, item)
        for item in comparison.get_all()
        if item.entity_type == EntityType.FUNCTION
        or item.orig_addr in function_addresses
    ]
    represented = {entity.orig_addr for entity in entities}
    entities.extend(
        ReccmpEntity(
            address,
            None,
            {"type": EntityType.FUNCTION, "name": name, "orig_size": primary_sizes[address]},
        )
        for address, name in original_names.items()
        if address not in represented
    )
    selected = resolve(selectors, entities) if selectors else entities
    report = ReccmpStatusReport(target.original.name)
    metadata, extra_rows = {}, []
    diffs = {}
    exact_ranges, instruction_ranges = ([] if target.recovery else cleanup_ranges), []
    fuzzy_ranges = []
    compared_rebuilt = set()
    failed = False
    for entity in selected:
        original_size, rebuilt_size = (
            entity.size(ImageId.ORIG),
            entity.size(ImageId.RECOMP),
        )
        row = {
            "name": entity.best_name() or entity.get("symbol") or "unnamed",
            "original": f"0x{entity.orig_addr:x}"
            if entity.orig_addr is not None
            else "",
            "recomp": f"0x{entity.recomp_addr:x}"
            if entity.recomp_addr is not None
            else "",
            "original_size": original_size,
            "rebuilt_size": rebuilt_size,
            "source": source_location(comparison, entity.recomp_addr),
            "symbol": entity.get("symbol", ""),
            "type": 1,
            "reloc_exact": False,
            "matching": None,
        }
        source = recovery_sources.get((entity.recomp_addr, rebuilt_size))
        if target.recovery:
            if not source and inventory[0].get(entity.orig_addr) == "game":
                symbol = frozen.get(entity.orig_addr, {}).get("symbol")
                key = (entity.recomp_addr, rebuilt_size, symbol)
                source = recovery_objects.get(key) or folded_sources.get((entity.orig_addr, *key))
            row["recovered_source"] = bool(source)
            if source:
                row["source"] = source
        if not entity.matched:
            if entity.orig_addr is None:
                row["status"] = "unmapped"
            elif entity.orig_addr in represented:
                row["status"] = "missing rebuilt"
            else:
                row["status"] = "unpaired original"
        elif original_size is None or original_size <= 0:
            row["status"] = "original bounds needed"
        elif rebuilt_size is None or rebuilt_size <= 0:
            row["status"] = "rebuilt bounds needed"
        elif target.recovery and entity.orig_addr not in function_addresses:
            row["status"] = "outside recovery map"
        elif target.recovery and primary_sizes.get(entity.orig_addr) != original_size:
            row["status"] = "original bounds differ from inventory"
        elif target.recovery and (
            frozen[entity.orig_addr]["type"].lower() == "library"
            or inventory[0].get(entity.orig_addr) == "library"
        ):
            row["status"] = "library anchor"
        elif target.recovery and not source:
            row["status"] = "rebuilt source provenance unavailable"
        else:
            left, right = original_reader.read(entity), rebuilt_reader.read(entity)
            if left.unresolved_relocations:
                left, right = folded_handler_pair(
                    readers, entity, left, right, frozen.get(entity.orig_addr, {}).get("symbol")
                )
            if alias := folded_calls.get(entity.orig_addr):
                right = bind_verified_call_alias(readers, entity, left, right, alias)
            if call_aliases:
                left, right = bind_folded_calls(readers, left, right, call_aliases)
            if folded_symbols:
                left = bind_folded_callback(readers, left, right, folded_symbols)
            if left.display_size is not None or right.display_size is not None:
                match = ReccmpMatch(
                    entity.orig_addr,
                    entity.recomp_addr,
                    entity._kvstore
                    | {
                        "orig_size": left.display_size or original_size,
                        "recomp_size": right.display_size or rebuilt_size,
                    },
                )
                diff = comparison._compare_match(match)
            elif entity.orig_addr in folded_methods:
                diff = comparison._compare_match(entity)
            else:
                diff = comparison.compare_address(entity.orig_addr)
            if diff is None:
                row["status"] = "comparison unavailable"
            else:
                refs = [
                    f"{label} +0x{offset:x}: {reason}"
                    for label, function in (("original", left), ("rebuilt", right))
                    for offset, reason in function.unresolved_reasons
                ]
                exact = left.is_exact(right)
                differences = [] if exact else fuzzy_differences(left, right)
                verified_ranges = (
                    list(left.exact_code_ranges(cleanup_tails, original_reader.image))
                    if differences is not None else []
                )
                if target.recovery and differences is not None:
                    owned = inventory[2][entity.orig_addr]
                    missing = [
                        (start, stop)
                        for start, stop in owned
                        if union_size(
                            intersect_ranges(verified_ranges, [(start, stop)])
                        )
                        != stop - start
                    ]
                    if missing:
                        exact = False
                        differences = None
                        row["unverified_original_ranges"] = [
                            f"0x{start:x}-0x{stop:x}" for start, stop in missing
                        ]
                if not selectors:
                    if exact:
                        exact_ranges.extend(verified_ranges)
                    else:
                        if differences is not None:
                            fuzzy_ranges.extend(verified_ranges)
                        instruction_ranges.extend(
                            left.matching_instruction_ranges(right)
                        )
                row.update(
                    status="compared",
                    matching=diff.ratio,
                    reloc_exact=exact,
                    fuzzy_match=differences is not None,
                    fuzzy_differences=differences,
                    unresolved_references=len(refs),
                    reference_details=refs,
                    eh_differences=left.exception_differences(right),
                )
                if target.recovery:
                    row["source_backed_pair"] = (
                        exact or not return_only_body(right) or return_only_body(left)
                    )
                report.add_match(diff)
                diffs[entity.orig_addr] = diff
                metadata[f"0x{entity.orig_addr:x}"] = row
        if entity.recomp_addr is not None:
            compared_rebuilt.add(entity.recomp_addr)
        if row.get("status") != "compared":
            row["address"] = row["original"] or "recomp:" + row["recomp"]
            extra_rows.append(row)
        if selectors:
            print(
                f"{row['name']}\n  original {row['original'] or 'unmapped'} ({original_size or '?'} bytes); rebuilt {row['recomp'] or 'missing'} ({rebuilt_size or '?'} bytes)"
            )
            if row["source"]:
                print(f"  {row['source']}")
            if row["status"] != "compared":
                print(f"  {row['status']}")
                failed = True
                continue
            print(
                f"  Relocation-aware bytes: {'exact' if row['reloc_exact'] else 'different'} | Similarity: {row['matching']:.2%}"
            )
            if row.get("fuzzy_differences"):
                print("  Fuzzy match: " + ", ".join(row["fuzzy_differences"]))
            print_combined_diff(
                raw_diff_to_udiff(diffs[entity.orig_addr].result.diff),
                plain=True,
                show_both=True,
            )
            for reference in row["reference_details"]:
                print("  unresolved " + reference)
            for difference in row["eh_differences"]:
                print("  " + difference)
            for span in row.get("unverified_original_ranges", ()):
                print(f"  unverified original range {span}")
    if selectors:
        return int(failed)

    # Add PDB procedures not promoted to FUNCTION entities by reccmp.
    image = rebuilt_image
    for procedure in index["functions"]:
        section = procedure["section"]
        if not 1 <= section <= len(image.sections) or procedure["size"] <= 0:
            continue
        address = (
            image.image_base
            + image.sections[section - 1].virtual_address
            + procedure["offset"]
        )
        if address in compared_rebuilt:
            continue
        compared_rebuilt.add(address)
        extra_rows.append(
            {
                "address": f"recomp:0x{address:x}",
                "original": "",
                "recomp": f"0x{address:x}",
                "name": procedure["name"],
                "status": "unmapped",
                "matching": None,
                "source": source_location(comparison, address),
                "original_size": None,
                "rebuilt_size": procedure["size"],
                "reloc_exact": False,
                "type": 1,
            }
        )
    payload = json.loads(serialize_reccmp_report(report, diff_included=True))
    for row in payload["data"]:
        row.update(metadata[row["address"]])
        row.pop("effective", None)  # Similarity remains the actual assembly score.
    payload["data"].extend(extra_rows)
    if target.recovery:
        payload["recovery"] = True
    rows = payload["data"]
    payload["ownership_coverage"] = ownership = ownership_coverage(
        rows, inventory, exact_ranges, instruction_ranges, fuzzy_ranges
    )
    whole_original = [span for spans in inventory[1].values() for span in spans]
    exact_ranges = list(intersect_ranges(exact_ranges, whole_original))
    instruction_ranges = list(intersect_ranges(instruction_ranges, whole_original))
    payload["byte_coverage"] = byte_coverage = {
        "original_function_bytes": target.original_function_bytes,
        "exact_function_bytes": union_size(exact_ranges),
        "matching_instruction_bytes": union_size(exact_ranges + instruction_ranges),
    }
    summary = coverage_summary(rows, target.original_function_count, byte_coverage)
    scope = ""
    if target.recovery:
        payload["source_backed_coverage"] = source_coverage = source_backed_coverage(
            rows, inventory
        )
        scope = "Source recovery\n" + source_backed_summary(source_coverage) + "\n\n"
    whole = "Whole original image" if target.recovery else "Whole DLL"
    summary = scope + ownership_summary(ownership) + f"\n\n{whole}\n" + summary
    payload["summary"] = summary
    directory = report_directory(target.name, output)
    directory.mkdir(parents=True, exist_ok=True)
    report_path = directory / "report.json"
    report_path.write_text(json.dumps(payload, ensure_ascii=True), encoding="utf-8")
    print(summary)
    print(
        f"Report: {report_path.relative_to(ROOT) if report_path.is_relative_to(ROOT) else report_path}"
    )
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "target", nargs="?", default="gameplay", choices=(*targets(), *TARGET_GROUPS)
    )
    parser.add_argument("selectors", nargs="*")
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    try:
        return run_comparison(args.target, args.selectors, output=args.output)
    except (FileNotFoundError, ValueError) as error:
        parser.error(str(error))


if __name__ == "__main__":
    raise SystemExit(main())
