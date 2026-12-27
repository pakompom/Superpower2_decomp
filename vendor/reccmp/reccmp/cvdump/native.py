"""Native LLVM PDB extraction with an on-disk semantic cache."""

from __future__ import annotations

import gzip
import hashlib
import json
import os
import re
import stat
import subprocess
import tempfile
import zlib
from pathlib import Path, PureWindowsPath

from .cvinfo import CvdumpTypeKey
from .parser import (
    CvdumpParser,
    GdataEntry,
    LineValue,
    ModuleEntry,
    PublicsEntry,
    SizeRefEntry,
)
from .symbols import LdataEntry, StackOrRegisterSymbol, SymbolsEntry
from .types import (
    EnumItem,
    FieldListItem,
    VirtualBaseClass,
    VirtualBasePointer,
)


NATIVE_TOOL_ENV = "RECCMP_NATIVE_PDB_INDEX"
CACHE_DIR_ENV = "RECCMP_PDB_CACHE"
CACHE_SIZE_LIMIT = 512 * 1024 * 1024
_CACHE_ENTRY = re.compile(r"[0-9a-f]{64}-(?:symbols|types)\.json(?:\.gz)?")


def native_tool() -> Path | None:
    raw = os.environ.get(NATIVE_TOOL_ENV)
    return Path(raw) if raw else None


def _cache_path(pdb: Path, tool: Path, include_types: bool) -> Path:
    raw = os.environ.get(CACHE_DIR_ENV)
    root = Path(raw) if raw else pdb.parent / ".reccmp-pdb-cache"
    mode = "types" if include_types else "symbols"
    inputs = []
    for path in (pdb, tool):
        stat = path.stat()
        inputs.append((str(path.resolve()), stat.st_mtime_ns, stat.st_size))
    key = hashlib.sha256(repr(inputs).encode()).hexdigest()
    return root / f"{key}-{mode}.json.gz"


def trim_native_cache(
    directory: Path, *, keep: Path | None = None, limit: int = CACHE_SIZE_LIMIT
) -> None:
    """Evict old derived indices while retaining the newest result."""
    entries = []
    total = 0
    try:
        for path in directory.iterdir():
            if not _CACHE_ENTRY.fullmatch(path.name):
                continue
            try:
                info = path.lstat()
            except FileNotFoundError:
                continue
            if stat.S_ISREG(info.st_mode):
                total += info.st_size
                if path != keep:
                    entries.append((info.st_mtime_ns, path, info))
    except OSError:
        return
    for _, path, original in sorted(entries):
        if total <= limit:
            break
        try:
            current = path.lstat()
            if (current.st_dev, current.st_ino, current.st_mtime_ns) == (
                original.st_dev, original.st_ino, original.st_mtime_ns
            ):
                path.unlink()
                total -= original.st_size
        except FileNotFoundError:
            total -= original.st_size
        except OSError:
            continue


def _write_cache(cache: Path, data: bytes) -> None:
    cache.parent.mkdir(parents=True, exist_ok=True)
    temporary = None
    try:
        with tempfile.NamedTemporaryFile(dir=cache.parent, delete=False) as stream:
            temporary = Path(stream.name)
            stream.write(gzip.compress(data, compresslevel=1, mtime=0))
        temporary.replace(cache)
    finally:
        if temporary is not None:
            temporary.unlink(missing_ok=True)
    trim_native_cache(cache.parent, keep=cache)


def _migrate_legacy_cache(cache: Path) -> dict | None:
    legacy = cache.with_suffix("")
    try:
        with legacy.open("rb") as stream:
            original = os.fstat(stream.fileno())
            raw = stream.read()
        index = json.loads(raw)
    except (FileNotFoundError, UnicodeDecodeError, json.JSONDecodeError):
        return None

    _write_cache(cache, raw)
    try:
        current = legacy.stat()
        if (current.st_dev, current.st_ino, current.st_mtime_ns, current.st_size) == (
            original.st_dev, original.st_ino, original.st_mtime_ns, original.st_size
        ):
            legacy.unlink()
    except (FileNotFoundError, PermissionError):
        pass
    return index


def _load_index(pdb: Path, include_types: bool) -> dict:
    tool = native_tool()
    if tool is None:
        raise RuntimeError(f"{NATIVE_TOOL_ENV} is not set")
    cache = _cache_path(pdb, tool, include_types)
    try:
        return json.loads(gzip.decompress(cache.read_bytes()))
    except (
        FileNotFoundError, EOFError, gzip.BadGzipFile, zlib.error,
        UnicodeDecodeError, json.JSONDecodeError,
    ):
        index = _migrate_legacy_cache(cache)
        if index is not None:
            return index

    command = [str(tool)]
    if not include_types:
        command.append("--no-types")
    command.append(str(pdb))
    raw = subprocess.check_output(command)
    index = json.loads(raw)
    _write_cache(cache, raw)
    return index


def _type_key(value: int) -> CvdumpTypeKey:
    return CvdumpTypeKey(value)


def _decode_type(raw: dict) -> tuple[CvdumpTypeKey, dict]:
    type_id = _type_key(raw.pop("id"))
    for key in (
        "array_type",
        "modifies",
        "element_type",
        "containing_class",
        "return_type",
        "class_type",
        "this_type",
        "arg_list_type",
        "underlying_type",
        "field_list_type",
        "udt",
        "bit_type",
    ):
        if key in raw:
            raw[key] = _type_key(raw[key])
    if "args" in raw:
        raw["args"] = [_type_key(value) for value in raw["args"]]
    if "members" in raw:
        raw["members"] = [
            FieldListItem(
                offset=member["offset"],
                name=member["name"],
                type=_type_key(member["type"]),
            )
            for member in raw["members"]
        ]
    if "variants" in raw:
        raw["variants"] = [
            EnumItem(name=item["name"], value=item["value"]) for item in raw["variants"]
        ]
    if "super" in raw:
        raw["super"] = {
            _type_key(item["type"]): item["offset"] for item in raw["super"]
        }
    if "vbase" in raw:
        bases = raw["vbase"]
        raw["vbase"] = VirtualBasePointer(
            vboffset=bases[0]["offset"],
            bases=[
                VirtualBaseClass(
                    type=_type_key(item["type"]),
                    index=item["index"],
                    direct=item["direct"],
                )
                for item in bases
            ],
        )
    return type_id, raw


def _populate_parser(parser: CvdumpParser, data: dict) -> None:
    parser.publics.extend(
        PublicsEntry(**item) for item in (*data["publics"], *data.get("labels", []))
    )
    parser.globals.extend(
        GdataEntry(
            section=item["section"],
            offset=item["offset"],
            type=_type_key(item["type"]),
            name=item["name"],
            is_global=item["is_global"],
        )
        for item in data["globals"]
    )
    parser.sizerefs.extend(
        SizeRefEntry(**item) for item in data["section_contributions"]
    )
    parser.modules.extend(ModuleEntry(**item) for item in data["modules"])

    for group in data["lines"]:
        path = PureWindowsPath(group["file"])
        section = group["section"]
        parser.lines.setdefault(path, []).extend(
            LineValue(line_number=line, section=section, offset=offset)
            for line, offset in group["pairs"]
        )

    parser.symbols_parser.symbols.extend(
        SymbolsEntry(
            type=item["type"],
            section=item["section"],
            offset=item["offset"],
            size=item["size"],
            func_type=_type_key(item["func_type"]),
            name=item["name"],
            symbols=[
                StackOrRegisterSymbol(
                    symbol_type=symbol["symbol_type"],
                    location=symbol["location"],
                    data_type=_type_key(symbol["data_type"]),
                    name=symbol["name"],
                )
                for symbol in item["symbols"]
            ],
            static_variables=[
                LdataEntry(
                    section=variable["section"],
                    offset=variable["offset"],
                    type=_type_key(variable["type"]),
                    name=variable["name"],
                )
                for variable in item["static_variables"]
            ],
            frame_pointer_present=item["frame_pointer_present"],
        )
        for item in data["functions"]
    )

    for encoded in data.get("types", []):
        key, value = _decode_type(dict(encoded))
        parser.types.keys[key] = value


def load_native_pdb(pdb: str | Path, *, include_types: bool) -> CvdumpParser:
    path = Path(pdb).resolve()
    parser = CvdumpParser()
    _populate_parser(parser, _load_index(path, include_types))
    return parser
