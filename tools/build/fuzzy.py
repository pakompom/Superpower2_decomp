"""Conservative x86 comparisons for triage, separate from byte matching."""

from collections import deque
from dataclasses import dataclass

from iced_x86 import (
    Code,
    Decoder,
    FlowControl,
    Instruction,
    InstructionInfoFactory,
    MemorySizeExt,
    Mnemonic,
    OpAccess,
    OpKind,
    Register,
    RegisterExt,
)


@dataclass
class _Step:
    instruction: Instruction
    references: tuple
    copies: tuple
    targets: tuple = ()


def _padding(ins):
    if ins.mnemonic == Mnemonic.NOP:
        return True
    if not RegisterExt.is_gpr32(ins.op0_register):
        return False
    if ins.mnemonic == Mnemonic.MOV:
        return ins.op0_register == ins.op1_register
    return (
        ins.mnemonic == Mnemonic.LEA
        and ins.op0_register == ins.memory_base
        and not ins.memory_index
        and not ins.memory_displacement
    )


def _decode(size, data, relocations):
    """Keep operand identities, and number local targets by operation, not byte."""
    decoder = Decoder(32, data)
    if size != len(data):
        return None
    references = {offset: (width, kind, value) for offset, width, kind, value in relocations}
    if len(references) != len(relocations):
        return None
    steps = []
    positions = {}
    copies = []
    padding = []
    for ins in decoder:
        if ins.is_invalid:
            return None
        # A branch can skip some or all of the copies before an operation.
        positions[ins.ip] = (len(steps), len(copies))
        fields = decoder.get_constant_offsets(ins)
        refs = []
        for field in ("displacement", "immediate"):
            size = getattr(fields, field + "_size")
            if not size:
                continue
            ref = references.pop(ins.ip + getattr(fields, field + "_offset"), None)
            if ref:
                width, kind, value = ref
                if width != size or value is None or value[0] == "local":
                    return None
                refs.append((field, kind, value))
        if not refs and not (ins.has_lock_prefix or ins.has_rep_prefix or ins.has_repne_prefix):
            if _padding(ins):
                padding.append((len(steps), ins))
                continue
            if (
                ins.mnemonic == Mnemonic.MOV
                and RegisterExt.is_gpr32(ins.op0_register)
                and RegisterExt.is_gpr32(ins.op1_register)
                and ins.op0_register not in (Register.ESP, Register.EBP)
                and ins.op1_register not in (Register.ESP, Register.EBP)
            ):
                copies.append((ins.op0_register, ins.op1_register))
                continue
        steps.append(_Step(ins, tuple(refs), tuple(copies)))
        copies.clear()
    if not steps or references or copies:
        return None
    for step in steps:
        ins = step.instruction
        if ins.op0_kind == OpKind.NEAR_BRANCH32:
            if not step.references:
                target = positions.get(ins.near_branch_target)
                if target is None or target[0] >= len(steps) or ins.flow_control == FlowControl.CALL:
                    return None
                step.targets = (target,)
            ins.as_near_branch()
            ins.near_branch32 = 0
        elif ins.op0_kind in (OpKind.NEAR_BRANCH16, OpKind.FAR_BRANCH16, OpKind.FAR_BRANCH32):
            return None
        for field, kind, value in step.references:
            if value[0] == "switch":
                if len(step.references) != 1 or ins.flow_control != FlowControl.INDIRECT_BRANCH:
                    return None
                step.targets = tuple(positions.get(n) for n in value[1])
                if any(n is None or n[0] >= len(steps) for n in step.targets):
                    return None
                step.references = ((field, kind, "switch"),)
    return steps, padding


_IDENTITY = frozenset((r, r) for r in range(Register.EAX, Register.EDI + 1))
_RETURN = _IDENTITY - {(Register.ECX, Register.ECX)}
_EXPLICIT = {
    Mnemonic.MOV, Mnemonic.MOVZX, Mnemonic.MOVSX, Mnemonic.LEA,
    Mnemonic.TEST, Mnemonic.CMP, Mnemonic.ADD, Mnemonic.SUB, Mnemonic.AND,
    Mnemonic.OR, Mnemonic.XOR, Mnemonic.INC, Mnemonic.DEC, Mnemonic.NEG,
    Mnemonic.NOT, Mnemonic.PUSH, Mnemonic.POP,
}


def _copy_values(pairs, copies, side):
    for dst, src in copies:
        # Copying a register kills its old value but can give a value several
        # equivalent homes. Never infer equality just from the register name.
        pairs = frozenset(
            (dst, b) if side == 0 else (a, dst)
            for a, b in pairs if (a, b)[side] == src
        ) | frozenset(pair for pair in pairs if pair[side] != dst)
    return pairs


def _stack_operation(step, depth):
    """Express a stack access relative to ESP on entry to a straight-line run."""
    ins = step.instruction
    if step.copies or step.references or ins.has_lock_prefix or ins.segment_prefix:
        return None
    touched = set()
    if ins.code in (Code.PUSH_R32, Code.PUSHD_IMM8, Code.PUSHD_IMM32):
        # Preserve push order. Other accesses are restricted to addresses
        # above the initial stack pointer, disjoint from all pushed words.
        touched.add("push")
    elif (
        ins.mnemonic in (Mnemonic.MOV, Mnemonic.LEA)
        and OpKind.MEMORY in (ins.op0_kind, ins.op1_kind)
        and ins.memory_base == Register.ESP
        and not ins.memory_index
        and depth <= ins.memory_displacement < 0x80000000
    ):
        ins = ins.copy()
        ins.memory_displacement -= depth
        ins.memory_displ_size = 4
        offset = ins.memory_displacement
        if ins.mnemonic == Mnemonic.MOV:
            touched.update(range(offset, offset + MemorySizeExt.size(ins.memory_size)))
    else:
        return None
    for i in range(ins.op_count):
        if ins.op_kind(i) == OpKind.REGISTER:
            reg = ins.op_register(i)
            if not RegisterExt.is_gpr(reg) or RegisterExt.full_register32(reg) == Register.ESP:
                return None
            touched.add(("reg", RegisterExt.full_register32(reg)))
    return ins, touched


def _independent_order(left, right):
    """Match by adjacent swaps of operations touching disjoint registers/bytes."""
    remaining = list(right)
    for expected in left:
        for i, candidate in enumerate(remaining):
            if expected == candidate:
                remaining.pop(i)
                break
            if expected[1] & candidate[1]:
                return False
        else:
            return False
    return True


def _align_stack_operations(left, right, entries, changes):
    i = 0
    while i < len(left):
        start = i
        a, b = [], []
        depth_a = depth_b = 0
        while i < len(left) and (i == start or i not in entries):
            x = _stack_operation(left[i], depth_a)
            y = _stack_operation(right[i], depth_b)
            if x is None or y is None:
                break
            a.append(x)
            b.append(y)
            depth_a += 4 if x[0].mnemonic == Mnemonic.PUSH else 0
            depth_b += 4 if y[0].mnemonic == Mnemonic.PUSH else 0
            i += 1
        if a != b and _independent_order(a, b):
            # Compare the inputs and outputs of the two equivalent schedules
            # in the same order during the register data-flow pass.
            right[start:i] = left[start:i]
            changes.add("stack scheduling")
        if i == start:
            i += 1


_FLOAT_PAIRS = {
    Code.FLD_M32FP: (Code.FADD_M32FP, Code.FMUL_M32FP),
    Code.FLD_M64FP: (Code.FADD_M64FP, Code.FMUL_M64FP),
}
_FLOAT_READS = set(_FLOAT_PAIRS).union(*_FLOAT_PAIRS.values())


def _fold_reused_factor(steps):
    """Keep the product and the surviving factor in their original x87 slots."""
    entries = {i for step in steps for i, _ in step.targets}
    removed = set()
    for i in range(len(steps) - 5):
        if i in removed or steps[i].instruction.code != Code.FLD_M32FP:
            continue
        group = steps[i:i + 6]
        a, b, dup, mul, swap, store = (step.instruction for step in group)
        if (
            b.code != Code.FLD_M32FP or store.code != Code.FSTP_M32FP
            or dup.code != Code.FLD_STI or dup.op0_register != Register.ST0
            or mul.code != Code.FMULP_STI_ST0 or mul.op0_register != Register.ST2
            or swap.code != Code.FXCH_ST0_STI or swap.op1_register != Register.ST1
            or any(ins.len != 2 for ins in (dup, mul, swap))
            or any(ins.memory_base != Register.ESP or ins.memory_index or ins.segment_prefix
                   for ins in (a, b, store))
            or any(step.copies or step.references for step in group)
            or any(j in entries for j in range(i + 1, i + 6))
        ):
            continue
        # FLD a, FLD b, FLD ST(0), FMULP ST(2), FXCH ST(1) leaves
        # [a*b, b]. The shorter sequence reads a directly in FMUL.
        # Both immediately round and pop the same product with FSTP.
        product = a.copy()
        product.code = Code.FMUL_M32FP
        steps[i:i + 3] = [group[1], group[2], _Step(product, (), ())]
        removed.update((i + 3, i + 4))
    if not removed:
        return steps
    kept = [i for i in range(len(steps)) if i not in removed]
    indices = {old: new for new, old in enumerate(kept)}
    for step in steps:
        if step.targets:
            step.targets = tuple((indices[i], skip) for i, skip in step.targets)
    return [steps[i] for i in kept]


def _schedule_addresses(steps, entries):
    """Move independent address calculations ahead of ordinary x87 reads."""
    moves = []
    for i in range(1, len(steps)):
        step = steps[i]
        ins = step.instruction
        if (
            ins.code not in (Code.MOV_R32_RM32, Code.LEA_R32_M)
            or ins.op1_kind != OpKind.MEMORY or ins.op0_register == Register.ESP
            or step.copies or step.references or ins.segment_prefix
        ):
            continue
        j = i
        while j > 0 and j not in entries:
            prev = steps[j - 1]
            read = prev.instruction
            if (
                read.code not in _FLOAT_READS or prev.copies or prev.references
                or read.segment_prefix
                or any(reg and (not RegisterExt.is_gpr32(reg) or reg == ins.op0_register)
                       for reg in (read.memory_base, read.memory_index))
            ):
                break
            j -= 1
        if j != i:
            steps[j:i + 1] = [step, *steps[j:i]]
            moves.append((i, j))
    return moves


def _align_float_operands(left, right, entries, changes):
    """A single commutative operation on the same two ordinary finite values."""
    if _schedule_addresses(left, entries) != _schedule_addresses(right, entries):
        changes.add("address scheduling")
    for i in range(1, len(left)):
        a, b = left[i - 1], left[i]
        c, d = right[i - 1], right[i]
        if (
            i in entries or b.copies or d.copies
            or a.instruction.code not in _FLOAT_PAIRS
            or b.instruction.code not in _FLOAT_PAIRS[a.instruction.code]
            or a.instruction.code != c.instruction.code
            or b.instruction.code != d.instruction.code
            or a.references != d.references or b.references != c.references
        ):
            continue
        load, op = d.instruction.copy(), c.instruction.copy()
        load.code, op.code = c.instruction.code, d.instruction.code
        if (
            load == a.instruction and op == b.instruction
            and (load != c.instruction or a.references != c.references)
        ):
            # Keep the register definitions at the entry to the pair. Do not
            # reassociate arithmetic, change precision or move a store.
            right[i - 1] = _Step(load, d.references, c.copies)
            right[i] = _Step(op, c.references, ())
            changes.add("floating operand order")


def _address(left, right, equal, changes):
    if left.mnemonic != Mnemonic.LEA and left.memory_segment != right.memory_segment:
        return False
    a, b = left.memory_base, left.memory_index
    c, d = right.memory_base, right.memory_index

    def same(x, y):
        return (x, y) in equal if RegisterExt.is_gpr32(x) else x == y

    if same(a, c) and same(b, d):
        if (a, b) != (c, d):
            changes.add("registers")
    elif left.memory_index_scale == right.memory_index_scale == 1 and same(a, d) and same(b, c):
        changes.add("address order")
    else:
        return False
    right.memory_base, right.memory_index = a, b
    return True


def _self_test(ins):
    return (
        ins.mnemonic in (Mnemonic.TEST, Mnemonic.OR)
        and RegisterExt.is_gpr32(ins.op0_register)
        and ins.op0_register == ins.op1_register
        and not ins.has_lock_prefix
    )


def _same_cleanup_encoding(left, right):
    """A short or near jump can also occur in a separately emitted cleanup."""
    if len(left) != 1 or len(right) != 1 or left[0][:2] != right[0][:2]:
        return False
    a, b = left[0][2], right[0][2]
    if a[0] != "eh" or a[:3] != b[:3]:
        return False
    # Keep the handler, catches, state transitions and cleanup identities
    # exact. Only compare the bodies of independently paired actions.
    before, after = a[3], b[3]
    if before[:2] != after[:2] or len(before[2]) != len(after[2]):
        return False
    for x, y in zip(before[2], after[2]):
        if x == y:
            continue
        if x[:2] != y[:2] or x[1] is None:
            return False
        steps = _decode(*x[2])
        if steps is None or steps != _decode(*y[2]):
            return False
    return True


def _transfer(left, right, equal, factory, changes):
    """Require the same inputs to each operation before pairing its outputs."""
    if len(left.targets) != len(right.targets):
        return None
    if left.references != right.references:
        if not _same_cleanup_encoding(left.references, right.references):
            return None
        changes.add("cleanup encoding")
    a, b = left.instruction, right.instruction.copy()
    if a.code != b.code:
        if not (_self_test(a) and _self_test(b)):
            return None
        # OR r,r writes r back unchanged and sets the same flags as TEST r,r.
        a = a.copy()
        a.code = b.code = Code.TEST_RM32_R32
        changes.add("self-test")
    if a.len != b.len:
        changes.add("encoding")
    if OpKind.MEMORY in (a.op0_kind, a.op1_kind) and not _address(a, b, equal, changes):
        return None
    if a.mnemonic not in _EXPLICIT:
        # Calls may use LTCG-specific argument registers. Do not assume a
        # standard call ABI or infer the implicit effects of unusual opcodes.
        if a != b:
            return None
        if a.mnemonic == Mnemonic.RET:
            return _IDENTITY if _RETURN <= equal else None
        if a.flow_control == FlowControl.NEXT or left.targets:
            if not any(RegisterExt.is_gpr(r.register) for r in factory.info(a).used_registers()):
                return equal
        return _IDENTITY if _IDENTITY <= equal else None

    info_a, info_b = factory.info(a), factory.info(b)
    writes = []
    if a.mnemonic in (Mnemonic.PUSH, Mnemonic.POP):
        writes.append((Register.ESP, Register.ESP))
    for i in range(a.op_count):
        if a.op_kind(i) != b.op_kind(i) or info_a.op_access(i) != info_b.op_access(i):
            return None
        if a.op_kind(i) != OpKind.REGISTER:
            continue
        x, y = a.op_register(i), b.op_register(i)
        if not (RegisterExt.is_gpr(x) and RegisterExt.is_gpr(y)):
            if x != y:
                return None
            continue
        u, v = RegisterExt.full_register32(x), RegisterExt.full_register32(y)
        if x != y:
            if (
                not (RegisterExt.is_gpr32(x) and RegisterExt.is_gpr32(y))
                or {x, y} & {Register.ESP, Register.EBP}
            ):
                return None
            b.set_op_register(i, x)
            changes.add("registers")
        access = info_a.op_access(i)
        if access in (OpAccess.READ, OpAccess.READ_WRITE) or x != u:
            if (u, v) not in equal:
                return None
        if access in (OpAccess.WRITE, OpAccess.READ_WRITE):
            writes.append((u, v))
    if a != b:
        return None
    for x, y in writes:
        equal = frozenset((u, v) for u, v in equal if u != x and v != y) | {(x, y)}
    return equal


def _same_block_graph(left, right):
    """Prove a permutation by following every taken and fall-through edge."""
    pending = [(0, 0)]
    paired = {}
    used = set()
    while pending:
        i, j = pending.pop()
        if i in paired:
            if paired[i] != j:
                return False
            continue
        if j in used or i >= len(left) or j >= len(right):
            return False
        paired[i] = j
        used.add(j)
        a, b = left[i], right[j]
        # Require identical operations here, without inferring any register
        # changes. This also keeps each relocation with its instruction.
        if (
            a.instruction != b.instruction or a.references != b.references
            or a.copies != b.copies or len(a.targets) != len(b.targets)
        ):
            return False
        for (x, skip_a), (y, skip_b) in zip(a.targets, b.targets):
            if skip_a != skip_b:
                return False
            pending.append((x, y))
        flow = a.instruction.flow_control
        if flow in (FlowControl.NEXT, FlowControl.CONDITIONAL_BRANCH, FlowControl.CALL, FlowControl.INDIRECT_CALL):
            pending.append((i + 1, j + 1))
        elif flow == FlowControl.INDIRECT_BRANCH and not a.targets:
            return False
        elif flow not in (FlowControl.RETURN, FlowControl.UNCONDITIONAL_BRANCH, FlowControl.INDIRECT_BRANCH):
            return False
    # There is no independent layout anchor for unreachable instructions.
    return len(paired) == len(left) == len(right)


def fuzzy_differences(original, rebuilt):
    """Return the allowed differences, or None if equivalence is uncertain."""
    if original.unresolved_relocations or rebuilt.unresolved_relocations or original.name != rebuilt.name:
        return None
    changes = set()
    first = _decode(original.size, original.normalized_data, original.relocations)
    second = _decode(rebuilt.size, rebuilt.normalized_data, rebuilt.relocations)
    if not first or not second:
        return None
    left, padding_a = first
    right, padding_b = second
    if len(left) != len(right):
        left, right = _fold_reused_factor(left), _fold_reused_factor(right)
        changes.add("floating factor reuse")
    if len(left) != len(right):
        return None
    if padding_a != padding_b:
        changes.add("padding")
    if any(a.targets != b.targets for a, b in zip(left, right)) and _same_block_graph(left, right):
        return sorted(changes | {"block order"})
    entries = {i for steps in (left, right) for step in steps for i, _ in step.targets}
    _align_stack_operations(left, right, entries, changes)
    _align_float_operands(left, right, entries, changes)
    factory = InstructionInfoFactory()
    pending = deque()
    incoming = {}

    def enter(i, skip_a, skip_b, pairs):
        copies_a = left[i].copies[skip_a:]
        copies_b = right[i].copies[skip_b:]
        if copies_a != copies_b:
            changes.add("registers")
        pairs = _copy_values(pairs, copies_a, 0)
        pairs = _copy_values(pairs, copies_b, 1)
        # At joins (including loop headers) a register correspondence
        # must hold on every incoming path. Revisit when a fact is lost.
        previous = incoming.get(i)
        merged = pairs if previous is None else previous & pairs
        if merged != previous:
            incoming[i] = merged
            pending.append(i)

    enter(0, 0, 0, _IDENTITY)
    while pending:
        i = pending.popleft()
        a, b = left[i], right[i]
        result = _transfer(a, b, incoming[i], factory, changes)
        if result is None:
            return None
        for (x, skip_a), (y, skip_b) in zip(a.targets, b.targets):
            if x != y:
                return None
            enter(x, skip_a, skip_b, result)
        flow = a.instruction.flow_control
        if flow in (FlowControl.CALL, FlowControl.INDIRECT_CALL) and i + 1 == len(left):
            # The existing extent reader ends functions at non-returning
            # throw helpers. Both calls and the complete inputs must match.
            if not a.references:
                return None
        elif flow in (FlowControl.NEXT, FlowControl.CONDITIONAL_BRANCH, FlowControl.CALL, FlowControl.INDIRECT_CALL):
            if i + 1 == len(left):
                return None
            enter(i + 1, 0, 0, result)
    # MSVC leaves occasional unreachable jumps. Require the same operation,
    # copies, references and destinations even outside the traversed graph.
    for i, (a, b) in enumerate(zip(left, right)):
        if i not in incoming and a != b:
            return None
    return sorted(changes or {"encoding"})
