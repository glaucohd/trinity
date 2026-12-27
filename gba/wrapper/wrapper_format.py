#!/usr/bin/env python3
"""Shared binary-format definitions for the synthetic OAF AGB_FIRM wrapper."""

from __future__ import annotations

from dataclasses import dataclass
import hashlib
import struct
from typing import Iterable


FIRM_HEADER_SIZE = 0x200
FIRM_STRUCT_SIZE = 0x100
FIRM_SECTION_COUNT = 4
FIRM_SECTION_TABLE_OFFSET = 0x40
FIRM_SECTION_RECORD_SIZE = 0x30

ARM11_ENTRY = 0x1FF89034
ORIGINAL_ARM9_ENTRY = 0x08000040
WRAPPER_ARM9_ENTRY = 0x0801301C

FIRM_STAGING_ADDRESS = 0x20001000
FIRM_LAUNCH_PARAMETER_START = 0x20000000
FIRM_LAUNCH_PARAMETER_END = 0x20001000
FIRM_LAUNCH_REQUEST_OFFSET = 0x800

SECTION0_DUMMY_ADDRESS = 0x080F0200
SECTION2_DUMMY_ADDRESS = 0x080F0000
SECTION2_SIZE = 0x200
SECTION1_COMPAT_SIZE = 0x200

SECTION3_EMBEDDED_ARM9_OFFSET = 0xE000
SECTION3_UNITINFO_PATTERN_OFFSET = 0x400
SECTION3_DECRYPTED_SENTINEL_OFFSET = 0x800
SECTION3_FAKE_CXI_OFFSET = 0x1000
SECTION3_PROCESS9_OFFSET = 0x1C00
SECTION3_PROCESS9_SIZE = 0x200

FAKE_CXI_SIZE = 0xA00
NCCH_MAGIC_OFFSET = 0x100
NCCH_EXEFS_OFFSET_FIELD = 0x1A0
NCCH_EXEFS_SIZE_FIELD = 0x1A4
EXHEADER_TEXT_ADDRESS_FIELD = 0x210

LUMA_V13_4_TAG = "v13.4"
LUMA_V13_4_COMMIT = "b3282131c4c091cfa9a57d59c1b6fc67f08a3a3f"


@dataclass(frozen=True)
class ModelSpec:
    name: str
    section3_address: int

    @property
    def trampoline_offset(self) -> int:
        return WRAPPER_ARM9_ENTRY - self.section3_address


MODELS = {
    "o3ds": ModelSpec("o3ds", 0x08006800),
    "n3ds": ModelSpec("n3ds", 0x08006000),
}


@dataclass(frozen=True)
class FirmSection:
    offset: int
    address: int
    size: int
    copy_method: int
    digest: bytes

    @property
    def end_offset(self) -> int:
        return self.offset + self.size

    @property
    def end_address(self) -> int:
        return self.address + self.size


@dataclass(frozen=True)
class FirmImage:
    data: bytes
    arm11_entry: int
    arm9_entry: int
    sections: tuple[FirmSection, FirmSection, FirmSection, FirmSection]

    def section_data(self, index: int) -> bytes:
        section = self.sections[index]
        if section.size == 0:
            return b""
        return self.data[section.offset : section.end_offset]


def align_up(value: int, alignment: int) -> int:
    if alignment <= 0 or alignment & (alignment - 1):
        raise ValueError("alignment must be a positive power of two")
    return (value + alignment - 1) & -alignment


def pad_to(data: bytes, alignment: int, fill: int = 0) -> bytes:
    if not 0 <= fill <= 0xFF:
        raise ValueError("fill must be a byte")
    padded_size = align_up(len(data), alignment)
    return data + bytes([fill]) * (padded_size - len(data))


def sha256(data: bytes) -> bytes:
    return hashlib.sha256(data).digest()


def sha256_hex(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def read_u16(data: bytes | bytearray, offset: int) -> int:
    return struct.unpack_from("<H", data, offset)[0]


def read_u32(data: bytes | bytearray, offset: int) -> int:
    return struct.unpack_from("<I", data, offset)[0]


def write_u16(data: bytearray, offset: int, value: int) -> None:
    struct.pack_into("<H", data, offset, value & 0xFFFF)


def write_u32(data: bytearray, offset: int, value: int) -> None:
    struct.pack_into("<I", data, offset, value & 0xFFFFFFFF)


def parse_firm(data: bytes) -> FirmImage:
    if len(data) < FIRM_HEADER_SIZE:
        raise ValueError("file is smaller than the 0x200-byte FIRM header")
    if data[:4] != b"FIRM":
        raise ValueError("missing FIRM magic")

    arm11_entry, arm9_entry = struct.unpack_from("<II", data, 0x08)
    sections: list[FirmSection] = []
    for index in range(FIRM_SECTION_COUNT):
        record_offset = FIRM_SECTION_TABLE_OFFSET + index * FIRM_SECTION_RECORD_SIZE
        offset, address, size, copy_method = struct.unpack_from(
            "<IIII", data, record_offset
        )
        digest = data[record_offset + 0x10 : record_offset + 0x30]
        sections.append(FirmSection(offset, address, size, copy_method, digest))

    return FirmImage(
        data=data,
        arm11_entry=arm11_entry,
        arm9_entry=arm9_entry,
        sections=tuple(sections),  # type: ignore[arg-type]
    )


def find_all(data: bytes | bytearray, pattern: bytes, start: int, end: int) -> list[int]:
    if not pattern:
        raise ValueError("empty search pattern")
    matches: list[int] = []
    position = start
    while position <= end - len(pattern):
        position = data.find(pattern, position, end)
        if position < 0:
            break
        matches.append(position)
        position += 1
    return matches


def find_all_aligned_u16(
    data: bytes | bytearray, values: Iterable[int], start: int, end: int
) -> list[int]:
    values_tuple = tuple(values)
    packed = struct.pack("<" + "H" * len(values_tuple), *values_tuple)
    return [
        offset
        for offset in range(start, end - len(packed) + 1, 2)
        if data[offset : offset + len(packed)] == packed
    ]


def find_all_aligned_u32(
    data: bytes | bytearray, value: int, start: int, end: int
) -> list[int]:
    packed = struct.pack("<I", value)
    return [
        offset
        for offset in range(start, end - 3, 4)
        if data[offset : offset + 4] == packed
    ]
