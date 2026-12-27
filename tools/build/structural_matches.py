"""Propose function identities from independently bounded PE and PDB procedures."""

from __future__ import annotations

import argparse
import csv
import gc
from bisect import bisect_left
from collections import Counter, defaultdict
from dataclasses import dataclass
from difflib import SequenceMatcher
from operator import attrgetter
from pathlib import Path

from iced_x86 import (
    Decoder,
    FlowControl,
    InstructionInfoFactory,
    Mnemonic,
    OpAccess,
    OpKind,
    Register,
    RegisterExt,
)
from pydemumble import demangle
from reccmp.types import EntityType, ImageId

from .bootstrap_matches import relocations
from .compare_functions import read_target_map
from .pe import PeImage
from .project import get_target
from .target_map import (
    comparison_for_map,
    executable,
    ida_layout,
    pdb_symbols,
    rtti_vtables,
)


@dataclass
class Body:
    address: int
    size: int
    name: str
    atoms: tuple[bytes, ...]
    opcodes: tuple[tuple[int, ...], ...]
    exact_shape: tuple[tuple[bytes, tuple[tuple[str, int, int], ...]], ...] | None
    references: dict[int, dict[tuple[str, int, int], int]]


def bodies(image, procedures):
    fixups = sorted(relocations(image))
    for address, size, name in procedures:
        if size < 24 or not executable(image, address + size - 1):
            continue
        data = image.read_va(address, size)
        decoder = Decoder(32, data, ip=address)
        atoms, opcodes, normalized, references = [], [], [], {}
        relocation = bisect_left(fixups, address)
        complete = True
        for instruction in decoder:
            if instruction.is_invalid:
                complete = False
                break
            start = instruction.ip - address
            raw = data[start : instruction.next_ip - address]
            masked = bytearray(raw)
            targets = {}
            fields = decoder.get_constant_offsets(instruction)
            absolute_fields = {
                offset
                for offset, width in (
                    (fields.displacement_offset, fields.displacement_size),
                    (fields.immediate_offset, fields.immediate_size),
                    (fields.immediate_offset2, fields.immediate_size2),
                )
                if width == 4
            }
            while relocation < len(fixups) and fixups[relocation] < instruction.next_ip:
                offset = fixups[relocation] - instruction.ip
                if offset in absolute_fields and 0 <= offset <= len(raw) - 4:
                    targets["absolute", offset, 4] = int.from_bytes(
                        raw[offset : offset + 4], "little"
                    )
                    masked[offset : offset + 4] = bytes(4)
                else:
                    complete = False
                relocation += 1
            branch = instruction.op0_kind in (
                OpKind.NEAR_BRANCH16,
                OpKind.NEAR_BRANCH32,
            )
            if branch:
                target = instruction.near_branch_target
                if not address <= target < address + size:
                    field = "relative", fields.immediate_offset, fields.immediate_size
                    targets[field] = target
                    masked[
                        fields.immediate_offset : fields.immediate_offset
                        + fields.immediate_size
                    ] = bytes(fields.immediate_size)
            normalized.append((bytes(masked), tuple(sorted(targets))))
            if branch:
                masked[
                    fields.immediate_offset : fields.immediate_offset
                    + fields.immediate_size
                ] = bytes(fields.immediate_size)
            if raw in (b"\xcc", b"\x90", b"\x8b\xff", b"\x8d\x49\x00"):
                continue
            if targets:
                references[len(atoms)] = targets
            atoms.append(bytes(masked))
            opcodes.append(
                (
                    instruction.code,
                    instruction.op0_kind,
                    instruction.op1_kind,
                    bool(instruction.memory_index),
                    bool(instruction.memory_base),
                    bool(instruction.segment_prefix),
                )
            )
        if len(atoms) >= 8 and (complete or len(atoms) >= 30):
            yield Body(
                address,
                size,
                name,
                tuple(atoms),
                tuple(opcodes),
                tuple(normalized) if complete else None,
                references,
            )


def unique_shapes(left, right):
    def index(bodies):
        result = defaultdict(list)
        for body in bodies:
            if body.exact_shape is not None:
                result[body.exact_shape].append(body)
        return result

    right_shapes = index(right)
    for shape, originals in index(left).items():
        rebuilt = right_shapes.get(shape, ())
        if len(originals) == len(rebuilt) == 1:
            yield originals[0], rebuilt[0]


def structural_votes(left, right, shape, minimum_size):
    def index(bodies):
        result = defaultdict(set)
        for body in bodies:
            if body.size < minimum_size:
                continue
            sequence = shape(body)
            for i in range(len(sequence) - 6):
                result[sequence[i : i + 7]].add(body.address)
        return result

    left_ngrams, right_ngrams = index(left), index(right)
    forward, reverse = defaultdict(Counter), defaultdict(Counter)
    for key, origins in left_ngrams.items():
        destinations = right_ngrams.get(key, ())
        if len(origins) > 4 or not 1 <= len(destinations) <= 4:
            continue
        for source in origins:
            for destination in destinations:
                forward[source][destination] += 1
                reverse[destination][source] += 1
    return forward, reverse


def leader(counts):
    top = counts.most_common(2)
    if len(top) == 1 or top[0][1] >= 1.4 * top[1][1]:
        return top[0]
    return None


def aligned_references(left, right, alignment):
    for old_index, new_index, count in alignment.get_matching_blocks():
        for offset in range(count):
            original = left.references.get(old_index + offset, {})
            rebuilt = right.references.get(new_index + offset, {})
            for field in original.keys() & rebuilt.keys():
                yield original[field], rebuilt[field]


def reference_evidence(left, right, alignment, left_pairs, right_pairs):
    agreements, disagreements = set(), set()
    for old, new in aligned_references(left, right, alignment):
        if left_pairs.get(old) == new:
            agreements.add(old)
        elif old in left_pairs or new in right_pairs:
            disagreements.add((old, new))
    return len(agreements), len(disagreements)


def shared_targets(left, right, left_pairs):
    old_targets = {
        left_pairs[target]
        for references in left.references.values()
        for target in references.values()
        if target in left_pairs
    }
    return len(
        old_targets.intersection(
            target
            for references in right.references.values()
            for target in references.values()
        )
    )


def structural_pairs(original, rebuilt, shape, minimum_size):
    forward, reverse = structural_votes(
        original.values(), rebuilt.values(), shape, minimum_size
    )
    for old_address, destinations in forward.items():
        best = leader(destinations)
        if best is None:
            continue
        new_address, votes = best
        if leader(reverse[new_address]) == (old_address, votes):
            yield original[old_address], rebuilt[new_address], votes


def caller_pairs(original, rebuilt, fixed, occupied):
    """Use multiple named callers to identify a callee with changed code."""
    evidence = defaultdict(set)
    for old_address, new_address in fixed.items():
        left, right = original.get(old_address), rebuilt.get(new_address)
        if left is None or right is None or not left.references or not right.references:
            continue
        alignment = SequenceMatcher(None, left.atoms, right.atoms, autojunk=False)
        if alignment.quick_ratio() < 0.92 or alignment.ratio() < 0.92:
            continue
        for old, new in aligned_references(left, right, alignment):
            if (
                old in original
                and old not in fixed
                and new in rebuilt
                and new not in occupied
            ):
                evidence[old, new].add(old_address)
    forward, reverse = defaultdict(Counter), defaultdict(Counter)
    for (old, new), callers in evidence.items():
        forward[old][new] = reverse[new][old] = len(callers)
    for (old, new), callers in evidence.items():
        count = len(callers)
        if (
            count < 2
            or leader(forward[old]) != (new, count)
            or leader(reverse[new]) != (old, count)
        ):
            continue
        left, right = original[old], rebuilt[new]
        alignment = SequenceMatcher(None, left.opcodes, right.opcodes, autojunk=False)
        if alignment.quick_ratio() >= 0.8 and alignment.ratio() >= 0.8:
            yield left, right, sorted(callers)


def event_registration_pairs(original, rebuilt, matches):
    """Recover factory and callback identities from matched registration sites."""
    owners = {"SP2::GClient::RegisterElements", "SP2::GServer::Initialize"}
    fixed = {match.orig_addr: match.recomp_addr for match in matches}
    fixed_reverse = {new: old for old, new in fixed.items()}
    forward, reverse = defaultdict(set), defaultdict(set)
    observed = {}
    for owner in matches:
        if owner.name not in owners:
            continue
        left, right = original.get(owner.orig_addr), rebuilt.get(owner.recomp_addr)
        if left is None or right is None:
            continue
        alignment = SequenceMatcher(None, left.atoms, right.atoms, autojunk=False)
        agreements, disagreements = reference_evidence(
            left, right, alignment, fixed, fixed_reverse
        )
        if alignment.ratio() < 0.99 or agreements < 32 or disagreements:
            continue
        for old_index, new_index, count in alignment.get_matching_blocks():
            for offset in range(3, count - 3):
                source = left.references.get(old_index + offset, {})
                counterpart = right.references.get(new_index + offset, {})
                for field, old in source.items():
                    new = counterpart.get(field)
                    if (
                        field[0] != "absolute"
                        or old not in original
                        or new not in rebuilt
                    ):
                        continue
                    forward[old].add(new)
                    reverse[new].add(old)
                    observed[old, new] = left.address
    for (old, new), owner in observed.items():
        if len(forward[old]) != 1 or len(reverse[new]) != 1:
            continue
        left, right = original[old], rebuilt[new]
        name = right.name.split("(", 1)[0]
        factory = name.startswith("SP2::Event::") and name.endswith("::New")
        handler = name.startswith("SP2::") and name.rsplit("::", 1)[-1].startswith(
            "Handle"
        )
        if not (factory or handler):
            continue
        similarity = SequenceMatcher(
            None, left.opcodes, right.opcodes, autojunk=False
        ).ratio()
        if similarity >= (0.65 if factory else 0.8):
            yield left, right, owner, similarity


def proposals(module, path, database):
    target = get_target(module)
    rows = read_target_map(path)
    comparison = comparison_for_map(module, path)
    original_image, rebuilt_image = PeImage(target.original), PeImage(target.rebuilt)
    ida_entries, _ = ida_layout(target.original, database)
    publics, procedures = pdb_symbols(rebuilt_image, target.pdb)
    original = {body.address: body for body in bodies(original_image, ida_entries)}
    rebuilt = {
        body.address: body
        for body in bodies(
            rebuilt_image,
            (
                (address, procedure["size"], procedure["name"])
                for address, records in procedures.items()
                for procedure in [max(records, key=lambda item: item["size"])]
            ),
        )
    }
    existing = list(comparison._db.get_matches())
    fixed = {match.orig_addr: match.recomp_addr for match in existing}
    fixed_reverse = {new: old for old, new in fixed.items()}
    claimed = set(fixed.values())
    names = defaultdict(set)
    for address, symbols in publics.items():
        for name in symbols:
            names[name].add(address)
    procedure_names = defaultdict(set)
    for address, records in procedures.items():
        for procedure in records:
            procedure_names[procedure["name"]].add(address)

    def pair_available(left, right):
        return (
            left.address not in rows
            and left.address not in fixed
            and right.address not in claimed
        )

    def add(left, right, evidence, *, allow_folded=False):
        if not pair_available(left, right):
            return False
        entity = comparison._db.get(ImageId.RECOMP, right.address, exact=True)
        if (
            entity is None
            or entity.entity_type != EntityType.FUNCTION
            or entity.name is None
        ):
            return False
        aliases = sorted(
            symbol
            for symbol in set(publics.get(right.address, ()))
            if names[symbol] == {right.address}
            and not symbol.startswith(("$", "@ILT+", "__sp2_native_"))
        )
        if left.name in aliases:
            symbol = left.name
        elif len(aliases) == 1 or aliases and allow_folded:
            symbol = aliases[0]
        elif not aliases and procedure_names[entity.name] == {right.address}:
            symbol = ""
        else:
            return False
        if len(aliases) > 1 and symbol != left.name:
            evidence += f"; {len(aliases)} co-located PDB public aliases"
        rows[left.address] = {
            "address": f"0x{left.address:x}",
            "type": "function",
            "size": left.size,
            "name": demangle(symbol) or entity.name,
            "symbol": symbol,
            "evidence": evidence + "; original IDA bounds",
        }
        claimed.add(right.address)
        return True

    stats = Counter()
    for left, right in unique_shapes(original.values(), rebuilt.values()):
        if not pair_available(left, right):
            continue
        alignment = SequenceMatcher(None, left.atoms, right.atoms, autojunk=False)
        agreements, disagreements = reference_evidence(
            left, right, alignment, fixed, fixed_reverse
        )
        if disagreements:
            continue
        evidence = "unique full instruction shape with PE address operands masked"
        if agreements:
            evidence += f"; {agreements} mapped operand targets"
        if add(left, right, evidence, allow_folded=True):
            stats["unique shape functions"] += 1
            stats["unique shape bytes"] += left.size
            fixed[left.address] = right.address
            fixed_reverse[right.address] = left.address

    for left, right, votes in structural_pairs(
        original, rebuilt, attrgetter("atoms"), 50
    ):
        if not pair_available(left, right) or votes < max(
            24, 0.15 * min(len(left.atoms), len(right.atoms))
        ):
            continue
        alignment = SequenceMatcher(None, left.atoms, right.atoms, autojunk=False)
        if alignment.quick_ratio() < 0.85:
            continue
        similarity = alignment.ratio()
        agreements, disagreements = reference_evidence(
            left, right, alignment, fixed, fixed_reverse
        )
        if similarity < 0.85 or agreements < 2 or agreements <= disagreements:
            continue
        if similarity < 0.95 and agreements < 4:
            continue
        evidence = (
            f"reciprocal structural match ({similarity:.1%} instructions, "
            f"{votes} uncommon sequences, {agreements} mapped operand targets)"
        )
        if add(left, right, evidence):
            stats["anchored functions"] += 1
            stats["anchored bytes"] += left.size
            fixed[left.address] = right.address
            fixed_reverse[right.address] = left.address

    for left, right, votes in structural_pairs(
        original, rebuilt, attrgetter("opcodes"), 400
    ):
        if not pair_available(left, right) or votes < 40:
            continue
        common = shared_targets(left, right, fixed)
        if common < 5:
            continue
        alignment = SequenceMatcher(None, left.opcodes, right.opcodes, autojunk=False)
        if alignment.quick_ratio() < 0.72:
            continue
        similarity = alignment.ratio()
        agreements, disagreements = reference_evidence(
            left, right, alignment, fixed, fixed_reverse
        )
        if similarity < 0.72 or agreements < 4 or agreements <= disagreements:
            continue
        if similarity < 0.85 and (agreements < 8 or common < 10):
            continue
        evidence = (
            f"reciprocal opcode and operand structure ({similarity:.1%} instructions, "
            f"{votes} uncommon sequences, {agreements} aligned mapped targets, "
            f"{common} shared targets)"
        )
        if add(left, right, evidence):
            stats["opcode-anchored functions"] += 1
            stats["opcode-anchored bytes"] += left.size
            fixed[left.address] = right.address
            fixed_reverse[right.address] = left.address

    for left, right, callers in caller_pairs(original, rebuilt, fixed, claimed):
        evidence = (
            f"aligned references from {len(callers)} paired callers "
            f"(0x{callers[0]:x}, 0x{callers[1]:x}); matching callee opcode structure"
        )
        if add(
            left,
            right,
            evidence,
            allow_folded=left.exact_shape == right.exact_shape
            and left.exact_shape is not None,
        ):
            stats["caller-anchored functions"] += 1
            stats["caller-anchored bytes"] += left.size
    for left, right, owner, similarity in event_registration_pairs(
        original, rebuilt, existing
    ):
        evidence = (
            f"corresponding event registration at 0x{owner:x}; "
            f"{similarity:.1%} factory or handler opcode structure"
        )
        if add(left, right, evidence):
            stats["registered functions"] += 1
            stats["registered bytes"] += left.size
    print(f"{module}: {dict(stats)}", flush=True)
    return [rows[address] for address in sorted(rows)]


def verified_import_thunks(module, path, database):
    target = get_target(module)
    rows = read_target_map(path)
    entries, _ = ida_layout(target.original, database)
    comparison = comparison_for_map(module, path)
    db = comparison._db
    images = (comparison.orig_bin, comparison.recomp_bin)
    added = 0
    for address, size, _ in entries:
        if address in rows or size != 6:
            continue
        match = db.get(ImageId.ORIG, address, exact=True)
        if (
            match is None
            or not match.matched
            or match.entity_type != EntityType.IMPORT_THUNK
        ):
            continue
        if match.size(ImageId.ORIG) != size or match.size(ImageId.RECOMP) != size:
            continue
        left, right = (
            image.read(match.addr(side), size) for side, image in zip(ImageId, images)
        )
        if not all(
            len(body) == 6 and body[:2] == b"\xff\x25" for body in (left, right)
        ):
            continue
        old_iat = int.from_bytes(left[2:], "little")
        new_iat = int.from_bytes(right[2:], "little")
        iat = db.get(ImageId.ORIG, old_iat, exact=True)
        if (
            iat is None
            or iat.entity_type != EntityType.IMPORT
            or iat.recomp_addr != new_iat
        ):
            continue
        rows[address] = {
            "address": f"0x{address:x}",
            "type": "function",
            "size": size,
            "name": match.name,
            "symbol": "",
            "evidence": "independent IDA entry and identical import jump to paired IAT target",
        }
        added += 1
    print(f"{module}: added {added} independently bounded import thunks", flush=True)
    return [rows[address] for address in sorted(rows)]


def primary_game_tables(image, fixups):
    return {
        table.address: descriptor[4:]
        for (descriptor, displacement), tables in rtti_vtables(image).items()
        if displacement == 0 and descriptor.endswith("@SP2@@")
        for table in tables
        if table.address - 4 in fixups and table.address in fixups
    }


def receiver_vtable_stores(image, address, size, tables, fixups):
    """Find relocated stores of primary vtables to an object receiver."""
    decoder = Decoder(32, image.read_va(address, size), ip=address)
    owners = set()
    for instruction in decoder:
        if instruction.is_invalid:
            return set()
        if (
            instruction.mnemonic == Mnemonic.MOV
            and instruction.op0_kind == OpKind.MEMORY
            and instruction.op1_kind == OpKind.IMMEDIATE32
            and instruction.memory_base
            not in (Register.NONE, Register.ESP, Register.EBP)
            and instruction.memory_index == Register.NONE
            and not instruction.memory_displacement
            and instruction.immediate32 in tables
        ):
            field = decoder.get_constant_offsets(instruction)
            if instruction.ip + field.immediate_offset in fixups:
                owners.add(tables[instruction.immediate32])
    return owners


def verified_lifetime_bodies(module, path, database, *, output=None):
    """Pair independently bounded SP2 constructors and destructors by vtable stores."""
    from reccmp.compare.db import ReccmpMatch

    from .bootstrap_matches import ExceptionGraphReader, matching_reference_targets
    from .object_match import PeFunctionReader

    target = get_target(module)
    rows = read_target_map(path)
    entries, _ = ida_layout(target.original, database)
    comparison = comparison_for_map(module, path, output=output)
    db = comparison._db
    readers = tuple(
        PeFunctionReader(db, image, side)
        for image, side in zip((comparison.orig_bin, comparison.recomp_bin), ImageId)
    )
    exceptions = ExceptionGraphReader(db, readers)
    for reader in readers:
        reader.exceptions = exceptions
    left, right = readers
    left_fixups, right_fixups = set(left.fixups), set(right.fixups)
    left_tables = primary_game_tables(left.pe, left_fixups)
    right_tables = primary_game_tables(right.pe, right_fixups)
    pdb = (
        output.resolve() / target.source.name / target.pdb.name
        if output
        else target.pdb
    )
    public, _ = pdb_symbols(right.pe, pdb)
    locations = defaultdict(set)
    for destination, symbols in public.items():
        for symbol in symbols:
            if symbol.startswith(("??0", "??1")):
                locations[symbol].add(destination)
    candidates = defaultdict(list)
    for symbol, addresses in locations.items():
        if len(addresses) != 1 or "@@" not in symbol:
            continue
        destination = next(iter(addresses))
        owner = symbol[3 : symbol.index("@@") + 2]
        entity = db.get(ImageId.RECOMP, destination, exact=True)
        if (
            entity is None
            or entity.matched
            or entity.entity_type != EntityType.FUNCTION
            or not entity.size(ImageId.RECOMP)
        ):
            continue
        size = entity.size(ImageId.RECOMP)
        stores = receiver_vtable_stores(
            right.pe, destination, size, right_tables, right_fixups
        )
        if stores == {owner}:
            candidates[owner].append((destination, size, symbol))

    forward, reverse = defaultdict(dict), defaultdict(set)
    for address, size, _ in entries:
        original = db.get(ImageId.ORIG, address, exact=True)
        if address in rows or original is not None and original.matched:
            continue
        owners = receiver_vtable_stores(left.pe, address, size, left_tables, left_fixups)
        if len(owners) != 1:
            continue
        for destination, extent, symbol in candidates[next(iter(owners))]:
            if not size <= extent <= size + 3:
                continue
            name = demangle(symbol) or symbol
            match = ReccmpMatch(
                address,
                destination,
                {
                    "type": EntityType.FUNCTION,
                    "name": name,
                    "symbol": symbol,
                    "orig_size": size,
                    "recomp_size": extent,
                },
            )
            before, after = left.read(match), right.read(match)
            if before.is_exact(after):
                proof = "relocation-exact body"
            else:
                remaining = matching_reference_targets(readers, match, before, after)
                if not remaining:
                    continue
                paired = {
                    operand[3] for operand in before.relocations if operand[3] is not None
                }
                if len(paired) < 3:
                    continue
                proof = f"complete instruction shape and {len(paired)} paired operands"
            alternate = forward[address].get(destination)
            if alternate is not None and alternate.get("symbol") != symbol:
                # A native constructor and destructor can compile to the very same
                # vtable write. Leave the original operation unresolved in that case.
                forward[address][destination] = {}
                continue
            forward[address][destination] = {
                "address": f"0x{address:x}",
                "type": "function",
                "size": size,
                "name": name,
                "symbol": symbol,
                "evidence": f"matching relocated primary RTTI vtable stores; {proof}; original IDA extent",
            }
            reverse[destination].add(address)
    added = 0
    for address, matches in forward.items():
        if len(matches) != 1:
            continue
        destination, row = next(iter(matches.items()))
        if row and reverse[destination] == {address}:
            rows[address] = row
            added += 1
    print(f"{module}: added {added} independently bounded game lifetimes", flush=True)
    return [rows[address] for address in sorted(rows)]


def typed_member_fields(image, address, procedure, types, owner, *, size=None):
    """Read receiver offsets that name actual fields of the PDB method's class."""
    signature = types.get(procedure["func_type"], {})
    class_record = types.get(signature.get("class_type"), {})
    if class_record.get("name") != owner:
        return frozenset()
    definition = types.get(class_record.get("udt"), class_record)
    fields = {
        field["offset"]: field["name"]
        for field in types.get(definition.get("field_list_type"), {}).get("members", ())
    }
    receiver = next(
        (
            getattr(Register, variable["location"].upper(), Register.NONE)
            for variable in procedure["symbols"]
            if variable["name"] == "this"
            and variable["symbol_type"] == "S_REGISTER"
            and variable["data_type"] == signature.get("this_type")
        ),
        Register.NONE,
    )
    if receiver == Register.NONE:
        return frozenset()
    receivers = {receiver}
    offsets = set()
    size = procedure["size"] if size is None else size
    decoder = Decoder(32, image.read_va(address, size), ip=address)
    information = InstructionInfoFactory()
    for instruction in decoder:
        if instruction.is_invalid:
            return frozenset()
        if instruction.flow_control != FlowControl.NEXT:
            break
        if (
            instruction.memory_base in receivers
            and instruction.memory_index == Register.NONE
            and OpKind.MEMORY in (instruction.op0_kind, instruction.op1_kind)
        ):
            offsets.add(instruction.memory_displacement)
        if (
            instruction.mnemonic == Mnemonic.ADD
            and instruction.op0_kind == OpKind.REGISTER
            and instruction.op0_register in receivers
            and instruction.op1_kind in (OpKind.IMMEDIATE32, OpKind.IMMEDIATE8TO32)
        ):
            offsets.add(instruction.immediate(1))
        copy = (
            instruction.mnemonic == Mnemonic.MOV
            and instruction.op0_kind == instruction.op1_kind == OpKind.REGISTER
            and instruction.op1_register in receivers
        )
        receivers.difference_update(
            RegisterExt.full_register32(access.register)
            for access in information.info(instruction).used_registers()
            if access.access
            in (
                OpAccess.WRITE,
                OpAccess.COND_WRITE,
                OpAccess.READ_WRITE,
                OpAccess.READ_COND_WRITE,
            )
        )
        if copy:
            receivers.add(instruction.op0_register)
        if not receivers:
            break
    return frozenset(fields[offset] for offset in offsets & fields.keys())


def verified_nearby_bodies(module, path, database, *, output=None):
    """Pair short members using their typed fields and exact nearby class members."""
    from reccmp.compare.db import ReccmpMatch
    from reccmp.cvdump.native import _load_index

    from .bootstrap_matches import ExceptionGraphReader
    from .object_match import PeFunctionReader
    from .original_inventory import name_category, qualified_name

    target = get_target(module)
    rows = read_target_map(path)
    entries, _ = ida_layout(target.original, database)
    original_sizes = {address: size for address, size, _ in entries}
    comparison = comparison_for_map(module, path, output=output)
    db = comparison._db
    readers = tuple(
        PeFunctionReader(db, image, side)
        for image, side in zip((comparison.orig_bin, comparison.recomp_bin), ImageId)
    )
    exceptions = ExceptionGraphReader(db, readers)
    for reader in readers:
        reader.exceptions = exceptions
    left, right = readers
    pdb = Path(comparison.recomp_bin.filepath).with_suffix(".pdb")
    public, procedures = pdb_symbols(right.pe, pdb)
    types = {record["id"]: record for record in _load_index(pdb, True)["types"]}

    def owner(symbol):
        if name_category(symbol) != "game":
            return None
        qualified = qualified_name(symbol).split("(", 1)[0]
        return qualified.rpartition("::")[0] or None

    locations = defaultdict(set)
    for address, symbols in public.items():
        for symbol in symbols:
            locations[symbol].add(address)

    same_bodies = defaultdict(set)
    for address, records in procedures.items():
        for record in records:
            size = record["size"]
            if 3 <= size <= 16:
                scope = record["name"].rpartition("::")[0]
                same_bodies[scope, right.pe.read_va(address, size)].add(address)
    eligible = []
    for address, records in procedures.items():
        symbols = set(public.get(address, ()))
        if len(symbols) != 1:
            continue
        symbol = next(iter(symbols))
        if len(locations[symbol]) != 1 or (scope := owner(symbol)) is None:
            continue
        entity = db.get(ImageId.RECOMP, address, exact=True)
        if (
            entity is not None
            and not entity.matched
            and entity.entity_type == EntityType.FUNCTION
            and 3 <= (entity.size(ImageId.RECOMP) or 0) <= 16
        ):
            extent = entity.size(ImageId.RECOMP)
            fields = set()
            for record in records:
                if record["size"] == extent:
                    fields.update(
                        typed_member_fields(right.pe, address, record, types, scope)
                    )
            raw = right.pe.read_va(address, extent)
            if fields and same_bodies[scope, raw] == {address}:
                eligible.append((address, extent, symbol, scope, frozenset(fields)))
    scopes = {scope for _, _, _, scope, _ in eligible}
    anchors = defaultdict(lambda: defaultdict(list))
    verified_fields = defaultdict(dict)
    for entity in db.get_matches():
        original, rebuilt = entity.orig_addr, entity.recomp_addr
        symbol = rows.get(original, {}).get("symbol", "")
        if (
            entity.entity_type != EntityType.FUNCTION
            or (scope := owner(symbol)) not in scopes
            or original_sizes.get(original) != entity.size(ImageId.ORIG)
            or not entity.size(ImageId.RECOMP)
            or set(public.get(rebuilt, ())) != {symbol}
        ):
            continue
        if not left.read(entity).is_exact(right.read(entity)):
            continue
        anchors[scope][rebuilt - original].append(original)
        for record in procedures.get(rebuilt, ()):
            for field in typed_member_fields(
                left.pe, original, record, types, scope, size=original_sizes[original]
            ):
                verified_fields[scope].setdefault(field, original)

    forward, reverse = defaultdict(dict), defaultdict(set)
    cohorts = defaultdict(dict)
    for destination, extent, symbol, scope, fields in eligible:
        corroborating = {
            (field, verified_fields[scope][field])
            for field in fields
            if field in verified_fields[scope]
        }
        if not corroborating:
            continue
        field, corroborator = min(corroborating)
        for shift, siblings in anchors[scope].items():
            address = destination - shift
            size = original_sizes.get(address)
            if address in rows or size != extent:
                continue
            original = db.get(ImageId.ORIG, address, exact=True)
            if original is not None and original.matched:
                continue
            nearby = sorted(
                (
                    sibling
                    for sibling in siblings
                    if abs(address - sibling) <= 0x1000
                ),
                key=lambda sibling: abs(address - sibling),
            )
            if len(nearby) < 2:
                continue
            lower = next((value for value in nearby if value < address), None)
            upper = next((value for value in nearby if value > address), None)
            bracketed = lower is not None and upper is not None
            nearest = (lower, upper) if bracketed else nearby[:2]
            if not bracketed and abs(nearest[0] - address) > 0x140:
                continue
            name = demangle(symbol) or symbol
            match = ReccmpMatch(
                address,
                destination,
                {
                    "type": EntityType.FUNCTION,
                    "name": name,
                    "symbol": symbol,
                    "orig_size": size,
                    "recomp_size": extent,
                },
            )
            if not left.read(match).is_exact(right.read(match)):
                continue
            row = {
                "address": f"0x{address:x}",
                "type": "function",
                "size": size,
                "name": name,
                "symbol": symbol,
                "evidence": (
                    f"{scope}::{field} receiver offset corroborated at 0x{corroborator:x}; "
                    f"same local layout as exact members 0x{nearest[0]:x} and "
                    f"0x{nearest[1]:x}; relocation-exact body; "
                    "original IDA extent"
                ),
            }
            forward[address][destination] = row, scope, destination - address, bracketed
            reverse[destination].add(address)
            cohorts[scope, shift][address] = fields
    unique = {
        address: next(iter(matches.values()))
        for address, matches in forward.items()
        if len(matches) == 1 and reverse[next(iter(matches))] == {address}
    }
    added = 0
    for address, (row, scope, shift, bracketed) in unique.items():
        if not bracketed:
            cohort = cohorts[scope, shift]
            other_fields = set().union(
                *(
                    fields
                    for sibling, fields in cohort.items()
                    if sibling in unique and 0 < abs(sibling - address) <= 0x90
                )
            ) - cohort[address]
            if len(other_fields) < 2:
                continue
        rows[address] = row
        added += 1
    print(f"{module}: added {added} exact functions with class layout anchors", flush=True)
    return [rows[address] for address in sorted(rows)]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("module", choices=("client", "server"))
    parser.add_argument("--map", type=Path)
    parser.add_argument("--rebuilt-tree", type=Path)
    parser.add_argument("--ida-db", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument(
        "--import-thunks",
        action="store_true",
        help="Pair verified IAT jumps with independent original function entry bounds",
    )
    mode.add_argument(
        "--lifetimes", action="store_true", help="Verify SP2 constructors and destructors"
    )
    mode.add_argument(
        "--nearby-functions",
        action="store_true",
        help="Verify functions with exact neighbors in the same class",
    )
    args = parser.parse_args()
    gc.disable()
    source = args.map or get_target(args.module).map
    if args.output.resolve() == source.resolve():
        parser.error("Choose a separate destination for candidate review")
    if args.rebuilt_tree is not None and not (args.lifetimes or args.nearby_functions):
        parser.error("--rebuilt-tree applies to --lifetimes or --nearby-functions")
    if args.lifetimes:
        rows = verified_lifetime_bodies(
            args.module, source, args.ida_db, output=args.rebuilt_tree
        )
    elif args.nearby_functions:
        rows = verified_nearby_bodies(
            args.module, source, args.ida_db, output=args.rebuilt_tree
        )
    else:
        discover = verified_import_thunks if args.import_thunks else proposals
        rows = discover(args.module, source, args.ida_db)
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
