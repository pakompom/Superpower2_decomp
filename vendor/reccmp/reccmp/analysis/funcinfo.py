"""Parsing SEH (Structured Exception Handling) data.
https://www.openrce.org/articles/full_view/21"""

import re
import struct
from typing import Iterator, NamedTuple
from typing_extensions import Buffer
from capstone import CS_ARCH_X86, CS_MODE_32, CS_GRP_JUMP, CS_GRP_RET, CS_GRP_CALL, Cs
from capstone.x86 import X86_OP_IMM
from reccmp.formats import PEImage
from reccmp.formats.exceptions import (
    InvalidVirtualAddressError,
    InvalidVirtualReadError,
)

# Magic strings:
# - 0x19930520: up to VC6
# - 0x19930521: VC7.x(2002-2003)
# - 0x19930522: VC8 (2005)
FUNCINFO_MAGIC_RE = re.compile(rb"[\x20-\x22]\x05\x93\x19", flags=re.S)


# Match `mov eax, ____` instructions followed by jmp opcode. `B8 .... E9`
MOV_EAX_RE = re.compile(rb"(?=\xb8(.{4})\xe9)", flags=re.S)

_decoder = Cs(CS_ARCH_X86, CS_MODE_32)
_decoder.detail = True


class UnwindMapEntry(NamedTuple):
    target_state: int
    action_addr: int


class FuncInfo(NamedTuple):
    addr: int
    unwinds: tuple[UnwindMapEntry, ...]
    header: tuple[int, ...] = ()
    size: int = 0


def find_funcinfo_offsets_in_buffer(buf: Buffer) -> Iterator[int]:
    """Return offsets of the FuncInfo magic number."""
    for match in FUNCINFO_MAGIC_RE.finditer(buf):
        yield match.start()


def find_funcinfo_in_buffer(buf: Buffer, base_addr: int) -> Iterator[FuncInfo]:
    """Parse the FuncInfo struct and return its location."""
    for ofs in find_funcinfo_offsets_in_buffer(buf):
        magic = struct.unpack_from("<I", buf, offset=ofs)[0]
        size = 28 + (magic - 0x19930520) * 4
        if ofs + size > len(buf):
            continue
        header = struct.unpack_from("<" + "I" * (size // 4), buf, offset=ofs)
        max_state, unwind_map_addr = header[1:3]
        if max_state > 0x10000:
            continue
        unwind_map_ofs = unwind_map_addr - base_addr
        if max_state and not 0 <= unwind_map_ofs <= len(buf) - 8 * max_state:
            continue
        unwinds = tuple(
            UnwindMapEntry(
                *struct.unpack_from("<iI", buf, offset=unwind_map_ofs + 8 * i)
            )
            for i in range(max_state)
        )
        if any(not -1 <= entry.target_state < max_state for entry in unwinds):
            continue
        yield FuncInfo(addr=base_addr + ofs, unwinds=unwinds, header=header, size=size)


def find_funcinfo(image: PEImage) -> Iterator[FuncInfo]:
    """Find all FuncInfo structs in the image."""
    for region in image.get_const_regions():
        yield from find_funcinfo_in_buffer(region.data, region.addr)


def find_mov_eax_jmp_in_buffer(
    buf: Buffer, base_addr: int = 0
) -> Iterator[tuple[int, bytes]]:
    """Return offsets in the buffer that match a `mov eax, ____` instruction followed by `jmp`."""
    for match in MOV_EAX_RE.finditer(buf):
        yield (base_addr + match.start(), match.group(1))


def find_eh_handlers(image: PEImage) -> Iterator[tuple[int, FuncInfo]]:
    """Find each SEH handler's dispatch tail and associated FuncInfo struct."""

    # There can be multiple code and const data sections in a program.
    # I'm not sure how the pairing of those would work (or if we could recognize it)
    # so we begin by detecting all FuncInfo structs before searching for the handlers.
    all_funcinfo = list(find_funcinfo(image))

    # Convert the FuncInfo address back into the LE byte string so it's easier to match it.
    bytes_to_addr = {struct.pack("<I", f.addr): f for f in all_funcinfo}

    for region in image.get_code_regions():
        for handler_addr, funcinfo_bytes in find_mov_eax_jmp_in_buffer(
            region.data, region.addr
        ):
            # If the address in the MOV EAX is one of our FuncInfo addresses
            if (funcinfo := bytes_to_addr.get(funcinfo_bytes)) is not None:
                # Return the EH handler address and the referenced FuncInfo struct
                yield (handler_addr, funcinfo)


def handler_funcinfo(image: PEImage, address: int, tails: dict[int, FuncInfo]):
    """Read an EH dispatch wrapper, including its optional GS-cookie checks."""
    for instruction in _decoder.disasm(image.read(address, 96), address):
        if instruction.address in tails:
            return instruction.address + 10 - address, tails[instruction.address]
        if instruction.group(CS_GRP_JUMP) or instruction.group(CS_GRP_RET):
            break
    return None


def function_eh_handler(
    image: PEImage, address: int, size: int, tails: dict[int, FuncInfo]
):
    previous = None
    for instruction in _decoder.disasm(image.read(address, min(size, 80)), address):
        if (
            instruction.mnemonic == "push"
            and instruction.operands[0].type == X86_OP_IMM
        ):
            value = instruction.operands[0].imm & 0xFFFFFFFF
            if previous == 0xFFFFFFFF:
                try:
                    handler = handler_funcinfo(image, value, tails)
                except (InvalidVirtualAddressError, InvalidVirtualReadError):
                    handler = None
                if handler is not None:
                    return value, *handler
            previous = value
        else:
            previous = None
        if instruction.group(CS_GRP_CALL) or instruction.group(CS_GRP_JUMP):
            break
    return None
