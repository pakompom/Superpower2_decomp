"""Boundary recovery and fixed-map comparison regressions.

Run with .local/venv/bin/python -m unittest discover -s tools/tests.
"""

import io
import json
import struct
import sys
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "vendor/reccmp"))

from reccmp.analysis.funcinfo import FuncInfo, find_funcinfo_in_buffer, handler_funcinfo
from reccmp.compare.db import EntityDb, ReccmpMatch
from reccmp.compare.functions import FunctionComparator
from reccmp.compare.ingest import disambiguate_eh_labels
from reccmp.compare.lines import LinesDb
from reccmp.compare.match_msvc import match_symbols, remap_private_scopes
from reccmp.cvdump.analysis import CvdumpAnalysis, CvdumpNode
from reccmp.cvdump.cvinfo import CvdumpTypeKey
from reccmp.cvdump.parser import CvdumpParser, GdataEntry, PublicsEntry
from reccmp.cvdump.symbols import LdataEntry, SymbolsEntry
from reccmp.formats import TextFile
from reccmp.parser.codebase import DecompCodebase
from reccmp.types import EntityType, ImageId

from tools.build.bootstrap_matches import (
    ExceptionGraphReader,
    anchored_reference_pairs,
    apply_caller_owned_data,
    apply_cleanup_tail_pairs,
    immutable_wide_literal,
    parent_catch_layout,
    reference_candidates,
    split_alias_replacements,
    stale_alias_bindings,
    verified_body_pairs,
)
from tools.build.compare_functions import (
    coverage_summary,
    inventory_for_map,
    load_ownership_inventory,
    ownership_coverage,
    return_only_body,
    source_backed_coverage,
    union_size,
)
from tools.build.object_match import (
    HOTKEY_MAP_DTOR,
    PLAYER_MAP_DTOR,
    FunctionObject,
    PeFunctionReader,
    folded_handler_pair,
    map_member_cleanup,
    stock_switch_slots,
)
from tools.build.pe import PeSection
from tools.build.semantic_diff import scan, scan_scalars
from tools.build.target_map import (
    Vtable,
    merge_map_delta,
    original_chunk_sizes,
    original_extent,
    owned_symbols,
    public_rows,
    rtti_type_descriptor,
    rtti_vtable_rows,
)


class SemanticDiffTests(unittest.TestCase):
    def test_compares_scalar_payloads_and_skips_stores_pointers_and_imports(self):
        def image(base, value):
            code = bytearray()
            fixups = set()
            # mov eax,[value], mov [value],eax, mov eax,[pointer+1], mov eax,[IAT]
            for opcode, offset in (
                (0xA1, 0x40),
                (0xA3, 0x40),
                (0xA1, 0x49),
                (0xA1, 0x50),
            ):
                fixups.add(base + len(code) + 1)
                code.extend(struct.pack("<BI", opcode, base + offset))
            code.append(0xC3)
            raw = code.ljust(0x40, b"\xcc") + struct.pack("<I", value) * 5
            result = CodeImage(raw, base)
            result.section = PeSection(".data", 0, len(raw), 0, len(raw), 0xC0000040)
            result.relocations = fixups | {base + 0x48}
            result.data_directory = lambda index: (0x50, 4) if index == 12 else (0, 0)
            return result

        old, new = image(0x1000, 100), image(0x2000, 101)
        row = dict(
            name="Limit",
            original="0x1000",
            recomp="0x2000",
            original_size=21,
            rebuilt_size=21,
            status="compared",
            ownership="game",
            reloc_exact=True,
        )
        partial = row | dict(
            reloc_exact=False,
            diff=[
                [
                    "@@",
                    [
                        {
                            "orig": [["0x1000", "mov eax,[old]"]],
                            "recomp": [["0x2000", "mov eax,[new]"]],
                        },
                    ],
                ]
            ],
        )
        for candidate in (row, partial):
            with (
                self.subTest(exact=candidate["reloc_exact"]),
                patch("tools.build.semantic_diff.PeImage", side_effect=[old, new]),
                patch(
                    "tools.build.bootstrap_matches.relocations",
                    side_effect=lambda image: image.relocations,
                ),
                redirect_stdout(output := io.StringIO()),
            ):
                scan_scalars(
                    SimpleNamespace(name="client", original=None, rebuilt=None),
                    [candidate],
                )
            self.assertIn("reads 64000000 at 0x1040", output.getvalue())
            self.assertIn("reads 65000000 at 0x2040", output.getvalue())
            self.assertIn("1 aligned scalar reads in 1 of 1", output.getvalue())

    def test_reports_one_sided_effects_and_ignores_shared_imports(self):
        diff = [
            [
                "@@",
                [
                    {
                        "both": [
                            ["0x10", "mov edi, [->shared.dll::Init (IMPORT)]", "0x20"]
                        ]
                    },
                    {
                        "orig": [["0x11", r'push L"old\\path" (WIDECHAR)']],
                        "recomp": [
                            ["0x21", "call [->wsock32.dll::11 (IMPORT)]"],
                            ["0x22", 'push "shared" (STRING)'],
                        ],
                    },
                ],
            ]
        ]
        row = dict(original="0x10", name="Update", ownership="game", diff=diff)
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            target = SimpleNamespace(
                name="client", original=root / "old", rebuilt=root / "new"
            )
            target.original.write_bytes(b"shared\0" + "old\\path\0".encode("utf-16le"))
            target.rebuilt.write_bytes(b"shared\0")
            (root / "report.json").write_text(json.dumps({"data": [row]}))
            output = io.StringIO()
            with (
                patch("tools.build.semantic_diff.report_directory", return_value=root),
                redirect_stdout(output),
            ):
                scan(target, include_runtime=False)
        self.assertIn(r'original 0x11  WIDECHAR "old\\path"', output.getvalue())
        self.assertIn("rebuilt 0x21  wsock32.dll::11", output.getvalue())
        self.assertNotIn("shared", output.getvalue())


class RttiVtableTests(unittest.TestCase):
    key = (".?AVGRenderer@@", 4)
    symbol = "??_7GRenderer@@6B@"

    def test_local_vftable_public_is_a_vtable(self):
        parser = CvdumpParser()
        parser.publics.append(
            PublicsEntry("S_PUB32", 2, 0x20, 0, "??_SGPlayer@SDK@@6B@")
        )
        node = CvdumpAnalysis(parser).nodes[0]
        self.assertEqual(node.node_type, EntityType.VTABLE)
        self.assertEqual(node.name(), "SDK::GPlayer::`local vftable'")

    def candidates(self, left=None, right=None, publics=None, rows=None):
        return list(rtti_vtable_rows(
            {self.key: [Vtable(0x1000, (0x1100, 0x1200))]} if left is None else left,
            {self.key: [Vtable(0x2000, (0x2100, 0x2200))]} if right is None else right,
            {0x2000: [self.symbol]} if publics is None else publics,
            {} if rows is None else rows,
        ))

    def test_unique_identity_adds_only_table_not_function_pairs(self):
        rows = self.candidates()
        self.assertEqual(len(rows), 1)
        self.assertEqual(rows[0]["type"], "vtable")
        self.assertEqual(rows[0]["address"], "0x1000")
        self.assertEqual(rows[0]["size"], 8)
        self.assertEqual(rows[0]["symbol"], self.symbol)

    def test_different_base_or_slot_count_does_not_pair(self):
        self.assertFalse(self.candidates(right={
            (self.key[0], 8): [Vtable(0x2000, (0x2100, 0x2200))],
        }))
        self.assertFalse(self.candidates(right={
            self.key: [Vtable(0x2000, (0x2100,))],
        }))

    def test_ambiguous_tables_and_symbols_do_not_pair(self):
        self.assertFalse(self.candidates(left={
            self.key: [Vtable(0x1000, (0x1100, 0x1200)),
                       Vtable(0x1010, (0x1100, 0x1200))],
        }))
        self.assertFalse(self.candidates(publics={
            0x2000: [self.symbol, "??_7GOther@@6B@"],
        }))
        self.assertFalse(self.candidates(publics={
            0x2000: [self.symbol], 0x2010: [self.symbol],
        }))

    def test_existing_address_or_symbol_is_preserved(self):
        self.assertFalse(self.candidates(rows={
            0x1000: {"symbol": "existing"},
        }))
        self.assertFalse(self.candidates(rows={
            0x1010: {"symbol": self.symbol},
        }))


class CodeImage:
    def __init__(self, data, base=0x1000):
        self.data = data
        self.imagebase = self.image_base = base
        self.relocations = set()
        self.section = SimpleNamespace(
            virtual_address=0, raw_size=len(data), characteristics=0x20000000
        )

    def section_for_rva(self, rva):
        return self.section if 0 <= rva < len(self.data) else None

    def read(self, address, size):
        return self.data[address - self.imagebase : address - self.imagebase + size]

    read_va = read

    def read_rva(self, rva, size):
        return self.read(self.image_base + rva, size)

    def read_file_rva(self, rva, size):
        value = self.data[rva : rva + size]
        if len(value) != size:
            raise ValueError("Read outside image")
        return value

    def data_directory(self, _index):
        return (0, 0)

    def is_relocated_addr(self, _address):
        return False


class WideLiteralTests(unittest.TestCase):
    def test_requires_full_aligned_utf16_readonly_payload_without_fixups(self):
        wanted = "frmView\0".encode("utf-16-le")
        image = CodeImage(wanted + b"\0\0")
        image.section.characteristics = 0x40000000
        reader = PeFunctionReader(EntityDb(), image, ImageId.ORIG)
        self.assertEqual(immutable_wide_literal(reader, 0x1000, len(wanted)), wanted)
        self.assertIsNone(immutable_wide_literal(reader, 0x1000, len(wanted) - 2))
        self.assertIsNone(immutable_wide_literal(reader, 0x1000, len(wanted) + 2))
        self.assertIsNone(immutable_wide_literal(reader, 0x1001, len(wanted)))
        reader.fixups = [0x0FFF]
        self.assertIsNone(immutable_wide_literal(reader, 0x1000, len(wanted)))
        reader.fixups = []
        image.section.characteristics |= 0x80000000
        self.assertIsNone(immutable_wide_literal(reader, 0x1000, len(wanted)))

    def test_x87_scalar_constant_uses_actual_width_and_immutable_payload(self):
        def image(base, value, *, writable=False, indexed=False, segmented=False):
            op = b"\xdd\x04\x85" if indexed else b"\xdd\x05"
            if segmented:
                op = b"\x64" + op
            code = op + struct.pack("<I", base + 0x20) + b"\xc3"
            raw = code.ljust(0x20, b"\xcc") + struct.pack("<d", value)
            result = CodeImage(raw, base)
            result.section.characteristics = 0xC0000000 if writable else 0x40000000
            result.relocations = {base + len(op)}
            return result

        db = EntityDb()
        with db.batch() as batch:
            batch.set(ImageId.ORIG, 0x1020, type=EntityType.FLOAT, size=8)
            batch.set(ImageId.RECOMP, 0x2020, type=EntityType.DATA, size=8)
        match = ReccmpMatch(0x1000, 0x2000, {"orig_size": 7, "recomp_size": 7})
        old = PeFunctionReader(db, image(0x1000, 0.5), ImageId.ORIG).read(match)

        def rebuilt(value, **options):
            return PeFunctionReader(
                db, image(0x2000, value, **options), ImageId.RECOMP
            ).read(match)

        self.assertTrue(old.is_exact(rebuilt(0.5)))
        self.assertFalse(old.is_exact(rebuilt(0.75)))
        self.assertFalse(old.is_exact(rebuilt(0.5, writable=True)))
        indexed = PeFunctionReader(db, image(0x2000, 0.5, indexed=True), ImageId.RECOMP)
        indexed_match = ReccmpMatch(0x1000, 0x2000, {"orig_size": 8, "recomp_size": 8})
        self.assertTrue(indexed.read(indexed_match).unresolved_relocations)
        fs = PeFunctionReader(db, image(0x2000, 0.5, segmented=True), ImageId.RECOMP)
        self.assertTrue(fs.read(indexed_match).unresolved_relocations)


class OwnershipCoverageTests(unittest.TestCase):
    def test_source_backed_pairs_count_original_owned_range_union(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "inventory.csv"
            path.write_text(
                "address,category,ranges,excluded_ranges\n"
                "0x1000,game,0x1000-0x1008 0x1010-0x1018 0x1020-0x1022,0x1020-0x1022\n"
                "0x1100,game,0x1100-0x1108 0x1010-0x1018,\n"
                "0x1200,game,0x1200-0x1210,\n"
                "0x1300,unclassified,0x1300-0x1308,\n"
                "0x1400,library,0x1400-0x1440,\n"
                "0x1500,game,0x1500-0x1504,\n"
            )
            inventory = load_ownership_inventory(path, 6, 118)

        def row(address, **fields):
            return {
                "original": f"0x{address:x}",
                "status": "compared",
                "recovered_source": True,
                "source_backed_pair": True,
                "reloc_exact": False,
            } | fields

        rows = [
            row(0x1000),
            row(0x1100),
            row(0x1100),
            row(0x1200, source_backed_pair=False),
            row(0x1300),
            row(0x1400),
            row(0x1500, status="missing rebuilt"),
            row(0x1500, recovered_source=False),
        ]
        self.assertEqual(
            source_backed_coverage(rows, inventory),
            {
                "paired_functions": 2,
                "original_functions": 5,
                "paired_bytes": 24,
                "original_bytes": 52,
            },
        )

    def test_recognizes_empty_and_constant_return_bodies(self):
        def only_return(code):
            data = bytes.fromhex(code)
            return return_only_body(FunctionObject("body", len(data), data, ()))

        self.assertTrue(only_return("c3"))
        self.assertTrue(only_return("55 8bec 33c0 5d c20400"))
        self.assertTrue(only_return("b8 01000000 c3"))
        self.assertTrue(only_return("8bc1 c3"))
        self.assertFalse(only_return("8901 c3"))
        self.assertFalse(only_return("8b01 c3"))

    def test_whole_dll_function_coverage_uses_inventory_membership(self):
        rows = [
            {
                "status": "compared",
                "ownership": "game",
                "reloc_exact": True,
                "ownership_reloc_exact": True,
                "matching": 1.0,
            },
            {
                "status": "compared",
                "ownership": "unclassified",
                "reloc_exact": True,
                "ownership_reloc_exact": False,
                "matching": 0.5,
            },
            {"status": "compared", "reloc_exact": True, "matching": 1.0},
            {"status": "missing rebuilt", "ownership": "library"},
        ]
        summary = coverage_summary(
            rows,
            3,
            {
                "original_function_bytes": 100,
                "exact_function_bytes": 40,
                "matching_instruction_bytes": 50,
            },
        )
        self.assertIn("Compared:                   2 / 3 (66.67%)", summary)
        self.assertIn("Relocation-exact functions: 1 / 3 (33.33%)", summary)
        self.assertIn("Relocation-exact bytes:     40 / 100 (40.00%)", summary)
        self.assertIn("Paired similarity:          83.33%", summary)

    def test_frozen_map_uses_companion_inventory(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            map_path = root / "snapshot" / "server.csv"
            map_path.parent.mkdir()
            companion = map_path.with_name("server-inventory.csv")
            with patch("tools.build.compare_functions.ROOT", root):
                self.assertEqual(
                    inventory_for_map(map_path, "server"),
                    root / "target" / companion.name,
                )
                companion.write_text("address,category,ranges\n")
                self.assertEqual(inventory_for_map(map_path, "server"), companion)

    def test_clips_to_whole_inventory_and_excludes_proven_eh_chunks(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "inventory.csv"
            path.write_text(
                "address,category,ranges,eh_ranges\n"
                "0x1000,game,0x1000-0x1008 0x1010-0x1012,0x1010-0x1012\n"
                "0x1006,library,0x1006-0x100a,\n"
                "0x1010,library,0x1010-0x1012,\n"
                "0x1020,unclassified,0x1020-0x1024,\n"
            )
            inventory = load_ownership_inventory(path, 4, 16)
            with self.assertRaisesRegex(ValueError, "inventory totals"):
                load_ownership_inventory(path, 4, 15)
        rows = [
            {"original": "0x1000", "recomp": "0x2000", "status": "compared", "reloc_exact": True},
            {"original": "0x1006", "recomp": "0x2100", "status": "library anchor", "reloc_exact": False},
            {"original": "0x1020", "recomp": "", "status": "unpaired original", "reloc_exact": False},
        ]
        coverage = ownership_coverage(rows, inventory, [(0x1000, 0x1013)], [])
        self.assertEqual(rows[0]["ownership"], "game")
        self.assertEqual(coverage["game"]["original_bytes"], 6)
        self.assertEqual(coverage["game"]["exact_bytes"], 6)
        self.assertEqual(coverage["game"]["exact_functions"], 1)
        self.assertEqual(coverage["game"]["paired_functions"], 1)
        self.assertEqual(coverage["library"]["paired_functions"], 1)
        self.assertEqual(coverage["unclassified"]["paired_functions"], 0)
        self.assertEqual(coverage["library"]["exact_bytes"], 0)
        self.assertEqual(coverage["unclassified"]["original_bytes"], 6)
        self.assertEqual(coverage["unclassified"]["exact_bytes"], 2)

    def test_half_covered_secondary_chunk_excludes_whole_function_bytes(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "inventory.csv"
            path.write_text(
                "address,category,ranges,excluded_ranges\n"
                "0x1000,game,0x1000-0x1008 0x1010-0x1018 0x1020-0x1022,0x1020-0x1022\n"
                "0x1100,game,0x1100-0x1108 0x1010-0x1018,\n"
            )
            inventory = load_ownership_inventory(path, 2, 26)
        rows = [
            {"original": "0x1000", "reloc_exact": True},
            {"original": "0x1100", "reloc_exact": True},
        ]
        proof = [(0x1000, 0x1008), (0x1100, 0x1108), (0x1010, 0x1014)]
        game = ownership_coverage(rows, inventory, proof, [])["game"]
        self.assertEqual(game["exact_functions"], 0)
        self.assertEqual(game["exact_bytes"], 0)
        self.assertEqual(game["matching_instruction_bytes"], 20)
        proof.append((0x1014, 0x1018))
        game = ownership_coverage(rows, inventory, proof, [])["game"]
        self.assertEqual(game["exact_functions"], 2)
        self.assertEqual(game["exact_bytes"], 24)


class RttiTypeTests(unittest.TestCase):
    def test_requires_the_complete_name_and_relocated_type_info_vftable(self):
        payload = b".?AVGTest@SP2@@\0"
        image = CodeImage(struct.pack("<II", 0x5000, 0) + payload)
        image.section.characteristics = 0x40000000
        self.assertTrue(rtti_type_descriptor(image, {0x1000}, 0x1000, 0x5000, payload))
        self.assertFalse(rtti_type_descriptor(image, set(), 0x1000, 0x5000, payload))
        self.assertFalse(rtti_type_descriptor(image, {0x1000}, 0x1000, 0x5004, payload))
        self.assertFalse(
            rtti_type_descriptor(image, {0x1000}, 0x1000, 0x5000, payload[:-4] + b"\0")
        )


class MapDeltaTests(unittest.TestCase):
    def test_stale_unchanged_rows_cannot_resurrect_or_replace_reviewed_edits(self):
        original = {0x1000: {"symbol": "stale"}, 0x1020: {"symbol": "folded"}}
        live = {0x1020: {"symbol": "rebound"}, 0x1040: {"symbol": "parallel"}}
        candidate = {**original, 0x1060: {"symbol": "candidate"}}
        self.assertEqual(
            [row["symbol"] for row in merge_map_delta(original, live, candidate)],
            ["rebound", "parallel", "candidate"],
        )
        candidate[0x1020] = {"symbol": "conflict"}
        with self.assertRaisesRegex(ValueError, "0x1020"):
            merge_map_delta(original, live, candidate)


class CallerOwnedDataTests(unittest.TestCase):
    def test_message_map_requires_the_full_dispatch_table(self):
        def image(base, *, cmd=1, base_getter=8, handler=12, terminal=0, fixup=True):
            data = bytearray(0x58)
            data[:6] = b"\xb8" + struct.pack("<I", base + 0x20) + b"\xc3"
            struct.pack_into("<II", data, 0x20, base + base_getter, base + 0x28)
            struct.pack_into("<6I", data, 0x28, 273, 0, cmd, cmd, 57, base + handler)
            data[-1] = terminal
            result = CodeImage(bytes(data), base)
            result.section.characteristics = 0x40000000
            result.relocations = {base + 1, base + 0x20, base + 0x24}
            if fixup:
                result.relocations.add(base + 0x3C)
            return result

        def matched(**options):
            db = EntityDb()
            comparison = SimpleNamespace(
                _db=db, orig_bin=image(0x1000), recomp_bin=image(0x2000, **options)
            )
            with db.batch() as batch:
                for offset, symbol in (
                    (0, "?GetMessageMap@Dialog@@MBEPBUAFX_MSGMAP@@XZ"),
                    (8, "base"),
                    (12, "callback"),
                ):
                    for side, base in zip(ImageId, (0x1000, 0x2000)):
                        batch.set(
                            side, base + offset, type=EntityType.FUNCTION,
                            size=6 if not offset else 1, symbol=symbol,
                        )
                    batch.match(0x1000 + offset, 0x2000 + offset)
            apply_caller_owned_data(
                comparison,
                {
                    0x1020: {
                        "type": "global",
                        "size": "8",
                        "evidence": "caller-owned AFX_MSGMAP 0x1000+0x1: Dialog map",
                    }
                },
            )
            return db.is_match(0x1020, 0x2020)

        self.assertTrue(matched())
        self.assertFalse(matched(cmd=2))
        self.assertFalse(matched(base_getter=12))
        self.assertFalse(matched(handler=8))
        self.assertFalse(matched(handler=16))
        self.assertFalse(matched(terminal=1))
        self.assertFalse(matched(fixup=False))

    def test_uses_complete_payload_at_the_actual_operand(self):
        def image(base, offset, first, second):
            code = b"\x68" + struct.pack("<I", base + offset) + b"\xc3"
            result = CodeImage(code.ljust(0x20, b"\xcc") + first + second, base)
            result.section.characteristics = 0x40000000
            result.relocations = {base + 1}
            return result

        def matched(value):
            db = EntityDb()
            comparison = SimpleNamespace(
                _db=db,
                orig_bin=image(0x1000, 0x20, b"\x07\0\0\0", bytes(4)),
                recomp_bin=image(0x2000, 0x24, b"\x07\0\0\0", value),
            )
            with db.batch() as batch:
                batch.set(ImageId.ORIG, 0x1000, type=EntityType.FUNCTION, size=6)
                batch.set(ImageId.RECOMP, 0x2000, type=EntityType.FUNCTION, size=6)
                for address in (0x2020, 0x2024):
                    batch.set(
                        ImageId.RECOMP, address, type=EntityType.DATA, size=4, name="k"
                    )
                batch.match(0x1000, 0x2000)
            apply_caller_owned_data(
                comparison,
                {
                    0x1020: {
                        "type": "global",
                        "size": "4",
                        "evidence": "caller-owned constant 0x1000+0x1: k",
                    }
                },
            )
            return db.is_match(0x1020, 0x2024)

        self.assertTrue(matched(b"\x07\0\0\0"))
        self.assertFalse(matched(b"\x08\0\0\0"))

    def test_biased_array_operand_requires_its_complete_typed_storage(self):
        def image(base, offset, prefix, payload, scale, another_ref=False):
            code = bytes((0x8B, 0x0C, scale))
            code += struct.pack("<I", base + offset - 4) + b"\xc3"
            data = code.ljust(offset - 4, b"\xcc") + prefix + payload
            if another_ref:
                data += struct.pack("<I", base + offset - 2)
            result = CodeImage(data, base)
            result.section.characteristics = 0x40000000
            result.relocations = {base + 3}
            if another_ref:
                result.relocations.add(base + offset + len(payload))
            return result

        def checked(
            *,
            addend="-0x4",
            scale=0x85,
            change=False,
            conflict=False,
            another_ref=False,
        ):
            payload = struct.pack("<2I", 123, 456)
            db = EntityDb()
            comparison = SimpleNamespace(
                _db=db,
                orig_bin=image(0x1000, 0x24, b"old!", payload, scale),
                recomp_bin=image(
                    0x2000,
                    0x30,
                    b"new!",
                    payload[:7] + b"\1" if change else payload,
                    scale,
                    another_ref,
                ),
            )
            with db.batch() as batch:
                batch.set(ImageId.ORIG, 0x1000, type=EntityType.FUNCTION, size=8)
                batch.set(ImageId.RECOMP, 0x2000, type=EntityType.FUNCTION, size=8)
                batch.set(
                    ImageId.RECOMP, 0x2030, type=EntityType.DATA, size=8, name="ids"
                )
                batch.match(0x1000, 0x2000)
                if conflict:
                    batch.set(ImageId.ORIG, 0x1020, type=EntityType.LABEL)
            apply_caller_owned_data(
                comparison,
                {
                    0x1024: {
                        "type": "global",
                        "size": "8",
                        "evidence": f"caller-owned constant 0x1000+0x3 addend {addend}: ids",
                    }
                },
            )
            parent = db.get(ImageId.ORIG, 0x1000)
            before = PeFunctionReader(db, comparison.orig_bin, ImageId.ORIG).read(
                parent
            )
            after = PeFunctionReader(db, comparison.recomp_bin, ImageId.RECOMP).read(
                parent
            )
            return before.is_exact(after)

        self.assertTrue(checked())
        self.assertFalse(checked(addend="-0x8"))
        self.assertFalse(checked(scale=0x45))
        self.assertFalse(checked(change=True))
        self.assertFalse(checked(conflict=True))
        self.assertFalse(checked(another_ref=True))


class CleanupTailTests(unittest.TestCase):
    def test_destructor_thunk_only_reaches_independently_verified_cleanup(self):
        body = (5, b"\xe9\0\0\0\0", ((1, 4, "relative", ("symbol", 0x3000, 0)),))
        graph = ((), (1, b"\xc3", ()), ((-1, 0x2200, body),))
        parent = FunctionObject(
            "constructor", 6, b"\x68\0\0\0\0\xc3",
            ((1, 4, "absolute", ("eh", 0x2100, 0, graph)),),
            address=0x1000,
        )
        tails = {0x3000: 0x3005, 0x3005: 0x300A}
        image = CodeImage(bytes.fromhex("e900000000 e9f6ffffff"), 0x3000)
        ranges = list(parent.exact_code_ranges(tails, image))
        self.assertEqual(ranges[-2:], list(tails.items()))
        self.assertEqual(ranges.count((0x3000, 0x3005)), 1)
        self.assertNotIn((0x3005, 0x300A), parent.exact_code_ranges({0x3000: 0x3005}, image))
        call = CodeImage(bytes.fromhex("e800000000 e9f6ffffff"), 0x3000)
        self.assertNotIn((0x3005, 0x300A), parent.exact_code_ranges(tails, call))

    def test_exact_unwind_action_only_covers_its_verified_jump_target(self):
        target, stop = 0x3000, 0x300C

        def covered(code, reference=("symbol", target, 0), verified=True):
            code = bytes.fromhex(code)
            # The last four bytes are the normalized direct transfer operand.
            action = (len(code), code, ((len(code) - 4, 4, "relative", reference),))
            graph = ((), (1, b"\xc3", ()), ((-1, 0x2200, action),))
            parent = FunctionObject(
                "destructor",
                6,
                b"\x68\x00\x00\x00\x00\xc3",
                ((1, 4, "absolute", ("eh", 0x2100, 0, graph)),),
                address=0x1000,
            )
            tails = {0x4000: 0x4010}
            if verified:
                tails[target] = stop
            return list(parent.exact_code_ranges(tails))

        code = "8b4504 e900000000"
        self.assertIn((target, stop), covered(code))
        self.assertNotIn((0x4000, 0x4010), covered(code))
        self.assertNotIn((target, stop), covered(code, verified=False))
        self.assertNotIn((target, stop), covered(code, ("symbol", target, 1)))
        self.assertNotIn((target, stop), covered("e800000000"))
        self.assertNotIn((target, stop), covered("c3 " + code))

    def test_requires_an_unambiguous_nonprimary_inventory_span(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "inventory.csv"
            path.write_text(
                "address,ranges\n"
                "0x1000,0x1000-0x1010 0x2000-0x2008 0x3000-0x3008 0x4000-0x4008\n"
                "0x2000,0x2000-0x2008\n"
                "0x5000,0x5000-0x5010 0x3000-0x3009 0x4000-0x4008\n"
            )
            self.assertEqual(original_chunk_sizes(path), {0x4000: 8})

    def test_rechecks_full_code_before_binding_cleanup_as_a_label(self):
        def verify(rebuilt, chunk_size=3, duplicate_size=None, alias=None, tail="EH cleanup"):
            original = b"\x8b\x01\xc3"
            db = EntityDb()
            comparison = SimpleNamespace(
                _db=db,
                orig_bin=CodeImage(original, 0x1000),
                recomp_bin=CodeImage(rebuilt.ljust(16, b"\xcc"), 0x2000),
            )
            with db.batch() as batch:
                batch.set(
                    ImageId.RECOMP,
                    0x2000,
                    type=EntityType.FUNCTION,
                    size=len(rebuilt),
                    name="folded peer" if alias else "cleanup",
                    symbols=["typed cleanup"] if alias else [],
                )
                if duplicate_size is not None:
                    batch.set(
                        ImageId.RECOMP,
                        0x2008,
                        type=EntityType.FUNCTION,
                        size=duplicate_size,
                        name="cleanup",
                        symbols=["typed cleanup"] if alias else [],
                    )
            ranges = apply_cleanup_tail_pairs(
                comparison,
                {
                    0x1000: {
                        "type": "label",
                        "name": "cleanup",
                        "size": str(len(original)),
                        "evidence": f"{tail} tail; "
                        + (f"PDB symbol {alias}; " if alias else "")
                        + "proven original chunk",
                    }
                },
                {0x1000: chunk_size},
            )
            return ranges, db.get(ImageId.ORIG, 0x1000)

        ranges, label = verify(b"\x8b\x01\xc3")
        self.assertEqual(ranges, [(0x1000, 0x1003)])
        self.assertEqual(label.entity_type, EntityType.LABEL)
        self.assertEqual(label.recomp_addr, 0x2000)
        self.assertEqual(verify(b"\x8b\x02\xc3"), ([], None))
        self.assertEqual(verify(b"\x8b\x01\xc3", chunk_size=4), ([], None))
        self.assertEqual(verify(b"\x8b\x01\xc3", duplicate_size=4)[0], ranges)
        self.assertEqual(verify(b"\x8b\x01\xc3", duplicate_size=3), ([], None))
        self.assertEqual(verify(b"\x8b\x02\xc3", duplicate_size=4), ([], None))
        self.assertEqual(verify(b"\x8b\x01\xc3", alias="typed cleanup")[0], ranges)
        self.assertEqual(verify(b"\x8b\x01\xc3", alias="wrong cleanup"), ([], None))
        self.assertEqual(verify(b"\x8b\x02\xc3", alias="typed cleanup"), ([], None))
        deleting = {"alias": "typed cleanup", "tail": "Deleting destructor"}
        self.assertEqual(verify(b"\x8b\x01\xc3", **deleting)[0], ranges)
        self.assertEqual(verify(b"\x8b\x02\xc3", **deleting), ([], None))
        self.assertEqual(verify(b"\x8b\x01\xc3", chunk_size=4, **deleting), ([], None))
        self.assertEqual(
            verify(b"\x8b\x01\xc3", duplicate_size=4, alias="typed cleanup"),
            ([], None),
        )


class BoundaryTests(unittest.TestCase):
    def extent(self, hexbytes, entries=()):
        return original_extent(
            CodeImage(bytes.fromhex(hexbytes)), 0x1000, {0x1000, *entries}
        )

    def test_both_conditional_paths_extend_past_first_return(self):
        # test eax,eax; jz alternative; mov eax,1; ret; mov eax,2; ret
        self.assertEqual(self.extent("85c0 7406 b801000000 c3 b802000000 c3").size, 16)

    def test_calls_do_not_include_callee_or_trailing_alignment(self):
        result = self.extent("e80b000000 c3 cccccccccccccccccccc b801000000 c3")
        self.assertEqual(result.size, 6)
        self.assertEqual(result.calls, {0x1010})

    def test_tail_jump_stops_at_independently_known_entry(self):
        self.assertEqual(self.extent("eb02 cccc b801000000 c3", {0x1004}).size, 2)

    def test_mid_instruction_branch_is_rejected(self):
        self.assertEqual(self.extent("7401 b801000000 c3").size, 0)

    def test_switch_jump_needs_separate_bounds(self):
        self.assertEqual(self.extent("ff248500200000").reason, "indirect branch")

    def test_guarded_switch_recovers_cases_and_excludes_table(self):
        code = bytes.fromhex(
            "83f801 7713 ff248520100000 b801000000 c3 b802000000 c3 b803000000 c3 cccc"
        )
        image = CodeImage(code + struct.pack("<II", 0x100C, 0x1012))
        self.assertEqual(original_extent(image, 0x1000, {0x1000}).size, 30)
        image.section.characteristics |= 0x80000000
        self.assertEqual(original_extent(image, 0x1000, {0x1000}).size, 0)
        invalid = CodeImage(code + struct.pack("<II", 0x100C, 0x1030))
        self.assertEqual(original_extent(invalid, 0x1000, {0x1000}).size, 0)

    def test_byte_remapped_switch_uses_guarded_index_range(self):
        code = bytes.fromhex(
            "83f902 771a 0fb68130100000 ff248534100000 "
            "b801000000 c3 b802000000 c3 b803000000 c3"
        )
        data = code.ljust(0x30, b"\xcc") + b"\x01\0\x01\xcc"
        image = CodeImage(data + struct.pack("<II", 0x1013, 0x1019))
        self.assertEqual(original_extent(image, 0x1000, {0x1000}).size, 37)

    def test_unreachable_nonpadding_gap_is_rejected(self):
        self.assertEqual(self.extent("eb01 41 c3").reason, "non-padding gap")

    def test_reachable_int3_does_not_hide_following_code(self):
        self.assertEqual(self.extent("cc b801000000 c3").size, 7)

    def test_noreturn_call_includes_one_trap_but_not_alignment(self):
        with patch("tools.build.target_map.noreturn_imports", return_value={0x2000}):
            self.assertEqual(self.extent("ff1500200000 cc cccc").size, 7)
            self.assertEqual(self.extent("ff1500200000 c3 cc").size, 6)

    def test_noreturn_trap_does_not_consume_known_next_entry(self):
        with patch("tools.build.target_map.noreturn_imports", return_value={0x2000}):
            self.assertEqual(self.extent("ff1500200000 cc", {0x1006}).size, 6)

    def test_one_byte_alignment_after_return_is_excluded(self):
        self.assertEqual(self.extent("c3 cc").size, 1)


class ReferencePairingTests(unittest.TestCase):
    @staticmethod
    def image(base, pointers, immediate=1):
        data = b"".join(
            b"\xb8" + struct.pack("<I", pointer) + bytes([0x83, 0xC0, immediate, 0xC3])
            for pointer in pointers
        )
        image = CodeImage(data, base)
        code_section = image.section_for_rva
        data_section = SimpleNamespace(
            virtual_address=0x100, raw_size=0x100, characteristics=0x40000000
        )
        image.section_for_rva = lambda rva: (
            data_section if 0x100 <= rva < 0x200 else code_section(rva)
        )
        image.relocations = {base + index * 9 + 1 for index in range(len(pointers))}
        return image

    def pair(self, original_pointers, rebuilt_pointers, immediate=1):
        original = self.image(0x1000, original_pointers)
        rebuilt = self.image(0x2000, rebuilt_pointers, immediate)
        pairs = [
            (0x1000 + index * 9, 9, 0x2000 + index * 9, 9)
            for index in range(len(original_pointers))
        ]
        with patch(
            "tools.build.bootstrap_matches.relocations",
            side_effect=lambda image: image.relocations,
        ):
            return reference_candidates(original, rebuilt, pairs)

    def test_corresponding_relocation_operands_pair_data(self):
        self.assertEqual(
            self.pair([0x1100], [0x2120]), {(0x1100, 0x2120): {(0x1000, 0)}}
        )

    def test_conflicting_source_or_destination_is_rejected(self):
        self.assertEqual(self.pair([0x1100, 0x1100], [0x2120, 0x2140]), {})
        self.assertEqual(self.pair([0x1100, 0x1120], [0x2120, 0x2120]), {})

    def test_changed_nonaddress_immediate_excludes_parent(self):
        self.assertEqual(self.pair([0x1100], [0x2120], immediate=2), {})

    def test_unique_body_still_requires_corresponding_call_target(self):
        size = 36
        db = EntityDb()
        with db.batch() as batch:
            batch.set(ImageId.RECOMP, 0x2000, type=EntityType.FUNCTION, size=size)
            batch.match(0x1100, 0x2100)
            batch.match(0x1200, 0x2200)

        def caller(base, destination):
            prefix = bytes.fromhex("b801000000") * 6
            relative = destination - (base + len(prefix) + 5)
            return CodeImage(
                prefix + b"\xe8" + struct.pack("<i", relative) + b"\xc3", base
            )

        comparison = SimpleNamespace(_db=db, orig_bin=caller(0x1000, 0x1100))
        entries = [(0x1000, size, "sub_1000")]
        public = {0x2000: ["?Caller@@YAXXZ"]}
        functions = {0x2000: [{"size": size}]}
        comparison.recomp_bin = caller(0x2000, 0x2200)
        self.assertEqual(
            verified_body_pairs(comparison, entries, public, functions, set()), []
        )

        comparison.recomp_bin = caller(0x2000, 0x2100)
        public[0x2000].append("?Other@@YAXXZ")
        self.assertEqual(
            verified_body_pairs(comparison, entries, public, functions, set()), []
        )

        entries[0] = (0x1000, size, "?Caller@@YAXXZ")
        matches = verified_body_pairs(comparison, entries, public, functions, set())
        self.assertEqual(
            [(row.orig_addr, row.recomp_addr) for row in matches], [(0x1000, 0x2000)]
        )

    def test_anchored_code_requires_the_complete_reference_chain(self):
        def make_image(base, last_target):
            def call(address, target):
                return b"\xe8" + struct.pack("<i", target - address - 5) + b"\xc3"

            code = b"".join(
                (
                    call(base, base + 0x10).ljust(0x10, b"\xcc"),
                    call(base + 0x10, base + 0x20).ljust(0x10, b"\xcc"),
                    call(base + 0x20, base + last_target),
                )
            )
            return CodeImage(code, base)

        db = EntityDb()
        with db.batch() as batch:
            batch.set(ImageId.ORIG, 0x1000, type=EntityType.FUNCTION, size=6)
            for offset in (0, 0x10, 0x20):
                batch.set(
                    ImageId.RECOMP, 0x2000 + offset, type=EntityType.FUNCTION, size=6
                )
            batch.match(0x1000, 0x2000)
        entries = [(address, 6, "") for address in (0x1010, 0x1020)]
        publics = {0x2010: ["?First@@YAXXZ"], 0x2020: ["?Second@@YAXXZ"]}
        procedures = {address: [{"size": 6}] for address in publics}

        def targets(last_target):
            comparison = SimpleNamespace(
                _db=db,
                orig_bin=make_image(0x1000, 0x10),
                recomp_bin=make_image(0x2000, last_target),
            )
            return {
                (match.orig_addr, match.recomp_addr)
                for match, _ in anchored_reference_pairs(
                    comparison, entries, {}, publics, procedures, {0x1000}
                )
            }

        self.assertEqual(targets(0x10), {(0x1010, 0x2010), (0x1020, 0x2020)})
        self.assertEqual(targets(0), set())

    def test_anchored_folded_body_needs_two_independent_callers(self):
        db = EntityDb()
        primary, alias = "?Primary@@YAHXZ", "?Alias@@YAHXZ"

        def image(base):
            caller_a = b"\xe8\x1b\0\0\0\xc3".ljust(16, b"\xcc")
            caller_b = b"\xe8\x0b\0\0\0\xc3".ljust(16, b"\xcc")
            return CodeImage(caller_a + caller_b + b"\xb8\x01\0\0\0\xc3", base)

        with db.batch() as batch:
            for offset in (0, 16):
                batch.set(
                    ImageId.ORIG, 0x1000 + offset, type=EntityType.FUNCTION, size=6
                )
                batch.set(
                    ImageId.RECOMP, 0x2000 + offset, type=EntityType.FUNCTION, size=6
                )
                batch.match(0x1000 + offset, 0x2000 + offset)
            batch.set(
                ImageId.RECOMP, 0x2020, type=EntityType.FUNCTION, size=6, symbol=primary
            )
        comparison = SimpleNamespace(
            _db=db, orig_bin=image(0x1000), recomp_bin=image(0x2000)
        )
        arguments = (
            comparison,
            [(0x1020, 6, "")],
            {},
            {0x2020: [primary, alias]},
            {0x2020: [{"size": 6}]},
        )
        self.assertEqual(anchored_reference_pairs(*arguments, {0x1000}), [])
        (pair,) = anchored_reference_pairs(*arguments, {0x1000, 0x1010})
        self.assertEqual((pair[0].orig_addr, pair[0].get("symbol")), (0x1020, primary))

    def test_split_alias_rebinding_needs_exact_body_and_real_caller(self):
        primary, alternate = "?Primary@@YAHXZ", "?Alternate@@YAHXZ"

        def make_image(base, call_target, value, second=b""):
            call = b"\xe8" + struct.pack("<i", call_target - 5) + b"\xc3"
            first = b"\xb8" + struct.pack("<I", value) + b"\xc3"
            return CodeImage(
                call.ljust(16, b"\xcc") + first.ljust(16, b"\xcc") + second, base
            )

        db = EntityDb()
        with db.batch() as batch:
            for offset in (0, 16):
                batch.set(
                    ImageId.ORIG, 0x1000 + offset, type=EntityType.FUNCTION, size=6
                )
                batch.match(0x1000 + offset, 0x2000 + offset)
            for offset in (0, 16, 32):
                batch.set(
                    ImageId.RECOMP, 0x2000 + offset, type=EntityType.FUNCTION, size=6
                )
        previous = {0x3010: [primary, alternate]}
        current = {0x2010: [primary], 0x2020: [alternate]}
        frozen = {
            0x1000: {"symbol": "?Caller@@YAXXZ", "type": "function"},
            0x1010: {"symbol": primary, "type": "function"},
        }

        def select(call_target, value):
            comparison = SimpleNamespace(
                _db=db,
                orig_bin=make_image(0x1000, 16, 1),
                recomp_bin=make_image(
                    0x2000, call_target, 2, b"\xb8" + struct.pack("<I", value) + b"\xc3"
                ),
            )
            with patch("tools.build.bootstrap_matches.exception_label_pairs"):
                return split_alias_replacements(comparison, previous, current, frozen)

        self.assertEqual(select(32, 1), {0x1010: (alternate, 1)})
        self.assertEqual(select(16, 1), {})
        self.assertEqual(select(32, 3), {})

    def test_stale_fold_rebind_needs_two_callers_and_complete_code(self):
        primary = "?Primary@@YAHXZ"

        def image(base, value, extra=b""):
            first = b"\xe8\x1b\0\0\0\xc3".ljust(16, b"\xcc")
            second = b"\xe8\x0b\0\0\0\xc3".ljust(16, b"\xcc")
            callee = (b"\xb8" + struct.pack("<I", value) + b"\xc3").ljust(16, b"\xcc")
            return CodeImage(first + second + callee + extra, base)

        db = EntityDb()
        with db.batch() as batch:
            for i in (0, 16):
                batch.set(ImageId.ORIG, 0x1000 + i, type=EntityType.FUNCTION, size=6)
                batch.set(ImageId.RECOMP, 0x2000 + i, type=EntityType.FUNCTION, size=6)
                batch.match(0x1000 + i, 0x2000 + i)
            batch.set(ImageId.ORIG, 0x1030, type=EntityType.FUNCTION, size=6)
            batch.set(
                ImageId.RECOMP, 0x2020, type=EntityType.FUNCTION, size=6, symbol=primary
            )
            batch.match(0x1030, 0x2020)
        c = SimpleNamespace(
            _db=db,
            orig_bin=image(0x1000, 1, b"\xb8\x02\0\0\0\xc3"),
            recomp_bin=image(0x2000, 1),
        )
        rows = {
            0x1000: {},
            0x1010: {},
            0x1030: {"evidence": "2 co-located PDB public aliases"},
        }
        publics = {0x2020: [primary, "?Alias@@YAHXZ"]}
        arguments = (c, publics, {0x1020: 6})
        [(match, stale, callers)] = stale_alias_bindings(*arguments, rows)
        self.assertEqual((match.orig_addr, stale, callers), (0x1020, 0x1030, 2))
        rows.pop(0x1010)
        self.assertEqual(stale_alias_bindings(*arguments, rows), [])
        rows[0x1010] = {}
        c.recomp_bin = image(0x2000, 3)
        self.assertEqual(stale_alias_bindings(*arguments, rows), [])

    def test_relocation_aware_switch_checks_remapping_data(self):
        def make_image(base, indices):
            prefix = bytes.fromhex("83f902 771a 0fb681")
            code = (
                prefix
                + struct.pack("<I", base + 0x30)
                + b"\xff\x24\x85"
                + struct.pack("<I", base + 0x34)
                + bytes.fromhex("b801000000 c3 b802000000 c3 b803000000 c3")
            )
            data = code.ljust(0x30, b"\xcc") + indices + b"\xcc"
            image = CodeImage(data + struct.pack("<II", base + 0x13, base + 0x19), base)
            image.relocations = {base + 8, base + 15}
            return image

        db = EntityDb()
        match = ReccmpMatch(0x1000, 0x2000, {"orig_size": 37, "recomp_size": 37})
        original = PeFunctionReader(db, make_image(0x1000, b"\1\0\1"), ImageId.ORIG)
        rebuilt = PeFunctionReader(db, make_image(0x2000, b"\1\0\1"), ImageId.RECOMP)
        changed = PeFunctionReader(db, make_image(0x2000, b"\0\1\1"), ImageId.RECOMP)
        self.assertTrue(original.read(match).is_exact(rebuilt.read(match)))
        self.assertFalse(original.read(match).is_exact(changed.read(match)))

    def test_register_bound_and_scheduled_switch_remap(self):
        db = EntityDb()
        with db.batch() as batch:
            batch.set(ImageId.ORIG, 0x1100, type=EntityType.DATA, size=4)
            batch.set(ImageId.RECOMP, 0x2100, type=EntityType.DATA, size=4)
            batch.match(0x1100, 0x2100)

        def image(base, *, bound=0xBB, load=0x35, remap=b"\1\0\1"):
            # mov ebx,2 / cmp ecx,ebx / ja default / movzx eax,[ecx+remap]
            # mov esi,[global] / jmp [eax*4+table]
            code = (
                bytes([bound]) + bytes.fromhex("02000000 39d9 771a 0fb681")
                + struct.pack("<I", base + 48)
                + bytes([0x8B, load])
                + struct.pack("<I", base + 0x100)
                + bytes.fromhex("ff2485")
                + struct.pack("<I", base + 40)
                + bytes.fromhex("31c0 c3 33c0 c3 33c0 c3 cc cc")
            )
            result = CodeImage(
                code + struct.pack("<II", base + 29, base + 32) + remap, base
            )
            result.relocations = {base + n for n in (12, 18, 25, 40, 44)}
            return result

        match = ReccmpMatch(0x1000, 0x2000, {"orig_size": 51, "recomp_size": 51})
        original = PeFunctionReader(db, image(0x1000), ImageId.ORIG).read(match)

        def rebuilt(**kwargs):
            return PeFunctionReader(db, image(0x2000, **kwargs), ImageId.RECOMP).read(match)

        self.assertEqual(original.size, 38)
        self.assertTrue(original.is_exact(rebuilt()))
        self.assertFalse(original.is_exact(rebuilt(remap=b"\0\1\1")))
        self.assertEqual(rebuilt(bound=0xBA).size, 51)  # EDX instead of EBX
        self.assertEqual(rebuilt(load=0x05).size, 51)  # overwrites EAX

    def test_pdb_switch_extent_keeps_code_and_table_evidence_separate(self):
        def make_image(base, slots, padding=b"\xcc\xcc", marked=True):
            prefix = bytes.fromhex("83f801 7713 ff2485")
            code = (
                prefix
                + struct.pack("<I", base + 0x20)
                + bytes.fromhex("b801000000 c3 b802000000 c3 b803000000 c3")
            )
            data = code + padding + struct.pack("<II", *(base + ofs for ofs in slots))
            image = CodeImage(data, base)
            image.relocations = {base + 8, base + 0x20}
            if marked:
                image.relocations.add(base + 0x24)
            return image

        db = EntityDb()
        match = ReccmpMatch(0x1000, 0x2000, {"orig_size": 30, "recomp_size": 40})

        def read_rebuilt(slots, **kwargs):
            image = make_image(0x2000, slots, **kwargs)
            return PeFunctionReader(db, image, ImageId.RECOMP).read(match)

        original = PeFunctionReader(
            db, make_image(0x1000, (12, 18)), ImageId.ORIG
        ).read(match)
        rebuilt = read_rebuilt((12, 18))
        self.assertTrue(original.is_exact(rebuilt))
        self.assertEqual((original.size, rebuilt.size), (30, 30))
        self.assertEqual((original.display_size, rebuilt.display_size), (40, 40))
        self.assertTrue(original.is_exact(read_rebuilt((12, 18), padding=b"\x8b\xff")))
        self.assertFalse(original.is_exact(read_rebuilt((18, 12))))
        self.assertFalse(original.is_exact(read_rebuilt((12, 18), marked=False)))
        self.assertFalse(original.is_exact(read_rebuilt((12, 18), padding=b"\x41\x41")))

    def test_pdb_switch_tail_with_unreachable_instructions_needs_proven_terminal(self):
        def make_image(base, gap, terminal=b"\xc3", *, marked=True):
            guard_displacement = 0x13 + len(gap)
            code = (
                bytes.fromhex("83f801 77")
                + bytes([guard_displacement])
                + bytes.fromhex("ff2485")
                + struct.pack("<I", base + 0x20)
                + bytes.fromhex("b801000000 c3")
                + gap
                + bytes.fromhex("b802000000 c3 b803000000")
                + terminal
            )
            image = CodeImage(
                code.ljust(0x20, b"\xcc") + struct.pack("<II", base + 12, base + 18 + len(gap)),
                base,
            )
            image.relocations = {base + 8, base + 0x20}
            if marked:
                image.relocations.add(base + 0x24)
            return image

        db = EntityDb()
        match = ReccmpMatch(0x1000, 0x2000, {"orig_size": 32, "recomp_size": 40})
        stock = make_image(0x1000, b"\x40\x40")
        self.assertEqual(
            original_extent(stock, 0x1000, set()).reason, "non-padding gap"
        )
        original = PeFunctionReader(db, stock, ImageId.ORIG).read(match)

        def rebuilt(gap=b"\x40", **kwargs):
            return PeFunctionReader(
                db, make_image(0x2000, gap, **kwargs), ImageId.RECOMP
            ).read(match)

        self.assertTrue(original.is_exact(rebuilt(b"\x40\x40")))
        shorter = rebuilt()
        self.assertEqual((shorter.size, shorter.display_size), (31, 40))
        self.assertEqual(shorter.normalized_data[18:19], b"\x40")
        self.assertEqual(shorter.relocations, ((8, 4, "absolute", ("switch", (12, 19))),))
        self.assertFalse(original.is_exact(shorter))

        # The jump in the otherwise unreachable gap targets the first slot.
        self.assertEqual(rebuilt(b"\xeb\x0c").size, 40)
        self.assertEqual(rebuilt(terminal=b"\x90").size, 40)
        self.assertEqual(rebuilt(marked=False).size, 40)

    def test_rebuilt_padding_cannot_steal_resolved_entry_or_reachable_trap(self):
        def rebuilt(hexbytes, entry=None):
            db = EntityDb()
            if entry is not None:
                with db.batch() as batch:
                    batch.set(ImageId.RECOMP, entry, type=EntityType.FUNCTION, size=1)
            image = CodeImage(bytes.fromhex(hexbytes), 0x2000)
            match = ReccmpMatch(0x1000, 0x2000, {"recomp_size": len(image.data)})
            return PeFunctionReader(db, image, ImageId.RECOMP).read(match).size

        self.assertEqual(rebuilt("b801000000 c3 cc"), 6)
        self.assertEqual(rebuilt("b801000000 c3 cc", entry=0x2006), 7)
        self.assertEqual(rebuilt("7401 c3 cc"), 4)
        with patch("tools.build.target_map.noreturn_imports", return_value={0x3000}):
            self.assertEqual(rebuilt("ff1500300000 cc cc"), 7)

    def test_static_throw_padding_requires_paired_identity_and_unreachable_trap(self):
        def rebuilt(symbol, *, paired=True, prefix=b"", trap_entry=False):
            db = EntityDb()
            with db.batch() as batch:
                batch.set(
                    ImageId.RECOMP, 0x2100, type=EntityType.FUNCTION,
                    size=10, symbol=symbol,
                )
                if paired:
                    batch.set(ImageId.ORIG, 0x1100, type=EntityType.FUNCTION, size=10)
                    batch.match(0x1100, 0x2100)
                if trap_entry:
                    batch.set(
                        ImageId.RECOMP, 0x2000 + len(prefix) + 5,
                        type=EntityType.FUNCTION, size=1,
                    )
            code = prefix + b"\xe8" + struct.pack("<i", 0xfb - len(prefix)) + b"\xcc"
            match = ReccmpMatch(
                0x1000, 0x2000, {"orig_size": len(code) - 1, "recomp_size": len(code)}
            )
            return PeFunctionReader(db, CodeImage(code, 0x2000), ImageId.RECOMP).read(match)

        symbol = "?_Xlength_error@std@@YAXPBD@Z"
        self.assertEqual(rebuilt(symbol).size, 5)
        self.assertEqual(rebuilt(symbol, paired=False).size, 6)
        self.assertEqual(rebuilt("?ReturningFunction@@YAXPBD@Z").size, 6)
        self.assertEqual(rebuilt(symbol, trap_entry=True).size, 6)
        self.assertEqual(rebuilt(symbol, prefix=b"\x75\x05").size, 8)

    def test_catch_discovery_uses_only_the_verified_parent_bound(self):
        throw = bytes.fromhex("ff1500300000")
        match = ReccmpMatch(0x1000, 0x2000, {"orig_size": 6, "recomp_size": 7})
        info = object()
        with (
            patch("tools.build.target_map.noreturn_imports", return_value={0x3000}),
            patch("tools.build.bootstrap_matches.catch_handler_layout") as discover,
        ):
            for code, size in (
                (throw + b"\xcc", 6),
                (bytes.fromhex("ff1500400000 cc"), 7),
                (bytes.fromhex("eb04 ff d0 90 90 cc"), 7),
            ):
                reader = PeFunctionReader(EntityDb(), CodeImage(code, 0x2000), ImageId.RECOMP)
                parent_catch_layout(reader, info, match)
                discover.assert_called_with(reader, info, (0x2000, size))

    def test_explicit_stock_switch_requires_exact_complete_tail(self):
        def make_image(base, targets=(7, 13), fixups=True, padding=b"\xcc"):
            code = (
                bytes.fromhex("ff2485")
                + struct.pack("<I", base + 20)
                + bytes.fromhex("b801000000 c3 b802000000 c3")
                + padding
            )
            image = CodeImage(
                code + struct.pack("<II", *(base + offset for offset in targets)), base
            )
            image.relocations = {base + 3, base + 20}
            if fixups:
                image.relocations.add(base + 24)
            return image

        def layouts(proof):
            return stock_switch_slots(
                {
                    0x1000: {
                        "type": "function",
                        "symbol": "?method@X@@QAEXXZ",
                        "evidence": "stock; stock IDA switch slots " + proof,
                    }
                }
            )

        db = EntityDb()
        match = ReccmpMatch(0x1000, 0x2000, {"orig_size": 19, "recomp_size": 28})
        verified = layouts("0x3/0x1014/2")
        original = PeFunctionReader(
            db, make_image(0x1000), ImageId.ORIG, switch_slots=verified
        ).read(match)

        def rebuilt(slots=verified, **kwargs):
            return PeFunctionReader(
                db, make_image(0x2000, **kwargs), ImageId.RECOMP, switch_slots=slots
            ).read(match)

        self.assertTrue(original.is_exact(rebuilt()))
        self.assertEqual(rebuilt().size, 19)
        self.assertFalse(original.is_exact(rebuilt(targets=(13, 7))))
        self.assertFalse(original.is_exact(rebuilt(targets=(8, 13))))
        self.assertFalse(original.is_exact(rebuilt(fixups=False)))
        self.assertFalse(original.is_exact(rebuilt(padding=b"\x41")))
        self.assertFalse(original.is_exact(rebuilt(layouts("0x3/0x1014/1"))))
        self.assertFalse(original.is_exact(rebuilt(layouts("0x3/0x1018/2"))))
        self.assertEqual(layouts("0x3/0x1014/2 0x6/0x1014/2"), {})
        code_only = ReccmpMatch(0x1000, 0x2000, {"orig_size": 19, "recomp_size": 19})
        truncated = PeFunctionReader(
            db,
            make_image(0x2000),
            ImageId.RECOMP,
            switch_slots=layouts("0x3/0x1014/1"),
        ).read(code_only)
        self.assertFalse(original.is_exact(truncated))

    def test_explicit_switch_remap_requires_identical_valid_byte_selectors(self):
        def read(side, remap=b"\0\1\1\0", index=0x88, missing=None, count=4):
            base = 0x1000 if side == ImageId.ORIG else 0x2000
            code = (
                bytes([0x0F, 0xB6, index])
                + struct.pack("<I", base + 28)
                + bytes.fromhex("ff248d")
                + struct.pack("<I", base + 20)
                + bytes.fromhex("32c0 c3 b001 c3")
            )
            image = CodeImage(
                code + struct.pack("<II", base + 14, base + 17) + remap, base
            )
            image.relocations = {base + n for n in (3, 10, 20, 24) if n != missing}
            rows = {
                0x1000: {
                    "type": "function",
                    "symbol": "?method@X@@QAEXXZ",
                    "evidence": f"stock; stock IDA switch slots 0xa/0x1014/2/{count}",
                }
            }
            return PeFunctionReader(
                db, image, side, switch_slots=stock_switch_slots(rows)
            ).read(match)

        db = EntityDb()
        match = ReccmpMatch(0x1000, 0x2000, {"orig_size": 20, "recomp_size": 32})
        before = read(ImageId.ORIG)
        self.assertTrue(before.is_exact(read(ImageId.RECOMP)))
        for change in (
            {"remap": b"\0\0\1\0"},
            {"remap": b"\0\1\2\0"},
            {"index": 0x90},
            {"missing": 3},
            {"count": 3},
            {"count": 5},
        ):
            with self.subTest(change=change):
                self.assertFalse(before.is_exact(read(ImageId.RECOMP, **change)))
        self.assertFalse(read(ImageId.ORIG, count=3).is_exact(read(ImageId.RECOMP, count=3)))

    def test_explicit_switch_tail_still_requires_identical_guarded_remap(self):
        def image(base, remap):
            code = (
                bytes.fromhex("83f901 771b 0fb681")
                + struct.pack("<I", base + 48)
                + bytes.fromhex("ff2485")
                + struct.pack("<I", base + 40)
                + bytes.fromhex("ff2485")
                + struct.pack("<I", base + 52)
                + bytes.fromhex("b801000000 c3 b802000000 c3 cc cc")
            )
            tables = (
                struct.pack("<II", base + 19, base + 32)
                + remap
                + b"\xcc\xcc"
                + struct.pack("<II", base + 26, base + 32)
            )
            result = CodeImage(code + tables, base)
            result.relocations = {base + n for n in (8, 15, 22, 40, 44, 52, 56)}
            return result

        db = EntityDb()
        match = ReccmpMatch(0x1000, 0x2000, {"orig_size": 38, "recomp_size": 60})
        slots = {0x1000: {22: (52, 2)}}
        before = PeFunctionReader(
            db, image(0x1000, b"\0\1"), ImageId.ORIG, switch_slots=slots
        ).read(match)
        for indices, exact in ((b"\0\1", True), (b"\1\0", False)):
            after = PeFunctionReader(
                db, image(0x2000, indices), ImageId.RECOMP, switch_slots=slots
            ).read(match)
            self.assertEqual(before.is_exact(after), exact)

    def test_byte_coverage_deduplicates_ranges_and_requires_resolved_references(self):
        body = b"\xe8" + bytes(4) + b"\xc3"
        instructions = ((0, 5), (5, 1))
        original = FunctionObject(
            "test",
            6,
            body,
            ((1, 4, "relative", ("symbol", 0x3000, 0)),),
            address=0x1000,
            instructions=instructions,
        )
        unresolved = FunctionObject(
            "test",
            6,
            body,
            ((1, 4, "relative", None),),
            unresolved_relocations=(1,),
            address=0x2000,
            instructions=instructions,
        )
        self.assertEqual(
            list(original.matching_instruction_ranges(unresolved)), [(0x1005, 0x1006)]
        )
        self.assertEqual(union_size([(0x1000, 0x1006), (0x1002, 0x1009)]), 9)


class ExceptionMetadataTests(unittest.TestCase):
    def test_map_cleanup_requires_identical_destructors_and_member_actions(self):
        for side, member, owner in (
            (ImageId.RECOMP, 0x700, "??1GJoshua@SDK@@AAE@XZ$24"),
            (ImageId.ORIG, 0x84, "??0GHotkeysController@GManager@GUI@SDK@@AAE@XZ$3"),
            (ImageId.ORIG, 0x84, "??0GHotkeysController@GManager@GUI@SDK@@AAE@ABV0123@@Z$3"),
        ):
            with self.subTest(owner=owner):
                self.check_map_cleanup(side, member, "__unwindfunclet$" + owner)

    def check_map_cleanup(self, side, member, label):
        db = EntityDb()
        common = "??1?$map@HHU?$less@H@std@@"
        folded = side == ImageId.ORIG
        with db.batch() as batch:
            for image, base in zip(ImageId, (0x1000, 0x2000)):
                symbols = [common]
                if image == ImageId.RECOMP and folded:
                    symbols.append(HOTKEY_MAP_DTOR)
                batch.set(image, base + 0x40, type=EntityType.FUNCTION, size=3,
                          symbol=common, symbols=symbols)
            batch.match(0x1040, 0x2040)
            if folded:
                batch.set(side, 0x1080, type=EntityType.FUNCTION, size=3)
            else:
                batch.set(side, 0x2080, type=EntityType.FUNCTION, size=3,
                          symbol=PLAYER_MAP_DTOR, symbols=[PLAYER_MAP_DTOR])

        def image(base, target):
            data = bytearray(0x100)
            data[:10] = bytes.fromhex("8b45e8 0500000000 50e8")
            struct.pack_into("<I", data, 4, member)
            struct.pack_into("<iB", data, 10, target - 14, 0xC3)
            data[0x40:0x43] = data[0x80:0x83] = bytes.fromhex("c20400")
            return CodeImage(data, base)

        old = image(0x1000, 0x80 if folded else 0x40)
        new = image(0x2000, 0x40 if folded else 0x80)

        def verify(symbol=label):
            readers = PeFunctionReader(db, old, ImageId.ORIG), PeFunctionReader(db, new, ImageId.RECOMP)
            action = ReccmpMatch(0x1000, 0x2000, dict(orig_size=15, recomp_size=15, symbol=symbol))
            left, right = (reader.read(action) for reader in readers)
            self.assertFalse(left.is_exact(right))
            if folded:
                return map_member_cleanup(readers, action, side, left).is_exact(right)
            return left.is_exact(map_member_cleanup(readers, action, side, right))

        self.assertTrue(verify())
        self.assertFalse(verify(label.replace("??", "??Other")))
        for image, offset in ((old, 0x41), (new, 0x41), (old if folded else new, 0x81), (new, 4)):
            image.data[offset] ^= 1
            self.assertFalse(verify())
            image.data[offset] ^= 1
        old.data[4] = new.data[4] = 0x20
        self.assertFalse(verify())
        self.assertFalse(db.get(side, 0x1080 if folded else 0x2080, exact=True).matched)

    def test_folded_wrapper_needs_its_own_labels_and_identical_cleanup(self):
        owner = "?Owner@@YAXXZ"
        db = EntityDb()
        readers = []
        with db.batch() as batch:
            for side, base in zip(ImageId, (0x1000, 0x2000)):
                data = bytearray(0x400)
                data[:8] = b"\x6a\xff\x68" + struct.pack("<I", base + 0x100) + b"\xc3"
                data[0xF9:0x100] = bytes.fromhex("8b4d04 83c110 c3")
                data[0x100:0x11B] = (
                    bytes.fromhex("8b542408 8d42f8 8b4af4 33c8 e8")
                    + struct.pack("<iBiBi", 0x180 - 0x111, 0xB8, base + 0x300, 0xE9, 0x190 - 0x11B)
                )
                struct.pack_into("<iI", data, 0x2F8, -1, base + 0xF9)
                struct.pack_into("<9I", data, 0x300, 0x19930522, 1, base + 0x2F8, 0, 0, 0, 0, 0, 1)
                image = CodeImage(data, base)
                image.relocations = {base + i for i in (3, 0x112, 0x2FC, 0x308)}
                image.get_const_regions = image.get_code_regions = (
                    lambda image=image: [SimpleNamespace(data=image.data, addr=image.image_base)]
                )
                readers.append(PeFunctionReader(db, image, side))
            for offset, kind, symbol, size in (
                (0, EntityType.FUNCTION, owner, 8),
                (0x180, EntityType.FUNCTION, "@__security_check_cookie@4", 1),
                (0x190, EntityType.IMPORT_THUNK, "___CxxFrameHandler3", 1),
                (0x100, EntityType.LABEL, "__ehhandler$" + owner, 27),
                (0xF9, EntityType.LABEL, "__unwindfunclet$" + owner + "$0", 7),
                (0x2F8, EntityType.DATA, "__unwindmap$" + owner, 8),
                (0x300, EntityType.DATA, "__ehfuncinfo$" + owner, 36),
            ):
                stock = 0x1000 + offset + (0x40 if symbol.startswith("__") and "$" in symbol else 0)
                batch.set(ImageId.ORIG, stock, type=kind, size=size)
                batch.set(ImageId.RECOMP, 0x2000 + offset, type=kind, size=size,
                          symbol=symbol, symbols=[symbol])
                batch.match(stock, 0x2000 + offset)
        graphs = ExceptionGraphReader(db, readers)
        for reader in readers:
            reader.exceptions = graphs
        parent = db.get(ImageId.ORIG, 0x1000, exact=True)
        left, right = (reader.read(parent) for reader in readers)
        self.assertFalse(left.is_exact(right))

        def verify(symbol):
            a, b = folded_handler_pair(readers, parent, left, right, symbol)
            return a.is_exact(b)

        self.assertTrue(verify(owner))
        self.assertFalse(verify("?Other@@YAXXZ"))
        readers[0].image.data[0xFE] = 0x14
        self.assertFalse(verify(owner))
        self.assertEqual(db.get(ImageId.RECOMP, 0x2100, exact=True).orig_addr, 0x1140)

    def test_vc10_unwind_header_and_state_edges(self):
        header = struct.pack("<9I", 0x19930522, 2, 0x2030, 0, 0, 0, 0, 0, 1)
        data = header.ljust(0x30, b"\0") + struct.pack("<iIiI", -1, 0x1100, 0, 0x1110)
        records = list(find_funcinfo_in_buffer(data, 0x2000))
        self.assertEqual(len(records), 1)
        self.assertEqual(records[0].size, 36)
        self.assertEqual(tuple(records[0].unwinds), ((-1, 0x1100), (0, 0x1110)))
        self.assertEqual(list(find_funcinfo_in_buffer(data[:-1], 0x2000)), [])
        invalid = data[:-8] + struct.pack("<iI", 2, 0x1110)
        self.assertEqual(list(find_funcinfo_in_buffer(invalid, 0x2000)), [])

    def test_gs_wrapper_is_part_of_handler_entry(self):
        image = CodeImage(bytes.fromhex("8b542408 8d42f4 b800200000 e900000000"))
        info = FuncInfo(0x2000, ())
        self.assertEqual(handler_funcinfo(image, 0x1000, {0x1007: info}), (17, info))

    def test_pdb_labels_do_not_become_functions_or_inferred_extents(self):
        parser = CvdumpParser()
        parser.publics.append(
            PublicsEntry("S_LABEL32", 1, 0x20, 0, "__ehhandler$?Owner@@YAXXZ")
        )
        node = CvdumpAnalysis(parser).nodes[0]
        self.assertEqual(node.node_type, EntityType.LABEL)
        self.assertEqual(node.size(), 0)

    def test_duplicate_native_eh_labels_follow_canonical_parent_prologue(self):
        owner = "?GetString@Owner@@QAEHXZ"
        handler = "__ehhandler$" + owner
        cleanup = "__unwindfunclet$" + owner + "$0"

        def node(offset, name, kind):
            return CvdumpNode(
                section=1,
                offset=offset,
                decorated_name=name,
                decorated_aliases=[name],
                node_type=kind,
                confirmed_size=8,
            )

        nodes = [
            node(0x10, owner, EntityType.FUNCTION),
            node(0x20, "__sp2_native_" + owner, EntityType.FUNCTION),
            node(0x80, handler, EntityType.LABEL),
            node(0x90, handler, EntityType.LABEL),
            node(0xA0, cleanup, EntityType.LABEL),
            node(0xB0, cleanup, EntityType.LABEL),
        ]
        image = SimpleNamespace(
            get_abs_addr=lambda section, offset: 0x1000 + offset,
            is_valid_section=lambda section: section == 1,
        )
        info = SimpleNamespace(unwinds=[SimpleNamespace(action_addr=0x10A0)])
        with patch(
            "reccmp.analysis.funcinfo.function_eh_handler",
            return_value=(0x1080, 10, info),
        ) as read_handler:
            disambiguate_eh_labels(nodes, image, {})
        read_handler.assert_called_once_with(image, 0x1010, 8, {})
        self.assertEqual(nodes[2].decorated_name, handler)
        self.assertEqual(nodes[3].decorated_name, "__sp2_native_" + handler)
        self.assertEqual(nodes[4].decorated_name, cleanup)
        self.assertEqual(nodes[5].decorated_name, "__sp2_native_" + cleanup)


class FixedMapComparisonTests(unittest.TestCase):
    def test_local_globals_can_be_uniquely_qualified_by_pe_section(self):
        parser = CvdumpParser()
        parser.globals.extend(
            GdataEntry(section, offset, CvdumpTypeKey(0x74), "color", False)
            for section, offset in ((2, 0x10), (2, 0x20), (3, 0x10))
        )
        self.assertEqual(
            [node.decorated_name for node in CvdumpAnalysis(parser).nodes],
            [None, None, "color___section3"],
        )

    def test_duplicate_local_statics_follow_canonical_pdb_procedure(self):
        symbol = "?Qty@GUnit@SP2@@QBEIXZ"
        name = "SP2::GUnit::Qty"
        static = "roundoffset___" + name

        def locals_from_pdb(canonical, native_data=0x20):
            parser = CvdumpParser()
            for owner, code_offset, data_offset in (
                (symbol, 0x10, 0x40),
                ("__sp2_native_" + symbol, 0x30, native_data),
            ):
                if owner == symbol and not canonical:
                    continue
                parser.publics.append(PublicsEntry("S_PUB32", 1, code_offset, 0, owner))
                variable = LdataEntry(
                    2, data_offset, CvdumpTypeKey(0x41), "roundoffset"
                )
                parser.symbols_parser.symbols.append(
                    SymbolsEntry(
                        "S_GPROC32",
                        1,
                        code_offset,
                        8,
                        CvdumpTypeKey(0),
                        name,
                        static_variables=[variable],
                    )
                )
            return {
                node.offset: node.decorated_name
                for node in CvdumpAnalysis(parser).nodes
                if node.section == 2
            }

        self.assertEqual(locals_from_pdb(False), {0x20: static})
        self.assertEqual(locals_from_pdb(True, 0x40), {0x40: static})
        self.assertEqual(
            locals_from_pdb(True), {0x20: "__sp2_native_" + static, 0x40: static}
        )

    def test_source_marker_filter_keeps_indented_and_lowercase_markers(self):
        for marker in ("// FUNCTION: CLIENT 0x1000", "  // function: client 0x1000"):
            files = [
                TextFile(Path("empty.cpp"), "int unrelated() { return 1; }\n"),
                TextFile(
                    Path("mapped.cpp"), marker + "\nint mapped()\n{\n return 1;\n}\n"
                ),
            ]
            code = DecompCodebase(files, "CLIENT")
            self.assertEqual(
                [row.offset for row in code.iter_line_functions()], [0x1000]
            )

    @staticmethod
    def compare(original, rebuilt):
        db = EntityDb()
        for side, base, size in (
            (ImageId.ORIG, 0x1000, len(original)),
            (ImageId.RECOMP, 0x2000, len(rebuilt)),
        ):
            with db.batch() as batch:
                batch.set(
                    side,
                    base,
                    name="mapped_function",
                    type=EntityType.FUNCTION,
                    size=size,
                )
                batch.set(
                    side,
                    base + 0x100,
                    name="first_callee",
                    type=EntityType.FUNCTION,
                    size=1,
                )
                batch.set(
                    side,
                    base + 0x200,
                    name="second_callee",
                    type=EntityType.FUNCTION,
                    size=1,
                )
        db.bulk_match([(0x1000, 0x2000), (0x1100, 0x2100), (0x1200, 0x2200)])
        match = next(row for row in db.get_matches() if row.orig_addr == 0x1000)
        comparator = FunctionComparator(
            db,
            LinesDb(),
            CodeImage(original),
            CodeImage(rebuilt, 0x2000),
            lambda *_: None,
        )
        return comparator.compare_function(match), match

    def test_changed_immediate_keeps_pair_and_reduces_score(self):
        baseline, _ = self.compare(
            bytes.fromhex("b801000000 c3"), bytes.fromhex("b801000000 c3")
        )
        changed, match = self.compare(
            bytes.fromhex("b801000000 c3"), bytes.fromhex("b802000000 c3")
        )
        self.assertEqual(baseline.match_ratio, 1)
        self.assertEqual((match.orig_addr, match.recomp_addr), (0x1000, 0x2000))
        self.assertLess(changed.match_ratio, 1)
        self.assertFalse(changed.is_effective_match)

    def test_changed_named_call_target_reduces_score(self):
        call = lambda displacement: b"\xe8" + struct.pack("<i", displacement) + b"\xc3"
        baseline, _ = self.compare(call(0xFB), call(0xFB))
        changed, match = self.compare(call(0xFB), call(0x1FB))
        self.assertEqual(baseline.match_ratio, 1)
        self.assertEqual((match.orig_addr, match.recomp_addr), (0x1000, 0x2000))
        self.assertLess(changed.match_ratio, 1)
        self.assertFalse(changed.is_effective_match)

    def test_original_extent_is_independent_of_rebuilt_length(self):
        result, _ = self.compare(
            bytes.fromhex("b801000000 83c001 c3"), bytes.fromhex("b801000000 c3")
        )
        self.assertEqual(len(result.diff.orig_inst), 3)
        self.assertEqual(len(result.diff.recomp_inst), 2)
        self.assertLess(result.match_ratio, 1)

    def test_reachable_int3_does_not_hide_changed_instructions(self):
        result, _ = self.compare(
            bytes.fromhex("cc b801000000 c3"), bytes.fromhex("cc b802000000 c3")
        )
        self.assertLess(result.match_ratio, 1)
        self.assertFalse(result.is_effective_match)

    def test_private_symbol_tracks_checkout_id_and_preserves_overload(self):
        symbol = "?Run@Worker@?A0x1234abcd@@QAEXH@Z"
        renamed = symbol.replace("1234abcd", "8765dcba")
        db = EntityDb()
        with db.batch() as batch:
            batch.set(ImageId.ORIG, 0x1000, type=EntityType.FUNCTION, symbol=symbol)
            batch.set(
                ImageId.RECOMP, 0x2000, type=EntityType.FUNCTION,
                symbol=renamed.replace("XH@Z", "XM@Z"),
            )
            batch.set(ImageId.RECOMP, 0x3000, type=EntityType.FUNCTION, symbol=renamed)
        scopes = match_symbols(db)
        self.assertEqual(scopes, {"?A0x1234abcd": "?A0x8765dcba"})
        self.assertEqual(
            remap_private_scopes(f"PDB symbol {symbol}{symbol}", scopes),
            f"PDB symbol {renamed}{renamed}",
        )
        self.assertEqual(
            [(row.orig_addr, row.recomp_addr) for row in db.get_matches()],
            [(0x1000, 0x3000)],
        )

    def test_private_symbols_reject_ambiguous_split_or_merged_scopes(self):
        def private(name, scope):
            return f"?{name}@?A0x{scope:08x}@@YAXXZ"

        for original, rebuilt in (
            ([private("Run", 1)], [private("Run", 2), private("Run", 3)]),
            ([private("Run", 1)], [private("End", 1), private("Run", 2)]),
            ([private("Run", 1), private("End", 1)], [private("Run", 2), private("End", 3)]),
            ([private("Run", 1), private("End", 2)], [private("Run", 3), private("End", 3)]),
        ):
            with self.subTest(original=original, rebuilt=rebuilt):
                db = EntityDb()
                with db.batch() as batch:
                    for image, names in ((ImageId.ORIG, original), (ImageId.RECOMP, rebuilt)):
                        for address, name in enumerate(names, 0x1000):
                            batch.set(image, address, type=EntityType.FUNCTION, symbol=name)
                self.assertEqual(match_symbols(db), {})
                self.assertEqual(list(db.get_matches()), [])

    def test_long_symbols_with_same_prefix_keep_exact_identity(self):
        first, second = "?" + "A" * 255 + "First", "?" + "A" * 255 + "Second"
        db = EntityDb()
        with db.batch() as batch:
            batch.set(
                ImageId.ORIG, 0x1000, type=EntityType.FUNCTION, symbol=second, size=1
            )
            batch.set(
                ImageId.RECOMP, 0x2000, type=EntityType.FUNCTION, symbol=first, size=1
            )
            batch.set(
                ImageId.RECOMP, 0x3000, type=EntityType.FUNCTION, symbol=second, size=1
            )
        match_symbols(db, truncate=False)
        self.assertEqual(
            [(row.orig_addr, row.recomp_addr) for row in db.get_matches()],
            [(0x1000, 0x3000)],
        )

    def test_rtti_slot_uses_owner_method_after_icf_aliases_split(self):
        width = "?Width@GImage2DGeneric@Hector@@UBEIXZ"
        aliases = [
            "?CountryId@GPoliticalParty@SP2@@QBEIXZ",
            "?MasterAttacking@GWar@SP2@@QBEIXZ",
            width,
        ]
        self.assertEqual(
            owned_symbols(aliases, ".?AVGImage2DGeneric@Hector@@"), {width}
        )

    def test_native_public_fallback_preserves_real_recovered_definition(self):
        symbol = "?GetString@GDALInterface@SP2@@QAE?AVGString@Hector@@H@Z"
        native = {"name": "__sp2_native_" + symbol, "offset": 0x10}
        recovered = {"name": symbol, "offset": 0x20}
        for records, expected in (([native], 0x10), ([native, recovered], 0x20)):
            matches = [
                row["offset"]
                for row in public_rows({"publics": records})
                if row["name"] == symbol
            ]
            self.assertEqual(matches, [expected])


if __name__ == "__main__":
    unittest.main()
