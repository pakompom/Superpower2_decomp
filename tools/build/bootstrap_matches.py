"""Instruction-body search used to seed original-address function mappings."""

from __future__ import annotations

import json
import struct
import subprocess
from bisect import bisect_left, bisect_right
from collections import Counter, defaultdict, deque
from dataclasses import dataclass
from pathlib import Path

from capstone import CS_ARCH_X86, CS_GRP_CALL, CS_GRP_JUMP, CS_GRP_RET, CS_MODE_32, Cs
from capstone.x86 import X86_OP_IMM, X86_OP_MEM, X86_OP_REG

from .pdb import OUTPUT as PDB_INDEX
from .pdb import build as build_pdb_index
from .pe import PeImage

CLEANUP_TAIL_NOTE = "EH cleanup tail; "
DELETING_DTOR_TAIL_NOTE = "Deleting destructor tail; "


@dataclass
class Function:
    address: int
    name: str
    heads: list[tuple[int, int]]
    source: str = ""
    module: str = ""
    library: str = ""


@dataclass
class Fingerprint:
    function: Function
    raw: bytes
    relocated: bytes
    external_normalized: bytes
    normalized: bytes
    masks: bytes
    lengths: tuple[int, ...]
    addresses: tuple[int, ...]
    internal_targets: tuple[tuple[int, int], ...]
    assembly: list[str]

    @property
    def key(self) -> tuple:
        return self.lengths, self.normalized, self.masks, self.internal_targets


def relocations(image: PeImage) -> set[int]:
    rva, size = image.data_directory(5)
    result = set()
    data = image.read_file_rva(rva, size) if rva and size else b""
    offset = 0
    while offset + 8 <= len(data):
        page, block_size = struct.unpack_from("<II", data, offset)
        if block_size < 8 or offset + block_size > len(data):
            raise ValueError("Invalid PE relocation block")
        for position in range(offset + 8, offset + block_size, 2):
            entry = struct.unpack_from("<H", data, position)[0]
            kind = entry >> 12
            if kind == 3:  # IMAGE_REL_BASED_HIGHLOW
                result.add(image.image_base + page + (entry & 0xFFF))
            elif kind != 0:
                raise ValueError(f"Unsupported PE32 relocation type {kind}")
        offset += block_size
    return result


def pdb_functions(pdb: Path, image: PeImage) -> list[Function]:
    if (
        not PDB_INDEX.exists()
        or PDB_INDEX.stat().st_mtime
        < (Path(__file__).parent / "native_pdb_index.cpp").stat().st_mtime
    ):
        build_pdb_index()
    index = json.loads(
        subprocess.check_output([str(PDB_INDEX), "--no-types", str(pdb)], text=True)
    )
    debug_rva, debug_size = image.data_directory(6)
    identities = []
    for offset in range(0, debug_size, 28):
        record = struct.unpack("<IIHHIIII", image.read_file_rva(debug_rva + offset, 28))
        if record[4] == 2 and record[5] >= 24:
            payload = image.data[record[7] : record[7] + record[5]]
            if payload[:4] == b"RSDS":
                identities.append(
                    (payload[4:20], struct.unpack_from("<I", payload, 20)[0])
                )
    if (bytes(index["guid_bytes"]), index["age"]) not in identities:
        raise ValueError("Rebuilt DLL and PDB do not have matching RSDS GUID/age")

    def address(section: int, offset: int) -> int:
        return image.image_base + image.sections[section - 1].virtual_address + offset

    lines = defaultdict(set)
    for group in index["lines"]:
        for _line, offset in group["pairs"]:
            lines[address(group["section"], offset)].add(group["file"])
    line_addresses = sorted(lines)
    modules = {row["id"]: row for row in index["modules"]}
    contributions = sorted(
        (address(row["section"], row["offset"]), row["size"], row["module"])
        for row in index["section_contributions"]
        if 1 <= row["section"] <= len(image.sections)
    )
    contribution_addresses = [row[0] for row in contributions]
    decoder = Cs(CS_ARCH_X86, CS_MODE_32)
    functions = {}
    for row in index["functions"]:
        if not 1 <= row["section"] <= len(image.sections) or row["size"] <= 0:
            continue
        start = address(row["section"], row["offset"])
        end = start + row["size"]
        section = image.sections[row["section"] - 1]
        if (
            not section.characteristics & 0x20000000
            or end > image.image_base + section.virtual_address + section.raw_size
        ):
            continue
        data = image.read_va(start, row["size"])
        instructions = list(decoder.disasm(data, start))
        if sum(insn.size for insn in instructions) != len(data):
            continue
        position = bisect_left(line_addresses, start)
        source = ""
        if position < len(line_addresses) and line_addresses[position] < end:
            source = " | ".join(sorted(lines[line_addresses[position]]))
        position = bisect_left(contribution_addresses, start + 1) - 1
        module = {}
        if position >= 0:
            base, size, module_id = contributions[position]
            if base <= start < base + size:
                module = modules.get(module_id, {})
        function = Function(
            start,
            row["name"],
            [(insn.address, insn.size) for insn in instructions],
            source,
            module.get("obj", ""),
            module.get("lib") or "",
        )
        # ICF aliases occupy one actual function body. Prefer a source-backed
        # non-template name when the PDB records several names at that address.
        previous = functions.get(start)
        if previous is None or ("<" in previous.name and "<" not in function.name):
            functions[start] = function
    return list(functions.values())


def is_padding(insn) -> bool:
    if insn.mnemonic == "nop":
        return True
    operands = insn.operands
    if len(operands) != 2 or operands[0].type != X86_OP_REG:
        return False
    if insn.mnemonic in {"mov", "xchg"} and operands[1].type == X86_OP_REG:
        return operands[0].reg == operands[1].reg
    if insn.mnemonic == "lea" and operands[1].type == X86_OP_MEM:
        memory = operands[1].mem
        return memory.base == operands[0].reg and memory.index == 0 and memory.disp == 0
    return False


def instruction_mask(insn, fixups: set[int]) -> bytearray | None:
    mask = bytearray(insn.size)
    for position in range(insn.address - 3, insn.address + insn.size):
        if position not in fixups:
            continue
        if not insn.address <= position <= insn.address + insn.size - 4:
            return None
        mask[position - insn.address : position - insn.address + 4] = b"\1" * 4
    return mask


def direct_control(insn) -> bool:
    return (
        (insn.group(CS_GRP_CALL) or insn.group(CS_GRP_JUMP))
        and bool(insn.operands)
        and insn.operands[0].type == X86_OP_IMM
    )


def fingerprint(
    image: PeImage, function: Function, fixups: set[int]
) -> Fingerprint | None:
    decoder = Cs(CS_ARCH_X86, CS_MODE_32)
    decoder.detail = True
    instructions = []
    for address, size in function.heads:
        data = image.read_va(address, size)
        decoded = list(decoder.disasm(data, address, count=1))
        if len(decoded) != 1 or decoded[0].size != size:
            return None
        instructions.append(decoded[0])
    retained = [insn for insn in instructions if not is_padding(insn)]
    if not retained:
        return None
    ordinals = {insn.address: index for index, insn in enumerate(retained)}
    # A jump to an alignment instruction reaches its following real instruction.
    # INT3 is retained as a real trap instruction, including when it is a target.
    next_ordinal = None
    for insn in reversed(instructions):
        if not is_padding(insn):
            next_ordinal = ordinals[insn.address]
        elif next_ordinal is not None:
            ordinals[insn.address] = next_ordinal
    lower = function.heads[0][0]
    upper = function.heads[-1][0] + function.heads[-1][1]
    raw, relocated, external, normalized, masks = (bytearray() for _ in range(5))
    lengths, assembly, internal_targets = [], [], []
    for insn in retained:
        address, size, data = insn.address, insn.size, insn.bytes
        mask = instruction_mask(insn, fixups)
        if mask is None:
            return None
        relocated.extend(byte if not marker else 0 for byte, marker in zip(data, mask))
        internal = False
        if direct_control(insn):
            target = insn.operands[0].imm
            internal = lower <= target < upper
            if internal:
                if target not in ordinals:
                    return None  # Not an instruction boundary.
                internal_targets.append((len(lengths), ordinals[target]))
            else:
                mask[insn.imm_offset : insn.imm_offset + insn.imm_size] = (
                    b"\2" * insn.imm_size
                )
        external.extend(byte if not marker else 0 for byte, marker in zip(data, mask))
        if internal:
            mask[insn.imm_offset : insn.imm_offset + insn.imm_size] = (
                b"\3" * insn.imm_size
            )
        raw.extend(data)
        normalized.extend(byte if not marker else 0 for byte, marker in zip(data, mask))
        masks.extend(mask)
        lengths.append(size)
        assembly.append(
            f"{address:08x}: {data.hex(' '):<30} {insn.mnemonic} {insn.op_str}"
        )
    if not lengths:
        return None
    return Fingerprint(
        function,
        bytes(raw),
        bytes(relocated),
        bytes(external),
        bytes(normalized),
        bytes(masks),
        tuple(lengths),
        tuple(insn.address for insn in retained),
        tuple(internal_targets),
        assembly,
    )


def executable_data(image: PeImage):
    for section in image.sections:
        if section.characteristics & 0x20000000:
            data = image.data[
                section.raw_offset : section.raw_offset + section.raw_size
            ]
            yield image.image_base + section.virtual_address, data


def anchor(image: PeImage, value: Fingerprint) -> tuple[int, bytes] | None:
    """Choose a stable contiguous byte run near the rebuilt entry point.

    Prefer the initial basic block, which has no internal alignment. A short
    initial block uses the first 128 bytes instead. Changed padding before an
    anchor can cause conservative misses; every found body is fully checked.
    """
    decoder = Cs(CS_ARCH_X86, CS_MODE_32)
    decoder.detail = True
    best = (0, b"")
    for initial_block in (True, False):
        run, run_start, previous, position = bytearray(), 0, None, 0
        for address, size in value.function.heads:
            if address - value.function.address >= 128:
                break
            insn = next(decoder.disasm(image.read_va(address, size), address))
            if is_padding(insn):
                run.clear()
                previous = None
                continue
            mask = value.masks[position : position + size]
            position += size
            for offset, (byte, marker) in enumerate(zip(insn.bytes, mask)):
                location = address + offset
                if marker or previous != location - 1:
                    run.clear()
                if not marker:
                    if not run:
                        run_start = location - value.function.address
                    run.append(byte)
                    if len(run) > len(best[1]):
                        best = run_start, bytes(run)
                previous = location
            if initial_block and (
                insn.group(CS_GRP_CALL)
                or insn.group(CS_GRP_JUMP)
                or insn.group(CS_GRP_RET)
            ):
                break
        if len(best[1]) >= 4:
            return best
    return best if len(best[1]) >= 3 else None


def decode_candidate(
    image: PeImage,
    start: int,
    expected: Fingerprint,
    fixups: set[int],
    *,
    check_prefix: bool = True,
) -> Fingerprint | None:
    section = image.section_for_rva(start - image.image_base)
    if section is None or not section.characteristics & 0x20000000:
        return None
    available = image.image_base + section.virtual_address + section.raw_size - start
    if available <= 0:
        return None
    size = min(available, len(expected.lengths) * 15 + 512)
    decoder = Cs(CS_ARCH_X86, CS_MODE_32)
    decoder.detail = True
    heads, count, position = [], 0, 0
    data = image.read_va(start, size)
    for insn in decoder.disasm(data, start):
        heads.append((insn.address, insn.size))
        if is_padding(insn):
            continue
        if check_prefix:
            if insn.size != expected.lengths[count]:
                return None
            mask = instruction_mask(insn, fixups)
            if mask is None:
                return None
            if direct_control(insn):
                mask[insn.imm_offset : insn.imm_offset + insn.imm_size] = (
                    b"\2" * insn.imm_size
                )
            comparison_mask = bytes(
                2 if marker == 3 else marker
                for marker in expected.masks[position : position + insn.size]
            )
            normalized = bytes(
                byte if not marker else 0 for byte, marker in zip(insn.bytes, mask)
            )
            if (
                bytes(mask) != comparison_mask
                or normalized != expected.normalized[position : position + insn.size]
            ):
                return None
        position += insn.size
        count += 1
        if count == len(expected.lengths):
            result = fingerprint(
                image, Function(start, f"candidate_{start:08x}", heads), fixups
            )
            if result is not None:
                # Several starts within leading alignment describe one body.
                result.function.address = next(
                    address
                    for address, size in heads
                    if not is_padding(
                        next(decoder.disasm(image.read_va(address, size), address))
                    )
                )
            return result
    return None


def scan_candidates(
    original: PeImage, rebuilt: PeImage, value: Fingerprint, fixups: set[int]
) -> list[Fingerprint]:
    pattern = anchor(rebuilt, value)
    if pattern is None:
        return []
    anchor_offset, needle = pattern
    found = {}
    for base, data in executable_data(original):
        position = data.find(needle)
        while position >= 0:
            start = base + position - anchor_offset
            if start >= base:
                candidate = decode_candidate(original, start, value, fixups)
                if candidate is not None and candidate.key == value.key:
                    found[candidate.function.address] = candidate
            position = data.find(needle, position + 1)
    return list(found.values())


def verified_body_pairs(comparison, entries, publics, functions, occupied):
    """Pair unique full bodies whose absolute and relative references also agree."""
    from reccmp.compare.db import ReccmpMatch
    from reccmp.types import EntityType, ImageId

    from .object_match import PeFunctionReader

    database = comparison._db
    readers = (
        PeFunctionReader(database, comparison.orig_bin, ImageId.ORIG),
        PeFunctionReader(database, comparison.recomp_bin, ImageId.RECOMP),
    )
    exceptions = ExceptionGraphReader(database, readers)
    for reader in readers:
        reader.exceptions = exceptions
    decoder = Cs(CS_ARCH_X86, CS_MODE_32)
    keys = (defaultdict(set), defaultdict(set))
    for side, procedures in enumerate(
        (
            entries,
            (
                (address, row["size"], "")
                for address, rows in functions.items()
                for row in rows
            ),
        )
    ):
        reader = readers[side]
        fixups = set(reader.fixups)
        for address, size, name in procedures:
            if size < 30:
                continue
            rva = address - reader.pe.image_base
            section = reader.pe.section_for_rva(rva)
            if (
                section is None
                or not section.characteristics & 0x20000000
                or rva + size > section.virtual_address + section.raw_size
            ):
                continue
            data = reader.pe.read_va(address, size)
            instructions = [
                (start, width)
                for start, width, _, _ in decoder.disasm_lite(data, address)
            ]
            if not instructions or sum(width for _, width in instructions) != size:
                continue
            value = fingerprint(reader.pe, Function(address, "", instructions), fixups)
            if value is not None and len(value.lengths) >= 8:
                keys[side][value.key].add((address, size, name))

    locations = defaultdict(set)
    for address, names in publics.items():
        for name in names:
            locations[name].add(address)

    pending = []
    for key, left in keys[0].items():
        right = keys[1].get(key, ())
        if len(left) != 1 or len(right) != 1:
            continue
        ((original, original_size, original_name),) = left
        ((rebuilt, rebuilt_size, _),) = right
        previous = database.get(ImageId.ORIG, original, exact=True)
        entity = database.get(ImageId.RECOMP, rebuilt, exact=True)
        if (
            original in occupied
            or previous is not None
            and previous.matched
            or entity is None
            or entity.matched
            or entity.entity_type != EntityType.FUNCTION
            or entity.size(ImageId.RECOMP) != rebuilt_size
        ):
            continue
        aliases = {
            name.removeprefix("__sp2_native_")
            for name in publics[rebuilt]
            if len(locations[name]) == 1 and not name.startswith("@ILT+")
        }
        if original_name in aliases:
            symbol = original_name
        elif len(aliases) == 1:
            symbol = next(iter(aliases))
        else:
            continue
        if locations[symbol] != {rebuilt}:
            continue
        pending.append(
            ReccmpMatch(
                original,
                rebuilt,
                {
                    "type": EntityType.FUNCTION,
                    "symbol": symbol,
                    "orig_size": original_size,
                    "recomp_size": rebuilt_size,
                },
            )
        )

    # Different public aliases or procedure records can refer to the same entry.
    sources = Counter(match.orig_addr for match in pending)
    destinations = Counter(match.recomp_addr for match in pending)
    pending = [
        match
        for match in pending
        if sources[match.orig_addr] == destinations[match.recomp_addr] == 1
    ]
    accepted = []
    while pending:
        new, unresolved = [], []
        for match in pending:
            left, right = (reader.read(match) for reader in readers)
            if left.is_exact(right):
                new.append(match)
            elif left.unresolved_relocations or right.unresolved_relocations:
                unresolved.append(match)
        if not new:
            break
        with database.batch() as batch:
            for match in new:
                batch.set(
                    ImageId.ORIG,
                    match.orig_addr,
                    type=EntityType.FUNCTION,
                    size=match.size(ImageId.ORIG),
                    symbol=match.get("symbol"),
                )
                batch.match(match.orig_addr, match.recomp_addr)
        accepted.extend(new)
        pending = unresolved
    return accepted


def same_relocation_layout(left, right):
    if left.normalized_data != right.normalized_data or len(left.relocations) != len(
        right.relocations
    ):
        return False
    reloc_offsets = {record[0] for record in left.relocations}
    if (
        set(left.unresolved_relocations) | set(right.unresolved_relocations)
    ) - reloc_offsets:
        return False
    return all(a[:3] == b[:3] for a, b in zip(left.relocations, right.relocations))


def matching_reference_targets(readers, match, left, right):
    """Return unresolved target pairs from corresponding operands in a full body."""
    if not same_relocation_layout(left, right):
        return ()
    missing = []
    for a, b in zip(left.relocations, right.relocations):
        if a[3] is None or b[3] is None:
            missing.append(a[:3])
        elif a[3] != b[3]:
            return ()
    targets = []
    for offset, width, kind in missing:
        targets.append((*operand_targets(readers, match, offset, width, kind), offset))
    return targets


def operand_targets(readers, match, offset, width, kind):
    for reader in readers:
        address = match.addr(reader.side) + offset
        value = reader.image.read(address, width)
        relative = kind == "relative"
        target = int.from_bytes(value, "little", signed=relative)
        yield address + width + target if relative else target


def immutable_payload(reader, address, size, *, fixups=()):
    rva = address - reader.pe.image_base
    section = reader.pe.section_for_rva(rva)
    if (
        size <= 0
        or section is None
        or section.characteristics & 0xA0000000
        or rva + size > section.virtual_address + section.raw_size
        or tuple(reader.fixups_in(address - 3, address + size)) != fixups
    ):
        return None
    return reader.pe.read_rva(rva, size)


def immutable_wide_literal(reader, address, size):
    if address % 2 or size < 4 or size % 2:
        return None
    value = immutable_payload(reader, address, size)
    if value is None:
        return None
    if value[-2:] != b"\0\0" or any(
        value[i : i + 2] == b"\0\0" for i in range(0, size - 2, 2)
    ):
        return None
    try:
        value[:-2].decode("utf-16-le")
    except UnicodeDecodeError:
        return None
    return value


def wide_literal_pairs(comparison, publics, rows):
    """Recover complete UTF-16 literals from independently paired operands."""
    from reccmp.types import EntityType, ImageId

    from .object_match import PeFunctionReader

    database = comparison._db
    readers = tuple(
        PeFunctionReader(database, image, side)
        for side, image in zip(ImageId, (comparison.orig_bin, comparison.recomp_bin))
    )
    original, rebuilt = readers
    exceptions = ExceptionGraphReader(database, readers)
    for reader in readers:
        reader.exceptions = exceptions
    locations = Counter(name for names in publics.values() for name in names)
    anchors = defaultdict(set)
    proposals = {}
    for parent in database.get_functions():
        if parent.orig_addr not in rows or not all(
            parent.size(side) for side in ImageId
        ):
            continue
        left, right = (reader.read(parent) for reader in readers)
        if not same_relocation_layout(left, right):
            continue
        for (offset, width, kind, before), (_, _, _, after) in zip(
            left.relocations, right.relocations
        ):
            if (
                width != 4
                or kind != "absolute"
                or not after
                or after[:2] != ("literal", EntityType.WIDECHAR)
                or after[3]
                or before is not None
                and (
                    before[:2] != ("literal", EntityType.STRING)
                    or len(before[2]) != 2
                    or before[3]
                )
            ):
                continue
            source = int.from_bytes(
                original.image.read(parent.orig_addr + offset, 4), "little"
            )
            destination = int.from_bytes(
                rebuilt.image.read(parent.recomp_addr + offset, 4), "little"
            )
            if source in rows:
                continue
            a = database.get(ImageId.ORIG, source, exact=True)
            b = database.get(ImageId.RECOMP, destination, exact=True)
            if (a is not None and a.matched) or b is None or b.matched:
                continue
            names = [
                name
                for name in publics.get(destination, ())
                if name.startswith("??_C@_1") and locations[name] == 1
            ]
            if len(names) != 1:
                continue
            size = len(after[2])
            value = immutable_wide_literal(original, source, size)
            if (
                value is None
                or value != after[2]
                or value != immutable_wide_literal(rebuilt, destination, size)
            ):
                continue
            pair = source, destination
            proposals[pair] = size, value[:-2].decode("utf-16-le"), names[0]
            anchors[pair].add((parent.orig_addr, offset))

    sources = Counter(source for source, _ in proposals)
    destinations = Counter(destination for _, destination in proposals)
    for (source, destination), (size, name, symbol) in proposals.items():
        sites = anchors[source, destination]
        if (
            sources[source] != 1
            or destinations[destination] != 1
            or (size == 4 and len({parent for parent, _ in sites}) < 2)
        ):
            continue
        parent, offset = min(sites)
        yield {
            "address": f"0x{source:x}",
            "type": "widechar",
            "size": size,
            "name": repr(name),
            "symbol": symbol,
            "evidence": f"complete immutable UTF-16 literal; matched operand 0x{offset:x} in 0x{parent:x}",
        }


def afx_message_map(reader, address):
    """Read an x86 AFX_MSGMAP with a paired base getter and paired callbacks."""
    from reccmp.types import EntityType

    def function(pointer):
        target = reader.db.get(reader.side, pointer, exact=True)
        if target and target.matched and target.entity_type == EntityType.FUNCTION:
            return target.orig_addr
        return None

    header = immutable_payload(reader, address, 8, fixups=(address, address + 4))
    if not header or address % 4:
        return None
    base, entry = struct.unpack("<II", header)
    getter = function(base)
    if getter is None or entry % 4:
        return None
    handlers = []
    while True:
        # AFX_MSGMAP_ENTRY has five fixed fields and a member function pointer.
        if immutable_payload(reader, entry, 24) == bytes(24):
            return (getter, tuple(handlers)) if handlers else None
        record = immutable_payload(reader, entry, 24, fixups=(entry + 20,))
        if not record:
            return None
        callback = function(int.from_bytes(record[20:], "little"))
        if callback is None:
            return None
        handlers.append((record[:20], callback))
        entry += 24


def apply_caller_owned_data(comparison, rows):
    """Bind reviewed constants, MFC message maps and array base addends."""
    from reccmp.types import EntityType, ImageId

    from .object_match import PeFunctionReader, stock_switch_slots

    constant, message_map = "caller-owned constant ", "caller-owned AFX_MSGMAP "
    selected = [
        (address, row)
        for address, row in rows.items()
        if row["type"] == "global" and row["evidence"].startswith((constant, message_map))
    ]
    if not selected:
        return
    db = comparison._db
    slots = stock_switch_slots(rows)
    readers = tuple(
        PeFunctionReader(db, image, side, switch_slots=slots)
        for side, image in zip(ImageId, (comparison.orig_bin, comparison.recomp_bin))
    )
    functions, proposals = {}, {}
    absolute_targets = None
    for address, row in selected:
        prefix = message_map if row["evidence"].startswith(message_map) else constant
        label, _, name = row["evidence"][len(prefix) :].partition(": ")
        location, _, addend_text = label.partition(" addend ")
        caller, operand = (int(value, 16) for value in location.split("+"))
        addend = int(addend_text, 0) if addend_text else 0
        if caller not in functions:
            parent = db.get(ImageId.ORIG, caller, exact=True)
            body = None
            if (
                parent is not None
                and parent.matched
                and all(parent.size(side) for side in ImageId)
            ):
                left, right = (reader.read(parent) for reader in readers)
                if same_relocation_layout(left, right):
                    body = left
            shape = {ref[:3] for ref in body.relocations} if body else set()
            functions[caller] = parent, shape, body
        parent, shape, body = functions[caller]
        if (operand, 4, "absolute") not in shape:
            continue
        if addend:
            start, end = next(
                (offset, offset + width)
                for offset, width in body.instructions
                if offset <= operand < offset + width
            )
            instruction = next(
                readers[0].decoder.disasm(
                    readers[0].image.read(caller + start, end - start), caller + start
                ),
                None,
            )
            if instruction is None or not any(
                item.type == X86_OP_MEM
                and not item.mem.base
                and item.mem.index
                and item.mem.scale == item.size == -addend
                and instruction.disp_offset == operand - start
                for item in instruction.operands
            ):
                continue
        targets = [
            int.from_bytes(
                reader.image.read(parent.addr(reader.side) + operand, 4), "little"
            )
            for reader in readers
        ]
        source, destination = (target - addend for target in targets)
        if source != address:
            continue
        original = db.get(ImageId.ORIG, source, exact=True)
        rebuilt = db.get(ImageId.RECOMP, destination, exact=True)
        size = int(row["size"], 0)
        if prefix == message_map:
            # /Gy permits the linker to discard GetThisMessageMap along with
            # the private PDB name of its static map. Verify the complete
            # dispatch table returned by the surviving virtual getter.
            if (
                size != 8
                or addend
                or operand != 1
                or body.size != 6
                or body.normalized_data[0] != 0xB8
                or body.normalized_data[-1] != 0xC3
                or not (parent.get("symbol") or "").startswith("?GetMessageMap@")
                or (original is not None and original.matched)
                or rebuilt is not None
            ):
                continue
            left, right = (afx_message_map(r, a) for r, a in zip(readers, targets))
            if left is not None and left == right:
                proposals[source] = destination, size, name, 0
            continue
        if (
            original is not None
            and original.matched
            or rebuilt is None
            or rebuilt.matched
            or rebuilt.entity_type != EntityType.DATA
            or rebuilt.name != name
            or rebuilt.size(ImageId.RECOMP) != size
        ):
            continue
        a, b = (
            immutable_payload(reader, target, size)
            for reader, target in zip(readers, (source, destination))
        )
        if a is None or a != b:
            continue
        if addend:
            if absolute_targets is None:
                absolute_targets = [
                    Counter(
                        int.from_bytes(reader.image.read(fixup, 4), "little")
                        for fixup in reader.fixups
                    )
                    for reader in readers
                ]
            # The displacement can land in the preceding read-only object.
            # Bind it only when the verified indexed operand is the sole
            # relocated use of the bytes before the array base.
            if any(
                db.get(reader.side, target, exact=True) is not None
                or reader.reference(target, parent.addr(reader.side), 0, -addend, True)[
                    0
                ]
                is not None
                or sum(counts[a] for a in range(target, target - addend)) != 1
                for reader, target, counts in zip(readers, targets, absolute_targets)
            ):
                continue
        proposals[source] = destination, size, name, addend

    def locations(source, destination, addend):
        return {
            (ImageId.ORIG, source),
            (ImageId.RECOMP, destination),
            (ImageId.ORIG, source + addend),
            (ImageId.RECOMP, destination + addend),
        }

    counts = Counter(
        location
        for source, (destination, _, _, addend) in proposals.items()
        for location in locations(source, destination, addend)
    )
    with db.batch() as batch:
        for source, (destination, size, name, addend) in proposals.items():
            if any(
                counts[location] != 1
                for location in locations(source, destination, addend)
            ):
                continue
            batch.set(ImageId.ORIG, source, type=EntityType.DATA, size=size, name=name)
            if rows[source]["evidence"].startswith(message_map):
                batch.set(ImageId.RECOMP, destination, type=EntityType.DATA, size=size, name=name)
            batch.match(source, destination)
            if addend:
                # MSVC can move a negative subscript adjustment into the
                # relocated displacement. The operand names a biased base
                # while the independently sized PDB object starts after it.
                for side, address in zip(ImageId, (source, destination)):
                    batch.set(
                        side,
                        address + addend,
                        type=EntityType.OFFSET,
                        name=f"{name}{addend:+d}",
                    )
                batch.match(source + addend, destination + addend)


class PairOverlay:
    def __init__(self, database, records):
        from reccmp.types import ImageId

        self.database = database
        records = tuple(records)
        self.records = tuple(
            {record.addr(side): record for record in records} for side in ImageId
        )

    def get(self, side, address, exact=False):
        if record := self.records[side].get(address):
            return record
        entity = self.database.get(side, address, exact=exact)
        if entity is None or entity.orig_addr not in self.records[0]:
            return entity
        record = self.records[0][entity.orig_addr]
        if side == 0:
            return record
        if record.recomp_addr == entity.recomp_addr:
            return entity
        # Rebinding an ICF split replaces the previous destination. Its old
        # address must not appear to be a second match of the original.
        return None

    def _overlay(self, entities):
        yield from self.records[0].values()
        for entity in entities:
            if (
                entity.orig_addr not in self.records[0]
                and entity.recomp_addr not in self.records[1]
            ):
                yield entity

    def get_all(self, *, include_array_elements=True):
        return self._overlay(self.database.get_all(include_array_elements=include_array_elements))

    def get_matches(self, *, include_array_elements=True):
        return self._overlay(self.database.get_matches(include_array_elements=include_array_elements))


def apply_cleanup_tail_pairs(comparison, rows, chunk_sizes):
    """Verify disjoint cleanup code against each build and bind its entry labels."""
    from reccmp.compare.db import ReccmpMatch
    from reccmp.types import EntityType, ImageId

    from .object_match import PeFunctionReader

    selected = {
        address: row
        for address, row in rows.items()
        if row["type"] == "label"
        and row["evidence"].startswith((CLEANUP_TAIL_NOTE, DELETING_DTOR_TAIL_NOTE))
    }
    if not selected:
        return []

    db = comparison._db
    names = {row["name"] for row in selected.values()}
    symbols = {
        address: proof.removeprefix("PDB symbol ").partition(";")[0]
        for address, row in selected.items()
        if (proof := row["evidence"].partition("; ")[2]).startswith("PDB symbol ")
    }
    wanted = set(symbols.values())
    procedures, aliases = defaultdict(list), defaultdict(list)
    for entity in db.all(ImageId.RECOMP, include_array_elements=False):
        if entity.entity_type != EntityType.FUNCTION:
            continue
        if entity.name in names:
            procedures[entity.name].append(entity)
        for symbol in wanted.intersection(
            {entity.get("symbol"), *entity.get("symbols", [])}
        ):
            aliases[symbol].append(entity)
    records = []
    for address, row in selected.items():
        size = int(row["size"], 0)
        if size <= 0 or chunk_sizes.get(address) != size:
            continue
        if address in symbols:
            rebuilt = aliases[symbols[address]]
        else:
            rebuilt = procedures[row["name"]]
        if address not in symbols and len(rebuilt) > 1:
            # A native SDK copy can share the typed name of its LTCG body.
            # The independent chunk extent can distinguish their code.
            rebuilt = [item for item in rebuilt if item.size(ImageId.RECOMP) == size]
        if len(rebuilt) != 1 or rebuilt[0].matched:
            continue
        previous = db.get(ImageId.ORIG, address, exact=True)
        if previous is not None and previous.matched:
            continue
        rebuilt_size = rebuilt[0].size(ImageId.RECOMP)
        if not rebuilt_size:
            continue
        records.append(
            ReccmpMatch(
                address,
                rebuilt[0].recomp_addr,
                {
                    "type": EntityType.LABEL,
                    "name": row["name"],
                    "orig_size": size,
                    "recomp_size": rebuilt_size,
                },
            )
        )
    counts = Counter(record.recomp_addr for record in records)
    records = [record for record in records if counts[record.recomp_addr] == 1]

    while records:
        overlay = PairOverlay(db, records)
        readers = (
            PeFunctionReader(overlay, comparison.orig_bin, ImageId.ORIG),
            PeFunctionReader(overlay, comparison.recomp_bin, ImageId.RECOMP),
        )
        verified = []
        for record in records:
            left, right = (reader.read(record) for reader in readers)
            if left.size == record.size(ImageId.ORIG) and left.is_exact(right):
                verified.append(record)
        if len(verified) == len(records):
            break
        records = verified

    with db.batch() as batch:
        for record in records:
            batch.set(
                ImageId.ORIG,
                record.orig_addr,
                size=record.size(ImageId.ORIG),
                name=record.name,
            )
            batch.match(record.orig_addr, record.recomp_addr)
    with db.batch() as batch:
        for record in records:
            batch.set(ImageId.ORIG, record.orig_addr, type=EntityType.LABEL)
    return [
        (record.orig_addr, record.orig_addr + record.size(ImageId.ORIG))
        for record in records
    ]


def split_alias_replacements(comparison, previous_publics, current_publics, rows):
    """Rebind an ICF split only with exact code and paired operand evidence."""
    from reccmp.compare.db import ReccmpMatch
    from reccmp.types import EntityType, ImageId

    from .object_match import PeFunctionReader

    database = comparison._db
    images = comparison.orig_bin, comparison.recomp_bin
    base_readers = tuple(
        PeFunctionReader(database, image, side) for side, image in zip(ImageId, images)
    )
    exceptions = ExceptionGraphReader(database, base_readers)
    for reader in base_readers:
        reader.exceptions = exceptions

    previous, current = (defaultdict(set) for _ in range(2))
    for publics, locations in (
        (previous_publics, previous),
        (current_publics, current),
    ):
        for address, aliases in publics.items():
            for alias in aliases:
                locations[alias].add(address)

    eligible = {}
    for original, row in rows.items():
        symbol = row["symbol"]
        if row["type"] != "function" or len(previous[symbol]) != 1:
            continue
        match = database.get(ImageId.ORIG, original, exact=True)
        if (
            match is None
            or not match.matched
            or not all(match.size(side) for side in ImageId)
        ):
            continue
        old_address = next(iter(previous[symbol]))
        alternatives = {}
        for name in previous_publics[old_address]:
            if (
                len(previous[name]) != 1
                or len(current[name]) != 1
                or name.startswith("__sp2_native_")
            ):
                continue
            address = next(iter(current[name]))
            entity = database.get(ImageId.RECOMP, address, exact=True)
            if (
                entity is not None
                and not entity.matched
                and entity.entity_type == EntityType.FUNCTION
                and entity.size(ImageId.RECOMP) == match.size(ImageId.ORIG)
            ):
                alternatives[address] = min(name, alternatives.get(address, name))
        if not alternatives or base_readers[0].read(match).is_exact(
            base_readers[1].read(match)
        ):
            continue
        for address, name in alternatives.items():
            record = ReccmpMatch(
                original,
                address,
                {
                    "type": EntityType.FUNCTION,
                    "symbol": name,
                    "orig_size": match.size(ImageId.ORIG),
                    "recomp_size": match.size(ImageId.ORIG),
                },
            )
            overlay = PairOverlay(database, [record])
            readers = tuple(
                PeFunctionReader(
                    overlay, image, side, pe=reader.pe, fixups=reader.fixups
                )
                for side, image, reader in zip(ImageId, images, base_readers)
            )
            if readers[0].read(record).is_exact(readers[1].read(record)):
                eligible[original, address] = name

    if not eligible:
        return {}

    anchors = defaultdict(set)

    def observe(parent, match, readers, left, right):
        for original, rebuilt, _ in matching_reference_targets(
            readers, match, left, right
        ):
            if (original, rebuilt) in eligible:
                anchors[original, rebuilt].add(parent.orig_addr)

    for match in database.get_functions():
        if match.orig_addr in rows and all(match.size(side) for side in ImageId):
            observe(
                match,
                match,
                base_readers,
                *(reader.read(match) for reader in base_readers),
            )
    exception_label_pairs(comparison, observe_code=observe)

    by_original = defaultdict(list)
    for pair, name in eligible.items():
        original, rebuilt = pair
        votes = len(anchors[pair])
        if votes:
            by_original[original].append((votes, rebuilt, name))
    result = {}
    occupied = Counter(
        address for proposals in by_original.values() for _, address, _ in proposals
    )
    for original, proposals in by_original.items():
        ordered = sorted(proposals, reverse=True)
        votes, address, name = ordered[0]
        if occupied[address] == 1 and (len(ordered) == 1 or votes > ordered[1][0]):
            result[original] = name, votes
    return result


def stale_alias_bindings(comparison, publics, original_extents, rows):
    """Find folded code whose current original binding has a different body."""
    from reccmp.compare.db import ReccmpMatch
    from reccmp.types import EntityType, ImageId

    from .object_match import PeFunctionReader

    db = comparison._db
    readers = tuple(
        PeFunctionReader(db, image, side)
        for side, image in zip(ImageId, (comparison.orig_bin, comparison.recomp_bin))
    )
    exceptions = ExceptionGraphReader(db, readers)
    for reader in readers:
        reader.exceptions = exceptions
    locations = Counter(name for aliases in publics.values() for name in set(aliases))
    candidates, anchors = {}, defaultdict(set)

    def observe(parent, caller, images, left, right):
        if parent.orig_addr not in rows or not same_relocation_layout(left, right):
            return
        for (offset, width, kind, before), (_, _, _, after) in zip(
            left.relocations, right.relocations
        ):
            if kind != "relative" or before == after and before is not None:
                continue
            source, destination = operand_targets(images, caller, offset, width, kind)
            if (
                source not in original_extents
                or len(set(publics.get(destination, ()))) < 2
            ):
                continue
            pair = source, destination
            anchors[pair].add(parent.orig_addr)
            candidates.setdefault(pair, db.get(ImageId.RECOMP, destination, exact=True))

    for parent in db.get_functions():
        if parent.orig_addr in rows and all(parent.size(side) for side in ImageId):
            observe(
                parent, parent, readers, *(reader.read(parent) for reader in readers)
            )
    if all(hasattr(reader.image, "filepath") for reader in readers):
        exception_label_pairs(comparison, observe_code=observe)

    replacements = []
    for (source, destination), existing in candidates.items():
        if (
            len(anchors[source, destination]) < 2
            or existing is None
            or not existing.matched
            or existing.orig_addr == source
            or existing.entity_type != EntityType.FUNCTION
            or not all(existing.size(side) for side in ImageId)
            or "co-located PDB public aliases"
            not in rows.get(existing.orig_addr, {}).get("evidence", "")
        ):
            continue
        original = db.get(ImageId.ORIG, source, exact=True)
        if original is not None and original.matched:
            continue
        symbol = existing.get("symbol")
        if symbol not in publics[destination] or locations[symbol] != 1:
            continue
        old, rebuilt = (reader.read(existing) for reader in readers)
        if same_relocation_layout(old, rebuilt):
            continue
        candidate = ReccmpMatch(
            source,
            destination,
            {
                "type": EntityType.FUNCTION,
                "symbol": symbol,
                "orig_size": original_extents[source],
                "recomp_size": existing.size(ImageId.RECOMP),
            },
        )
        left, right = (reader.read(candidate) for reader in readers)
        if left.is_exact(right):
            replacements.append(
                (candidate, existing.orig_addr, len(anchors[source, destination]))
            )

    sources = Counter(match.orig_addr for match, _, _ in replacements)
    destinations = Counter(match.recomp_addr for match, _, _ in replacements)
    return [
        (match, previous, callers)
        for match, previous, callers in replacements
        if sources[match.orig_addr] == destinations[match.recomp_addr] == 1
    ]


def anchored_reference_pairs(
    comparison, entries, data_sizes, publics, procedures, occupied, *, chunks=None
):
    """Prove unresolved references using fixed callers and independently bounded targets."""
    from reccmp.compare.db import ReccmpMatch
    from reccmp.types import EntityType, ImageId

    from .object_match import PeFunctionReader

    database = comparison._db
    original_entries = {address: (size, name) for address, size, name in entries}
    chunks = chunks or {}

    def readers_for(view):
        readers = (
            PeFunctionReader(view, comparison.orig_bin, ImageId.ORIG),
            PeFunctionReader(view, comparison.recomp_bin, ImageId.RECOMP),
        )
        exceptions = ExceptionGraphReader(view, readers)
        for reader in readers:
            reader.exceptions = exceptions
        return readers

    readers = readers_for(database)
    locations = defaultdict(set)
    for address, aliases in publics.items():
        for alias in aliases:
            locations[alias].add(address)
    data_names, procedure_names = Counter(), Counter()
    for entity in database.all(ImageId.RECOMP, include_array_elements=False):
        if entity.entity_type == EntityType.DATA and entity.name:
            data_names[entity.name] += 1
            if symbol := entity.get("symbol"):
                locations[symbol].add(entity.recomp_addr)
        elif entity.entity_type == EntityType.FUNCTION and entity.name:
            procedure_names[entity.name] += 1

    def candidate(left, right):
        if left in occupied:
            return None
        previous = database.get(ImageId.ORIG, left, exact=True)
        entity = database.get(ImageId.RECOMP, right, exact=True)
        if (
            entity is None
            or entity.matched
            or previous is not None
            and previous.matched
        ):
            return None
        kind, size = entity.entity_type, entity.size(ImageId.RECOMP)
        alias_count = 1
        if not size:
            return None
        if kind == EntityType.FUNCTION:
            origin = original_entries.get(left)
            if not any(row["size"] == size for row in procedures.get(right, ())):
                return None
            if origin is None:
                original_size = chunks.get(left)
                if not original_size or procedure_names[entity.name] != 1:
                    return None
                kind, symbol = EntityType.LABEL, ""
            else:
                original_size, original_name = origin
                if original_size < 4:
                    return None
                aliases = {
                    alias
                    for alias in publics.get(right, ())
                    if not alias.startswith("@ILT+") and locations[alias] == {right}
                }
                if original_name in aliases:
                    symbol = original_name
                elif "__sp2_native_" + original_name in aliases:
                    symbol = "__sp2_native_" + original_name
                elif len(aliases) == 1:
                    symbol = next(iter(aliases))
                elif len(aliases) > 1 and entity.get("symbol") in aliases:
                    symbol = entity.get("symbol")
                    alias_count = len(aliases)
                else:
                    return None
        elif kind == EntityType.DATA:
            original_size = data_sizes.get(left)
            if original_size != size or not entity.name:
                return None
            symbol = entity.get("symbol") or ""
            if locations[symbol] != {right}:
                if data_names[entity.name] != 1:
                    return None
                symbol = ""
            sections = [
                reader.pe.section_for_rva(address - reader.pe.image_base)
                for reader, address in zip(readers, (left, right))
            ]
            if any(
                section is None or section.characteristics & 0x20000000
                for section in sections
            ):
                return None
            if (sections[0].characteristics ^ sections[1].characteristics) & 0x80000000:
                return None
            for reader, address, section in zip(readers, (left, right), sections):
                if (
                    address + size
                    > reader.pe.image_base
                    + section.virtual_address
                    + max(section.raw_size, section.virtual_size)
                    or reader.fixups_in(address - 3, address + size)
                ):
                    return None
            if readers[0].pe.read_va(left, size) != readers[1].pe.read_va(right, size):
                return None
        else:
            return None
        return ReccmpMatch(
            left,
            right,
            {
                "type": kind,
                "name": entity.name,
                "symbol": symbol,
                "orig_size": original_size,
                "recomp_size": size,
                "alias_count": alias_count,
            },
        )

    roots = {
        (match.orig_addr, match.recomp_addr): match
        for match in database.get_functions()
        if match.orig_addr in occupied and all(match.size(side) for side in ImageId)
    }
    pending = deque(roots.values())
    incoming, candidates = defaultdict(set), {}
    forward, reverse = defaultdict(set), defaultdict(set)

    def observe(parent, owner, readers, left, right):
        if (parent.orig_addr, parent.recomp_addr) not in roots and parent is not owner:
            return
        for a, b, offset in matching_reference_targets(readers, owner, left, right):
            pair = a, b
            forward[a].add(b)
            reverse[b].add(a)
            incoming[pair].add(
                (parent.orig_addr, parent.recomp_addr, owner.orig_addr + offset)
            )
            if pair not in candidates:
                record = candidates[pair] = candidate(a, b)
                if record is not None and record.entity_type in (
                    EntityType.FUNCTION,
                    EntityType.LABEL,
                ):
                    pending.append(record)

    if all(
        hasattr(image, "filepath")
        for image in (comparison.orig_bin, comparison.recomp_bin)
    ):
        exception_label_pairs(comparison, observe_code=observe)
    while pending:
        owner = pending.popleft()
        left, right = (reader.read(owner) for reader in readers)
        observe(owner, owner, readers, left, right)

    candidates = {
        (a, b): record
        for (a, b), record in candidates.items()
        if record is not None and len(forward[a]) == len(reverse[b]) == 1
    }
    while candidates:
        # Remove proposals disconnected from fixed roots, including cycles reached
        # only through a candidate rejected during the preceding verification.
        reached = set(roots)
        support = {}
        while True:
            new = {}
            for pair, record in candidates.items():
                if pair in reached:
                    continue
                anchors = [
                    (a, offset) for a, b, offset in incoming[pair] if (a, b) in reached
                ]
                minimum = (
                    2
                    if record.entity_type in (EntityType.DATA, EntityType.LABEL)
                    or record.get("alias_count", 1) > 1
                    else 1
                )
                if len({a for a, _ in anchors}) >= minimum:
                    new[pair] = sorted(anchors)
            if not new:
                break
            reached.update(new)
            support.update(new)
        verified = readers_for(
            PairOverlay(database, (candidates[pair] for pair in support))
        )
        accepted = {
            pair: record
            for pair, record in candidates.items()
            if pair in support
            and (
                record.entity_type == EntityType.DATA
                or verified[0].read(record).is_exact(verified[1].read(record))
            )
        }
        if len(accepted) == len(candidates):
            return [(record, support[pair][0]) for pair, record in accepted.items()]
        candidates = accepted
    return []


def reference_candidates(
    original: PeImage,
    rebuilt: PeImage,
    pairs: list[tuple[int, int, int, int]],
) -> dict[tuple[int, int], set[tuple[int, int]]]:
    """Corresponding PE relocation operands in paired, identical code bodies."""
    images = original, rebuilt
    fixups = tuple(relocations(image) for image in images)
    decoder = Cs(CS_ARCH_X86, CS_MODE_32)
    proposals = defaultdict(set)
    reverse = defaultdict(set)
    evidence = defaultdict(set)
    for source, size, destination, rebuilt_size in pairs:
        values = []
        for side, (address, extent) in enumerate(
            ((source, size), (destination, rebuilt_size))
        ):
            instructions = list(
                decoder.disasm(images[side].read_va(address, extent), address)
            )
            if sum(instruction.size for instruction in instructions) != extent:
                break
            value = fingerprint(
                images[side],
                Function(address, "", [(i.address, i.size) for i in instructions]),
                fixups[side],
            )
            if value is None:
                break
            values.append(value)
        if len(values) != 2 or values[0].key != values[1].key:
            continue
        left = values[0]
        position = 0
        for ordinal, length in enumerate(left.lengths):
            mask = left.masks[position : position + length]
            offset = mask.find(b"\1\1\1\1")
            position += length
            if offset < 0:
                continue
            pointers = tuple(
                struct.unpack(
                    "<I", images[side].read_va(value.addresses[ordinal] + offset, 4)
                )[0]
                for side, value in enumerate(values)
            )
            sections = tuple(
                image.section_for_rva(address - image.image_base)
                for image, address in zip(images, pointers)
            )
            if any(
                section is None or section.characteristics & 0x20000000
                for section in sections
            ):
                continue
            a, b = pointers
            proposals[a].add(b)
            reverse[b].add(a)
            evidence[a, b].add((source, ordinal))
    return {
        (source, destination): anchors
        for (source, destination), anchors in evidence.items()
        if len(proposals[source]) == len(reverse[destination]) == 1
    }


def caught_class(reader, address):
    """Resolve a paired VC10 class descriptor and verify its current RTTI bytes."""
    from reccmp.types import EntityType

    from .target_map import rtti_type_descriptor

    descriptor = reader.db.get(reader.side, address, exact=True)
    if (
        descriptor is None
        or not descriptor.matched
        or descriptor.entity_type != EntityType.DATA
    ):
        return None
    symbol = descriptor.get("symbol") or ""
    if (
        not symbol.isascii()
        or not symbol.startswith(("??_R0?AV", "??_R0?AU"))
        or not symbol.endswith("@@@8")
    ):
        return None
    payload = ("." + symbol[5:-2]).encode("ascii") + b"\0"
    size = 8 + len(payload)
    if (
        descriptor.size(reader.side) != size
        or reader.pe.section_for_rva(address - reader.pe.image_base) is None
    ):
        return None
    fixups = reader.fixups_in(address - 3, address + size)
    if tuple(fixups) != (address,):
        return None
    vtable = int.from_bytes(reader.pe.read_va(address, 4), "little")
    owner = reader.db.get(reader.side, vtable, exact=True)
    if (
        owner is None
        or not owner.matched
        or owner.entity_type != EntityType.VTABLE
        or owner.get("symbol") != "??_7type_info@@6B@"
        or not rtti_type_descriptor(reader.pe, fixups, address, vtable, payload)
    ):
        return None
    return descriptor.orig_addr, owner.orig_addr


def catch_handler_layout(reader, info, parent):
    """Read VC10 x86 catch-all and const-reference handlers inside the parent."""
    from .target_map import original_extent

    header = info.header
    if not any(header[3:8]):
        return ()
    if (
        parent is None
        or len(header) != 9
        or header[0] != 0x19930522
        or any(header[5:8])
        or not 0 < header[3] <= len(info.unwinds)
        or tuple(reader.fixups_in(info.addr + 12, info.addr + 20)) != (info.addr + 16,)
    ):
        return None

    def read_table(address, count, stride, *pointers):
        size = count * stride
        rva = address - reader.pe.image_base
        section = reader.pe.section_for_rva(rva)
        if (
            address % 4
            or section is None
            or section.characteristics & 0xA0000000
            or rva + size > section.virtual_address + section.raw_size
            or tuple(reader.fixups_in(address - 3, address + size))
            != tuple(address + i + p for i in range(0, size, stride) for p in pointers)
        ):
            return None
        data = reader.pe.read_va(address, size)
        return data if len(data) == size else None

    table = read_table(header[4], header[3], 20, 16)
    if table is None:
        return None
    start, size = parent
    end = start + size
    boundaries = {
        address
        for address, _size, _mnemonic, _operands in reader.decoder.disasm_lite(
            reader.image.read(start, size), start
        )
    }
    layout = []
    for low, high, catch_high, count, handlers in struct.iter_unpack("<iiiII", table):
        if not 0 <= low <= high < catch_high < len(info.unwinds) or count != 1:
            return None
        typed = handlers + 4 in reader.fixups_in(handlers, handlers + 16)
        pointers = (4, 12) if typed else (12,)
        record = read_table(handlers, count, 16, *pointers)
        if record is None:
            return None
        flags, descriptor, frame_offset, code = struct.unpack("<IIiI", record)
        if code not in boundaries:
            return None
        if typed:
            if flags != 0x09 or frame_offset > 0 or frame_offset % 4:
                return None
            identity = caught_class(reader, descriptor)
            if identity is None:
                return None
            handler = (flags, identity, frame_offset)
        elif (flags, descriptor, frame_offset) == (0x40, 0, 0):
            handler = flags
        else:
            return None
        extent = original_extent(reader.pe, code, {end}).size
        if not extent or code + extent > end:
            return None
        # The complete parent comparison also verifies these contained bytes
        # and their operands. Keep both the catch entry and its proved extent.
        layout.append((low, high, catch_high, handler, code - start, extent))
    return tuple(layout)


def parent_catch_layout(reader, info, parent):
    """Use the same verified code bound for catch discovery and comparison."""
    return catch_handler_layout(
        reader, info, (parent.addr(reader.side), reader.read(parent).size)
    )


def exception_code_extent(reader, address, boundaries, declared_entries):
    from reccmp.types import EntityType

    from .target_map import original_extent

    position = bisect_right(boundaries, address)
    following = boundaries[position : position + 2]
    extent = original_extent(reader.pe, address, set(following[:1]))
    if extent.reason != "fallthrough into next entry" or len(following) != 2:
        return extent.size

    # Import discovery also records terminal jumps embedded in cleanup code.
    # Continue through that exact instruction, keeping every declared entry.
    suffix, end = following
    if (
        suffix in declared_entries
        or end not in declared_entries
        or end != suffix + 6
        or tuple(reader.fixups_in(suffix, end)) != (suffix + 2,)
    ):
        return 0
    thunk = reader.db.get(reader.side, suffix, exact=True)
    if thunk is None or thunk.entity_type != EntityType.IMPORT_THUNK:
        return 0
    code = reader.image.read(suffix, 6)
    if len(code) != 6 or code[:2] != b"\xff\x25":
        return 0
    target = reader.db.get(
        reader.side, struct.unpack_from("<I", code, 2)[0], exact=True
    )
    if target is None or target.entity_type != EntityType.IMPORT or not target.matched:
        return 0
    size = original_extent(reader.pe, address, {end}).size
    return size if address + size == end else 0


class ExceptionGraphReader:
    """Read current EH metadata and cleanup code for a comparison's fixed labels."""

    def __init__(self, db, readers):
        self.db = db
        self.readers = {reader.side: reader for reader in readers}
        self.tails = {}
        self.entries = {}
        self.declared_entries = {}
        self.graphs = {}
        self.code = {}
        self.active = set()

    def _prepare(self, side):
        from reccmp.analysis.funcinfo import find_eh_handlers
        from reccmp.types import EntityType

        if side in self.tails:
            return
        self.tails[side] = dict(find_eh_handlers(self.readers[side].image))
        declared = {
            unwind.action_addr
            for info in self.tails[side].values()
            for unwind in info.unwinds
            if unwind.action_addr
        }
        wrappers = mapped_eh_wrappers(self.readers[side], self.tails[side])
        self.declared_entries[side] = declared | self.tails[side].keys() | wrappers
        entries = set(self.declared_entries[side])
        entries.update(
            entity.addr(side)
            for entity in self.db.get_all()
            if entity.addr(side) is not None
            and entity.entity_type
            in (
                EntityType.FUNCTION,
                EntityType.LABEL,
                EntityType.THUNK,
                EntityType.IMPORT_THUNK,
            )
        )
        self.entries[side] = sorted(entries)

    def _body(self, side, entity, size=None):
        from reccmp.compare.db import ReccmpEntity
        from reccmp.types import ImageId

        from .object_match import map_member_cleanup

        address = entity.addr(side)
        key = side, address, size
        if key in self.code:
            return self.code[key]
        if size is None:
            size = exception_code_extent(
                self.readers[side],
                address,
                self.entries[side],
                self.declared_entries[side],
            )
        if not size:
            result = None, f"EH cleanup bounds at 0x{address:08x}"
        else:
            match = ReccmpEntity(
                entity.orig_addr,
                entity.recomp_addr,
                {
                    "symbol": entity.get("symbol") or entity.best_name(),
                    "orig_size": size,
                    "recomp_size": size,
                },
            )
            value = self.readers[side].read(match)
            if value.unresolved_relocations and len(self.readers) == 2:
                readers = self.readers[ImageId.ORIG], self.readers[ImageId.RECOMP]
                value = map_member_cleanup(readers, match, side, value)
            if value.unresolved_relocations:
                result = None, f"unresolved EH code at 0x{address:08x}"
            else:
                result = (value.size, value.normalized_data, value.relocations), None
        self.code[key] = result
        return result

    def signature(self, side, handler, parent=None):
        key = side, handler.addr(side), parent
        if key in self.graphs:
            return self.graphs[key]
        if key in self.active:
            return None, "recursive EH metadata"
        self.active.add(key)
        try:
            result = self._signature(side, handler, parent)
        finally:
            self.active.remove(key)
        self.graphs[key] = result
        return result

    def _signature(self, side, handler, parent):
        from reccmp.analysis.funcinfo import handler_funcinfo

        self._prepare(side)
        metadata = handler_funcinfo(
            self.readers[side].image, handler.addr(side), self.tails[side]
        )
        if metadata is None:
            return None, "invalid EH metadata"
        size, info = metadata
        catches = catch_handler_layout(self.readers[side], info, parent)
        if catches is None:
            return None, "unsupported EH catch metadata"
        wrapper, reason = self._body(side, handler, size)
        if reason:
            return None, reason
        actions = []
        for unwind in info.unwinds:
            if not unwind.action_addr:
                actions.append((unwind.target_state, None, None))
                continue
            action = self.db.get(side, unwind.action_addr, exact=True)
            if action is None or not action.matched:
                return None, f"unpaired EH cleanup at 0x{unwind.action_addr:08x}"
            body, reason = self._body(side, action)
            if reason:
                return None, reason
            actions.append((unwind.target_state, action.orig_addr, body))
        header = (
            *info.header[:2],
            bool(info.header[2]),
            info.header[3],
            bool(info.header[4]),
            *info.header[5:],
            catches,
        )
        return (header, wrapper, tuple(actions)), None


def parent_eh_handler(reader, parent, tails, decoder):
    from reccmp.analysis.funcinfo import handler_funcinfo

    start, size = parent.addr(reader.side), parent.size(reader.side)
    pushed_initial_state = False
    for instruction in decoder.disasm(reader.image.read(start, min(size, 80)), start):
        if (
            pushed_initial_state
            and instruction.bytes[0] == 0x68
            and instruction.size == 5
        ):
            operand = instruction.address + 1
            value = instruction.operands[0].imm & 0xFFFFFFFF
            section = reader.pe.section_for_rva(value - reader.pe.image_base)
            if (
                section is not None
                and section.characteristics & 0x20000000
                and tuple(reader.fixups_in(operand, operand + 4)) == (operand,)
            ):
                handler = handler_funcinfo(reader.image, value, tails)
                if handler is not None:
                    return value, *handler
        pushed_initial_state = instruction.bytes == b"\x6a\xff"
        if any(
            instruction.group(group) for group in (CS_GRP_CALL, CS_GRP_JUMP, CS_GRP_RET)
        ):
            break
    return None


def eh_owner_symbols(parent):
    symbols = set(parent.get("symbols", []))
    if symbol := parent.get("symbol"):
        symbols.add(symbol)
    return symbols


def eh_owner_index(parents):
    owners = defaultdict(list)
    for parent in parents:
        for symbol in eh_owner_symbols(parent):
            owners[symbol].append(parent)
    return owners


def gs_eh_wrapper(reader, handler):
    from reccmp.types import EntityType

    if handler is None:
        return False
    start, size, info = handler
    if size != 27:
        return False
    code = reader.image.read(start, size)
    if (
        len(code) != size
        or code[:6] != b"\x8b\x54\x24\x08\x8d\x42"
        or code[7:9] != b"\x8b\x4a"
        or code[10:13] != b"\x33\xc8\xe8"
        or code[17] != 0xB8
        or code[22] != 0xE9
        or struct.unpack_from("<I", code, 18)[0] != info.addr
        or tuple(reader.fixups_in(start, start + size)) != (start + 18,)
    ):
        return False
    for offset, kind, symbol in (
        (13, EntityType.FUNCTION, "@__security_check_cookie@4"),
        (23, EntityType.IMPORT_THUNK, "___CxxFrameHandler3"),
    ):
        target = start + offset + 4 + struct.unpack_from("<i", code, offset)[0]
        entity = reader.db.get(reader.side, target, exact=True)
        if (
            entity is None
            or not entity.matched
            or entity.entity_type != kind
            or symbol not in eh_owner_symbols(entity)
        ):
            return False
    return True


def mapped_eh_wrappers(reader, tails):
    from reccmp.types import EntityType, ImageId

    matches = list(reader.db.get_matches())
    owners = eh_owner_index(
        parent
        for parent in matches
        if parent.entity_type == EntityType.FUNCTION
        and all(parent.size(side) for side in ImageId)
    )
    decoder = Cs(CS_ARCH_X86, CS_MODE_32)
    decoder.detail = True
    wrappers = set()
    for label in matches:
        symbol = label.get("symbol") or ""
        if (
            label.entity_type != EntityType.LABEL
            or not symbol.startswith("__ehhandler$")
        ):
            continue
        parents = owners[symbol.removeprefix("__ehhandler$")]
        if len(parents) != 1:
            continue
        handler = parent_eh_handler(reader, parents[0], tails, decoder)
        if gs_eh_wrapper(reader, handler) and handler[0] == label.addr(reader.side):
            wrappers.add(handler[0])
    return wrappers


def exception_label_pairs(comparison, *, observe_code=None):
    from reccmp.analysis.funcinfo import find_eh_handlers
    from reccmp.compare.db import ReccmpEntity
    from reccmp.types import EntityType, ImageId

    from .object_match import PeFunctionReader, map_member_cleanup

    images = comparison.orig_bin, comparison.recomp_bin
    pe_images = tuple(PeImage(image.filepath) for image in images)
    fixups = tuple(sorted(relocations(image)) for image in pe_images)
    base_readers = tuple(
        PeFunctionReader(comparison._db, image, side, pe=pe, fixups=relocs)
        for side, (image, pe, relocs) in enumerate(zip(images, pe_images, fixups))
    )
    tails = tuple(dict(find_eh_handlers(image)) for image in images)
    declared_entries = tuple(
        set(mapping)
        | {
            entry.action_addr
            for info in mapping.values()
            for entry in info.unwinds
            if entry.action_addr
        }
        for mapping in tails
    )
    entries = tuple(set(declared) for declared in declared_entries)
    for entity in comparison._db.get_all():
        if entity.entity_type in (
            EntityType.FUNCTION,
            EntityType.LABEL,
            EntityType.THUNK,
            EntityType.IMPORT_THUNK,
        ):
            for side in ImageId:
                if entity.addr(side) is not None:
                    entries[side].add(entity.addr(side))
    decoder = Cs(CS_ARCH_X86, CS_MODE_32)
    decoder.detail = True
    parents = [
        parent
        for parent in comparison._db.get_matches()
        if parent.entity_type == EntityType.FUNCTION
        and all(parent.size(side) for side in ImageId)
    ]
    parent_handlers = {
        parent.orig_addr: tuple(
            parent_eh_handler(reader, parent, mapping, decoder)
            for reader, mapping in zip(base_readers, tails)
        )
        for parent in parents
    }
    # The handler scanner records the dispatch tail, not the GS wrapper that
    # can bound the previous action. Admit only wrappers referenced by both
    # paired function prologues with the rebuilt label's unique PDB owner.
    owners = eh_owner_index(parents)
    wrapper_entries = tuple(set() for _ in ImageId)
    for parent in parents:
        handlers = parent_handlers[parent.orig_addr]
        if not all(
            gs_eh_wrapper(reader, handler)
            for reader, handler in zip(base_readers, handlers)
        ):
            continue
        left, right = handlers
        label = comparison._db.get(ImageId.RECOMP, right[0], exact=True)
        if label is None or label.entity_type != EntityType.LABEL:
            continue
        if not any(
            owners[name.removeprefix("__ehhandler$")] == [parent]
            for name in label.get("symbols", [])
            if name.startswith("__ehhandler$")
        ):
            continue
        wrapper_entries[ImageId.ORIG].add(left[0])
        wrapper_entries[ImageId.RECOMP].add(right[0])
    declared_entries = tuple(
        declared | wrappers
        for declared, wrappers in zip(declared_entries, wrapper_entries)
    )
    entries = tuple(
        sorted(boundaries | wrappers)
        for boundaries, wrappers in zip(entries, wrapper_entries)
    )

    extents = {}

    def extent(side, address):
        key = side, address
        if key not in extents:
            extents[key] = exception_code_extent(
                base_readers[side], address, entries[side], declared_entries[side]
            )
        return extents[key]

    accepted, failures = [], Counter()
    for parent in parents:
        handlers = parent_handlers[parent.orig_addr]
        if any(handler is None for handler in handlers):
            continue
        left, right = handlers
        old_info, new_info = left[2], right[2]
        if (
            old_info.header[:2] + old_info.header[3:4] + old_info.header[5:]
            != new_info.header[:2] + new_info.header[3:4] + new_info.header[5:]
            or tuple(entry.target_state for entry in old_info.unwinds)
            != tuple(entry.target_state for entry in new_info.unwinds)
            or any(
                bool(a.action_addr) != bool(b.action_addr)
                for a, b in zip(old_info.unwinds, new_info.unwinds)
            )
        ):
            failures["changed EH state graph"] += 1
            continue
        label = comparison._db.get(ImageId.RECOMP, right[0], exact=True)
        names = (
            set()
            if label is None
            else {
                name
                for name in label.get("symbols", [])
                if name.startswith("__ehhandler$")
            }
        )
        if len(names) > 1:
            owners = set(parent.get("symbols", []))
            if symbol := parent.get("symbol"):
                owners.add(symbol)
            names = {
                name for name in names if name.removeprefix("__ehhandler$") in owners
            }
        if len(names) != 1:
            failures["missing handler label"] += 1
            continue
        handler_name = names.pop()
        owner = handler_name.removeprefix("__ehhandler$")
        if old_info.header[3] or new_info.header[3]:
            catches = tuple(
                parent_catch_layout(reader, info, parent)
                for reader, info in zip(base_readers, (old_info, new_info))
            )
            if catches[0] is None or catches[0] != catches[1]:
                failures["changed or unsupported catch metadata"] += 1
                continue
            labels = [
                comparison._db.get(
                    ImageId.RECOMP, parent.recomp_addr + offset, exact=True
                )
                for *_, offset, _extent in catches[1]
            ]
            if any(
                label is None
                or label.entity_type != EntityType.LABEL
                or not any(
                    symbol.startswith(f"__catch${owner}$")
                    for symbol in label.get("symbols", [])
                )
                for label in labels
            ):
                failures["missing parent catch label"] += 1
                continue
        elif any(old_info.header[3:8]) or any(new_info.header[3:8]):
            failures["changed or unsupported catch metadata"] += 1
            continue
        records, code, rows = [], [], []
        forward, reverse = {}, {}

        def add(
            a,
            b,
            size_a,
            size_b,
            name,
            kind,
            evidence,
            *,
            forward=forward,
            reverse=reverse,
            records=records,
            code=code,
            rows=rows,
        ):
            if a in forward:
                return forward[a] == b
            if b in reverse:
                return reverse[b] == a
            for side, address, counterpart in (
                (ImageId.ORIG, a, b),
                (ImageId.RECOMP, b, a),
            ):
                current = comparison._db.get(side, address, exact=True)
                if (
                    current is not None
                    and current.matched
                    and current.addr(ImageId(1 - side)) != counterpart
                ):
                    return False
            forward[a], reverse[b] = b, a
            record = ReccmpEntity(
                a,
                b,
                {
                    "type": kind,
                    "symbol": name,
                    "name": name,
                    "orig_size": size_a,
                    "recomp_size": size_b,
                },
            )
            records.append(record)
            if kind == EntityType.LABEL:
                code.append(record)
            rows.append(
                {
                    "address": f"0x{a:x}",
                    "type": "label" if kind == EntityType.LABEL else "global",
                    "size": size_a,
                    "name": name,
                    "symbol": name,
                    "evidence": evidence,
                }
            )
            return True

        evidence = f"EH parent 0x{parent.orig_addr:x}; verified unwind graph"
        valid = add(
            left[0],
            right[0],
            left[1],
            right[1],
            handler_name,
            EntityType.LABEL,
            evidence,
        )
        valid &= add(
            old_info.addr,
            new_info.addr,
            old_info.size,
            new_info.size,
            "__ehfuncinfo$" + owner,
            EntityType.DATA,
            evidence,
        )
        if old_info.unwinds:
            valid &= add(
                old_info.header[2],
                new_info.header[2],
                len(old_info.unwinds) * 8,
                len(new_info.unwinds) * 8,
                "__unwindmap$" + owner,
                EntityType.DATA,
                evidence,
            )
        for state, (a, b) in enumerate(zip(old_info.unwinds, new_info.unwinds)):
            if not a.action_addr:
                continue
            current = comparison._db.get(ImageId.ORIG, a.action_addr, exact=True)
            if (
                current is not None
                and current.matched
                and current.recomp_addr == b.action_addr
            ):
                size_a, size_b = (
                    extent(ImageId.ORIG, a.action_addr),
                    extent(ImageId.RECOMP, b.action_addr),
                )
                if not size_a or not size_b:
                    valid = False
                    break
                code.append(
                    ReccmpEntity(
                        a.action_addr,
                        b.action_addr,
                        {
                            "symbol": current.get("symbol") or current.best_name(),
                            "orig_size": size_a,
                            "recomp_size": size_b,
                        },
                    )
                )
                continue
            node = comparison._db.get(ImageId.RECOMP, b.action_addr, exact=True)
            names = (
                []
                if node is None
                else [
                    name
                    for name in node.get("symbols", [])
                    if name.startswith("__unwindfunclet$" + owner + "$")
                ]
            )
            size_a, size_b = (
                extent(ImageId.ORIG, a.action_addr),
                extent(ImageId.RECOMP, b.action_addr),
            )
            if not names or not size_a or not size_b:
                valid = False
                break
            valid &= add(
                a.action_addr,
                b.action_addr,
                size_a,
                size_b,
                min(names),
                EntityType.LABEL,
                evidence + f" state {state}",
            )
        if not valid:
            failures["unwind action identity or bounds"] += 1
            continue
        overlay = PairOverlay(comparison._db, records)
        readers = tuple(
            PeFunctionReader(
                overlay, image, side, pe=pe_images[side], fixups=fixups[side]
            )
            for side, image in enumerate(images)
        )
        for record in code:
            a, b = (reader.read(record) for reader in readers)
            if a.unresolved_relocations:
                a = map_member_cleanup(readers, record, ImageId.ORIG, a)
            if b.unresolved_relocations:
                b = map_member_cleanup(readers, record, ImageId.RECOMP, b)
            if observe_code is not None:
                observe_code(parent, record, readers, a, b)
            if not a.is_exact(b):
                failures["changed or unresolved unwind code"] += 1
                valid = False
                if observe_code is None:
                    break
        if valid:
            accepted.extend(
                (record.orig_addr, record.recomp_addr, row)
                for record, row in zip(records, rows, strict=True)
            )
    forward, reverse, by_pair = defaultdict(set), defaultdict(set), {}
    for original, rebuilt, row in accepted:
        forward[original].add(rebuilt)
        reverse[rebuilt].add(original)
        key = original, rebuilt
        if key not in by_pair or row["symbol"] < by_pair[key]["symbol"]:
            by_pair[key] = row
    return [
        row
        for (original, rebuilt), row in by_pair.items()
        if len(forward[original]) == len(reverse[rebuilt]) == 1
    ], failures
