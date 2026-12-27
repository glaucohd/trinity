#!/usr/bin/env python3
"""Build model-specific synthetic AGB_FIRM wrappers around OAF binaries."""

from __future__ import annotations

import argparse
import binascii
import json
from pathlib import Path
import struct
import sys
from typing import Any

from wrapper_format import (
    ARM11_ENTRY,
    FAKE_CXI_SIZE,
    FIRM_HEADER_SIZE,
    FIRM_LAUNCH_PARAMETER_END,
    FIRM_LAUNCH_PARAMETER_START,
    FIRM_LAUNCH_REQUEST_OFFSET,
    FIRM_SECTION_RECORD_SIZE,
    FIRM_SECTION_TABLE_OFFSET,
    LUMA_V13_4_COMMIT,
    LUMA_V13_4_TAG,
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
    ModelSpec,
    align_up,
    pad_to,
    sha256,
    sha256_hex,
    write_u16,
    write_u32,
)


SCRIPT_DIR = Path(__file__).resolve().parent
REPOSITORY_ROOT = SCRIPT_DIR.parent
DEFAULT_ARM9 = REPOSITORY_ROOT / "arm9" / "open_agb_firm9.bin"
DEFAULT_ARM11 = REPOSITORY_ROOT / "arm11" / "open_agb_firm11.bin"
DEFAULT_OUTPUT_DIR = SCRIPT_DIR / "build"

OUTPUT_NAMES = {
    "o3ds": "agb_o3ds.firm",
    "n3ds": "agb_n3ds.firm",
}
DELTA_OUTPUT_NAME = "agb_n3ds.delta"
DELTA_MAGIC = b"OAFDLT1\0"
DELTA_HEADER = struct.Struct("<8sIIIII")
DELTA_RECORD = struct.Struct("<II")


def _manifest_path(path: Path) -> str:
    """Return a stable path without embedding an absolute host directory."""

    resolved = path.resolve()
    try:
        return resolved.relative_to(REPOSITORY_ROOT).as_posix()
    except ValueError:
        return path.as_posix() if not path.is_absolute() else path.name


def _put(data: bytearray, offset: int, payload: bytes) -> None:
    end = offset + len(payload)
    if offset < 0 or end > len(data):
        raise ValueError(f"payload at 0x{offset:x}..0x{end:x} exceeds buffer")
    data[offset:end] = payload


def build_wrapper_delta(base: bytes, target: bytes) -> bytes:
    """Encode target as canonical changed-byte runs over an equal-size base."""

    if len(base) != len(target):
        raise ValueError("wrapper delta requires equal-size base and target images")
    if not base:
        raise ValueError("wrapper delta inputs must be nonempty")

    records: list[tuple[int, bytes]] = []
    offset = 0
    while offset < len(base):
        if base[offset] == target[offset]:
            offset += 1
            continue
        start = offset
        while offset < len(base) and base[offset] != target[offset]:
            offset += 1
        records.append((start, target[start:offset]))

    if not records:
        raise ValueError("wrapper delta target is identical to its base")

    chunks = [
        DELTA_HEADER.pack(
            DELTA_MAGIC,
            len(base),
            len(target),
            binascii.crc32(base) & 0xFFFFFFFF,
            binascii.crc32(target) & 0xFFFFFFFF,
            len(records),
        )
    ]
    for record_offset, payload in records:
        chunks.append(DELTA_RECORD.pack(record_offset, len(payload)))
        chunks.append(payload)
    return b"".join(chunks)


def apply_wrapper_delta(base: bytes, delta: bytes) -> bytes:
    """Validate and apply one canonical OAFDLT1 delta."""

    if len(delta) < DELTA_HEADER.size:
        raise ValueError("wrapper delta header is truncated")
    (
        magic,
        base_size,
        output_size,
        base_crc32,
        output_crc32,
        record_count,
    ) = DELTA_HEADER.unpack_from(delta)
    if magic != DELTA_MAGIC:
        raise ValueError("wrapper delta has invalid magic")
    if base_size != len(base) or output_size != base_size or base_size == 0:
        raise ValueError("wrapper delta has inconsistent sizes")
    if (binascii.crc32(base) & 0xFFFFFFFF) != base_crc32:
        raise ValueError("wrapper delta base CRC does not match")
    if record_count == 0:
        raise ValueError("wrapper delta has no records")

    output = bytearray(base)
    cursor = DELTA_HEADER.size
    previous_end = 0
    for index in range(record_count):
        if len(delta) - cursor < DELTA_RECORD.size:
            raise ValueError("wrapper delta record is truncated")
        record_offset, record_size = DELTA_RECORD.unpack_from(delta, cursor)
        cursor += DELTA_RECORD.size
        record_end = record_offset + record_size
        if (
            record_size == 0
            or (index != 0 and record_offset <= previous_end)
            or record_offset > len(output)
            or record_end > len(output)
            or record_size > len(delta) - cursor
        ):
            raise ValueError("wrapper delta record is invalid")
        payload = delta[cursor : cursor + record_size]
        if any(
            value == base[record_offset + byte]
            for byte, value in enumerate(payload)
        ):
            raise ValueError("wrapper delta is not canonical")
        output[record_offset:record_end] = payload
        cursor += record_size
        previous_end = record_end

    if cursor != len(delta):
        raise ValueError("wrapper delta has trailing data")
    if (binascii.crc32(output) & 0xFFFFFFFF) != output_crc32:
        raise ValueError("wrapper delta output CRC does not match")
    return bytes(output)


def build_arm9_trampoline(source_address: int, copy_size: int) -> bytes:
    """Return a stackless ARM-state word-copy trampoline.

    The instructions are deliberately encoded here so the host build does not
    require devkitARM.  Luma enters at 0x0801301c with ARM9 caches and MPU off.

        ldr   r0, [pc, #24]     ; destination literal
        ldr   r1, [pc, #24]     ; source literal
        ldr   r2, [pc, #24]     ; word-count literal
    1:  ldr   r3, [r1], #4
        str   r3, [r0], #4
        subs  r2, r2, #1
        bne   1b
        ldr   pc, [pc, #8]      ; original OAF ARM9 entry literal
    """

    if copy_size == 0 or copy_size & 3:
        raise ValueError("ARM9 copy size must be nonzero and word-aligned")

    instructions = (
        0xE59F0018,
        0xE59F1018,
        0xE59F2018,
        0xE4913004,
        0xE4803004,
        0xE2522001,
        0x1AFFFFFB,
        0xE59FF008,
    )
    literals = (
        ORIGINAL_ARM9_ENTRY,
        source_address,
        copy_size // 4,
        ORIGINAL_ARM9_ENTRY,
    )
    return struct.pack("<12I", *(instructions + literals))


def build_section1(arm11_binary: bytes) -> tuple[bytes, int]:
    if len(arm11_binary) <= ARM11_ENTRY - 0x1FF89000:
        raise ValueError("ARM11 binary does not contain the configured entrypoint")

    padded = pad_to(arm11_binary, 0x200)
    compat_offset = len(padded)
    compat = bytearray([0xA5] * SECTION1_COMPAT_SIZE)
    _put(compat, 0x80, b"OAFW-LUMA13.4-S1")

    # patchLgyK11: TLS descriptor and three legacy Kernel11 code patterns.
    write_u32(compat, 0x00, 0xE0100000)
    write_u32(compat, 0x04, 0xFFFFFFFF)
    write_u16(compat, 0x10, 0x481D)
    write_u16(compat, 0x12, 0xB570)
    write_u16(compat, 0x14, 0xDEAD)  # patched to 0x2001
    write_u16(compat, 0x20, 0xB570)
    write_u16(compat, 0x22, 0x2200)

    # patchK11ModuleLoadingLgy.  The signature starts 2 mod 4 so the u32 at
    # signature+14 and the following u32 search are naturally aligned.
    write_u16(compat, 0x32, 0x06C9)
    write_u16(compat, 0x34, 0x0600)
    old_kip_size = 0x6B8B4567
    write_u32(compat, 0x40, old_kip_size)
    write_u32(compat, 0x44, old_kip_size)

    return padded + bytes(compat), compat_offset


def build_section2() -> bytes:
    compat = bytearray([0x5A] * SECTION2_SIZE)
    _put(compat, 0x80, b"OAFW-LUMA13.4-S2")

    write_u32(compat, 0x00, 0x0100021F)
    write_u32(compat, 0x04, 0)
    write_u32(compat, 0x08, 0)
    write_u16(compat, 0x10, 0xDB1F)
    write_u16(compat, 0x12, 0x4915)
    return bytes(compat)


def build_section3(model: ModelSpec, arm9_binary: bytes) -> tuple[bytes, int]:
    padded_arm9 = pad_to(arm9_binary, 0x200)
    section_size = align_up(
        SECTION3_EMBEDDED_ARM9_OFFSET + len(padded_arm9), 0x200
    )
    section = bytearray(section_size)
    _put(section, 0x20, b"OAFW-LUMA13.4-S3")

    # Optional Luma UnitInfo patch target inside the computed dummy Kernel9 range.
    _put(section, SECTION3_UNITINFO_PATTERN_OFFSET, b"\x01\x10\xA0\x13")

    # kernel9Loader() returns without decrypting when this word is present.
    write_u32(section, SECTION3_DECRYPTED_SENTINEL_OFFSET, 0x47704770)

    # Minimal fake CXI. getProcess9Info() only consumes these fields.
    fake_cxi = SECTION3_FAKE_CXI_OFFSET
    _put(section, fake_cxi + NCCH_MAGIC_OFFSET, b"NCCH")
    write_u32(section, fake_cxi + NCCH_EXEFS_OFFSET_FIELD, 5)
    write_u32(section, fake_cxi + NCCH_EXEFS_SIZE_FIELD, 2)
    write_u32(section, fake_cxi + 0x210, 0x08000000)

    process9 = SECTION3_PROCESS9_OFFSET
    _put(section, process9, b"OAFP9PAD")
    # temp+1 must be halfword-aligned for patchLgySignatureChecks.
    _put(section, process9 + 0x21, b"\x47\xC1\x17\x49")
    _put(section, process9 + 0x40, b"\x00\x00\x01\xEF")

    if process9 + SECTION3_PROCESS9_SIZE > len(section):
        raise ValueError("dummy Process9 slab exceeds section 3")
    if fake_cxi + FAKE_CXI_SIZE > process9:
        raise ValueError("fake CXI overlaps dummy Process9 code")

    source_address = model.section3_address + SECTION3_EMBEDDED_ARM9_OFFSET
    trampoline = build_arm9_trampoline(source_address, len(padded_arm9))
    trampoline_offset = model.trampoline_offset
    _put(section, trampoline_offset, trampoline)
    _put(section, SECTION3_EMBEDDED_ARM9_OFFSET, padded_arm9)

    copied_end = ORIGINAL_ARM9_ENTRY + len(padded_arm9)
    trampoline_address = model.section3_address + trampoline_offset
    if copied_end > trampoline_address:
        raise ValueError("restored ARM9 image would overwrite the running trampoline")
    if copied_end > source_address:
        raise ValueError("restored ARM9 image would overwrite its embedded source")

    return bytes(section), len(padded_arm9)


def pack_firm(model: ModelSpec, arm9_binary: bytes, arm11_binary: bytes) -> tuple[bytes, dict[str, Any]]:
    section1, section1_compat_offset = build_section1(arm11_binary)
    section2 = build_section2()
    section3, padded_arm9_size = build_section3(model, arm9_binary)

    payloads = (b"", section1, section2, section3)
    addresses = (
        SECTION0_DUMMY_ADDRESS,
        0x1FF89000,
        SECTION2_DUMMY_ADDRESS,
        model.section3_address,
    )
    copy_methods = (0, 1, 0, 0)

    offsets = [0, FIRM_HEADER_SIZE]
    offsets.append(offsets[-1] + len(section1))
    offsets.append(offsets[-1] + len(section2))
    if any(offset & 0x1FF for offset in offsets[1:]):
        raise AssertionError("internal section offsets are not 0x200-aligned")

    header = bytearray(FIRM_HEADER_SIZE)
    header[:4] = b"FIRM"
    write_u32(header, 0x08, ARM11_ENTRY)
    write_u32(header, 0x0C, WRAPPER_ARM9_ENTRY)
    header[0x100:0x200] = bytes([0xAA]) * 0x100

    sections_manifest: list[dict[str, Any]] = []
    for index, payload in enumerate(payloads):
        record = FIRM_SECTION_TABLE_OFFSET + index * FIRM_SECTION_RECORD_SIZE
        offset = offsets[index] if index else 0
        digest = sha256(payload) if payload else bytes(0x20)
        struct.pack_into(
            "<IIII32s",
            header,
            record,
            offset,
            addresses[index],
            len(payload),
            copy_methods[index],
            digest,
        )
        sections_manifest.append(
            {
                "index": index,
                "offset": offset,
                "address": addresses[index],
                "size": len(payload),
                "copy_method": copy_methods[index],
                "sha256": digest.hex(),
            }
        )

    firm = bytes(header) + section1 + section2 + section3
    expected_size = FIRM_HEADER_SIZE + sum(len(payload) for payload in payloads)
    if len(firm) != expected_size:
        raise AssertionError("internal FIRM size mismatch")

    metadata = {
        "model": model.name,
        "arm11_entry": ARM11_ENTRY,
        "arm9_entry": WRAPPER_ARM9_ENTRY,
        "section1_compat_offset": section1_compat_offset,
        "section3_trampoline_offset": model.trampoline_offset,
        "section3_embedded_arm9_offset": SECTION3_EMBEDDED_ARM9_OFFSET,
        "embedded_arm9_padded_size": padded_arm9_size,
        "sections": sections_manifest,
    }
    return firm, metadata


def build_all(arm9_path: Path, arm11_path: Path, output_dir: Path) -> dict[str, Any]:
    arm9_binary = arm9_path.read_bytes()
    arm11_binary = arm11_path.read_bytes()
    if not arm9_binary or not arm11_binary:
        raise ValueError("input OAF binaries must be nonempty")
    if len(arm9_binary) & 3:
        raise ValueError("input OAF ARM9 binary must be word-aligned")

    output_dir.mkdir(parents=True, exist_ok=True)
    manifest: dict[str, Any] = {
        "schema": 1,
        "experimental": True,
        "luma_target": {
            "tag": LUMA_V13_4_TAG,
            "commit": LUMA_V13_4_COMMIT,
        },
        "launch_abi": {
            "firm_tid_low": 0x00000202,
            "parameter_buffer_size": 0x1000,
            "request_offset": FIRM_LAUNCH_REQUEST_OFFSET,
            "physical_start": FIRM_LAUNCH_PARAMETER_START,
            "physical_end": FIRM_LAUNCH_PARAMETER_END,
        },
        "sources": {
            "arm9": {
                "path": _manifest_path(arm9_path),
                "size": len(arm9_binary),
                "sha256": sha256_hex(arm9_binary),
            },
            "arm11": {
                "path": _manifest_path(arm11_path),
                "size": len(arm11_binary),
                "sha256": sha256_hex(arm11_binary),
            },
        },
        "outputs": {},
    }

    for model_name, model in MODELS.items():
        firm, metadata = pack_firm(model, arm9_binary, arm11_binary)
        output_path = output_dir / OUTPUT_NAMES[model_name]
        output_path.write_bytes(firm)
        metadata.update(
            {
                "path": _manifest_path(output_path),
                "size": len(firm),
                "sha256": sha256_hex(firm),
            }
        )
        manifest["outputs"][model_name] = metadata

    base = (output_dir / OUTPUT_NAMES["o3ds"]).read_bytes()
    target = (output_dir / OUTPUT_NAMES["n3ds"]).read_bytes()
    delta = build_wrapper_delta(base, target)
    if apply_wrapper_delta(base, delta) != target:
        raise AssertionError("generated wrapper delta failed reconstruction")
    (
        _,
        base_size,
        output_size,
        base_crc32,
        output_crc32,
        record_count,
    ) = DELTA_HEADER.unpack_from(delta)
    delta_path = output_dir / DELTA_OUTPUT_NAME
    delta_path.write_bytes(delta)
    manifest["launcher_delta"] = {
        "format": "OAFDLT1",
        "base_model": "o3ds",
        "target_model": "n3ds",
        "base_size": base_size,
        "output_size": output_size,
        "base_crc32": f"{base_crc32:08x}",
        "output_crc32": f"{output_crc32:08x}",
        "record_count": record_count,
        "changed_bytes": sum(left != right for left, right in zip(base, target)),
        "path": _manifest_path(delta_path),
        "size": len(delta),
        "sha256": sha256_hex(delta),
    }

    manifest_path = output_dir / "manifest.json"
    manifest_path.write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
    return manifest


def parse_args(argv: list[str]) -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--arm9", type=Path, default=DEFAULT_ARM9)
    parser.add_argument("--arm11", type=Path, default=DEFAULT_ARM11)
    parser.add_argument("--output-dir", type=Path, default=DEFAULT_OUTPUT_DIR)
    parser.add_argument(
        "--skip-validation",
        action="store_true",
        help="build only; normal builds validate every Luma config combination",
    )
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    args = parse_args(sys.argv[1:] if argv is None else argv)
    try:
        manifest = build_all(args.arm9, args.arm11, args.output_dir)
        if not args.skip_validation:
            from validate_agb_wrapper import validate_all_configurations

            for model_name in MODELS:
                output = args.output_dir / OUTPUT_NAMES[model_name]
                validate_all_configurations(
                    output.read_bytes(),
                    model_name,
                    args.arm9.read_bytes(),
                    args.arm11.read_bytes(),
                )
        for model_name in MODELS:
            output = manifest["outputs"][model_name]
            print(
                f"built {model_name}: {output['path']} "
                f"({output['size']} bytes, sha256 {output['sha256']})"
            )
        delta = manifest["launcher_delta"]
        print(
            f"built launcher delta: {delta['path']} "
            f"({delta['size']} bytes, {delta['changed_bytes']} changed bytes)"
        )
        print(f"manifest: {args.output_dir / 'manifest.json'}")
    except (OSError, ValueError, AssertionError) as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
