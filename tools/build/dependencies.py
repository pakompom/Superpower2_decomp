"""Build dependency libraries with the workspace's Windows compiler."""

from __future__ import annotations

import hashlib
import os
import re
import shutil
import struct
import subprocess
from concurrent.futures import ThreadPoolExecutor
from contextlib import ExitStack
from functools import cache
from pathlib import Path

from .process import run_step
from .project import BUILD, ROOT, SOURCE, VENDOR
from .toolchain import SDK, VC, tool_path, win_path

PUBLIC_CONTAINERS = (
    "hash_map", "hash_multimap", "hash_multiset", "hash_set",
    "list", "map", "multimap", "multiset", "set", "vector",
)
CONTAINER_OWNERS = {
    *PUBLIC_CONTAINERS,
    "_Hash", "_Hmap_traits", "_Hset_traits", "_List_nod", "_List_val",
    "_Pair_base", "_Tmap_traits", "_Tree", "_Tree_nod", "_Tree_val",
    "_Tset_traits", "_Vector_val", "allocator", "hash_compare", "less", "pair",
}
CONTAINER_OWNER = re.compile(r"^\?(?:[^@]+@|\?[0-9A-Z])\?\$([^@]+)@")
CONTAINER_HELPER = re.compile(r"@\?\$_(?:Vector|List|Tree|Hash)[^@]*@")
STD_FUNCTION_TEMPLATE = re.compile(r"^\?\?\$[^@]+@.*@std@@Y")
CONTAINER_OPERATIONS = re.compile(
    r"^\?\?\$_(?:Allocate|Copy|Copy_impl|Copy_backward|Destroy|Destroy_range|"
    r"Fill|Fill_n|Move|Move_backward|Uninit_copy|Uninit_def_fill_n|Uninit_fill|"
    r"Uninit_fill_n|Uninit_move)@"
)
CONTAINER_TYPE_ARGUMENT = re.compile(
    r"@(?:[UV]|A[ABCD][UV]|(?:[PQRS][ABCD])+[UV])\?\$"
    rf"(?:_(?:Vector|List|Tree|Hash)[^@]*|{'|'.join(PUBLIC_CONTAINERS)})@"
)
NATIVE_CONTAINER_ABI = {
    # The shipped GUI passes this copy constructor's receiver in ECX and
    # source on the stack. The SDK Hector definition preserves that ABI.
    "??0?$vector@IV?$allocator@I@std@@@std@@QAE@ABV01@@Z",
    # The shipped string-vector destructor also takes its receiver in ECX.
    "??1?$vector@VGString@Hector@@V?$allocator@VGString@Hector@@@std@@@std@@QAE@XZ",
    # The stock string and database range destructors receive the allocator
    # and iterator tag on the stack.
    (
        "??$_Destroy_range@V?$allocator@VGString@Hector@@@std@@@std@@YAX"
        "PAVGString@Hector@@0AAV?$allocator@VGString@Hector@@@0@U_Nonscalar_ptr_iterator_tag@0@@Z"
    ),
    (
        "??$_Destroy_range@V?$allocator@VGCol@DB@@@std@@@std@@YAX"
        "PAVGCol@DB@@0AAV?$allocator@VGCol@DB@@@0@U_Nonscalar_ptr_iterator_tag@0@@Z"
    ),
}


def coff_function_symbols(data: bytes, *, include_undefined: bool = False):
    """Yield external COFF function names and their COMDAT status."""
    if len(data) < 20 or data[:2] != b"\x4c\x01":
        return
    _, sections, _, symbols, count, optional, _ = struct.unpack_from("<HHIIIHH", data)
    if symbols == 0:
        return
    strings = symbols + count * 18
    index = 0
    while index < count:
        offset = symbols + index * 18
        _value, section, kind, storage, auxiliaries = struct.unpack_from(
            "<IhHBB", data, offset + 8
        )
        defined = kind == 0x20 and 0 < section <= sections
        if storage == 2 and (defined or include_undefined and section == 0):
            flags = (
                struct.unpack_from("<I", data, 20 + optional + (section - 1) * 40 + 36)[
                    0
                ]
                if defined
                else 0
            )
            raw = data[offset : offset + 8]
            if raw[:4] == b"\0" * 4:
                start = strings + struct.unpack_from("<I", raw, 4)[0]
                name = data[start : data.index(0, start)]
            else:
                name = raw.split(b"\0", 1)[0]
            yield name.decode("ascii"), bool(flags & 0x1000)
        index += 1 + auxiliaries


def coff_functions(
    data: bytes, *, source_only: bool = False, include_undefined: bool = False
) -> set[str]:
    return {
        name
        for name, comdat in coff_function_symbols(
            data, include_undefined=include_undefined
        )
        if not source_only or not comdat
    }


def recovered_symbols(probes: list[Path]) -> set[str]:
    # Give source callers LTCG's specialized serialization conventions while
    # leaving native definitions and native callers on their original ABI.
    return {
        name
        for probe in probes
        for name, comdat in coff_function_symbols(probe.read_bytes())
        if not comdat
        or name.startswith(("??$?5", "??$?6"))
        and ("@GIBuffer@" in name or "@GOBuffer@" in name)
    }


def is_container_template(name: str) -> bool:
    """Select VC10 container header definitions emitted into native COMDATs."""
    if (
        name in NATIVE_CONTAINER_ABI
        or name.startswith(("??_E", "??_G"))
        or "@std@@" not in name
    ):
        return False
    owner = CONTAINER_OWNER.match(name)
    if owner and is_container_owner(owner[1]):
        return True
    return name.startswith("??$") and (
        CONTAINER_HELPER.search(name) is not None or is_free_container_helper(name)
    )


def is_container_owner(stem: str) -> bool:
    return stem in CONTAINER_OWNERS or stem.startswith(("_Vector_", "_List_", "_Tree_"))


def is_free_container_helper(name: str) -> bool:
    """Recognize VC10 storage operations and templates on container types."""
    # MSVC uses Y for free function types. U/V mark structs/classes and
    # A/P/Q/R/S qualify reference and pointer arguments before those tags.
    # VC10 also uses free operations with element pointers and allocators.
    return (
        name not in NATIVE_CONTAINER_ABI
        and STD_FUNCTION_TEMPLATE.match(name) is not None
        and (
            CONTAINER_OPERATIONS.match(name) is not None
            or CONTAINER_TYPE_ARGUMENT.search(name) is not None
        )
    )


def container_symbols(libraries: list[Path]) -> set[str]:
    return {
        name
        for library in libraries
        for _, data in archive_members(library.read_bytes())
        for name, comdat in coff_function_symbols(data)
        if comdat and is_container_template(name)
    }


def alias_signature(symbols: set[str]) -> str:
    return hashlib.blake2b("\n".join(sorted(symbols)).encode(), digest_size=16).hexdigest()


def archive_members(data: bytes):
    if not data.startswith(b"!<arch>\n"):
        raise ValueError("Expected a COFF library archive")
    offset, long_names = 8, b""
    while offset < len(data):
        header = data[offset : offset + 60]
        if len(header) != 60 or header[58:] != b"`\n":
            raise ValueError("Invalid archive member")
        size = int(header[48:58])
        name = header[:16].decode("ascii").strip()
        body = data[offset + 60 : offset + 60 + size]
        if name == "//":
            long_names = body
        elif name != "/":
            if name.startswith("/") and name[1:].isdigit():
                start = int(name[1:])
                name = long_names[start : long_names.index(0, start)].decode("ascii")
            else:
                name = name.rstrip("/")
            yield name, body
        offset += 60 + size + size % 2


def replaced_member_symbols(original: Path, member_names: set[str]) -> set[str]:
    """Find native function names supplied exclusively by replaced members."""
    replaced, retained = set(), set()
    for name, data in archive_members(original.read_bytes()):
        (replaced if name in member_names else retained).update(coff_functions(data))
    return replaced - retained


@cache
def llvm_objcopy() -> Path:
    configured = os.environ.get("LLVM_OBJCOPY") or shutil.which("llvm-objcopy")
    if configured:
        return Path(configured)
    llvm_config = os.environ.get("LLVM_CONFIG") or shutil.which("llvm-config")
    if llvm_config:
        directory = subprocess.check_output(
            [llvm_config, "--bindir"], text=True
        ).strip()
    elif shutil.which("brew"):
        directory = str(
            Path(
                subprocess.check_output(["brew", "--prefix", "llvm"], text=True).strip()
            )
            / "bin"
        )
    else:
        raise FileNotFoundError("Set LLVM_OBJCOPY to llvm-objcopy")
    path = Path(directory) / "llvm-objcopy"
    if not path.is_file():
        raise FileNotFoundError(path)
    return path


def recovered_library(
    original: Path,
    symbols: set[str],
    output: Path,
    *,
    native_objects: tuple[Path, ...] = (),
    native_adapters: dict[str, str] | None = None,
    remove_members: set[str] | None = None,
    rebuild: bool = False,
    verbose: bool = False,
) -> Path:
    """Remove fully recovered members and preserve the ABI of retained native code."""
    objcopy = llvm_objcopy() if symbols or native_objects else None
    stamp = max(
        path.stat().st_mtime_ns
        for path in [
            original,
            tool_path("lib"),
            Path(__file__),
            *native_objects,
        ]
    )
    if objcopy is not None:
        stamp = max(stamp, objcopy.stat().st_mtime_ns)
    library = output / original.name
    aliases = library.with_suffix(".aliases")
    adapters = native_adapters or {}
    remove_members = remove_members or set()
    # A typed adapter can use a different COFF name from its SDK entry point.
    native_inputs = {f"native object {path}" for path in native_objects} | {
        f"native adapter {adapter} {symbol}" for adapter, symbol in adapters.items()
    } | {f"removed member {name}" for name in remove_members}
    requested = alias_signature(symbols | native_inputs)
    current = None
    if (
        not rebuild
        and library.is_file()
        and library.stat().st_size > 0
        and library.stat().st_mtime_ns >= stamp
        and aliases.is_file()
    ):
        previous, separator, current = aliases.read_text().partition("\n")
        if separator and previous == requested:
            return library
        if not separator:
            current = None
    members = []
    found_removals = set()
    for name, data in archive_members(original.read_bytes()):
        if name in remove_members:
            found_removals.add(name)
        elif symbols and (overlap := coff_functions(data, include_undefined=True) & symbols):
            members.append((name, data, overlap))
    if missing := remove_members - found_removals:
        raise ValueError(f"Missing members in {original.name}: {', '.join(sorted(missing))}")
    effective = alias_signature(
        {symbol for _, _, names in members for symbol in names} | native_inputs
    )
    output.mkdir(parents=True, exist_ok=True)
    if current == effective:
        aliases.write_text(requested + "\n" + effective)
        return library

    def renamed_member(name, data, renames):
        member = name.replace("\\", "/").split("/")[-1]
        source = output / original.stem / "native" / member
        target = output / original.stem / "replaced" / member
        source.parent.mkdir(parents=True, exist_ok=True)
        target.parent.mkdir(parents=True, exist_ok=True)
        staging.callback(source.unlink, missing_ok=True)
        staging.callback(target.unlink, missing_ok=True)
        source.write_bytes(data)
        command = [
            str(objcopy),
            *(
                f"--redefine-sym={definition}=__sp2_native_{symbol}"
                for definition, symbol in sorted(renames.items())
            ),
            str(source),
            str(target),
        ]
        if verbose:
            label = target.relative_to(ROOT) if target.is_relative_to(ROOT) else target
            print(f"objcopy: {label}", flush=True)
        subprocess.run(command, check=True)
        return target

    with ExitStack() as staging:
        replacements = [
            renamed_member(name, data, {symbol: symbol for symbol in overlap})
            for name, data, overlap in members
        ]
        removals = ["/REMOVE:" + name for name in sorted(remove_members)]
        removals.extend("/REMOVE:" + name for name, _, _ in members)
        missing_adapters = set(adapters)
        for path in native_objects:
            data = path.read_bytes()
            definitions = coff_functions(data)
            renames = {symbol: symbol for symbol in definitions & symbols}
            for adapter in definitions & adapters.keys():
                if adapter not in missing_adapters:
                    raise ValueError(f"Duplicate native adapter definition: {adapter}")
                symbol = adapters[adapter]
                if symbol not in symbols:
                    raise ValueError(f"Native adapter target is not selected for aliasing: {symbol}")
                renames[adapter] = symbol
                missing_adapters.remove(adapter)
            if not renames:
                raise ValueError(f"No native compatibility symbols in {path}")
            replacements.append(renamed_member(path.name, data, renames))
        if missing_adapters:
            raise ValueError(f"Missing native adapter definitions: {', '.join(sorted(missing_adapters))}")
        run_step(
            "lib",
            [
                "/NOLOGO",
                "/OUT:" + win_path(library),
                win_path(original),
                *removals,
                *map(win_path, replacements),
            ],
            cwd=output,
            output=library,
            stamp=stamp,
            rebuild=True,
            verbose=verbose,
        )
    aliases.write_text(requested + "\n" + effective)
    return library


def build_static_library(library: Path, jobs: int, response, compiler_time: int) -> None:
    """Build the DirectShow base classes or Hector's static zlib with VC10."""
    inputs = []
    if library.stem == "STRMBASE":
        source = SOURCE / "Client/BaseClasses"
        files = sorted(source.glob("*.cpp"))
        flags = ["/TP", "/EHsc", "/DWIN32", "/DNDEBUG", "/D_LIB", "/D_UNICODE", "/DUNICODE"]
        inputs.append(SDK / "Lib/strmiids.lib")
    elif library.stem == "zlib":
        # The separate zlib1.dll build below uses 1.2.7.
        source = VENDOR / "zlib-1.1.4"
        files = sorted(source.glob("*.c"))
        flags = ["/TC"]
    else:
        raise ValueError(f"Unknown static library: {library}")
    if not files:
        raise FileNotFoundError(f"Missing sources for {library.name} in {source}")

    def compile_one(path):
        obj = library.parent / "obj" / library.stem / (path.stem + ".obj")
        response(
            "cl",
            [
                "/nologo", "/c", "/MD", "/O2", "/Z7", "/W3",
                "/D_CRT_SECURE_NO_WARNINGS", "/D_CRT_NONSTDC_NO_WARNINGS",
                *flags, "/I" + win_path(source), "/Fo" + win_path(obj), win_path(path),
            ],
            cwd=source,
            output=obj,
            stamp=max(compiler_time, path.stat().st_mtime_ns),
        )
        return obj

    with ThreadPoolExecutor(max_workers=jobs) as pool:
        objects = list(pool.map(compile_one, files))
    inputs = objects + inputs
    response(
        "lib",
        ["/nologo", "/machine:x86", "/out:" + win_path(library), *map(win_path, inputs)],
        cwd=library.parent,
        output=library,
        stamp=max(path.stat().st_mtime_ns for path in [*inputs, tool_path("lib")]),
    )


def build_zlib(
    output: Path | None = None, *, rebuild: bool = False, verbose: bool = False
) -> None:
    """Use zlib 1.2.7's win32/Makefile.msc source list, ABI and release flags."""
    source = VENDOR / "zlib"
    if not (source / "zlib.h").is_file():
        raise SystemExit(f"Missing upstream zlib source: {source}")
    output = output.resolve() if output else BUILD / "third_party/zlib"
    output.mkdir(parents=True, exist_ok=True)
    headers = list(source.rglob("*.h")) + list((VC / "include").rglob("*"))
    header_time = max(path.stat().st_mtime_ns for path in headers if path.is_file())
    names = [
        "adler32",
        "compress",
        "crc32",
        "deflate",
        "gzclose",
        "gzlib",
        "gzread",
        "gzwrite",
        "infback",
        "inflate",
        "inftrees",
        "inffast",
        "trees",
        "uncompr",
        "zutil",
    ]
    objects = []
    for name in names:
        obj = output / f"{name}.obj"
        run_step(
            "cl",
            [
                "/nologo",
                "/c",
                "/TC",
                "/MD",
                "/W3",
                "/O2",
                "/Oy-",
                "/Z7",
                "/D_CRT_SECURE_NO_DEPRECATE",
                "/D_CRT_NONSTDC_NO_DEPRECATE",
                f"/I{win_path(source)}",
                f"/Fo{win_path(obj)}",
                win_path(source / f"{name}.c"),
            ],
            cwd=output,
            output=obj,
            stamp=max(
                header_time,
                (source / f"{name}.c").stat().st_mtime_ns,
                tool_path("cl").stat().st_mtime_ns,
            ),
            rebuild=rebuild,
            verbose=verbose,
        )
        objects.append(obj)

    resource = output / "zlib1.res"
    run_step(
        "rc",
        [
            "/nologo",
            "/dWIN32",
            "/r",
            f"/fo{win_path(resource)}",
            win_path(source / "win32" / "zlib1.rc"),
        ],
        cwd=output,
        output=resource,
        stamp=max(
            header_time,
            (source / "win32/zlib1.rc").stat().st_mtime_ns,
            tool_path("rc").stat().st_mtime_ns,
        ),
        rebuild=rebuild,
        verbose=verbose,
    )
    run_step(
        "lib",
        [
            "/nologo",
            f"/OUT:{win_path(output / 'zlib.lib')}",
            *map(win_path, objects),
        ],
        cwd=output,
        output=output / "zlib.lib",
        stamp=max(path.stat().st_mtime_ns for path in [*objects, tool_path("lib")]),
        rebuild=rebuild,
        verbose=verbose,
    )
    linked = run_step(
        "link",
        [
            "/nologo",
            "/DLL",
            "/MACHINE:X86",
            "/DEBUG",
            "/INCREMENTAL:NO",
            "/OPT:REF",
            "/BASE:0x5A4C0000",
            f"/DEF:{win_path(source / 'win32' / 'zlib.def')}",
            f"/OUT:{win_path(output / 'zlib1.dll')}",
            f"/IMPLIB:{win_path(output / 'zdll.lib')}",
            f"/PDB:{win_path(output / 'zlib1.pdb')}",
            f"/MAP:{win_path(output / 'zlib1.map')}",
            *map(win_path, objects),
            win_path(resource),
        ],
        cwd=output,
        output=output / "zlib1.dll",
        stamp=max(
            path.stat().st_mtime_ns
            for path in [
                *objects,
                resource,
                source / "win32/zlib.def",
                tool_path("link"),
            ]
        ),
        companions=tuple(
            output / name for name in ("zdll.lib", "zlib1.pdb", "zlib1.map")
        ),
        rebuild=rebuild,
        verbose=verbose,
    )
    print(f"{'Built' if linked else 'Up to date'}: zlib")
