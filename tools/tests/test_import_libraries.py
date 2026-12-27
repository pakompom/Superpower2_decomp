"""Check external DLL names, x86 symbol decoration and incremental generation."""

import unittest
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
from unittest.mock import patch

from tools.build import import_libraries, process
from tools.build.import_libraries import build_import_libraries
from tools.build.toolchain import win_path


class ImportLibraryTests(unittest.TestCase):
    def test_definitions_cover_the_required_exports(self):
        for stem, dll, count, symbol in (
            ("steam_api", "steam_api.dll", 14, "SteamInternal_GameServer_Init"),
            (
                "xerces-c_2",
                "xerces-c_2_1_0.dll",
                46,
                "?setCreateEntityReferenceNodes@AbstractDOMParser@@QAEX_N@Z",
            ),
            ("fbclient_ms", "fbclient.dll", 20, "isc_attach_database@24"),
        ):
            with self.subTest(stem=stem):
                definition = import_libraries.DEFINITIONS / f"{stem}.def"
                lines = definition.read_text().split()
                self.assertEqual(lines[:3], ["LIBRARY", dll, "EXPORTS"])
                exports = lines[3:]
                self.assertEqual(len(exports), count)
                self.assertEqual(len(set(exports)), count)
                self.assertIn(symbol, exports)
                if stem == "fbclient_ms":
                    self.assertEqual(
                        {name for name in exports if "@" not in name},
                        {"isc_expand_dpb", "isc_start_transaction"},
                    )

    def test_unknown_library_rejected_before_building(self):
        with patch.object(import_libraries, "run_step") as step:
            with self.assertRaisesRegex(ValueError, "missing"):
                build_import_libraries(Path("unused"), {"steam_api", "missing"})
            step.assert_not_called()

    def test_firebird_uses_plain_exports_and_decorated_linker_symbols(self):
        with TemporaryDirectory() as scratch:
            output = Path(scratch) / "lib"
            librarian = Path(scratch) / "lib.exe"
            librarian.touch()
            built = []

            def write_library(tool, args, *, stdout, **kwargs):
                self.assertEqual(tool, "lib")
                library = Path(stdout.name).with_suffix("")
                built.append(library)
                library.write_bytes(b"archive")
                return SimpleNamespace(returncode=0)

            with (
                patch.object(import_libraries, "tool_path", return_value=librarian),
                patch.object(process, "run_tool", side_effect=write_library),
            ):
                build_import_libraries(output, {"fbclient_ms"})
                symbols, library = built
                self.assertEqual(library, output / "fbclient_ms.lib")
                response = library.with_suffix(".lib.rsp").read_text()
                self.assertIn(win_path(symbols), response)
                exports = (output / "obj" / "fbclient.def").read_text().split()[3:]
                self.assertEqual(len(exports), 20)
                self.assertIn("isc_attach_database", exports)
                self.assertIn("isc_expand_dpb", exports)
                self.assertIn("isc_start_transaction", exports)
                self.assertFalse(any("@" in name for name in exports))

                built.clear()
                build_import_libraries(output, {"fbclient_ms"})
                self.assertEqual(built, [])
                build_import_libraries(output, {"fbclient_ms"}, rebuild=True)
                self.assertEqual(built, [symbols, library])
