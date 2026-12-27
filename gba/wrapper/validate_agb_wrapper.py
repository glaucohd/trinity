#!/usr/bin/env python3
"""Validate and simulate Luma v13.4 patching of an OAF AGB_FIRM wrapper."""

from __future__ import annotations

import argparse
from dataclasses import dataclass
from pathlib import Path
import struct
import sys

from wrapper_format import (
    ARM11_ENTRY,
    EXHEADER_TEXT_ADDRESS_FIELD,
    FAKE_CXI_SIZE,
    FIRM_HEADER_SIZE,
    FIRM_LAUNCH_PARAMETER_END,
    FIRM_LAUNCH_PARAMETER_START,
    FIRM_SECTION_RECORD_SIZE,
    FIRM_SECTION_TABLE_OFFSET,
    FIRM_STAGING_ADDRESS,
    MODELS,
    NCCH_EXEFS_OFFSET_FIELD,
    NCCH_EXEFS_SIZE_FIELD,
    NCCH_MAGIC_OFFSET,
    ORIGINAL_ARM9_ENTRY,
    SECTION0_DUMMY_ADDRESS,
    SECTION1_COMPAT_SIZE,
    SECTION2_DUMMY_ADDRESS,
    SECTION2_SIZE,
    SECTION3_DECRYPTED_SENTINEL_OFFSET,
    SECTION3_EMBEDDED_ARM9_OFFSET,
    SECTION3_FAKE_CXI_OFFSET,
    SECTION3_PROCESS9_OFFSET,
    SECTION3_PROCESS9_SIZE,
    SECTION3_UNITINFO_PATTERN_OFFSET,
    WRAPPER_ARM9_ENTRY,
    FirmImage,
    FirmSection,
    align_up,
    find_all,
    find_all_aligned_u16,
    find_all_aligned_u32,
    pad_to,
    parse_firm,
    read_u32,
    sha256,
)


SCRIPT_DIR = Path(__file__).resolve().parent
REPOSITORY_ROOT = SCRIPT_DIR.parent
DEFAULT_ARM9 = REPOSITORY_ROOT / "arm9" / "open_agb_firm9.bin"
DEFAULT_ARM11 = REPOSITORY_ROOT / "arm11" / "open_agb_firm11.bin"

MAX_EXTERNAL_FIRM_SIZE = 0x400000 + FAKE_CXI_SIZE + 0x200
ALLOWED_DESTINATION_RANGES = (
    (0x08000000, 0x08100000),
    (0x18000000, 0x18600000),
    (0x1FF00000, 0x1FFFFC00),
    (0x20000000, 0x28000000),
)


class ValidationError(ValueError):
    pass


@dataclass(frozen=True)
class PatchWrite:
    offset: int
    size: int
    region: str
    description: str


@dataclass(frozen=True)
class ValidationReport:
    model: str
    show_gba_boot: bool
    unitinfo_patch: bool
    process9_file_offset: int
    kernel9_size: int
    writes: tuple[PatchWrite, ...]


@dataclass(frozen=True)
class StructuralLayout:
    image: FirmImage
    model: str
    arm9_padded: bytes
    arm11_padded: bytes
    section1_compat_file_offset: int
    process9_file_offset: int
    process9_size: int
    kernel9_size: int


def _fail(message: str) -> None:
    raise ValidationError(message)


def _overlaps_inclusive(as_: int, ae: int, bs: int, be: int) -> bool:
    return (as_ <= bs <= ae) or (bs <= as_ <= be)


def _overlaps_half_open(as_: int, ae: int, bs: int, be: int) -> bool:
    return as_ < be and bs < ae


def _inside_allowed_destination(address: int, end: int) -> bool:
    return any(address >= start and end <= stop for start, stop in ALLOWED_DESTINATION_RANGES)


def _require_unique(matches: list[int], description: str) -> int:
    if len(matches) != 1:
        rendered = ", ".join(f"0x{offset:x}" for offset in matches) or "none"
        _fail(f"{description}: expected exactly one match, found {rendered}")
    return matches[0]


def _expected_trampoline(source_address: int, copy_size: int) -> bytes:
    if copy_size == 0 or copy_size & 3:
        _fail("embedded ARM9 padded size is not word-aligned")
    return struct.pack(
        "<12I",
        0xE59F0018,
        0xE59F1018,
        0xE59F2018,
        0xE4913004,
        0xE4803004,
        0xE2522001,
        0x1AFFFFFB,
        0xE59FF008,
        ORIGINAL_ARM9_ENTRY,
        source_address,
        copy_size // 4,
        ORIGINAL_ARM9_ENTRY,
    )


def _validate_luma_check_firm(image: FirmImage) -> None:
    data = image.data
    if len(data) > MAX_EXTERNAL_FIRM_SIZE:
        _fail(
            f"external FIRM is 0x{len(data):x} bytes, above Luma's 0x{MAX_EXTERNAL_FIRM_SIZE:x} read limit"
        )
    if image.arm9_entry == 0:
        _fail("ARM9 entrypoint is zero")

    luma_size = FIRM_HEADER_SIZE + sum(section.size for section in image.sections)
    if len(data) < luma_size:
        _fail("file is smaller than 0x200 plus the four declared section sizes")

    arm9_entry_found = False
    arm11_entry_found = image.arm11_entry == 0
    staging_end = FIRM_STAGING_ADDRESS + luma_size
    occupied_file_ranges: list[tuple[int, int, int]] = []

    for index, section in enumerate(image.sections):
        if section.size == 0:
            continue
        if section.offset < FIRM_HEADER_SIZE:
            _fail(f"section {index} starts inside the FIRM header")
        if section.address + section.size > 0xFFFFFFFF:
            _fail(f"section {index} destination overflows u32")
        if section.address & 3:
            _fail(f"section {index} destination is not 4-byte aligned")
        if section.offset & 0x1FF or section.size & 0x1FF:
            _fail(f"section {index} source offset/size is not 0x200-aligned")
        if section.end_offset > len(data):
            _fail(f"section {index} source extends beyond the file")
        if _overlaps_inclusive(
            section.address,
            section.end_address,
            FIRM_STAGING_ADDRESS,
            staging_end,
        ):
            _fail(f"section {index} destination overlaps Luma's FIRM staging buffer")
        if not _inside_allowed_destination(section.address, section.end_address):
            _fail(f"section {index} destination is outside Luma's permitted ranges")
        if sha256(image.section_data(index)) != section.digest:
            _fail(f"section {index} SHA-256 does not match its FIRM record")

        for other_index, other_start, other_end in occupied_file_ranges:
            if _overlaps_half_open(
                section.offset, section.end_offset, other_start, other_end
            ):
                _fail(f"sections {other_index} and {index} overlap in the file")
        occupied_file_ranges.append((index, section.offset, section.end_offset))

        if section.address <= image.arm9_entry < section.end_address:
            arm9_entry_found = True
        if section.address <= image.arm11_entry < section.end_address:
            arm11_entry_found = True

    if not arm9_entry_found:
        _fail("ARM9 entrypoint is not inside a nonempty section")
    if not arm11_entry_found:
        _fail("ARM11 entrypoint is not inside a nonempty section")


def validate_structure(
    data: bytes, model_name: str, arm9_binary: bytes, arm11_binary: bytes
) -> StructuralLayout:
    if model_name not in MODELS:
        _fail(f"unsupported model {model_name!r}")
    try:
        image = parse_firm(data)
    except ValueError as exc:
        raise ValidationError(str(exc)) from exc
    model = MODELS[model_name]

    _validate_luma_check_firm(image)
    if len(data) != FIRM_HEADER_SIZE + sum(section.size for section in image.sections):
        _fail("wrapper file has undeclared trailing data or non-contiguous size accounting")
    if image.arm11_entry != ARM11_ENTRY:
        _fail(f"unexpected ARM11 entrypoint 0x{image.arm11_entry:08x}")
    if image.arm9_entry != WRAPPER_ARM9_ENTRY:
        _fail(f"unexpected ARM9 entrypoint 0x{image.arm9_entry:08x}")

    section0, section1, section2, section3 = image.sections
    for index, section in enumerate(image.sections):
        if section.size and _overlaps_half_open(
            section.address,
            section.end_address,
            FIRM_LAUNCH_PARAMETER_START,
            FIRM_LAUNCH_PARAMETER_END,
        ):
            _fail(f"section {index} overwrites the FIRM launch parameter page")

    if section0.size != 0 or section0.offset != 0:
        _fail("section 0 must be empty so no AgbBg KIP is installed")
    if section0.address != SECTION0_DUMMY_ADDRESS:
        _fail("section 0 does not use the documented harmless dummy address")
    if section1.offset != FIRM_HEADER_SIZE:
        _fail("section 1 is not the first payload at file offset 0x200")
    if section2.offset != section1.end_offset or section3.offset != section2.end_offset:
        _fail("nonempty wrapper sections are not packed contiguously")
    if section1.address != 0x1FF89000:
        _fail("section 1 does not use OAF's linked ARM11 address")
    if section2.address != SECTION2_DUMMY_ADDRESS or section2.size != SECTION2_SIZE:
        _fail("section 2 dummy compatibility section has unexpected address/size")
    if section3.address != model.section3_address:
        _fail(
            f"section 3 address 0x{section3.address:08x} fails the {model_name} Luma model gate"
        )

    # This is Luma loadNintendoFirm()'s exact model selection expression when
    # section 3 is present.
    model_gate_address = section3.address if section3.offset != 0 else section2.address
    if model_gate_address != model.section3_address:
        _fail("Luma AGB_FIRM model gate would reject this image")

    arm11_padded = pad_to(arm11_binary, 0x200)
    expected_section1_size = len(arm11_padded) + SECTION1_COMPAT_SIZE
    if section1.size != expected_section1_size:
        _fail(
            f"section 1 size 0x{section1.size:x} does not equal padded ARM11 plus compatibility pad"
        )
    section1_data = image.section_data(1)
    if section1_data[: len(arm11_binary)] != arm11_binary:
        _fail("section 1 does not begin with the supplied OAF ARM11 binary")
    if any(section1_data[len(arm11_binary) : len(arm11_padded)]):
        _fail("section 1 ARM11 alignment padding is not zero")
    section1_compat_file_offset = section1.offset + len(arm11_padded)

    arm9_padded = pad_to(arm9_binary, 0x200)
    expected_section3_size = align_up(
        SECTION3_EMBEDDED_ARM9_OFFSET + len(arm9_padded), 0x200
    )
    if section3.size != expected_section3_size:
        _fail("section 3 size does not match the documented wrapper layout")
    section3_data = image.section_data(3)
    embedded = section3_data[
        SECTION3_EMBEDDED_ARM9_OFFSET : SECTION3_EMBEDDED_ARM9_OFFSET
        + len(arm9_padded)
    ]
    if embedded != arm9_padded:
        _fail("section 3 embedded ARM9 payload does not match the supplied OAF ARM9 binary")

    if read_u32(section3_data, SECTION3_DECRYPTED_SENTINEL_OFFSET) not in (
        0x47704770,
        0xB0862000,
    ):
        _fail("section 3 lacks kernel9Loader's already-decrypted sentinel")

    ncch_matches = find_all(section3_data, b"NCCH", 0, len(section3_data))
    if not ncch_matches or ncch_matches[0] != SECTION3_FAKE_CXI_OFFSET + NCCH_MAGIC_OFFSET:
        _fail("getProcess9Info would not select the synthetic CXI envelope")
    fake_cxi = ncch_matches[0] - NCCH_MAGIC_OFFSET
    if fake_cxi != SECTION3_FAKE_CXI_OFFSET:
        _fail("synthetic CXI is at an unexpected offset")
    if fake_cxi + FAKE_CXI_SIZE > len(section3_data):
        _fail("synthetic CXI extends beyond section 3")

    exefs_offset = read_u32(section3_data, fake_cxi + NCCH_EXEFS_OFFSET_FIELD)
    exefs_size = read_u32(section3_data, fake_cxi + NCCH_EXEFS_SIZE_FIELD)
    if exefs_size <= 1:
        _fail("fake NCCH ExeFS size would underflow Luma's Process9 size calculation")
    process9_relative = fake_cxi + (exefs_offset + 1) * 0x200
    process9_size = (exefs_size - 1) * 0x200
    if process9_relative != SECTION3_PROCESS9_OFFSET:
        _fail("fake NCCH resolves to an unexpected Process9 offset")
    if process9_size != SECTION3_PROCESS9_SIZE:
        _fail("fake NCCH resolves to an unexpected Process9 size")
    if process9_relative + process9_size > len(section3_data):
        _fail("dummy Process9 code extends beyond section 3")
    if read_u32(section3_data, fake_cxi + EXHEADER_TEXT_ADDRESS_FIELD) != 0x08000000:
        _fail("fake Process9 text address field is unexpected")

    kernel9_size = process9_relative - FAKE_CXI_SIZE - 0x200
    if kernel9_size <= 0 or kernel9_size > len(section3_data):
        _fail("Luma's computed dummy Kernel9 size is invalid")
    if SECTION3_UNITINFO_PATTERN_OFFSET + 4 > kernel9_size:
        _fail("UnitInfo compatibility pattern is outside the computed Kernel9 range")

    source_address = section3.address + SECTION3_EMBEDDED_ARM9_OFFSET
    trampoline = _expected_trampoline(source_address, len(arm9_padded))
    trampoline_offset = model.trampoline_offset
    if section3_data[
        trampoline_offset : trampoline_offset + len(trampoline)
    ] != trampoline:
        _fail("ARM9 trampoline bytes/literals do not match the documented copy routine")
    if section3.address + trampoline_offset != WRAPPER_ARM9_ENTRY:
        _fail("trampoline is not located at Luma's forced N3DS ARM9 entrypoint")

    copied_end = ORIGINAL_ARM9_ENTRY + len(arm9_padded)
    if copied_end > WRAPPER_ARM9_ENTRY or copied_end > source_address:
        _fail("trampoline copy would overwrite its executing code or source payload")

    # The launcher request occupies FCRAM's first 0x1000 bytes.  Neither the
    # FIRM sections nor the trampoline restore target may touch it.
    if _overlaps_half_open(
        ORIGINAL_ARM9_ENTRY,
        copied_end,
        FIRM_LAUNCH_PARAMETER_START,
        FIRM_LAUNCH_PARAMETER_END,
    ):
        _fail("trampoline restore target overwrites the FIRM launch parameter page")

    return StructuralLayout(
        image=image,
        model=model_name,
        arm9_padded=arm9_padded,
        arm11_padded=arm11_padded,
        section1_compat_file_offset=section1_compat_file_offset,
        process9_file_offset=section3.offset + process9_relative,
        process9_size=process9_size,
        kernel9_size=kernel9_size,
    )


class PatchSimulator:
    def __init__(self, layout: StructuralLayout):
        self.layout = layout
        self.data = bytearray(layout.image.data)
        section1 = layout.image.sections[1]
        section2 = layout.image.sections[2]
        section3 = layout.image.sections[3]
        self.allowed_regions = (
            ("FIRM ARM9 entry field", 0x0C, 0x10),
            ("FIRM section-0 size field", FIRM_SECTION_TABLE_OFFSET + 8, FIRM_SECTION_TABLE_OFFSET + 12),
            (
                "section-1 compatibility pad",
                layout.section1_compat_file_offset,
                section1.end_offset,
            ),
            ("section-2 compatibility pad", section2.offset, section2.end_offset),
            (
                "section-3 UnitInfo compatibility word",
                section3.offset + SECTION3_UNITINFO_PATTERN_OFFSET,
                section3.offset + SECTION3_UNITINFO_PATTERN_OFFSET + 4,
            ),
            (
                "section-3 Process9 compatibility slab",
                layout.process9_file_offset,
                layout.process9_file_offset + layout.process9_size,
            ),
        )
        self.writes: list[PatchWrite] = []

    def _region_for(self, offset: int, size: int) -> str:
        end = offset + size
        for name, start, stop in self.allowed_regions:
            if offset >= start and end <= stop:
                return name
        _fail(
            f"simulated Luma write 0x{offset:x}..0x{end:x} escapes all compatibility regions"
        )
        raise AssertionError("unreachable")

    def write_bytes(self, offset: int, payload: bytes, description: str) -> None:
        region = self._region_for(offset, len(payload))
        self.data[offset : offset + len(payload)] = payload
        self.writes.append(PatchWrite(offset, len(payload), region, description))

    def write_u16(self, offset: int, value: int, description: str) -> None:
        self.write_bytes(offset, struct.pack("<H", value & 0xFFFF), description)

    def write_u32(self, offset: int, value: int, description: str) -> None:
        self.write_bytes(offset, struct.pack("<I", value & 0xFFFFFFFF), description)


def simulate_patch_agb_firm(
    layout: StructuralLayout, show_gba_boot: bool, unitinfo_patch: bool
) -> ValidationReport:
    simulator = PatchSimulator(layout)
    image = layout.image
    section0, section1, section2, section3 = image.sections
    model = MODELS[layout.model]

    if model.name == "n3ds":
        sentinel = read_u32(
            simulator.data,
            section3.offset + SECTION3_DECRYPTED_SENTINEL_OFFSET,
        )
        if sentinel not in (0x47704770, 0xB0862000):
            _fail("kernel9Loader would attempt to decrypt the synthetic ARM9 section")
        simulator.write_u32(
            0x0C,
            WRAPPER_ARM9_ENTRY,
            "patchAgbFirm forced N3DS ARM9 entrypoint",
        )

    process9_start = layout.process9_file_offset
    process9_end = process9_start + layout.process9_size

    signature = _require_unique(
        find_all(
            simulator.data,
            b"\x47\xC1\x17\x49",
            process9_start,
            process9_end,
        ),
        "patchLgySignatureChecks pattern",
    )
    simulator.write_u16(signature + 1, 0x2000, "patchLgySignatureChecks mov")
    simulator.write_u16(signature + 3, 0xB04E, "patchLgySignatureChecks stack")
    simulator.write_u16(signature + 5, 0xBD70, "patchLgySignatureChecks return")

    if show_gba_boot:
        splash = _require_unique(
            find_all(
                simulator.data,
                b"\x00\x00\x01\xEF",
                process9_start,
                process9_end,
            ),
            "patchAgbBootSplash pattern",
        )
        simulator.write_bytes(splash + 2, b"\x26", "patchAgbBootSplash SWI")

    # patchLgyK11, in source order.
    tls = _require_unique(
        find_all_aligned_u32(
            simulator.data,
            0xE0100000,
            section1.offset,
            section1.end_offset,
        ),
        "patchLgyK11 TLS descriptor pattern",
    )
    descriptor = read_u32(simulator.data, tls + 4)
    descriptor = (descriptor & ~0x231) | 0x030
    simulator.write_u32(tls + 4, descriptor, "patchLgyK11 TLS permissions")

    user_exception = _require_unique(
        find_all_aligned_u32(
            simulator.data,
            0x0100021F,
            section2.offset,
            section2.end_offset,
        ),
        "patchLgyK11 user-exception pointer pattern",
    )
    simulator.write_u32(
        user_exception + 4, 0xFFFF0F00, "patchLgyK11 exception flag pointer 1"
    )
    simulator.write_u32(
        user_exception + 8, 0xFFFF0F04, "patchLgyK11 exception flag pointer 2"
    )

    dispatch = _require_unique(
        find_all_aligned_u16(
            simulator.data,
            (0xDB1F, 0x4915),
            section2.offset,
            section2.end_offset,
        ),
        "patchLgyK11 dispatch-check pattern",
    )
    simulator.write_u16(dispatch, 0xE01A, "patchLgyK11 dispatch bypass")

    panic = _require_unique(
        find_all_aligned_u16(
            simulator.data,
            (0x481D, 0xB570),
            section1.offset,
            section1.end_offset,
        ),
        "patchLgyK11 kernelpanic pattern",
    )
    simulator.write_u16(panic + 4, 0x2001, "patchLgyK11 kernelpanic devunit bypass")

    allocation = _require_unique(
        find_all_aligned_u16(
            simulator.data,
            (0xB570, 0x2200),
            section1.offset,
            section1.end_offset,
        ),
        "patchLgyK11 configuration-page allocation pattern",
    )
    simulator.write_u16(allocation, 0x4770, "patchLgyK11 allocation early return")

    if unitinfo_patch:
        kernel9_start = section3.offset
        unitinfo = _require_unique(
            find_all(
                simulator.data,
                b"\x01\x10\xA0\x13",
                kernel9_start,
                kernel9_start + layout.kernel9_size,
            ),
            "patchUnitInfoValueSet pattern",
        )
        simulator.write_bytes(unitinfo, b"\x01", "patchUnitInfoValueSet retail value")
        simulator.write_bytes(unitinfo + 3, b"\xE3", "patchUnitInfoValueSet opcode")

    # mergeSection0(AGB_FIRM, 0, true) parses zero KIPs, so the new KIP size is 0.
    module_copy = _require_unique(
        find_all_aligned_u16(
            simulator.data,
            (0x06C9, 0x0600),
            section1.offset,
            section1.end_offset,
        ),
        "patchK11ModuleLoadingLgy pattern",
    )
    old_size_offset = module_copy + 14
    if old_size_offset & 3:
        _fail("patchK11ModuleLoadingLgy old-size field is unaligned")
    old_kip_size = read_u32(simulator.data, old_size_offset)
    simulator.write_u32(old_size_offset, 0, "patchK11ModuleLoadingLgy first size")

    duplicate_matches = find_all_aligned_u32(
        simulator.data,
        old_kip_size,
        old_size_offset + 4,
        section1.end_offset,
    )
    duplicate = _require_unique(
        duplicate_matches, "patchK11ModuleLoadingLgy duplicate old-size field"
    )
    simulator.write_u32(duplicate, 0, "patchK11ModuleLoadingLgy second size")

    simulator.write_u32(
        FIRM_SECTION_TABLE_OFFSET + 8,
        0,
        "patchAgbFirm clears merged section-0 size",
    )

    return ValidationReport(
        model=layout.model,
        show_gba_boot=show_gba_boot,
        unitinfo_patch=unitinfo_patch,
        process9_file_offset=layout.process9_file_offset,
        kernel9_size=layout.kernel9_size,
        writes=tuple(simulator.writes),
    )


def validate_one_configuration(
    data: bytes,
    model_name: str,
    arm9_binary: bytes,
    arm11_binary: bytes,
    *,
    show_gba_boot: bool,
    unitinfo_patch: bool,
) -> ValidationReport:
    layout = validate_structure(data, model_name, arm9_binary, arm11_binary)
    return simulate_patch_agb_firm(layout, show_gba_boot, unitinfo_patch)


def validate_all_configurations(
    data: bytes, model_name: str, arm9_binary: bytes, arm11_binary: bytes
) -> tuple[ValidationReport, ...]:
    layout = validate_structure(data, model_name, arm9_binary, arm11_binary)
    reports: list[ValidationReport] = []
    for show_gba_boot in (False, True):
        for unitinfo_patch in (False, True):
            reports.append(
                simulate_patch_agb_firm(layout, show_gba_boot, unitinfo_patch)
            )
    return tuple(reports)


def infer_model(data: bytes) -> str:
    try:
        image = parse_firm(data)
    except ValueError as exc:
        raise ValidationError(str(exc)) from exc
    address = image.sections[3].address
    matches = [name for name, model in MODELS.items() if model.section3_address == address]
    if len(matches) != 1:
        _fail(f"cannot infer model from section-3 address 0x{address:08x}")
    return matches[0]


def parse_args(argv: list[str]) -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("firm", type=Path, nargs="+")
    parser.add_argument("--model", choices=sorted(MODELS), help="otherwise inferred")
    parser.add_argument("--arm9", type=Path, default=DEFAULT_ARM9)
    parser.add_argument("--arm11", type=Path, default=DEFAULT_ARM11)
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    args = parse_args(sys.argv[1:] if argv is None else argv)
    try:
        arm9_binary = args.arm9.read_bytes()
        arm11_binary = args.arm11.read_bytes()
        for firm_path in args.firm:
            data = firm_path.read_bytes()
            model_name = args.model or infer_model(data)
            reports = validate_all_configurations(
                data, model_name, arm9_binary, arm11_binary
            )
            write_counts = sorted({len(report.writes) for report in reports})
            counts = "/".join(str(count) for count in write_counts)
            print(
                f"valid {model_name}: {firm_path} (4 config combinations, "
                f"{counts} simulated writes, params 0x20000000..0x20000fff preserved)"
            )
    except (OSError, ValidationError, ValueError) as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
