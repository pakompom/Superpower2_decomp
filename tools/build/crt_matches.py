"""Match independent MSVC startup and teardown routines for static GStrings."""

from __future__ import annotations

import argparse
import csv
import gc
import re
import struct
from collections import Counter, defaultdict
from dataclasses import dataclass
from itertools import pairwise
from pathlib import Path

from capstone.x86_const import X86_OP_MEM
from reccmp.cvdump.cvinfo import CvdumpTypeKey
from reccmp.cvdump.types import CvdumpIntegrityError, CvdumpKeyError
from reccmp.types import EntityType, ImageId

from .bootstrap_matches import (
    PairOverlay,
    matching_reference_targets,
    operand_targets,
    relocations,
    same_relocation_layout,
)
from .compare_functions import read_target_map
from .pe import PeImage
from .project import get_target, targets
from .structural_matches import bodies
from .target_map import comparison_for_map, executable, ida_layout, original_extent

STRING_SIZE = 28
CONSTRUCTORS = {
    "??0GString@Hector@@QAE@PBD@Z": 1,
    "??0GString@Hector@@QAE@PB_W@Z": 2,
}
INITIALIZER_NOTE = "CRT GString initializer"
DESTRUCTOR_NOTE = "CRT GString destructor"
SINGLETON_NOTE = "CRT scoped singleton guard"
INLINED_SINGLETON_NOTE = "CRT inlined singleton guard"
COLOR_GUARD = re.compile(
    r"scoped color guard (0x[0-9a-f]+):"
    r"((?: \+[0-9a-f]+/[0-9a-f]+/[0-9a-f]+){4})"
)
PRIVATE_GUARD = re.compile(r"private guard (0x[0-9a-f]+): \+([0-9a-f]+(?:/[0-9a-f]+)+)")
BUFFER_GUARD = re.compile(
    r"scoped GIOBuffer guard (0x[0-9a-f]+)\+(0x[0-9a-f]+); "
    r"object (0x[0-9a-f]+); destructor (0x[0-9a-f]+)"
)
INITIALIZED_OBJECT = re.compile(
    r"caller-owned initialized object (0x[0-9a-f]+)\+(0x[0-9a-f]+): "
    r"([^;]+); CRT initializer (0x[0-9a-f]+), extent (\d+)"
)
MAP_TAG_SCOPES = {
    "Map::ContinuousRasterMapXmlTags",
    "Map::CurveMapXmlTags",
    "Map::LoneAreaMapXmlTags",
    "Map::MultifaceMapXmlTags",
    "Map::RasterMapXmlTags",
    "Map::VectorMapXmlTags",
}
MAP_TAG_INIT_OWNERS = {"VectorMap": ("VectorMap", "LoneAreaMap")}
NATIVE_MAP_TAG_TYPE = CvdumpTypeKey(0x1C4D)
COLOR_CONSTRUCTOR = "??0GColorRGBInt@Hector@@QAE@EEEE@Z"
# Copies four byte arguments to the B, G, R, and A fields at offsets 0–3.
COLOR_CONSTRUCTOR_BODY = bytes.fromhex(
    "8a542408 8bc1 8a4c2404 884802 8a4c240c 885001 8a542410 8808 885003 c21000"
)
REAL_COLOR_CONSTRUCTOR = "??0GColorRGBReal@Hector@@QAE@MMMM@Z"
REAL_COLOR_CONSTRUCTOR_BODY = bytes.fromhex(
    "d9442404 8bc1 d918 d9442408 d95804 d944240c d95808 d9442410 d9580c c21000"
)
REAL_COLOR_INITIALIZERS = {
    bytes.fromhex("d9e8 83ec10 d954240c b9 d9ee d9542408 d95c2404 d91c24 e8 c3"),
    bytes.fromhex("d9e8 83ec10 d954240c b9 d95c2408 d9ee d9542404 d91c24 e8 c3"),
}


@dataclass(frozen=True)
class Initializer:
    slot: int
    entry: int
    string_address: int
    string: bytes
    char_width: int
    object_address: int
    destructor: int
    destructor_size: int


def u32(data: bytes, offset: int) -> int:
    return struct.unpack_from("<I", data, offset)[0]


def relative_target(address: int, data: bytes, offset: int) -> int:
    return address + offset + 4 + struct.unpack_from("<i", data, offset)[0]


def singleton_operands(reader, address, size, offsets, *, inlined):
    """Read a guarded constructor and its registered atexit procedure."""
    read, write, cleanup = offsets
    body = reader.pe.read_va(address, size)
    branch = read + 4 + inlined
    if (
        not 7 <= read < write < cleanup <= size - 9
        or any(address + field not in reader.fixups for field in offsets)
        or body[branch] != 0x75
        or write != branch + 4
        or not cleanup + 9
        < branch + 2 + int.from_bytes(body[branch + 1 : branch + 2], signed=True)
        < size
        or body[cleanup - 6] != 0xE8
        or body[cleanup - 1] != 0x68
        or body[cleanup + 4] != 0xE8
    ):
        return None
    if inlined:
        if (
            body[read - 2 : read] != b"\xf6\x05"
            or body[write - 2 : write] != b"\x83\x0d"
            or body[read + 4] != 1
            or body[write + 4] != 1
        ):
            return None
    elif (
        body[read - 7 : read] != b"\xb8\x01\0\0\0\x84\x05"
        or body[write - 2 : write] != b"\x09\x05"
    ):
        return None
    guard = u32(body, read)
    if guard != u32(body, write):
        return None
    return (
        guard,
        u32(body, cleanup),
        relative_target(address, body, cleanup - 5),
        relative_target(address, body, cleanup + 5),
    )


def singleton_owner_offsets(reader, address, size):
    """Locate the unique guarded initialization in a singleton accessor."""
    fields = [fixup - address for fixup in reader.fixups if address <= fixup < address + size]
    candidates = [
        (read, read + 8, cleanup)
        for read in fields
        for cleanup in fields
        if singleton_operands(
            reader, address, size, (read, read + 8, cleanup), inlined=False
        ) is not None
    ]
    return candidates[0] if len(candidates) == 1 else None


def singleton_destructor(reader, address, size, obj):
    """Verify a teardown jump, optionally restoring the singleton this pointer."""
    if size not in (5, 10) or not executable(reader.pe, address + size - 1):
        return None
    code = reader.pe.read_va(address, size)
    if size == 10:
        if (
            code[:1] != b"\xb9" or u32(code, 1) != obj
            or reader.fixups_in(address - 3, address + 10) != [address + 1]
        ):
            return None
    elif reader.fixups_in(address - 3, address + 5):
        return None
    jump = size - 5
    return relative_target(address, code, jump + 1) if code[jump] == 0xE9 else None


def zero_static_storage(reader, address, size):
    rva = address - reader.pe.image_base
    section = reader.pe.section_for_rva(rva)
    return (
        section is not None
        and section.characteristics & 0xA0000000 == 0x80000000
        and rva >= section.virtual_address + section.raw_size
        and size > 0
        and rva + size <= section.virtual_address + section.virtual_size
        and reader.pe.read_va(address, size) == bytes(size)
        and not reader.fixups_in(address - 3, address + size)
    )


def inlined_singleton_operands(reader, owner):
    """Read the guard, returned object and atexit argument of an accessor."""
    address, size = owner.addr(reader.side), owner.size(reader.side)
    if not size or size < 25:
        return None
    body = reader.pe.read_va(address, size)
    if (
        len(body) != size
        or body[:7] != b"\xb8\x01\0\0\0\x84\x05"
        or body[11] != 0x75
        or body[13:15] != b"\x09\x05"
    ):
        return None
    result = 13 + int.from_bytes(body[12:13], signed=True)
    if (
        result <= 19
        or result + 6 != size
        or body[result] != 0xB8
        or body[-1] != 0xC3
        or any(address + offset not in reader.fixups for offset in (7, 15, result + 1))
    ):
        return None
    guard, obj = u32(body, 7), u32(body, result + 1)
    if guard != u32(body, 15):
        return None
    if {
        offset
        for offset in reader.fixups
        if guard <= u32(reader.pe.read_va(offset, 4), 0) < guard + 4
    } != {address + 7, address + 15}:
        return None
    if not any(
        u32(reader.pe.read_va(offset, 4), 0) == obj
        for offset in reader.fixups_in(address + 19, address + result)
    ):
        return None

    # LTCG can schedule singleton member stores between pushing the destructor
    # and calling atexit. Those stores leave the argument in place.
    teardown_calls, argument = [], None
    for insn in reader.decoder.disasm(body[19:result], address + 19):
        if insn.bytes[:1] == b"\x68" and insn.address + 1 in reader.fixups:
            argument = u32(insn.bytes, 1)
            continue
        if insn.bytes[:1] == b"\xe8":
            target = relative_target(insn.address, insn.bytes, 1)
            atexit = reader.db.get(reader.side, target, exact=True)
            if atexit and atexit.matched and atexit.get("symbol") == "_atexit":
                if argument is None:
                    return None
                teardown_calls.append((argument, target))
        if argument is not None and not (
            insn.mnemonic == "mov"
            and insn.operands[0].type == X86_OP_MEM
            and insn.address + insn.disp_offset in reader.fixups
            and not insn.operands[0].mem.base
            and not insn.operands[0].mem.index
            and not insn.operands[0].mem.segment
            and obj <= (destination := insn.operands[0].mem.disp & 0xFFFFFFFF)
            and destination + insn.operands[0].size <= guard
        ):
            argument = None
    if len(teardown_calls) == 1:
        (destructor, atexit), = teardown_calls
        return guard, obj, destructor, atexit
    return None


def inlined_singleton_guard(readers, owner, original_guard, name):
    """Prove a private guard by closing only its two unresolved references."""
    from reccmp.compare.db import ReccmpMatch

    from .object_match import PeFunctionReader

    db = readers[0].db
    left, right = (inlined_singleton_operands(reader, owner) for reader in readers)
    if left is None or right is None or left[0] != original_guard:
        return None
    guards, objects, destructors, atexit = zip(left, right, strict=True)
    obj, destructor, on_exit = (
        db.get(ImageId.ORIG, address, exact=True) for address in left[1:]
    )
    if (
        obj is None
        or obj.entity_type != EntityType.DATA
        or obj.recomp_addr != objects[1]
        or obj.get("symbol") != f"{obj.name}___{owner.name}"
        or destructor is None
        or destructor.entity_type != EntityType.FUNCTION
        or destructor.recomp_addr != destructors[1]
        or destructor.name
        != f"`{owner.name}'::`2'::`dynamic atexit destructor for '{obj.name}''"
        or on_exit is None
        or on_exit.recomp_addr != atexit[1]
    ):
        return None
    for reader, guard, start, cleanup in zip(
        readers, guards, objects, destructors, strict=True
    ):
        obj_size, cleanup_size = obj.size(reader.side), destructor.size(reader.side)
        if (
            not obj_size
            or start + obj_size != guard
            or not zero_static_storage(reader, start, obj_size + 4)
            or not cleanup_size
            or not any(
                u32(reader.pe.read_va(offset, 4), 0) == start
                for offset in reader.fixups_in(cleanup, cleanup + cleanup_size)
            )
        ):
            return None
    if obj.size(ImageId.ORIG) != obj.size(ImageId.RECOMP):
        return None
    before, after = (reader.read(destructor) for reader in readers)
    if not before.is_exact(after):
        return None
    old, new = (
        db.get(side, guard, exact=True) for side, guard in zip(ImageId, guards, strict=True)
    )
    if (
        (old is not None and old.matched)
        or new is None
        or new.matched
        or new.entity_type != EntityType.DATA
        or new.size(ImageId.RECOMP) != 4
        or re.fullmatch(r"\$S\d+", new.name or "") is None
    ):
        return None
    pair = ReccmpMatch(
        *guards,
        {"type": EntityType.DATA, "name": name, "orig_size": 4, "recomp_size": 4},
    )
    overlay = PairOverlay(db, (pair,))
    before, after = (
        PeFunctionReader(
            overlay, reader.image, reader.side, pe=reader.pe, fixups=reader.fixups
        ).read(owner)
        for reader in readers
    )
    return pair if before.is_exact(after) else None


def apply_inlined_singleton_guards(comparison, rows):
    from .object_match import PeFunctionReader

    selected = [
        (address, row, int(proof[1], 16))
        for address, row in rows.items()
        if row["type"] == "global"
        and (
            proof := re.fullmatch(
                INLINED_SINGLETON_NOTE + r" (0x[0-9a-f]+)", row["evidence"]
            )
        )
        and int(row["size"], 0) == 4
    ]
    if not selected:
        return
    db = comparison._db
    readers = (
        PeFunctionReader(db, comparison.orig_bin, ImageId.ORIG),
        PeFunctionReader(db, comparison.recomp_bin, ImageId.RECOMP),
    )
    for address, row, parent in selected:
        owner = db.get(ImageId.ORIG, parent, exact=True)
        if owner is None or not owner.matched or owner.entity_type != EntityType.FUNCTION:
            continue
        pair = inlined_singleton_guard(readers, owner, address, row["name"])
        if pair is not None:
            with db.batch() as batch:
                batch.set(
                    ImageId.ORIG, address, type=EntityType.DATA, size=4, name=row["name"]
                )
                batch.match(address, pair.recomp_addr)


def apply_singleton_pairs(comparison, frozen_rows):
    """Pair scoped initialization guards and their teardown routines."""
    from .object_match import PeFunctionReader

    apply_inlined_singleton_guards(comparison, frozen_rows)
    selected = [
        (address, row)
        for address, row in frozen_rows.items()
        if row["type"] == "global" and row["evidence"].startswith(SINGLETON_NOTE + " ")
    ]
    if not selected:
        return
    db = comparison._db
    readers = (
        PeFunctionReader(db, comparison.orig_bin, ImageId.ORIG),
        PeFunctionReader(db, comparison.recomp_bin, ImageId.RECOMP),
    )

    def checked_parent(address, offsets=None, *, inlined):
        parent = db.get(ImageId.ORIG, address, exact=True)
        if (
            parent is None
            or not parent.matched
            or not all(parent.size(side) for side in ImageId)
        ):
            return None
        left, right = (reader.read(parent) for reader in readers)
        if not same_relocation_layout(left, right) or any(
            a[3] is not None and b[3] is not None and a[3] != b[3]
            for a, b in zip(left.relocations, right.relocations)
        ):
            return None
        if offsets is None:
            offsets = singleton_owner_offsets(readers[0], address, parent.size(ImageId.ORIG))
            if offsets is None:
                return None
        operands = tuple(
            singleton_operands(
                reader,
                parent.addr(reader.side),
                parent.size(reader.side),
                offsets,
                inlined=inlined,
            )
            for reader in readers
        )
        return (parent, operands, offsets) if all(operands) else None

    def paired(addresses):
        left = db.get(ImageId.ORIG, addresses[0], exact=True)
        return left is not None and left.recomp_addr == addresses[1]

    for original_guard, row in selected:
        parent_address, caller_address, read, write, cleanup = (
            int(value, 16)
            for value in row["evidence"].removeprefix(SINGLETON_NOTE).split()
        )
        if parent_address == caller_address or int(row["size"], 0) != 4:
            continue
        owner = checked_parent(parent_address, inlined=False)
        caller = checked_parent(caller_address, (read, write, cleanup), inlined=True)
        if owner is None or caller is None or owner[1] != caller[1]:
            continue
        parent, operands, owner_offsets = owner
        guards, thunks, constructors, atexit = zip(*operands, strict=True)
        if (
            guards[0] != original_guard
            or not all(
                zero_static_storage(reader, address, 4)
                for reader, address in zip(readers, guards)
            )
            or not paired(constructors)
            or not paired(atexit)
        ):
            continue
        objects, destructors = [], []
        old_thunk = frozen_rows.get(thunks[0], {})
        thunk_size = int(old_thunk.get("size", "0"), 0)
        if old_thunk.get("type") not in ("function", "library") or thunk_size not in (5, 10):
            continue
        for reader, thunk in zip(readers, thunks):
            address = parent.addr(reader.side)
            branch = address + owner_offsets[0] + 4
            displacement = int.from_bytes(reader.pe.read_va(branch + 1, 1), signed=True)
            result_address = branch + 2 + displacement
            result = reader.pe.read_va(result_address, 5)
            if (
                result[:1] != b"\xb8"
                or result_address + 1 not in reader.fixups
            ):
                break
            obj = u32(result, 1)
            destructor = singleton_destructor(reader, thunk, thunk_size, obj)
            if destructor is None:
                break
            objects.append(obj)
            destructors.append(destructor)
        if len(objects) != 2 or not paired(objects) or not paired(destructors):
            continue
        rebuilt_thunk = db.get(ImageId.RECOMP, thunks[1], exact=True)
        rebuilt_guard = db.get(ImageId.RECOMP, guards[1], exact=True)
        if (
            rebuilt_thunk is None
            or rebuilt_thunk.name != old_thunk["name"]
            or rebuilt_thunk.entity_type != EntityType.FUNCTION
            or rebuilt_thunk.size(ImageId.RECOMP) != thunk_size
            or rebuilt_guard is None
            or re.fullmatch(r"\$S\d+", rebuilt_guard.name or "") is None
            or rebuilt_guard.entity_type != EntityType.DATA
            or rebuilt_guard.size(ImageId.RECOMP) != 4
        ):
            continue
        pairs = (
            (guards[0], rebuilt_guard, EntityType.DATA, 4, row["name"]),
            (thunks[0], rebuilt_thunk, EntityType.FUNCTION, thunk_size, old_thunk["name"]),
        )
        for old, new, _, _, _ in pairs:
            previous = db.get(ImageId.ORIG, old, exact=True)
            if new.orig_addr not in (None, old) or (
                previous is not None
                and previous.recomp_addr not in (None, new.recomp_addr)
            ):
                break
        else:
            with db.batch() as batch:
                for old, new, kind, size, name in pairs:
                    if new.orig_addr is None:
                        batch.set(ImageId.ORIG, old, type=kind, size=size, name=name)
                        batch.match(old, new.recomp_addr)


def literal(image, address, width, fixups):
    section = image.section_for_rva(address - image.image_base)
    if section is None or section.characteristics & 0xA0000000:
        return None
    end = image.image_base + section.virtual_address + section.raw_size
    if address >= end:
        return None
    data = image.read_va(address, min(8192, end - address))
    for offset in range(0, len(data) - width + 1, width):
        if data[offset : offset + width] == bytes(width):
            extent = offset + width
            if not fixups.intersection(range(address - 3, address + extent)):
                return data[:extent]
            break
    return None


def destructor_size(image, address, obj, entries, delete_targets, fixups):
    sizes = (
        {53, 54} if entries is None else entries.get(address, frozenset()) & {53, 54}
    )
    for size in sorted(sizes):
        if not executable(image, address) or not executable(image, address + size - 1):
            continue
        data = image.read_va(address, size)
        if len(data) != size or data[:2] != b"\x83\x3d" or data[6:8] != b"\x08\x72":
            continue
        if data[8] != size - 39 or data[9] != 0xA1 or data[14] != 0x50:
            continue
        if size == 53:
            if (
                data[15] != 0xE8
                or relative_target(address, data, 16) not in delete_targets
            ):
                continue
            call_fixups = ()
        else:
            if data[15:17] != b"\xff\x15" or u32(data, 17) not in delete_targets:
                continue
            call_fixups = (17,)
        tail = size - 33
        if data[tail : tail + 3] != b"\x83\xc4\x04":
            continue
        store = {
            b"\x33\xc0": b"\x66\x89\x05",
            b"\x33\xc9": b"\x66\x89\x0d",
        }.get(data[tail + 3 : tail + 5])
        if store is None:
            continue
        if data[tail + 5 : tail + 7] != b"\xc7\x05" or u32(data, tail + 11) != 7:
            continue
        if data[tail + 15 : tail + 17] != b"\xc7\x05" or u32(data, tail + 21):
            continue
        if data[tail + 25 : tail + 28] != store or data[-1] != 0xC3:
            continue
        fields = {
            2: obj + 20,
            10: obj,
            tail + 7: obj + 20,
            tail + 17: obj + 16,
            tail + 28: obj,
        }
        if any(u32(data, offset) != value for offset, value in fields.items()):
            continue
        actual = fixups.intersection(range(address - 3, address + size))
        if actual == {address + offset for offset in (*fields, *call_fixups)}:
            return size
    return 0


def initializers(image, bounds, entries, constructors, atexit, delete_targets):
    begin, end = bounds
    if end <= begin or (end - begin) % 4:
        return
    fixups = relocations(image)
    for slot in range(begin + 4, end, 4):
        if slot not in fixups:
            continue
        address = u32(image.read_va(slot, 4), 0)
        if not executable(image, address) or not executable(image, address + 26):
            continue
        if entries is not None and 27 not in entries.get(address, ()):
            continue
        body = image.read_va(address, 27)
        if (
            len(body) != 27
            or body[::5] != b"\x68\xb9\xe8\x68\xe8\x59"
            or body[-1] != 0xC3
        ):
            continue
        if fixups.intersection(range(address - 3, address + 27)) != {
            address + 1,
            address + 6,
            address + 16,
        }:
            continue
        ctor = relative_target(address, body, 11)
        width = constructors.get(ctor)
        if width is None or relative_target(address, body, 21) != atexit:
            continue
        text_address, obj, dtor = (u32(body, offset) for offset in (1, 6, 16))
        section = image.section_for_rva(obj - image.image_base)
        if section is None or not section.characteristics & 0x80000000:
            continue
        if image.read_va(obj, STRING_SIZE) != bytes(STRING_SIZE):
            continue
        if fixups.intersection(range(obj - 3, obj + STRING_SIZE)):
            continue
        text = literal(image, text_address, width, fixups)
        if not text:
            continue
        size = destructor_size(image, dtor, obj, entries, delete_targets, fixups)
        if size:
            yield Initializer(slot, address, text_address, text, width, obj, dtor, size)


def unique_pairs(left, right, fixed):
    def literal_key(record):
        return record.char_width, record.string

    def windows(records, count):
        result = defaultdict(list)
        for start in range(len(records) - count + 1):
            group = records[start : start + count]
            # Keep the exact slot gaps in the key, including up to three
            # intervening non-GString initializer slots.
            if any(b.slot - a.slot > 16 for a, b in pairwise(group)):
                continue
            key = tuple(
                (literal_key(record), record.slot - group[0].slot) for record in group
            )
            result[key].append(group)
        return result

    proposed = set()
    right_objects = {record.object_address: record for record in right}
    directly_identified = set()
    for old in left:
        new = right_objects.get(fixed.get(old.object_address))
        if new is not None and literal_key(old) == literal_key(new):
            directly_identified.add((old, new))
    for count in (1, 3, 5, 7, 9, 13, 17, 23, 31, 47, 63):
        before, after = windows(left, count), windows(right, count)
        for key, originals in before.items():
            rebuilt = after.get(key, ())
            if len(originals) == len(rebuilt) == 1:
                proposed.update(zip(originals[0], rebuilt[0]))
    forward, reverse = Counter(), Counter()
    for old, new in proposed:
        forward[old] += 1
        reverse[new] += 1
    direct_old = {old for old, _ in directly_identified}
    direct_new = {new for _, new in directly_identified}
    verified = directly_identified | {
        (old, new)
        for old, new in proposed
        if forward[old] == reverse[new] == 1
        and old not in direct_old
        and new not in direct_new
    }
    yield from sorted(verified, key=lambda pair: pair[0].entry)


def matching_caller_extent(match, rebuilt_reader, original_reader=None):
    """Require a common code boundary, including callers with PDB switch tails."""
    original, rebuilt = (match.size(side) for side in ImageId)
    if original == rebuilt:
        return True
    if rebuilt_reader is None or not rebuilt or rebuilt <= original:
        return False
    tail = match.recomp_addr + original
    if rebuilt > original + 1:
        # A PDB extent may include the tables after the last instruction.
        # Require matching dispatch targets and remaps, in addition to the
        # instruction and private storage evidence checked by the caller.
        if original_reader is None or not rebuilt_reader.fixups_in(
            tail, match.recomp_addr + rebuilt
        ):
            return False
        right = rebuilt_reader.read(match)
        if right.size != original or right.display_size != rebuilt:
            return False
        left = original_reader.read(match)
        return (
            left.display_size == rebuilt
            and left == right
            and same_relocation_layout(left, right)
            and any(ref and ref[0] == "switch" for *_, ref in left.relocations)
        )
    return (
        rebuilt_reader.image.read(tail, 1) == b"\xcc"
        and tail not in rebuilt_reader.absolute_targets
        and rebuilt_reader.read(match).size == original
    )


def static_string_users(image, owners):
    users = defaultdict(dict)
    for fixup in relocations(image):
        target = u32(image.read_va(fixup, 4), 0)
        owned = owners.get(target)
        if owned is None:
            continue
        record, addend = owned
        if (
            record.entry <= fixup <= record.entry + 27 - 4
            or record.destructor <= fixup <= record.destructor + record.destructor_size - 4
        ):
            continue
        users[record.object_address][fixup] = addend
    return users


def caller_owned_objects(
    images, records, matches, native_map_owners=None, *,
    rebuilt_reader=None, original_reader=None,
):
    """Pair private object storage through complete corresponding caller bodies."""
    callers = [
        match
        for match in matches
        if match.entity_type == EntityType.FUNCTION
        and (match.size(ImageId.ORIG) or 0) >= 64
        and matching_caller_extent(match, rebuilt_reader, original_reader)
    ]
    shapes = [
        {
            shape.address: shape
            for shape in bodies(
                image,
                ((match.addr(side), match.size(ImageId.ORIG), "") for match in callers),
            )
            if shape.exact_shape is not None
        }
        for side, image in zip(ImageId, images)
    ]
    owners = [
        {
            record.object_address + offset: (record, offset)
            for record in side_records
            for offset in range(STRING_SIZE)
        }
        for side_records in records
    ]
    forward, reverse = defaultdict(set), defaultdict(set)
    supports, owner_groups, native_groups = (defaultdict(set) for _ in range(3))
    native_map_owners = native_map_owners or {}
    paired = {match.orig_addr: match.recomp_addr for match in matches}
    reverse_pairs = {match.recomp_addr: match.orig_addr for match in matches}
    for match in callers:
        original = shapes[0].get(match.orig_addr)
        rebuilt = shapes[1].get(match.recomp_addr)
        if (
            original is None
            or rebuilt is None
            or original.exact_shape != rebuilt.exact_shape
        ):
            continue
        if any(
            paired[address] != rebuilt.references.get(ordinal, {}).get(field)
            for ordinal, references in original.references.items()
            for field, address in references.items()
            if address in paired
        ):
            continue
        if any(
            reverse_pairs[address] != original.references.get(ordinal, {}).get(field)
            for ordinal, references in rebuilt.references.items()
            for field, address in references.items()
            if address in reverse_pairs
        ):
            continue
        for ordinal, references in original.references.items():
            for field, address in references.items():
                right_address = rebuilt.references.get(ordinal, {}).get(field)
                old, new = owners[0].get(address), owners[1].get(right_address)
                if old is None or new is None or field[0] != "absolute":
                    continue
                a, b = old[0], new[0]
                if old[1] != new[1] or (a.char_width, a.string) != (
                    b.char_width,
                    b.string,
                ):
                    continue
                forward[a.object_address].add(b.object_address)
                reverse[b.object_address].add(a.object_address)
                pair = a.object_address, b.object_address
                supports[pair].add(match.orig_addr)
                owner_groups[match.orig_addr].add(pair)
                owner = native_map_owners.get(b.object_address)
                # GLoneAreaMap consumes the tags of its GVectorMap base.
                init_owners = MAP_TAG_INIT_OWNERS.get(owner, (owner,)) if owner else ()
                if any(
                    (match.get("symbol") or "").startswith(f"?Init@G{name}@Map@@")
                    for name in init_owners
                ):
                    native_groups[match.orig_addr].add(pair)
    verified = {
        a: b
        for (a, b), callers in supports.items()
        if len(forward[a]) == len(reverse[b]) == 1
        and (
            len(callers) >= 2
            or any(len(owner_groups[caller]) >= 4 for caller in callers)
            or any(
                len(native_groups[caller]) >= 2 and (a, b) in native_groups[caller]
                for caller in callers
            )
        )
    }
    if rebuilt_reader is None:
        return verified
    private = {
        (a, b): next(iter(witnesses))
        for (a, b), witnesses in supports.items()
        if len(witnesses) == len(forward[a]) == len(reverse[b]) == 1
        and a not in verified
    }
    if not private:
        return verified

    # Identical literals can belong to distinct static objects. A single
    # corresponding caller suffices only when all uses of both objects,
    # including references to their fields, stay inside that caller and the
    # independently verified initializer and destructor.
    users = [static_string_users(image, owner) for image, owner in zip(images, owners)]
    exclusive = defaultdict(set)
    for (a, b), caller in private.items():
        starts = caller, paired[caller]
        size = shapes[0][caller].size
        offsets = [
            {(site - start, addend) for site, addend in sites.items()}
            for sites, start in zip((users[0][a], users[1][b]), starts)
        ]
        if offsets[0] == offsets[1] and offsets[0] and all(
            0 <= site <= size - 4 for site, _ in offsets[0]
        ):
            exclusive[caller].add((a, b))
    for caller, group in exclusive.items():
        if group != owner_groups[caller]:
            continue
        # A caller can own a contiguous run of distinct formatting tokens.
        # Require the full run in identical CRT order. Repeated literals in
        # the same caller cannot independently distinguish its objects.
        pairs = sorted(
            ((owners[0][a][0], owners[1][b][0]) for a, b in group),
            key=lambda pair: pair[0].slot,
        )
        if len({(a.char_width, a.string) for a, _ in pairs}) != len(group):
            continue
        if all(
            c.slot - a.slot == d.slot - b.slot == 4
            for (a, b), (c, d) in pairwise(pairs)
        ):
            verified.update(group)
    return verified


def independent_objects(records):
    entries = Counter(record.entry for record in records)
    destructors = Counter(record.destructor for record in records)
    objects = Counter(record.object_address for record in records)
    return [
        record
        for record in records
        if entries[record.entry]
        == destructors[record.destructor]
        == objects[record.object_address]
        == 1
    ]


def verified_native_map_tag(record, init_name, node, debug_records, types):
    """Verify a local MapEngine XML tag using its literal, storage and CodeView type."""
    scope, _, tag = init_name.partition("::`dynamic initializer for '")
    if scope not in MAP_TAG_SCOPES or not tag.endswith("''"):
        return False
    tag = tag[:-2]
    if (
        node is None
        or node.name() != tag
        or node.estimated_size != STRING_SIZE
        or node.section_contribution not in (None, STRING_SIZE)
        or not tag.isascii()
        or record.char_width != 1
        or record.string != tag.encode("ascii") + b"\0"
    ):
        return False
    declarations = {(item.is_global, item.name, item.type) for item in debug_records}
    if len(declarations) != 1:
        return False
    (is_global, name, key), = declarations
    if is_global or name != tag:
        return False
    definition = types.get(key, {})
    if definition.get("type") == "LF_CLASS":
        return (
            definition.get("name") == "Hector::GString"
            and definition.get("size") == STRING_SIZE
        )
    # Older native MapEngine objects retained a CodeView type index from
    # their archive. In the new TPI stream it describes unrelated code or
    # a pointer. The bounded static storage, named init/teardown and
    # verified GString ctor/dtor bodies independently supply its type.
    return key == NATIVE_MAP_TAG_TYPE and definition.get("type") in {
        "LF_MFUNCTION",
        "LF_POINTER",
    }


def proved_pairs(comparison, original_entries=None):
    from .object_match import PeFunctionReader

    db = comparison._db
    original, rebuilt = (
        PeImage(image.filepath)
        for image in (comparison.orig_bin, comparison.recomp_bin)
    )
    procedure_names = {}
    data_nodes = {}
    debug_records = defaultdict(list)
    rebuilt_sizes = defaultdict(set)
    for node in comparison.cvdump_analysis.nodes:
        if node.node_type == EntityType.FUNCTION and node.addr:
            procedure_names[node.addr] = node.name()
            if node.confirmed_size:
                rebuilt_sizes[node.addr].add(node.confirmed_size)
        elif node.node_type == EntityType.DATA and node.addr:
            data_nodes[node.addr] = node
    for record in comparison.cvdump_analysis.parser.globals:
        debug_records[record.section, record.offset].append(record)
    matches = list(db.get_matches())
    pairs = {match.orig_addr: match.recomp_addr for match in matches}
    reverse = {match.recomp_addr: match.orig_addr for match in matches}
    symbols = {
        match.get("symbol"): match
        for match in matches
        if match.get("symbol") in CONSTRUCTORS
        or match.get("symbol")
        in {
            "___xc_a",
            "___xc_z",
            "_atexit",
        }
    }
    if not {"___xc_a", "___xc_z", "_atexit"}.issubset(symbols):
        return
    observed = []
    for side, image, entries in zip(
        ImageId,
        (original, rebuilt),
        (original_entries, rebuilt_sizes),
    ):
        bounds = tuple(symbols[name].addr(side) for name in ("___xc_a", "___xc_z"))
        constructors = {
            symbols[name].addr(side): width
            for name, width in CONSTRUCTORS.items()
            if name in symbols
        }
        deletes = {
            match.addr(side)
            for match in matches
            if match.name == "MSVCR100.dll::??3@YAXPAX@Z"
            and match.entity_type in {EntityType.IMPORT, EntityType.IMPORT_THUNK}
        }
        observed.append(
            independent_objects(
                list(
                    initializers(
                        image,
                        bounds,
                        entries,
                        constructors,
                        symbols["_atexit"].addr(side),
                        deletes,
                    )
                )
            )
        )

    def compatible(old, new):
        return pairs.get(old, new) == new and reverse.get(new, old) == old

    object_pairs = {
        match.orig_addr: match.recomp_addr
        for match in matches
        if match.entity_type == EntityType.DATA
        and match.size(ImageId.ORIG) == match.size(ImageId.RECOMP) == STRING_SIZE
    }
    native_map_owners = {}
    for record in observed[ImageId.RECOMP]:
        init_name = procedure_names.get(record.entry) or ""
        node = data_nodes.get(record.object_address)
        if (
            node is not None
            and init_name.replace("initializer for", "atexit destructor for")
            == procedure_names.get(record.destructor)
            and verified_native_map_tag(
                record,
                init_name,
                node,
                debug_records[node.section, node.offset],
                comparison.types.keys,
            )
        ):
            native_map_owners[record.object_address] = (
                init_name.split("::`dynamic initializer", 1)[0]
                .removeprefix("Map::")
                .removesuffix("XmlTags")
            )
    caller_pairs = {
        old: new
        for old, new in caller_owned_objects(
            (original, rebuilt),
            observed,
            matches,
            native_map_owners,
            original_reader=PeFunctionReader(
                db, comparison.orig_bin, ImageId.ORIG, pe=original
            ),
            rebuilt_reader=PeFunctionReader(
                db, comparison.recomp_bin, ImageId.RECOMP, pe=rebuilt
            ),
        ).items()
        if compatible(old, new)
    }
    object_pairs.update(caller_pairs)
    for left, right in unique_pairs(*observed, object_pairs):
        if not all(
            compatible(a, b)
            for a, b in (
                (left.entry, right.entry),
                (left.destructor, right.destructor),
                (left.object_address, right.object_address),
            )
        ):
            continue
        init_name = procedure_names.get(right.entry) or ""
        dtor_name = procedure_names.get(right.destructor) or ""
        if "dynamic initializer for" not in init_name:
            continue
        if init_name.replace("initializer for", "atexit destructor for") != dtor_name:
            continue
        obj = db.get(ImageId.RECOMP, right.object_address, exact=True)
        if obj is None or obj.entity_type != EntityType.DATA:
            continue
        typed = None
        try:
            key = CvdumpTypeKey(obj.get("data_type", 0))
            definition = comparison.types.keys.get(key, {})
            typed = comparison.types.get(definition.get("modifies", key))
        except (CvdumpIntegrityError, CvdumpKeyError, TypeError):
            pass
        if not (
            typed is not None
            and typed.name == "Hector::GString"
            and typed.size == obj.size(ImageId.RECOMP) == STRING_SIZE
        ):
            node = data_nodes.get(right.object_address)
            if (
                node is None
                or caller_pairs.get(left.object_address) != right.object_address
                or not verified_native_map_tag(
                    right,
                    init_name,
                    node,
                    debug_records[node.section, node.offset],
                    comparison.types.keys,
                )
            ):
                continue
        yield left, right, init_name, dtor_name


def color_guard_paths(reader, parent, sites, constructor, scoped_colors):
    """Find four guarded constructor uses and their allocated guard cells."""
    start = parent.addr(reader.side)
    size = parent.size(reader.side)
    body = reader.image.read(start, size)
    fields = set()
    guards = set()
    owners = set()
    for bit, (test, obj, call) in enumerate(sites):
        mask = 1 << bit
        branch = test + (5 if bit else 4)
        write = branch + 4
        if not 11 <= test < write + 4 < obj < call - 1 < call + 4 <= size:
            return None
        if bit:
            if (
                body[test - 2 : test] != b"\xf6\x05"
                or body[test + 4] != mask
                or body[write - 2 : write] != b"\x83\x0d"
                or body[write + 4] != mask
            ):
                return None
        elif (
            body[test - 11 : test] != bytes.fromhex("b801000000 89442414 8405")
            or body[write - 2 : write] != b"\x09\x05"
        ):
            return None
        if (
            body[branch] != 0x75
            or not call + 4 <= branch + 2 + body[branch + 1] < size
            or body[branch + 1] >= 128
            or body[obj - 1] != 0xB9
            or body[call - 1] != 0xE8
            or relative_target(start, body, call) != constructor.addr(reader.side)
            or not all(start + offset in reader.fixups for offset in (test, write, obj))
        ):
            return None
        fields.update((start + test, start + write))
        guards.update((u32(body, test), u32(body, write)))
        owner = u32(body, obj)
        data = reader.db.get(reader.side, owner, exact=True)
        if (
            data is None
            or not data.matched
            or data.entity_type != EntityType.DATA
            or data.size(reader.side) != 16
            or data.recomp_addr not in scoped_colors
            or not zero_static_storage(reader, owner, 16)
        ):
            return None
        owners.add(owner)
    if len(guards) != 1 or len(owners) != 4:
        return None
    guard = guards.pop()
    if not zero_static_storage(reader, guard, 4):
        return None
    return guard, fields


def color_guard_cleanup(reader, parent, guard):
    from reccmp.analysis.funcinfo import find_eh_handlers, function_eh_handler

    eh = function_eh_handler(
        reader.image,
        parent.addr(reader.side),
        parent.size(reader.side),
        dict(find_eh_handlers(reader.image)),
    )
    if eh is None or len(eh[2].unwinds) != 8:
        return None
    fields = set()
    for bit, action in enumerate(eh[2].unwinds[4:]):
        operands = guard_clear_operands(reader, action.action_addr, guard, 1 << bit)
        if operands is None:
            return None
        fields.update(operands)
    return fields


def guard_clear_operands(reader, address, guard, mask):
    cell = struct.pack("<I", guard)
    pattern = (
        b"\xa1" + cell + bytes((0x83, 0xE0, 0xFF ^ mask)) + b"\xa3" + cell + b"\xc3"
    )
    fields = {address + 1, address + 9}
    if (
        address
        and reader.image.read(address, len(pattern)) == pattern
        and set(reader.fixups_in(address, address + len(pattern))) == fields
    ):
        return fields
    return None


def buffer_initializer_operands(reader, parent, offset):
    prefix = bytes.fromhex("bb01000000 89742434 894c243c 89542440 89442438")
    if offset < len(prefix) or offset + 53 > parent.size(reader.side):
        return None
    start = parent.addr(reader.side) + offset
    code = reader.image.read(start, 53)
    pointers = {start + step for step in (2, 10, 20, 41)}
    if (
        len(code) != 53
        or reader.image.read(start - len(prefix), len(prefix)) != prefix
        or code[:2] != b"\x84\x1d"
        or code[6] != 0x75
        or not 51 <= code[7] < 128
        or offset + 8 + code[7] >= parent.size(reader.side)
        or code[8:10] != b"\x09\x1d"
        or code[14:20] != b"\x68\x00\x04\x00\x00\xb9"
        or code[24:36] != bytes.fromhex("c784248c00000000000000 e8")
        or code[40] != 0x68
        or code[45] != 0xE8
        or code[50:] != b"\x83\xc4\x04"
        or set(reader.fixups_in(start, start + len(code))) != pointers
        or u32(code, 2) != u32(code, 10)
    ):
        return None
    return (
        u32(code, 2),
        u32(code, 20),
        u32(code, 41),
        relative_target(start, code, 36),
        relative_target(start, code, 46),
    )


def apply_buffer_guard(comparison, rows):
    """Match the guard of a function-scoped GIOBuffer and its exit registration."""
    from reccmp.analysis.funcinfo import find_eh_handlers, function_eh_handler

    from .object_match import PeFunctionReader

    selected = [
        (address, tuple(int(value, 16) for value in proof.groups()))
        for address, row in rows.items()
        if row["type"] == "global"
        and row["size"] == "4"
        and (proof := BUFFER_GUARD.fullmatch(row["evidence"]))
    ]
    if not selected:
        return
    db = comparison._db
    readers = tuple(
        PeFunctionReader(db, image, side)
        for side, image in zip(ImageId, (comparison.orig_bin, comparison.recomp_bin))
    )
    buffers = {
        node.addr
        for node in comparison.cvdump_analysis.nodes
        if node.node_type == EntityType.DATA
        and node.data_type is not None
        and node.data_type.name == "Hector::GIOBuffer"
        and node.confirmed_size == 40
    }
    for guard, (owner, operand, obj, thunk) in selected:
        parent = db.get(ImageId.ORIG, owner, exact=True)
        if (
            parent is None
            or not parent.matched
            or not all(parent.size(s) for s in ImageId)
        ):
            continue
        offset = operand - 2
        if offset < 0:
            continue
        left, right = (reader.read(parent) for reader in readers)
        if not same_relocation_layout(left, right) or any(
            a[3] is not None and b[3] is not None and a[3] != b[3]
            for a, b in zip(left.relocations, right.relocations)
        ):
            continue
        paths = [
            buffer_initializer_operands(reader, parent, offset) for reader in readers
        ]
        if (
            not all(paths)
            or paths[0][:3] != (guard, obj, thunk)
            or paths[1][1] not in buffers
        ):
            continue
        new_guard = paths[1][0]
        ctor, atexit = paths[0][3:]
        identities = (
            (obj, paths[1][1], None, EntityType.DATA, 40),
            (thunk, paths[1][2], None, EntityType.FUNCTION, 10),
            (
                ctor,
                paths[1][3],
                "??0GIOBuffer@Hector@@QAE@H@Z",
                EntityType.FUNCTION,
                None,
            ),
            (atexit, paths[1][4], "_atexit", EntityType.FUNCTION, None),
        )
        if any(
            (entity := db.get(ImageId.ORIG, old, exact=True)) is None
            or entity.recomp_addr != new
            or entity.entity_type != kind
            or symbol is not None
            and entity.get("symbol") != symbol
            or size is not None
            and any(entity.size(s) != size for s in ImageId)
            for old, new, symbol, kind, size in identities
        ):
            continue
        exit_match = db.get(ImageId.ORIG, thunk, exact=True)
        if not readers[0].read(exit_match).is_exact(readers[1].read(exit_match)):
            continue
        targets = []
        for reader, path in zip(readers, paths):
            address = exit_match.addr(reader.side)
            code = reader.image.read(address, 10)
            if (
                code[:1] != b"\xb9"
                or code[5:6] != b"\xe9"
                or u32(code, 1) != path[1]
                or list(reader.fixups_in(address, address + 10)) != [address + 1]
            ):
                break
            targets.append(relative_target(address, code, 6))
        if len(targets) != 2:
            continue
        destructor = db.get(ImageId.ORIG, targets[0], exact=True)
        if (
            destructor is None
            or destructor.get("symbol") != "??1GIOBuffer@Hector@@QAE@XZ"
            or destructor.recomp_addr != targets[1]
        ):
            continue
        for reader, target in zip(readers, (guard, new_guard)):
            start = parent.addr(reader.side)
            info = function_eh_handler(
                reader.image,
                start,
                parent.size(reader.side),
                dict(find_eh_handlers(reader.image)),
            )
            if info is None or not info[2].unwinds:
                break
            clear = guard_clear_operands(
                reader, info[2].unwinds[0].action_addr, target, 1
            )
            refs = {
                field
                for field in reader.fixups
                if reader.image.read(field, 4) == struct.pack("<I", target)
            }
            if (
                not zero_static_storage(reader, target, 4)
                or clear is None
                or refs != clear | {start + operand, start + operand + 8}
            ):
                break
        else:
            new = db.get(ImageId.RECOMP, new_guard, exact=True)
            old = db.get(ImageId.ORIG, guard, exact=True)
            if (
                new is not None
                and new.entity_type == EntityType.DATA
                and new.name == "$S1"
                and new.size(ImageId.RECOMP) == 4
                and not new.matched
                and (old is None or not old.matched)
            ):
                with db.batch() as batch:
                    batch.set(
                        ImageId.ORIG, guard, type=EntityType.DATA, size=4, name=new.name
                    )
                    batch.match(guard, new_guard)


def apply_color_guards(comparison, rows):
    """Bind a local-static guard only through its owning ctor and unwind paths."""
    from .object_match import PeFunctionReader

    selected = [
        (address, proof.groups())
        for address, row in rows.items()
        if row["type"] == "global"
        and int(row["size"] or "0", 0) == 4
        and (proof := COLOR_GUARD.fullmatch(row["evidence"]))
    ]
    if not selected:
        return
    db = comparison._db
    readers = tuple(
        PeFunctionReader(db, image, side)
        for side, image in zip(ImageId, (comparison.orig_bin, comparison.recomp_bin))
    )
    ctor = proven_color_constructors(db, readers).get(16)
    if ctor is None:
        return
    colors = [
        node.addr
        for node in comparison.cvdump_analysis.nodes
        if node.node_type == EntityType.DATA
        and node.addr
        and color_storage_type(comparison.types, node, 16, 16)
    ]
    for original_guard, (owner, offsets) in selected:
        parent = db.get(ImageId.ORIG, int(owner, 16), exact=True)
        if (
            parent is None
            or not parent.matched
            or not all(parent.size(side) for side in ImageId)
        ):
            continue
        decorated = parent.get("symbol", "")
        qualified = "::".join(reversed(decorated.partition("@@")[0][1:].split("@")))
        scoped_colors = {
            addr
            for addr in colors
            if (obj := db.get(ImageId.RECOMP, addr, exact=True)) is not None
            and obj.get("symbol") == f"{obj.name}___{qualified}"
        }
        left, right = (reader.read(parent) for reader in readers)
        if not same_relocation_layout(left, right) or any(
            a[3] is not None and b[3] is not None and a[3] != b[3]
            for a, b in zip(left.relocations, right.relocations)
        ):
            continue
        sites = [
            tuple(int(value, 16) for value in item[1:].split("/"))
            for item in offsets.split()
        ]
        paths = [
            color_guard_paths(r, parent, sites, ctor, scoped_colors) for r in readers
        ]
        if not all(paths) or paths[0][0] != original_guard:
            continue
        for reader, (guard, fields) in zip(readers, paths):
            cleanups = color_guard_cleanup(reader, parent, guard)
            if cleanups is None:
                break
            references = {
                field
                for field in reader.fixups
                if reader.image.read(field, 4) == struct.pack("<I", guard)
            }
            if references != fields | cleanups:
                break
        else:
            updated = db.get(ImageId.RECOMP, paths[1][0], exact=True)
            previous = db.get(ImageId.ORIG, original_guard, exact=True)
            if (
                updated is not None
                and updated.entity_type == EntityType.DATA
                and updated.name == "$S1"
                and updated.size(ImageId.RECOMP) == 4
                and (not updated.matched and (previous is None or not previous.matched))
            ):
                with db.batch() as batch:
                    batch.set(
                        ImageId.ORIG,
                        original_guard,
                        type=EntityType.DATA,
                        size=4,
                        name=updated.name,
                    )
                    batch.match(original_guard, updated.recomp_addr)


def private_guard_uses(reader, parent, guard, offsets, body):
    """Verify all references to a private guard without an EH rollback."""
    start = parent.addr(reader.side)
    if not zero_static_storage(reader, guard, 4):
        return False
    fields = {start + offset for offset in offsets}
    if len(fields) != len(offsets) or {
        field
        for field in reader.fixups
        if guard <= u32(reader.image.read(field, 4), 0) < guard + 4
    } != fields:
        return False
    if len(offsets) == 2 and (offsets[0] - 2, 6) in body.instructions:
        # VC10 may test the low bit with AL and set it with EAX. A saved
        # register can follow MOV EAX,1 and FLDZ can precede the OR.
        test, store = offsets
        insns = dict(body.instructions)
        if insns.get(store - 2) != 6 or insns.get(test + 4) != 2:
            return False
        load = test - 7
        if insns.get(test - 3) == 1 and reader.image.read(start + test - 3, 1) in (
            b"\x53", b"\x55", b"\x56", b"\x57"
        ):
            load -= 1
        if store == test + 10 and insns.get(test + 6) == 2:
            if reader.image.read(start + test + 6, 2) != b"\xd9\xee":
                return False
        elif store != test + 8:
            return False
        branch, distance = struct.unpack("Bb", reader.image.read(start + test + 4, 2))
        target = test + 6 + distance
        return (
            insns.get(load) == 5
            and reader.image.read(start + load, 5) == b"\xb8\x01\x00\x00\x00"
            and reader.image.read(start + test - 2, 2) == b"\x84\x05"
            and branch == 0x75
            and target > store + 4
            and target in insns
            and reader.image.read(start + store - 2, 2) == b"\x09\x05"
        )
    return all(
        (offset - 1, 5) in body.instructions
        and reader.image.read(start + offset - 1, 1) == (b"\xa1" if i == 0 else b"\xa3")
        for i, offset in enumerate(offsets)
    )


def rollback_guard_uses(reader, parent, guard, offsets, body):
    """Prove the TEST/OR guard and its only other user, the owner's EH rollback."""
    from reccmp.analysis.funcinfo import handler_funcinfo

    if len(offsets) != 2 or not zero_static_storage(reader, guard, 4):
        return False
    test, store = offsets
    start = parent.addr(reader.side)
    if (
        store != test + 8
        or (test - 7, 5) not in body.instructions
        or (test - 2, 6) not in body.instructions
        or (store - 2, 6) not in body.instructions
        or reader.image.read(start + test - 7, 7) != bytes.fromhex("bb01000000 841d")
        or reader.image.read(start + test + 4, 1) != b"\x75"
        or reader.image.read(start + store - 2, 2) != b"\x09\x1d"
        or reader.image.read(start, 3) != b"\x6a\xff\x68"
        or start + 3 not in reader.fixups
        or reader.exceptions is None
    ):
        return False
    handler = u32(reader.image.read(start + 3, 4), 0)
    tails = reader.exceptions.tails.get(reader.side, {})
    metadata = handler_funcinfo(reader.image, handler, tails) if tails else None
    if not metadata or len(metadata[1].unwinds) != 1:
        return False
    action = metadata[1].unwinds[0].action_addr
    address = struct.pack("<I", guard)
    if not action or reader.image.read(action, 14) != (
        b"\xa1" + address + b"\x83\xe0\xfe\xa3" + address + b"\xc3"
    ):
        return False
    return {
        field
        for field in reader.fixups
        if guard <= u32(reader.image.read(field, 4), 0) < guard + 4
    } == {start + test, start + store, action + 1, action + 9}


def apply_private_guards(comparison, rows):
    """Bind a private compiler guard when it closes the owner's only missing references."""
    from reccmp.compare.db import ReccmpMatch

    from .object_match import PeFunctionReader

    readers = None
    db = comparison._db
    for guard, row in rows.items():
        if (
            row["type"] != "global"
            or row["size"] != "4"
            or not (proof := PRIVATE_GUARD.fullmatch(row["evidence"]))
        ):
            continue
        owner = db.get(ImageId.ORIG, int(proof[1], 16), exact=True)
        if not owner or not owner.matched or not all(owner.size(side) for side in ImageId):
            continue
        if readers is None:
            readers = tuple(
                PeFunctionReader(db, image, side)
                for side, image in zip(ImageId, (comparison.orig_bin, comparison.recomp_bin))
            )
        offsets = [int(value, 16) for value in proof[2].split("/")]
        left, right = (reader.read(owner) for reader in readers)
        refs = matching_reference_targets(readers, owner, left, right)
        if not refs:
            continue
        destination = next(
            (b for a, b, offset in refs if a == guard and offset == offsets[0]), None
        )
        if destination is None:
            continue
        old = db.get(ImageId.ORIG, guard, exact=True)
        new = db.get(ImageId.RECOMP, destination, exact=True)
        if (
            (old is not None and old.matched)
            or new is None
            or new.matched
            or new.entity_type != EntityType.DATA
            or new.size(ImageId.RECOMP) != 4
            or not re.fullmatch(r"\$S\d+", new.name or "")
        ):
            continue
        guards = guard, destination
        expected = [(guard, destination, offset) for offset in offsets]
        if refs == expected:
            if not all(
                private_guard_uses(reader, owner, address, offsets, body)
                for reader, address, body in zip(readers, guards, (left, right))
            ):
                continue
        else:
            # The unresolved guard also prevents comparison of the exception
            # handler. Re-read the complete owner and EH graph with only this
            # proposed pair, then require both images' rollback signatures.
            if refs[1:] != expected or refs[0][2] != 3:
                continue
            pair = ReccmpMatch(
                *guards, {"type": EntityType.DATA, "orig_size": 4, "recomp_size": 4}
            )
            overlay = PairOverlay(db, (pair,))
            trial = [
                PeFunctionReader(overlay, r.image, r.side, pe=r.pe, fixups=r.fixups)
                for r in readers
            ]
            bodies = [reader.read(owner) for reader in trial]
            if not bodies[0].is_exact(bodies[1]) or not all(
                rollback_guard_uses(reader, owner, address, offsets, body)
                for reader, address, body in zip(trial, guards, bodies)
            ):
                continue
        with db.batch() as batch:
            batch.set(ImageId.ORIG, guard, type=EntityType.DATA, size=4, name=new.name)
            batch.match(guard, destination)


def apply_crt_pairs(comparison, frozen_rows):
    """Apply currently proven CRT relationships for explicitly mapped IDA extents."""

    apply_initialized_objects(comparison, frozen_rows)
    apply_color_guards(comparison, frozen_rows)
    apply_buffer_guard(comparison, frozen_rows)
    apply_private_guards(comparison, frozen_rows)

    def selected(address, prefix, size, name):
        row = frozen_rows.get(address, {})
        return (
            row.get("type") == "function"
            and row.get("evidence", "").startswith(f"{prefix}: {name}; ")
            and int(row["size"], 0) == size
        )

    if not any(
        row.get("evidence", "").startswith(INITIALIZER_NOTE + ": ")
        for row in frozen_rows.values()
    ):
        return
    db = comparison._db
    with db.batch() as batch:
        for left, right, init_name, dtor_name in proved_pairs(comparison):
            if not selected(
                left.entry, INITIALIZER_NOTE, 27, init_name
            ) or not selected(
                left.destructor, DESTRUCTOR_NOTE, left.destructor_size, dtor_name
            ):
                continue
            for old, new, size, name in (
                (left.entry, right.entry, 27, init_name),
                (left.destructor, right.destructor, left.destructor_size, dtor_name),
            ):
                batch.set(
                    ImageId.ORIG, old, type=EntityType.FUNCTION, size=size, name=name
                )
                batch.match(old, new)
            obj = db.get(ImageId.RECOMP, right.object_address, exact=True)
            batch.set(
                ImageId.ORIG,
                left.object_address,
                type=EntityType.DATA,
                size=STRING_SIZE,
                name=obj.name,
            )
            batch.set(ImageId.RECOMP, right.object_address, size=STRING_SIZE)
            batch.match(left.object_address, right.object_address)
            # The constructor overload establishes the literal width even when
            # a stripped UTF-16 literal initially looked like one ASCII byte.
            kind = EntityType.WIDECHAR if left.char_width == 2 else EntityType.STRING
            text = db.get(ImageId.RECOMP, right.string_address, exact=True)
            current = db.get(ImageId.ORIG, left.string_address, exact=True)
            if (
                left.string_address not in frozen_rows
                and text is not None
                and text.entity_type == kind
                and text.size(ImageId.RECOMP) == len(left.string)
                and (
                    current is None
                    or current.recomp_addr in {None, right.string_address}
                )
            ):
                batch.set(
                    ImageId.ORIG,
                    left.string_address,
                    type=kind,
                    size=len(left.string),
                    name=text.name,
                )


def color_initializer_references(
    readers, procedure, constructor, old, new, size, element_size=4
):
    before, after = (reader.read(procedure) for reader in readers)
    refs = matching_reference_targets(readers, procedure, before, after)
    assignments = {lhs - old for lhs, _, _ in refs}
    fields = {field[:3] for field in before.relocations}
    if len(refs) != len(assignments) or assignments != set(
        range(0, size, element_size)
    ):
        return False
    for lhs, rhs, offset in refs:
        if lhs - old != rhs - new or (offset, 4, "absolute") not in fields:
            return False
        for reader, target in zip(readers, (lhs, rhs)):
            entity = reader.db.get(reader.side, target, exact=True)
            if entity is not None and entity.matched:
                return False
            if element_size == 16:
                start = procedure.addr(reader.side)
                code = reader.image.read(start, procedure.size(reader.side))
                if (
                    size != 16
                    or len(code) != 33
                    or offset != 10
                    or code[:10] + code[14:28] + code[32:]
                    not in REAL_COLOR_INITIALIZERS
                    or relative_target(start, code, 28) != constructor.addr(reader.side)
                ):
                    return False
                continue
            address = procedure.addr(reader.side) + offset - 1
            data = reader.image.read(address, 10)
            if (
                len(data) != 10
                or data[0] != 0xB9
                or data[5] != 0xE8
                or relative_target(address, data, 6) != constructor.addr(reader.side)
            ):
                return False
    return True


def color_storage_type(types, node, size, element_size=4):
    if node.confirmed_size != size or node.data_type is None:
        return False
    definition = types.keys.get(node.data_type.key, {})
    element_type = definition.get("array_type")
    color_name = (
        "Hector::GColorRGBInt" if element_size == 4 else "Hector::GColorRGBReal"
    )
    if element_type is None:
        return size == element_size and node.data_type.name == color_name
    try:
        element = types.get(element_type)
    except (CvdumpIntegrityError, CvdumpKeyError):
        return False
    return (
        size % element_size == 0
        and element.name == color_name
        and element.size == element_size
    )


def proven_color_constructors(db, readers):
    matches = defaultdict(list)
    for match in db.get_matches():
        if match.get("symbol") in {COLOR_CONSTRUCTOR, REAL_COLOR_CONSTRUCTOR}:
            matches[match.get("symbol")].append(match)
    constructors = {}
    for width, name, body in (
        (4, COLOR_CONSTRUCTOR, COLOR_CONSTRUCTOR_BODY),
        (16, REAL_COLOR_CONSTRUCTOR, REAL_COLOR_CONSTRUCTOR_BODY),
    ):
        if len(matches[name]) == 1 and all(
            matches[name][0].size(reader.side) == len(body)
            and reader.image.read(matches[name][0].addr(reader.side), len(body)) == body
            for reader in readers
        ):
            constructors[width] = matches[name][0]
    return constructors


def apply_initialized_objects(comparison, rows):
    """Bind writable color objects through their proven CRT initialization."""
    from reccmp.compare.db import ReccmpMatch

    from .object_match import PeFunctionReader

    selected = [
        (address, row, proof.groups())
        for address, row in rows.items()
        if row["type"] == "global"
        and (proof := INITIALIZED_OBJECT.fullmatch(row["evidence"]))
    ]
    if not selected:
        return
    db = comparison._db
    readers = tuple(
        PeFunctionReader(db, image, side)
        for side, image in zip(ImageId, (comparison.orig_bin, comparison.recomp_bin))
    )
    matches = {
        match.get("symbol"): match
        for match in db.get_matches()
        if match.get("symbol") in {"___xc_a", "___xc_z"}
    }
    if not {"___xc_a", "___xc_z"} <= matches.keys():
        return
    constructors = proven_color_constructors(db, readers)
    slots = []
    for reader in readers:
        begin, end = (
            matches[name].addr(reader.side) for name in ("___xc_a", "___xc_z")
        )
        if begin >= end or (end - begin) % 4:
            return
        slots.append(
            Counter(
                u32(reader.image.read(offset, 4), 0)
                for offset in reader.fixups_in(begin + 4, end)
                if (offset - begin) % 4 == 0
            )
        )
    objects, initializers_by_name = {}, defaultdict(list)
    for node in comparison.cvdump_analysis.nodes:
        if node.addr is None or not node.confirmed_size:
            continue
        if node.node_type == EntityType.DATA:
            objects[node.addr] = node
        elif node.node_type == EntityType.FUNCTION and slots[1][node.addr] == 1:
            _scope, mark, name = (node.name() or "").partition(
                "dynamic initializer for '"
            )
            if mark and name.endswith("''"):
                initializers_by_name[name[:-2]].append(node)

    candidates = {}
    for address, row, (caller, operand, name, init, extent) in selected:
        caller, operand, init = (int(value, 16) for value in (caller, operand, init))
        extent, size = int(extent), int(row["size"], 0)
        parent = db.get(ImageId.ORIG, caller, exact=True)
        if (
            not parent
            or not parent.matched
            or not all(parent.size(side) for side in ImageId)
        ):
            continue
        before, after = (reader.read(parent) for reader in readers)
        if not same_relocation_layout(before, after) or not any(
            (operand, 4, "absolute") == field[:3] for field in before.relocations
        ):
            continue
        old, new = operand_targets(readers, parent, operand, 4, "absolute")
        data = db.get(ImageId.RECOMP, new, exact=True)
        previous = db.get(ImageId.ORIG, old, exact=True)
        if (
            old != address
            or data is None
            or data.matched
            or previous is not None
            and previous.matched
            or data.entity_type != EntityType.DATA
            or (node := objects.get(new)) is None
            or node.name() != name
            or size <= 0
            or slots[0][init] != 1
            or original_extent(readers[0].pe, init, set(slots[0])).size != extent
        ):
            continue
        widths = [
            width
            for width in constructors
            if color_storage_type(comparison.types, node, size, width)
        ]
        if len(widths) != 1:
            continue
        width = widths[0]
        constructor = constructors[width]
        if any(
            not zero_static_storage(reader, addr, size)
            for reader, addr in zip(readers, (old, new))
        ):
            continue
        verified = []
        for node in initializers_by_name[name]:
            if node.confirmed_size != extent:
                continue
            procedure = ReccmpMatch(
                init,
                node.addr,
                {"name": node.name(), "orig_size": extent, "recomp_size": extent},
            )
            if color_initializer_references(
                readers, procedure, constructor, old, new, size, width
            ):
                verified.append(node.addr)
        if len(verified) == 1:
            candidates[old] = new, size, name

    destinations = Counter(new for new, _size, _name in candidates.values())
    with db.batch() as batch:
        for old, (new, size, name) in candidates.items():
            if destinations[new] == 1:
                batch.set(ImageId.ORIG, old, type=EntityType.DATA, size=size, name=name)
                batch.match(old, new)


def proposals(module, path, database):
    target = get_target(module)
    rows = read_target_map(path)
    comparison = comparison_for_map(module, path)
    ida_entries, _ = ida_layout(target.original, database)
    original_entries = {address: {size} for address, size, _ in ida_entries}
    count = 0
    for left, _, init_name, dtor_name in proved_pairs(comparison, original_entries):
        if left.entry in rows or left.destructor in rows:
            continue
        for address, size, note, name in (
            (left.entry, 27, INITIALIZER_NOTE, init_name),
            (left.destructor, left.destructor_size, DESTRUCTOR_NOTE, dtor_name),
        ):
            rows[address] = {
                "address": f"0x{address:x}",
                "type": "function",
                "size": size,
                "name": "",
                "symbol": "",
                "evidence": f"{note}: {name}; CRT table and static object ownership; IDA extent",
            }
        count += 1
    print(
        f"{module}: added {count} CRT GString initializer and destructor pairs",
        flush=True,
    )
    return [rows[address] for address in sorted(rows)]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("module", choices=targets())
    parser.add_argument("--map", type=Path)
    parser.add_argument("--ida-db", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    gc.disable()
    source = args.map or get_target(args.module).map
    if args.output.resolve() == source.resolve():
        parser.error("Choose a separate destination for candidate review")
    rows = proposals(args.module, source, args.ida_db)
    with args.output.open("w", encoding="utf-8", newline="") as stream:
        writer = csv.DictWriter(
            stream,
            fieldnames=("address", "type", "size", "name", "symbol", "evidence"),
            escapechar="\\",
            doublequote=False,
            lineterminator="\n",
        )
        writer.writeheader()
        writer.writerows(rows)


if __name__ == "__main__":
    main()
