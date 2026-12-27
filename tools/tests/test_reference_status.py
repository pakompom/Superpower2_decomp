"""Reference-status checks against the real reccmp normalization pipeline."""

import os
import struct
import sys
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "vendor/reccmp"))

from reccmp.compare.db import EntityDb, ReccmpEntity, ReccmpMatch
from reccmp.compare.ingest import load_cvdump
from reccmp.compare.match_msvc import match_symbols
from reccmp.cvdump import native
from reccmp.cvdump.analysis import CvdumpAnalysis, CvdumpNode
from reccmp.cvdump.parser import CvdumpParser, PublicsEntry
from reccmp.cvdump.symbols import SymbolsEntry
from reccmp.cvdump.types import CvdumpIntegrityError, CvdumpTypesParser
from reccmp.formats.exceptions import InvalidVirtualReadError
from reccmp.formats.image import ImageRegion, ImageSectionFlags
from reccmp.formats.pe import PEImage
from reccmp.types import EntityType, ImageId

from tools.build.bootstrap_matches import (
    PairOverlay,
    exception_code_extent,
    mapped_eh_wrappers,
)
from tools.build.compare_functions import resolve
from tools.build.object_match import (
    PAIR_ASSIGNMENT,
    REFUSAL_SYNC,
    SEND_PLAN,
    PeFunctionReader,
    bind_verified_call_alias,
    verified_pair_assignment_aliases,
)
from tools.build.target_map import (
    NamedExport,
    Vtable,
    folded_rtti_methods,
    source_export_candidates,
    source_export_rows,
)
from tools.tests.test_comparison import CodeImage


class ReferenceStatusTests(unittest.TestCase):
    def test_named_exports_use_independent_tables_and_sparse_ordinals(self):
        base = 0x10000000
        sections = {
            0x1000: struct.pack(
                "<2L2H7L", 0, 0, 0, 0, 0, 400, 4, 2, 0x1080, 0x1040, 0x1060
            ),
            0x1040: struct.pack("<2L", 0x10A0, 0x10A6),
            0x1060: struct.pack("<2H", 3, 1),
            0x1080: struct.pack("<4L", 0, 0x2400, 0x2500, 0x2630),
        }

        def read(address, size):
            result = sections[address - base]
            self.assertEqual(len(result), size)
            return result

        image = SimpleNamespace(
            imagebase=base,
            get_data_directory_region=lambda _: SimpleNamespace(
                virtual_address=base + 0x1000
            ),
            read=read,
            read_string={base + 0x10A0: b"Alpha", base + 0x10A6: b"Zulu"}.__getitem__,
        )
        self.assertEqual(
            PEImage.exports.func(image),
            [(base + 0x2630, b"Alpha"), (base + 0x2400, b"Zulu")],
        )
        sections[0x1060] = struct.pack("<2H", 3, 4)
        with self.assertRaises(InvalidVirtualReadError):
            PEImage.exports.func(image)
        sections[0x1000] = struct.pack(
            "<2L2H7L", 0, 0, 0, 0, 0, 400, 4, 0, 0x1080, 0, 0
        )
        self.assertEqual(PEImage.exports.func(image), [])

    def test_source_exports_use_stock_ordinals_and_skip_non_source_candidates(self):
        base = 0x10000000
        data = bytearray(0x3000)
        names = ["Foo", "FooAlias", "Library", "Thunk", "Forwarder", "Hole", "Imported"]
        slots = [2, 6, 1, 4, 9, 3, 5]
        struct.pack_into(
            "<IIHHIIIIIII",
            data,
            0x1000,
            0,
            0,
            0,
            0,
            0,
            400,
            10,
            len(names),
            0x1080,
            0x1040,
            0x1060,
        )
        struct.pack_into("<7H", data, 0x1060, *slots)
        for index, (name, slot, rva) in enumerate(
            zip(names, slots, (0x2400, 0x2400, 0x2500, 0x2600, 0x10F0, 0, 0x2700))
        ):
            name_rva = 0x1100 + index * 16
            struct.pack_into("<I", data, 0x1040 + index * 4, name_rva)
            struct.pack_into("<I", data, 0x1080 + slot * 4, rva)
            data[name_rva : name_rva + len(name)] = name.encode("ascii")
        data[0x2600:0x2606] = b"\xff\x25" + struct.pack("<I", base + 0x1800)
        image = CodeImage(data, base)
        image.data_directory = {0: (0x1000, 0x200), 12: (0x1800, 8)}.__getitem__
        image.c_string = lambda rva: data[rva : data.index(0, rva)].decode("ascii")
        categories = {base + rva: "game" for rva in (0x2400, 0x2600, 0x2700, 0x10F0)}
        categories[base + 0x2500] = "library"
        candidates = source_export_candidates(
            image,
            {
                "_Foo",
                "_FooAlias",
                "_Library",
                "_Thunk",
                "_Forwarder",
                "_Hole",
                "__imp__Imported",
            },
            categories,
            {address: 6 for address in categories},
        )
        self.assertEqual(
            candidates,
            [
                (NamedExport("Foo", base + 0x2400, 402), "_Foo", 6),
                (NamedExport("FooAlias", base + 0x2400, 406), "_FooAlias", 6),
            ],
        )
        rows = list(source_export_rows(candidates, {}))
        self.assertEqual(
            [(row["address"], row["symbol"]) for row in rows], [("0x10002400", "_Foo")]
        )
        self.assertEqual(list(source_export_rows(candidates, {base + 0x2400: {}})), [])

    def test_overlay_iterates_only_current_matches(self):
        db = EntityDb()
        db.bulk_match([(0x1000, 0x2000), (0x1010, 0x2010), (0x1020, 0x2020)])
        overlay = PairOverlay(db, [ReccmpMatch(0x1000, 0x2010, {})])
        self.assertEqual(
            {(item.orig_addr, item.recomp_addr) for item in overlay.get_matches()},
            {(0x1000, 0x2010), (0x1020, 0x2020)},
        )

    def test_folded_rtti_method_compares_distinct_original_extent_without_rebinding(
        self,
    ):
        owner = ".?AVGLoadGame@Event@SP2@@"
        proper = "?Serialize@GLoadGame@Event@SP2@@UBE_NAAVGIBuffer@Hector@@@Z"
        sibling_owner = ".?AVGSaveGame@Event@SP2@@"
        sibling = "?Serialize@GSaveGame@Event@SP2@@UBE_NAAVGIBuffer@Hector@@@Z"

        def verify(
            *,
            added_range="",
            slot=0,
            same_bytes=True,
            collision=False,
            symbol=proper,
            col=True,
            fold=True,
            split=False,
            inherited=False,
            shared=False,
            mapped_table=True,
        ):
            db = EntityDb()
            with db.batch() as batch:
                batch.set(ImageId.ORIG, 0x1000, type=EntityType.FUNCTION, size=3)
                batch.set(
                    ImageId.RECOMP,
                    0x2000,
                    type=EntityType.FUNCTION,
                    size=3,
                    symbols=[sibling] if split else [symbol, sibling] if fold else [symbol],
                )
                batch.match(0x1000, 0x2000)
                if shared and mapped_table:
                    batch.set(ImageId.ORIG, 0x1030, type=EntityType.VTABLE)
                    batch.set(ImageId.RECOMP, 0x2030, type=EntityType.VTABLE)
                    batch.match(0x1030, 0x2030)
                if collision or split:
                    batch.set(
                        ImageId.RECOMP,
                        0x2010,
                        type=EntityType.FUNCTION,
                        size=3,
                        symbols=[symbol],
                    )
            data = b"\x8b\x01\xc3"
            original = CodeImage(
                data.ljust(0x10, b"\xcc")
                + (data if same_bytes else b"\x8b\x02\xc3")
                + bytes(0x40)
            )
            rebuilt = CodeImage(data.ljust(0x10, b"\xcc") + data + bytes(0x40), 0x2000)
            original.relocations = {0x1030, 0x1034, 0x1038}
            if col:
                original.relocations.add(0x102C)
            rebuilt.relocations = {0x2030, 0x202C, 0x2034, 0x2038}
            readers = (
                PeFunctionReader(db, original, ImageId.ORIG),
                PeFunctionReader(db, rebuilt, ImageId.RECOMP),
            )
            comparison = SimpleNamespace(
                _db=db,
                cvdump_analysis=SimpleNamespace(
                    nodes=[
                        SimpleNamespace(
                            node_type=EntityType.FUNCTION, addr=address, confirmed_size=4 if shared else 3
                        )
                        for address in ((0x2000, 0x2010) if split else (0x2000,))
                    ]
                ),
            )
            rows = {
                0x1000: {
                    "type": "function",
                    "symbol": sibling,
                    "name": "GSaveGame::Serialize",
                    "size": "3",
                    "evidence": f"RTTI {sibling_owner} base+0x0 slot 0",
                },
                0x1010: {
                    "type": "function",
                    "name": "",
                    "symbol": "",
                    "size": "3",
                    "evidence": f"RTTI {owner} base+0x0 slot {slot}; folded PDB method {symbol}",
                },
            }
            original_table = {
                (owner, 0): [Vtable(0x1030, (0x1010,))],
                (sibling_owner, 0): [Vtable(0x1038, (0x1000,))],
            }
            rebuilt_table = {
                (owner, 0): [Vtable(0x2030, (0x2010 if split else 0x2000,))],
                (sibling_owner, 0): [Vtable(0x2038, (0x2000,))],
            }
            if inherited:
                rows[0x1010]["evidence"] = f"RTTI {owner} base+0x0 slot {slot}; folded virtual entry"
            if shared:
                rows[0x1030] = {"type": "vtable"}
                rows[0x1010]["evidence"] = (
                    f"RTTI {owner} base+0x0 slot {slot}; shared PDB method {symbol}; native COFF vtable slot"
                )
            with tempfile.TemporaryDirectory() as directory:
                inventory = Path(directory) / "inventory.csv"
                inventory.write_text(
                    "address,category,ranges\n0x1000,game,0x1000-0x1003\n"
                    f"0x1010,game,0x1010-0x1013{added_range}\n"
                )
                with patch(
                    "tools.build.target_map.rtti_vtables",
                    side_effect=[original_table, rebuilt_table],
                ):
                    matched = folded_rtti_methods(comparison, rows, inventory, readers)
            self.assertEqual(db.get(ImageId.RECOMP, 0x2000).orig_addr, 0x1000)
            return matched

        self.assertEqual(verify()[0x1010].recomp_addr, 0x2000)
        self.assertEqual(verify(split=True)[0x1010].recomp_addr, 0x2010)
        self.assertEqual(verify(inherited=True, fold=False)[0x1010].recomp_addr, 0x2000)
        self.assertEqual(verify(inherited=True, same_bytes=False), {})
        self.assertEqual(verify(inherited=True, split=True), {})
        self.assertEqual(verify(shared=True, same_bytes=False)[0x1010].get("recomp_size"), 4)
        self.assertEqual(verify(shared=True, mapped_table=False), {})
        self.assertEqual(verify(shared=True, split=True), {})
        self.assertEqual(verify(shared=True, fold=False), {})
        self.assertEqual(verify(added_range=" 0x1020-0x1024"), {})
        self.assertEqual(verify(slot=1), {})
        self.assertEqual(verify(same_bytes=False), {})
        self.assertEqual(verify(collision=True), {})
        self.assertEqual(verify(col=False), {})
        self.assertEqual(verify(fold=False), {})
        self.assertEqual(
            verify(symbol="?Serialize@Other@@UBE_NAAVGLoadGame@Event@SP2@@@Z"),
            {},
        )

    def test_stock_pair_assignment_needs_exact_callees_and_typed_witnesses(self):
        canonical = PAIR_ASSIGNMENT.format(second="I")
        alternate = PAIR_ASSIGNMENT.format(second="W4Enum@ETreatyRefusal@SP2@@")
        caller, assignment, plan, setter = 0x1000, 0x1040, 0x1080, 0x10C0
        plan_call, rebuilt_assignment, rebuilt_enum = plan + 18, 0x2040, 0x2080
        abi = bytes.fromhex("558b6c24083bdd0f840e0000008b4d00568b75048bd62bd1c1fa03")
        body = abi + b"\x40\xc2\x04\x00"

        def call(site, target):
            return b"\xe8" + struct.pack("<i", target - site - 5)

        def prove(
            *, setter_target=assignment, alt_body=body, collision=False, member=0x50
        ):
            original, rebuilt = bytearray(0x100), bytearray(0x100)
            receiver = bytes.fromhex("8b5c24548d54243883c35052")
            original[:17] = receiver + call(caller + 12, assignment)
            rebuilt[:17] = (
                receiver[:10]
                + bytes((member,))
                + receiver[-1:]
                + call(0x2000 + 12, rebuilt_enum)
            )
            original[0x40 : 0x40 + len(body)] = body
            original[0x80:0x97] = bytes.fromhex(
                "8d44243c508d5f34c7475400000000895730"
            ) + call(plan_call, assignment)
            original[0xC0:0xCC] = (
                bytes.fromhex("53508d5920")
                + call(setter + 5, setter_target)
                + b"\x5b\xc3"
            )
            rebuilt[0x40 : 0x40 + len(body)] = body
            rebuilt[0x80 : 0x80 + len(alt_body)] = alt_body
            db = EntityDb()
            with db.batch() as batch:
                for side, entry in zip(ImageId, (assignment, rebuilt_assignment)):
                    batch.set(side, entry, type=EntityType.FUNCTION, size=len(body))
                batch.match(assignment, rebuilt_assignment)
                for side, entry in zip(ImageId, (caller, 0x2000)):
                    batch.set(side, entry, type=EntityType.FUNCTION, size=17)
                batch.match(caller, 0x2000)
                batch.set(ImageId.ORIG, plan, type=EntityType.FUNCTION, size=24)
                batch.set(
                    ImageId.RECOMP,
                    rebuilt_enum,
                    type=EntityType.FUNCTION,
                    size=len(alt_body),
                    symbols=[alternate],
                )
                if collision:
                    batch.set(
                        ImageId.RECOMP,
                        0x20C0,
                        type=EntityType.FUNCTION,
                        size=len(body),
                        symbols=[alternate],
                    )
            readers = (
                PeFunctionReader(db, CodeImage(bytes(original)), ImageId.ORIG),
                PeFunctionReader(db, CodeImage(bytes(rebuilt), 0x2000), ImageId.RECOMP),
            )
            rows = {
                caller: {"type": "function", "symbol": REFUSAL_SYNC, "evidence": ""},
                assignment: {
                    "type": "function",
                    "symbol": canonical,
                    "evidence": f"Proof; stock pair assignment fold at {caller:#x}+0xd"
                    f" witnessed by {plan_call:#x} and {setter:#x}",
                },
                plan: {"type": "function", "symbol": SEND_PLAN, "evidence": ""},
            }
            return verified_pair_assignment_aliases(rows, readers)

        self.assertEqual(prove(), {caller: (13, assignment, rebuilt_enum)})
        self.assertEqual(prove(setter_target=assignment + 1), {})
        self.assertEqual(prove(alt_body=abi + b"\x40\xc2\x08\x00"), {})
        self.assertEqual(prove(alt_body=abi + b"\x48\xc2\x04\x00"), {})
        self.assertEqual(prove(alt_body=abi + b"\x40\x40\xc2\x04\x00"), {})
        self.assertEqual(prove(collision=True), {})
        self.assertEqual(prove(member=0x34), {})

    def test_folded_call_alias_keeps_all_other_code_and_references_exact(self):
        db = EntityDb()
        with db.batch() as batch:
            for side, address in zip(ImageId, (0x1040, 0x2040)):
                batch.set(side, address, type=EntityType.FUNCTION, size=4)
            batch.match(0x1040, 0x2040)
            batch.set(ImageId.RECOMP, 0x2080, type=EntityType.FUNCTION, size=4)
        match = ReccmpMatch(0x1000, 0x2000, {"orig_size": 6, "recomp_size": 6})

        def check(alias, opcode=b"\xc3"):
            def make_reader(side, base, target, end):
                code = b"\xe8" + struct.pack("<i", target - base - 5) + end
                return PeFunctionReader(
                    db, CodeImage(code.ljust(0x100, b"\0"), base), side
                )

            readers = (
                make_reader(ImageId.ORIG, 0x1000, 0x1040, b"\xc3"),
                make_reader(ImageId.RECOMP, 0x2000, 0x2080, opcode),
            )
            left, right = (reader.read(match) for reader in readers)
            self.assertFalse(left.is_exact(right))
            return left.is_exact(
                bind_verified_call_alias(readers, match, left, right, alias)
            )

        self.assertTrue(check((1, 0x1040, 0x2080)))
        self.assertFalse(check((2, 0x1040, 0x2080)))
        self.assertFalse(check((1, 0x1040, 0x2084)))
        self.assertFalse(check((1, 0x1040, 0x2080), opcode=b"\x90"))

    def test_eh_wrapper_boundary_requires_relocated_parent_operand(self):
        db = EntityDb()
        owner = "?New@GEvent@@SAXXZ"
        handler = "__ehhandler$" + owner
        with db.batch() as batch:
            for side, base in zip(ImageId, (0x1000, 0x2000)):
                batch.set(
                    side, base, type=EntityType.FUNCTION, size=8, symbol=owner
                )
                for offset in (0x20, 0x40):
                    batch.set(
                        side, base + offset, type=EntityType.LABEL, symbol=handler
                    )
                batch.set(
                    side,
                    base + 0x60,
                    type=EntityType.FUNCTION,
                    symbol="@__security_check_cookie@4",
                )
                batch.set(
                    side,
                    base + 0x70,
                    type=EntityType.IMPORT_THUNK,
                    symbol="___CxxFrameHandler3",
                )
        db.bulk_match(
            [
                (address, address + 0x1000)
                for address in (0x1000, 0x1020, 0x1040, 0x1060, 0x1070)
            ]
        )

        def wrappers(relocate, operand=0x1020, cookie=0x1060, funcinfo_fixup=True):
            code = b"\x6a\xff\x68" + struct.pack("<I", operand) + b"\xc3"
            metadata = SimpleNamespace(addr=0x1090)

            def wrapper(start):
                return (
                    b"\x8b\x54\x24\x08\x8d\x42\xf4\x8b\x4a\xf0\x33\xc8\xe8"
                    + struct.pack("<i", cookie - (start + 17))
                    + b"\xb8"
                    + struct.pack("<I", metadata.addr)
                    + b"\xe9"
                    + struct.pack("<i", 0x1070 - (start + 27))
                )

            image = CodeImage(
                code.ljust(0x20, b"\xcc")
                + wrapper(0x1020).ljust(0x20, b"\xcc")
                + wrapper(0x1040)
            )
            if relocate:
                image.relocations.add(0x1003)
            if funcinfo_fixup:
                image.relocations.update((0x1032, 0x1052))
            reader = PeFunctionReader(PairOverlay(db, []), image, ImageId.ORIG)
            return mapped_eh_wrappers(reader, {0x1031: metadata, 0x1051: metadata})

        self.assertEqual(wrappers(True), {0x1020})
        self.assertEqual(wrappers(False), set())
        self.assertEqual(wrappers(True, operand=0x1031), set())
        self.assertEqual(wrappers(True, cookie=0x1070), set())
        self.assertEqual(wrappers(True, funcinfo_fixup=False), set())

    def test_eh_extent_keeps_embedded_terminal_import_jump(self):
        db = EntityDb()
        with db.batch() as batch:
            for side, base in zip(ImageId, (0x1000, 0x2000)):
                batch.set(side, base + 3, type=EntityType.IMPORT_THUNK)
                for offset in (0x20, 0x24):
                    batch.set(side, base + offset, type=EntityType.IMPORT, size=4)
        db.bulk_match([(0x1020, 0x2020), (0x1024, 0x2024)])

        def reader(side, jump=b"\xff\x25", target=0x20):
            base = (int(side) + 1) * 0x1000
            image = CodeImage(
                (b"\x8b\x4d\x04" + jump + struct.pack("<I", base + target)).ljust(
                    64, b"\xcc"
                ),
                base,
            )
            image.relocations = {base + 5}
            return PeFunctionReader(db, image, side)

        original = reader(ImageId.ORIG)
        rebuilt = reader(ImageId.RECOMP)
        different_import = reader(ImageId.RECOMP, target=0x24)
        match = ReccmpMatch(0x1000, 0x2000, {"orig_size": 9, "recomp_size": 9})
        for image in (original, rebuilt, different_import):
            base = image.pe.image_base
            self.assertEqual(
                exception_code_extent(
                    image, base, [base + 3, base + 9], {base, base + 9}
                ),
                9,
            )
        self.assertTrue(original.read(match).is_exact(rebuilt.read(match)))
        self.assertFalse(original.read(match).is_exact(different_import.read(match)))
        self.assertEqual(
            exception_code_extent(original, 0x1000, [0x1003, 0x1009], {0x1003, 0x1009}),
            0,
        )
        self.assertEqual(
            exception_code_extent(
                original, 0x1000, [0x1003, 0x1008, 0x1009], {0x1008, 0x1009}
            ),
            0,
        )
        self.assertEqual(
            exception_code_extent(
                reader(ImageId.ORIG, jump=b"\xff\x15"),
                0x1000,
                [0x1003, 0x1009],
                {0x1009},
            ),
            0,
        )

    def test_function_selector_prefers_original_pair_over_native_duplicate(self):
        paired = ReccmpEntity(0x1000, 0x2000, {"name": "Class::Getter"})
        duplicate = ReccmpEntity(None, 0x3000, {"name": "Class::Getter"})
        self.assertEqual(resolve(["Class::Getter"], [duplicate, paired]), [paired])

    def test_native_fallback_used_only_when_recovered_body_was_inlined(self):
        for recovered_present in (False, True):
            db = EntityDb()
            nodes = []
            symbols = [(0, "__sp2_native_?getter@@")]
            if recovered_present:
                symbols.append((16, "?getter@@"))
            for offset, symbol in symbols:
                node = CvdumpNode(
                    section=1, offset=offset, confirmed_size=1, estimated_size=1
                )
                node.set_decorated(symbol)
                node.node_type = EntityType.FUNCTION
                nodes.append(node)
            image = SimpleNamespace(
                is_valid_section=lambda section: section == 1,
                get_abs_addr=lambda section, offset: 0x2000 + offset,
                get_const_regions=lambda: (),
                get_code_regions=lambda: (),
            )
            load_cvdump(SimpleNamespace(nodes=nodes), db, image)
            with db.batch() as batch:
                batch.set(
                    ImageId.ORIG,
                    0x1000,
                    type=EntityType.FUNCTION,
                    symbol="?getter@@",
                    size=1,
                )
            match_symbols(db, truncate=False)
            self.assertEqual(
                db.get(ImageId.ORIG, 0x1000, exact=True).recomp_addr,
                0x2010 if recovered_present else 0x2000,
            )

    def test_throw_metadata_is_not_a_stdcall_function(self):
        node = CvdumpNode(section=1, offset=0)
        node.set_decorated("__TI2?AVbad_alloc@std@@")
        self.assertNotEqual(node.node_type, EntityType.FUNCTION)
        node.set_decorated("_function@8")
        self.assertEqual(node.node_type, EntityType.FUNCTION)

    def test_icf_public_alias_can_resolve_frozen_symbol(self):
        db = EntityDb()
        with db.batch() as batch:
            batch.set(
                ImageId.ORIG, 0x1000, type=EntityType.FUNCTION, symbol="chosen_alias"
            )
            batch.set(
                ImageId.RECOMP,
                0x2000,
                type=EntityType.FUNCTION,
                symbol="other_alias",
                symbols=["chosen_alias", "other_alias"],
            )
        match_symbols(db, truncate=False)
        self.assertEqual(db.get(ImageId.ORIG, 0x1000, exact=True).recomp_addr, 0x2000)


class NativePdbCacheTests(unittest.TestCase):
    def test_cache_budget_only_evicts_older_derived_indices(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            entries = [root / f"{i:064x}-symbols.json.gz" for i in range(3)]
            for i, path in enumerate(entries):
                path.write_bytes(b"index")
                os.utime(path, ns=(i, i))
            unrelated = root / "report.json"
            unrelated.write_text("{}")
            native.trim_native_cache(root, keep=entries[0], limit=10)
            self.assertTrue(entries[0].exists())
            self.assertFalse(entries[1].exists())
            self.assertTrue(entries[2].exists())
            self.assertTrue(unrelated.exists())

    def test_reuses_results_and_invalidates_changed_inputs(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            pdb, tool = root / "game.pdb", root / "reader"
            pdb.write_bytes(b"pdb")
            tool.write_bytes(b"tool")
            environment = {
                native.NATIVE_TOOL_ENV: str(tool),
                native.CACHE_DIR_ENV: str(root / "cache"),
            }
            with (
                patch.dict(os.environ, environment),
                patch.object(
                    native.subprocess, "check_output", return_value=b'{"functions": []}'
                ) as extract,
            ):
                cache = native._cache_path(pdb, tool, False)
                cache.parent.mkdir()
                legacy = cache.with_suffix("")
                legacy.write_text('{"functions": [{"name": "old"}]}')
                self.assertEqual(
                    native._load_index(pdb, False), {"functions": [{"name": "old"}]}
                )
                self.assertFalse(legacy.exists())
                self.assertEqual(cache.read_bytes()[:2], b"\x1f\x8b")
                extract.assert_not_called()
                cache.unlink()
                native._load_index(pdb, False)
                native._load_index(pdb, False)
                self.assertEqual(extract.call_count, 1)
                for path, expected in ((pdb, 2), (tool, 3)):
                    stamp = path.stat().st_mtime_ns + 1_000_000
                    os.utime(path, ns=(stamp, stamp))
                    native._load_index(pdb, False)
                    self.assertEqual(extract.call_count, expected)
                native._cache_path(pdb, tool, False).write_text("{")
                self.assertEqual(native._load_index(pdb, False), {"functions": []})
                self.assertEqual(extract.call_count, 4)


class NativePdbPointerTests(unittest.TestCase):
    @staticmethod
    def type_info(mode, **attributes):
        key, record = native._decode_type(
            {"id": 0x1000, "type": "LF_POINTER", "pointer_type": mode, **attributes}
        )
        types = CvdumpTypesParser()
        types.keys[key] = record
        return types, key

    def test_pointer_layout_preserves_codeview_storage(self):
        cases = (
            ("Pointer", {"size": 4, "pointer_width": 4}, 4, [(0, True)]),
            ("Pointer", {"size": 8, "pointer_width": 8}, 8, [(0, True)]),
            (
                "Pointer to member",
                {"size": 12},
                12,
                [(0, False), (4, False), (8, False)],
            ),
            (
                "Pointer to member function",
                {"size": 16, "pointer_width": 4},
                16,
                [(0, True), (4, False), (8, False), (12, False)],
            ),
        )
        for mode, attributes, size, scalars in cases:
            with self.subTest(mode=mode, attributes=attributes):
                types, key = self.type_info(mode, **attributes)
                self.assertEqual(types.get(key).size, size)
                self.assertEqual(
                    [(item.offset, item.is_pointer) for item in types.get_scalars(key)],
                    scalars,
                )

    def test_missing_or_invalid_sizes_do_not_create_member_extents(self):
        types, key = self.type_info("Pointer to member function", pointer_width=4)
        self.assertEqual(types.get(key).size, 4)
        for mode, attributes in (
            ("Pointer", {"size": 8, "pointer_width": 4}),
            ("Pointer to member", {"size": 16}),
            ("Pointer to member function", {"size": 16}),
            ("Pointer to member function", {"size": 64, "pointer_width": 4}),
            ("Pointer to member function", {"size": 0, "pointer_width": 4}),
            ("Pointer to member function", {"size": "16", "pointer_width": 4}),
        ):
            with self.subTest(mode=mode, attributes=attributes):
                types, key = self.type_info(mode, **attributes)
                with self.assertRaises(CvdumpIntegrityError):
                    types.get(key)

    def test_member_pointer_references_keep_their_bounded_displacements(self):
        types, key = self.type_info(
            "Pointer to member function", size=16, pointer_width=4
        )
        database = EntityDb()
        orig_data, new_data = 0x2000, 0x4000
        with database.batch() as batch:
            batch.set(ImageId.ORIG, orig_data, type=EntityType.DATA, size=16)
            batch.set(
                ImageId.RECOMP, new_data, type=EntityType.DATA, size=types.get(key).size
            )
            batch.match(orig_data, new_data)
        reader = PeFunctionReader(
            database, CodeImage(b"\xc3", 0x3000), ImageId.RECOMP
        )
        for addend in (4, 8, 12):
            with self.subTest(addend=addend):
                self.assertEqual(
                    reader.reference(new_data + addend, 0x3000, 1, 4),
                    (("symbol", orig_data, addend), None),
                )
        self.assertIsNone(reader.reference(new_data + 16, 0x3000, 1, 4)[0])


class NativePdbProcedureTests(unittest.TestCase):
    name = "Image::Convert"
    signature = (
        "CodeView C Near T_BOOL08 Image::Convert("
        "enum Image::Format, 32-bit L-value Reference(const(enum Device::Format)))"
    )
    reverse_signature = (
        "CodeView C Near T_BOOL08 Image::Convert("
        "enum Device::Format, 32-bit L-value Reference(const(enum Image::Format)))"
    )

    def parser(self, type_base=0x1000, *, reverse=False):
        parser = CvdumpParser()

        def record(type_id, leaf, **attributes):
            return {"id": type_id, "type": leaf, **attributes}

        for index, name in enumerate(("Image::Format", "Device::Format")):
            base = type_base + 5 * index
            records = (
                record(base, "LF_ENUM", name=name),
                record(base + 1, "LF_MODIFIER", modifies=base, modification="const"),
                record(
                    base + 2, "LF_POINTER", element_type=base + 1,
                    pointer_type="L-value Reference", pointer_width=4, size=4,
                ),
                record(
                    base + 3, "LF_ARGLIST", argcount=2,
                    args=[type_base + 5 * (1 - index), base + 2],
                ),
                record(
                    base + 4, "LF_PROCEDURE", call_type="C Near", func_attr=0,
                    return_type=0x30, arg_list_type=base + 3, num_params=2,
                ),
            )
            for raw in records:
                key, attrs = native._decode_type(raw)
                parser.types.keys[key] = attrs
            parser.symbols.append(
                SymbolsEntry("S_LPROC32", 1, 16 * (1 - index), 10, key, self.name)
            )
        if reverse:
            parser.symbols.reverse()
        return parser

    def test_signatures_bind_overloads_independently_of_index_and_record_order(self):
        image = SimpleNamespace(
            is_valid_section=lambda section: section == 1,
            get_abs_addr=lambda section, offset: 0x2000 + offset,
            get_section_extent_by_index=lambda _: 96,
            get_const_regions=lambda: (),
            get_code_regions=lambda: (),
        )
        for parser in (self.parser(), self.parser(0x1100, reverse=True)):
            db = EntityDb()
            load_cvdump(CvdumpAnalysis(parser), db, image)
            with db.batch() as batch:
                batch.set(ImageId.ORIG, 0x1000, symbol=self.signature)
                batch.set(ImageId.ORIG, 0x1010, symbol=self.reverse_signature)
            match_symbols(db, truncate=False)
            self.assertEqual(db.get(ImageId.ORIG, 0x1000).recomp_addr, 0x2000)
            self.assertEqual(db.get(ImageId.ORIG, 0x1010).recomp_addr, 0x2010)

    def test_duplicate_complete_signatures_and_public_names_do_not_alias(self):
        for kind in ("S_LPROC32", "S_GPROC32"):
            parser = self.parser()
            parser.symbols.append(
                SymbolsEntry(kind, 1, 32, 10, parser.symbols[1].func_type, self.name)
            )
            aliases = {
                alias
                for node in CvdumpAnalysis(parser).nodes
                for alias in node.decorated_aliases
            }
            self.assertEqual(aliases, {self.reverse_signature})

        parser = self.parser()
        parser.publics.append(PublicsEntry("S_PUB32", 1, 32, 2, self.signature))
        parser.publics.append(PublicsEntry("S_PUB32", 1, 16, 2, "?Convert@@"))
        nodes = {node.offset: node for node in CvdumpAnalysis(parser).nodes}
        self.assertEqual(nodes[0].decorated_aliases, [])
        self.assertEqual(nodes[16].decorated_name, "?Convert@@")
        self.assertEqual(nodes[32].decorated_name, self.signature)

    def test_incomplete_type_or_parameter_count_does_not_alias(self):
        for invalid_record, attribute, value in (
            (0x1007, "element_type", 0x1007),
            (0x1007, "size", 8),
            (0x1008, "argcount", 3),
            (0x1009, "num_params", 1),
            (0x1009, "return_type", 0),
            (0x1009, "call_type", "Unknown"),
        ):
            with self.subTest(invalid_record=invalid_record, attribute=attribute):
                parser = self.parser()
                _, attrs = native._decode_type({"id": invalid_record, attribute: value})
                parser.types.keys[invalid_record].update(attrs)
                nodes = {node.offset: node for node in CvdumpAnalysis(parser).nodes}
                self.assertEqual(nodes[0].decorated_aliases, [])
                self.assertEqual(nodes[16].decorated_aliases, [])

                parser.symbols[1].name = "Other::Convert"
                nodes = {node.offset: node for node in CvdumpAnalysis(parser).nodes}
                self.assertEqual(nodes[0].decorated_aliases, [])
                self.assertEqual(nodes[16].decorated_aliases, [self.reverse_signature])


class ExceptionGraphReadTests(unittest.TestCase):
    @staticmethod
    def image(base, *, second_state=0, cleanup_immediate=1, catch=None):
        data = bytearray(b"\xcc" * 0x200)
        data[:8] = b"\x6a\xff\x68" + struct.pack("<I", base + 0x40) + b"\xc3"
        data[0x40:0x4A] = (
            b"\xb8"
            + struct.pack("<I", base + 0x100)
            + b"\xe9"
            + struct.pack("<i", 0x36)
        )
        data[0x60:0x66] = b"\xb8" + struct.pack("<I", cleanup_immediate) + b"\xc3"
        data[0x80] = 0xC3
        struct.pack_into(
            "<9I", data, 0x100, 0x19930522, 2, base + 0x140, 0, 0, 0, 0, 0, 1
        )
        struct.pack_into("<iIiI", data, 0x140, -1, base + 0x60, second_state, 0)
        relocations = {3, 0x41, 0x108, 0x144}
        if catch is not None:
            data[8:15] = b"\xb8\x01\x00\x00\x00\xc3\xc3"
            struct.pack_into("<III", data, 0x104, 3, base + 0x140, 1)
            struct.pack_into("<I", data, 0x110, base + 0x170)
            struct.pack_into("<iI", data, 0x150, 1, 0)
            struct.pack_into("<iiiII", data, 0x170, 0, 1, 2, 1, base + 0x190)
            struct.pack_into("<IIiI", data, 0x190, 0x40, 0, 0, base + catch)
            relocations.update((0x110, 0x180, 0x19C))
        image = CodeImage(bytes(data), base)
        image.relocations = {base + offset for offset in relocations}
        image.get_code_regions = lambda: (ImageRegion(base, image.data[:0x100]),)
        image.get_const_regions = lambda: (
            ImageRegion(base + 0x100, image.data[0x100:]),
        )
        const_section = SimpleNamespace(
            virtual_address=0x100, raw_size=0x100, characteristics=0x40000000
        )
        image.section_for_rva = lambda rva: (
            image.section if 0 <= rva < 0x100 else const_section
        )
        return image

    def load_handler_metadata(self, *, second=False, share_unwind=False, malformed=False):
        base = 0x2000
        image = self.image(base)
        image.is_valid_section = lambda section: section == 1
        image.get_abs_addr = lambda section, offset: base + offset
        data = bytearray(image.data)
        nodes = []

        def handler(offset, preferred):
            node = CvdumpNode(
                section=1, offset=offset, estimated_size=10, node_type=EntityType.LABEL
            )
            node.set_decorated("__ehhandler$SecondOwner")
            node.set_decorated("__ehhandler$" + preferred)
            nodes.append(node)

        handler(0x40, "FirstOwner")
        if malformed:
            struct.pack_into("<I", data, 0x104, 0x400000)
        if second:
            unwind = base + (0x140 if share_unwind else 0x1B0)
            if not share_unwind:
                struct.pack_into("<iI", data, 0x1B0, -1, base + 0x60)
            struct.pack_into(
                "<9I", data, 0x160, 0x19930522, 1, unwind, 0, 0, 0, 0, 0, 1
            )
            struct.pack_into("<BI", data, 0x70, 0xB8, base + 0x160)
            data[0x75:0x7A] = b"\xe9\x00\x00\x00\x00"
            handler(0x70, "ThirdOwner")
        image.data = bytes(data)
        db = EntityDb()
        load_cvdump(SimpleNamespace(nodes=nodes), db, image)
        return db

    def test_colocated_handler_owners_name_same_metadata_without_replacing_primary(self):
        db = self.load_handler_metadata()
        for offset, prefix, size in ((0x100, "__ehfuncinfo$", 36), (0x140, "__unwindmap$", 16)):
            with self.subTest(prefix=prefix):
                native = db.get(ImageId.RECOMP, 0x2000 + offset, exact=True)
                self.assertEqual(native.get("symbol"), prefix + "FirstOwner")
                self.assertEqual(native.size(ImageId.RECOMP), size)
                with db.batch() as batch:
                    batch.set(ImageId.ORIG, 0x1000 + offset, symbol=prefix + "SecondOwner")
                match_symbols(db, truncate=False)
                original = db.get(ImageId.ORIG, 0x1000 + offset, exact=True)
                self.assertEqual(original.recomp_addr, 0x2000 + offset)

    def test_handler_metadata_rejects_owner_with_distinct_native_targets(self):
        db = self.load_handler_metadata(second=True)
        for offset in (0x100, 0x160, 0x140, 0x1B0):
            with self.subTest(offset=offset):
                entry = db.get(ImageId.RECOMP, 0x2000 + offset, exact=True)
                self.assertFalse(any("SecondOwner" in x for x in entry.get("symbols", [])))

    def test_handler_metadata_rejects_inconsistent_extent_and_incomplete_table(self):
        db = self.load_handler_metadata(second=True, share_unwind=True)
        unwind = db.get(ImageId.RECOMP, 0x2140, exact=True)
        self.assertEqual(unwind.get("symbols", []), [])
        db = self.load_handler_metadata(malformed=True)
        self.assertIsNone(db.get(ImageId.RECOMP, 0x2100, exact=True))
        self.assertIsNone(db.get(ImageId.RECOMP, 0x2140, exact=True))

    def compare(self, *, catch=None, typed=False, mutate=None, **changes):
        images = (
            self.image(0x1000, catch=8 if catch is not None else None),
            self.image(0x2000, catch=catch, **changes),
        )
        db = EntityDb()
        entities = (
            (0, EntityType.FUNCTION, "parent", 8 if catch is None else 15),
            (0x40, EntityType.LABEL, "__ehhandler$parent", 10),
            (0x60, EntityType.LABEL, "__unwindfunclet$parent$0", 6),
            (0x80, EntityType.FUNCTION, "__CxxFrameHandler3", 1),
            (0x100, EntityType.DATA, "__ehfuncinfo$parent", 36),
            (0x140, EntityType.DATA, "__unwindmap$parent", 16),
        )
        if typed:
            name = b".?AVProblem@@\0"
            entities += (
                (0x1B0, EntityType.DATA, "??_R0?AVProblem@@@8", 8 + len(name)),
                (0x1D0, EntityType.VTABLE, "??_7type_info@@6B@", 4),
            )
            for image in images:
                base = image.imagebase
                data = bytearray(image.data)
                struct.pack_into("<IIi", data, 0x190, 9, base + 0x1B0, -24)
                struct.pack_into("<II", data, 0x1B0, base + 0x1D0, 0)
                data[0x1B8 : 0x1B8 + len(name)] = name
                image.data = bytes(data)
                image.relocations.update((base + 0x194, base + 0x1B0))
            if mutate is not None:
                mutate(images[1])
        with db.batch() as batch:
            for side, image in enumerate(images):
                for offset, kind, name, size in entities:
                    batch.set(
                        side,
                        image.imagebase + offset,
                        type=kind,
                        name=name,
                        symbol=name,
                        size=size,
                    )
        db.bulk_match(
            [(0x1000 + offset, 0x2000 + offset) for offset, _, _, _ in entities]
        )
        parent = db.get(ImageId.ORIG, 0x1000, exact=True)
        return tuple(
            PeFunctionReader(db, image, side).read(parent)
            for side, image in enumerate(images)
        )

    def test_parent_matches_with_equal_current_eh_graphs(self):
        left, right = self.compare()
        self.assertTrue(left.is_exact(right))

    def test_changed_unwind_state_breaks_exact_with_frozen_identities(self):
        left, right = self.compare(second_state=-1)
        self.assertEqual(left.normalized_data, right.normalized_data)
        self.assertFalse(left.is_exact(right))
        self.assertEqual(
            left.exception_differences(right), ["EH unwind state 1: 0 -> -1"]
        )

    def test_changed_cleanup_immediate_breaks_exact_with_frozen_identities(self):
        left, right = self.compare(cleanup_immediate=2)
        self.assertEqual(left.normalized_data, right.normalized_data)
        self.assertFalse(left.is_exact(right))
        self.assertEqual(
            left.exception_differences(right), ["EH cleanup state 0: code differs"]
        )

    def test_catch_all_requires_same_bounded_parent_entry(self):
        left, right = self.compare(catch=8)
        self.assertTrue(left.is_exact(right))
        for changed in (9, 14, 0x80):
            with self.subTest(catch=changed):
                left, right = self.compare(catch=changed)
                self.assertEqual(left.normalized_data, right.normalized_data)
                self.assertFalse(left.is_exact(right))

    def test_const_reference_handler_verifies_rtti_and_catch_slot(self):
        left, right = self.compare(catch=8, typed=True)
        self.assertTrue(left.is_exact(right))
        for offset, value in (
            (0x190, 8),       # Non-const reference
            (0x194, 0x21B4),  # Unpaired descriptor
            (0x198, 0),       # Unnamed exception
            (0x198, -28),     # Different frame slot
            (0x1B0, 0x21D4),  # Unpaired type_info vtable
            (0x1B4, 1),       # Descriptor spare pointer
            (0x1BC, 0),       # Changed type name
        ):
            def change(image, offset=offset, value=value):
                data = bytearray(image.data)
                struct.pack_into("<i", data, offset, value)
                image.data = bytes(data)

            with self.subTest(offset=offset, value=value):
                left, right = self.compare(catch=8, typed=True, mutate=change)
                self.assertFalse(left.is_exact(right))

        for offset in (0x194, 0x19C, 0x1B0):
            def omit_fixup(image, offset=offset):
                image.relocations.remove(image.imagebase + offset)

            with self.subTest(missing_fixup=offset):
                left, right = self.compare(catch=8, typed=True, mutate=omit_fixup)
                self.assertFalse(left.is_exact(right))

    def test_changed_valid_catch_layout_reports_difference(self):
        left, right = self.compare(catch=14)
        self.assertEqual(left.normalized_data, right.normalized_data)
        self.assertFalse(left.is_exact(right))
        self.assertEqual(
            left.exception_differences(right),
            ["EH catch layout: ((0, 1, 2, 64, 8, 6),) -> ((0, 1, 2, 64, 14, 1),)"],
        )


class RelocationByteTests(unittest.TestCase):
    def compare(self, original, rebuilt, *, fixups=(), entities=(), pairs=()):
        db = EntityDb()
        images = [CodeImage(original), CodeImage(rebuilt, 0x2000)]
        with db.batch() as batch:
            for side, image, code in zip(ImageId, images, (original, rebuilt)):
                batch.set(
                    side,
                    image.imagebase,
                    type=EntityType.FUNCTION,
                    name="function",
                    size=len(code),
                )
            for side, address, values in entities:
                batch.set(side, address, **values)
        for side, offset in fixups:
            images[side].relocations.add(images[side].imagebase + offset)
        db.bulk_match([(0x1000, 0x2000), *pairs])
        match = db.get(ImageId.ORIG, 0x1000, exact=True)
        return tuple(
            PeFunctionReader(db, image, side).read(match)
            for side, image in zip(ImageId, images)
        )

    def test_calls_match_by_identity_despite_different_displacements(self):
        entities = [
            (side, address, {"name": "callee", "type": EntityType.FUNCTION, "size": 1})
            for side, address in ((ImageId.ORIG, 0x1500), (ImageId.RECOMP, 0x2700))
        ]
        left, right = self.compare(
            bytes.fromhex("e8fb040000c3"),
            bytes.fromhex("e8fb060000c3"),
            entities=entities,
            pairs=[(0x1500, 0x2700)],
        )
        self.assertNotEqual(left.address, right.address)
        self.assertTrue(left.is_exact(right))

    def test_same_display_name_cannot_hide_changed_callee(self):
        entities = [
            (side, address, {"name": "callee", "type": EntityType.FUNCTION, "size": 1})
            for side, address in (
                (ImageId.ORIG, 0x1500),
                (ImageId.ORIG, 0x1700),
                (ImageId.RECOMP, 0x2500),
                (ImageId.RECOMP, 0x2700),
            )
        ]
        left, right = self.compare(
            bytes.fromhex("e8fb040000c3"),
            bytes.fromhex("e8fb060000c3"),
            entities=entities,
            pairs=[(0x1500, 0x2500), (0x1700, 0x2700)],
        )
        self.assertEqual(left.normalized_data, right.normalized_data)
        self.assertFalse(left.is_exact(right))

    def test_prefixed_and_16_bit_relative_transfers(self):
        entities = [
            (side, address, {"name": "callee", "type": EntityType.FUNCTION, "size": 1})
            for side, address in ((ImageId.ORIG, 0x1500), (ImageId.RECOMP, 0x2700))
        ]
        for original, rebuilt in (
            ("66e9fc04c3", "66e9fc06c3"),
            ("f2e8fa040000c3", "f2e8fa060000c3"),
        ):
            with self.subTest(original=original):
                left, right = self.compare(
                    bytes.fromhex(original),
                    bytes.fromhex(rebuilt),
                    entities=entities,
                    pairs=[(0x1500, 0x2700)],
                )
                self.assertTrue(left.is_exact(right))

    def test_far_transfer_is_not_normalized_as_a_relative_address(self):
        code = bytes.fromhex("9a0a10da9a0a10")
        left, right = self.compare(code, code)
        self.assertFalse(left.is_exact(right))
        self.assertIn(
            "unsupported far transfer", dict(left.unresolved_reasons).values()
        )

    def test_absolute_references_preserve_member_offsets(self):
        entities = [
            (side, address, {"name": "data", "type": EntityType.DATA, "size": 16})
            for side, address in ((ImageId.ORIG, 0x3000), (ImageId.RECOMP, 0x4000))
        ]
        for offset, exact in ((4, True), (8, False)):
            with self.subTest(offset=offset):
                left, right = self.compare(
                    b"\xa1" + struct.pack("<I", 0x3004) + b"\xc3",
                    b"\xa1" + struct.pack("<I", 0x4000 + offset) + b"\xc3",
                    fixups=[(ImageId.ORIG, 1), (ImageId.RECOMP, 1)],
                    entities=entities,
                    pairs=[(0x3000, 0x4000)],
                )
                self.assertEqual(left.is_exact(right), exact)

    def test_unknown_references_do_not_match_each_other(self):
        left, right = self.compare(
            bytes.fromhex("e8fb040000c3"), bytes.fromhex("e8fb060000c3")
        )
        self.assertEqual(left.normalized_data, right.normalized_data)
        self.assertFalse(left.is_exact(right))

    def test_immediates_and_instruction_encodings_remain_bytes(self):
        for original, rebuilt in (
            ("b800300000c3", "b800400000c3"),
            ("31c0c3", "33c0c3"),
        ):
            left, right = self.compare(bytes.fromhex(original), bytes.fromhex(rebuilt))
            self.assertFalse(left.is_exact(right))

    def test_incomplete_decode_is_not_exact(self):
        left, right = self.compare(bytes.fromhex("c30f"), bytes.fromhex("c30f"))
        self.assertFalse(left.is_exact(right))

    def test_float_literal_identity_includes_all_bytes(self):
        for value, typed, writable, exact in (
            (b"\0\0\x80\x3f", False, False, True),
            (b"\1\0\x80\x3f", False, False, False),
            (b"\0\0\x80\x3f", True, False, True),
            (b"\1\0\x80\x3f", True, False, False),
            (b"\0\0\x80\x3f", True, True, False),
            (b"\0\0\x80\x3f", False, True, False),
        ):
            db = EntityDb()
            images = [
                CodeImage(bytes.fromhex("d90510100000c3") + bytes(9) + b"\0\0\x80\x3f"),
                CodeImage(bytes.fromhex("d90510200000c3") + bytes(9) + value, 0x2000),
            ]
            with db.batch() as batch:
                for side, image in zip(ImageId, images):
                    base = image.imagebase
                    image.relocations = {base + 2}
                    image.sections = (
                        SimpleNamespace(
                            virtual_range=range(base + 16, base + 20),
                            flags=ImageSectionFlags.WRITE
                            if writable
                            else ImageSectionFlags.READ,
                        ),
                    )
                    batch.set(
                        side, base, type=EntityType.FUNCTION, name="function", size=7
                    )
                    batch.set(
                        side,
                        base + 16,
                        type=EntityType.DATA
                        if typed and side == ImageId.RECOMP
                        else EntityType.FLOAT,
                        data_type=0x40,
                        name="1.0",
                        size=4,
                    )
            db.bulk_match([(0x1000, 0x2000)])
            match = db.get(ImageId.ORIG, 0x1000, exact=True)
            left, right = (
                PeFunctionReader(db, image, side).read(match)
                for side, image in zip(ImageId, images)
            )
            self.assertEqual(left.is_exact(right), exact)

    def test_qword_literal_load_cannot_match_only_its_low_dword(self):
        db = EntityDb()
        images = []
        with db.batch() as batch:
            for side, base, value in (
                (ImageId.ORIG, 0x1000, 1.0),
                (ImageId.RECOMP, 0x2000, 2.0),
            ):
                code = b"\xdd\x05" + struct.pack("<I", base + 16) + b"\xc3"
                image = CodeImage(code + bytes(9) + struct.pack("<d", value), base)
                image.relocations = {base + 2}
                image.sections = (
                    SimpleNamespace(
                        virtual_range=range(base + 16, base + 24),
                        flags=ImageSectionFlags.READ,
                    ),
                )
                images.append(image)
                batch.set(side, base, type=EntityType.FUNCTION, name="function", size=7)
                batch.set(side, base + 16, type=EntityType.FLOAT, name="0.0", size=4)
        db.bulk_match([(0x1000, 0x2000)])
        match = db.get(ImageId.ORIG, 0x1000, exact=True)
        left, right = (
            PeFunctionReader(db, image, side).read(match)
            for side, image in zip(ImageId, images)
        )
        self.assertEqual(left.normalized_data, right.normalized_data)
        self.assertFalse(left.is_exact(right))

    def test_jump_table_identity_preserves_case_order(self):
        for swapped in (False, True):
            db = EntityDb()
            images = []
            with db.batch() as batch:
                for side, base in ((ImageId.ORIG, 0x1000), (ImageId.RECOMP, 0x2000)):
                    code = bytes.fromhex("83f801 7713 ff2485")
                    code += struct.pack("<I", base + 32)
                    code += bytes.fromhex(
                        "b801000000 c3 b802000000 c3 b803000000 c3 cccc"
                    )
                    targets = [base + 12, base + 18]
                    if side == ImageId.RECOMP and swapped:
                        targets.reverse()
                    image = CodeImage(code + struct.pack("<II", *targets), base)
                    image.relocations = {base + 8}
                    images.append(image)
                    batch.set(
                        side, base, type=EntityType.FUNCTION, name="function", size=30
                    )
            db.bulk_match([(0x1000, 0x2000)])
            match = db.get(ImageId.ORIG, 0x1000, exact=True)
            left, right = (
                PeFunctionReader(db, image, side).read(match)
                for side, image in zip(ImageId, images)
            )
            self.assertEqual(left.normalized_data, right.normalized_data)
            self.assertEqual(left.is_exact(right), not swapped)


if __name__ == "__main__":
    unittest.main()
