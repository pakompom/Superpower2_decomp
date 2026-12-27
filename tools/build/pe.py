"""Read PE32 sections, addresses and data directories from Win32 images."""

from __future__ import annotations

import struct
from dataclasses import dataclass
from pathlib import Path


@dataclass(frozen=True)
class PeSection:
    name: str
    virtual_address: int
    virtual_size: int
    raw_offset: int
    raw_size: int
    characteristics: int

    def contains_rva(self, rva: int) -> bool:
        extent = max(self.virtual_size, self.raw_size)
        return self.virtual_address <= rva < self.virtual_address + extent


@dataclass(frozen=True)
class PeResource:
    type_id: int | str
    name_id: int | str
    language_id: int
    codepage: int
    data: bytes


class PeImage:
    """Read the PE32 fields needed by this project without external packages."""

    def __init__(self, path: Path):
        self.path = path
        self.data = path.read_bytes()
        pe_offset = self.u32(0x3C)
        if self.data[pe_offset : pe_offset + 4] != b"PE\0\0":
            raise ValueError(f"not a PE image: {path}")

        coff = pe_offset + 4
        self.machine = self.u16(coff)
        section_count = self.u16(coff + 2)
        optional_size = self.u16(coff + 16)
        optional = coff + 20
        if self.u16(optional) != 0x10B:
            raise ValueError(f"not a PE32 image: {path}")

        self.entrypoint_rva = self.u32(optional + 16)
        self.image_base = self.u32(optional + 28)
        self.section_alignment = self.u32(optional + 32)
        self.file_alignment = self.u32(optional + 36)
        self.size_of_image = self.u32(optional + 56)
        self.size_of_headers = self.u32(optional + 60)
        self.subsystem = self.u16(optional + 68)
        directory_count = self.u32(optional + 92)
        directory_table = optional + 96
        self.data_directories = tuple(
            (self.u32(directory_table + index * 8), self.u32(directory_table + index * 8 + 4))
            for index in range(directory_count)
        )

        section_table = optional + optional_size
        sections: list[PeSection] = []
        for index in range(section_count):
            entry = section_table + index * 40
            sections.append(
                PeSection(
                    name=self.data[entry : entry + 8]
                    .split(b"\0", 1)[0]
                    .decode("ascii"),
                    virtual_size=self.u32(entry + 8),
                    virtual_address=self.u32(entry + 12),
                    raw_size=self.u32(entry + 16),
                    raw_offset=self.u32(entry + 20),
                    characteristics=self.u32(entry + 36),
                )
            )
        self.sections = tuple(sections)

    def unpack(self, format_string: str, offset: int) -> tuple[int, ...]:
        try:
            return struct.unpack_from(format_string, self.data, offset)
        except struct.error as exc:
            raise ValueError(
                f"truncated PE image at file offset 0x{offset:X}: {self.path}"
            ) from exc

    def u16(self, offset: int) -> int:
        return self.unpack("<H", offset)[0]

    def u32(self, offset: int) -> int:
        return self.unpack("<I", offset)[0]

    def data_directory(self, index: int) -> tuple[int, int]:
        return self.data_directories[index] if index < len(self.data_directories) else (0, 0)

    def section_for_rva(self, rva: int) -> PeSection | None:
        return next((section for section in self.sections if section.contains_rva(rva)), None)

    def rva_to_offset(self, rva: int) -> int:
        section = self.section_for_rva(rva)
        if section is not None:
            return section.raw_offset + rva - section.virtual_address
        if rva < self.size_of_headers:
            return rva
        raise ValueError(f"RVA 0x{rva:X} is not mapped in {self.path}")

    def read_rva(self, rva: int, size: int) -> bytes:
        section = self.section_for_rva(rva)
        if section is None:
            if rva + size <= self.size_of_headers:
                return self.data[rva : rva + size]
            raise ValueError(f"RVA 0x{rva:X} is not backed by a section")
        relative = rva - section.virtual_address
        raw_count = max(0, min(size, section.raw_size - relative))
        raw = b""
        if raw_count:
            raw_start = section.raw_offset + relative
            raw = self.data[raw_start : raw_start + raw_count]
        return raw + b"\0" * (size - len(raw))

    def read_file_rva(self, rva: int, size: int) -> bytes:
        offset = self.rva_to_offset(rva)
        data = self.data[offset : offset + size]
        if len(data) != size:
            raise ValueError(f"truncated data at RVA 0x{rva:X} in {self.path}")
        return data

    def read_va(self, virtual_address: int, size: int) -> bytes:
        return self.read_rva(virtual_address - self.image_base, size)

    def c_string(self, rva: int) -> str:
        offset = self.rva_to_offset(rva)
        try:
            end = self.data.index(b"\0", offset)
        except ValueError as exc:
            raise ValueError(f"unterminated string at RVA 0x{rva:X}") from exc
        return self.data[offset:end].decode("ascii")

    def imports(self) -> set[tuple[str, str]]:
        result: set[tuple[str, str]] = set()
        import_rva, _import_size = self.data_directory(1)
        if not import_rva:
            return result
        descriptor = self.rva_to_offset(import_rva)
        while any(self.data[descriptor : descriptor + 20]):
            original_thunk, _timestamp, _chain, name_rva, first_thunk = self.unpack(
                "<IIIII", descriptor
            )
            dll = self.c_string(name_rva).lower()
            thunk = self.rva_to_offset(original_thunk or first_thunk)
            while value := self.u32(thunk):
                if value & 0x80000000:
                    symbol = f"ordinal:{value & 0xFFFF}"
                else:
                    name_offset = self.rva_to_offset(value)
                    try:
                        end = self.data.index(b"\0", name_offset + 2)
                    except ValueError as exc:
                        raise ValueError(f"unterminated import name in {self.path}") from exc
                    symbol = f"name:{self.data[name_offset + 2 : end].decode('ascii')}"
                result.add((dll, symbol))
                thunk += 4
            descriptor += 20
        return result

    def resources(self) -> tuple[PeResource, ...]:
        resource_rva, resource_size = self.data_directory(2)
        if not resource_rva or not resource_size:
            raise ValueError(f"PE image has no resources: {self.path}")
        resource_offset = self.rva_to_offset(resource_rva)
        resources: list[PeResource] = []

        def identifier(value: int) -> int | str:
            if not value & 0x80000000:
                return value & 0xFFFF
            offset = resource_offset + (value & 0x7FFFFFFF)
            length = self.u16(offset)
            start = offset + 2
            return self.data[start : start + length * 2].decode("utf-16le")

        def visit(relative_offset: int, path: tuple[int | str, ...]) -> None:
            directory = resource_offset + relative_offset
            entry_count = self.u16(directory + 12) + self.u16(directory + 14)
            entries = directory + 16
            for index in range(entry_count):
                name_raw, target_raw = self.unpack("<II", entries + index * 8)
                next_path = (*path, identifier(name_raw))
                target = target_raw & 0x7FFFFFFF
                if target_raw & 0x80000000:
                    visit(target, next_path)
                    continue
                data_rva, size, codepage, _reserved = self.unpack(
                    "<IIII", resource_offset + target
                )
                if len(next_path) != 3 or not isinstance(next_path[2], int):
                    raise ValueError(f"unexpected resource path: {next_path!r}")
                resources.append(
                    PeResource(
                        type_id=next_path[0],
                        name_id=next_path[1],
                        language_id=next_path[2],
                        codepage=codepage,
                        data=self.read_file_rva(data_rva, size),
                    )
                )

        visit(0, ())
        return tuple(sorted(resources, key=resource_sort_key))


def resource_sort_key(resource: PeResource) -> tuple[tuple[int, str], tuple[int, str], int]:
    def identifier_key(value: int | str) -> tuple[int, str]:
        return (0, f"{value:010d}") if isinstance(value, int) else (1, value)

    return (
        identifier_key(resource.type_id),
        identifier_key(resource.name_id),
        resource.language_id,
    )
