"""Conservative pointer provenance for simple, straight-line increment loops."""

from capstone import Cs, CS_ARCH_X86, CS_MODE_32
from .const import JUMP_MNEMONICS
from .types import DisasmLiteInst


REGISTER_FAMILIES = (
    {"eax", "ax", "ah", "al"},
    {"ebx", "bx", "bh", "bl"},
    {"ecx", "cx", "ch", "cl"},
    {"edx", "dx", "dh", "dl"},
    {"esi", "si"},
    {"edi", "di"},
    {"ebp", "bp"},
)
CONTROL_TRANSFERS = JUMP_MNEMONICS | {
    "ret",
    "retf",
    "iret",
    "iretd",
    "int",
    "int1",
    "int3",
    "into",
    "sysenter",
    "sysexit",
    "syscall",
    "sysret",
    "ud2",
    "hlt",
}


def pointer_loop_bases(
    instructions: list[DisasmLiteInst], data: bytes, start_addr: int
) -> dict[int, int]:
    """Return CMP address -> dominating MOV's immediate pointer base.

    Recognize only loops with a single backedge, no calls/internal branches,
    positive constant increments, and no other writes to any part of the pointer
    register. Reject external branches entering after the seed. This keeps the
    loopback provenance sound without guessing at joins in arbitrary control flow.
    """
    result: dict[int, int] = {}
    by_address = {inst.address: i for i, inst in enumerate(instructions)}
    writes: dict[int, set[str] | None] = {}
    disassembler: Cs | None = None

    def written_registers(inst: DisasmLiteInst) -> set[str] | None:
        nonlocal disassembler
        if inst.address in writes:
            return writes[inst.address]
        if disassembler is None:
            disassembler = Cs(CS_ARCH_X86, CS_MODE_32)
            disassembler.detail = True
        offset = inst.address - start_addr
        decoded = list(
            disassembler.disasm(
                data[offset : offset + inst.size], inst.address, count=1
            )
        )
        if len(decoded) != 1 or decoded[0].size != inst.size:
            writes[inst.address] = None
        else:
            try:
                _, written = decoded[0].regs_access()
                writes[inst.address] = {decoded[0].reg_name(reg) for reg in written}
            except Exception:
                # Unsupported instruction details are not evidence for provenance.
                writes[inst.address] = None
        return writes[inst.address]

    for cmp_index, comparison in enumerate(instructions[:-1]):
        if comparison.mnemonic != "cmp":
            continue
        operands = comparison.op_str.split(", ")
        if len(operands) != 2:
            continue
        register = operands[0]
        family = next((group for group in REGISTER_FAMILIES if register in group), None)
        if family is None or not register.startswith("e"):
            continue
        try:
            int(operands[1], 0)
        except ValueError:
            continue
        backedge = instructions[cmp_index + 1]
        if backedge.mnemonic not in {"jl", "jb", "jne"}:
            continue
        try:
            loop_start = by_address[int(backedge.op_str, 0)]
        except (ValueError, KeyError):
            continue
        if loop_start >= cmp_index:
            continue

        # Find the last definition before the loop, without crossing control flow.
        seed_index = loop_start - 1
        while seed_index >= 0:
            seed = instructions[seed_index]
            written = written_registers(seed)
            if (
                seed.mnemonic in CONTROL_TRANSFERS
                or seed.mnemonic.startswith("call")
                or written is None
            ):
                break
            if written & family:
                parts = seed.op_str.split(", ")
                if seed.mnemonic != "mov" or len(parts) != 2 or parts[0] != register:
                    break
                try:
                    base = int(parts[1], 0)
                except ValueError:
                    break

                valid = all(
                    current.address + current.size == following.address
                    for current, following in zip(
                        instructions[seed_index : cmp_index + 1],
                        instructions[seed_index + 1 : cmp_index + 2],
                    )
                )
                if not valid:
                    break
                incremented = False
                for body in instructions[seed_index + 1 : cmp_index]:
                    body_writes = written_registers(body)
                    if (
                        body.mnemonic in CONTROL_TRANSFERS
                        or body.mnemonic.startswith("call")
                        or body_writes is None
                    ):
                        valid = False
                        break
                    if body_writes & family:
                        args = body.op_str.split(", ")
                        if body.mnemonic == "inc" and args == [register]:
                            incremented = True
                        elif (
                            body.mnemonic == "add"
                            and len(args) == 2
                            and args[0] == register
                        ):
                            try:
                                valid = int(args[1], 0) > 0
                            except ValueError:
                                valid = False
                            incremented |= valid
                        else:
                            valid = False
                        if not valid:
                            break

                # Every incoming edge after MOV would bypass the known seed or
                # change the loop's path. Its own backedge is the sole exception.
                if valid and incremented:
                    for branch in instructions:
                        if (
                            branch.address == backedge.address
                            or branch.mnemonic not in JUMP_MNEMONICS
                        ):
                            continue
                        try:
                            target = int(branch.op_str, 0)
                        except ValueError:
                            # An indirect jump can enter anywhere; do not guess.
                            valid = False
                            break
                        if seed.address < target <= backedge.address:
                            valid = False
                            break
                    if valid:
                        result[comparison.address] = base
                break
            seed_index -= 1

    return result
