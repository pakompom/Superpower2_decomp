"""Regression cases for the separate, conservative fuzzy match metric."""

import unittest
from dataclasses import replace

from tools.build.compare_functions import ownership_coverage
from tools.build.fuzzy import fuzzy_differences
from tools.build.object_match import FunctionObject


def body(code, *references):
    data = bytes.fromhex(code)
    return FunctionObject("f", len(data), data, references)


class FuzzyTests(unittest.TestCase):
    def assert_match(self, left, right, reason):
        self.assertFalse(left.is_exact(right))
        for a, b in ((left, right), (right, left)):
            self.assertIn(reason, fuzzy_differences(a, b) or [])

    def assert_mismatch(self, left, right):
        self.assertIsNone(fuzzy_differences(left, right))
        self.assertIsNone(fuzzy_differences(right, left))

    def test_temporary_values_and_copies(self):
        # mov ecx,[edx] / add ecx,3 / mov eax,ecx -> use eax throughout
        a = body("8b0a 83c103 8bc1 c3")
        b = body("8b02 83c003 c3")
        self.assert_match(a, b, "registers")
        self.assert_mismatch(a, body("8b01 83c003 c3"))  # different input
        self.assert_mismatch(a, body("8b02 83c004 c3"))  # different immediate
        self.assert_mismatch(a, body("8b0a 83c103 c3"))  # result left in ECX
        self.assert_mismatch(body("8bc8 40 8bc1 c3"), body("40 c3"))
        self.assert_mismatch(body("8bc8 b101 8bc1 c3"), body("b001 c3"))

    def test_zeroing_and_partial_writes(self):
        self.assert_match(body("33c9 8bc1 c3"), body("33c0 c3"), "registers")
        self.assert_mismatch(body("33c9 8bc1 c3"), body("33c1 c3"))
        self.assert_mismatch(body("8bc8 b101 8bc1 c3"), body("b101 8bc1 c3"))
        self.assert_mismatch(body("8b0a c3"), body("8b1a c3"))  # clobbers EBX
        self.assert_mismatch(body("8b0a c3"), body("8b12 c3"))  # high result

    def test_address_order_preserves_scale_displacement_and_access(self):
        a = body("8b441104 c3")
        self.assert_match(a, body("8b440a04 c3"), "address order")
        self.assert_match(body("8d0411 c3"), body("8d040a c3"), "address order")
        self.assert_mismatch(a, body("8b440a08 c3"))
        self.assert_mismatch(a, body("8b444a04 c3"))
        self.assert_mismatch(a, body("89440a04 c3"))
        self.assert_mismatch(body("8b445104 c3"), body("8b444a04 c3"))
        self.assert_mismatch(body("8b440d00 c3"), body("8b442900 c3"))  # SS vs DS
        self.assert_mismatch(body("8900 c3"), body("c3"))

    def test_padding_and_self_tests(self):
        self.assert_match(body("90 8bff 8d3f c3"), body("c3"), "padding")
        self.assert_match(body("0bc0 c3"), body("85c0 c3"), "self-test")
        self.assert_mismatch(body("0bc1 c3"), body("85c0 c3"))
        self.assert_mismatch(body("8d7f01 c3"), body("c3"))
        self.assert_mismatch(body("83ec04 c3"), body("c3"))
        self.assert_mismatch(body("c20400"), body("c20800"))

    def test_stack_scheduling_requires_disjoint_operations(self):
        # push eax / mov ecx,[esp+8] / lea edx,[esp+12]
        a = body("50 8b4c2408 8d54240c c3")
        self.assert_match(a, body("8d542408 8b4c2404 50 c3"), "stack scheduling")
        self.assert_mismatch(a, body("8d542408 8b4c2408 50 c3"))
        self.assert_mismatch(body("50 51 c3"), body("51 50 c3"))
        self.assert_mismatch(body("50 8b442408 c3"), body("8b442404 50 c3"))
        self.assert_mismatch(body("50 8b0c24 c3"), body("8b4c24fc 50 c3"))
        # A byte store partially overlaps the dword being loaded.
        self.assert_mismatch(body("8b442404 c644240701 c3"), body("c644240701 8b442404 c3"))
        self.assert_mismatch(body("7401 50 8b4c2408 c3"), body("7404 8b4c2404 50 c3"))

    def test_two_operand_x87_order_preserves_operation_and_precision(self):
        a = body("d900 d801 c3")  # fld [eax] / fadd [ecx]
        self.assert_match(a, body("d901 d800 c3"), "floating operand order")
        self.assert_match(body("dd00 dc09 c3"), body("dd01 dc08 c3"), "floating operand order")
        self.assert_mismatch(a, body("d901 d808 c3"))  # multiply
        self.assert_mismatch(a, body("dd01 dc00 c3"))  # double
        self.assert_mismatch(a, body("d902 d800 c3"))  # other address
        self.assert_mismatch(body("d900 d821 c3"), body("d901 d820 c3"))  # subtraction
        self.assert_mismatch(body("7402 d900 d801 c3"), body("7402 d901 d800 c3"))
        self.assert_mismatch(body("d900 8bc8 d801 c3"), body("d901 8bc8 d800 c3"))

    def test_x87_scheduling_preserves_addresses_and_control_flow(self):
        # A polygon edge reads the vertex pointer and computes its address
        # between the two operands of the first product.
        a = body("8b5020 d944ca04 8d04ca d80e d94604 d808 dee9 c3")
        b = body("d906 8b5020 d84cca04 8d04ca d900 d84e04 dee9 c3")
        self.assert_match(a, b, "address scheduling")
        self.assert_match(a, b, "floating operand order")
        self.assert_mismatch(a, body("d906 8b5020 d84cca08 8d04ca d900 d84e04 dee9 c3"))
        for code in ("8b30", "8d30", "8b36", "8901", "8b06 8bc8"):
            self.assert_mismatch(body(f"d906 {code} c3"), body(f"{code} d906 c3"))
        # EDX is the index in [eax+edx*4], so changing it changes the load.
        self.assert_mismatch(body("d90490 8b10 c3"), body("8b10 d90490 c3"))
        self.assert_mismatch(body("7402 d906 8b10 c3"), body("7402 8b10 d906 c3"))
        self.assert_mismatch(body("d91e 8b10 c3"), body("8b10 d91e c3"))

    def test_x87_factor_reuse_preserves_both_results(self):
        prefix = "d9442408 d9442404 d9c0 deca d9c9"
        suffix = "d95c2404 d84c240c c3"
        short = body("d9442404 d9c0 d84c2408 " + suffix)
        self.assert_match(body(prefix + suffix), short, "floating factor reuse")
        for before, after in (("deca", "dec9"), ("deca", "dec2"), ("d9c9", "d9ca"),
                              ("d9c0", "d9c1"), ("2408", "2410"), ("d944", "dd44")):
            self.assert_mismatch(body(prefix.replace(before, after) + suffix), short)
        self.assert_mismatch(body("7404 " + prefix + suffix),
                             body("7404 d9442404 d9c0 d84c2408 " + suffix))
        self.assert_mismatch(body(prefix + "dd5c2404 d84c240c c3"), short)
        self.assert_mismatch(body(prefix + "d95c2408 d84c240c c3"), short)
        self.assert_match(body("7412 " + prefix + suffix),
                          body("740e d9442404 d9c0 d84c2408 " + suffix), "floating factor reuse")

    def test_branch_encoding_and_destinations(self):
        a = body("85c0 7401 40 c3")
        self.assert_match(a, body("85c0 0f8401000000 40 c3"), "encoding")
        self.assert_mismatch(a, body("85c0 7400 40 c3"))
        self.assert_mismatch(a, body("85c0 7501 40 c3"))
        self.assert_mismatch(a, body("85c0 74ff 40 c3"))
        self.assert_mismatch(body("c3 40"), body("c3 41"))

    def test_branch_into_copies_and_loop_backedge(self):
        # The taken edge in the first function skips mov eax,ecx.
        self.assert_mismatch(body("85c0 7402 8bc1 c3"), body("85c0 7400 8bc1 c3"))
        self.assert_match(body("8bc8 40 75fd c3"), body("40 75fd c3"), "registers")
        # A first-iteration equality is lost when the loop increments eax.
        self.assert_mismatch(body("8bc8 890a 40 75fb c3"), body("8902 40 75fb c3"))

    def test_return_blocks_can_move_only_with_their_incoming_edges(self):
        a = body("85c0 7405 85c9 7403 c3 40 c3 48 c3")
        self.assert_match(a, body("85c0 7407 85c9 7401 c3 48 c3 40 c3"), "block order")
        self.assert_mismatch(a, body("85c0 7405 85c9 7403 c3 48 c3 40 c3"))
        self.assert_mismatch(a, body("85c0 7407 85c9 7403 c3 48 c3 40 c3"))
        self.assert_mismatch(a, body("85c0 7507 85c9 7401 c3 48 c3 40 c3"))
        self.assert_mismatch(a, body("85c0 7407 85c9 7401 c3 48 40 40 c3"))
        self.assert_mismatch(a, body("85c0 7407 85c9 7401 c3 48 c3 41 c3"))

    def test_reordered_calls_keep_their_references(self):
        one = (10, 4, "relative", ("symbol", 1, 0))
        two = (16, 4, "relative", ("symbol", 2, 0))
        calls = "c3 e800000000 c3 e800000000 c3"
        a = body("85c0 7405 85c9 7407 " + calls, one, two)
        b = body("85c0 740b 85c9 7401 " + calls, (10, *two[1:]), (16, *one[1:]))
        self.assert_match(a, b, "block order")
        self.assert_mismatch(a, replace(b, relocations=(one, two)))

    def test_calls_and_external_branches_require_equal_inputs(self):
        for op in ("e8", "e9", "0f84"):
            offset = len(bytes.fromhex(op))
            a = body(op + "00000000 c3", (offset, 4, "relative", ("symbol", 7, 0)))
            b = body("8bc8 " + op + "00000000 c3", (offset + 2, 4, "relative", ("symbol", 7, 0)))
            self.assert_mismatch(a, b)
            self.assert_mismatch(a, replace(a, relocations=((offset, 4, "relative", ("symbol", 8, 0)),)))
            self.assert_mismatch(a, replace(a, unresolved_relocations=(offset,)))
            self.assert_mismatch(a, replace(a, name="g"))

    def test_references_follow_their_operand(self):
        a = body("a100000000 c3", (1, 4, "absolute", ("symbol", 7, 0)))
        self.assert_match(a, body("90 a100000000 c3", (2, 4, "absolute", ("symbol", 7, 0))), "padding")
        self.assert_mismatch(a, body("a100000000 c3"))
        self.assert_mismatch(a, replace(a, relocations=((2, 4, "absolute", ("symbol", 7, 0)),)))
        for kind in ("literal", "eh", "symbol"):
            x = replace(a, relocations=((1, 4, "absolute", (kind, 1, 0, (1,))),))
            y = replace(a, relocations=((1, 4, "absolute", (kind, 1, 0, (2,))),))
            self.assert_mismatch(x, y)

    def test_switch_slots_follow_their_target(self):
        a = body("ff248500000000 40 c3", (3, 4, "absolute", ("switch", (7, 8))))
        b = body("90 ff248500000000 40 c3", (4, 4, "absolute", ("switch", (8, 9))))
        self.assert_match(a, b, "padding")
        self.assert_mismatch(a, replace(b, relocations=((4, 4, "absolute", ("switch", (9, 8))),)))

    def test_cleanup_branch_width_preserves_state_and_call(self):
        def parent(branch, symbol=7, state=-1, label=22, header=(1,)):
            cleanup = bytes.fromhex(branch + " e900000000 c3")
            jump = (len(cleanup) - 5, 4, "relative", ("symbol", symbol, 0))
            action = (state, label, (len(cleanup), cleanup, (jump,)))
            graph = (header, (1, b"\xc3", ()), (action,))
            return body("6800000000 c3", (1, 4, "absolute", ("eh", 11, 0, graph)))

        a = parent("0f8405000000")
        self.assert_match(a, parent("7405"), "cleanup encoding")
        self.assert_mismatch(a, parent("7505"))
        self.assert_mismatch(a, parent("7400"))
        self.assert_mismatch(a, parent("7405", symbol=8))
        self.assert_mismatch(a, parent("7405", state=0))
        self.assert_mismatch(a, parent("7405", label=23))
        self.assert_mismatch(a, parent("7405", header=(2,)))

    def test_ownership_requires_every_chunk_and_counts_shared_code_once(self):
        chunks = {1: [(1, 4), (7, 9)], 4: [(4, 7), (7, 9)]}
        inventory = ({1: "game", 4: "game"}, {"game": [(1, 9)], "library": [], "unclassified": []}, chunks)
        rows = [
            {"original": "0x1", "reloc_exact": True},
            {"original": "0x4", "reloc_exact": False, "fuzzy_match": True},
        ]
        incomplete = ownership_coverage(rows, inventory, [(1, 4)], [], [(4, 8)])["game"]
        self.assertEqual(incomplete["fuzzy_functions"], 0)
        self.assertEqual(incomplete["fuzzy_bytes"], 0)
        game = ownership_coverage(rows, inventory, [(1, 4), (7, 9)], [], [(4, 7)])["game"]
        self.assertEqual(game["exact_functions"], 1)
        self.assertEqual(game["exact_bytes"], 5)
        self.assertEqual(game["matching_instruction_bytes"], 5)
        self.assertEqual(game["fuzzy_functions"], 2)
        self.assertEqual(game["fuzzy_bytes"], 8)
