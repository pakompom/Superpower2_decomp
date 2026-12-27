"""Classify full original function ranges without using comparison scores."""

from __future__ import annotations

import argparse
import csv
import json
import re
import struct
import subprocess
from collections import Counter, defaultdict
from difflib import SequenceMatcher
from operator import attrgetter
from pathlib import Path

from iced_x86 import Decoder, Mnemonic, OpKind, Register
from pydemumble import demangle
from reccmp.analysis.funcinfo import find_eh_handlers, function_eh_handler
from reccmp.formats import detect_image

from .bootstrap_matches import relocations
from .compare_functions import read_target_map, union_size, validate_pdb
from .pdb import OUTPUT as PDB_INDEX
from .pe import PeImage
from .project import get_target, targets
from .structural_matches import (
    bodies,
    reference_evidence,
    structural_pairs,
    unique_shapes,
)
from .target_map import exports, ida_database, public_rows, rtti_vtables
from .toolchain import SDK, VC

GAME_SCOPES = (
    "SP2::",
    "Map::",
    "EHEActions::",
    "EHEObjectives::",
    "EHEConditions::",
    # Client movie integration and adaptive music are defined in SDK source.
    "GDShowComponents::",
    "CTextureRenderer::",
    "SetThemeFromArena(",
    "SetRandomTheme(",
    # The SDK headers define these map and rendering implementations.
    "Hector::GMatrix4x4<",
    "Hector::GVector2D<",
    "Hector::Geometry::",
    "Hector::GImage2DGeneric::",
    "Hector::GStateMachineItf::",
    "Hector::GState::",
    "CGFX_Color_Parameter::",
    "GXMLAttribute::",
    "SDK::GUI::GAnchorPoints::",
    "SDK::GUI::GEventData::",
    "DisplayObjectives(",
)
GAME_EXPORTS = {
    "GetInterfaceDescription",
    "GetInterfaceName",
    "GetInterfaceVersion",
    "Get_Client",
    "Get_Server",
}
RECOVERY_GAME_SCOPES = {
    "ginger_sdk": (
        "SDK::",
        "GMovieController::",
        "CSteamAchievements::",
        "THQNOImpl::",
        "`anonymous namespace'::HiddenGameClient::",
        "`anonymous namespace'::HiddenGameServer::",
    ),
    "ginger_graphic_dx": ("GFX::", "GDX::", "CGFX_", "CGDX_"),
    "ginger_sound_dx": ("SFX::", "CSDX_", "CSFX_"),
    "firebird_adapter": (
        "DB::GFirebird::",
        "DB::FirebirdDataType(",
        "DB::AppendFirebirdRow(",
    ),
    "joshua": (
        "Joshua_CommandLineAndMainLoop",
        "JoshuaWndProc(",
        "JoshuaTokenizeCommandLine",
        "_WinMain@16",
    ),
    "video_config": ("GVideoConfigApp::", "GVideoConfigDlg::"),
}
RECOVERY_EXPORTS = GAME_EXPORTS | {
    "GetRendererObject",
    "Get_Player_Object",
    "Get_Database_Object",
}
RECOVERY_LIBRARY_SCOPES = (
    "AbstractDOMParser::",
    "XercesDOMParser::",
    "GXMLWriter::",
    "type_info::",
    "Hector::GConsole::",
    "Hector::GWin32UIConsole::",
    "Hector::GWin32UIConsole::GWndThread::",
    "DB::GTable::",
    "CCallbackImpl<",
    "CCallback<",
    "CCallResult<",
)
LIBRARY_SCOPES = (
    "std::",
    "stdext::",
    "Concurrency::",
    "ATL::",
    "Hector::GSmartPtr<",
    "Hector::GSafePtr<",
    "Hector::GJoinedVectors<",
    "Hector::GBinaryHeap<",
    "Hector::GTree<",
    "Hector::GTreeNode<",
    "Hector::GSymmetricMatrix<",
    "Hector::GIBuffer::",
    "Hector::GOBuffer::",
    "Hector::GIOBuffer::",
    "Hector::GMemoryBuffer::",
    "Hector::GBasicCharScanner::",
    "Hector::GString::",
    "Hector::GSString::",
    "Hector::GDateTime::",
    "Hector::GTimeSpan::",
    "Hector::GTimeCounter::",
    "Hector::GLogger::",
    "Hector::GThread::",
    "Hector::GMutex::",
    "Hector::GSemaphore::",
    "Hector::DesignPattern::GSubject::",
    "Hector::DesignPattern::GObserver::",
    "Hector::CleanPath(",
    "Hector::Util::Sleep(",
    "Hector::Util::StopThread(",
    "Hector::Util::RoundToPowerOfTwo(",
    "Hector::Sort::",
    "Hector::Util::GetSortedVectorIndices<",
    "Hector::Util::ReplaceEndLinesByRealEndLines(",
    "Hector::Util::TimeStamp(",
    "Hector::Util::ReportError(",
    "Hector::operator+(char const *, class Hector::GString const &)",
    "Hector::operator+(wchar_t const *, class Hector::GString const &)",
    "Hector::operator+(char const *, class Hector::GSString const &)",
    "DB::GTableHolder<",
    "DB::GTableHolderInternal::",
)
GENERATED_NAMES = (
    "dynamic initializer for",
    "dynamic atexit destructor for",
    "scalar deleting destructor",
    "vector deleting destructor",
    "scalar deleting dtor",
    "vector deleting dtor",
    "default ctor closure",
)
RUNTIME_PREFIXES = (
    "__ehhandler$",
    "__unwindfunclet$",
    "__catch$",
    "__Unwind(",
    "SEH_",
    "__security_",
    "_security_",
    "__RTC_",
    "__EH_",
    "__SEH_",
    "__alloca_probe",
)
RUNTIME_NAMES = {"_ceilf", "_floorf", "swprintf"}
CALLING_CONVENTION = re.compile(
    r"\b__(?:thiscall|fastcall|cdecl|stdcall|vectorcall)\s+"
)
ALIAS_COUNT = re.compile(r"(\d+) co-located PDB public aliases")
ENGINE_OWNERS = {
    "hector.lib": (
        "Hector::GMatrix",
        "Hector::GPixelManager::",
        "Hector::GImage2D::",
        "Hector::GImage2DGeneric::",
        "Hector::GColor::",
        "Hector::GColorRGBInt::",
        "Hector::GColorRGBReal::",
        "Hector::GColorHSBReal::",
        "Hector::GWadManager::",
        "Hector::GWad::",
        "Hector::GFileManager::",
        # GFile addresses ranges inside a mod WAD as well as loose files.
        "Hector::GFile::",
        "GPolygonScanConverter<",
        "Down_Heap_Point_Nodes(",
        "Heap_Sort_Point_Nodes(",
    ),
    "libxml.lib": ("CXML_Util::", "GXMLParser::", "GXMLNode::", "GXMLWriter::"),
}
# STRMBASE CBasePin IUnknown forwarding bodies inherited by CTextureRenderer.
DIRECTSHOW_IUNKNOWN_FORWARDERS = {
    0x1003EC30: (0, bytes.fromhex("8b4424048b40f88b08894424048b01ffe0")),
    0x1003EC50: (1, bytes.fromhex("8b4424048b40f88b08894424048b5104ffe2")),
    0x1003EC70: (2, bytes.fromhex("8b4424048b40f88b08894424048b5108ffe2")),
}
DIRECTSHOW_IUNKNOWN_OWNERS = (
    "CBaseRenderer",
    "CBaseVideoRenderer",
    "CRendererInputPin",
    "CTextureRenderer",
)
SHARED_LIBRARY_TAILS = {
    "client": {
        # Hash/list storage for GStateMachine and observer subscriptions.
        0x1000A870: bytes.fromhex(
            "8b46105333db578b3d88c11e103bc3740650ffd783c404895e10895e14895e18"
            "8d5e04e8980100008b0350ffd783c4045f5bc3"
        ),
        # Small-string storage cleanup shared by DB::GCol and string owners.
        0x1000B610: bytes.fromhex(
            "568bf1837e1410720c8b0650ff1588c11e1083c404c746140f000000c7461000000000c606005ec3"
        ),
        0x1000B960: bytes.fromhex(
            "568bf08b4610578b3d88c11e1085c0740650ffd783c404c7461000000000c7461400000000"
            "c746180000000083c60456e85b1000008b0650ffd783c4045f5ec3"
        ),
        0x1000C250: bytes.fromhex("56e89a0700008b0650ff1588c11e1059c3"),
        # Tree head, launched-nuke hash, and scenario/news/save-game vectors.
        0x1000E400: bytes.fromhex("8b480451ff1588c11e1059c3"),
        0x10010D30: bytes.fromhex(
            "8b4610538b1d88c11e105733ff3bc7740650ffd383c404897e10897e14897e18"
            "8d7e04e8b83100008b0750ffd383c4045f5bc3"
        ),
        0x10012430: bytes.fromhex(
            "518b0685c074198b0c248b56045152e83c6b00008b0650ff1588c11e1083c40c"
            "c70600000000c7460400000000c746080000000059c3"
        ),
        0x10012690: bytes.fromhex(
            "518b0685c074198b0c248b56045152e8cc6200008b0650ff1588c11e1083c40c"
            "c70600000000c7460400000000c746080000000059c3"
        ),
        0x1001AFB0: bytes.fromhex(
            "518b0685c0741b8b0c24538b5e045150e8eb2300008b1652ff1588c11e1083c40c"
            "5bc70600000000c7460400000000c746080000000059c3"
        ),
        # CComPtr<IBaseFilter> releases the interface during DirectShow initialization.
        0x10025370: bytes.fromhex("8b0085c074088b088b510850ffd2c3"),
        # List head, listed-server hash, and byte-buffer smart pointer.
        0x1001BD00: bytes.fromhex("8b0851ff1588c11e1059c3"),
        0x10023300: bytes.fromhex(
            "568bf08b4610578b3d88c11e1085c0740650ffd783c404c7461000000000c7461400000000"
            "c746180000000083c60456e88b0400008b0650ffd783c4045f5ec3"
        ),
        0x1003B390: bytes.fromhex(
            "568bf18b0685c07439ff4804752e8b068b00578b3d88c11e1085c0740650ffd783c4048b0685c0740c"
            "50ffd783c404c70600000000c706000000005fc706000000005ec3"
        ),
    },
    "server": {
        # GJoinedVectors<GNuclearMissile>::GIterator destructor.
        0x10001E30: bytes.fromhex("c70000000000c74004ffffffffc3"),
        # Container storage cleanup for combat-planner and DAL fields.
        0x10004070: bytes.fromhex(
            "8b0685c07416538b5e04e8611400008b0650ff150021111083c4045b"
            "c70600000000c7460400000000c7460800000000c3"
        ),
        # GCountryData's nested design-format vector.
        0x100066C0: bytes.fromhex(
            "518b0685c074198b0c248b56045152e87c1a00008b0650ff150021111083c40c"
            "c70600000000c7460400000000c746080000000059c3"
        ),
        # GSString SSO cleanup and the query vector in the DAL OnNew unwind.
        0x10008F50: bytes.fromhex(
            "568bf1837e1410720c8b0650ff150021111083c404c746140f000000"
            "c7461000000000c606005ec3"
        ),
        0x100094F0: bytes.fromhex(
            "8b460485c0740a50ff150021111083c404c7460400000000c7460800000000c7460c00000000c3"
        ),
        0x1000AB40: bytes.fromhex(
            "8b0685c07416578b7e04e8e1cbffff8b0650ff150021111083c4045f"
            "c70600000000c7460400000000c7460800000000c3"
        ),
        # GSubject's implicit observer hash teardown and GUnitMover's deployment vector.
        0x10010670: bytes.fromhex(
            "568bf08b4610578b3d0021111085c0740650ffd783c404c7461000000000"
            "c7461400000000c746180000000083c60456e8db1c00008b0650ffd783c4045f5ec3"
        ),
        0x10011060: bytes.fromhex(
            "8b0685c07416538b5e04e821a500008b0650ff150021111083c4045b"
            "c70600000000c7460400000000c7460800000000c3"
        ),
        0x10011180: bytes.fromhex(
            "518b0685c074198b0c248b56045152e84c2400008b0650ff150021111083c40c"
            "c70600000000c7460400000000c746080000000059c3"
        ),
        0x1001D080: bytes.fromhex(
            "518b0685c0741a8b0c248b5604515250e89b20ffff8b0650ff150021111083c410"
            "c70600000000c7460400000000c746080000000059c3"
        ),
    },
}


def ida_inventory(path, database):
    with ida_database(path, database):
        import ida_funcs
        import idautils

        functions = {}
        for ea in idautils.Functions():
            func = ida_funcs.get_func(ea)
            # Consumers use the first range as the entry chunk, even for earlier tails.
            ranges = [(ea, func.end_ea)]
            ranges.extend((a, b) for a, b in idautils.Chunks(ea) if a != ea)
            library = bool(func.flags & ida_funcs.FUNC_LIB)
            functions[ea] = (ida_funcs.get_func_name(ea), library, ranges)
        return functions


def original_imports(image):
    imports = {}
    directory, _ = image.data_directory(1)
    if not directory:
        return imports
    while True:
        lookup, time, chain, name, target = struct.unpack(
            "<5I", image.read_rva(directory, 20)
        )
        if not any((lookup, time, chain, name, target)):
            return imports
        dll = image.c_string(name).lower()
        while image.read_rva(lookup or target, 4) != bytes(4):
            imports[image.image_base + target] = dll
            lookup = (lookup or target) + 4
            target += 4
        directory += 20


def original_import_thunk(image, address, size, fixups, imports):
    return (
        size == 6
        and address + 2 in fixups
        and image.read_va(address, 2) == b"\xff\x25"
        and int.from_bytes(image.read_va(address + 2, 4), "little") in imports
    )


def original_crt_symbols(image, functions, fixups):
    """Read initializer table bounds from calls inside identified CRT startup."""
    symbols = {name: address for address, (name, _, _) in functions.items()}
    startup = ("__CRT_INIT@12", "___tmainCRTStartup", "__cinit")
    bounds = defaultdict(set)
    phases = {
        symbols[name]: phase
        for name, phase in (
            ("_initterm", "c"),
            ("_initterm_e", "i"),
            ("__initterm", "c"),
            ("__initterm_e", "i"),
        )
        if name in symbols
    }
    for name in startup:
        if name not in symbols:
            continue
        for start, end in functions[symbols[name]][2]:
            decoder = Decoder(32, image.read_va(start, end - start), ip=start)
            pushes = []
            for instruction in decoder:
                phase = phases.get(instruction.near_branch_target)
                if instruction.mnemonic == Mnemonic.CALL and phase and len(pushes) == 2:
                    last, first = pushes
                    section = image.section_for_rva(first - image.image_base)
                    if (
                        first < last
                        and first % 4 == last % 4 == 0
                        and section is not None
                        and section == image.section_for_rva(last - image.image_base)
                        and image.read_va(first, 4)
                        == image.read_va(last, 4)
                        == bytes(4)
                    ):
                        bounds[phase].add((first, last))
                fields = decoder.get_constant_offsets(instruction)
                if (
                    instruction.mnemonic == Mnemonic.PUSH
                    and instruction.op0_kind == OpKind.IMMEDIATE32
                    and instruction.ip + fields.immediate_offset in fixups
                ):
                    pushes.append(instruction.immediate32)
                elif not (
                    instruction.mnemonic == Mnemonic.MOV
                    and instruction.op0_kind == OpKind.MEMORY
                    and instruction.memory_base == Register.NONE
                    and instruction.memory_index == Register.NONE
                ):
                    pushes.clear()
    result = {"_atexit": symbols["_atexit"]} if "_atexit" in symbols else {}
    for phase, matches in bounds.items():
        if len(matches) == 1:
            result[f"___x{phase}_a"], result[f"___x{phase}_z"] = next(iter(matches))
    return result


def crt_entries(image, functions, symbols, fixups, phases="ci"):
    entries = set()
    for phase in phases:
        begin = symbols[f"___x{phase}_a"]
        end = symbols[f"___x{phase}_z"]
        decoded = set()
        for slot in range(begin + 4, end, 4):
            address = int.from_bytes(image.read_va(slot, 4), "little")
            if slot in fixups and address in functions:
                decoded.add(address)
            elif address:
                raise ValueError(
                    f"Unexpected pointer in original CRT array at 0x{slot:x}"
                )
        entries.update(decoded)
    if not entries:
        return entries
    atexit = symbols["_atexit"]
    registered = set()
    for address in entries:
        size = functions[address][2][0][1] - address
        decoder = Decoder(32, image.read_va(address, size), ip=address)
        argument = None
        for instruction in decoder:
            if (
                instruction.mnemonic == Mnemonic.CALL
                and instruction.near_branch_target == atexit
                and argument in functions
            ):
                registered.add(argument)
            fields = decoder.get_constant_offsets(instruction)
            if (
                instruction.mnemonic == Mnemonic.PUSH
                and instruction.op0_kind == OpKind.IMMEDIATE32
                and instruction.ip + fields.immediate_offset in fixups
            ):
                argument = instruction.immediate32
            else:
                argument = None
    return entries | registered


def exception_entries(path, functions):
    image = detect_image(path)
    tails = dict(find_eh_handlers(image))
    entries = set(tails)
    for info in tails.values():
        entries.update(
            unwind.action_addr for unwind in info.unwinds if unwind.action_addr
        )
    for address, (_, _, ranges) in functions.items():
        handler = function_eh_handler(image, address, ranges[0][1] - address, tails)
        if handler is not None:
            entries.add(handler[0])
    return entries


def qualified_name(name):
    decoded = demangle(name) if name.startswith(("?", "@")) else None
    name = decoded or name
    for match in CALLING_CONVENTION.finditer(name):
        prefix = name[: match.start()]
        if prefix.count("<") != prefix.count(">"):
            continue
        declaration = name[match.end() :]
        identifier = declaration.split("(", 1)[0].partition(" ")[0]
        # A pointer-valued return can enclose the function's calling convention
        # in parentheses. Skip the return pointer's own calling convention.
        if prefix.count("(") == prefix.count(")") or (
            identifier and identifier[0].isalpha() and "::*" not in identifier
        ):
            return declaration
    return name


def generated_name(name):
    scope = qualified_name(name)
    return any(fragment in scope for fragment in GENERATED_NAMES)


def name_category(name):
    if not name:
        return "unclassified"
    scope = qualified_name(name)
    if (
        scope.startswith(RUNTIME_PREFIXES)
        or scope.split("(", 1)[0] in RUNTIME_NAMES
        or generated_name(scope)
    ):
        return "library"
    if scope.startswith(LIBRARY_SCOPES) or scope.startswith(
        ("operator new(", "operator delete(")
    ):
        return "library"
    if scope.startswith(GAME_SCOPES):
        return "game"
    return "unclassified"


def archive_index(path):
    """Read the first COFF linker member, including named LTCG definitions."""
    with path.open("rb") as stream:
        if stream.read(8) != b"!<arch>\n":
            raise ValueError(f"{path} is not a COFF archive")
        header = stream.read(60)
        if header[:16].strip() != b"/" or header[58:] != b"`\n":
            raise ValueError(f"{path} does not start with a COFF linker member")
        data = stream.read(int(header[48:58]))
    count = struct.unpack_from(">I", data)[0]
    names = data[4 + count * 4 :].rstrip(b"\0").split(b"\0")
    if len(names) != count:
        raise ValueError(f"{path} has an invalid COFF symbol index")
    return {name.decode("ascii") for name in names}


def pdb_procedure_names(image_path, pdb_path):
    index = json.loads(
        subprocess.check_output([str(PDB_INDEX), "--no-types", str(pdb_path)])
    )
    validate_pdb(image_path, index)
    aliases = defaultdict(set)
    names = defaultdict(set)
    for row in public_rows(index):
        symbol = row["name"].removeprefix("__sp2_native_")
        if symbol.startswith(("$LN", "@ILT+", "$L")):
            continue
        location = row["section"], row["offset"]
        aliases[location].add(symbol)
    for procedure in index["functions"]:
        location = procedure["section"], procedure["offset"]
        names[location].add(procedure["name"].removeprefix("__sp2_native_"))
    return aliases, names


def standard_alias_groups(image_path, pdb_path):
    aliases, names = pdb_procedure_names(image_path, pdb_path)
    locations = defaultdict(set)
    for location, symbols in aliases.items():
        for symbol in symbols:
            locations[symbol].add(location)
    result = {}
    for location, procedures in names.items():
        publics = aliases[location]
        if not publics or {name_category(name) for name in publics | procedures} != {
            "library"
        }:
            continue
        for symbol in publics:
            if locations[symbol] == {location}:
                result[symbol] = len(publics)
    return result


def reference_owners(image):
    pdb_path = image.path.with_suffix(".pdb")
    if not pdb_path.is_file():
        return {}
    aliases, names = pdb_procedure_names(image.path, pdb_path)
    result = {}
    for (section, offset), procedures in names.items():
        if not 1 <= section <= len(image.sections):
            continue
        address = (
            image.image_base + image.sections[section - 1].virtual_address + offset
        )
        cohort = aliases[section, offset] | procedures
        classifications = {name_category(name) for name in cohort}
        result[address] = min(procedures) if len(classifications) == 1 else ""
    return result


def type_descriptor_owner(symbol):
    name = demangle(symbol) or ""
    return (
        name.removeprefix("class ")
        .removeprefix("struct ")
        .split(" `RTTI Type Descriptor'", 1)[0]
    )


def virtual_slots(image, fixups):
    slots = defaultdict(set)
    for (descriptor, displacement), tables in rtti_vtables(image).items():
        owner = type_descriptor_owner("??_R0" + descriptor[1:] + "@8")
        for table in tables:
            if table.address - 4 not in fixups:
                continue
            for slot, entry in enumerate(table.methods):
                if table.address + slot * 4 not in fixups:
                    break
                slots[entry].add((owner, displacement, slot))
    return slots


def game_virtual_owners(slots):
    scopes = defaultdict(set)
    names = defaultdict(set)
    for entry, records in slots.items():
        for owner, _, slot in records:
            category = name_category(owner + "::")
            scopes[entry].add(category)
            if category == "game":
                names[entry].add((owner, slot))
    return {
        entry: (*min(owners), scopes[entry] == {"game"})
        for entry, owners in names.items()
    }


def this_adjustor(image, address, ranges, functions, slots, destination_slots=None):
    """Verify a secondary-vtable thunk against the RTTI base displacement."""
    size = ranges[0][1] - address
    if len(ranges) != 1 or size not in (8, 10, 11, 13) or not slots:
        return None
    data = image.read_va(address, size)
    end = size - 5
    if data[end] != 0xE9:
        return None
    target = address + size + int.from_bytes(data[end + 1 :], "little", signed=True)
    if target not in functions or target == address:
        return None

    if size in (10, 13):
        prefix = b"\x83\x6c\x24\x04" if size == 10 else b"\x81\x6c\x24\x04"
        if not data.startswith(prefix) or destination_slots is None:
            return None
        displacement = int.from_bytes(data[4:end], "little", signed=True)
        # COM passes this on the stack. The destination may still belong to a
        # secondary subobject, so verify its actual slot in every owner.
        proven = destination_slots.get(target, ())
        if displacement > 0 and all(
            (owner, base - displacement, slot) in proven for owner, base, slot in slots
        ):
            return target
        return None

    prefix = data[:2]
    allowed = (b"\x83\xe9", b"\x8d\x49") if size == 8 else (b"\x81\xe9", b"\x8d\x89")
    if prefix not in allowed:
        return None
    displacement = int.from_bytes(data[2:end], "little", signed=True)
    if prefix[0] == 0x8D:
        displacement = -displacement
    return (
        target
        if displacement > 0 and all(base == displacement for _, base, _ in slots)
        else None
    )


def reference_names(original, functions, reference, reference_db, recovered_names):
    other = ida_inventory(reference, reference_db)
    reference_image = PeImage(reference)
    pdb_owners = reference_owners(reference_image)
    left = {
        record.address: record
        for record in bodies(
            original,
            (
                (address, ranges[0][1] - address, name)
                for address, (name, _, ranges) in functions.items()
            ),
        )
    }
    right = {
        record.address: record
        for record in bodies(
            reference_image,
            (
                (address, ranges[0][1] - address, pdb_owners.get(address, name))
                for address, (name, _, ranges) in other.items()
            ),
        )
    }
    exact = tuple(unique_shapes(left.values(), right.values()))
    forward = {old.address: new.address for old, new in exact}
    reverse = {new: old for old, new in forward.items()}
    named = defaultdict(set)
    for address, (name, _, _) in other.items():
        if name.startswith("?"):
            named[name].add(address)
    for address, name in recovered_names.items():
        locations = named.get(name, ())
        if len(locations) == 1:
            counterpart = next(iter(locations))
            if (
                forward.get(address, counterpart) == counterpart
                and reverse.get(counterpart, address) == address
            ):
                forward[address] = counterpart
                reverse[counterpart] = address
    result = {}
    for old, new in exact:
        if name_category(new.name) == "unclassified":
            continue
        alignment = SequenceMatcher(None, old.atoms, new.atoms, autojunk=False)
        known, contradicted = reference_evidence(old, new, alignment, forward, reverse)
        if not contradicted and (old.size >= 40 or known >= 2):
            result[old.address] = new.name
    candidates = defaultdict(list)
    for body in right.values():
        if body.exact_shape is not None:
            candidates[body.exact_shape].append(body)
    for old in left.values():
        if old.address in result or old.size < 40:
            continue
        family = candidates.get(old.exact_shape, ())
        classes = {name_category(new.name) for new in family}
        if len(family) < 2 or len(classes) != 1 or classes == {"unclassified"}:
            continue
        for new in family:
            alignment = SequenceMatcher(None, old.atoms, new.atoms, autojunk=False)
            known, contradicted = reference_evidence(
                old, new, alignment, forward, reverse
            )
            if known >= 2 and not contradicted:
                result[old.address] = new.name
                break
    for old, new, votes in structural_pairs(left, right, attrgetter("atoms"), 64):
        if (
            old.address in result
            or name_category(new.name) == "unclassified"
            or votes < 24
        ):
            continue
        if (
            forward.get(old.address, new.address) != new.address
            or reverse.get(new.address, old.address) != old.address
        ):
            continue
        alignment = SequenceMatcher(None, old.atoms, new.atoms, autojunk=False)
        if alignment.quick_ratio() < 0.97 or alignment.ratio() < 0.97:
            continue
        known, contradicted = reference_evidence(old, new, alignment, forward, reverse)
        if known >= 2 and not contradicted:
            result[old.address] = new.name
    return result


def recovery_library_names(module):
    if module != "video_config":
        return set(), set()
    # The configuration program links static ANSI MFC and CRT. Their archive
    # symbol definitions identify library classes even in the stripped image.
    symbols = set().union(
        *(
            archive_index(VC / path)
            for path in ("atlmfc/lib/nafxcw.lib", "lib/libcmt.lib", "lib/libcpmt.lib")
        )
    )
    owners = {
        type_descriptor_owner(symbol)
        for symbol in symbols
        if symbol.startswith(("??_R0?AV", "??_R0?AU"))
    }
    symbols.update(("CompareFunction", "?DXUTGetEnumeration@@YAPAVCD3DEnumeration@@XZ"))
    owners.update(("CD3DEnumeration", "CD3DEnumDeviceInfo", "CD3DEnumAdapterInfo"))
    return symbols, {owner + "::" for owner in owners if owner}


def scalar_deleting_destructor(image, address, ranges, functions, delete_operators):
    """Recognize MSVC's framed wrapper with conditional scalar deallocation."""
    if len(ranges) != 1 or ranges[0][1] - address != 33:
        return False
    body = image.read_va(address, 33)
    if (
        body[:7] != bytes.fromhex("55 8bec 56 8bf1 e8")
        or body[11:19] != bytes.fromhex("f6450801 7409 56 e8")
        or body[23:] != bytes.fromhex("83c404 8bc6 5e 5d c20400")
    ):
        return False
    dtor = address + 11 + struct.unpack_from("<i", body, 7)[0]
    delete = address + 23 + struct.unpack_from("<i", body, 19)[0]
    return dtor in functions and delete in delete_operators


def authored_dll_notification(name, image, address, ranges, uses_dynamic_crt):
    # MSVC's default /MD DllMain calls DisableThreadLibraryCalls on attach.
    # A locally supplied return-TRUE callback can have a generic IDA signature.
    return (
        name == "_DllMain@12"
        and uses_dynamic_crt
        and len(ranges) == 1
        and ranges[0][1] == address + 8
        and image.read_va(address, 8) == bytes.fromhex("b801000000 c20c00")
    )


def recovery_rows(module, original, functions):
    """Classify the stock image without consulting any reconstructed module."""
    fixups = relocations(original)
    symbols = original_crt_symbols(original, functions, fixups)
    startup = crt_entries(
        original,
        functions,
        symbols,
        fixups,
        (phase for phase in "ci" if f"___x{phase}_a" in symbols),
    )
    eh = exception_entries(original.path, functions)
    imports = original_imports(original)
    uses_dynamic_crt = "msvcr100.dll" in imports.values()
    slots = virtual_slots(original, fixups)
    library_names, library_types = recovery_library_names(module)
    game_scopes = RECOVERY_GAME_SCOPES[module] + ENGINE_OWNERS["hector.lib"]
    aliases = defaultdict(set)
    for name, address in exports(original).items():
        aliases[address].add(name)
    delete_operators = {
        address for address, (name, _, _) in functions.items() if name == "??3@YAXPAX@Z"
    }

    def category_for(name):
        category = name_category(name)
        if category != "unclassified":
            return category
        scope = qualified_name(name)
        if name in RECOVERY_EXPORTS or scope.startswith(game_scopes):
            return "game"
        if (
            name in library_names
            or any(scope.startswith(owner) for owner in library_types)
            or scope.startswith(RECOVERY_LIBRARY_SCOPES)
        ):
            return "library"
        return category

    for address, (ida_name, library, ranges) in sorted(functions.items()):
        size = ranges[0][1] - address
        adjustor = this_adjustor(
            original, address, ranges, functions, slots.get(address), slots
        )
        name = ida_name
        owners = slots.get(address, ())
        deleting_dtor = bool(owners) and scalar_deleting_destructor(
            original, address, ranges, functions, delete_operators
        )
        mechanical = (
            address in eh
            or address in startup
            or adjustor is not None
            or deleting_dtor
            or original_import_thunk(original, address, size, fixups, imports)
        )
        eligible = {name: category_for(name) for name in aliases[address] | {ida_name}}
        named = {value for value in eligible.values() if value != "unclassified"}
        virtual = {category_for(owner + "::") for owner, _, _ in owners}
        if mechanical:
            category = "library"
            if adjustor is not None:
                name = f"RTTI this-adjustor thunk to 0x{adjustor:x}"
            elif deleting_dtor:
                owner, _, _ = min(owners)
                name = f"{owner} scalar deleting destructor"
        elif authored_dll_notification(
            ida_name, original, address, ranges, uses_dynamic_crt
        ):
            category = "game"
        elif library:
            category = "unclassified" if "game" in named | virtual else "library"
        elif len(named) == 1:
            category = next(iter(named))
            if eligible[ida_name] != category:
                name = min(
                    alias for alias, kind in eligible.items() if kind == category
                )
        elif not named and len(virtual) == 1 and size >= 4:
            category = next(iter(virtual))
            if category != "unclassified":
                owner, _, slot = min(owners)
                name = f"{owner} vtable slot {slot}"
        else:
            category = "unclassified"
        excluded = [(start, end) for start, end in ranges if start in eh]
        yield inventory_row(address, name, category, ranges, excluded)


def inventory_row(address, name, category, ranges, excluded):
    def range_text(spans):
        return " ".join(f"0x{start:x}-0x{end:x}" for start, end in spans)

    return {
        "address": f"0x{address:x}",
        "category": category,
        "ranges": range_text(ranges),
        "name": name,
        "excluded_ranges": range_text(excluded),
    }


def inventory(
    module, ida_db, reference=None, reference_db=None, aliases_from_rebuild=False
):
    target = get_target(module)
    original = PeImage(target.original)
    functions = ida_inventory(target.original, ida_db)
    if len(functions) != target.original_function_count:
        raise ValueError("Original IDA function count differs from the recorded target")
    if (
        union_size(span for _, _, ranges in functions.values() for span in ranges)
        != target.original_function_bytes
    ):
        raise ValueError(
            "Original IDA function ranges differ from the recorded target size"
        )
    if target.recovery:
        if reference or aliases_from_rebuild:
            raise ValueError("Recovery inventories use stock IDA and PE evidence")
        counts = Counter()
        for row in recovery_rows(module, original, functions):
            counts[row["category"]] += 1
            yield row
        print(f"{module}: {dict(counts)}", flush=True)
        return
    mapped = read_target_map(target.map)
    libraries = target.source.parent / "lib"
    dependency_symbols = {
        archive: archive_index(libraries / archive)
        for archive in (*target.libraries, "database.lib")
    }
    if (unicows := SDK / "Lib/unicows.lib").is_file():
        dependency_symbols[unicows.name] = archive_index(unicows)
    engine_symbols = {
        archive: archive_index(libraries / archive) for archive in ENGINE_OWNERS
    }
    alias_groups = (
        standard_alias_groups(target.rebuilt, target.pdb)
        if aliases_from_rebuild
        else {}
    )
    symbols = {
        row["symbol"]: address for address, row in mapped.items() if row["symbol"]
    }
    fixups = relocations(original)
    startup = crt_entries(original, functions, symbols, fixups)
    eh = exception_entries(target.original, functions)
    shared_library_tails = set()
    for start, body in SHARED_LIBRARY_TAILS.get(module, {}).items():
        if original.read_va(start, len(body)) != body:
            raise ValueError(f"Shared library tail at 0x{start:x} differs from stock")
        shared_library_tails.add((start, start + len(body)))
    imports = original_imports(original)
    slots = virtual_slots(original, fixups)
    owners = game_virtual_owners(slots)
    game_exports = {
        address: name
        for name, address in exports(original).items()
        if name in GAME_EXPORTS
    }
    peers = (
        reference_names(
            original,
            functions,
            reference,
            reference_db,
            {
                address: row["symbol"]
                for address, row in mapped.items()
                if row["symbol"].startswith("?")
            },
        )
        if reference
        else {}
    )
    counts = Counter()

    for address, (ida_name, library, ranges) in sorted(functions.items()):
        primary_size = ranges[0][1] - address
        forwarder_slot, forwarder_body = DIRECTSHOW_IUNKNOWN_FORWARDERS.get(
            address, (None, b"")
        )
        inherited_forwarder = (
            module == "client"
            and forwarder_slot is not None
            and len(ranges) == 1
            and primary_size == len(forwarder_body)
            and original.read_va(address, primary_size) == forwarder_body
            and slots.get(address)
            == {(owner, 12, forwarder_slot) for owner in DIRECTSHOW_IUNKNOWN_OWNERS}
        )
        thunk = original_import_thunk(original, address, primary_size, fixups, imports)
        adjustor = this_adjustor(
            original, address, ranges, functions, slots.get(address), slots
        )
        name = (
            ida_name
            if adjustor is None
            else f"RTTI this-adjustor thunk to 0x{adjustor:x}"
        )
        mechanical = (
            address in eh
            or address in startup
            or thunk
            or adjustor is not None
            or inherited_forwarder
        )
        archive_owner = None
        if mechanical or library:
            category = "library"
        elif address in game_exports:
            category = "game"
            name = game_exports[address]
        else:
            category = name_category(ida_name)
            row = mapped.get(address, {})
            recovered = row.get("symbol") or row.get("name") or ""
            evidence = row.get("evidence", "")
            if category == "unclassified" and recovered:
                candidate = name_category(recovered)
                alias_count = ALIAS_COUNT.search(evidence)
                proven_aliases = alias_count is None or alias_groups.get(
                    recovered, 0
                ) >= int(alias_count[1])
                if candidate == "game" or candidate == "library" and proven_aliases:
                    name, category = row.get("name") or recovered, candidate
                elif candidate == "unclassified" and alias_count is None:
                    scope = qualified_name(recovered)
                    for library_name, definitions in dependency_symbols.items():
                        if recovered in definitions:
                            name = f"{row.get('name') or recovered} [{library_name}]"
                            category = "library"
                            archive_owner = library_name
                            break
                    if category == "unclassified":
                        for library_name, definitions in engine_symbols.items():
                            if recovered in definitions and scope.startswith(
                                ENGINE_OWNERS[library_name]
                            ):
                                name = (
                                    f"{row.get('name') or recovered} [{library_name}]"
                                )
                                category = "game"
                                break
            if (
                category == "unclassified"
                and address in owners
                and owners[address][2]
                and primary_size >= 4
            ):
                owner, slot, _ = owners[address]
                name = f"{owner} vtable slot {slot}"
                category = "game"
            if category == "unclassified" and address in peers:
                name = peers[address]
                category = name_category(name)
        generated = generated_name(name)
        if (
            category == "library"
            and address in owners
            and not mechanical
            and not generated
            and archive_owner is None
        ):
            category = "unclassified"
        excluded = [
            (start, end)
            for start, end in ranges
            if start in eh or (start, end) in shared_library_tails
        ]
        counts[category] += 1
        yield inventory_row(address, name, category, ranges, excluded)
    print(f"{module}: {dict(counts)}", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("module", choices=targets())
    parser.add_argument("--ida-db", type=Path, required=True)
    parser.add_argument("--reference", type=Path)
    parser.add_argument("--reference-db", type=Path)
    parser.add_argument(
        "--rebuild-aliases",
        action="store_true",
        help="Confirm complete co-located standard-library aliases against a matching PE and PDB",
    )
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    if bool(args.reference) != bool(args.reference_db):
        parser.error("--reference and --reference-db must be supplied together")
    rows = list(
        inventory(
            args.module,
            args.ida_db,
            args.reference,
            args.reference_db,
            args.rebuild_aliases,
        )
    )
    with args.output.open("w", encoding="utf-8", newline="") as stream:
        writer = csv.DictWriter(
            stream,
            fieldnames=("address", "category", "ranges", "name", "excluded_ranges"),
            lineterminator="\n",
        )
        writer.writeheader()
        writer.writerows(rows)


if __name__ == "__main__":
    main()
