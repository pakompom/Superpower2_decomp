"""Compare linked PE32 functions by their bytes and symbolic references."""

from __future__ import annotations

import re
import struct
from bisect import bisect_left
from collections import Counter, defaultdict
from dataclasses import dataclass, field, replace
from functools import cached_property

from capstone import CS_ARCH_X86, CS_MODE_32, Cs
from iced_x86 import (
    Decoder,
    FlowControl,
    MemorySize,
    MemorySizeExt,
    Mnemonic,
    OpKind,
    Register,
)
from reccmp.compare.db import ReccmpMatch
from reccmp.formats.image import ImageSectionFlags
from reccmp.types import EntityType, ImageId

from .bootstrap_matches import (
    ExceptionGraphReader,
    PairOverlay,
    catch_handler_layout,
    gs_eh_wrapper,
    immutable_payload,
    parent_eh_handler,
    relocations,
    same_relocation_layout,
)
from .pe import PeImage
from .target_map import (
    NORETURN_THROW_HELPERS,
    SwitchTable,
    calls_noreturn,
    original_extent,
    switch_table,
)

STOCK_SWITCH_SLOTS = re.compile(
    r"; stock IDA switch slots((?: 0x[0-9a-f]+/0x[0-9a-f]+/[1-9][0-9]*(?:/[1-9][0-9]*)?)+)$"
)


def stock_switch_slots(rows):
    """Read operand/table/slot-count and optional trailing byte-selector count."""
    result = {}
    for address, row in rows.items():
        if row["type"] != "function" or not row["symbol"]:
            continue
        if not (proof := STOCK_SWITCH_SLOTS.search(row["evidence"])):
            continue
        fields = [item.split("/") for item in proof[1].split()]
        slots = {
            int(operand, 16): (int(table, 16) - address, *map(int, counts))
            for operand, table, *counts in fields
        }
        if len(slots) == len(fields) == len({span[0] for span in slots.values()}):
            result[address] = slots
    return result


@dataclass(frozen=True)
class FunctionObject:
    name: str
    size: int
    normalized_data: bytes
    relocations: tuple[tuple, ...]
    unresolved_relocations: tuple[int, ...] = ()
    address: int = field(default=0, compare=False)
    unresolved_reasons: tuple[tuple[int, str], ...] = field(default=(), compare=False)
    display_size: int | None = field(default=None, compare=False)
    instructions: tuple[tuple[int, int], ...] = field(default=(), compare=False)

    def is_exact(self, other: FunctionObject) -> bool:
        return (
            not self.unresolved_relocations
            and not other.unresolved_relocations
            and self == other
        )

    def exact_code_ranges(self, cleanup_tails=None, image=None):
        """Primary code, matched exception handlers and their verified tails."""
        yield self.address, self.address + self.size
        for _, _, _, identity in self.relocations:
            if not identity or identity[0] != "eh":
                continue
            handler, graph = identity[1], identity[3]
            yield handler, handler + graph[1][0]
            for _, action, body in graph[2]:
                if action is None:
                    continue
                yield action, action + body[0]
                if not cleanup_tails:
                    continue
                target = unwind_tail_target(body)
                seen = set()
                while target in cleanup_tails and target not in seen:
                    end = cleanup_tails[target]
                    yield target, end
                    # A destructor may be just a JMP to its container's
                    # cleanup. Both extents must have passed the full code
                    # and relocation checks in apply_cleanup_tail_pairs.
                    if image is None or end - target != 5:
                        break
                    code = image.read(target, 5)
                    if len(code) != 5 or code[0] != 0xE9:
                        break
                    seen.add(target)
                    target = end + struct.unpack_from("<i", code, 1)[0]

    def matching_instruction_ranges(self, other: FunctionObject):
        """Whole instructions with equal encodings and known, equal references."""
        right = dict(other.instructions)
        left_refs = {record[0]: record[1:] for record in self.relocations}
        right_refs = {record[0]: record[1:] for record in other.relocations}
        unresolved = set(self.unresolved_relocations) | set(
            other.unresolved_relocations
        )
        relevant = left_refs.keys() | right_refs.keys() | unresolved
        for offset, width in self.instructions:
            end = offset + width
            if (
                right.get(offset) != width
                or self.normalized_data[offset:end] != other.normalized_data[offset:end]
            ):
                continue
            if any(
                i in unresolved or left_refs.get(i) != right_refs.get(i)
                for i in range(offset, end)
                if i in relevant
            ):
                continue
            yield self.address + offset, self.address + end

    def exception_differences(self, other: FunctionObject) -> list[str]:
        graphs = {
            offset: identity[3]
            for offset, _, _, identity in other.relocations
            if identity and identity[0] == "eh"
        }
        result = []
        fields = (
            "format",
            "state count",
            "unwind map",
            "try count",
            "try map",
            "IP count",
            "IP map",
            "exception specification",
            "flags",
            "catch layout",
        )
        for offset, _, _, identity in self.relocations:
            if not identity or identity[0] != "eh" or offset not in graphs:
                continue
            before, after = identity[3], graphs[offset]
            if before == after:
                continue
            for index, (left, right) in enumerate(zip(before[0], after[0])):
                if left != right:
                    result.append(f"EH {fields[index]}: {left} -> {right}")
                    break
            else:
                for state, (left, right) in enumerate(zip(before[2], after[2])):
                    if left[0] != right[0]:
                        result.append(
                            f"EH unwind state {state}: {left[0]} -> {right[0]}"
                        )
                        break
                    if left[1] != right[1]:
                        a = "none" if left[1] is None else f"0x{left[1]:x}"
                        b = "none" if right[1] is None else f"0x{right[1]:x}"
                        result.append(f"EH cleanup state {state}: {a} -> {b}")
                        break
                    if left[2] != right[2]:
                        result.append(f"EH cleanup state {state}: code differs")
                        break
                else:
                    result.append("EH handler code differs")
        return result


def unwind_tail_target(body):
    """Read a straight-line funclet's terminal jump from its paired operands."""
    size, data, relocations = body
    decoder = Decoder(32, data)
    for instruction in decoder:
        if instruction.flow_control == FlowControl.NEXT:
            continue
        if not (
            instruction.mnemonic == Mnemonic.JMP
            and instruction.op0_kind in (OpKind.NEAR_BRANCH16, OpKind.NEAR_BRANCH32)
            and instruction.next_ip == size
        ):
            return None
        fields = decoder.get_constant_offsets(instruction)
        operand = instruction.ip + fields.immediate_offset
        for offset, width, kind, identity in relocations:
            if (
                offset == operand
                and width == fields.immediate_size
                and kind == "relative"
                and identity
                and identity[0] == "symbol"
                and identity[2] == 0
            ):
                return identity[1]
        return None
    return None


PAIR_ASSIGNMENT = (
    "??4?$vector@U?$pair@I{second}@std@@"
    "V?$allocator@U?$pair@I{second}@std@@@2@@std@@QAEAAV01@ABV01@@Z"
)
FOLDED_ASSIGNMENT = re.compile(
    r"; stock pair assignment fold at (0x[0-9a-f]+)\+(0x[0-9a-f]+)"
    r" witnessed by (0x[0-9a-f]+) and (0x[0-9a-f]+)$"
)
REFUSAL_SYNC = "?SyncronizeTreaties@GDataAccessLayerServer@SP2@@QAEXXZ"
SEND_PLAN = "?GoOnWithPlan@GPlan@SP2@@UAE?AW4Enum@EPlanStatus@@XZ"


def relative_call_target(reader, address):
    data = reader.image.read(address, 5)
    if (
        len(data) == 5
        and data[0] == 0xE8
        and not reader.fixups_in(address - 3, address + 5)
    ):
        return address + 5 + struct.unpack_from("<i", data, 1)[0]
    return None


def pair_assignment_abi(reader, address, size):
    body = reader.image.read(address, size)
    # LTCG passes the vector receiver in EBX and the source in one stack slot.
    if (
        len(body) != size
        or not body.startswith(b"\x55\x8b\x6c\x24\x08\x3b\xdd\x0f\x84")
        or body[13:27] != bytes.fromhex("8b4d00568b75048bd62bd1c1fa03")
    ):
        return False
    instructions = list(reader.decoder.disasm(body, address))
    returns = {bytes(i.bytes) for i in instructions if i.mnemonic == "ret"}
    return sum(i.size for i in instructions) == size and returns == {b"\xc2\x04\0"}


def folded_handler_pair(readers, parent, left, right, owner):
    """Recheck a private unwind graph folded into a different parent's handler."""
    if not owner or not left.unresolved_relocations or not any(
        target and target[0] == "eh" and offset in left.unresolved_relocations
        for offset, _, _, target in right.relocations
    ):
        return left, right
    return private_handler_pair(readers, parent, left, right, owner, folded=True)


def private_handler_pair(readers, parent, left, right, owner, *, folded):
    """Rebuild a one-state GS graph from all four PDB records for this owner."""
    if not owner:
        return left, right
    db = readers[0].db
    handlers = []
    for reader in readers:
        graphs = reader.exceptions
        graphs._prepare(reader.side)
        handler = parent_eh_handler(
            reader, parent, graphs.tails[reader.side], reader.decoder
        )
        if not gs_eh_wrapper(reader, handler):
            return left, right
        address, _, info = handler
        if (
            len(info.unwinds) != 1
            or info.unwinds[0].target_state != -1
            or not info.unwinds[0].action_addr
            or any(info.header[3:8])
            or tuple(reader.fixups_in(info.addr, info.addr + info.size)) != (info.addr + 8,)
            or tuple(reader.fixups_in(info.header[2], info.header[2] + 8))
            != (info.header[2] + 4,)
        ):
            return left, right
        handlers.append((address, info))

    (old, a), (new, b) = handlers
    if owner not in parent.get("symbols", []) and owner != parent.get("symbol"):
        return left, right
    # Keep these bindings local to this parent. Global database matches are
    # one-to-one and the folded peer still needs its own original addresses.
    records = []
    for before, after, prefix, kind in (
        (old, new, "__ehhandler$", EntityType.LABEL),
        (a.addr, b.addr, "__ehfuncinfo$", EntityType.DATA),
        (a.header[2], b.header[2], "__unwindmap$", EntityType.DATA),
        (a.unwinds[0].action_addr, b.unwinds[0].action_addr,
         "__unwindfunclet$", EntityType.LABEL),
    ):
        original = db.get(ImageId.ORIG, before, exact=True)
        rebuilt = db.get(ImageId.RECOMP, after, exact=True)
        if (
            (original is not None and original.matched)
            or rebuilt is None
            or rebuilt.matched != folded
            or rebuilt.entity_type != kind
        ):
            return left, right
        symbol = prefix + owner
        aliases = rebuilt.get("symbols", [])
        if prefix == "__unwindfunclet$":
            matches = [s for s in aliases if s.startswith(symbol + "$")]
            if len(matches) != 1:
                return left, right
            symbol = matches[0]
        elif symbol not in aliases:
            return left, right
        records.append(ReccmpMatch(before, after, {"symbol": symbol, "type": kind}))

    overlay = PairOverlay(db, records)
    local = [
        PeFunctionReader(
            overlay, r.image, r.side, pe=r.pe, fixups=r.fixups, switch_slots=r.switch_slots
        )
        for r in readers
    ]
    graphs = ExceptionGraphReader(overlay, local)
    for reader, (address, _) in zip(readers, handlers):
        side = reader.side
        graphs.tails[side] = reader.exceptions.tails[side]
        graphs.declared_entries[side] = reader.exceptions.declared_entries[side] | {address}
        graphs.entries[side] = sorted(set(reader.exceptions.entries[side]) | {address})
    for reader in local:
        reader.exceptions = graphs
    original, rebuilt = (reader.read(parent) for reader in local)
    if original.is_exact(rebuilt):
        return original, rebuilt
    return left, right


PLAYER_MAP_DTOR = (
    "??1?$map@HPAVGPlayer@SDK@@U?$less@H@std@@"
    "V?$allocator@U?$pair@$$CBHPAVGPlayer@SDK@@@std@@@4@@std@@QAE@XZ"
)


HOTKEY_MAP_DTOR = (
    "??1?$multimap@PAVGBaseObject@GUI@SDK@@IU?$less@PAVGBaseObject@GUI@SDK@@@std@@"
    "V?$allocator@U?$pair@QAVGBaseObject@GUI@SDK@@I@std@@@5@@std@@QAE@XZ"
)


def map_member_cleanup(readers, action, side, body):
    """Check a member destructor split or folded by LTCG in a single unwind action."""
    if len(readers) != 2 or body.size != 15 or body.unresolved_relocations != (10,):
        return body
    symbol = action.get("symbol") or ""
    if side == ImageId.RECOMP:
        # The rebuild split the GPlayers maps from the other GJoshua map.
        owner = r"\?\?[01]GJoshua@SDK@@AAE@XZ\$\d+"
        members, destructor = (0x700, 0x710), PLAYER_MAP_DTOR
    else:
        # Both hotkey constructors destroy m_HotkeyedObjects at +0x84.
        # Its original multimap destructor shares a rebuilt entry with map.
        owner = r"\?\?0GHotkeysController@GManager@GUI@SDK@@AAE@(?:X|ABV0123@@)Z\$3"
        members, destructor = (0x84,), HOTKEY_MAP_DTOR
    if not re.fullmatch(r"__unwindfunclet\$" + owner, symbol):
        return body

    original, rebuilt = readers
    db = original.db
    code = rebuilt.image.read(action.recomp_addr, 15)
    if (
        len(code) != 15
        or code[:2] != b"\x8b\x45"
        or code[3] != 0x05
        or struct.unpack_from("<I", code, 4)[0] not in members
        or code[8:10] != b"\x50\xe8"
        or code[14] != 0xC3
        or any(action.size(image) != 15 for image in ImageId)
        or original.image.read(action.orig_addr, 10) != code[:10]
        or body.relocations != ((10, 4, "relative", None),)
    ):
        return body
    before = relative_call_target(original, action.orig_addr + 9)
    after = relative_call_target(rebuilt, action.recomp_addr + 9)
    if not before or not after:
        return body
    old = db.get(ImageId.ORIG, before, exact=True)
    new = db.get(ImageId.RECOMP, after, exact=True)
    candidate, incumbent = (old, new) if side == ImageId.ORIG else (new, old)
    if (
        incumbent is None
        or not incumbent.matched
        or candidate is None
        or candidate.matched
        or any(x.entity_type != EntityType.FUNCTION for x in (old, new))
        or not any(s.startswith("??1?$map@") for s in incumbent.get("symbols", []))
        or destructor not in new.get("symbols", [])
        or not incumbent.size(ImageId.ORIG)
        or incumbent.size(ImageId.ORIG) != incumbent.size(ImageId.RECOMP)
        or incumbent.size(side) != candidate.size(side)
    ):
        return body

    # Compare both complete destructor bodies and their private EH graphs.
    # Only the operand of this action may use the incumbent's identity.
    alias = ReccmpMatch(
        before, after,
        dict(incumbent._kvstore, symbol=destructor, symbols=new.get("symbols")),
    )
    if original.exceptions is None or rebuilt.exceptions is None:
        original.exceptions = rebuilt.exceptions = ExceptionGraphReader(db, readers)
    for match in (incumbent, alias):
        a, b = (reader.read(match) for reader in readers)
        if a.normalized_data != b.normalized_data:
            return body
        if not a.is_exact(b):
            a, b = private_handler_pair(
                readers, match, a, b, match.get("symbol"), folded=False
            )
        if not a.is_exact(b):
            return body
    checked = replace(
        body,
        relocations=((10, 4, "relative", ("symbol", incumbent.orig_addr, 0)),),
        unresolved_relocations=(),
        unresolved_reasons=(),
    )
    other = rebuilt if side == ImageId.ORIG else original
    return checked if other.read(action).is_exact(checked) else body


def verified_pair_assignment_aliases(rows, readers):
    """Verify the typed original users and both rebuilt vector assignments."""
    canonical = PAIR_ASSIGNMENT.format(second="I")
    alternate = PAIR_ASSIGNMENT.format(second="W4Enum@ETreatyRefusal@SP2@@")
    selected = [
        (address, proof)
        for address, row in rows.items()
        if row["type"] == "function"
        and row["symbol"] == canonical
        and (proof := FOLDED_ASSIGNMENT.search(row["evidence"]))
    ]
    if len(selected) != 1:
        return {}
    original, rebuilt = readers
    db = original.db
    address, proof = selected[0]
    caller, operand, plan_call, setter = (int(field, 16) for field in proof.groups())
    if rows.get(caller, {}).get("symbol") != REFUSAL_SYNC:
        return {}
    parent = db.get(ImageId.ORIG, caller, exact=True)
    assignment = db.get(ImageId.ORIG, address, exact=True)
    plan = db.get(ImageId.ORIG, plan_call, exact=False)
    if (
        parent is None
        or parent.entity_type != EntityType.FUNCTION
        or not parent.matched
        or not all(13 <= operand <= (parent.size(side) or 0) - 4 for side in ImageId)
        or assignment is None
        or not assignment.matched
        or not all(assignment.size(side) for side in ImageId)
        or plan is None
        or rows.get(plan.orig_addr, {}).get("symbol") != SEND_PLAN
        or not plan.orig_addr + 18 <= plan_call
        or plan_call + 5 > plan.orig_addr + (plan.size(ImageId.ORIG) or 0)
        or plan_call == caller + operand - 1
    ):
        return {}
    # Both callers load the refusal event and pass the vector at event+0x50.
    receiver = bytes.fromhex("8b5c24548d54243883c35052")
    if any(
        reader.image.read(parent.addr(reader.side) + operand - 13, 12) != receiver
        for reader in readers
    ):
        return {}
    # These independent original sites respectively assign SendPlan::m_vActionsID
    # and the refusal-details vector at offset 0x20 in its out-of-line setter.
    if (
        original.image.read(plan_call - 18, 18)
        != bytes.fromhex("8d44243c508d5f34c7475400000000895730")
        or original.image.read(setter, 5) != bytes.fromhex("53508d5920")
        or original.image.read(setter + 10, 2) != b"\x5b\xc3"
        or original_extent(original.pe, setter, {setter + 12}).size != 12
        or relative_call_target(original, plan_call) != address
        or relative_call_target(original, setter + 5) != address
    ):
        return {}
    if not original.read(assignment).is_exact(rebuilt.read(assignment)):
        return {}
    aliases = [
        node
        for node in db.all(ImageId.RECOMP, include_array_elements=False)
        if node.entity_type == EntityType.FUNCTION
        and alternate in {node.get("symbol"), *node.get("symbols", [])}
    ]
    if len(aliases) != 1:
        return {}
    target = aliases[0]
    if (
        target.matched
        or not target.size(ImageId.RECOMP)
        or not pair_assignment_abi(original, address, assignment.size(ImageId.ORIG))
        or not pair_assignment_abi(
            rebuilt, target.recomp_addr, target.size(ImageId.RECOMP)
        )
    ):
        return {}
    candidate = ReccmpMatch(
        address,
        target.recomp_addr,
        {
            "symbol": alternate,
            "orig_size": assignment.size(ImageId.ORIG),
            "recomp_size": target.size(ImageId.RECOMP),
        },
    )
    if not original.read(candidate).is_exact(rebuilt.read(candidate)):
        return {}
    return {caller: (operand, address, target.recomp_addr)}


def bind_verified_call_alias(readers, match, left, right, alias):
    """Bind one exact relative call site without changing either callee mapping."""
    operand, old, new = alias
    if (
        (operand - 1, 5) not in left.instructions
        or (operand - 1, 5) not in right.instructions
        or not same_relocation_layout(left, right)
        or relative_call_target(readers[0], match.orig_addr + operand - 1) != old
        or relative_call_target(readers[1], match.recomp_addr + operand - 1) != new
    ):
        return right
    field = operand, 4, "relative"
    original, rebuilt = (
        next((ref[3] for ref in body.relocations if ref[:3] == field), None)
        for body in (left, right)
    )
    if original != ("symbol", old, 0) or rebuilt is not None:
        return right
    bound = replace(
        right,
        relocations=tuple(
            (*field, original) if ref[:3] == field else ref for ref in right.relocations
        ),
        unresolved_relocations=tuple(
            i for i in right.unresolved_relocations if i != operand
        ),
        unresolved_reasons=tuple(
            pair for pair in right.unresolved_reasons if pair[0] != operand
        ),
    )
    return bound if left.is_exact(bound) else right


FOLDED_DIRECT_CALLS = re.compile(
    r"folded direct calls via (\?\S+) witnessed at "
    r"(0x[0-9a-f]+)\+(0x[0-9a-f]+) and (0x[0-9a-f]+)\+(0x[0-9a-f]+)"
    r"(?:; nested copies (0x[0-9a-f]+) and (0x[0-9a-f]+))?"
)


def direct_calls(reader, body, operands=None):
    for offset, size in body.instructions:
        if (
            size == 5
            and body.normalized_data[offset] == 0xE8
            and (operands is None or offset + 1 in operands)
        ):
            target = relative_call_target(reader, body.address + offset)
            if target is not None:
                yield offset, target


def call_witnesses(reader, body, callee):
    """Get each direct call and the two adjacent instructions that set it up."""
    if -1 in body.unresolved_relocations:
        return {}
    previous = {offset + size: offset for offset, size in body.instructions}
    witnesses = {}
    for offset, target in direct_calls(reader, body):
        if target != callee:
            continue
        predecessor = previous.get(offset)
        start = previous.get(predecessor)
        if start is None or any(start <= ref < offset for ref in body.unresolved_relocations):
            return {}
        references = tuple(
            (pos - start, width, kind, identity)
            for pos, width, kind, identity in body.relocations
            if start <= pos < offset
        )
        if any(identity is None for *_, identity in references):
            return {}
        witnesses[offset] = body.normalized_data[start:offset], references
    return witnesses


def procedure_aliases(pdb_nodes):
    symbols = defaultdict(set)
    sizes = defaultdict(set)
    for node in pdb_nodes:
        if node.addr is None:
            continue
        for symbol in {node.decorated_name, *node.decorated_aliases} - {None, ""}:
            symbols[symbol].add(node.addr)
        if node.node_type == EntityType.FUNCTION and node.confirmed_size:
            sizes[node.addr].add(node.confirmed_size)
    return symbols, sizes


def verified_folded_symbols(rows, readers, pdb_nodes, ranges):
    """Keep distinct original procedures when the linker folded their symbols."""
    original, rebuilt = readers
    db = original.db
    symbols, sizes = procedure_aliases(pdb_nodes)
    counts = Counter(row["symbol"] for row in rows.values())
    verified = {}
    for address, row in rows.items():
        symbol = row["symbol"]
        if (
            row["type"] not in ("function", "template")
            or not symbol
            or counts[symbol] != 1
            or len(symbols[symbol]) != 1
        ):
            continue
        current = db.get(ImageId.ORIG, address, exact=True)
        if not current or current.matched or current.entity_type != EntityType.FUNCTION:
            continue
        destination = next(iter(symbols[symbol]))
        peer = db.get(ImageId.RECOMP, destination, exact=True)
        if not peer or not peer.matched or peer.entity_type != EntityType.FUNCTION:
            continue
        other = rows.get(peer.orig_addr, {}).get("symbol")
        size = int(row["size"], 0)
        if (
            not other
            or other == symbol
            or counts[other] != 1
            or symbols[other] != {destination}
            or sizes[destination] != {size}
            or current.size(ImageId.ORIG) != size
            or any(peer.size(side) != size for side in ImageId)
            or any(ranges.get(a) != [(a, a + size)] for a in (address, peer.orig_addr))
        ):
            continue
        candidate = ReccmpMatch(
            address,
            destination,
            dict(current._kvstore, recomp_size=size, folded_peer=peer.orig_addr),
        )
        for match in (peer, candidate):
            left = original.read(match)
            if left.size != size or not left.is_exact(rebuilt.read(match)):
                break
        else:
            verified[address] = candidate
    return verified


def bind_folded_callback(readers, left, right, folded):
    """Resolve a sole push of a proven alias in an otherwise exact caller."""
    if len(left.unresolved_relocations) != 1 or right.unresolved_relocations:
        return left
    offset = left.unresolved_relocations[0]
    field = (offset, 4, "absolute")
    if (*field, None) not in left.relocations:
        return left
    for body in (left, right):
        if (
            (offset - 1, 5) not in body.instructions
            or body.normalized_data[offset - 1] != 0x68
        ):
            return left
    address, target = (
        struct.unpack("<I", reader.image.read(body.address + offset, 4))[0]
        for reader, body in zip(readers, (left, right))
    )
    alias = folded.get(address)
    if not alias or alias.recomp_addr != target:
        return left
    identity = ("symbol", alias.get("folded_peer"), 0)
    bound = replace(
        left,
        relocations=tuple(
            (*field, identity) if ref[:3] == field else ref for ref in left.relocations
        ),
        unresolved_relocations=(),
        unresolved_reasons=(),
    )
    return bound if bound.is_exact(right) else left


def _same_image_differences(reader, left, right):
    """Compare two copies in one image using the actual destinations of fixups."""
    if not same_relocation_layout(left, right) or left.instructions != right.instructions:
        return None

    def destination(body, offset, width, kind):
        address = body.address + offset
        data = reader.image.read(address, width)
        if kind == "relative":
            return address + width + int.from_bytes(data, "little", signed=True)
        return int.from_bytes(data, "little")

    differences = []
    for offset, width, kind, _ in left.relocations:
        x = destination(left, offset, width, kind)
        y = destination(right, offset, width, kind)
        if x != y:
            differences.append((offset, width, kind, x, y))
    return differences


def _duplicate_catch_helpers(reader, addresses, size):
    """Verify copies differing only in pointers to their own VC10 catch records."""
    from reccmp.analysis.funcinfo import find_eh_handlers, function_eh_handler

    def read(address, length):
        match = ReccmpMatch(
            address, address, {"orig_size": length, "recomp_size": length}
        )
        return reader.read(match)

    tails = dict(find_eh_handlers(reader.image))
    helpers, wrappers, handlers, metadata, graphs = [], [], [], [], []
    for address in addresses:
        helper = read(address, size)
        handler = function_eh_handler(reader.image, address, size, tails)
        if not handler or helper.size != size:
            return False
        entry, length, info = handler
        layout = catch_handler_layout(reader, info, (address, size))
        if (
            not layout
            or any(unwind.action_addr for unwind in info.unwinds)
            or not immutable_payload(
                reader, info.addr, info.size, fixups=(info.addr + 8, info.addr + 16)
            )
            or not immutable_payload(reader, info.header[2], 8 * len(info.unwinds))
        ):
            return False
        # All handlers must be inside the compared code. The catch reader
        # checks their boundaries, descriptors, offsets and state ranges.
        graphs.append((info.header[:2], info.header[3], info.header[5:], info.unwinds, layout))
        helpers.append(helper)
        wrappers.append(read(entry, length))
        handlers.append(entry)
        metadata.append(info.addr)
    if graphs[0] != graphs[1]:
        return False
    for bodies, pointers, opcode in ((helpers, handlers, 0x68), (wrappers, metadata, 0xB8)):
        differences = _same_image_differences(reader, *bodies)
        if not differences or len(differences) != 1:
            return False
        offset, width, kind, x, y = differences[0]
        if (
            (width, kind, x, y) != (4, "absolute", *pointers)
            or (offset - 1, 5) not in bodies[0].instructions
            or bodies[0].normalized_data[offset - 1] != opcode
        ):
            return False
    return True


def _nested_fold(reader, left, incumbent, rebuilt, copies, sizes, ranges):
    peer = reader.read(incumbent)
    size = sizes.get(copies[0])
    if (
        not size or copies[0] == copies[1]
        or any(sizes.get(p) != size or ranges.get(p) != [(p, p + size)] for p in copies)
        or not peer.is_exact(rebuilt)
    ):
        return False
    differences = _same_image_differences(reader, left, peer)
    if not differences or len(differences) != 1:
        return False
    offset, width, kind, x, y = differences[0]
    return (
        (width, kind, x, y) == (4, "relative", *copies)
        and (offset - 1, 5) in left.instructions
        and left.normalized_data[offset - 1] == 0xE8
        and not set(left.unresolved_relocations) - {offset}
        and _duplicate_catch_helpers(reader, copies, size)
    )


def verified_folded_call_aliases(rows, readers, pdb_nodes, primary_sizes, ranges):
    """Verify a symbol-less library row with two original entry+opcode offsets.

    Its evidence is "folded direct calls via <decorated symbol> witnessed at
    <caller>+<offset> and <caller>+<offset>", using lower-case hexadecimal.
    An optional "; nested copies <alias> and <peer>" identifies the two
    stock destinations of one nested call for independent verification.
    """
    proofs = {
        address: proof.groups()
        for address, row in rows.items()
        if row["type"] == "library"
        and not row["name"]
        and not row["symbol"]
        and (proof := FOLDED_DIRECT_CALLS.fullmatch(row["evidence"]))
    }
    if not proofs:
        return {}
    original, rebuilt = readers
    db = original.db
    symbols, sizes = procedure_aliases(pdb_nodes)
    multiplicity = Counter(symbol for symbol, *_ in proofs.values())
    verified = {}
    pending = {}
    nested = {}
    for address, (symbol, *sites) in proofs.items():
        size = primary_sizes.get(address)
        if (
            not size
            or size != int(rows[address]["size"], 0)
            or ranges.get(address) != [(address, address + size)]
            or multiplicity[symbol] != 1
            or len(symbols[symbol]) != 1
        ):
            continue
        destination = next(iter(symbols[symbol]))
        incumbent = db.get(ImageId.RECOMP, destination, exact=True)
        current = db.get(ImageId.ORIG, address, exact=True)
        if (
            (current is not None and current.matched)
            or incumbent is None
            or not incumbent.matched
            or incumbent.entity_type != EntityType.FUNCTION
            or len(sizes[destination]) != 1
        ):
            continue
        existing = rows.get(incumbent.orig_addr, {}).get("symbol")
        if not existing or existing == symbol or symbols[existing] != {destination}:
            continue
        callers = {int(sites[i], 16): int(sites[i + 1], 16) for i in (0, 2)}
        if len(callers) != 2:
            continue
        # A PDB extent may include a terminal alignment byte. Use the same
        # independently checked endpoint as the ordinary function reader.
        rebuilt_size = next(iter(sizes[destination]))
        if rebuilt_size not in (size, size + 1):
            continue
        candidate = ReccmpMatch(
            address,
            destination,
            {"symbol": symbol, "orig_size": size, "recomp_size": rebuilt_size},
        )
        left, right = (reader.read(candidate) for reader in readers)
        if left.size != size or right.size != size:
            continue
        if sites[4]:
            copies = tuple(int(entry, 16) for entry in sites[4:])
            if not _nested_fold(
                original, left, incumbent, rebuilt.read(incumbent), copies, primary_sizes, ranges
            ):
                continue
        for caller, offset in callers.items():
            row = rows.get(caller, {})
            parent = db.get(ImageId.ORIG, caller, exact=True)
            if (
                parent is None
                or not parent.matched
                or parent.entity_type != EntityType.FUNCTION
                or row.get("type") != "function"
                or symbols[row.get("symbol")] != {parent.recomp_addr}
                or primary_sizes.get(caller) != parent.size(ImageId.ORIG)
                or not parent.size(ImageId.RECOMP)
            ):
                break
            before = call_witnesses(original, original.read(parent), address)
            after = call_witnesses(rebuilt, rebuilt.read(parent), destination)
            if offset not in before or list(before.values()) != list(after.values()):
                break
        else:
            alias = destination, incumbent.orig_addr
            if sites[4] or left.is_exact(right):
                verified[address] = alias
                if sites[4]:
                    # The stock callees were verified independently by
                    # _nested_fold. Reuse that proof inside other witnessed
                    # helpers without binding arbitrary callers to them.
                    source, peer = copies
                    match = db.get(ImageId.ORIG, peer, exact=True)
                    if match and match.matched and match.entity_type == EntityType.FUNCTION:
                        nested[source] = match.recomp_addr, peer
            else:
                pending[address] = left, right, alias

    # A folded helper can call another folded helper (e.g. hash erase
    # calls clear). Only use independent proofs already established above
    # or in a previous pass. Cycles cannot establish their own identity.
    while pending and verified:
        found = {}
        known = nested | verified
        for address, (left, right, alias) in pending.items():
            before, after = bind_folded_calls(readers, left, right, known)
            if before.is_exact(after):
                found[address] = alias
        if not found:
            break
        verified.update(found)
        for address in found:
            del pending[address]
    return verified


def bind_folded_calls(readers, left, right, aliases):
    """Resolve corresponding direct-call operands to a verified stock helper."""
    unresolved = {
        offset
        for offset, width, kind, target in left.relocations
        if width == 4 and kind == "relative" and target is None
    }
    if not unresolved:
        return left, right
    candidates = {
        offset: target
        for offset, width, kind, target in right.relocations
        if offset in unresolved
        and width == 4
        and kind == "relative"
        and target is not None
    }
    stock = {
        offset + 1: target
        for offset, target in direct_calls(readers[0], left, candidates)
        if target in aliases
    }
    if not stock:
        return left, right
    rebuilt = {
        offset + 1: target for offset, target in direct_calls(readers[1], right, stock)
    }
    resolved = {}
    for offset, address in stock.items():
        destination, incumbent = aliases[address]
        if rebuilt.get(offset) == destination and candidates[offset] == (
            "symbol",
            incumbent,
            0,
        ):
            resolved[offset] = ("symbol", address, 0)
    if not resolved:
        return left, right

    def resolve(body):
        return replace(
            body,
            relocations=tuple(
                (offset, width, kind, resolved.get(offset, target))
                for offset, width, kind, target in body.relocations
            ),
            unresolved_relocations=tuple(
                offset
                for offset in body.unresolved_relocations
                if offset not in resolved
            ),
            unresolved_reasons=tuple(
                pair for pair in body.unresolved_reasons if pair[0] not in resolved
            ),
        )

    return resolve(left), resolve(right)


class PeFunctionReader:
    def __init__(self, db, image, side: ImageId, *, pe=None, fixups=None, switch_slots=None):
        self.db, self.image, self.side = db, image, side
        self.decoder = Cs(CS_ARCH_X86, CS_MODE_32)
        self.decoder.detail = True
        self.pe = (
            pe
            if pe is not None
            else (PeImage(image.filepath) if hasattr(image, "filepath") else image)
        )
        self.fixups = (
            fixups
            if fixups is not None
            else sorted(
                relocations(self.pe)
                if isinstance(self.pe, PeImage)
                else image.relocations
            )
        )
        self.exceptions = None
        self.switch_slots = switch_slots or {}

    def fixups_in(self, start, end):
        return self.fixups[
            bisect_left(self.fixups, start) : bisect_left(self.fixups, end)
        ]

    def reference(
        self,
        address: int,
        start: int,
        size: int,
        access_width=0,
        indexed=False,
        scalar_float=False,
    ):
        if start <= address < start + size:
            return ("local", address - start), None
        if scalar_float and not indexed and access_width in (4, 8):
            value = immutable_payload(self, address, access_width)
            if value is not None:
                return ("literal", EntityType.FLOAT, value, 0), None
        entity = self.db.get(self.side, address, exact=False)
        if entity is None:
            return None, f"0x{address:08x}"
        offset = address - entity.addr(self.side)
        extent = entity.size(self.side)
        if offset and (extent is None or not 0 <= offset < extent):
            return None, f"0x{address:08x}"
        literal_type = entity.entity_type
        typed_float = literal_type == EntityType.DATA and entity.get("data_type") in (
            0x40,
            0x41,
        )
        readonly = (
            typed_float
            or literal_type
            in (EntityType.FLOAT, EntityType.STRING, EntityType.WIDECHAR)
        ) and any(
            address in section.virtual_range
            and not section.flags & ImageSectionFlags.WRITE
            for section in getattr(self.image, "sections", ())
        )
        if readonly and typed_float:
            literal_type = EntityType.FLOAT
        if (
            literal_type in (EntityType.FLOAT, EntityType.STRING, EntityType.WIDECHAR)
            and extent
        ):
            if not readonly:
                return None, f"writable literal at 0x{address:08x}"
            if (
                offset + access_width > extent
                or literal_type == EntityType.FLOAT
                and indexed
            ):
                return None, f"literal access exceeds its extent at 0x{address:08x}"
            base = entity.addr(self.side)
            if not self.fixups_in(base, base + extent):
                value = self.image.read(base, extent)
                if len(value) == extent:
                    return ("literal", literal_type, value, offset), None
        if entity.matched:
            if entity.entity_type == EntityType.LABEL and any(
                name.startswith("__ehhandler$")
                for name in (entity.get("symbol", ""), *entity.get("symbols", []))
            ):
                if self.exceptions is None:
                    self.exceptions = ExceptionGraphReader(self.db, (self,))
                graph, reason = self.exceptions.signature(
                    self.side, entity, (start, size)
                )
                if reason:
                    return None, reason
                return ("eh", entity.orig_addr, offset, graph), None
            # The paired address identifies overloaded names and ICF aliases.
            # Keep the offset to distinguish references within the same symbol.
            return ("symbol", entity.orig_addr, offset), None
        return None, entity.best_name() or f"0x{address:08x}"

    def read(self, match) -> FunctionObject:
        return self._read(match, match.size(self.side))

    def _switch_tail_end(self, start, code_end, tables):
        """Prove that the bytes following code belong to recognized switch tables."""
        regions = set()
        section = self.pe.section_for_rva(start - self.pe.image_base)
        for table in tables:
            nbytes = len(table.slots) * 4
            regions.add(
                (
                    table.address,
                    table.address + nbytes,
                    tuple(range(table.address, table.address + nbytes, 4)),
                )
            )
            if table.remap_address is not None:
                regions.add(
                    (table.remap_address, table.remap_address + len(table.remap), ())
                )
        cursor = code_end
        for address, end, fixups in sorted(regions):
            if (
                not 0 <= address - cursor <= 3
                or self.pe.section_for_rva(address - self.pe.image_base) != section
                or tuple(self.fixups_in(address, end)) != fixups
                or not self._is_alignment(cursor, address)
            ):
                return None
            cursor = end
        return cursor if cursor > code_end else None

    def _is_alignment(self, start, end):
        if not 0 <= end - start <= 3 or self.fixups_in(start, end):
            return False
        padding = self.image.read(start, end - start) if start < end else b""
        # MSVC 2010 also uses these inert instructions to align switch data.
        return padding in (b"\x8b\xff", b"\x8d\x49\x00") or (
            len(padding) == end - start and all(b in (0, 0x90, 0xCC) for b in padding)
        )

    def _terminal_before(self, start, data, boundary, previous):
        prior = previous.get(boundary)
        if prior is None:
            return False
        if prior.mnemonic == Mnemonic.CALL:
            instruction = next(
                self.decoder.disasm(
                    data[prior.ip - start : boundary - start], prior.ip
                ),
                None,
            )
            if instruction is not None and calls_noreturn(self.pe, instruction):
                return True
            if prior.op0_kind == OpKind.NEAR_BRANCH32:
                target = self.db.get(self.side, prior.near_branch_target, exact=True)
                return (
                    target is not None
                    and target.matched
                    and target.entity_type == EntityType.FUNCTION
                    and target.get("symbol", "") in NORETURN_THROW_HELPERS
                )
            return False
        return prior.mnemonic in (
            Mnemonic.RET,
            Mnemonic.JMP,
            Mnemonic.UD2,
            Mnemonic.HLT,
        )

    def _branches_to_tail(self, decoded, boundary, end):
        return any(
            boundary <= ins.near_branch_target < end
            for address, ins in decoded.items()
            if address < boundary
            and ins.op0_kind in (OpKind.NEAR_BRANCH16, OpKind.NEAR_BRANCH32)
        )

    def _declared_switch_table(self, match, instruction, operand, decoded, remap):
        start = match.addr(self.side)
        slots = self.switch_slots.get(match.orig_addr, {})
        field = operand - start
        if field not in slots or not match.size(ImageId.ORIG):
            return None
        offset, count, *selectors = slots[field]
        code_end = start + match.size(ImageId.ORIG)
        table, end = start + offset, start + offset + count * 4
        if (
            instruction.memory_base != Register.NONE
            or instruction.memory_index == Register.NONE
            or instruction.memory_index_scale != 4
            or instruction.memory_segment != Register.DS
            or instruction.memory_displacement != table
            or table < code_end
            or table % 4
            or not 0 < count <= 0x10000
            or operand not in self.fixups
            or self.fixups_in(table, end) != list(range(table, end, 4))
        ):
            return None
        section = self.pe.section_for_rva(table - self.pe.image_base)
        if section is None or section.characteristics & 0x80000000:
            return None
        if bool(selectors) != (remap is not None):
            return None
        length = selectors[0] if selectors else 0
        if end + length > self.pe.image_base + section.virtual_address + section.raw_size:
            return None
        try:
            payload = self.pe.read_file_rva(table - self.pe.image_base, count * 4)
            targets = struct.unpack(f"<{count}I", payload)
        except (ValueError, IndexError, struct.error):
            return None
        if not all(start <= target < code_end and target in decoded for target in targets):
            return None
        if remap is None:
            return SwitchTable(table, targets, targets)
        # LTCG can move the bounds check into the caller or an earlier switch.
        # Require the immediately preceding MOVZX to select from the byte array
        # adjoining the jump slots and feed the dispatch register directly.
        if (
            not 0 < length <= 0x10000
            or remap.next_ip != instruction.ip
            or remap.op0_register != instruction.memory_index
            or remap.op1_kind != OpKind.MEMORY
            or MemorySizeExt.size(remap.memory_size) != 1
            or remap.memory_base == Register.NONE
            or remap.memory_index != Register.NONE
            or remap.memory_segment != Register.DS
            or remap.memory_displacement != end
            or remap.memory_displ_size != 4
            or remap.next_ip - 4 not in self.fixups
            or self.fixups_in(end, end + length)
        ):
            return None
        try:
            indices = self.pe.read_file_rva(end - self.pe.image_base, length)
        except (ValueError, IndexError):
            return None
        if set(indices) != set(range(count)):
            return None
        return SwitchTable(table, targets, tuple(targets[i] for i in indices), end, indices)

    @cached_property
    def absolute_targets(self):
        return {
            int.from_bytes(self.image.read(address, 4), "little")
            for address in self.fixups
        }

    def _unbound_padding(self, address):
        entity = self.db.get(self.side, address, exact=True)
        if entity is None:
            return True
        names = entity.get("symbols", []) or [entity.get("symbol", "")]
        return (
            entity.entity_type == EntityType.LABEL
            and not entity.matched
            and all(name.startswith("$LN") and name[3:].isdigit() for name in names)
            and address not in self.absolute_targets
        )

    def _read(self, match, size) -> FunctionObject:
        start = match.addr(self.side)
        data = bytearray(self.image.read(start, size))
        signatures, unresolved, occupied = [], {}, set()
        decoder = Decoder(32, bytes(data), ip=start)
        decoded, previous, operand_fields, accesses = {}, {}, {}, {}
        transfers, table_jumps = [], []
        fixups = self.fixups_in(start, start + size)
        fixup_index = 0
        for ins in decoder:
            if ins.is_invalid:
                unresolved[-1] = "incomplete instruction decode"
                break
            decoded[ins.ip] = ins
            previous[ins.next_ip] = ins
            relocated = fixup_index < len(fixups) and fixups[fixup_index] < ins.next_ip
            while fixup_index < len(fixups) and fixups[fixup_index] < ins.next_ip:
                fixup_index += 1
            near_branch = ins.op0_kind in (OpKind.NEAR_BRANCH16, OpKind.NEAR_BRANCH32)
            table_jump = ins.mnemonic == Mnemonic.JMP and ins.op0_kind == OpKind.MEMORY
            if ins.op0_kind in (OpKind.FAR_BRANCH16, OpKind.FAR_BRANCH32):
                unresolved[ins.ip - start] = "unsupported far transfer"
            if not (relocated or near_branch or table_jump):
                continue
            fields = decoder.get_constant_offsets(ins)
            for offset, width in (
                (fields.immediate_offset, fields.immediate_size),
                (fields.displacement_offset, fields.displacement_size),
            ):
                if width:
                    operand_fields[ins.ip + offset] = width
            if fields.displacement_size and ins.mnemonic != Mnemonic.LEA:
                accesses[ins.ip - start + fields.displacement_offset] = (
                    MemorySizeExt.size(ins.memory_size),
                    bool(ins.memory_base or ins.memory_index),
                    ins.memory_segment == Register.DS
                    and ins.memory_size in (MemorySize.FLOAT32, MemorySize.FLOAT64)
                    and ins.mnemonic
                    in (
                        Mnemonic.FADD,
                        Mnemonic.FCOM,
                        Mnemonic.FCOMP,
                        Mnemonic.FDIV,
                        Mnemonic.FDIVR,
                        Mnemonic.FLD,
                        Mnemonic.FMUL,
                        Mnemonic.FSUB,
                        Mnemonic.FSUBR,
                    ),
                )
            if near_branch:
                if not start <= ins.near_branch_target < start + size:
                    transfers.append(
                        (
                            ins.ip - start + fields.immediate_offset,
                            fields.immediate_size,
                            ins.near_branch_target,
                        )
                    )
            elif table_jump:
                table_jumps.append((ins, fields.displacement_offset))
        if len(data) != size or decoder.position != size:
            unresolved[-1] = "incomplete instruction decode"

        switches, tables, declared, declared_remaps = {}, [], {}, {}
        for ins, displacement in table_jumps:
            predecessor = previous.get(ins.ip)
            if predecessor is not None and predecessor.mnemonic in (
                Mnemonic.MOV,
                Mnemonic.PUSH,
            ):
                lookup = previous.get(predecessor.ip)
                if lookup is not None and lookup.mnemonic == Mnemonic.MOVZX:
                    predecessor = lookup
            remap = (
                predecessor
                if predecessor is not None and predecessor.mnemonic == Mnemonic.MOVZX
                else None
            )
            guard = previous.get(remap.ip) if remap is not None else predecessor
            if guard is None or guard.mnemonic != Mnemonic.JA:
                table = self._declared_switch_table(
                    match, ins, ins.ip + displacement, decoded, remap
                )
                if table is not None:
                    declared[ins.ip - start + displacement] = table
                    if table.remap:
                        declared_remaps[remap.next_ip - start - 4] = ("switch remap", table.remap)
                continue
            bound = previous.get(guard.ip)
            if bound is None:
                continue
            if bound.mnemonic == Mnemonic.CMP and bound.op1_kind == OpKind.REGISTER:
                bound = previous.get(bound.ip, bound)
            # Keep the existing guarded-switch analysis; only a few
            # instructions need Capstone's detailed Python operand objects.
            context = {
                item.address: item
                for item in self.decoder.disasm(
                    bytes(data[bound.ip - start : ins.next_ip - start]), bound.ip
                )
            }
            table = switch_table(self.pe, context[ins.ip], context, start, start + size)
            if (
                table is not None
                and ins.ip + displacement in fixups
                and all(target in decoded for target in table.slots)
                and (
                    remap is None or remap.ip + context[remap.ip].disp_offset in fixups
                )
            ):
                tables.append(table)
                switches[ins.ip - start + displacement] = (
                    "switch",
                    tuple(target - start for target in table.slots),
                )
                if remap is not None and table.remap:
                    offset = remap.ip - start + context[remap.ip].disp_offset
                    switches[offset] = ("switch remap", table.remap)

        end = start + size
        if declared and declared.keys() == self.switch_slots[match.orig_addr].keys():
            complete = [*tables, *declared.values()]
            boundary = start + match.size(ImageId.ORIG)
            discovered = self._switch_tail_end(start, boundary, complete)
            extra_slot = (
                discovered is not None
                and discovered in self.fixups
                and start <= int.from_bytes(self.image.read(discovered, 4), "little") < boundary
            )
            # A final zero selector can look like alignment. When the PDB
            # includes a declared remap, require its full trailing span.
            remap_tail = any(
                table.remap and table.remap_address + len(table.remap) == discovered
                for table in declared.values()
            )
            if (
                discovered is not None
                and not extra_slot
                and self._terminal_before(start, data, boundary, previous)
                and not self._branches_to_tail(decoded, boundary, discovered)
                and (
                    end in (boundary, discovered)
                    or not remap_tail and self._is_alignment(discovered, end)
                )
            ):
                tables = complete
                switches.update(
                    (offset, ("switch", tuple(target - start for target in table.slots)))
                    for offset, table in declared.items()
                )
                switches.update(declared_remaps)
        if any(table.address < end for table in tables):
            extent = original_extent(self.pe, start, {end})
            code_size = extent.size
            if not code_size and self.side == ImageId.RECOMP:
                original_size = match.size(ImageId.ORIG)
                boundaries = (start + original_size,) if original_size else ()
                if extent.reason == "non-padding gap":
                    # Reachable code may leave internal instructions behind.
                    # Keep them and prove the terminal before the first table
                    # using this image's instruction and alignment boundaries.
                    first_table = min(
                        min(table.address, table.remap_address or table.address)
                        for table in tables
                    )
                    boundaries = tuple(
                        boundary
                        for boundary in range(max(start + 1, first_table - 3), first_table + 1)
                        if self._is_alignment(boundary, first_table)
                    )
                for boundary in boundaries:
                    if (
                        start < boundary < end
                        and self._terminal_before(start, data, boundary, previous)
                        and all(start + offset < boundary for offset in switches)
                        and all(
                            target < boundary
                            for table in tables
                            for target in table.slots
                        )
                        and not self._branches_to_tail(decoded, boundary, end)
                    ):
                        code_size = boundary - start
                        break
            if 0 < code_size < size:
                tail_end = self._switch_tail_end(start, start + code_size, tables)
                if tail_end is not None and self._is_alignment(tail_end, end):
                    return self._read(match, code_size)
        if self.side == ImageId.RECOMP and data.endswith(
            (b"\xcc", b"\x90", b"\x8b\xff", b"\x8d\x49\x00")
        ):
            extent = original_extent(self.pe, start, {end})
            tail = start + extent.size
            # With an independent original end immediately before a final
            # alignment INT3, prove that the rebuilt instruction cannot return
            # into it and that no other transfer enters it.
            if (
                data.endswith(b"\xcc")
                and match.size(ImageId.ORIG) == size - 1
                and self._terminal_before(start, data, end - 1, previous)
                and not self._branches_to_tail(decoded, end - 1, end)
                and not any(end - 1 in table.slots for table in tables)
            ):
                tail = end - 1
            if (
                start < tail < end
                and self._is_alignment(tail, end)
                and all(self._unbound_padding(address) for address in range(tail, end))
            ):
                value = self._read(match, tail - start)
                return replace(value, display_size=value.display_size or tail - start)
        display_end = self._switch_tail_end(start, end, tables) if tables else None

        def relocate(offset, width, kind, target):
            if not 0 <= offset < offset + width <= size:
                unresolved[offset] = "relocation crosses function boundary"
                return
            if any(position in occupied for position in range(offset, offset + width)):
                unresolved[offset] = "overlapping relocation"
                return
            occupied.update(range(offset, offset + width))
            if offset in switches:
                identity, reason = switches[offset], None
            else:
                identity, reason = self.reference(
                    target, start, size, *accesses.get(offset, (0, False))
                )
            if reason:
                unresolved[offset] = reason
            data[offset : offset + width] = bytes(width)
            signatures.append((offset, width, kind, identity))

        for fixup in fixups:
            offset = fixup - start
            if operand_fields.get(fixup) != 4 or offset + 4 > len(data):
                unresolved[offset] = "relocation outside a 32-bit operand"
                continue
            target = struct.unpack_from("<I", data, offset)[0]
            relocate(offset, 4, "absolute", target)

        # Recover symbolic targets for direct calls and jumps whose
        # relocations were resolved by the linker.
        for offset, width, target in transfers:
            relocate(offset, width, "relative", target)
        return FunctionObject(
            name=match.get("symbol") or match.best_name() or hex(match.orig_addr),
            size=size,
            normalized_data=bytes(data),
            relocations=tuple(sorted(signatures)),
            unresolved_relocations=tuple(sorted(unresolved)),
            address=start,
            unresolved_reasons=tuple(sorted(unresolved.items())),
            display_size=display_end - start if display_end is not None else None,
            instructions=tuple(
                (ip - start, ins.next_ip - ip) for ip, ins in decoded.items()
            ),
        )
