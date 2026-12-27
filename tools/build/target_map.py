"""Pair functions from exports, RTTI, instruction bodies and anchored calls."""

from __future__ import annotations

import argparse
import csv
import hashlib
import json
import re
import struct
import subprocess
import sys
from collections import Counter, defaultdict
from contextlib import contextmanager
from dataclasses import dataclass, replace
from functools import cache
from pathlib import Path

from capstone import CS_ARCH_X86, CS_GRP_CALL, CS_GRP_JUMP, CS_GRP_RET, CS_MODE_32, Cs
from capstone.x86 import X86_OP_IMM, X86_OP_MEM, X86_OP_REG
from pydemumble import demangle

from .pdb import OUTPUT as PDB_INDEX
from .pdb import SOURCE as PDB_SOURCE
from .pdb import build as build_pdb_index
from .pe import PeImage

ROOT = Path(__file__).resolve().parents[2]


def executable(image: PeImage, address: int) -> bool:
    section = image.section_for_rva(address - image.image_base)
    return bool(
        section
        and section.characteristics & 0x20000000
        and address < image.image_base + section.virtual_address + section.raw_size
    )


def data_sections(image: PeImage):
    for section in image.sections:
        if not section.characteristics & 0x20000000:
            yield (
                image.image_base + section.virtual_address,
                image.data[section.raw_offset : section.raw_offset + section.raw_size],
            )


@dataclass(frozen=True)
class Vtable:
    address: int
    methods: tuple[int, ...]


def rtti_vtables(image: PeImage) -> dict[tuple[str, int], list[Vtable]]:
    """Read x86 MSVC type descriptors, complete-object locators and vtables."""
    descriptors = {}
    for base, data in data_sections(image):
        for marker in (b".?AV", b".?AU"):
            position = data.find(marker)
            while position >= 0:
                end = data.find(b"\0", position)
                if position >= 8 and position < end < position + 4096:
                    name = data[position:end]
                    if name.endswith(b"@@") and name.isascii():
                        descriptors[base + position - 8] = name.decode("ascii")
                position = data.find(marker, position + 1)
    locators = {}
    for base, data in data_sections(image):
        for offset in range(0, len(data) - 19, 4):
            signature, displacement, construction, descriptor, hierarchy = (
                struct.unpack_from("<5I", data, offset)
            )
            if (
                signature != 0
                or descriptor not in descriptors
                or max(displacement, construction) >= 0x100000
            ):
                continue
            section = image.section_for_rva(hierarchy - image.image_base)
            if section is None or section.characteristics & 0x20000000:
                continue
            sig, attributes, count, bases = struct.unpack(
                "<4I", image.read_va(hierarchy, 16)
            )
            if (
                sig != 0
                or attributes > 7
                or not 1 <= count <= 1024
                or image.section_for_rva(bases - image.image_base) is None
            ):
                continue
            locators[base + offset] = (descriptors[descriptor], displacement)
    result = defaultdict(list)
    for base, data in data_sections(image):
        for offset in range(0, len(data) - 3, 4):
            (pointer,) = struct.unpack_from("<I", data, offset)
            if pointer not in locators:
                continue
            methods = []
            for position in range(offset + 4, len(data) - 3, 4):
                (method,) = struct.unpack_from("<I", data, position)
                if not executable(image, method):
                    break
                methods.append(method)
            if methods:
                result[locators[pointer]].append(
                    Vtable(base + offset + 4, tuple(methods))
                )
    return dict(result)


@dataclass(frozen=True)
class NamedExport:
    name: str
    address: int
    ordinal: int


def named_exports(image: PeImage):
    rva, size = image.data_directory(0)
    if not rva:
        return
    fields = struct.unpack("<IIHHIIIIIII", image.read_rva(rva, 40))
    base, slots, count, functions, names, ordinals = fields[5:]
    for index in range(count):
        (name_rva,) = struct.unpack("<I", image.read_rva(names + index * 4, 4))
        (ordinal,) = struct.unpack("<H", image.read_rva(ordinals + index * 2, 2))
        if ordinal >= slots:
            raise ValueError(
                f"Export ordinal index {ordinal} exceeds the address table"
            )
        (address,) = struct.unpack("<I", image.read_rva(functions + ordinal * 4, 4))
        if address and not rva <= address < rva + size:
            yield NamedExport(
                image.c_string(name_rva), image.image_base + address, base + ordinal
            )


def exports(image: PeImage) -> dict[str, int]:
    return {entry.name: entry.address for entry in named_exports(image)}


def source_export_candidates(image, own_symbols, categories, primary_sizes):
    """Find stock export identities backed by explicit native project definitions."""
    iat_rva, iat_size = image.data_directory(12)
    iat = image.image_base + iat_rva
    matches = []
    for entry in named_exports(image):
        size = primary_sizes.get(entry.address, 0)
        if (
            not size
            or categories.get(entry.address) not in ("game", "unclassified")
            or not executable(image, entry.address)
            or not executable(image, entry.address + size - 1)
        ):
            continue
        first = image.read_va(entry.address, min(size, 6))
        if (
            len(first) == 6
            and first[:2] == b"\xff\x25"
            and iat <= struct.unpack_from("<I", first, 2)[0] < iat + iat_size
        ):
            continue
        symbols = {entry.name}
        if re.fullmatch(r"[A-Za-z_]\w*(?:@\d+)?", entry.name, re.ASCII):
            # Public C exports strip the native x86 leading underscore.
            symbols.add("_" + entry.name)
        definitions = symbols & own_symbols
        if len(definitions) == 1:
            (symbol,) = definitions
            matches.append((entry, symbol, size))
    by_symbol = defaultdict(set)
    for entry, symbol, _ in matches:
        by_symbol[symbol].add(entry.address)
    return sorted(
        (match for match in matches if len(by_symbol[match[1]]) == 1),
        key=lambda match: match[0].ordinal,
    )


def source_exports(target, tree):
    from .compare_functions import inventory_for_map, load_ownership_inventory
    from .dependencies import coff_functions
    from .sdk import project_sources, recovery_object

    directory = tree.resolve() / target.source.name
    symbols = set()
    for source in project_sources(target, linked_only=True):
        path = recovery_object(target, directory, source)
        if path.is_file() and path.stat().st_mtime_ns >= source.stat().st_mtime_ns:
            symbols.update(coff_functions(path.read_bytes(), source_only=True))
    if not symbols:
        raise ValueError(
            f"No current native source definitions in {directory}; compile with --native --compile-only and --cxxflag=/Gy-"
        )
    inventory = inventory_for_map(target.map, target.name)
    categories, _, _ = load_ownership_inventory(
        inventory, target.original_function_count, target.original_function_bytes
    )
    with inventory.open(encoding="utf-8", newline="") as stream:
        primary_sizes = {}
        for row in csv.DictReader(stream):
            primary, *_ = row["ranges"].split()
            start, end = (int(value, 16) for value in primary.split("-"))
            primary_sizes[start] = end - start
    return source_export_candidates(
        PeImage(target.original), symbols, categories, primary_sizes
    )


def source_export_rows(matches, existing):
    """Emit candidate map additions without replacing any reviewed row."""
    occupied = set(existing)
    for entry, symbol, size in matches:
        if entry.address in occupied:
            continue
        occupied.add(entry.address)
        yield {
            "address": f"0x{entry.address:x}",
            "type": "function",
            "size": size,
            "name": demangle(symbol) or entry.name,
            "symbol": symbol,
            "evidence": f"original named export {entry.name} @{entry.ordinal}; native project definition; original primary extent",
        }


@dataclass(frozen=True)
class Extent:
    size: int
    calls: frozenset[int]
    reason: str = ""


NORETURN_THROW_HELPERS = frozenset({
    "?_Xinvalid_argument@std@@YAXPBD@Z",
    "?_Xlength_error@std@@YAXPBD@Z",
    "?_Xout_of_range@std@@YAXPBD@Z",
    "?_Xoverflow_error@std@@YAXPBD@Z",
    "?_Xruntime_error@std@@YAXPBD@Z",
})


@cache
def noreturn_imports(image: PeImage) -> frozenset[int]:
    """IAT slots for APIs whose contracts forbid a normal return."""
    rva, _ = image.data_directory(1)
    result = set()
    while rva:
        lookup, timestamp, chain, name, iat = struct.unpack(
            "<5I", image.read_rva(rva, 20)
        )
        if not any((lookup, timestamp, chain, name, iat)):
            break
        index = 0
        while True:
            (value,) = struct.unpack(
                "<I", image.read_rva((lookup or iat) + index * 4, 4)
            )
            if not value:
                break
            if not value & 0x80000000 and image.c_string(value + 2) in NORETURN_THROW_HELPERS | {
                "_CxxThrowException",
                "exit",
                "_exit",
                "abort",
                "ExitProcess",
            }:
                result.add(image.image_base + iat + index * 4)
            index += 1
        rva += 20
    return frozenset(result)


def calls_noreturn(image: PeImage, instruction) -> bool:
    operand = instruction.operands[0]
    imports = noreturn_imports(image)
    if operand.type == X86_OP_MEM:
        return (
            not operand.mem.base
            and not operand.mem.index
            and operand.mem.disp in imports
        )
    if operand.type == X86_OP_IMM and executable(image, operand.imm):
        thunk = image.read_va(operand.imm, 6)
        return (
            len(thunk) == 6
            and thunk[:2] == b"\xff\x25"
            and struct.unpack_from("<I", thunk, 2)[0] in imports
        )
    return False


@dataclass(frozen=True)
class SwitchTable:
    address: int
    slots: tuple[int, ...]
    targets: tuple[int, ...]
    remap_address: int | None = None
    remap: bytes = b""


def switch_table(
    image: PeImage, instruction, decoded: dict, start: int, limit: int
) -> SwitchTable | None:
    operand = instruction.operands[0]
    if (
        instruction.mnemonic != "jmp"
        or operand.type != X86_OP_MEM
        or operand.mem.base
        or not operand.mem.index
        or operand.mem.scale != 4
    ):
        return None
    previous = {item.address + item.size: item for item in decoded.values()}
    predecessor = previous.get(instruction.address)
    remap = None
    index = operand.mem.index
    # VC10 can schedule a register save or an independent absolute load
    # between the byte lookup and the indirect jump.
    if predecessor is not None and predecessor.mnemonic in ("push", "mov"):
        dest = predecessor.operands[0]
        if dest.type != X86_OP_REG or dest.size != 4:
            return None
        if predecessor.mnemonic == "mov":
            source = predecessor.operands[1]
            if (
                dest.reg == index
                or source.type != X86_OP_MEM
                or source.mem.base
                or source.mem.index
            ):
                return None
        predecessor = previous.get(predecessor.address)
        if predecessor is None or predecessor.mnemonic != "movzx":
            return None
    if predecessor is not None and predecessor.mnemonic == "movzx":
        output, source = predecessor.operands
        if (
            output.type != X86_OP_REG
            or output.reg != index
            or source.type != X86_OP_MEM
            or source.mem.index
            or not source.mem.base
            or source.size not in (1, 2)
        ):
            return None
        remap = source.mem.disp, source.size
        index = source.mem.base
        predecessor = previous.get(predecessor.address)
    if predecessor is None or predecessor.mnemonic != "ja":
        return None
    bound = previous.get(predecessor.address)
    if bound is None or bound.mnemonic != "cmp":
        return None
    register, maximum = bound.operands
    if maximum.type == X86_OP_REG:
        # A reused limit can also be materialized immediately before CMP.
        load = previous.get(bound.address)
        if load is None or load.mnemonic != "mov":
            return None
        dest, value = load.operands
        if (
            dest.type != X86_OP_REG
            or dest.size != 4
            or dest.reg != maximum.reg
            or dest.reg == index
        ):
            return None
        maximum = value
    if (
        register.type != X86_OP_REG
        or register.reg != index
        or maximum.type != X86_OP_IMM
        or not 0 <= maximum.imm < 0x10000
    ):
        return None
    count = maximum.imm + 1

    def read_table(address, size):
        section = image.section_for_rva(address - image.image_base)
        if (
            section is None
            or section.characteristics & 0x80000000
            or address + size
            > image.image_base + section.virtual_address + section.raw_size
        ):
            raise ValueError("Switch table is not immutable mapped data")
        return image.read_file_rva(address - image.image_base, size)

    remap_data = b""
    try:
        if remap:
            address, width = remap
            remap_data = read_table(address, count * width)
            indices = struct.unpack(
                "<" + ("B" if width == 1 else "H") * count, remap_data
            )
        else:
            indices = range(count)
        data = read_table(operand.mem.disp, (max(indices) + 1) * 4)
        slots = tuple(address for (address,) in struct.iter_unpack("<I", data))
        targets = tuple(slots[index] for index in indices)
    except (ValueError, struct.error):
        return None
    if not all(
        start <= address < limit and executable(image, address) for address in targets
    ):
        return None
    return SwitchTable(
        operand.mem.disp, slots, targets, remap[0] if remap else None, remap_data
    )


_extent_decoder = Cs(CS_ARCH_X86, CS_MODE_32)
_extent_decoder.detail = True


def original_extent(image: PeImage, start: int, entries: set[int]) -> Extent:
    """Recover a contiguous main-body extent without consulting rebuilt code."""
    if not executable(image, start):
        return Extent(0, frozenset(), "not executable")
    section = image.section_for_rva(start - image.image_base)
    limit = image.image_base + section.virtual_address + section.raw_size
    following = sorted(entry for entry in entries if start < entry < limit)
    if following:
        limit = following[0]
    decoder = _extent_decoder
    pending, decoded, occupied, calls = [start], {}, {}, set()
    while pending:
        address = pending.pop()
        while start <= address < limit:
            if address in decoded:
                break
            if address in occupied:
                return Extent(0, frozenset(calls), "branch into instruction")
            instruction = next(
                decoder.disasm(
                    image.read_va(address, min(15, limit - address)), address, count=1
                ),
                None,
            )
            if instruction is None:
                return Extent(0, frozenset(calls), "undecodable instruction")
            if any(
                byte in occupied for byte in range(address, address + instruction.size)
            ):
                return Extent(0, frozenset(calls), "overlapping instruction")
            decoded[address] = instruction
            occupied.update(
                (byte, address) for byte in range(address, address + instruction.size)
            )
            direct = bool(
                instruction.operands and instruction.operands[0].type == X86_OP_IMM
            )
            if instruction.group(CS_GRP_CALL) and direct:
                destination = instruction.operands[0].imm
                if executable(image, destination):
                    calls.add(destination)
            if instruction.group(CS_GRP_CALL) and calls_noreturn(image, instruction):
                trap = address + instruction.size
                if trap < limit and image.read_va(trap, 1) == b"\xcc":
                    decoded[trap] = next(decoder.disasm(b"\xcc", trap, count=1))
                    occupied[trap] = trap
                break
            if instruction.group(CS_GRP_RET) or instruction.mnemonic in {
                "ud2",
                "hlt",
            }:
                break
            if instruction.group(CS_GRP_JUMP):
                if not direct:
                    operand = instruction.operands[0]
                    if operand.type == X86_OP_MEM and operand.mem.index:
                        table = switch_table(image, instruction, decoded, start, limit)
                        if table is None:
                            return Extent(0, frozenset(calls), "indirect branch")
                        pending.extend(table.targets)
                        break
                    if (
                        instruction.mnemonic != "jmp"
                        or operand.type != X86_OP_MEM
                        or operand.mem.index
                    ):
                        return Extent(0, frozenset(calls), "indirect branch")
                    break
                destination = instruction.operands[0].imm
                if start <= destination < limit:
                    pending.append(destination)
                elif instruction.mnemonic != "jmp":
                    return Extent(
                        0, frozenset(calls), "conditional branch outside main body"
                    )
                if instruction.mnemonic == "jmp":
                    break
            address += instruction.size
            if address == limit:
                return Extent(0, frozenset(calls), "fallthrough into next entry")
    end = max(address + instruction.size for address, instruction in decoded.items())
    # Disconnected regions are accepted only when their gaps are alignment.
    for address in range(start, end):
        if address not in occupied and image.read_va(address, 1)[0] not in {0x90, 0xCC}:
            return Extent(0, frozenset(calls), "non-padding gap")
    return Extent(end - start, frozenset(calls))


def public_rows(index: dict):
    records = (*index["publics"], *index.get("labels", []))
    names = {row["name"] for row in records}
    for row in records:
        yield row
        if row["name"].startswith("__sp2_native_"):
            recovered = row["name"].removeprefix("__sp2_native_")
            if recovered not in names:
                yield {**row, "name": recovered}


def owned_symbols(names, descriptor):
    owner = descriptor[4:]
    constructors = tuple(prefix + owner for prefix in ("??0", "??1", "??_E", "??_G"))
    return {
        name for name in names if "@" + owner in name or name.startswith(constructors)
    }


RTTI_METHOD_SLOT = r"RTTI (\.\?A[UV]\S+@@) base\+(0x[0-9a-f]+) slot (\d+)"
FOLDED_RTTI_METHOD = re.compile(
    RTTI_METHOD_SLOT + r"; folded (?:PDB method (\S+)|virtual entry)"
)
SHARED_RTTI_METHOD = re.compile(
    RTTI_METHOD_SLOT + r"; shared PDB method (\S+); native COFF vtable slot"
)


def folded_rtti_methods(comparison, rows, inventory_path, readers):
    """Compare independently owned original methods sharing a rebuilt body."""
    from reccmp.compare.db import ReccmpMatch
    from reccmp.types import EntityType, ImageId

    original, rebuilt = readers
    selected, shared = {}, set()
    for address, row in rows.items():
        if row["type"] != "function" or row["name"] or row["symbol"]:
            continue
        proof = FOLDED_RTTI_METHOD.fullmatch(row["evidence"])
        if not proof:
            proof = SHARED_RTTI_METHOD.fullmatch(row["evidence"])
            if not proof:
                continue
            shared.add(address)
        selected[address] = proof.groups()
    if not selected:
        return {}
    explicit = set(selected)
    db = comparison._db
    symbols = defaultdict(set)
    for entity in db.all(ImageId.RECOMP, include_array_elements=False):
        if entity.entity_type == EntityType.FUNCTION:
            for symbol in {entity.get("symbol"), *entity.get("symbols", [])} - {
                None,
                "",
            }:
                symbols[symbol].add(entity.recomp_addr)
    for _, _, _, symbol in tuple(selected.values()):
        if len(symbols[symbol]) != 1:
            continue
        entity = db.get(ImageId.RECOMP, next(iter(symbols[symbol])), exact=True)
        row = rows.get(entity.orig_addr, {}) if entity is not None else {}
        witness = re.match(RTTI_METHOD_SLOT + r"(?:;|$)", row.get("evidence", ""))
        if witness and row.get("type") == "function" and row["symbol"]:
            selected.setdefault(entity.orig_addr, (*witness.groups(), row["symbol"]))
    old_tables, new_tables = (rtti_vtables(reader.pe) for reader in readers)
    # MSVC hashes the translation unit into anonymous namespace type names.
    # Bind different hashes only through an independently mapped vtable.
    for owner, base, _, _ in selected.values():
        key = owner, int(base, 16)
        if "?A0x" not in owner or key in new_tables or len(old_tables.get(key, ())) != 1:
            continue
        old = old_tables[key][0].address
        if rows.get(old, {}).get("type") != "vtable":
            continue
        entity = db.get(ImageId.ORIG, old, exact=True)
        if entity is None or not entity.matched or entity.entity_type != EntityType.VTABLE:
            continue
        pattern = re.escape(owner)
        pattern = re.sub(r"(?<=A0x)[0-9a-fA-F]+", "[0-9a-fA-F]+", pattern)
        counterparts = [
            tables for (name, offset), tables in new_tables.items()
            if offset == key[1] and re.fullmatch(pattern, name)
            and len(tables) == 1 and tables[0].address == entity.recomp_addr
        ]
        if len(counterparts) == 1:
            new_tables[key] = counterparts[0]
    anonymous = {address for address, spec in selected.items() if spec[3] is None}
    witnesses = set()
    shared_peers = defaultdict(set)
    if anonymous or shared:
        # An inherited virtual method need not have an owner-specific PDB alias.
        # Look for a second distinct stock entry that folds into its rebuilt slot.
        by_original = defaultdict(dict)
        for key in old_tables.keys() & new_tables.keys():
            before, after = old_tables[key], new_tables[key]
            if len(before) != 1 or len(after) != 1:
                continue
            left, right = before[0].methods, after[0].methods
            if len(left) != len(right):
                continue
            for slot, (a, b) in enumerate(zip(left, right)):
                by_original[a][b] = (key[0], hex(key[1]), str(slot), None)
        wanted = set()
        for address in anonymous:
            destinations = by_original[address]
            if len(destinations) == 1:
                wanted.update(destinations)
            else:
                del selected[address]
        for address, destinations in by_original.items():
            if len(destinations) == 1 and address not in selected:
                ((destination, spec),) = destinations.items()
                if destination in wanted:
                    selected[address] = spec
                    witnesses.add(address)
        for address, destinations in by_original.items():
            if len(destinations) == 1:
                shared_peers[next(iter(destinations))].add(address)
    extents = {}
    with inventory_path.open(encoding="utf-8", newline="") as stream:
        for row in csv.DictReader(stream):
            address = int(row["address"], 16)
            if address in selected:
                spans = row["ranges"].split()
                if len(spans) == 1:
                    lo, hi = (int(i, 16) for i in spans[0].split("-"))
                    if lo == address:
                        extents[address] = hi - lo
    sizes = defaultdict(set)
    for node in comparison.cvdump_analysis.nodes:
        if node.node_type == EntityType.FUNCTION and node.addr and node.confirmed_size:
            sizes[node.addr].add(node.confirmed_size)
    cohorts = defaultdict(list)
    result = {}
    for address, (owner, base, slot, symbol) in selected.items():
        size = extents.get(address)
        if size is None or size <= 0:
            continue
        if address not in witnesses and size != int(rows[address]["size"], 0):
            continue
        key, slot = (owner, int(base, 16)), int(slot)
        decorated = (symbol or "").removeprefix("__sp2_native_")
        method, _, scope = decorated.partition("@")
        class_scope = owner[4:]
        owns_symbol = (
            method.startswith("?")
            and not method.startswith("??")
            and scope.startswith(class_scope)
        ) or decorated.startswith(("??_E" + class_scope, "??_G" + class_scope))
        before, after = (table.get(key, ()) for table in (old_tables, new_tables))
        if len(before) != 1 or len(after) != 1:
            continue
        old, new = before[0], after[0]
        if (
            slot >= len(old.methods)
            or len(old.methods) != len(new.methods)
            or old.methods[slot] != address
            or (symbol and not owns_symbol and address not in shared)
            or any(
                table.address - 4
                not in reader.fixups_in(table.address - 4, table.address)
                or table.address + slot * 4
                not in reader.fixups_in(
                    table.address + slot * 4, table.address + slot * 4 + 4
                )
                for table, reader in zip((old, new), readers)
            )
        ):
            continue
        destination = new.methods[slot]
        current = db.get(ImageId.ORIG, address, exact=True)
        if symbol and symbols[symbol] != {destination}:
            continue
        if current is not None and current.matched:
            if address in explicit or current.recomp_addr != destination:
                continue
        elif address not in explicit and address not in witnesses:
            continue
        rebuilt_size = size
        if address in shared:
            # The native object identifies the decorated name at this slot
            # before linker folding. Verify its linked table, aliases and
            # independently bounded entry points even when the bodies differ.
            mapped_table = db.get(ImageId.ORIG, old.address, exact=True)
            body = db.get(ImageId.RECOMP, destination, exact=True)
            peers = shared_peers[destination]
            if (
                rows.get(old.address, {}).get("type") != "vtable"
                or mapped_table is None
                or mapped_table.entity_type != EntityType.VTABLE
                or mapped_table.recomp_addr != new.address
                or body is None
                or len({body.get("symbol"), *body.get("symbols", [])} - {None, ""}) < 2
                or address not in peers
                or len(peers) < 2
                or len(sizes[destination]) != 1
            ):
                continue
            rebuilt_size = next(iter(sizes[destination]))
        elif sizes[destination] != {size}:
            continue
        name = (demangle(symbol) or symbol) if symbol else f"RTTI {owner} base+{base} slot {slot}"
        candidate = ReccmpMatch(
            address,
            destination,
            {
                "type": EntityType.FUNCTION,
                "name": name,
                "symbol": symbol or "",
                "orig_size": size,
                "recomp_size": rebuilt_size,
            },
        )
        if address in shared:
            result[address] = candidate
        elif original.read(candidate).is_exact(rebuilt.read(candidate)):
            cohorts[destination].append(candidate)
    for destination, cohort in cohorts.items():
        if len(cohort) >= 2:
            named = {match.get("symbol") for match in cohort} - {""}
            for match in cohort:
                if match.orig_addr in explicit and (
                    match.orig_addr in anonymous or len(named) >= 2
                ):
                    result[match.orig_addr] = match
        elif len(cohort) == 1:
            # Source recovery can split a previously folded method. Its exact
            # typed slot still identifies a normal, now-unshared procedure.
            match = cohort[0]
            current = db.get(ImageId.RECOMP, destination, exact=True)
            if current is None or current.matched or match.orig_addr not in explicit:
                continue
            public = {current.get("symbol"), *current.get("symbols", [])} - {None, ""}
            if public == {match.get("symbol")}:
                result[match.orig_addr] = match
    return result


def pdb_symbols(image: PeImage, pdb: Path):
    index = json.loads(
        subprocess.check_output([str(PDB_INDEX), "--no-types", str(pdb)], text=True)
    )

    def address(row):
        return (
            image.image_base
            + image.sections[row["section"] - 1].virtual_address
            + row["offset"]
        )

    publics, functions = defaultdict(list), defaultdict(list)
    for row in public_rows(index):
        if 1 <= row["section"] <= len(image.sections):
            publics[address(row)].append(row["name"])
    for row in index["functions"]:
        if 1 <= row["section"] <= len(image.sections):
            functions[address(row)].append(row)
    return publics, functions


def bootstrap(module: str, *, exact: bool = True) -> list[dict]:
    from .project import get_target

    target = get_target(module)
    original = PeImage(target.original)
    rebuilt = PeImage(target.rebuilt)
    publics, functions = pdb_symbols(rebuilt, target.pdb)
    symbol_locations = defaultdict(set)
    for address, symbols in publics.items():
        for symbol in symbols:
            symbol_locations[symbol].add(address)
    left, right = rtti_vtables(original), rtti_vtables(rebuilt)
    candidates, vtables = defaultdict(dict), []
    preferred_symbols = defaultdict(set)
    entries = {
        method
        for tables in left.values()
        for table in tables
        for method in table.methods
    }

    def add(source, destination, evidence):
        if destination in functions and destination in publics:
            candidates[source][destination] = evidence

    for key, tables in left.items():
        alternatives = right.get(key, [])
        if len(tables) != 1 or len(alternatives) != 1:
            continue
        a, b = tables[0], alternatives[0]
        if len(a.methods) != len(b.methods):
            continue
        typename, offset = key
        evidence = f"RTTI {typename} base+0x{offset:x}"
        names = [
            name
            for name in publics.get(b.address, [])
            if name.startswith("??_7") and len(symbol_locations[name]) == 1
        ]
        if len(names) == 1:
            vtables.append(
                {
                    "address": f"0x{a.address:x}",
                    "type": "vtable",
                    "size": 4 * len(a.methods),
                    "name": demangle(names[0]) or names[0],
                    "symbol": names[0],
                    "evidence": evidence,
                }
            )
        for slot, (source, destination) in enumerate(zip(a.methods, b.methods)):
            add(source, destination, f"{evidence} slot {slot}")
            preferred_symbols[source, destination].update(
                owned_symbols(publics.get(destination, []), typename)
            )
    left_exports, right_exports = exports(original), exports(rebuilt)
    entries.update(left_exports.values())
    for name, source in left_exports.items():
        if name in right_exports:
            add(source, right_exports[name], "PE export " + name)
    if module == "server":
        for name, source in [
            ("EvalPureCommunistEonomy", 0x1008B490),
            ("EvalGovernmentType", 0x1008B5E0),
            ("EvalRaiseEconomicHealth", 0x1008B710),
        ]:
            destinations = [
                address
                for address, rows in functions.items()
                if any(
                    row["name"] == "SP2::GGameObjectiveEvaluator::" + name
                    for row in rows
                )
            ]
            if len(destinations) == 1:
                add(
                    source,
                    destinations[0],
                    "reviewed objective dispatcher and member accesses",
                )
                entries.add(source)
    if exact:
        from .bootstrap_matches import (
            fingerprint,
            pdb_functions,
            relocations,
            scan_candidates,
        )

        orig_fixups, rebuilt_fixups = relocations(original), relocations(rebuilt)
        for function in pdb_functions(target.pdb, rebuilt):
            if function.address not in publics:
                continue
            value = fingerprint(rebuilt, function, rebuilt_fixups)
            if value is None or len(value.normalized) < 64 or len(value.lengths) < 16:
                continue
            found = scan_candidates(original, rebuilt, value, orig_fixups)
            if len(found) == 1:
                source = found[0].function.address
                add(
                    source,
                    function.address,
                    "unique instruction body; original CFG extent",
                )
                entries.add(source)
    # Discover further entries from actual direct calls in the original.
    pending = set(entries)
    for _ in range(4):
        calls = set()
        for source in pending:
            calls.update(original_extent(original, source, entries).calls)
        pending = calls - entries
        entries.update(pending)
        if not pending:
            break
    unique = {
        source: next(iter(targets))
        for source, targets in candidates.items()
        if len(targets) == 1
    }
    folded = Counter(unique.values())
    rows, omitted = [], Counter()
    for source, destination in sorted(unique.items()):
        if folded[destination] != 1:
            omitted["many original bodies folded into one rebuilt address"] += 1
            continue
        extent = original_extent(original, source, entries)
        if extent.size == 0:
            omitted[extent.reason] += 1
            continue
        names = sorted(
            name for name in publics[destination] if len(symbol_locations[name]) == 1
        )
        if not names:
            omitted["ambiguous public symbols"] += 1
            continue
        owned = sorted(set(names) & preferred_symbols[source, destination])
        if owned:
            names = owned
        name = demangle(names[0]) or names[0]
        evidence = candidates[source][destination]
        if len(names) > 1:
            evidence += f"; {len(names)} co-located PDB public aliases"
        rows.append(
            {
                "address": f"0x{source:x}",
                "type": "function",
                "size": extent.size,
                "name": name,
                "symbol": names[0],
                "evidence": evidence,
            }
        )
    print(
        module,
        len(rows),
        "functions,",
        len(vtables),
        "vtables; omitted:",
        dict(omitted),
        flush=True,
    )
    return sorted(rows + vtables, key=lambda row: int(row["address"], 16))


def extend(module: str, path: Path) -> list[dict]:
    from .bootstrap_matches import Function, direct_control, fingerprint, relocations
    from .project import get_target

    with path.open(newline="") as stream:
        rows = list(csv.DictReader(stream, escapechar="\\", doublequote=False))
    target = get_target(module)
    original = PeImage(target.original)
    rebuilt = PeImage(target.rebuilt)
    publics, functions = pdb_symbols(rebuilt, target.pdb)
    left_tables, right_tables = rtti_vtables(original), rtti_vtables(rebuilt)
    preferred_symbols = defaultdict(set)
    rtti_candidates, rtti_evidence = defaultdict(set), {}
    for key, tables in left_tables.items():
        counterparts = right_tables.get(key, [])
        if len(tables) != 1 or len(counterparts) != 1:
            continue
        left, right = tables[0].methods, counterparts[0].methods
        if len(left) != len(right):
            continue
        for slot, (source, destination) in enumerate(zip(left, right)):
            preferred_symbols[source, destination].update(
                owned_symbols(publics.get(destination, []), key[0])
            )
            if destination in publics and destination in functions:
                rtti_candidates[source].add(destination)
                rtti_evidence[source, destination] = (
                    f"RTTI {key[0]} base+0x{key[1]:x} slot {slot}; original CFG extent"
                )
    symbol_locations = defaultdict(set)
    for address, symbols in publics.items():
        for symbol in symbols:
            symbol_locations[symbol].add(address)
    pairs = {
        int(row["address"], 16): next(iter(symbol_locations[row["symbol"]]))
        for row in rows
        if row["type"] == "function" and len(symbol_locations[row["symbol"]]) == 1
    }
    entries = set(pairs)
    entries.update(
        address
        for tables in left_tables.values()
        for table in tables
        for address in table.methods
    )
    entries.update(exports(original).values())
    pending = set(entries)
    while pending:
        calls = {
            call
            for address in pending
            for call in original_extent(original, address, entries).calls
        }
        pending = calls - entries
        entries.update(pending)

    images = original, rebuilt
    fixups = tuple(relocations(image) for image in images)
    decoder = Cs(CS_ARCH_X86, CS_MODE_32)
    decoder.detail = True

    @cache
    def shape(side: int, address: int):
        image = images[side]
        size = (
            original_extent(image, address, entries).size
            if side == 0
            else max((row["size"] for row in functions.get(address, [])), default=0)
        )
        if not size:
            return None
        instructions = list(decoder.disasm(image.read_va(address, size), address))
        if sum(instruction.size for instruction in instructions) != size:
            return None
        return fingerprint(
            image,
            Function(address, "", [(i.address, i.size) for i in instructions]),
            fixups[side],
        )

    def callees(value, side: int) -> dict[int, int]:
        image = images[side]
        end = value.function.heads[-1][0] + value.function.heads[-1][1]
        result = {}
        for ordinal, address in enumerate(value.addresses):
            instruction = next(
                decoder.disasm(image.read_va(address, 15), address, count=1)
            )
            if direct_control(instruction):
                destination = instruction.operands[0].imm
                if not value.function.address <= destination < end:
                    result[ordinal] = destination
        return result

    added = []
    seeds = {
        source: next(iter(destinations))
        for source, destinations in rtti_candidates.items()
        if len(destinations) == 1 and source not in pairs
    }
    folded = Counter(seeds.values())
    occupied = set(pairs.values())
    for source, destination in sorted(seeds.items()):
        if destination in occupied or folded[destination] != 1:
            continue
        extent = original_extent(original, source, entries)
        if not extent.size:
            continue
        names = sorted(
            name for name in publics[destination] if len(symbol_locations[name]) == 1
        )
        if not names:
            continue
        owned = sorted(set(names) & preferred_symbols[source, destination])
        if owned:
            names = owned
        added.append(
            {
                "address": f"0x{source:x}",
                "type": "function",
                "size": extent.size,
                "name": demangle(names[0]) or names[0],
                "symbol": names[0],
                "evidence": rtti_evidence[source, destination],
            }
        )
        pairs[source] = destination
    while True:
        proposals, evidence = defaultdict(set), defaultdict(set)
        for source, destination in pairs.items():
            left, right = shape(0, source), shape(1, destination)
            if left is None or right is None or left.key != right.key:
                continue
            right_calls = callees(right, 1)
            for ordinal, callee in callees(left, 0).items():
                counterpart = right_calls.get(ordinal)
                if (
                    callee not in pairs
                    and counterpart in functions
                    and counterpart in publics
                ):
                    proposals[callee].add(counterpart)
                    evidence[callee, counterpart].add((source, ordinal))
        reverse = defaultdict(set)
        for source, destinations in proposals.items():
            for destination in destinations:
                reverse[destination].add(source)
        occupied = set(pairs.values())
        accepted = {}
        for source, destinations in proposals.items():
            if len(destinations) != 1:
                continue
            destination = next(iter(destinations))
            if len(reverse[destination]) != 1 or destination in occupied:
                continue
            left, right = shape(0, source), shape(1, destination)
            if left is None or right is None or left.key != right.key:
                continue
            names = sorted(
                name
                for name in publics[destination]
                if len(symbol_locations[name]) == 1
            )
            if not names:
                continue
            owned = sorted(set(names) & preferred_symbols[source, destination])
            if owned:
                names = owned
            caller, ordinal = min(evidence[source, destination])
            size = left.function.heads[-1][0] + left.function.heads[-1][1] - source
            added.append(
                {
                    "address": f"0x{source:x}",
                    "type": "function",
                    "size": size,
                    "name": demangle(names[0]) or names[0],
                    "symbol": names[0],
                    "evidence": f"call from 0x{caller:x} instruction {ordinal}; identical instruction body",
                }
            )
            accepted[source] = destination
        if not accepted:
            break
        pairs.update(accepted)

    corrected = 0
    for row in rows:
        if row["type"] != "function":
            continue
        source, old_size = int(row["address"], 16), int(row["size"])
        extent = original_extent(original, source, entries)
        if (
            extent.size == old_size + 1
            and original.read_va(source + old_size, 1) == b"\xcc"
        ):
            row["size"] = extent.size
            corrected += 1
    rows.extend(added)
    data = pair_data(original, rebuilt, target.pdb, rows)
    print(
        f"{module}: {len(added)} function pairs added, {len(data)} data pairs added, {corrected} bounds corrected"
    )
    return sorted(rows + data, key=lambda row: int(row["address"], 16))


def pair_data(original: PeImage, rebuilt: PeImage, pdb: Path, rows: list[dict]):
    from reccmp.cvdump.cvinfo import CvdumpTypeKey
    from reccmp.cvdump.types import CvdumpKeyError, get_primitive

    from .bootstrap_matches import reference_candidates, relocations

    index = json.loads(subprocess.check_output([str(PDB_INDEX), str(pdb)], text=True))

    def address(row):
        return (
            rebuilt.image_base
            + rebuilt.sections[row["section"] - 1].virtual_address
            + row["offset"]
        )

    publics, symbols, globals_, global_names, functions = (
        defaultdict(set) for _ in range(5)
    )
    for row in public_rows(index):
        if 1 <= row["section"] <= len(rebuilt.sections):
            publics[address(row)].add(row["name"])
            symbols[row["name"]].add(address(row))
    for row in index["globals"]:
        if 1 <= row["section"] <= len(rebuilt.sections):
            globals_[address(row)].add((row["name"], row["type"]))
            global_names[row["name"]].add(address(row))
    for row in index["functions"]:
        if 1 <= row["section"] <= len(rebuilt.sections):
            functions[address(row)].add(row["size"])
    types = {row["id"]: row for row in index["types"]}

    def type_size(key, seen=()):
        if key in seen:
            return None
        if key < 0x1000:
            try:
                return get_primitive(CvdumpTypeKey(key)).size
            except CvdumpKeyError:
                return None
        value = types.get(key, {})
        if value.get("size") is not None:
            return value["size"]
        for field in ("modifies", "underlying_type", "udt", "bit_type"):
            if field in value:
                return type_size(value[field], (*seen, key))
        return 4 if value.get("type") == "LF_POINTER" else None

    pairs, occupied, used = [], set(), set()
    for row in rows:
        source = int(row["address"], 16)
        occupied.add(source)
        locations = symbols[row["symbol"]]
        if len(locations) != 1:
            continue
        destination = next(iter(locations))
        used.add(destination)
        if row["type"] == "function" and functions[destination]:
            pairs.append(
                (source, int(row["size"]), destination, max(functions[destination]))
            )
    images = original, rebuilt
    fixups = tuple(relocations(image) for image in images)

    def data_signature(side, start, size):
        value = bytearray(images[side].read_va(start, size))
        offsets = sorted(
            pointer - start
            for pointer in fixups[side]
            if start <= pointer < start + size
        )
        if offsets and offsets[-1] + 4 > size:
            return None
        for offset in offsets:
            value[offset : offset + 4] = b"\0" * 4
        return bytes(value), offsets

    def throw_types(image, start):
        attributes, unwind, forward, array = struct.unpack(
            "<4I", image.read_va(start, 16)
        )
        count = struct.unpack("<I", image.read_va(array, 4))[0]
        if not 1 <= count <= 32:
            return None
        result = []
        for offset in range(count):
            catchable = struct.unpack("<I", image.read_va(array + 4 + offset * 4, 4))[0]
            properties, descriptor, *adjustments, size, copy = struct.unpack(
                "<7I", image.read_va(catchable, 28)
            )
            name = image.c_string(descriptor + 8 - image.image_base)
            result.append((name, properties, tuple(adjustments), size, bool(copy)))
        return attributes, bool(unwind), bool(forward), tuple(result)

    additions = []
    for (source, destination), anchors in reference_candidates(
        original, rebuilt, pairs
    ).items():
        if source in occupied or destination in used:
            continue
        names = sorted(name for name in publics[destination] if len(symbols[name]) == 1)
        symbol = names[0] if names else ""
        name = demangle(symbol) or symbol
        kind, size = "global", None
        if symbol.startswith("??_C@_"):
            wide = symbol[6] == "1"
            encoded = symbol[7:].split("@", 1)[0]
            if encoded[:1].isdigit():
                size = int(encoded[0]) + 1
            elif encoded and all("A" <= char <= "P" for char in encoded):
                size = int("".join(f"{ord(char) - ord('A'):x}" for char in encoded), 16)
            if not size or size > 8192:
                continue
            value = rebuilt.read_va(destination, size)
            if original.read_va(source, size) != value:
                continue
            kind = "widechar" if wide else "string"
            name = repr(
                value[: -(2 if wide else 1)].decode("utf-16-le" if wide else "latin1")
            )
        elif symbol.startswith("__TI"):
            size = 16
            try:
                if throw_types(original, source) != throw_types(rebuilt, destination):
                    continue
            except (ValueError, UnicodeDecodeError, struct.error):
                continue
        elif symbol.startswith("??_R0"):
            try:
                typename = rebuilt.c_string(destination + 8 - rebuilt.image_base)
                if original.c_string(source + 8 - original.image_base) != typename:
                    continue
            except (ValueError, UnicodeDecodeError):
                continue
            size = 9 + len(typename)
        else:
            definitions = sorted(globals_[destination])
            sizes = {type_size(key) for _, key in definitions} - {None, 0}
            if len(sizes) == 1:
                size = sizes.pop()
            if not symbol:
                names = [
                    name for name, _ in definitions if len(global_names[name]) == 1
                ]
                if len(names) != 1:
                    continue
                name = names[0]
        if not size or not name or size > 0x100000:
            continue
        signature = data_signature(0, source, size)
        if signature is None or signature != data_signature(1, destination, size):
            continue
        caller, ordinal = min(anchors)
        additions.append(
            {
                "address": f"0x{source:x}",
                "type": kind,
                "size": size,
                "name": name,
                "symbol": symbol,
                "evidence": f"relocated operand from 0x{caller:x} instruction {ordinal}; matching data",
            }
        )
    return additions


def comparison_for_map(module: str, path: Path, *, output: Path | None = None):
    import os
    from types import SimpleNamespace

    from reccmp.compare import Compare
    from reccmp.cvdump.native import _load_index

    from .bootstrap_matches import apply_caller_owned_data, apply_cleanup_tail_pairs
    from .compare_functions import read_target_map, validate_pdb
    from .crt_matches import apply_crt_pairs, apply_singleton_pairs
    from .project import get_target

    target = get_target(module)
    if output is not None:
        directory = output.resolve() / target.source.name
        target = replace(
            target,
            rebuilt=directory / target.rebuilt.name,
            pdb=directory / target.pdb.name,
        )
    if (
        not PDB_INDEX.is_file()
        or PDB_INDEX.stat().st_mtime < PDB_SOURCE.stat().st_mtime
    ):
        build_pdb_index()
    os.environ["RECCMP_NATIVE_PDB_INDEX"] = str(PDB_INDEX)
    os.environ["RECCMP_PDB_CACHE"] = str(ROOT / "build/pdb-cache")
    validate_pdb(target.rebuilt, _load_index(target.pdb, include_types=False))
    settings = SimpleNamespace(
        original_path=target.original,
        recompiled_path=target.rebuilt,
        recompiled_pdb=target.pdb,
        source_paths=[target.source],
        data_sources=[path],
        target_id=target.name.upper(),
        encoding="latin1",
        marker_aliases={},
    )
    vtables = {
        table.address: len(table.methods) * 4
        for tables in rtti_vtables(PeImage(target.rebuilt)).values()
        for table in tables
    }
    comparison = Compare.from_target(
        settings, include_types=True, recompiled_vtable_sizes=vtables
    )
    frozen = read_target_map(path)
    apply_crt_pairs(comparison, frozen)
    apply_singleton_pairs(comparison, frozen)
    apply_caller_owned_data(comparison, frozen)
    apply_cleanup_tail_pairs(
        comparison,
        frozen,
        original_chunk_sizes(ROOT / "target" / f"{target.name}-inventory.csv"),
    )
    return comparison


def pair_exceptions(module: str, path: Path) -> list[dict]:
    from .bootstrap_matches import exception_label_pairs

    comparison = comparison_for_map(module, path)
    additions, _failures = exception_label_pairs(comparison)
    with path.open(newline="") as stream:
        rows = list(csv.DictReader(stream, escapechar="\\", doublequote=False))
    occupied = {int(row["address"], 16) for row in rows}
    symbols = {row["symbol"] for row in rows if row["symbol"]}
    proposed = Counter(row["symbol"] for row in additions)
    additions = [
        row
        for row in additions
        if int(row["address"], 16) not in occupied
        and row["symbol"] not in symbols
        and proposed[row["symbol"]] == 1
    ]
    print(f"{module}: {len(additions)} EH labels and metadata paired")
    return sorted(rows + additions, key=lambda row: int(row["address"], 16))


@contextmanager
def ida_database(original: Path, database: Path):
    """Read an existing database with IDA Pro's optional idalib bindings."""
    import idapro
    import ida_nalt

    if idapro.open_database(str(database.resolve(strict=True)), run_auto_analysis=False):
        raise OSError(f"Cannot open IDA database {database}")
    try:
        with original.open("rb") as stream:
            identity = hashlib.file_digest(stream, "sha256").digest()
        if ida_nalt.retrieve_input_file_sha256() != identity:
            raise ValueError(f"{database} describes a different file from {original}")
        yield
    finally:
        idapro.close_database(save=False)


def ida_layout(original: Path, database: Path, *, include_data=False):
    with ida_database(original, database):
        import ida_bytes
        import ida_funcs
        import idautils

        entries = [
            (ea, ida_funcs.get_func(ea).end_ea - ea, ida_funcs.get_func_name(ea))
            for ea in idautils.Functions()
        ]
        data_sizes = {}
        if include_data:
            data_sizes = {
                ea: ida_bytes.get_item_size(ea)
                for ea, _ in idautils.Names()
                if ida_bytes.is_data(ida_bytes.get_flags(ea))
                and ida_bytes.get_item_head(ea) == ea
            }
        return entries, data_sizes


def original_chunk_sizes(path):
    entries = set()
    sizes = defaultdict(set)
    with path.open(encoding="utf-8", newline="") as stream:
        for row in csv.DictReader(stream):
            entries.add(int(row["address"], 16))
            for span in row["ranges"].split()[1:]:
                start, end = (int(value, 16) for value in span.split("-"))
                sizes[start].add(end - start)
    return {
        start: next(iter(lengths))
        for start, lengths in sizes.items()
        if start not in entries and len(lengths) == 1
    }


def pair_verified_bodies(
    module: str, path: Path, database: Path, *, references=False
) -> list[dict]:
    from reccmp.types import EntityType, ImageId

    from .bootstrap_matches import (
        CLEANUP_TAIL_NOTE,
        anchored_reference_pairs,
        verified_body_pairs,
    )
    from .compare_functions import read_target_map
    from .project import get_target

    target = get_target(module)
    entries, data_sizes = ida_layout(target.original, database, include_data=references)
    rows = read_target_map(path)
    comparison = comparison_for_map(module, path)
    publics, functions = pdb_symbols(PeImage(target.rebuilt), target.pdb)
    if references:
        matches = anchored_reference_pairs(
            comparison,
            entries,
            data_sizes,
            publics,
            functions,
            rows,
            chunks=original_chunk_sizes(ROOT / "target" / f"{module}-inventory.csv"),
        )
    else:
        matches = [
            (match, None)
            for match in verified_body_pairs(
                comparison, entries, publics, functions, rows
            )
        ]
    types = Counter()
    for match, anchor in matches:
        symbol = match.get("symbol")
        kind = {
            EntityType.FUNCTION: "function",
            EntityType.DATA: "global",
            EntityType.LABEL: "label",
        }[match.entity_type]
        if anchor is None:
            evidence = (
                "unique relocation-exact body; independently identified IDA extent"
            )
        else:
            parent, operand = anchor
            proof = (
                "identical typed data" if kind == "global" else "relocation-exact body"
            )
            evidence = f"matched operand 0x{operand:x} in function 0x{parent:x}; {proof} and independent IDA extent"
            if kind == "label":
                evidence = CLEANUP_TAIL_NOTE + evidence
            if match.get("alias_count", 1) > 1:
                evidence += f"; {match.get('alias_count')} co-located PDB public aliases and corroborating caller"
        rows[match.orig_addr] = {
            "address": f"0x{match.orig_addr:x}",
            "type": kind,
            "size": match.size(ImageId.ORIG),
            "name": (demangle(symbol) if symbol else None) or match.name or symbol,
            "symbol": symbol,
            "evidence": evidence,
        }
        types[kind] += 1
    print(f"{module}: verified pairs added {dict(types)}", flush=True)
    return [rows[address] for address in sorted(rows)]


def pair_split_aliases(
    module: str, path: Path, previous_build: Path, *, output: Path | None = None
):
    from reccmp.cvdump.native import _load_index

    from .bootstrap_matches import split_alias_replacements
    from .compare_functions import read_target_map, validate_pdb
    from .project import get_target

    target = get_target(module)
    rows = read_target_map(path)
    comparison = comparison_for_map(module, path, output=output)
    directory = previous_build.resolve() / target.source.name
    previous_image = directory / target.rebuilt.name
    previous_pdb = directory / target.pdb.name
    validate_pdb(previous_image, _load_index(previous_pdb, include_types=False))
    old_symbols, _ = pdb_symbols(PeImage(previous_image), previous_pdb)
    rebuilt = Path(comparison.recomp_bin.filepath)
    symbols, _ = pdb_symbols(PeImage(rebuilt), rebuilt.with_suffix(".pdb"))
    replacements = split_alias_replacements(comparison, old_symbols, symbols, rows)
    for address, (symbol, callers) in replacements.items():
        row = rows[address]
        row["symbol"] = symbol
        row["name"] = demangle(symbol) or symbol
        row["evidence"] = (
            f"split PDB aliases; exact original body and {callers} fixed callers"
        )
    print(f"{module}: {len(replacements)} split aliases rebound", flush=True)
    return [rows[address] for address in sorted(rows)]


def rebind_stale_aliases(module: str, path: Path, database: Path):
    from .bootstrap_matches import stale_alias_bindings
    from .compare_functions import read_target_map
    from .project import get_target

    target = get_target(module)
    entries, _ = ida_layout(target.original, database)
    rows = read_target_map(path)
    comparison = comparison_for_map(module, path)
    publics, _ = pdb_symbols(PeImage(target.rebuilt), target.pdb)
    original = {address: size for address, size, _ in entries}
    replacements = stale_alias_bindings(comparison, publics, original, rows)
    for match, old, callers in replacements:
        rows.pop(old)
        address, symbol = match.orig_addr, match.get("symbol")
        rows[address] = {
            "address": f"0x{address:x}",
            "type": "function",
            "size": original[address],
            "name": demangle(symbol) or symbol,
            "symbol": symbol,
            "evidence": f"exact full body and {callers} independent direct callers replace stale folded binding at 0x{old:x}",
        }
    print(f"{module}: {len(replacements)} stale folded bindings replaced", flush=True)
    return [rows[address] for address in sorted(rows)]


def pair_wide_literals(module: str, path: Path):
    from .bootstrap_matches import wide_literal_pairs
    from .compare_functions import read_target_map
    from .project import get_target

    target = get_target(module)
    rows = read_target_map(path)
    comparison = comparison_for_map(module, path)
    publics, _ = pdb_symbols(PeImage(target.rebuilt), target.pdb)
    additions = list(wide_literal_pairs(comparison, publics, rows))
    rows.update((int(row["address"], 16), row) for row in additions)
    print(f"{module}: {len(additions)} complete UTF-16 literals paired", flush=True)
    return [rows[address] for address in sorted(rows)]


def rtti_vtable_rows(original, rebuilt, publics, rows):
    """Pair unique class/base tables without treating their methods as matched."""
    locations = defaultdict(set)
    for address, names in publics.items():
        for name in names:
            locations[name].add(address)
    used = {row["symbol"] for row in rows.values() if row["symbol"]}
    for key, tables in original.items():
        alternatives = rebuilt.get(key, ())
        if len(tables) != 1 or len(alternatives) != 1:
            continue
        left, right = tables[0], alternatives[0]
        if (
            left.address in rows
            or not left.methods
            or len(left.methods) != len(right.methods)
        ):
            continue
        names = {
            name
            for name in publics.get(right.address, ())
            if name.startswith("??_7") and len(locations[name]) == 1
        }
        if len(names) != 1:
            continue
        (symbol,) = names
        if symbol in used:
            continue
        typename, offset = key
        used.add(symbol)
        yield {
            "address": f"0x{left.address:x}",
            "type": "vtable",
            "size": 4 * len(left.methods),
            "name": demangle(symbol) or symbol,
            "symbol": symbol,
            "evidence": (
                f"unique original and rebuilt RTTI {typename} base+0x{offset:x}; "
                f"{len(left.methods)} slots and unique PDB vtable symbol"
            ),
        }


def pair_rtti_vtables(module: str, path: Path):
    from .compare_functions import read_target_map
    from .project import get_target

    target = get_target(module)
    # Validate the linked image/PDB identity and prepare the native PDB reader.
    comparison_for_map(module, path)
    rows = read_target_map(path)
    original, rebuilt = PeImage(target.original), PeImage(target.rebuilt)
    publics, _ = pdb_symbols(rebuilt, target.pdb)
    additions = list(
        rtti_vtable_rows(rtti_vtables(original), rtti_vtables(rebuilt), publics, rows)
    )
    rows.update((int(row["address"], 16), row) for row in additions)
    print(f"{module}: {len(additions)} independently identified RTTI vtables paired")
    return [rows[address] for address in sorted(rows)]


def rtti_type_descriptor(pe, fixups, address, vftable, payload):
    rva = address - pe.image_base
    section = pe.section_for_rva(rva)
    size = 8 + len(payload)
    return (
        address % 4 == 0
        and section is not None
        and not section.characteristics & 0x20000000
        and rva + size <= section.virtual_address + section.raw_size
        and address in fixups
        and not any(pointer in fixups for pointer in range(address + 1, address + size))
        and pe.read_rva(rva, size) == struct.pack("<II", vftable, 0) + payload
    )


def pair_rtti_types(module: str, path: Path):
    from reccmp.types import ImageId

    from .bootstrap_matches import relocations
    from .compare_functions import read_target_map
    from .project import get_target

    target = get_target(module)
    rows = read_target_map(path)
    comparison = comparison_for_map(module, path)
    original = PeImage(target.original)
    rebuilt = PeImage(target.rebuilt)
    original_fixups, rebuilt_fixups = relocations(original), relocations(rebuilt)
    publics, _ = pdb_symbols(rebuilt, target.pdb)
    locations = defaultdict(set)
    for address, symbols in publics.items():
        for symbol in symbols:
            locations[symbol].add(address)
    vftable = next(
        (
            comparison._db.get(ImageId.ORIG, address, exact=True)
            for address, row in rows.items()
            if row["type"] == "vtable" and row["symbol"] == "??_7type_info@@6B@"
        ),
        None,
    )
    if vftable is None or not vftable.matched:
        return list(rows.values())
    used = {row["symbol"] for row in rows.values() if row["symbol"]}
    sections = list(data_sections(original))
    count = 0
    for symbol, destinations in locations.items():
        if (
            not symbol.startswith(("??_R0?AV", "??_R0?AU"))
            or not symbol.endswith("@@@8")
            or len(destinations) != 1
            or symbol in used
        ):
            continue
        (destination,) = destinations
        payload = ("." + symbol[5:-2]).encode("ascii") + b"\0"
        if not rtti_type_descriptor(
            rebuilt, rebuilt_fixups, destination, vftable.recomp_addr, payload
        ):
            continue
        previous = comparison._db.get(ImageId.RECOMP, destination, exact=True)
        if previous is not None and previous.matched:
            continue
        candidates = []
        for base, data in sections:
            position = data.find(payload)
            while position >= 0:
                address = base + position - 8
                if rtti_type_descriptor(
                    original, original_fixups, address, vftable.orig_addr, payload
                ):
                    candidates.append(address)
                position = data.find(payload, position + 1)
        if len(candidates) != 1:
            continue
        (address,) = candidates
        previous = comparison._db.get(ImageId.ORIG, address, exact=True)
        if address in rows or previous is not None and previous.matched:
            continue
        rows[address] = {
            "address": f"0x{address:x}",
            "type": "global",
            "size": 8 + len(payload),
            "name": demangle(symbol) or symbol,
            "symbol": symbol,
            "evidence": "unique complete decorated RTTI type and mapped type_info vftable",
        }
        count += 1
    print(f"{module}: {count} complete RTTI descriptors paired", flush=True)
    return [rows[address] for address in sorted(rows)]


def merge_map_delta(base, current, candidate):
    """Apply only the candidate's edits, failing if either edit changed its base."""
    result = current.copy()
    for address in sorted(base.keys() | candidate.keys()):
        previous, proposed = base.get(address), candidate.get(address)
        if previous == proposed:
            continue
        present = current.get(address)
        if present != previous and present != proposed:
            raise ValueError(f"Conflicting target map edits at 0x{address:x}")
        if proposed is None:
            result.pop(address, None)
        else:
            result[address] = proposed
    return [result[address] for address in sorted(result)]


def main():
    from .project import targets

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("module", choices=targets())
    parser.add_argument(
        "--no-exact", action="store_true", help="Only exports, RTTI and reviewed seeds"
    )
    passes = parser.add_mutually_exclusive_group()
    passes.add_argument("--extend", type=Path, help="Extend an existing target map")
    passes.add_argument("--exceptions", type=Path, help="Pair EH labels and metadata")
    passes.add_argument(
        "--merge", type=Path, help="Merge the candidate's edits into a current map"
    )
    parser.add_argument(
        "--base-map", type=Path, help="Captured candidate base for --merge"
    )
    parser.add_argument("--current-map", type=Path, help="Current map for --merge")
    passes.add_argument(
        "--wide-literals",
        type=Path,
        help="Pair complete UTF-16 literals from matched operands",
    )
    passes.add_argument(
        "--rtti-types",
        type=Path,
        help="Pair independently recognized RTTI type descriptors",
    )
    passes.add_argument(
        "--rtti-vtables",
        type=Path,
        help="Pair unique RTTI class/base tables with equal slot counts",
    )
    passes.add_argument(
        "--verified-bodies",
        type=Path,
        help="Add independently bounded, relocation-exact functions",
    )
    passes.add_argument(
        "--references",
        type=Path,
        help="Pair targets of matching operands from independently verified callers",
    )
    passes.add_argument(
        "--split-aliases",
        type=Path,
        help="Verify alternative PDB aliases after an ICF split",
    )
    passes.add_argument(
        "--rebind-stale-aliases",
        type=Path,
        help="Recover verified original bindings of folded PDB procedures",
    )
    passes.add_argument(
        "--source-exports",
        type=Path,
        metavar="NATIVE_BUILD_TREE",
        help="Print named export candidates from a recovery project native build",
    )
    parser.add_argument("--export-format", choices=("def", "map"))
    parser.add_argument(
        "--previous-build", type=Path, help="Earlier build tree for --split-aliases"
    )
    parser.add_argument(
        "--rebuilt-tree",
        type=Path,
        help="Current alternate build tree for --split-aliases",
    )
    parser.add_argument(
        "--ida-db",
        type=Path,
        help="Original IDA database for --verified-bodies, --references or --rebind-stale-aliases",
    )
    parser.add_argument(
        "--output",
        type=Path,
        help="Explicit destination; inspect before replacing target maps",
    )
    args = parser.parse_args()
    if args.source_exports:
        if not targets()[args.module].recovery or args.output:
            parser.error("--source-exports prints to stdout for recovery projects")
    elif not args.output or args.export_format:
        parser.error(
            "--output is required for map passes; --export-format needs --source-exports"
        )
    elif targets()[args.module].recovery and (
        args.extend
        or not any(
            (
                args.merge,
                args.exceptions,
                args.wide_literals,
                args.rtti_types,
                args.rtti_vtables,
                args.verified_bodies,
                args.references,
                args.rebind_stale_aliases,
                args.split_aliases,
            )
        )
    ):
        parser.error("Bootstrapping and --extend are available for Client and Server")
    if bool(
        args.verified_bodies or args.references or args.rebind_stale_aliases
    ) != bool(args.ida_db):
        parser.error(
            "--ida-db is required with --verified-bodies, --references or --rebind-stale-aliases"
        )
    if bool(args.split_aliases) != bool(args.previous_build) or (
        args.rebuilt_tree is not None and not args.split_aliases
    ):
        parser.error(
            "--split-aliases requires --previous-build and optionally --rebuilt-tree"
        )
    if any(
        bool(value) != bool(args.merge) for value in (args.base_map, args.current_map)
    ):
        parser.error("--merge requires both --base-map and --current-map")
    if args.source_exports:
        from .compare_functions import read_target_map

        target = targets()[args.module]
        try:
            candidates = source_exports(target, args.source_exports)
        except ValueError as error:
            parser.error(str(error))
        if args.export_format == "def":
            ordinals = Counter(entry.ordinal for entry, _, _ in candidates)
            shared = [str(ordinal) for ordinal, count in ordinals.items() if count > 1]
            if shared:
                parser.error(
                    f"Multiple candidate names share shipped ordinals {', '.join(shared)}"
                )
            for entry, symbol, _ in candidates:
                definition = (
                    entry.name if entry.name == symbol else f"{entry.name}={symbol}"
                )
                print(f"   {definition} @{entry.ordinal}")
            return
        rows = source_export_rows(candidates, read_target_map(target.map))
        write_target_map(sys.stdout, rows)
        return
    if args.merge:
        from .compare_functions import read_target_map

        rows = merge_map_delta(
            *(read_target_map(p) for p in (args.base_map, args.current_map, args.merge))
        )
    elif args.exceptions:
        rows = pair_exceptions(args.module, args.exceptions)
    elif args.wide_literals:
        rows = pair_wide_literals(args.module, args.wide_literals)
    elif args.rtti_types:
        rows = pair_rtti_types(args.module, args.rtti_types)
    elif args.rtti_vtables:
        rows = pair_rtti_vtables(args.module, args.rtti_vtables)
    elif args.verified_bodies:
        rows = pair_verified_bodies(args.module, args.verified_bodies, args.ida_db)
    elif args.references:
        rows = pair_verified_bodies(
            args.module, args.references, args.ida_db, references=True
        )
    elif args.rebind_stale_aliases:
        rows = rebind_stale_aliases(args.module, args.rebind_stale_aliases, args.ida_db)
    elif args.split_aliases:
        rows = pair_split_aliases(
            args.module,
            args.split_aliases,
            args.previous_build,
            output=args.rebuilt_tree,
        )
    elif args.extend:
        rows = extend(args.module, args.extend)
    else:
        rows = bootstrap(args.module, exact=not args.no_exact)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with args.output.open("w", newline="") as stream:
        write_target_map(stream, rows)


def write_target_map(stream, rows):
    writer = csv.DictWriter(
        stream,
        fieldnames=["address", "type", "size", "name", "symbol", "evidence"],
        escapechar="\\",
        doublequote=False,
        lineterminator="\n",
    )
    writer.writeheader()
    writer.writerows(rows)


if __name__ == "__main__":
    main()
