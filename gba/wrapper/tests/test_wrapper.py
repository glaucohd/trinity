from __future__ import annotations

import hashlib
from pathlib import Path
import struct
import sys
import tempfile
from typing import Any, ClassVar
import unittest


WRAPPER_DIR = Path(__file__).resolve().parents[1]
REPOSITORY_ROOT = WRAPPER_DIR.parent / "build" / "oaf"
sys.path.insert(0, str(WRAPPER_DIR))

from build_agb_wrapper import (  # noqa: E402
    DELTA_OUTPUT_NAME,
    OUTPUT_NAMES,
    apply_wrapper_delta,
    build_all,
    build_wrapper_delta,
)
from validate_agb_wrapper import (  # noqa: E402
    ValidationError,
    validate_all_configurations,
    validate_structure,
)
from wrapper_format import (  # noqa: E402
    FIRM_SECTION_RECORD_SIZE,
    FIRM_SECTION_TABLE_OFFSET,
    MODELS,
    parse_firm,
)


ARM9_PATH = REPOSITORY_ROOT / "arm9" / "open_agb_firm9.bin"
ARM11_PATH = REPOSITORY_ROOT / "arm11" / "open_agb_firm11.bin"


def mutate_section_and_rehash(
    firm: bytes, section_index: int, relative_offset: int, replacement: bytes
) -> bytes:
    image = parse_firm(firm)
    section = image.sections[section_index]
    if relative_offset < 0 or relative_offset + len(replacement) > section.size:
        raise ValueError("test mutation is outside the selected section")
    mutated = bytearray(firm)
    absolute = section.offset + relative_offset
    mutated[absolute : absolute + len(replacement)] = replacement
    digest = hashlib.sha256(
        mutated[section.offset : section.offset + section.size]
    ).digest()
    record = FIRM_SECTION_TABLE_OFFSET + section_index * FIRM_SECTION_RECORD_SIZE
    mutated[record + 0x10 : record + 0x30] = digest
    return bytes(mutated)


class WrapperTests(unittest.TestCase):
    arm9: ClassVar[bytes]
    arm11: ClassVar[bytes]
    tempdir: ClassVar[tempfile.TemporaryDirectory[str]]
    output_dir: ClassVar[Path]
    manifest: ClassVar[dict[str, Any]]

    @classmethod
    def setUpClass(cls) -> None:
        cls.arm9 = ARM9_PATH.read_bytes()
        cls.arm11 = ARM11_PATH.read_bytes()
        cls.tempdir = tempfile.TemporaryDirectory(prefix="oaf-agb-wrapper-tests-")
        cls.output_dir = Path(cls.tempdir.name) / "first"
        cls.manifest = build_all(ARM9_PATH, ARM11_PATH, cls.output_dir)

    @classmethod
    def tearDownClass(cls) -> None:
        cls.tempdir.cleanup()

    def firm(self, model: str) -> bytes:
        return (self.output_dir / OUTPUT_NAMES[model]).read_bytes()

    def test_both_models_validate_under_all_luma_config_combinations(self) -> None:
        for model in MODELS:
            with self.subTest(model=model):
                reports = validate_all_configurations(
                    self.firm(model), model, self.arm9, self.arm11
                )
                self.assertEqual(4, len(reports))
                self.assertEqual(
                    {(False, False), (False, True), (True, False), (True, True)},
                    {
                        (report.show_gba_boot, report.unitinfo_patch)
                        for report in reports
                    },
                )
                for report in reports:
                    self.assertGreaterEqual(len(report.writes), 12)
                    self.assertTrue(
                        all(
                            "compatibility" in write.region
                            or "FIRM" in write.region
                            for write in report.writes
                        )
                    )

    def test_manifest_does_not_embed_absolute_paths(self) -> None:
        paths = [
            self.manifest["sources"]["arm9"]["path"],
            self.manifest["sources"]["arm11"]["path"],
            *(
                output["path"]
                for output in self.manifest["outputs"].values()
            ),
            self.manifest["launcher_delta"]["path"],
        ]
        for path in paths:
            with self.subTest(path=path):
                self.assertFalse(Path(path).is_absolute())
                self.assertNotIn("/Users/", path)

    def test_model_specific_images_are_deterministic(self) -> None:
        second_dir = Path(self.tempdir.name) / "second"
        build_all(ARM9_PATH, ARM11_PATH, second_dir)
        for model in MODELS:
            with self.subTest(model=model):
                self.assertEqual(
                    self.firm(model), (second_dir / OUTPUT_NAMES[model]).read_bytes()
                )

    def test_launcher_delta_is_deterministic_and_reconstructs_n3ds(self) -> None:
        delta = (self.output_dir / DELTA_OUTPUT_NAME).read_bytes()
        metadata = self.manifest["launcher_delta"]
        self.assertEqual(self.firm("n3ds"), apply_wrapper_delta(self.firm("o3ds"), delta))
        self.assertEqual(len(delta), metadata["size"])
        self.assertEqual(hashlib.sha256(delta).hexdigest(), metadata["sha256"])
        self.assertEqual(
            sum(a != b for a, b in zip(self.firm("o3ds"), self.firm("n3ds"))),
            metadata["changed_bytes"],
        )

        second_dir = Path(self.tempdir.name) / "delta-second"
        build_all(ARM9_PATH, ARM11_PATH, second_dir)
        self.assertEqual(delta, (second_dir / DELTA_OUTPUT_NAME).read_bytes())

    def test_wrapper_delta_format_is_canonical(self) -> None:
        base = b"0123456789abcdef"
        target = b"0AB345678Zabcdef"
        delta = build_wrapper_delta(base, target)
        self.assertEqual(
            "4f4146444c543100100000001000000033f0c468a2cfa93e02000000"
            "0100000002000000414209000000010000005a",
            delta.hex(),
        )
        self.assertEqual(target, apply_wrapper_delta(base, delta))

    def test_wrapper_delta_rejects_incompatible_or_corrupt_inputs(self) -> None:
        with self.assertRaisesRegex(ValueError, "equal-size"):
            build_wrapper_delta(b"abcd", b"abc")
        with self.assertRaisesRegex(ValueError, "nonempty"):
            build_wrapper_delta(b"", b"")
        with self.assertRaisesRegex(ValueError, "identical"):
            build_wrapper_delta(b"same", b"same")

        delta = bytearray(build_wrapper_delta(b"base", b"bAse"))
        delta[-1] ^= 1
        with self.assertRaisesRegex(ValueError, "output CRC"):
            apply_wrapper_delta(b"base", bytes(delta))

    def test_unrehash_tamper_is_rejected(self) -> None:
        firm = bytearray(self.firm("n3ds"))
        section1 = parse_firm(bytes(firm)).sections[1]
        firm[section1.offset + 0x40] ^= 0x80
        with self.assertRaisesRegex(ValidationError, "SHA-256"):
            validate_structure(bytes(firm), "n3ds", self.arm9, self.arm11)

    def test_rehashed_missing_luma_pattern_is_rejected(self) -> None:
        firm = self.firm("o3ds")
        image = parse_firm(firm)
        section1_data = image.section_data(1)
        pattern = struct.pack("<HH", 0x481D, 0xB570)
        relative = section1_data.find(pattern)
        self.assertGreaterEqual(relative, 0)
        mutated = mutate_section_and_rehash(firm, 1, relative, b"\x00")
        with self.assertRaisesRegex(ValidationError, "kernelpanic pattern"):
            validate_all_configurations(mutated, "o3ds", self.arm9, self.arm11)

    def test_rehashed_trampoline_damage_is_rejected(self) -> None:
        firm = self.firm("n3ds")
        image = parse_firm(firm)
        trampoline_relative = (
            0x0801301C - image.sections[3].address
        )
        mutated = mutate_section_and_rehash(
            firm, 3, trampoline_relative, b"\x00\x00\x00\x00"
        )
        with self.assertRaisesRegex(ValidationError, "trampoline"):
            validate_structure(mutated, "n3ds", self.arm9, self.arm11)

    def test_wrong_model_is_rejected(self) -> None:
        with self.assertRaisesRegex(ValidationError, "model gate"):
            validate_structure(self.firm("n3ds"), "o3ds", self.arm9, self.arm11)

    def test_section_cannot_overwrite_firmlaunch_parameters(self) -> None:
        firm = bytearray(self.firm("o3ds"))
        # Section 2 address is the second word of its 0x30-byte FIRM record.
        record = FIRM_SECTION_TABLE_OFFSET + 2 * FIRM_SECTION_RECORD_SIZE
        struct.pack_into("<I", firm, record + 4, 0x20000000)
        with self.assertRaisesRegex(ValidationError, "parameter page"):
            validate_structure(bytes(firm), "o3ds", self.arm9, self.arm11)


if __name__ == "__main__":
    unittest.main()
