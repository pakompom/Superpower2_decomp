"""Independent identity checks for structural and CRT function mappings."""

import struct
import unittest
from types import SimpleNamespace
from unittest.mock import patch

from reccmp.compare.analyze import match_exports
from reccmp.compare.db import EntityDb
from reccmp.types import ImageId

from tools.build.crt_matches import (
    NATIVE_MAP_TAG_TYPE,
    Initializer,
    apply_private_guards,
    buffer_initializer_operands,
    caller_owned_objects,
    color_guard_cleanup,
    color_initializer_references,
    inlined_singleton_guard,
    rollback_guard_uses,
    singleton_destructor,
    singleton_operands,
    singleton_owner_offsets,
    unique_pairs,
    verified_native_map_tag,
)
from tools.build.original_inventory import (
    authored_dll_notification,
    generated_name,
    name_category,
    original_crt_symbols,
    recovery_rows,
    scalar_deleting_destructor,
    this_adjustor,
)
from tools.build.structural_matches import bodies, typed_member_fields, unique_shapes


class ExportMatchingTest(unittest.TestCase):
    def test_thunk_aliases_stage_one_pair_and_keep_real_conflict_warning(self):
        original = SimpleNamespace(
            exports=[(0x1000, "first"), (0x1010, "alias"), (0x1000, "conflict")],
            thunks=[(0x1010, 0x1000)],
        )
        rebuilt = SimpleNamespace(
            exports=[(0x2000, "first"), (0x2010, "alias"), (0x2020, "conflict")],
            thunks=[(0x2010, 0x2000)],
        )
        database = EntityDb()
        with self.assertLogs("reccmp.compare.db", level="WARNING") as captured:
            match_exports(database, original, rebuilt)
        self.assertEqual(
            [record.getMessage() for record in captured.records],
            ["Match (1000, 2020) collides with previous staged match"],
        )
        self.assertEqual(database.get(ImageId.ORIG, 0x1000).recomp_addr, 0x2000)


class StructuralMatchingTest(unittest.TestCase):
    def test_relocation_operand_is_distinct_from_zero_literal(self):
        address = 0x1000
        code = b"\x68\0\0\0\0" + b"\x83\xc0\x01" * 8 + b"\xc3"
        section = SimpleNamespace(
            characteristics=0x20000000, virtual_address=0, raw_size=len(code)
        )
        image = SimpleNamespace(
            image_base=address,
            section_for_rva=lambda _: section,
            read_va=lambda _, size: code[:size],
        )
        entry = (address, len(code), "test")
        with patch("tools.build.structural_matches.relocations", return_value=set()):
            literal = list(bodies(image, [entry]))
        with patch(
            "tools.build.structural_matches.relocations", return_value={address + 1}
        ):
            relocated = list(bodies(image, [entry]))
        self.assertEqual(literal[0].atoms, relocated[0].atoms)
        self.assertEqual(list(unique_shapes(literal, relocated)), [])

    def test_typed_member_fields_follow_this_and_stop_at_a_clobber(self):
        procedure = {
            "func_type": 1,
            "size": 9,
            "symbols": [{
                "name": "this",
                "symbol_type": "S_REGISTER",
                "location": "eax",
                "data_type": 2,
            }],
        }
        types = {
            1: {"class_type": 3, "this_type": 2},
            3: {"name": "SP2::GState", "udt": 4},
            4: {"field_list_type": 5},
            5: {"members": [
                {"offset": 4, "name": "m_State"},
                {"offset": 8, "name": "m_Other"},
            ]},
        }
        code = bytes.fromhex("8bd8 8b5b04 8b4308 c3")
        image = SimpleNamespace(read_va=lambda _, size: code[:size])
        self.assertEqual(
            typed_member_fields(image, 0x1000, procedure, types, "SP2::GState"),
            {"m_State"},
        )
        self.assertFalse(
            typed_member_fields(image, 0x1000, procedure, types, "SP2::Unrelated")
        )


class InventoryOwnershipTest(unittest.TestCase):
    def test_decorated_original_deleting_dtor_is_compiler_generated(self):
        deleting = "??_EGLoadComplete@Event@SP2@@UAEPAXI@Z"
        authored = "??1GLoadComplete@Event@SP2@@UAE@XZ"
        self.assertTrue(generated_name(deleting))
        self.assertEqual(name_category(deleting), "library")
        self.assertFalse(generated_name(authored))
        self.assertEqual(name_category(authored), "game")

    def test_callable_scope_takes_precedence_over_return_and_parameter_types(self):
        self.assertEqual(
            name_category(
                "public: class std::vector<int> __thiscall "
                "SP2::GCountryData::Research(void)"
            ),
            "game",
        )
        self.assertEqual(
            name_category(
                "public: class SP2::GState * __thiscall "
                "Hector::GSmartPtr<class SP2::GState>::operator->(void)"
            ),
            "library",
        )

    def test_generic_buffers_and_authored_event_serializers_have_separate_owners(self):
        self.assertEqual(
            name_category(
                "public: class Hector::GIBuffer & __thiscall "
                "Hector::GIBuffer::operator<<<class SP2::Event::GSendData>"
                "(class SP2::Event::GSendData const &)"
            ),
            "library",
        )
        self.assertEqual(
            name_category(
                "public: virtual bool __thiscall "
                "SP2::Event::GSendData::Serialize(class Hector::GIBuffer &) const"
            ),
            "game",
        )

    def test_std_function_returning_a_callback_has_std_ownership(self):
        self.assertEqual(
            name_category(
                "public: void (__cdecl ** __thiscall std::allocator"
                "<void (__cdecl *)(void *)>::allocate(unsigned int))(void *)"
            ),
            "library",
        )
        self.assertEqual(
            name_category(
                "public: int (__thiscall SP2::GState::* __thiscall "
                "stdext::hash_map<int,int>::Callback(int))(void)"
            ),
            "library",
        )

    def test_custom_geometry_and_other_sdk_routines_keep_their_ownership(self):
        self.assertEqual(
            name_category("Hector::Geometry::ScanConvertLines<Hector::GImage2D *>"),
            "game",
        )
        self.assertEqual(
            name_category("??1GStateMachineItf@Hector@@UAE@XZ"), "game"
        )
        self.assertEqual(
            name_category("??_EGStateMachineItf@Hector@@UAEPAXI@Z"), "library"
        )
        self.assertEqual(
            name_category("SDK::GJoshua::ProcessNetwork(void)"), "unclassified"
        )

    def test_recovery_uses_original_export_and_vtable_ownership(self):
        functions = {
            address: (f"sub_{address:X}", False, [(address, address + 4)])
            for address in (0x1000, 0x1100, 0x1200, 0x1300, 0x1400)
        }
        functions[0x1100][2].append((0x2000, 0x2008))
        slots = {
            0x1100: {("CGDX_Renderer", 0, 8)},
            0x1200: {("CGDX_Renderer", 0, 9), ("std::exception", 0, 3)},
            0x1300: {("std::exception", 0, 1)},
        }
        with patch.multiple(
            "tools.build.original_inventory",
            relocations=lambda _: set(),
            exception_entries=lambda *_: {0x2000},
            original_imports=lambda _: {},
            virtual_slots=lambda *_: slots,
            exports=lambda _: {"GetRendererObject": 0x1000},
        ):
            rows = list(
                recovery_rows(
                    "ginger_graphic_dx", SimpleNamespace(path=None), functions
                )
            )
        self.assertEqual(
            [row["category"] for row in rows],
            ["game", "game", "unclassified", "library", "unclassified"],
        )
        self.assertEqual(rows[0]["name"], "GetRendererObject")
        self.assertEqual(rows[1]["ranges"], "0x1100-0x1104 0x2000-0x2008")
        self.assertEqual(rows[1]["excluded_ranges"], "0x2000-0x2008")

    def test_crt_bounds_come_from_relocated_startup_arguments(self):
        start, initterm, first, last = 0x1000, 0x1100, 0x2000, 0x200C
        code = (
            b"\x68"
            + struct.pack("<I", last)
            + b"\x68"
            + struct.pack("<I", first)
            + b"\xe8"
            + struct.pack("<i", initterm - start - 15)
            + b"\xc3"
        )
        functions = {
            start: ("__CRT_INIT@12", True, [(start, start + len(code))]),
            initterm: ("_initterm", False, [(initterm, initterm + 6)]),
        }
        section = object()
        image = SimpleNamespace(
            image_base=0,
            section_for_rva=lambda address: (
                section if first <= address <= last else None
            ),
            read_va=lambda address, size: code if address == start else bytes(size),
        )
        self.assertEqual(
            original_crt_symbols(image, functions, {start + 1, start + 6}),
            {"___xc_a": first, "___xc_z": last},
        )
        self.assertEqual(original_crt_symbols(image, functions, {start + 1}), {})

    def test_thin_dll_notification_distinguishes_dynamic_crt_default(self):
        address = 0x1000
        body = bytes.fromhex("b801000000 c20c00")
        image = SimpleNamespace(read_va=lambda *_: body)
        ranges = [(address, address + len(body))]
        self.assertTrue(
            authored_dll_notification("_DllMain@12", image, address, ranges, True)
        )
        self.assertFalse(
            authored_dll_notification("_DllMain@12", image, address, ranges, False)
        )

    def test_deleting_destructor_must_call_verified_operator_delete(self):
        address, destructor, delete = 0x1000, 0x1100, 0x1200
        code = (
            bytes.fromhex("55 8bec 56 8bf1 e8")
            + struct.pack("<i", destructor - address - 11)
            + bytes.fromhex("f6450801 7409 56 e8")
            + struct.pack("<i", delete - address - 23)
            + bytes.fromhex("83c404 8bc6 5e 5d c20400")
        )
        image = SimpleNamespace(read_va=lambda *_: code)
        ranges = [(address, address + len(code))]
        self.assertTrue(
            scalar_deleting_destructor(image, address, ranges, {destructor}, {delete})
        )
        self.assertFalse(
            scalar_deleting_destructor(image, address, ranges, {destructor}, set())
        )

    def test_this_adjustor_requires_the_exact_rtti_offset_and_function_destination(self):
        address, destination = 0x1000, 0x1200
        code = b"\x83\xe9\x04\xe9" + struct.pack("<i", destination - address - 8)
        image = SimpleNamespace(read_va=lambda _, size: code[:size])
        ranges = [(address, address + len(code))]
        slots = {("SP2::GState", 4, 1)}
        self.assertEqual(
            this_adjustor(image, address, ranges, {destination}, slots), destination
        )
        self.assertIsNone(
            this_adjustor(image, address, ranges, {destination}, slots | {("SP2::GState", 8, 1)})
        )
        self.assertIsNone(this_adjustor(image, address, ranges, {address}, slots))

    def test_com_this_adjustor_requires_same_slot_in_each_destination_subobject(self):
        address, destination = 0x1000, 0x2000
        adjustment = b"\x81\x6c\x24\x04\xd4\x00\x00\x00"
        branch = b"\xe9" + struct.pack("<i", destination - address - 13)
        image = SimpleNamespace(read_va=lambda _, size: (adjustment + branch)[:size])
        ranges = [(address, address + 13)]
        slots = {("CBaseVideoRenderer", 224, 2), ("CTextureRenderer", 224, 2)}
        targets = {
            destination: {("CBaseVideoRenderer", 12, 2), ("CTextureRenderer", 12, 2)}
        }
        self.assertEqual(
            this_adjustor(image, address, ranges, {destination}, slots, targets),
            destination,
        )
        targets[destination].remove(("CTextureRenderer", 12, 2))
        targets[destination].add(("CTextureRenderer", 12, 1))
        self.assertIsNone(
            this_adjustor(image, address, ranges, {destination}, slots, targets)
        )


def constructors(*groups, base=0x1000):
    records = []
    for group_number, group in enumerate(groups):
        start = base + group_number * 0x100
        for position, name in enumerate(group):
            entry = start + position * 4
            records.append(
                Initializer(
                    slot=entry,
                    entry=entry,
                    string_address=entry + 0x1000,
                    string=name.encode("ascii") + b"\0",
                    char_width=1,
                    object_address=entry + 0x2000,
                    destructor=entry + 0x3000,
                    destructor_size=54,
                )
            )
    return records


class CrtMatchingTest(unittest.TestCase):
    def test_scoped_guard_requires_a_single_matching_rollback(self):
        from reccmp.compare.db import ReccmpMatch

        from tools.build.object_match import PeFunctionReader
        from tools.tests.test_comparison import CodeImage

        def verify(mask=0xFE, extra=False, action=0x1030, missing=False):
            guard = struct.pack("<I", 0x1060)
            code = (
                bytes.fromhex("6aff68 40100000 bb01000000 841d")
                + guard + b"\x75\x06\x09\x1d" + guard + b"\xc3"
            )
            cleanup = b"\xa1" + guard + b"\x83\xe0" + bytes([mask]) + b"\xa3" + guard + b"\xc3"
            data = (code + guard).ljust(48, b"\xcc") + cleanup
            image = CodeImage(data.ljust(64, b"\xcc") + bytes(36))
            image.relocations = {0x1003, 0x100E, 0x1016, 0x1031, 0x1039}
            if extra:
                image.relocations.add(0x1000 + len(code))
            if missing:
                image.relocations.remove(0x1039)
            reader = PeFunctionReader(EntityDb(), image, ImageId.ORIG)
            owner = ReccmpMatch(0x1000, 0x2000, {"orig_size": len(code)})
            body = reader.read(owner)
            info = SimpleNamespace(unwinds=[SimpleNamespace(action_addr=action)])
            reader.exceptions = SimpleNamespace(tails={ImageId.ORIG: {0x1040: info}})
            with patch("tools.build.crt_matches.zero_static_storage", return_value=True):
                return rollback_guard_uses(reader, owner, 0x1060, (14, 22), body)

        self.assertTrue(verify())
        self.assertFalse(verify(mask=0xFD))
        self.assertFalse(verify(extra=True))
        self.assertFalse(verify(action=0x1031))
        self.assertFalse(verify(missing=True))

    def test_private_guard_needs_complete_caller_and_no_other_users(self):
        from reccmp.types import EntityType

        from tools.tests.test_comparison import CodeImage

        def image(base, mask=1, extra=False):
            guard = struct.pack("<I", base + 32)
            code = b"\xa1" + guard + b"\x83\xc8" + bytes([mask]) + b"\xa3" + guard + b"\xc3"
            result = CodeImage((code + guard).ljust(36, b"\0"), base)
            result.relocations = {base + 1, base + 9}
            if extra:
                result.relocations.add(base + 14)
            return result

        def prove(name="$S1", **kwargs):
            db = EntityDb()
            with db.batch() as batch:
                batch.set(ImageId.ORIG, 0x1000, type=EntityType.FUNCTION, size=14)
                batch.set(ImageId.RECOMP, 0x2000, type=EntityType.FUNCTION, size=14)
                batch.match(0x1000, 0x2000)
                batch.set(ImageId.RECOMP, 0x2020, type=EntityType.DATA, name=name, size=4)
            comparison = SimpleNamespace(
                _db=db, orig_bin=image(0x1000), recomp_bin=image(0x2000, **kwargs)
            )
            row = {"type": "global", "size": "4", "evidence": "private guard 0x1000: +1/9"}
            with patch("tools.build.crt_matches.zero_static_storage", return_value=True):
                apply_private_guards(comparison, {0x1020: row})
            return db.get(ImageId.RECOMP, 0x2020).orig_addr

        self.assertEqual(prove(), 0x1020)
        self.assertIsNone(prove(name="other"))
        self.assertIsNone(prove(mask=2))
        self.assertIsNone(prove(extra=True))

    def test_private_bit_guard_requires_one_mask_and_a_branch_over_initialization(self):
        from reccmp.types import EntityType

        from tools.tests.test_comparison import CodeImage

        def prove(save=b"", mask=1, skip=10, between=b"\xd9\xee", store=b"\x09\x05", extra=False):
            test = 7 + len(save)
            update = test + 8 + len(between)

            def image(base):
                guard = struct.pack("<I", base + 32)
                code = (
                    b"\xb8" + struct.pack("<I", mask) + save + b"\x84\x05" + guard
                    + b"\x75" + bytes([skip]) + between + store + guard + b"\xdd\xd8\xc3"
                )
                result = CodeImage((code + guard).ljust(36, b"\0"), base)
                result.relocations = {base + test, base + update}
                if extra:
                    result.relocations.add(base + len(code))
                return result

            db = EntityDb()
            with db.batch() as batch:
                for side, base in ((ImageId.ORIG, 0x1000), (ImageId.RECOMP, 0x2000)):
                    batch.set(side, base, type=EntityType.FUNCTION, size=update + 7)
                batch.match(0x1000, 0x2000)
                batch.set(ImageId.RECOMP, 0x2020, type=EntityType.DATA, name="$S1", size=4)
            comparison = SimpleNamespace(_db=db, orig_bin=image(0x1000), recomp_bin=image(0x2000))
            evidence = f"private guard 0x1000: +{test:x}/{update:x}"
            row = {"type": "global", "size": "4", "evidence": evidence}
            with patch("tools.build.crt_matches.zero_static_storage", return_value=True):
                apply_private_guards(comparison, {0x1020: row})
            return db.get(ImageId.RECOMP, 0x2020).orig_addr

        self.assertEqual(prove(), 0x1020)
        self.assertEqual(prove(save=b"\x56"), 0x1020)
        self.assertIsNone(prove(mask=2))
        self.assertIsNone(prove(skip=8))
        self.assertIsNone(prove(between=b"\x31\xc0"))
        self.assertIsNone(prove(store=b"\x09\x0d"))
        self.assertIsNone(prove(extra=True))

    def test_caller_owned_object_requires_two_callers_with_proven_extents(self):
        from reccmp.compare.db import ReccmpMatch
        from reccmp.types import EntityType

        from tools.build.object_match import PeFunctionReader
        from tools.tests.test_comparison import CodeImage

        records = [constructors(("TAB",), base=base) for base in (0x3000, 0x6000)]
        old, new = (side[0].object_address for side in records)

        def caller(obj, target=0):
            return (
                b"\xb8" + struct.pack("<I", obj) + b"\x83\xc0\x01" * 20
                + bytes((0x75, target, 0xc3))
            )

        size = len(caller(old))
        parents = [
            ReccmpMatch(0x1000 + offset, 0x2000 + offset, {
                "type": EntityType.FUNCTION,
                "orig_size": size,
                "recomp_size": size + bool(offset),
            })
            for offset in (0, 0x100)
        ]

        def prove(suffix, target=0, *, count=2):
            left = CodeImage(caller(old).ljust(0x100, b"\0") + caller(old), 0x1000)
            right = CodeImage(
                caller(new).ljust(0x100, b"\0") + caller(new, target) + suffix,
                0x2000,
            )
            left.relocations = {0x1001, 0x1101}
            right.relocations = {0x2001, 0x2101}
            left.read_va, right.read_va = left.read, right.read
            reader = PeFunctionReader(EntityDb(), right, ImageId.RECOMP)
            with (
                patch("tools.build.structural_matches.relocations", lambda image: image.relocations),
                patch("tools.build.crt_matches.relocations", lambda image: image.relocations),
            ):
                return caller_owned_objects(
                    (left, right), records, parents[:count], rebuilt_reader=reader
                )

        self.assertEqual(prove(b"\xcc"), {old: new})
        self.assertEqual(prove(b"\xcc", count=1), {})
        self.assertEqual(prove(b"\xcc", target=1), {})
        self.assertEqual(prove(b"\x40"), {})

    def test_exclusive_caller_rejects_extra_data_and_duplicate_objects(self):
        from dataclasses import replace

        from reccmp.compare.db import ReccmpMatch
        from reccmp.types import EntityType

        from tools.build.object_match import PeFunctionReader
        from tools.tests.test_comparison import CodeImage

        records = [constructors(("TAB",), ("TAB",), base=base) for base in (0x3000, 0x6000)]
        old, new = (side[0].object_address for side in records)

        def prove(*, extra_data=False, second=None, gap=4, member_offset=0):
            images = []
            initialized = []
            for side, base, (first, other) in zip(ImageId, (0x1000, 0x2000), records):
                objects = [first, replace(other, slot=first.slot + gap, string=second or other.string)]
                initialized.append(objects)
                target = objects[0].object_address
                code = b"\x68" + struct.pack("<I", target + (member_offset if side else 0))
                fixups = {base + 1}
                if second:
                    code += b"\x68" + struct.pack("<I", objects[1].object_address)
                    fixups.add(base + 6)
                code += b"\x83\xc0\x01" * 20 + b"\xc3"
                payload = code
                if extra_data and side == ImageId.RECOMP:
                    payload = code.ljust(0x100, b"\0") + struct.pack("<I", target + 16)
                    fixups.add(base + 0x100)
                image = CodeImage(payload, base)
                image.read_va = image.read
                image.relocations = fixups
                images.append(image)
            parent = ReccmpMatch(
                0x1000, 0x2000,
                {"type": EntityType.FUNCTION, "orig_size": len(code), "recomp_size": len(code)},
            )
            reader = PeFunctionReader(EntityDb(), images[1], ImageId.RECOMP)
            with (
                patch("tools.build.structural_matches.relocations", lambda image: image.relocations),
                patch("tools.build.crt_matches.relocations", lambda image: image.relocations),
            ):
                return caller_owned_objects(images, initialized, [parent], rebuilt_reader=reader)

        self.assertEqual(prove(), {old: new})
        self.assertEqual(prove(extra_data=True), {})
        self.assertEqual(prove(second=b"TAB\0"), {})
        self.assertEqual(prove(second=b"ALT\0"), {old: new, old + 0x100: new + 0x100})
        self.assertEqual(prove(second=b"ALT\0", gap=8), {})
        self.assertEqual(prove(second=b"ALT\0", extra_data=True), {})
        self.assertEqual(prove(member_offset=16), {})

    def test_private_string_caller_requires_identical_switch_tail(self):
        from reccmp.compare.db import ReccmpMatch
        from reccmp.types import EntityType

        from tools.build.object_match import PeFunctionReader
        from tools.tests.test_comparison import CodeImage

        records = [constructors(("TAB",), base=base) for base in (0x3000, 0x6000)]
        old, new = (side[0].object_address for side in records)

        def image(base, obj, slots, marked=True):
            code = (
                b"\x68" + struct.pack("<I", obj)
                + b"\x83\xc0\x01" * 13
                + bytes.fromhex("83f801 7713 ff2485")
                + struct.pack("<I", base + 76)
                + bytes.fromhex("b801000000 c3 b802000000 c3 b803000000 c3 cccc")
            )
            result = CodeImage(code + struct.pack("<II", *(base + n for n in slots)), base)
            result.relocations = {base + 1, base + 52, base + 76}
            if marked:
                result.relocations.add(base + 80)
            result.read_va = result.read
            return result

        def prove(slots=(56, 62), marked=True):
            db = EntityDb()
            parent = ReccmpMatch(
                0x1000, 0x2000,
                {"type": EntityType.FUNCTION, "orig_size": 74, "recomp_size": 84},
            )
            left = image(0x1000, old, (56, 62))
            right = image(0x2000, new, slots, marked)
            with (
                patch("tools.build.structural_matches.relocations", lambda i: i.relocations),
                patch("tools.build.crt_matches.relocations", lambda i: i.relocations),
            ):
                return caller_owned_objects(
                    (left, right), records, [parent],
                    original_reader=PeFunctionReader(db, left, ImageId.ORIG),
                    rebuilt_reader=PeFunctionReader(db, right, ImageId.RECOMP),
                )

        self.assertEqual(prove(), {old: new})
        self.assertEqual(prove((62, 56)), {})
        self.assertEqual(prove(marked=False), {})

    def test_native_map_tag_cohort_requires_matching_typed_init_owner(self):
        from reccmp.compare.db import ReccmpMatch
        from reccmp.types import EntityType

        records = [
            constructors(("DATA_FILES", "LONE_AREA"), base=base)
            for base in (0x1000, 0x2000)
        ]
        parent = ReccmpMatch(
            0x3000,
            0x4000,
            {
                "type": EntityType.FUNCTION,
                "symbol": "?Init@GLoneAreaMap@Map@@UAE_NXZ",
                "orig_size": 100,
                "recomp_size": 100,
            },
        )
        shape = [
            SimpleNamespace(
                address=address,
                exact_shape=b"same",
                references={
                    i: {("absolute", 0, 4): entry.object_address}
                    for i, entry in enumerate(record)
                },
            )
            for address, record in zip((0x3000, 0x4000), records)
        ]
        expected = {
            old.object_address: new.object_address
            for old, new in zip(*records)
        }
        for typed, result in (
            (dict.fromkeys(expected.values(), "LoneAreaMap"), expected),
            (dict.fromkeys(expected.values(), "VectorMap"), expected),
            (dict.fromkeys(expected.values(), "RasterMap"), {}),
            ({next(iter(expected.values())): "LoneAreaMap"}, {}),
        ):
            with patch(
                "tools.build.crt_matches.bodies",
                side_effect=([shape[0]], [shape[1]]),
            ):
                self.assertEqual(
                    caller_owned_objects((None, None), records, [parent], typed),
                    result,
                )

    def test_color_initializer_covers_exact_extent_without_alias_conflicts(self):
        from reccmp.compare.db import EntityDb, ReccmpMatch
        from reccmp.types import EntityType, ImageId

        from tools.build.object_match import PeFunctionReader
        from tools.tests.test_comparison import CodeImage

        def image(base, second=4, register=0xB9, final=0xC3):
            body = bytearray()
            for offset in (0, second):
                body.append(register)
                body.extend(struct.pack("<I", base + 0x80 + offset))
                body.append(0xE8)
                body.extend(struct.pack("<i", 0x40 - len(body) - 4))
            body.append(final)
            data = CodeImage(bytes(body).ljust(0x100, b"\0"), base)
            data.relocations = {base + 1, base + 11}
            return data

        db = EntityDb()
        with db.batch() as batch:
            for side, base in zip(ImageId, (0x1000, 0x2000)):
                batch.set(side, base + 0x40, type=EntityType.FUNCTION, size=1)
        db.bulk_match([(0x1040, 0x2040)])
        constructor = db.get(ImageId.ORIG, 0x1040, exact=True)
        procedure = ReccmpMatch(0x1000, 0x2000, {"orig_size": 21, "recomp_size": 21})

        def prove(left=None, right=None):
            readers = (
                PeFunctionReader(db, left or image(0x1000), ImageId.ORIG),
                PeFunctionReader(db, right or image(0x2000), ImageId.RECOMP),
            )
            return color_initializer_references(
                readers, procedure, constructor, 0x1080, 0x2080, 8
            )

        self.assertTrue(prove())
        self.assertFalse(prove(image(0x1000, second=8), image(0x2000, second=8)))
        self.assertFalse(
            prove(image(0x1000, register=0xB8), image(0x2000, register=0xB8))
        )
        self.assertFalse(prove(right=image(0x2000, final=0x90)))
        with db.batch() as batch:
            batch.set(ImageId.ORIG, 0x1090, type=EntityType.DATA, size=4)
            batch.set(ImageId.RECOMP, 0x2084, type=EntityType.DATA, size=4)
            batch.match(0x1090, 0x2084)
        self.assertFalse(prove())

    def test_real_color_initializer_requires_full_width_and_correct_ctor(self):
        from reccmp.compare.db import EntityDb, ReccmpMatch
        from reccmp.types import EntityType, ImageId

        from tools.build.object_match import PeFunctionReader
        from tools.tests.test_comparison import CodeImage

        def image(base, displacement=0x20, tail=b"\xc3"):
            code = (
                bytes.fromhex("d9e8 83ec10 d954240c b9")
                + struct.pack("<I", base + 0x80)
                + bytes.fromhex("d9ee d9542408 d95c2404 d91c24 e8")
                + struct.pack("<i", displacement)
                + tail
            )
            result = CodeImage(code.ljust(0x100, b"\0"), base)
            result.relocations = {base + 10}
            return result

        db = EntityDb()
        with db.batch() as batch:
            for side, base in zip(ImageId, (0x1000, 0x2000)):
                batch.set(side, base + 0x40, type=EntityType.FUNCTION, size=32)
        db.bulk_match([(0x1040, 0x2040)])
        ctor = db.get(ImageId.ORIG, 0x1040, exact=True)
        procedure = ReccmpMatch(0x1000, 0x2000, {"orig_size": 33, "recomp_size": 33})

        def prove(left, right, size=16):
            readers = (
                PeFunctionReader(db, left, ImageId.ORIG),
                PeFunctionReader(db, right, ImageId.RECOMP),
            )
            return color_initializer_references(
                readers, procedure, ctor, 0x1080, 0x2080, size, 16
            )

        self.assertTrue(prove(image(0x1000), image(0x2000)))
        self.assertFalse(prove(image(0x1000), image(0x2000), size=8))
        self.assertFalse(prove(image(0x1000, 0x1F), image(0x2000, 0x1F)))
        self.assertFalse(
            prove(image(0x1000, tail=b"\x90"), image(0x2000, tail=b"\x90"))
        )

    def test_guard_cleanup_requires_same_guard_and_one_clear_per_mask(self):
        from reccmp.analysis.funcinfo import UnwindMapEntry
        from reccmp.compare.db import EntityDb, ReccmpMatch
        from reccmp.types import ImageId

        from tools.build.object_match import PeFunctionReader
        from tools.tests.test_comparison import CodeImage

        guard = 0x1090
        parent = ReccmpMatch(0x1000, 0x2000, {"orig_size": 16})
        actions = [0x1010, 0x1020, 0x1030, 0x1040]
        refs = {offset + addr for addr in actions for offset in (1, 9)}

        def prove(clear=8, extra=False, wrong_guard=False):
            code = bytearray(0x100)
            for addr, bit in zip(actions, (1, 2, 4, clear)):
                fields = struct.pack("<I", guard)
                other = struct.pack("<I", guard + 4) if wrong_guard else fields
                offset = addr - 0x1000
                code[offset : offset + 14] = (
                    b"\xa1"
                    + fields
                    + bytes((0x83, 0xE0, 0xFF ^ bit))
                    + b"\xa3"
                    + other
                    + b"\xc3"
                )
            image = CodeImage(bytes(code))
            image.relocations = refs | ({0x104A} if extra else set())
            reader = PeFunctionReader(EntityDb(), image, ImageId.ORIG)
            topology = [UnwindMapEntry(-1, addr) for addr in [0] * 4 + actions]
            with (
                patch("reccmp.analysis.funcinfo.find_eh_handlers", return_value=()),
                patch(
                    "reccmp.analysis.funcinfo.function_eh_handler",
                    return_value=(None, None, SimpleNamespace(unwinds=topology)),
                ),
            ):
                return color_guard_cleanup(reader, parent, guard)

        self.assertEqual(prove(), refs)
        self.assertIsNone(prove(clear=4))
        self.assertIsNone(prove(extra=True))
        self.assertIsNone(prove(wrong_guard=True))

    def test_buffer_initializer_requires_guard_and_complete_exit_registration(self):
        from reccmp.compare.db import EntityDb, ReccmpMatch
        from reccmp.types import ImageId

        from tools.build.object_match import PeFunctionReader
        from tools.tests.test_comparison import CodeImage

        guard, obj, cleanup = (0x3000, 0x3050, 0x3100)
        prefix = bytes.fromhex("bb01000000 89742434 894c243c 89542440 89442438")
        offset = len(prefix)
        code = (
            b"\x84\x1d" + struct.pack("<I", guard)
            + b"\x75\x38\x09\x1d" + struct.pack("<I", guard)
            + bytes.fromhex("6800040000 b9") + struct.pack("<I", obj)
            + bytes.fromhex("c784248c00000000000000 e800000000 68")
            + struct.pack("<I", cleanup) + bytes.fromhex("e800000000 83c404")
        )
        parent = ReccmpMatch(0x1000, 0x2000, {"orig_size": offset + 72})

        def prove(changes=(), skip=(), bad_mask=False):
            full = bytearray(code.ljust(72, b"\xcc"))
            for place, value in changes:
                full[place] = value
            preamble = prefix[:1] + b"\x02" + prefix[2:] if bad_mask else prefix
            image = CodeImage(preamble + bytes(full))
            image.relocations = {
                0x1000 + offset + i for i in (2, 10, 20, 41) if i not in skip
            }
            reader = PeFunctionReader(EntityDb(), image, ImageId.ORIG)
            return buffer_initializer_operands(reader, parent, offset)

        self.assertEqual(prove(), (guard, obj, cleanup, 0x103D, 0x1047))
        self.assertIsNone(prove(bad_mask=True))
        self.assertIsNone(prove(((7, 48),)))
        self.assertIsNone(prove(((10, 1),)))
        self.assertIsNone(prove(((45, 0xE9),)))
        self.assertIsNone(prove(skip=(41,)))

    def test_native_map_tag_requires_exact_gstring_or_known_stale_type(self):
        record = constructors(("NUM_ROWS",))[0]
        name = "Map::RasterMapXmlTags::`dynamic initializer for 'NUM_ROWS''"
        node = SimpleNamespace(
            name=lambda: "NUM_ROWS", estimated_size=28, section_contribution=None
        )
        debug = SimpleNamespace(is_global=False, name="NUM_ROWS", type=NATIVE_MAP_TAG_TYPE)
        types = {NATIVE_MAP_TAG_TYPE: {"type": "LF_MFUNCTION"}}
        self.assertTrue(verified_native_map_tag(record, name, node, [debug], types))
        self.assertFalse(
            verified_native_map_tag(record, name.replace("NUM_ROWS", "NUM_COLS"), node, [debug], types)
        )
        self.assertFalse(
            verified_native_map_tag(record, name.replace("RasterMap", "Invented"), node, [debug], types)
        )
        valid_type = {NATIVE_MAP_TAG_TYPE: {"type": "LF_CLASS"}}
        self.assertFalse(verified_native_map_tag(record, name, node, [debug], valid_type))
        local = SimpleNamespace(is_global=False, name="NUM_ROWS", type=123)
        typed = {123: {"type": "LF_CLASS", "name": "Hector::GString", "size": 28}}
        self.assertTrue(verified_native_map_tag(record, name, node, [local], typed))
        self.assertFalse(verified_native_map_tag(record, name, node, [local, debug], typed))
        for change in ({"size": 24}, {"name": "Other::GString"}, {"type": "LF_POINTER"}):
            self.assertFalse(
                verified_native_map_tag(record, name, node, [local], {123: typed[123] | change})
            )
        node.estimated_size = 4
        self.assertFalse(verified_native_map_tag(record, name, node, [debug], types))

    def test_singleton_guard_must_read_and_write_the_same_relocated_dword(self):
        address, guard, cleanup, constructor, atexit = (
            0x1000,
            0x2000,
            0x3000,
            0x4000,
            0x5000,
        )
        body = bytearray(98)
        body[0x20:0x27] = b"\xb8\x01\0\0\0\x84\x05"
        body[0x2B:0x2F] = b"\x75\x20\x09\x05"
        body[0x3B], body[0x40], body[0x45] = 0xE8, 0x68, 0xE8
        for offset, value in ((0x27, guard), (0x2F, guard), (0x41, cleanup)):
            struct.pack_into("<I", body, offset, value)
        for offset, target in ((0x3C, constructor), (0x46, atexit)):
            struct.pack_into("<i", body, offset, target - address - offset - 4)
        offsets = (0x27, 0x2F, 0x41)
        reader = SimpleNamespace(
            pe=SimpleNamespace(read_va=lambda _, size: bytes(body[:size])),
            fixups={address + offset for offset in offsets},
        )
        self.assertEqual(
            singleton_operands(reader, address, len(body), offsets, inlined=False),
            (guard, cleanup, constructor, atexit),
        )
        self.assertEqual(singleton_owner_offsets(reader, address, len(body)), offsets)
        # A different prologue moves every operand without changing its identity.
        shifted = bytes(7) + bytes(body)
        shifted_reader = SimpleNamespace(
            pe=SimpleNamespace(read_va=lambda _, size: shifted[:size]),
            fixups={address + offset + 7 for offset in offsets},
        )
        self.assertEqual(
            singleton_owner_offsets(shifted_reader, address, len(shifted)),
            tuple(offset + 7 for offset in offsets),
        )
        body.extend(bytes(0x200))
        body[0x2C] = 0xF0
        self.assertIsNone(
            singleton_operands(reader, address, len(body), offsets, inlined=False)
        )
        self.assertIsNone(singleton_owner_offsets(reader, address, len(body)))
        body[0x2C] = 0x20
        struct.pack_into("<I", body, 0x2F, guard + 4)
        self.assertIsNone(
            singleton_operands(reader, address, len(body), offsets, inlined=False)
        )

    def test_singleton_teardown_requires_the_same_object_and_a_terminal_jump(self):
        from tools.tests.test_comparison import CodeImage

        obj, target = 0x2000, 0x3000

        def target_of(body, fixups=(), expected=obj):
            reader = SimpleNamespace(
                pe=CodeImage(body),
                fixups_in=lambda start, stop: [a for a in fixups if start <= a < stop],
            )
            return singleton_destructor(reader, 0x1000, len(body), expected)

        jump = b"\xe9" + struct.pack("<i", target - 0x1005)
        self.assertEqual(target_of(jump), target)
        member = b"\xb9" + struct.pack("<I", obj) + b"\xe9" + struct.pack("<i", target - 0x100A)
        self.assertEqual(target_of(member, [0x1001]), target)
        self.assertIsNone(target_of(member))
        self.assertIsNone(target_of(member, [0x1001], obj + 4))
        self.assertIsNone(target_of(member[:5] + b"\xe8" + member[6:], [0x1001]))
        self.assertIsNone(target_of(jump, [0x1001]))

    def test_inlined_singleton_guard_requires_the_complete_owner_and_teardown(self):
        from reccmp.types import EntityType

        from tools.build.object_match import PeFunctionReader
        from tools.tests.test_comparison import CodeImage

        scope = "Example::Get"
        label = "instance"
        original, rebuilt = 0x1000, 0x2000
        destructor, atexit, obj, obj_size = 0x50, 0x80, 0x100, 16
        guard = obj + obj_size

        def image(base, change):
            def absolute(offset):
                return struct.pack("<I", base + offset)

            body = bytearray(b"\xb8\x01\0\0\0\x84\x05" + absolute(guard))
            body += b"\x75\0\x09\x05"
            body += absolute(guard + (4 if change == "guard write" else 0))
            body += b"\xa3" + absolute(obj)
            body += b"\x68" + absolute(destructor)
            if change == "clobbered argument":
                body += b"\x89\x04\x24\x90\x90"
            else:
                body += b"\xa3" + absolute(obj + 4)
            call_end = len(body) + 5
            target = atexit + (4 if change == "atexit" else 0)
            body += b"\xe8" + struct.pack("<i", target - call_end)
            body += b"\x83\xc4" + bytes([8 if change == "owner code" else 4])
            result = len(body)
            body[12] = result - 13
            body += b"\xb8" + absolute(obj + (4 if change == "result" else 0)) + b"\xc3"
            cleanup = b"\xa1" + absolute(obj)
            cleanup += b"\x83\xc0" + bytes([2 if change == "cleanup code" else 1]) + b"\xc3"
            data = body.ljust(destructor, b"\0") + cleanup
            data = data.ljust(atexit, b"\0") + b"\xc3"
            data = data.ljust(obj, b"\0") + bytes(obj_size + 4)
            code = CodeImage(data, base)
            code.section.raw_size = obj
            data_section = SimpleNamespace(
                virtual_address=obj,
                virtual_size=obj_size + 4,
                raw_size=0,
                characteristics=0xC0000000,
            )
            code.section_for_rva = lambda rva: code.section if rva < obj else data_section
            code.relocations = {
                base + offset
                for offset in (7, 15, 20, 25, 30, result + 1, destructor + 1)
            }
            if change == "clobbered argument":
                code.relocations.remove(base + 30)
            if change == "initialized storage":
                data[obj] = 1
            if change == "extra guard use":
                data[0xC0:0xC4] = absolute(guard + 1)
                code.relocations.add(base + 0xC0)
            return code, len(body), len(cleanup)

        def prove(change=None):
            common = change if change == "clobbered argument" else None
            left, owner_size, cleanup_size = image(original, common)
            right, _, _ = image(rebuilt, change)
            db = EntityDb()
            with db.batch() as batch:
                for offset, size, kind, name, symbol in (
                    (0, owner_size, EntityType.FUNCTION, scope, ""),
                    (
                        destructor,
                        cleanup_size,
                        EntityType.FUNCTION,
                        f"`{scope}'::`2'::`dynamic atexit destructor for '{label}''",
                        "",
                    ),
                    (atexit, 1, EntityType.FUNCTION, "atexit", "_atexit"),
                    (
                        obj,
                        obj_size + (4 if change == "object extent" else 0),
                        EntityType.DATA,
                        label,
                        f"{label}___{scope if change != 'object scope' else 'Other::Get'}",
                    ),
                ):
                    for side, base in zip(ImageId, (original, rebuilt)):
                        batch.set(
                            side, base + offset, type=kind, size=size,
                            name=name, symbol=symbol,
                        )
                    batch.match(original + offset, rebuilt + offset)
                batch.set(
                    ImageId.RECOMP, rebuilt + guard,
                    type=EntityType.DATA, size=4, name="$S20",
                )
            readers = tuple(
                PeFunctionReader(db, code, side)
                for side, code in zip(ImageId, (left, right))
            )
            return inlined_singleton_guard(
                readers, db.get(ImageId.ORIG, original, exact=True), original + guard, "$S20"
            )

        self.assertEqual(prove().recomp_addr, rebuilt + guard)
        for change in (
            "object scope", "object extent", "initialized storage", "result",
            "guard write", "extra guard use", "atexit", "clobbered argument",
            "owner code", "cleanup code",
        ):
            with self.subTest(change=change):
                self.assertIsNone(prove(change))

    def test_same_literal_follows_its_unique_group_after_reordering(self):
        first = ("first", "duplicate", "end first")
        second = ("second", "duplicate", "end second")
        left = constructors(first, second)
        right = constructors(second, first, base=0x8000)
        pairs = dict(unique_pairs(left, right, {}))
        self.assertEqual(pairs[left[1]], right[4])
        self.assertEqual(pairs[left[4]], right[1])

    def test_duplicate_groups_require_an_independently_paired_owner(self):
        group = ("start", "duplicate", "end")
        left = constructors(group, group)
        right = constructors(group, group, base=0x8000)
        self.assertEqual(list(unique_pairs(left, right, {})), [])
        anchor = {left[1].object_address: right[4].object_address}
        self.assertEqual(list(unique_pairs(left, right, anchor)), [(left[1], right[4])])


if __name__ == "__main__":
    unittest.main()
