"""Compare compact array indexing with the original eager expansion path."""

import unittest
from types import SimpleNamespace

from reccmp.compare.asm.replacement import create_name_lookup
from reccmp.compare.db import EntityDb
from reccmp.compare.mutate import match_array_elements
from reccmp.cvdump.cvinfo import CvdumpTypeKey
from reccmp.cvdump.types import FieldListItem, TypeInfo
from reccmp.types import EntityType, ImageId


class CompactArrayTests(unittest.TestCase):
    def build(
        self,
        *,
        compact,
        stride=4,
        count=5,
        original_size=None,
        members=None,
        overlap=False,
    ):
        array_key, element_key = CvdumpTypeKey(0x1000), CvdumpTypeKey(0x1001)
        scalar_key = CvdumpTypeKey(0x74)
        size = stride * count

        def get_type(key):
            if key == scalar_key:
                return TypeInfo(key=key, size=4)
            if key == element_key:
                return TypeInfo(key=key, size=stride, members=members)
            return TypeInfo(
                key=key,
                size=size,
                members=[
                    FieldListItem(offset=i * stride, name=f"[{i}]", type=element_key)
                    for i in range(count)
                ],
            )

        types = SimpleNamespace(
            keys={
                array_key: {"type": "LF_ARRAY", "array_type": element_key, "size": size}
            },
            get=get_type,
        )
        db = EntityDb()
        for img, base in ((ImageId.ORIG, 0x1000), (ImageId.RECOMP, 0x2000)):
            with db.batch() as batch:
                batch.set(
                    img,
                    base,
                    name="buffer",
                    type=EntityType.DATA,
                    size=size,
                    data_type=array_key,
                )
                batch.set(
                    img, base + size + 8, name="next", type=EntityType.DATA, size=4
                )
                if overlap:
                    batch.set(
                        img,
                        base + stride * 2,
                        name="alias",
                        type=EntityType.DATA,
                        size=4,
                    )
        db.bulk_match([(0x1000, 0x2000), (0x1000 + size + 8, 0x2000 + size + 8)])
        if overlap:
            db.bulk_match([(0x1000 + stride * 2, 0x2000 + stride * 2)])
        if original_size is not None:
            with db.batch() as batch:
                batch.set(ImageId.ORIG, 0x1000, max_size=original_size)
        if not compact:
            db.add_uniform_array = lambda array: False
        match_array_elements(db, types)
        return db

    @staticmethod
    def value(entity):
        if entity is None:
            return None
        return entity.orig_addr, entity.recomp_addr, entity._kvstore

    def assert_equivalent(self, **options):
        eager = self.build(compact=False, **options)
        compact = self.build(compact=True, **options)
        for method in ("get_all", "get_matches", "get_functions"):
            self.assertEqual(
                [self.value(e) for e in getattr(eager, method)()],
                [self.value(e) for e in getattr(compact, method)()],
            )
        size = options.get("stride", 4) * options.get("count", 5)
        for img, base in ((ImageId.ORIG, 0x1000), (ImageId.RECOMP, 0x2000)):
            names = [
                create_name_lookup(db, img, lambda addr: None)
                for db in (eager, compact)
            ]
            for addr in range(base - 1, base + size + 16):
                for exact in (False, True):
                    self.assertEqual(
                        self.value(eager.get(img, addr, exact=exact)),
                        self.value(compact.get(img, addr, exact=exact)),
                    )
                    self.assertEqual(
                        names[0](addr, exact=exact), names[1](addr, exact=exact)
                    )
                self.assertEqual(eager.nearest(img, addr), compact.nearest(img, addr))
                self.assertEqual(eager.used(img, addr), compact.used(img, addr))
            for method in ("all", "unmatched"):
                self.assertEqual(
                    [self.value(e) for e in getattr(eager, method)(img)],
                    [self.value(e) for e in getattr(compact, method)(img)],
                )
            region = range(base + 1, base + size - 1)
            self.assertEqual(
                [self.value(e) for e in eager.all_in_range(img, region)],
                [self.value(e) for e in compact.all_in_range(img, region)],
            )
        for offset in range(size + 1):
            self.assertEqual(
                eager.is_match(0x1000 + offset, 0x2000 + offset),
                compact.is_match(0x1000 + offset, 0x2000 + offset),
            )
        return compact

    def test_scalar_arrays_and_boundaries(self):
        for stride in (1, 2, 4, 8):
            for count in (0, 1, 2, 17):
                with self.subTest(stride=stride, count=count):
                    self.assert_equivalent(stride=stride, count=count)

    def test_original_clipping(self):
        for limit in (0, 1, 4, 7, 12, 20):
            with self.subTest(limit=limit):
                self.assert_equivalent(original_size=limit)

    def test_uniform_struct_and_nested_array(self):
        for names in (("x", "y", "z"), ("[0]", "[1]", "[2]")):
            members = [
                FieldListItem(offset=i * 4, name=name, type=CvdumpTypeKey(0x74))
                for i, name in enumerate(names)
            ]
            db = self.assert_equivalent(stride=12, members=members)
            self.assertTrue(db._arrays[ImageId.ORIG])

    def test_overlaps_and_nonuniform_fields_keep_eager_behavior(self):
        self.assert_equivalent(overlap=True)
        members = [
            FieldListItem(offset=offset, name=str(offset), type=CvdumpTypeKey(0x74))
            for offset in (0, 8)
        ]
        db = self.assert_equivalent(stride=12, members=members)
        self.assertFalse(db._arrays[ImageId.ORIG])

    def test_large_buffer_stays_compact(self):
        db = self.build(compact=True, stride=1, count=1_000_000)
        self.assertEqual(len(db._entities[ImageId.RECOMP]), 2)
        self.assertEqual(
            db.get(ImageId.RECOMP, 0x2000 + 999_999).name, "buffer[999999]"
        )


    def test_edits_materialize_without_losing_matches_or_duplicating_rows(self):
        databases = [self.build(compact=compact) for compact in (False, True)]
        for db in databases:
            with db.batch() as batch:
                batch.set(ImageId.RECOMP, 0x2004, name="renamed_member")
            db.bulk_match([(0x1004, 0x9000)])  # Existing match wins.
        self.assertEqual(
            [self.value(e) for e in databases[0].get_all()],
            [self.value(e) for e in databases[1].get_all()],
        )
        self.assertEqual(databases[1].get(ImageId.ORIG, 0x1004).name, "renamed_member")


if __name__ == "__main__":
    unittest.main()
