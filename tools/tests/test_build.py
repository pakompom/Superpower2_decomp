"""Test build scheduling, native archive updates and Windows tool execution."""

import os
import tarfile
import threading
import unittest
from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
from unittest.mock import call, patch

import build as build_command
from tools.build import dependencies, process, sdk, snapshot, toolchain
from tools.build.compare_functions import (
    folded_export_sources,
    recovery_source_locations,
)
from tools.build.project import BUILD, target_names
from tools.build.sdk import (
    build_recovery,
    build_targets,
    recovery_object,
    recovery_preview_objects,
)


class BuildCommandTests(unittest.TestCase):
    def test_default_build_uses_source_gameplay_and_recovery_profiles(self):
        with patch.object(build_command, "build", return_value=0) as build:
            self.assertEqual(build_command.main(["build"]), 0)
        self.assertEqual(
            [
                (entry.args[0], entry.kwargs["source_only"])
                for entry in build.call_args_list
            ],
            [("gameplay", True), ("recovery", False)],
        )

    def test_default_compare_refreshes_all_reports_and_coverage_table(self):
        with (
            patch.object(build_command, "build", return_value=0),
            patch(
                "tools.build.compare_functions.run_comparison", return_value=0
            ) as compare,
            patch("tools.build.coverage.summarize_comparison") as summarize,
        ):
            self.assertEqual(build_command.main(["compare"]), 0)
        self.assertEqual(
            compare.call_args_list,
            [
                call("gameplay", [], output=None),
                call("recovery", [], output=None),
            ],
        )
        reports = {
            name: BUILD / "source/reccmp" / name / "report.json"
            for name in ("client", "server")
        }
        reports.update(
            (name, BUILD / "reccmp" / name / "report.json")
            for name in target_names("recovery")
        )
        summarize.assert_called_once_with(reports, update_document=True)

    def test_alternate_comparisons_do_not_refresh_coverage_table(self):
        custom = Path("build/experiment").resolve()
        for arguments, outputs in (
            (["--output", "build/experiment"], (custom, custom)),
            (["--no-build"], (None, None)),
            (["--sdk-archives"], (BUILD / "release", None)),
        ):
            with (
                self.subTest(arguments=arguments),
                patch.object(build_command, "build", return_value=0) as build,
                patch(
                    "tools.build.compare_functions.run_comparison", return_value=0
                ) as compare,
                patch("tools.build.coverage.summarize_comparison") as summarize,
            ):
                self.assertEqual(build_command.main(["compare", *arguments]), 0)
                self.assertEqual(
                    [entry.kwargs["output"] for entry in compare.call_args_list],
                    list(outputs),
                )
                self.assertFalse(summarize.call_args.kwargs["update_document"])
                if arguments == ["--no-build"]:
                    build.assert_not_called()

    def test_failed_comparison_does_not_refresh_coverage_table(self):
        with (
            patch.object(build_command, "build", return_value=0) as build,
            patch("tools.build.compare_functions.run_comparison", side_effect=[0, 1]),
            patch("tools.build.coverage.summarize_comparison") as summarize,
        ):
            self.assertEqual(build_command.main(["compare", "--rebuild"]), 1)
        self.assertTrue(all(entry.kwargs["rebuild"] for entry in build.call_args_list))
        summarize.assert_not_called()

    def test_single_gameplay_comparison_defaults_to_source_outputs(self):
        with (
            patch.object(build_command, "build", return_value=0) as build,
            patch(
                "tools.build.compare_functions.run_comparison", return_value=0
            ) as compare,
        ):
            self.assertEqual(build_command.main(["compare", "server", "0x1234"]), 0)
        self.assertEqual(build.call_args.args, ("server",))
        self.assertTrue(build.call_args.kwargs["source_only"])
        compare.assert_called_once_with("server", ["0x1234"], output=None)

    def test_grouped_selectors_and_conflicting_comparison_modes_fail_before_build(self):
        for command in (
            ["compare", "gameplay", "0x1234"],
            ["compare", "recovery", "--sdk-archives"],
            ["compare", "--no-build", "--rebuild"],
            ["build", "all", "--source", "source.cpp"],
        ):
            with (
                self.subTest(command=command),
                patch.object(build_command, "build") as build,
                redirect_stderr(StringIO()),
                self.assertRaises(SystemExit) as error,
            ):
                build_command.main(command)
            self.assertEqual(error.exception.code, 2)
            build.assert_not_called()


class RecoveryProvenanceTests(unittest.TestCase):
    def test_assignment_provider_can_change_only_for_exports_folded_in_both_images(self):
        def exports(address, other, ordinal=2):
            return [
                SimpleNamespace(name="??4A", address=address, ordinal=1),
                SimpleNamespace(name="??4B", address=other, ordinal=ordinal),
            ]

        emitted = {(20, 43, "??4B"): "b.cpp"}
        old, new = exports(10, 10), exports(20, 20)
        sources = folded_export_sources(old, new, emitted)
        self.assertEqual(sources[10, 20, 43, "??4A"], "b.cpp")
        self.assertNotIn((10, 20, 44, "??4A"), sources)
        self.assertFalse(folded_export_sources(exports(10, 11), new, emitted))
        self.assertFalse(folded_export_sources(old, exports(20, 21), emitted))
        self.assertFalse(folded_export_sources(old, exports(20, 20, 3), emitted))
        self.assertFalse(folded_export_sources(old, new, {}))
        emitted[20, 43, "??4A"] = "a.cpp"
        self.assertFalse(folded_export_sources(old, new, emitted))

    def test_procedure_requires_authored_line_or_exact_special_member_provider(self):
        with TemporaryDirectory() as scratch:
            root = Path(scratch).resolve()
            source = root / "src/module"
            source.mkdir(parents=True)
            output = root / "experiment/module"
            target = SimpleNamespace(
                source=source,
                project=source / "module.vcxproj",
                rebuilt=output / "module.dll",
            )
            target.project.write_text("""<Project xmlns="http://schemas.microsoft.com/developer/msbuild/2003">
  <ItemGroup>
    <ClCompile Include="module.cpp">
      <LinkCompiled Condition="'$(Configuration)|$(Platform)'=='Debug|Win32'">false</LinkCompiled>
    </ClCompile>
    <ClCompile Include="../shared/shared.cpp" />
    <ClCompile Include="deferred.cpp">
      <LinkCompiled>false</LinkCompiled>
    </ClCompile>
  </ItemGroup>
</Project>""")
            local = source / "module.cpp"
            shared = root / "src/shared/shared.cpp"
            deferred = source / "deferred.cpp"
            with (
                patch("tools.build.sdk.SRC", root / "src"),
                patch("tools.build.compare_functions.ROOT", root),
            ):
                local_obj = toolchain.win_path(recovery_object(target, output, local))
                shared_obj = toolchain.win_path(recovery_object(target, output, shared))
                deferred_obj = toolchain.win_path(
                    recovery_object(target, output, deferred)
                )
                index = {
                    "modules": [
                        {"id": 1, "obj": local_obj, "lib": None},
                        {"id": 2, "obj": shared_obj, "lib": None},
                        {"id": 3, "obj": local_obj, "lib": "SDK.lib"},
                        {"id": 4, "obj": deferred_obj, "lib": None},
                    ],
                    "section_contributions": [
                        {"section": 1, "offset": offset, "size": 4, "module": module}
                        for offset, module in (
                            (0x10, 1),
                            (0x20, 3),
                            (0x30, 2),
                            (0x40, 1),
                            (0x50, 1),
                            (0x52, 3),
                            (0x60, 1),
                            (0x70, 4),
                            (0x80, 1),
                            (0x90, 3),
                            (0xA0, 1),
                            (0xA2, 1),
                            (0xB0, 1),
                            (0xC0, 1),
                            (0xD0, 1),
                            (0xE0, 1),
                            (0xF0, 1),
                            (0x100, 1),
                            (0x110, 1),
                            (0x120, 1),
                            (0x130, 1),
                            (0x140, 3),
                            (0x150, 1),
                            (0x160, 1),
                            (0x170, 3),
                            (0x180, 1),
                        )
                    ],
                    "functions": [
                        {"section": 1, "offset": offset, "size": 4}
                        for offset in range(0x10, 0x71, 0x10)
                    ]
                    + [
                        {
                            "section": 1,
                            "offset": offset,
                            "size": size,
                            "name": name,
                            "module": module,
                        }
                        for offset, size, name, module in (
                            (0x80, 4, "GModel::`scalar deleting destructor'", 1),
                            (0x90, 4, "GModel::`scalar deleting destructor'", 3),
                            (0xA0, 4, "GModel::`scalar deleting destructor'", 1),
                            (0xB0, 3, "GModel::`scalar deleting destructor'", 1),
                            (0xC0, 4, "GModel::GModel", 1),
                            (0xD0, 4, "GModel::operator=", 1),
                            (0xE0, 4, "GModel::GModel", 1),
                            (0xF0, 4, "GOther::operator=", 1),
                            (0x100, 4, "GModel::operator=", 3),
                            (0x110, 4, "GModel::~GModel", 1),
                            (0x120, 4, "GOther::~GOther", 1),
                            (0x130, 4, "GModel::~GModel", 1),
                            (0x140, 4, "GModel::~GModel", 3),
                            (0x150, 4, "SDK::GModel::GModel", 1),
                            (0x160, 4, "GOther::GOther", 1),
                            (0x170, 4, "GModel::GModel", 3),
                            (0x180, 3, "GModel::GModel", 1),
                        )
                    ],
                    "publics": [
                        {"section": 1, "offset": offset, "flags": 2, "name": symbol}
                        for offset, symbol in (
                            (0x80, "??_GGModel@@QAEPAXI@Z"),
                            (0x90, "??_GGModel@@QAEPAXI@Z"),
                            (0xA0, "??_GGModel@@QAEPAXI@Z"),
                            (0xB0, "??_GGModel@@QAEPAXI@Z"),
                            (0xC0, "??0GModel@@QAE@ABV0@@Z"),
                            (0xD0, "??4GModel@@QAEAAV0@ABV0@@Z"),
                            (0xE0, "??0GModel@@QAE@H@Z"),
                            (0xF0, "??4GModel@@QAEAAV0@ABV0@@Z"),
                            (0x100, "??4GModel@@QAEAAV0@ABV0@@Z"),
                            (0x110, "??1GModel@@QAE@XZ"),
                            (0x120, "??1GModel@@QAE@XZ"),
                            (0x130, "??1GModel@@QAE@H@Z"),
                            (0x140, "??1GModel@@QAE@XZ"),
                            (0x150, "??0GModel@SDK@@QAE@XZ"),
                            (0x160, "??0GModel@@QAE@XZ"),
                            (0x170, "??0GModel@@QAE@XZ"),
                            (0x180, "??0GModel@@QAE@XZ"),
                        )
                    ],
                    "lines": [
                        {
                            "file": toolchain.win_path(local),
                            "section": 1,
                            "pairs": [[5, 0x10], [6, 0x20], [7, 0x50]],
                        },
                        {
                            "file": toolchain.win_path(shared),
                            "section": 1,
                            "pairs": [[9, 0x30]],
                        },
                        {
                            "file": toolchain.win_path(root / "SDK/module.cpp"),
                            "section": 1,
                            "pairs": [[10, 0x60]],
                        },
                        {
                            "file": toolchain.win_path(deferred),
                            "section": 1,
                            "pairs": [[12, 0x70]],
                        },
                    ],
                }
                image = SimpleNamespace(
                    image_base=0x10000000,
                    sections=[SimpleNamespace(virtual_address=0x1000)],
                )
                lines, emitted = recovery_source_locations(index, image, target)
                self.assertEqual(
                    lines,
                    {
                        (0x10001010, 4): "src/module/module.cpp:5",
                        (0x10001030, 4): "src/shared/shared.cpp:9",
                    },
                )
                self.assertEqual(
                    emitted,
                    {
                        (
                            0x10001080,
                            4,
                            "??_GGModel@@QAEPAXI@Z",
                        ): "src/module/module.cpp",
                        (
                            0x100010C0,
                            4,
                            "??0GModel@@QAE@ABV0@@Z",
                        ): "src/module/module.cpp",
                        (
                            0x100010D0,
                            4,
                            "??4GModel@@QAEAAV0@ABV0@@Z",
                        ): "src/module/module.cpp",
                        (0x10001110, 4, "??1GModel@@QAE@XZ"): "src/module/module.cpp",
                        (0x10001150, 4, "??0GModel@SDK@@QAE@XZ"): "src/module/module.cpp",
                    },
                )


class RecoveryCompileTests(unittest.TestCase):
    def test_item_options_control_compilation_and_link_inputs(self):
        with TemporaryDirectory() as scratch:
            root = Path(scratch).resolve()
            source = root / "src/mixed"
            source.mkdir(parents=True)
            output = root / "build/mixed"
            target = SimpleNamespace(
                name="mixed",
                source=source,
                project=source / "mixed.vcxproj",
                rebuilt=output / "mixed.dll",
                pdb=output / "mixed.pdb",
                visual_cpp=None,
            )
            shared_header = source.parent / "golem_pch.hpp"
            shared_header.touch()
            for name in ("one.cpp", "two.cpp", "three.cpp"):
                (source / name).touch()
            for name in ("module.rc", "module.ico", "external.def"):
                (source / name).touch()
            icon_stamp = (source / "module.ico").stat().st_mtime_ns + 5_000_000_000
            os.utime(source / "module.ico", ns=(icon_stamp, icon_stamp))
            os.utime(shared_header, ns=(icon_stamp - 1, icon_stamp - 1))
            target.project.write_text("""<Project xmlns="http://schemas.microsoft.com/developer/msbuild/2003">
  <PropertyGroup>
    <ConfigurationType>DynamicLibrary</ConfigurationType>
    <WholeProgramOptimization>true</WholeProgramOptimization>
  </PropertyGroup>
  <ItemDefinitionGroup>
    <ClCompile>
      <AdditionalOptions>/vmg %(AdditionalOptions)</AdditionalOptions>
    </ClCompile>
    <ResourceCompile>
      <PreprocessorDefinitions>NDEBUG;%(PreprocessorDefinitions)</PreprocessorDefinitions>
      <Culture>0x0409</Culture>
    </ResourceCompile>
    <Link>
      <AdditionalDependencies>$(IntDir)external.lib;%(AdditionalDependencies)</AdditionalDependencies>
    </Link>
  </ItemDefinitionGroup>
  <ItemGroup>
    <ClCompile Include="one.cpp" />
    <ClCompile Include="two.cpp">
      <AdditionalOptions>/DLOCAL_OPTION %(AdditionalOptions)</AdditionalOptions>
      <WholeProgramOptimization>false</WholeProgramOptimization>
      <OmitFramePointers>false</OmitFramePointers>
      <FunctionLevelLinking>true</FunctionLevelLinking>
    </ClCompile>
    <ClCompile Include="three.cpp">
      <AdditionalOptions>/DREPLACEMENT_OPTION</AdditionalOptions>
      <LinkCompiled>false</LinkCompiled>
    </ClCompile>
    <ResourceCompile Include="module.rc" />
    <ResourceCompile Include="draft.rc"><ExcludedFromBuild>true</ExcludedFromBuild></ResourceCompile>
    <Image Include="module.ico" />
    <CustomBuild Include="external.def">
      <Command>lib.exe /nologo /machine:x86 /def:"%(FullPath)" /out:"$(IntDir)%(Filename).lib"</Command>
      <Outputs>$(IntDir)%(Filename).lib</Outputs>
      <LinkObjects>false</LinkObjects>
    </CustomBuild>
  </ItemGroup>
</Project>""")
            commands = {}
            stamps = {}

            def capture_command(_tool, args, *, output, **kwargs):
                output.parent.mkdir(parents=True, exist_ok=True)
                output.touch()
                commands[output.name] = args
                stamps[output.name] = kwargs["stamp"]
                return True

            with (
                patch("tools.build.sdk.SRC", source.parent),
                patch("tools.build.sdk.tool_path", return_value=Path(__file__)),
                redirect_stdout(StringIO()),
            ):
                build_recovery(
                    target, output, 1, False, None, False, [], capture_command, 0, []
                )
            self.assertIn("/GL", commands["one.obj"])
            self.assertIn("/Oy", commands["one.obj"])
            self.assertIn("/Gy-", commands["one.obj"])
            self.assertEqual(commands["one.obj"].count("/vmg"), 1)
            self.assertNotIn("/DLOCAL_OPTION", commands["one.obj"])
            self.assertEqual(stamps["one.obj"], (source / "one.cpp").stat().st_mtime_ns)
            self.assertIn("/Oy-", commands["two.obj"])
            self.assertIn("/Gy", commands["two.obj"])
            self.assertNotIn("/GL", commands["two.obj"])
            self.assertEqual(commands["two.obj"].count("/vmg"), 1)
            self.assertIn("/DLOCAL_OPTION", commands["two.obj"])
            self.assertIn("/GL", commands["three.obj"])
            self.assertNotIn("/vmg", commands["three.obj"])
            self.assertIn("/DREPLACEMENT_OPTION", commands["three.obj"])
            self.assertIn("/dNDEBUG", commands["module.res"])
            self.assertIn("/l409", commands["module.res"])
            self.assertEqual(stamps["module.res"], icon_stamp)
            self.assertNotIn("draft.res", commands)
            linked = commands["mixed.dll"]
            self.assertIn("/LTCG", linked)
            import_library = toolchain.win_path(output / "obj/external.lib")
            self.assertIn(
                "/def:" + toolchain.win_path(source / "external.def"),
                commands["external.lib"],
            )
            self.assertIn("/out:" + import_library, commands["external.lib"])
            self.assertEqual(linked.count(import_library), 1)
            for name in ("one.obj", "two.obj"):
                self.assertIn(toolchain.win_path(output / "obj" / name), linked)
            self.assertNotIn(toolchain.win_path(output / "obj/three.obj"), linked)
            self.assertIn(toolchain.win_path(output / "obj/module.res"), linked)

    def test_selected_pch_consumer_builds_after_its_producer_and_tracks_it(self):
        with TemporaryDirectory() as scratch:
            root = Path(scratch).resolve()
            source = root / "src"
            source.mkdir()
            out = root / "build"
            target = SimpleNamespace(
                name="module",
                source=source,
                project=source / "module.vcxproj",
                rebuilt=out / "module.dll",
            )
            target.project.write_text(r"""<Project xmlns="http://schemas.microsoft.com/developer/msbuild/2003">
  <ItemDefinitionGroup>
    <ClCompile>
      <PrecompiledHeaderFile>shared.hpp</PrecompiledHeaderFile>
      <PrecompiledHeaderOutputFile>$(IntDir)headers\shared.pch</PrecompiledHeaderOutputFile>
    </ClCompile>
  </ItemDefinitionGroup>
  <ItemGroup>
    <ClCompile Include="consumer.cpp"><PrecompiledHeader>Use</PrecompiledHeader></ClCompile>
    <ClCompile Include="independent.cpp" />
    <ClCompile Include="producer.cpp"><PrecompiledHeader>Create</PrecompiledHeader></ClCompile>
  </ItemGroup>
</Project>""")
            for name in ("consumer.cpp", "independent.cpp", "producer.cpp"):
                (source / name).touch()
            pch = out / "obj/headers/shared.pch"
            producer = out / "obj/producer.obj"
            consumer = out / "obj/consumer.obj"
            calls = []

            def fake_compile(tool, args, **kwargs):
                self.assertEqual(tool, "cl")
                response = Path(args[0][3:].replace("\\", "/"))
                options = response.read_text().splitlines()
                obj = response.with_suffix("")
                self.assertIn("/Fp" + toolchain.win_path(pch), options)
                if obj == producer:
                    self.assertIn("/Ycshared.hpp", options)
                    pch.write_bytes(b"precompiled header")
                else:
                    self.assertEqual(obj, consumer)
                    self.assertIn("/Yushared.hpp", options)
                    self.assertTrue(pch.is_file())
                obj.write_bytes(b"object")
                calls.append(obj)
                return SimpleNamespace(returncode=0)

            def build():
                return build_recovery(
                    target, out, 2, False, "consumer.cpp", False, [], process.run_step, 0, []
                )

            with (
                patch.object(process, "run_tool", side_effect=fake_compile),
                redirect_stdout(StringIO()),
            ):
                build()
                self.assertEqual(calls, [producer, consumer])
                self.assertEqual(
                    recovery_preview_objects(target, out, [source / "consumer.cpp"]), calls
                )
                build()
                self.assertEqual(calls, [producer, consumer])
                pch.unlink()
                build()
                self.assertEqual(calls, [producer, consumer, producer, consumer])


class ExperimentArchiveTests(unittest.TestCase):
    def test_archive_and_restore_preserve_experiment_paths_and_bytes(self):
        with (
            TemporaryDirectory() as scratch,
            patch.object(snapshot, "BUILD", Path(scratch)),
        ):
            original = Path(scratch) / "experiments" / "test-link"
            data = original / "Server" / "Server.dll"
            data.parent.mkdir(parents=True)
            data.write_bytes(b"link result\0" * 4500)
            (original / "empty").mkdir()
            archive = snapshot.archive_experiment(original)
            self.assertFalse(original.exists())
            self.assertEqual(snapshot.restore_experiment(original), original.resolve())
            self.assertEqual(data.read_bytes(), b"link result\0" * 4500)
            self.assertTrue((original / "empty").is_dir())
            self.assertTrue(archive.is_file())
            with self.assertRaises(FileExistsError):
                snapshot.archive_experiment(original)

    def test_linked_paths_cannot_be_archived_or_restored(self):
        with TemporaryDirectory() as scratch, patch.object(snapshot, "BUILD", Path(scratch)):
            original = Path(scratch) / "experiments" / "test-link"
            original.mkdir(parents=True)
            (original / "outside").symlink_to(Path(scratch))
            with self.assertRaisesRegex(ValueError, "Unsupported experiment file"):
                snapshot.archive_experiment(original)
            self.assertTrue(original.is_dir())

            archive = original.with_name("invalid.tar.gz")
            with tarfile.open(archive, "w:gz") as output:
                member = tarfile.TarInfo("invalid/../../outside")
                output.addfile(member)
            with self.assertRaisesRegex(ValueError, "Invalid experiment archive member"):
                snapshot.restore_experiment(original.with_name("invalid"))
            self.assertFalse((archive.parent / "invalid").exists())


class BuildSchedulingTests(unittest.TestCase):
    def test_modules_overlap_without_exceeding_worker_budget(self):
        rendezvous = threading.Barrier(2)
        assigned = {}

        def build_module(name, workers):
            assigned[name] = workers
            rendezvous.wait(timeout=2)

        build_targets(("server", "client"), 7, build_module)
        self.assertEqual(set(assigned), {"server", "client"})
        self.assertEqual(sum(assigned.values()), 7)
        self.assertTrue(all(workers > 0 for workers in assigned.values()))

    def test_single_worker_keeps_modules_sequential(self):
        calls = []
        build_targets(("server", "client"), 1, lambda *args: calls.append(args))
        self.assertEqual(calls, [("server", 1), ("client", 1)])

    def test_single_module_gets_entire_budget(self):
        calls = []
        build_targets(("client",), 8, lambda *args: calls.append(args))
        self.assertEqual(calls, [("client", 8)])

    def test_failed_module_is_reported_after_other_worker_finishes(self):
        completed = threading.Event()

        def build_module(name, workers):
            if name == "server":
                raise RuntimeError("compiler failed")
            completed.set()

        with self.assertRaisesRegex(RuntimeError, "compiler failed"):
            build_targets(("server", "client"), 8, build_module)
        self.assertTrue(completed.is_set())


class SourceOnlyBuildTests(unittest.TestCase):
    def test_external_libraries_are_selected_per_link_target(self):
        expected = {
            "client": {"STRMBASE", "xerces-c_2"},
            "server": {"xerces-c_2"},
            "ginger_sdk": {"xerces-c_2", "steam_api", "zlib"},
            "ginger_graphic_dx": {"xerces-c_2"},
            "ginger_sound_dx": set(),
            "firebird_adapter": {"fbclient_ms"},
            "joshua": {"xerces-c_2"},
            "video_config": {"xerces-c_2"},
        }
        for name, libraries in expected.items():
            with self.subTest(target=name):
                self.assertEqual(sdk.generated_libraries(sdk.get_target(name)), libraries)

    def test_compile_only_skips_external_dependencies(self):
        with (
            patch.object(sdk, "toolchain_inputs", return_value=(0, [])),
            patch.object(sdk, "build_targets"),
            patch.object(sdk, "build_external_imports") as imports,
            patch.object(sdk, "build_static_library") as archive,
        ):
            sdk.build("recovery", compile_only=True)
            sdk.build("client", source_only=True, source="sp2_client")
            imports.assert_not_called()
            archive.assert_not_called()

    def test_source_archives_and_stock_sdk_import_replace_supplied_libraries(self):
        with TemporaryDirectory() as scratch:
            root = Path(scratch).resolve()
            source = root / "src"
            output = root / "build/source"
            native_output = root / "build/source-native"
            server = source / "Server"
            sdk_source = source / "ginger_sdk"
            original_libraries = [
                source / "lib" / name for name in sdk.ORIGINAL_GAME_LIBRARIES
            ]
            for path in (
                server / "golem_pch.cpp",
                source / "golem_pch.cpp",
                server / "resource.h",
                source / "as_invoker_dll.rc",
                source / "as_invoker.manifest",
                source / "hector/assert.cpp",
                source / "hector/golem_state_machine_itf.cpp",
                source / "hector/xml_parse_forward.cpp",
                source / "database/database.cpp",
                source / "libxml/golem_xml.cpp",
                source / "map_engine/CVectorMap.cpp",
                source / "sp2_common/country_data.cpp",
                *original_libraries,
            ):
                path.parent.mkdir(parents=True, exist_ok=True)
                path.touch()
            project = server / "Server.vcxproj"
            project.write_text(
                '<Project xmlns="http://schemas.microsoft.com/developer/msbuild/2003">'
                '<ItemGroup><ResourceCompile Include="../as_invoker_dll.rc"/>'
                '<None Include="../as_invoker.manifest"/></ItemGroup></Project>'
            )
            sdk_source.mkdir()
            original_definition = (
                "LIBRARY ginger_sdk_recovery\nEXPORTS\n   Function @1\n   Variable @2 DATA\n"
            )
            definition = sdk_source / "ginger_sdk.def"
            definition.write_text(original_definition)

            targets = {
                "server": SimpleNamespace(
                    name="server",
                    source=server,
                    project=project,
                    rebuilt=output / "Server/Server.dll",
                    recovery=False,
                    defines=(),
                    libraries=(
                        "hector.lib", str(source / "lib/map_engine.lib"), "winmm.lib",
                        "xerces-c_2.lib",
                    ),
                ),
                "ginger_sdk": SimpleNamespace(
                    source=sdk_source, original=root / "game/ginger_sdk.dll"
                ),
            }
            build_arguments = {}

            def write_output(tool, arguments, *, output, companions=(), **kwargs):
                output.parent.mkdir(parents=True, exist_ok=True)
                for path in (output, *companions):
                    path.write_bytes(b"fixture")
                build_arguments[output] = arguments
                return True

            def write_imports(directory, names, **kwargs):
                self.assertEqual(names, {"xerces-c_2"})
                directory.mkdir(parents=True, exist_ok=True)
                (directory / "xerces-c_2.lib").write_bytes(b"import library")

            with (
                patch.object(sdk, "SRC", source),
                patch.object(sdk, "BUILD", root / "build"),
                patch.object(sdk, "get_target", side_effect=targets.__getitem__),
                patch.object(sdk, "project_sources", return_value=[server / "golem_pch.cpp"]),
                patch.object(sdk, "toolchain_inputs", return_value=(0, [])),
                patch.object(sdk, "tool_path", return_value=Path(__file__)),
                patch.object(sdk, "run_step", side_effect=write_output),
                patch.object(sdk, "build_external_imports", side_effect=write_imports),
                patch.object(sdk, "recovered_library") as recover,
                patch.object(sdk, "archive_members", create=True) as read_original,
                patch.object(dependencies, "archive_members") as read_archive,
                redirect_stdout(StringIO()),
            ):
                self.assertEqual(sdk.build("server", source_only=True, jobs=1), 0)
                self.assertEqual(sdk.build("server", source_only=True, native=True, jobs=1), 0)
                recover.assert_not_called()
                read_original.assert_not_called()
                read_archive.assert_not_called()

            for profile in (output, native_output):
                link_arguments = build_arguments[profile / "Server/Server.dll"]
                self.assertIn("/MANIFEST:NO", link_arguments)
                self.assertIn(toolchain.win_path(profile / "lib/xerces-c_2.lib"), link_arguments)
                self.assertNotIn("/LIBPATH:" + toolchain.win_path(source / "lib"), link_arguments)
                self.assertIn(
                    toolchain.win_path(source / "as_invoker_dll.rc"),
                    build_arguments[profile / "Server/Server.res"],
                )
                for path in original_libraries:
                    self.assertNotIn(path.name, link_arguments)
                    self.assertNotIn(str(path), link_arguments)
                    self.assertNotIn(toolchain.win_path(path), link_arguments)
                    self.assertIn("/NODEFAULTLIB:" + path.name, link_arguments)
                for name in ("hector", "database", "libxml", "ginger_sdk"):
                    self.assertIn(
                        toolchain.win_path(profile / f"lib/{name}_source.lib"), link_arguments
                    )
                self.assertIn("winmm.lib", link_arguments)
                self.assertIn("/Ycgolem_pch.hpp", build_arguments[profile / "lib/golem_pch.obj"])
                self.assertEqual(link_arguments.count(toolchain.win_path(profile / "lib/golem_pch.obj")), 1)
                for obj, header in (
                    ("hector/golem_state_machine_itf", "golem_pch.hpp"),
                    ("database/database", "../golem_pch.hpp"),
                ):
                    args = build_arguments[profile / f"lib/obj/{obj}.obj"]
                    self.assertIn("/Yu" + header, args)
                    self.assertIn("/Fp" + toolchain.win_path(profile / "lib/golem_pch.pch"), args)
                xml = build_arguments[profile / "lib/obj/libxml/golem_xml.obj"]
                self.assertFalse(any(flag.startswith("/Yu") for flag in xml))
                self.assertIn("/Gy-", build_arguments[profile / "lib/obj/database/database.obj"])
                self.assertIn("/Gy", build_arguments[profile / "lib/obj/hector/golem_state_machine_itf.obj"])
            self.assertIn("/GL-", build_arguments[output / "lib/obj/hector/golem_state_machine_itf.obj"])
            self.assertIn("/GL-", build_arguments[output / "lib/obj/database/database.obj"])
            self.assertIn("/GL", build_arguments[output / "lib/obj/libxml/golem_xml.obj"])
            self.assertIn("/LTCG", build_arguments[output / "lib/libxml_source.lib"])
            self.assertIn("/GL-", build_arguments[native_output / "lib/obj/libxml/golem_xml.obj"])
            self.assertNotIn("/LTCG", build_arguments[native_output / "lib/libxml_source.lib"])
            self.assertEqual(
                (output / "lib/ginger_sdk_source.def").read_text(),
                "LIBRARY ginger_sdk\nEXPORTS\n   Function\n   Variable DATA\n",
            )
            self.assertEqual(definition.read_text(), original_definition)


class NativeArchiveTests(unittest.TestCase):
    def test_archived_iterator_algorithm_decorations(self):
        distance = (
            "??$_Distance2@V?$_Vector_iterator@V?$_Vector_val@IV?$allocator@I@std@@"
            "@std@@@std@@H@std@@YAXV?$_Vector_iterator@V?$_Vector_val@IV?$allocator@I@std@@"
            "@std@@@0@0AAHUrandom_access_iterator_tag@0@@Z"
        )
        insert = (
            "??$_Insert@V?$_List_const_iterator@V?$_List_val@IV?$allocator@I@std@@@std@@"
            "@std@@@?$list@IV?$allocator@I@std@@@std@@QAEXV?$_List_const_iterator@V?$_List_val"
            "@IV?$allocator@I@std@@@std@@@1@00Uforward_iterator_tag@1@@Z"
        )
        self.assertTrue(dependencies.is_free_container_helper(distance))
        self.assertFalse(dependencies.is_free_container_helper(insert))

    def test_archived_destroy_range_with_nested_set(self):
        sets = (
            "??$_Destroy_range@V?$allocator@U?$pair@V?$set@IU?$less@I@std@@V?$allocator@I@2@@std@@"
            "V12@@std@@@std@@@std@@YAXPAU?$pair@V?$set@IU?$less@I@std@@V?$allocator@I@2@@std@@"
            "V12@@0@0AAV?$allocator@U?$pair@V?$set@IU?$less@I@std@@V?$allocator@I@2@@std@@"
            "V12@@std@@@0@U_Nonscalar_ptr_iterator_tag@0@@Z"
        )
        strings = (
            "??$_Destroy_range@V?$allocator@VGString@Hector@@@std@@@std@@YAXPAVGString@Hector@@"
            "0AAV?$allocator@VGString@Hector@@@0@U_Nonscalar_ptr_iterator_tag@0@@Z"
        )
        self.assertTrue(dependencies.is_free_container_helper(sets))
        self.assertFalse(dependencies.is_free_container_helper(strings))

    def test_free_container_template_accepts_qualified_class_arguments(self):
        for qualifier in ("U", "V", "AAV", "ABV", "PAV", "QBU"):
            with self.subTest(qualifier=qualifier):
                argument = f"{qualifier}?$_Tree_const_iterator@H@std@@"
                self.assertTrue(
                    dependencies.is_free_container_helper(
                        f"??$_Distance2@{argument}I@std@@YAXXZ"
                    )
                )
                self.assertFalse(
                    dependencies.is_free_container_helper(
                        f"??$_Distance2@{argument}I@Owner@@QAEXXZ"
                    )
                )

    def test_free_storage_helpers_preserve_native_range_abi(self):
        move = (
            "??$_Uninit_move@PAV?$GVector2D@M@Hector@@PAV12@V?$allocator@V?$GVector2D@M@Hector@@"
            "@std@@V12@@std@@YAPAV?$GVector2D@M@Hector@@PAV12@00AAV?$allocator@V?$GVector2D@M@Hector@@"
            "@0@0U_Nonscalar_ptr_iterator_tag@0@@Z"
        )
        columns = (
            "??$_Destroy_range@V?$allocator@VGCol@DB@@@std@@@std@@YAX"
            "PAVGCol@DB@@0AAV?$allocator@VGCol@DB@@@0@U_Nonscalar_ptr_iterator_tag@0@@Z"
        )
        self.assertTrue(dependencies.is_container_template(move))
        self.assertFalse(dependencies.is_container_template(columns))

    def test_only_effective_alias_changes_rewrite_the_library(self):
        def write_library(*args, output, **kwargs):
            output.write_bytes(b"library")

        with (
            TemporaryDirectory() as directory,
            patch.object(dependencies, "llvm_objcopy", return_value=Path(__file__)),
            patch.object(dependencies, "tool_path", return_value=Path(__file__)),
            patch.object(
                dependencies, "archive_members", return_value=[("a.obj", b"coff")]
            ),
            patch.object(dependencies, "coff_functions", return_value={"native"}),
            patch.object(dependencies.subprocess, "run"),
            patch.object(
                dependencies, "run_step", side_effect=write_library
            ) as librarian,
        ):
            root = Path(directory)
            original = root / "original.lib"
            original.write_bytes(b"archive")
            out = root / "out"
            dependencies.recovered_library(original, {"native"}, out)
            self.assertFalse(list(out.rglob("*.obj")))
            dependencies.recovered_library(original, {"native", "absent"}, out)
            self.assertEqual(librarian.call_count, 1)
            dependencies.recovered_library(original, {"absent"}, out)
            self.assertEqual(librarian.call_count, 2)

    def test_native_adapter_name_is_part_of_the_effective_aliases(self):
        def write_library(*args, output, **kwargs):
            output.write_bytes(b"library")

        with (
            TemporaryDirectory() as directory,
            patch.object(dependencies, "llvm_objcopy", return_value=Path(__file__)),
            patch.object(dependencies, "tool_path", return_value=Path(__file__)),
            patch.object(dependencies, "archive_members", return_value=[]),
            patch.object(dependencies, "coff_functions", return_value={"@ConstructNative@4"}),
            patch.object(dependencies.subprocess, "run") as objcopy,
            patch.object(dependencies, "run_step", side_effect=write_library) as librarian,
        ):
            root = Path(directory)
            original, adapter = root / "original.lib", root / "native.obj"
            original.write_bytes(b"archive")
            adapter.write_bytes(b"coff")
            for symbol in ("??0Map@@QAE@XZ", "??0OtherMap@@QAE@XZ"):
                dependencies.recovered_library(
                    original, {symbol}, root / "out", native_objects=(adapter,),
                    native_adapters={"@ConstructNative@4": symbol},
                )
                self.assertIn(
                    f"--redefine-sym=@ConstructNative@4=__sp2_native_{symbol}",
                    objcopy.call_args.args[0],
                )
            self.assertEqual(librarian.call_count, 2)

    def test_complete_member_removal_keeps_shared_native_definitions(self):
        with (
            TemporaryDirectory() as directory,
            patch.object(
                dependencies, "archive_members",
                return_value=[("recovered.obj", b"recovered"), ("retained.obj", b"retained")],
            ),
            patch.object(
                dependencies, "coff_functions",
                side_effect=[{"source_method", "shared_method"}, {"shared_method"}],
            ),
        ):
            original = Path(directory) / "original.lib"
            original.write_bytes(b"archive")
            self.assertEqual(
                dependencies.replaced_member_symbols(original, {"recovered.obj"}),
                {"source_method"},
            )

    def test_complete_member_removal_does_not_reinsert_native_object(self):
        def write_library(*args, output, **kwargs):
            output.write_bytes(b"library")

        with (
            TemporaryDirectory() as directory,
            patch.object(dependencies, "tool_path", return_value=Path(__file__)),
            patch.object(
                dependencies, "archive_members",
                return_value=[("recovered.obj", b"coff"), ("retained.obj", b"coff")],
            ),
            patch.object(dependencies, "run_step", side_effect=write_library) as librarian,
        ):
            root = Path(directory)
            original = root / "original.lib"
            original.write_bytes(b"archive")
            output = root / "out"
            for name in ("recovered.obj", "recovered.obj", "retained.obj"):
                dependencies.recovered_library(original, set(), output, remove_members={name})
            self.assertEqual(librarian.call_count, 2)
            self.assertEqual(librarian.call_args.args[1][3:], ["/REMOVE:retained.obj"])
            with self.assertRaisesRegex(ValueError, "Missing members.*missing.obj"):
                dependencies.recovered_library(
                    original, set(), output, remove_members={"missing.obj"}
                )


class ToolchainTests(unittest.TestCase):
    def test_runner_uses_path_and_honors_an_explicit_wine(self):
        with (
            patch.dict(os.environ, clear=True),
            patch.object(toolchain.shutil, "which", return_value="/bin/wine") as which,
        ):
            self.assertEqual(toolchain.runner_path(), Path("/bin/wine"))
            which.assert_called_once_with("wine")
            os.environ["WINE"] = "/other/bin/wine"
            which.return_value = None
            with self.assertRaisesRegex(FileNotFoundError, "/other/bin/wine"):
                toolchain.runner_path()
            which.assert_called_with("/other/bin/wine")
            os.environ["WIBO"] = "/other/bin/wibo"
            with self.assertRaisesRegex(FileNotFoundError, "/other/bin/wibo"):
                toolchain.runner_path()
            which.assert_called_with("/other/bin/wibo")

    def test_tool_paths_and_prefix(self):
        with patch.dict(os.environ, {"LINK": "/DEBUG", "CL": "/Od"}, clear=True):
            env = toolchain.environment()
            self.assertEqual(Path(env["WINEPREFIX"]), toolchain.ROOT / ".local/wine")
            self.assertEqual(
                env["WINEPATH"].split(";"),
                [toolchain.win_path(toolchain.VC / "bin"),
                 toolchain.win_path(toolchain.SDK / "Bin")],
            )
            self.assertNotIn("CL", env)
            self.assertNotIn("LINK", env)
            os.environ["WINEPREFIX"] = "/external/prefix"
            os.environ["WINEDLLOVERRIDES"] = "mshtml="
            self.assertEqual(toolchain.environment()["WINEPREFIX"], "/external/prefix")
            self.assertEqual(
                toolchain.environment()["WINEDLLOVERRIDES"],
                "mshtml=;msvcr100,msvcp100=n",
            )

    def test_link_uses_the_selected_in_process_writer_without_changing_vc(self):
        with TemporaryDirectory() as directory:
            vc = Path(directory)
            tools = vc / "bin"
            tools.mkdir()
            (tools / "link.exe").write_bytes(b"linker")
            (tools / "mspdb100.dll").write_bytes(b"original")
            (tools / "mspdbcore.dll").write_bytes(b"writer")
            for dll in toolchain.VC_RUNTIME:
                (tools / dll).write_bytes(b"runtime")
            with toolchain.tool_executable("link", vc, {}) as linker:
                self.assertNotEqual(linker.parent, tools)
                self.assertEqual(linker.read_bytes(), b"linker")
                self.assertEqual(linker.with_name("mspdb100.dll").read_bytes(), b"writer")
                for dll in toolchain.VC_RUNTIME:
                    self.assertEqual(linker.with_name(dll).read_bytes(), b"runtime")
            self.assertFalse(linker.exists())
            self.assertEqual((tools / "mspdb100.dll").read_bytes(), b"original")
            env = {"WIBO": "wibo"}
            with toolchain.tool_executable("link", vc, env) as linker:
                self.assertEqual(linker, tools / "link.exe")
                self.assertIn("_MSPDBSRV_ENDPOINT_", env)

    def test_switching_compiler_or_linker_rebuilds_with_the_selected_toolchain(self):
        with TemporaryDirectory() as scratch:
            root = Path(scratch)
            alternate = root / "vc10sp1"
            for tool, name, flag, directory in (
                ("cl", "source.obj", "/I", "include"),
                ("link", "module.dll", "/LIBPATH:", "lib"),
            ):
                with self.subTest(tool=tool):
                    output = root / name

                    def write_output(*args, vc, output=output, **kwargs):
                        output.write_text(vc.name)
                        return SimpleNamespace(returncode=0)

                    params = {"cwd": root, "output": output, "stamp": 0}
                    with patch.object(process, "run_tool", side_effect=write_output):
                        self.assertTrue(process.run_step(tool, [], **params))
                        self.assertFalse(process.run_step(tool, [], **params))
                        self.assertTrue(
                            process.run_step(tool, [], vc=alternate, **params)
                        )
                        self.assertEqual(output.read_text(), "vc10sp1")
                        response = output.with_suffix(output.suffix + ".rsp")
                        alternate_response = response.read_text()
                        self.assertIn(
                            flag + toolchain.win_path(alternate / directory),
                            alternate_response,
                        )
                        self.assertFalse(
                            process.run_step(tool, [], vc=alternate, **params)
                        )
                        self.assertTrue(process.run_step(tool, [], **params))
                        self.assertEqual(output.read_text(), toolchain.VC.name)
                        response.write_text(alternate_response)
                        os.utime(output, ns=(0, 0))
                        self.assertTrue(
                            process.run_step(tool, [], vc=alternate, **params)
                        )
                        self.assertEqual(output.read_text(), "vc10sp1")


class HeaderDependencyTests(unittest.TestCase):
    def test_include_trace_rebuilds_only_for_the_recorded_header(self):
        with TemporaryDirectory() as scratch:
            root = Path(scratch)
            header = root / "Dependency.hpp"
            header.write_text("old header")
            output = root / "source.obj"

            def compile_output(*args, stdout, **kwargs):
                output.write_bytes(b"object")
                stdout.write(
                    f"Note: including file:  {toolchain.win_path(header).lower()}\r\n".encode()
                )
                return SimpleNamespace(returncode=0)

            def build():
                return process.run_step(
                    "cl",
                    ["source.cpp"],
                    cwd=root,
                    output=output,
                    stamp=0,
                    include_time=process.msvc_include_time,
                )

            with patch.object(process, "run_tool", side_effect=compile_output):
                self.assertTrue(build())
                self.assertFalse(build())
                (root / "Unrelated.hpp").touch()
                self.assertFalse(build())
                updated = output.stat().st_mtime_ns + 1
                os.utime(header, ns=(updated, updated))
                self.assertTrue(build())
                self.assertFalse(build())
                header.unlink()
                self.assertTrue(build())


class LinkSnapshotTests(unittest.TestCase):
    def setUp(self):
        temporary = TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name).resolve()
        self.target = snapshot.get_target("server")
        self.source = self.root / "release" / self.target.source.name
        self.source.mkdir(parents=True)
        self.obj = self.source / "part.obj"
        self.obj.write_bytes(b"original")
        self.pch = self.source / "obj/headers/common build.pch"
        self.pch.parent.mkdir(parents=True)
        self.pch.write_bytes(b"fixture")
        self.compile_response = self.obj.with_suffix(".obj.rsp")
        self.compile_response.write_text(
            f'/O2\n/Gy-\n/GL\n/Yugolem_pch.hpp\n"/Fp{toolchain.win_path(self.pch)}"\n'
            f"/Fo{toolchain.win_path(self.obj)}\n{toolchain.win_path(self.root / 'part.cpp')}\n"
        )
        self.dll = self.source / self.target.rebuilt.name
        response = self.dll.with_suffix(".dll.rsp")
        response.write_text(
            f"/OUT:{toolchain.win_path(self.dll)}\n{toolchain.win_path(self.obj)}\n"
        )
        self.dll.write_bytes(b"fixture")
        (self.source / self.target.pdb.name).write_bytes(b"fixture")

    def test_snapshot_relocates_response_and_owns_its_input_bytes(self):
        root, dll, obj = self.root, self.dll, self.obj
        output = root / "new variant"
        with patch.object(snapshot, "validate_products"):
            frozen = snapshot.snapshot("server", output, root / "release")
            nested = snapshot.snapshot("server", root / "nested", output)
            obj.write_bytes(b"changed")
            self.assertEqual((frozen.parent / obj.name).read_bytes(), b"original")
            self.assertEqual((nested.parent / obj.name).read_bytes(), b"original")
            self.assertEqual(
                (nested.parent / self.pch.relative_to(self.source)).read_bytes(),
                self.pch.read_bytes(),
            )
            self.assertEqual(
                frozen.read_text().splitlines(),
                [
                    f'"/OUT:{toolchain.win_path(frozen.parent / dll.name)}"',
                    f'"{toolchain.win_path(frozen.parent / obj.name)}"',
                ],
            )

    def test_snapshot_rejects_inputs_changed_during_copy(self):
        copy = snapshot.copy_input

        def mutate(source, destination):
            copy(source, destination)
            if source == self.obj:
                source.write_bytes(b"changed during snapshot")

        output = self.root / "raced variant"
        with (
            patch.object(snapshot, "copy_input", side_effect=mutate),
            self.assertRaisesRegex(RuntimeError, "changed while taking snapshot"),
        ):
            snapshot.snapshot("server", output, self.root / "release")
        self.assertFalse((output / self.target.source.name).exists())

    def test_snapshot_captures_shared_library_from_build_root(self):
        archive = self.source.parent / "lib" / "shared source.lib"
        archive.parent.mkdir()
        archive.write_bytes(b"shared archive")
        response = self.dll.with_suffix(".dll.rsp")
        with response.open("a") as stream:
            stream.write(snapshot.response_argument(toolchain.win_path(archive)) + "\n")
        self.dll.touch()

        with patch.object(snapshot, "validate_products"):
            output = self.root / "frozen"
            frozen = snapshot.snapshot("server", output, self.root / "release")
            archive.write_bytes(b"new live archive")
            nested = snapshot.snapshot("server", self.root / "nested", output)

        for launcher in (frozen, nested):
            local = launcher.parent / "lib/shared" / archive.name
            self.assertEqual(local.read_bytes(), b"shared archive")
            text = launcher.read_text()
            self.assertIn(toolchain.win_path(local), text)
            self.assertNotIn(toolchain.win_path(archive), text)

    def test_stage_variant_relocates_the_complete_graph(self):
        sibling = Path("shared-obj/hector/other.obj")
        (self.source / sibling).parent.mkdir(parents=True)
        (self.source / sibling).write_bytes(b"sibling object")
        sibling_response = sibling.with_suffix(".obj.rsp")
        sibling_source = self.root / "src/hector/other.cpp"
        (self.source / sibling_response).write_text(
            f"/Fo{toolchain.win_path(self.source / sibling)}\n"
            f"{toolchain.win_path(sibling_source)}\n"
        )
        archive = self.source.parent / "lib" / "shared source.lib"
        archive.parent.mkdir()
        archive.write_bytes(b"shared archive")
        resource = self.source / "module.res"
        resource.write_bytes(b"resource")
        with self.dll.with_suffix(".dll.rsp").open("a") as stream:
            for path in (self.source / sibling, archive, resource):
                stream.write(snapshot.response_argument(toolchain.win_path(path)) + "\n")
        self.dll.touch()
        frozen = self.root / "frozen"
        with patch.object(snapshot, "validate_products"):
            frozen_link = snapshot.snapshot("server", frozen, self.root / "release")

        variant = self.root / "private variant"
        object_path = Path(self.obj.name)
        source = self.root / "src/part.cpp"
        launcher = snapshot.stage_variant("server", frozen, variant, sources={object_path: source})
        out = variant / self.target.source.name
        self.assertEqual(launcher.parent, out)
        self.assertEqual(
            launcher.read_text().splitlines(),
            [snapshot.response_argument(value) for value in (
                "/OUT:" + toolchain.win_path(out / self.dll.name),
                toolchain.win_path(out / object_path),
                toolchain.win_path(out / sibling),
                toolchain.win_path(out / "lib/shared" / archive.name),
                toolchain.win_path(out / resource.name),
            )],
        )
        pch_path = self.pch.relative_to(self.source)
        compile_response = out / self.compile_response.name
        self.assertEqual(
            compile_response.read_text().splitlines(),
            [
                "/O2", "/Gy-", "/GL", "/Yugolem_pch.hpp",
                snapshot.response_argument("/Fp" + toolchain.win_path(out / pch_path)),
                snapshot.response_argument("/Fo" + toolchain.win_path(out / object_path)),
                snapshot.response_argument(toolchain.win_path(source)),
            ],
        )
        self.assertEqual((out / pch_path).read_bytes(), b"fixture")
        self.assertEqual((out / "lib/shared" / archive.name).read_bytes(), b"shared archive")
        self.assertEqual((out / resource.name).read_bytes(), b"resource")
        self.assertEqual(
            (out / sibling_response).read_text().splitlines(),
            [snapshot.response_argument("/Fo" + toolchain.win_path(out / sibling)),
             toolchain.win_path(sibling_source)],
        )
        self.assertFalse((out / self.dll.name).exists())
        self.assertFalse((out / self.target.pdb.name).exists())
        self.assertFalse((out / object_path).exists())

        (out / object_path).write_bytes(b"recompiled object")
        (out / sibling).write_bytes(b"recompiled sibling")
        compile_response.write_text("modified response\n")
        self.assertEqual((frozen_link.parent / object_path).read_bytes(), b"original")
        self.assertEqual((frozen_link.parent / sibling).read_bytes(), b"sibling object")
        self.assertIn("/O2", (frozen_link.parent / self.compile_response.name).read_text())
        with self.assertRaises(FileExistsError):
            snapshot.stage_variant("server", frozen, variant)
        with self.assertRaisesRegex(ValueError, "Variant output overlaps"):
            snapshot.stage_variant("server", frozen, frozen)

    def test_stage_variant_rejects_unlinked_and_pch_producer_overrides(self):
        self.compile_response.write_text(self.compile_response.read_text().replace("/Yu", "/Yc"))
        self.dll.touch()
        frozen = self.root / "frozen"
        with patch.object(snapshot, "validate_products"):
            snapshot.snapshot("server", frozen, self.root / "release")
        variant = self.root / "variant"
        for obj, message in (("missing.obj", "linked objects"), (self.obj.name, "replace the PCH")):
            with self.subTest(obj=obj), self.assertRaisesRegex(ValueError, message):
                snapshot.stage_variant(
                    "server", frozen, variant, sources={Path(obj): self.root / "new.cpp"},
                )
            self.assertFalse((variant / self.target.source.name).exists())

    def test_overrides_preserve_flags_and_use_frozen_inputs(self):
        frozen = self.root / "frozen"
        with patch.object(snapshot, "validate_products"):
            original_link = snapshot.snapshot("server", frozen, self.root / "release")
        variant = self.root / "new variant"
        source = variant / "new source.cpp"
        obj = variant / self.obj.name
        compiler = snapshot.compile_override("server", frozen, Path(self.obj.name), source, obj)
        self.assertEqual(
            compiler.read_text().splitlines(),
            [
                "/O2", "/Gy-", "/GL", "/Yugolem_pch.hpp",
                f'"/Fp{toolchain.win_path(original_link.parent / self.pch.relative_to(self.source))}"',
                f'"/Fo{toolchain.win_path(obj)}"',
                f'"{toolchain.win_path(source)}"',
            ],
        )
        linker = snapshot.link_override("server", frozen, variant, {Path(self.obj.name): obj})
        self.assertEqual(
            linker.read_text().splitlines(),
            [f'"/OUT:{toolchain.win_path(linker.parent / self.dll.name)}"',
             f'"{toolchain.win_path(obj)}"'],
        )
        self.assertNotIn(toolchain.win_path(obj), original_link.read_text())
        with self.assertRaisesRegex(ValueError, "overlaps a build graph"):
            snapshot.link_override("server", frozen, frozen)
        with self.assertRaisesRegex(ValueError, "overlaps a build graph"):
            snapshot.compile_override(
                "server", frozen, Path(self.obj.name), source, original_link.parent / obj.name
            )

    def test_overrides_reject_cross_module_outputs_and_live_inputs(self):
        frozen = self.root / "frozen"
        with patch.object(snapshot, "validate_products"):
            snapshot.snapshot("server", frozen, self.root / "release")
        variant = self.root / "variant"
        obj = Path(self.obj.name)
        with self.assertRaisesRegex(ValueError, "Variant output overlaps"):
            snapshot.compile_override(
                "server", frozen, obj, variant / "variant.cpp", frozen / "Client" / obj
            )
        with self.assertRaisesRegex(ValueError, "Variant output overlaps"):
            snapshot.link_override("server", frozen, frozen / "Client")
        with self.assertRaisesRegex(ValueError, "Variant input overlaps"):
            snapshot.link_override(
                "server", frozen, variant, {obj: snapshot.BUILD / "release" / obj}
            )
        for profile in ("native", "source", "source-native", "recovery"):
            with self.subTest(profile=profile), self.assertRaisesRegex(
                ValueError, "Variant input overlaps"
            ):
                snapshot.link_override(
                    "server", frozen, variant,
                    additional_objects=(snapshot.BUILD / profile / obj,),
                )

    def test_compile_override_rejects_hardlinked_output(self):
        frozen = self.root / "frozen"
        with patch.object(snapshot, "validate_products"):
            baseline = snapshot.snapshot("server", frozen, self.root / "release").parent
        for name in (self.obj.name, self.compile_response.name):
            with self.subTest(name=name):
                variant = self.root / name
                variant.mkdir()
                (variant / name).hardlink_to(baseline / name)
                with self.assertRaisesRegex(ValueError, "multiple hard links"):
                    snapshot.compile_override(
                        "server", frozen, Path(self.obj.name), self.root / "new.cpp",
                        variant / self.obj.name,
                    )

    def test_snapshot_rejects_a_new_link_input_with_old_products(self):
        info = self.dll.stat()
        os.utime(self.obj, ns=(info.st_atime_ns, info.st_mtime_ns + 1_000_000_000))
        with self.assertRaisesRegex(RuntimeError, "newer than the DLL"):
            snapshot.snapshot(
                "server", self.root / "stale variant", self.root / "release"
            )

    def test_snapshot_copies_a_refreshed_symbol_probe_and_its_pch(self):
        linked_time = self.dll.stat().st_mtime_ns
        source_object = self.source / "obj/sp2_common" / self.obj.name
        source_object.parent.mkdir(parents=True)
        self.obj.rename(source_object)
        link_response = self.dll.with_suffix(".dll.rsp")
        link_response.write_text(
            f"/OUT:{toolchain.win_path(self.dll)}\n{toolchain.win_path(source_object)}\n"
        )
        os.utime(link_response, ns=(linked_time, linked_time))
        probe = source_object.with_suffix(".symbols.obj")
        probe.write_bytes(b"refreshed symbols")
        pch = self.source / "golem_pch.symbols.pch"
        pch.write_bytes(b"native PCH")
        probe_response = probe.with_suffix(".obj.rsp")
        probe_response.write_text("/Fp" + toolchain.win_path(pch) + "\n")
        refreshed = linked_time + 1_000_000_000
        for path in (probe, pch, probe_response):
            os.utime(path, ns=(refreshed, refreshed))

        with patch.object(snapshot, "validate_products"):
            frozen = snapshot.snapshot("server", self.root / "frozen", self.root / "release")
        self.assertEqual(
            (frozen.parent / probe.relative_to(self.source)).read_bytes(),
            probe.read_bytes(),
        )
        copied_pch = frozen.parent / pch.name
        self.assertEqual(copied_pch.read_bytes(), pch.read_bytes())
        self.assertEqual(
            (frozen.parent / probe_response.relative_to(self.source)).read_text(),
            "/Fp" + toolchain.win_path(copied_pch) + "\n",
        )


if __name__ == "__main__":
    unittest.main()
