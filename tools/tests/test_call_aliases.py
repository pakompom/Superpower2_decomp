"""Proof and application of folded call and callback identities."""

import struct
import unittest
from types import SimpleNamespace

from reccmp.compare.db import EntityDb
from reccmp.types import EntityType, ImageId

from tools.build.object_match import (
    PeFunctionReader,
    _duplicate_catch_helpers,
    bind_folded_callback,
    bind_folded_calls,
    verified_folded_call_aliases,
    verified_folded_symbols,
)

ALIAS = "?alternate@@YAXXZ"
INCUMBENT = "?active@@YAXXZ"
STOCK_HELPER = 0x1000
STOCK_INCUMBENT = 0x1020
REBUILT_HELPER = 0x2000
WITNESSES = (0x1100, 0x1110)


class Image:
    def __init__(self, base):
        self.base = base
        self.code = bytearray(0x400)
        self.sections = ()
        self.relocations = []

    def put(self, address, code):
        offset = address - self.base
        self.code[offset : offset + len(code)] = code

    def read(self, address, size):
        offset = address - self.base
        return bytes(self.code[offset : offset + size])


def transfer(opcode, address, destination):
    return bytes([opcode]) + struct.pack("<i", destination - address - 5)


class FoldedCallAliasesTest(unittest.TestCase):
    def setUp(self):
        self.database = EntityDb()
        self.images = Image(0x1000), Image(0x2000)
        self.readers = tuple(
            PeFunctionReader(self.database, image, side, fixups=image.relocations)
            for side, image in zip(ImageId, self.images)
        )
        helper_size = 7
        self.procedures = [
            SimpleNamespace(
                addr=REBUILT_HELPER,
                confirmed_size=helper_size,
                node_type=EntityType.FUNCTION,
                decorated_name=INCUMBENT,
                decorated_aliases=[ALIAS],
            )
        ]
        self.rows = {
            STOCK_HELPER: {
                "type": "library",
                "name": "",
                "symbol": "",
                "size": str(helper_size),
                "evidence": (
                    f"folded direct calls via {ALIAS} witnessed at "
                    "0x1100+0x3 and 0x1110+0x3"
                ),
            },
            STOCK_INCUMBENT: {
                "type": "library",
                "name": "active",
                "symbol": INCUMBENT,
            },
        }
        self.primary_sizes = {STOCK_HELPER: helper_size}
        self.ranges = {STOCK_HELPER: [(STOCK_HELPER, STOCK_HELPER + helper_size)]}
        self.pairs = {STOCK_INCUMBENT: REBUILT_HELPER}
        for image, helper in zip(self.images, (STOCK_HELPER, REBUILT_HELPER)):
            image.put(
                helper, b"\x68" + struct.pack("<I", image.base + 0x300) + b"\x58\xc3"
            )
            image.relocations.append(helper + 1)
        with self.database.batch() as batch:
            batch.set(ImageId.ORIG, STOCK_INCUMBENT, type=EntityType.FUNCTION, size=8)
            batch.set(
                ImageId.RECOMP,
                REBUILT_HELPER,
                type=EntityType.FUNCTION,
                size=helper_size,
                symbol=INCUMBENT,
                symbols=[ALIAS],
            )
            batch.match(STOCK_INCUMBENT, REBUILT_HELPER)
            for stock in (0x1300, 0x1310):
                batch.set(ImageId.ORIG, stock, type=EntityType.DATA, size=4)
                batch.set(ImageId.RECOMP, stock + 0x1000, type=EntityType.DATA, size=4)
                batch.match(stock, stock + 0x1000)
        for index, caller in enumerate(WITNESSES):
            self.add_caller(caller, f"?caller{index}@@YAXXZ")

    def add_caller(self, address, symbol, tail=None):
        for image, callee, start in zip(
            self.images, (STOCK_HELPER, REBUILT_HELPER), (address, address + 0x1000)
        ):
            code = b"\x8b\xc8\x51" + transfer(0xE8, start + 3, callee)
            if tail is not None:
                code += tail(image, start + len(code), callee)
            else:
                code += b"\xc3"
            image.put(start, code)
        with self.database.batch() as batch:
            batch.set(ImageId.ORIG, address, type=EntityType.FUNCTION, size=len(code))
            batch.set(
                ImageId.RECOMP,
                address + 0x1000,
                type=EntityType.FUNCTION,
                size=len(code),
                symbol=symbol,
            )
            batch.match(address, address + 0x1000)
        self.pairs[address] = address + 0x1000
        self.rows[address] = {"type": "function", "symbol": symbol}
        self.primary_sizes[address] = len(code)
        self.procedures.append(
            SimpleNamespace(
                addr=address + 0x1000,
                confirmed_size=len(code),
                node_type=EntityType.FUNCTION,
                decorated_name=symbol,
                decorated_aliases=[],
            )
        )

    def verify(self):
        return verified_folded_call_aliases(
            self.rows, self.readers, self.procedures, self.primary_sizes, self.ranges
        )

    def bodies(self, address):
        match = self.database.get(ImageId.ORIG, address, exact=True)
        return tuple(reader.read(match) for reader in self.readers)

    def folded_callback(self):
        self.rows[STOCK_HELPER].update(type="template", symbol=ALIAS)
        self.rows[STOCK_INCUMBENT].update(type="function", size="7")
        self.ranges[STOCK_INCUMBENT] = [(STOCK_INCUMBENT, STOCK_INCUMBENT + 7)]
        original = self.images[0]
        original.put(STOCK_INCUMBENT, original.read(STOCK_HELPER, 7))
        original.relocations.append(STOCK_INCUMBENT + 1)
        with self.database.batch() as batch:
            batch.set(
                ImageId.ORIG, STOCK_HELPER, type=EntityType.FUNCTION, size=7, symbol=ALIAS
            )
            batch.set(ImageId.ORIG, STOCK_INCUMBENT, size=7)
        for image, helper in zip(self.images, (STOCK_HELPER, REBUILT_HELPER)):
            caller = image.base + 0x100
            image.put(caller, b"\x68" + struct.pack("<I", helper) + b"\x58\x90\x90\xc3")
            image.relocations.append(caller + 1)
        return self.verify_symbols()

    def verify_symbols(self):
        return verified_folded_symbols(
            self.rows, self.readers, self.procedures, self.ranges
        )

    def test_folded_callback_requires_both_exact_originals_and_unique_alias(self):
        aliases = self.folded_callback()
        self.assertEqual(aliases[STOCK_HELPER].recomp_addr, REBUILT_HELPER)
        self.assertFalse(self.database.get(ImageId.ORIG, STOCK_HELPER).matched)
        original = self.images[0]
        for address in (STOCK_INCUMBENT, STOCK_HELPER):
            original.put(address + 1, struct.pack("<I", 0x1310))
            self.assertEqual(self.verify_symbols(), {})
            original.put(address + 1, struct.pack("<I", 0x1300))
        self.ranges[STOCK_HELPER].append((0x1200, 0x1201))
        self.assertEqual(self.verify_symbols(), {})
        self.ranges[STOCK_HELPER].pop()
        self.procedures[1].decorated_aliases.append(ALIAS)
        self.assertEqual(self.verify_symbols(), {})

    def test_only_binds_a_matching_push_in_an_otherwise_exact_body(self):
        aliases = self.folded_callback()
        caller = WITNESSES[0]
        left, right = self.bodies(caller)
        self.assertFalse(left.is_exact(right))
        bound = bind_folded_callback(self.readers, left, right, aliases)
        self.assertTrue(bound.is_exact(right))
        self.images[1].put(caller + 0x1005, b"\x59")
        left, right = self.bodies(caller)
        self.assertIs(bind_folded_callback(self.readers, left, right, aliases), left)
        self.images[1].put(caller + 0x1005, b"\x58")
        for image in self.images:
            image.put(image.base + 0x100, b"\xb8")
        left, right = self.bodies(caller)
        self.assertIs(bind_folded_callback(self.readers, left, right, aliases), left)

    def test_resolves_calls_and_preserves_database_pairs(self):
        aliases = self.verify()
        self.assertEqual(aliases, {STOCK_HELPER: (REBUILT_HELPER, STOCK_INCUMBENT)})
        before, after = self.bodies(WITNESSES[0])
        self.assertFalse(before.is_exact(after))
        left, right = bind_folded_calls(self.readers, before, after, aliases)
        self.assertTrue(left.is_exact(right))
        for stock, rebuilt in self.pairs.items():
            with self.subTest(stock=stock):
                self.assertEqual(
                    self.database.get(ImageId.ORIG, stock).recomp_addr, rebuilt
                )
                self.assertEqual(
                    self.database.get(ImageId.RECOMP, rebuilt).orig_addr, stock
                )
        self.assertIsNone(self.database.get(ImageId.ORIG, STOCK_HELPER, exact=True))

    def test_rejects_changed_helper_byte_and_reference(self):
        rebuilt = self.images[1]
        byte = rebuilt.read(REBUILT_HELPER + 5, 1)
        rebuilt.put(REBUILT_HELPER + 5, b"\x59")
        self.assertEqual(self.verify(), {})
        rebuilt.put(REBUILT_HELPER + 5, byte)
        rebuilt.put(REBUILT_HELPER + 1, struct.pack("<I", 0x2310))
        self.assertEqual(self.verify(), {})

    def test_folded_helper_can_call_an_independently_proven_copy(self):
        wrapper, peer, destination = 0x1040, 0x1060, 0x2040
        alias, incumbent = "?wrapper@@YAXXZ", "?other@@YAXXZ"
        self.rows[wrapper] = {
            "type": "library", "name": "", "symbol": "", "size": "6",
            "evidence": f"folded direct calls via {alias} witnessed at 0x1120+0x3 and 0x1130+0x3",
        }
        self.rows[peer] = {"type": "library", "name": "other", "symbol": incumbent}
        self.primary_sizes[wrapper] = 6
        self.ranges[wrapper] = [(wrapper, wrapper + 6)]
        self.procedures.append(SimpleNamespace(
            addr=destination, confirmed_size=6, node_type=EntityType.FUNCTION,
            decorated_name=incumbent, decorated_aliases=[alias],
        ))
        with self.database.batch() as batch:
            batch.set(ImageId.ORIG, peer, type=EntityType.FUNCTION, size=6)
            batch.set(ImageId.RECOMP, destination, type=EntityType.FUNCTION,
                      size=6, symbol=incumbent, symbols=[alias])
            batch.match(peer, destination)
        for caller in (0x1120, 0x1130):
            self.add_caller(caller, f"?outer{caller}@@YAXXZ")
            for image, start, target in zip(self.images, (caller, caller + 0x1000), (wrapper, destination)):
                image.put(start + 3, transfer(0xE8, start + 3, target))
        stock, rebuilt = self.images
        stock.put(wrapper, transfer(0xE8, wrapper, STOCK_HELPER) + b"\xc3")
        rebuilt.put(destination, transfer(0xE8, destination, REBUILT_HELPER) + b"\xc3")
        self.assertEqual(self.verify()[wrapper], (destination, peer))
        rebuilt.put(destination + 5, b"\x59")
        self.assertNotIn(wrapper, self.verify())
        rebuilt.put(destination + 5, b"\xc3")
        rebuilt.put(REBUILT_HELPER + 5, b"\x59")
        self.assertEqual(self.verify(), {})
        # A mutually dependent pair is not an independent proof.
        stock.relocations.clear()
        rebuilt.relocations.clear()
        stock.put(STOCK_HELPER, transfer(0xE8, STOCK_HELPER, wrapper) + b"\x58\xc3")
        rebuilt.put(REBUILT_HELPER, transfer(0xE8, REBUILT_HELPER, destination) + b"\x58\xc3")
        self.assertEqual(self.verify(), {})

    def test_nested_copies_require_complete_catch_and_wrapper_identity(self):
        image = self.images[0]
        image.image_base = image.base
        image.read_va = image.read
        image.read_rva = image.read_file_rva = lambda rva, n: image.read(image.base + rva, n)
        image.section_for_rva = lambda rva: SimpleNamespace(
            virtual_address=0, raw_size=len(image.code),
            characteristics=0x20000000 if rva < 0x200 else 0x40000000,
        )
        image.get_const_regions = lambda: [SimpleNamespace(addr=0x1200, data=image.code[0x200:])]
        image.get_code_regions = lambda: [SimpleNamespace(addr=0x1000, data=image.code[:0x200])]
        for base, info in ((0x1140, 0x1200), (0x1180, 0x1280)):
            handler = base + 0x20
            image.put(base, b"\x6a\xff\x68" + struct.pack("<I", handler) + b"\x58\xc3\x59\xc3")
            image.put(handler, b"\xb8" + struct.pack("<I", info) + transfer(0xE9, handler + 5, 0x11f0))
            image.put(info, struct.pack("<9I", 0x19930522, 2, info + 36, 1, info + 52, 0, 0, 0, 1))
            image.put(info + 36, struct.pack("<iIiI", -1, 0, -1, 0))
            image.put(info + 52, struct.pack("<5I", 0, 0, 1, 1, info + 72))
            image.put(info + 72, struct.pack("<4I", 0x40, 0, 0, base + 9))
            image.relocations.extend([base + 3, handler + 1, info + 8, info + 16, info + 68, info + 84])
        image.relocations.sort()

        def verify():
            return _duplicate_catch_helpers(self.readers[0], (0x1140, 0x1180), 11)

        self.assertTrue(verify())
        for address, changed in (
            (0x1189, b"\x58"),  # catch body
            (0x11a6, b"\x02"),  # dispatch jump
            (0x1280 + 32, b"\x02"),  # EH flags
            (0x1280 + 40, b"\x01"),  # unwind action
            (0x1280 + 84, struct.pack("<I", 0x1188)),  # handler offset
        ):
            with self.subTest(address=hex(address)):
                saved = image.read(address, len(changed))
                image.put(address, changed)
                self.assertFalse(verify())
                image.put(address, saved)

    def test_rejects_wrong_witness_alias_and_size(self):
        row = self.rows[STOCK_HELPER]
        evidence = row["evidence"]
        for false_proof in (
            evidence.replace("0x1110+0x3", "0x1100+0x3"),
            evidence.replace("0x1110+0x3", "0x1110+0x4"),
            evidence.replace(ALIAS, "?missing@@YAXXZ"),
            evidence.replace(ALIAS, INCUMBENT),
            evidence + "; nested copies 0x1100 and 0x1110",
        ):
            with self.subTest(evidence=false_proof):
                row["evidence"] = false_proof
                self.assertEqual(self.verify(), {})
        row["evidence"] = evidence
        row["size"] = "6"
        self.assertEqual(self.verify(), {})
        row["size"] = "7"
        self.procedures[0].confirmed_size = 6
        self.assertEqual(self.verify(), {})

    def test_rejects_uncorroborated_rebuilt_witness(self):
        rebuilt_call = WITNESSES[1] + 0x1000 + 3
        self.images[1].put(rebuilt_call - 1, b"\x50")
        self.assertEqual(self.verify(), {})
        self.images[1].put(rebuilt_call - 1, b"\x51")
        self.images[1].put(rebuilt_call, transfer(0xE8, rebuilt_call, 0x2300))
        self.assertEqual(self.verify(), {})

    def test_witness_setup_requires_the_same_resolved_data_operand(self):
        caller = 0x1120
        self.add_caller(caller, "?object@@YAXXZ", lambda *_: b"\x90" * 4)
        row = self.rows[STOCK_HELPER]
        row["evidence"] = row["evidence"].replace("0x1110+0x3", "0x1120+0x6")
        for image, target in zip(self.images, (STOCK_HELPER, REBUILT_HELPER)):
            start = image.base + 0x120
            setup = b"\x51\xb8" + struct.pack("<I", image.base + 0x300)
            image.put(start, setup + transfer(0xE8, start + 6, target) + b"\xc3")
            image.relocations.append(start + 2)
        self.assertIn(STOCK_HELPER, self.verify())
        self.images[1].put(0x2122, struct.pack("<I", 0x2310))
        self.assertEqual(self.verify(), {})
        self.images[1].put(0x2122, struct.pack("<I", 0x2320))
        self.assertEqual(self.verify(), {})

    def test_rejects_ambiguous_pdb_alias(self):
        self.procedures.append(
            SimpleNamespace(
                addr=0x2080,
                confirmed_size=7,
                node_type=EntityType.FUNCTION,
                decorated_name=ALIAS,
                decorated_aliases=[],
            )
        )
        self.assertEqual(self.verify(), {})

    def test_leaves_data_and_jump_references_alone(self):
        def tail(image, address, callee):
            image.relocations.append(address + 1)
            return (
                b"\xb8"
                + struct.pack("<I", callee)
                + transfer(0xE9, address + 5, callee)
            )

        address = 0x1120
        self.add_caller(address, "?noncalls@@YAXXZ", tail)
        before, after = self.bodies(address)
        left, right = bind_folded_calls(self.readers, before, after, self.verify())
        self.assertEqual(left.relocations[0], right.relocations[0])
        self.assertEqual(left.relocations[1:], before.relocations[1:])
        self.assertEqual(right.relocations[1:], after.relocations[1:])
        self.assertFalse(left.is_exact(right))
