"""Address identity at a packed array boundary, without game/PDB dependencies."""

import struct
import unittest

from reccmp.compare.asm.parse import ParseAsm
from reccmp.compare.asm.replacement import create_name_lookup, create_pointer_end_lookup
from reccmp.compare.db import EntityDb
from reccmp.types import EntityType, ImageId


def pointer_loop(base, end, body=b"\x89\x08\x49\x83\xc0\x04", prefix=b"", suffix=b""):
    seed = b"\xb8" + struct.pack("<I", base)
    compare = b"\x3d" + struct.pack("<I", end)
    backedge = b"\x7c" + struct.pack("b", -(len(body) + len(compare) + 2))
    return prefix + seed + body + compare + backedge + suffix + b"\xc3"


class PointerArrayEndTests(unittest.TestCase):
    def setUp(self):
        self.db = EntityDb()
        for image, base, neighbor in (
            (ImageId.ORIG, 0x5000, 0x5100),
            (ImageId.RECOMP, 0x6000, 0x6010),
        ):
            size_key = "orig_size" if image == ImageId.ORIG else "recomp_size"
            self.db.bulk_insert(
                image,
                [
                    (base, {"type": EntityType.DATA, "name": "array", size_key: 16}),
                    (
                        neighbor,
                        {"type": EntityType.DATA, "name": "neighbor", size_key: 4},
                    ),
                ],
            )
        self.db.bulk_match([(0x5000, 0x6000), (0x5100, 0x6010)])

    def parse(self, image, blob):
        parser = ParseAsm(
            addr_test=lambda addr: self.db.get(image, addr, exact=False) is not None,
            name_lookup=create_name_lookup(self.db, image, lambda addr: None),
            pointer_end_lookup=create_pointer_end_lookup(self.db, image),
        )
        return [text for _, text in parser.parse_asm(blob, 0x400000)]

    def test_array_end_matches_despite_adjacent_global(self):
        original = self.parse(ImageId.ORIG, pointer_loop(0x5000, 0x5010))
        rebuilt = self.parse(ImageId.RECOMP, pointer_loop(0x6000, 0x6010))
        self.assertEqual(original, rebuilt)
        self.assertIn("cmp eax, array+16 (OFFSET)", rebuilt)

    def test_actual_neighbor_is_not_confused_with_array_end(self):
        original = self.parse(ImageId.ORIG, pointer_loop(0x5000, 0x5100))
        rebuilt = self.parse(ImageId.RECOMP, pointer_loop(0x6000, 0x6010))
        self.assertNotEqual(original, rebuilt)
        self.assertIn("cmp eax, neighbor (DATA)", original)
        self.assertIn("cmp eax, array+16 (OFFSET)", rebuilt)

    def test_wrong_endpoint_offset_remains_a_difference(self):
        original = self.parse(ImageId.ORIG, pointer_loop(0x5000, 0x500C))
        rebuilt = self.parse(ImageId.RECOMP, pointer_loop(0x6000, 0x6010))
        self.assertNotEqual(original, rebuilt)
        self.assertIn("cmp eax, array+12 (OFFSET)", original)

    def test_changed_stride_remains_an_instruction_difference(self):
        original = self.parse(ImageId.ORIG, pointer_loop(0x5000, 0x5010))
        rebuilt = self.parse(
            ImageId.RECOMP,
            pointer_loop(0x6000, 0x6010, body=b"\x89\x08\x49\x83\xc0\x08"),
        )
        self.assertNotEqual(original, rebuilt)
        self.assertIn("add eax, 4", original)
        self.assertIn("add eax, 8", rebuilt)

    def test_memory_access_still_names_neighbor(self):
        original = self.parse(
            ImageId.ORIG,
            pointer_loop(0x5000, 0x5010, suffix=b"\xa1" + struct.pack("<I", 0x5100)),
        )
        rebuilt = self.parse(
            ImageId.RECOMP,
            pointer_loop(0x6000, 0x6010, suffix=b"\xa1" + struct.pack("<I", 0x6010)),
        )
        self.assertEqual(original, rebuilt)
        self.assertIn("mov eax, dword ptr [neighbor (DATA)]", rebuilt)

    def assert_no_boundary_identity(self, body, prefix=b""):
        rebuilt = self.parse(
            ImageId.RECOMP, pointer_loop(0x6000, 0x6010, body=body, prefix=prefix)
        )
        self.assertIn("cmp eax, neighbor (DATA)", rebuilt)
        self.assertNotIn("cmp eax, array+16 (OFFSET)", rebuilt)

    def test_register_clobber_rejects_provenance(self):
        self.assert_no_boundary_identity(b"\x31\xc0\x83\xc0\x04")

    def test_partial_register_clobber_rejects_provenance(self):
        self.assert_no_boundary_identity(b"\xb0\x00\x83\xc0\x04")

    def test_implicit_register_clobber_rejects_provenance(self):
        # MUL ECX implicitly overwrites EAX and EDX.
        self.assert_no_boundary_identity(b"\xf7\xe1\x83\xc0\x04")

    def test_call_rejects_provenance(self):
        self.assert_no_boundary_identity(b"\xe8\x00\x00\x00\x00\x83\xc0\x04")

    def test_internal_branch_rejects_provenance(self):
        self.assert_no_boundary_identity(b"\x74\x00\x83\xc0\x04")

    def test_branch_bypassing_seed_rejects_provenance(self):
        # JE skips MOV EAX, base and enters the increment loop.
        self.assert_no_boundary_identity(b"\x83\xc0\x04", prefix=b"\x74\x05")

    def test_branch_to_comparison_rejects_provenance(self):
        self.assert_no_boundary_identity(b"\x83\xc0\x04", prefix=b"\x74\x08")

    def test_branch_to_seed_remains_safe(self):
        original = self.parse(
            ImageId.ORIG, pointer_loop(0x5000, 0x5010, prefix=b"\x74\x00")
        )
        rebuilt = self.parse(
            ImageId.RECOMP, pointer_loop(0x6000, 0x6010, prefix=b"\x74\x00")
        )
        self.assertEqual(original, rebuilt)
        self.assertIn("cmp eax, array+16 (OFFSET)", rebuilt)

    def test_return_in_body_rejects_provenance(self):
        self.assert_no_boundary_identity(b"\xc3\x83\xc0\x04")

    def test_comparison_without_loop_does_not_claim_boundary(self):
        blob = b"\xb8" + struct.pack("<I", 0x6000)
        blob += b"\x3d" + struct.pack("<I", 0x6010) + b"\xc3"
        self.assertIn("cmp eax, neighbor (DATA)", self.parse(ImageId.RECOMP, blob))

    def test_nonpositive_stride_rejects_provenance(self):
        self.assert_no_boundary_identity(b"\x83\xc0\x00")
        self.assert_no_boundary_identity(b"\x83\xc0\xfc")

    def test_endpoint_lookup_requires_matched_data_with_size(self):
        db = EntityDb()
        db.bulk_insert(
            ImageId.ORIG,
            [
                (
                    0x5000,
                    {"type": EntityType.DATA, "name": "unmatched", "orig_size": 16},
                ),
            ],
        )
        self.assertIsNone(create_pointer_end_lookup(db, ImageId.ORIG)(0x5010, 0x5000))

    def test_normal_lookup_does_not_expand_one_past_range(self):
        original = create_name_lookup(self.db, ImageId.ORIG, lambda addr: None)
        rebuilt = create_name_lookup(self.db, ImageId.RECOMP, lambda addr: None)
        self.assertIsNone(original(0x5010))
        self.assertEqual(rebuilt(0x6010), "neighbor (DATA)")

    def test_unsigned_loop_and_inc_are_supported(self):
        original = pointer_loop(0x5000, 0x5010, body=b"\x40")
        rebuilt = pointer_loop(0x6000, 0x6010, body=b"\x40")
        # Replace signed JL with unsigned JB, retaining the same backedge.
        original = original[:-3] + b"\x72" + original[-2:]
        rebuilt = rebuilt[:-3] + b"\x72" + rebuilt[-2:]
        parsed = self.parse(ImageId.RECOMP, rebuilt)
        self.assertEqual(self.parse(ImageId.ORIG, original), parsed)
        self.assertIn("cmp eax, array+16 (OFFSET)", parsed)


if __name__ == "__main__":
    unittest.main()
