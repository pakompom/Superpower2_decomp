"""Build source-covered SP2 modules using the original project source order."""

from __future__ import annotations

import os
import re
import xml.etree.ElementTree as ET
from concurrent.futures import ThreadPoolExecutor, as_completed
from functools import cache, partial
from pathlib import Path, PureWindowsPath
from time import perf_counter

from .dependencies import (
    archive_members,
    build_static_library,
    container_symbols,
    recovered_library,
    recovered_symbols,
    replaced_member_symbols,
)
from .import_libraries import IMPORT_LIBRARIES, build_import_libraries as build_external_imports
from .process import msvc_include_time, run_step
from .project import BUILD, get_target, target_names
from .project import SOURCE as SRC
from .toolchain import VC, include_paths, library_paths, tool_path, win_path

DEFAULT_JOBS = min(8, os.cpu_count() or 1)
GENERATED_LIBRARIES = IMPORT_LIBRARIES | {"STRMBASE", "zlib"}
MSBUILD = {"m": "http://schemas.microsoft.com/developer/msbuild/2003"}
RELEASE_WIN32 = "'$(Configuration)|$(Platform)'=='Release|Win32'"
RELEASE_FLAGS = (
    "/nologo",
    "/c",
    "/O2",
    "/Ob2",
    "/Oi",
    "/Ot",
    "/Oy",
    "/GF",
    "/MD",
    "/Gy-",
    "/Zc:forScope",
    "/Zc:wchar_t",
    "/GR",
    "/EHsc",
    "/GS",
    "/fp:precise",
    "/vmg",
    "/W4",
    "/wd4189",
    "/Z7",
)
WINDOWS_LIBRARIES = (
    "kernel32.lib",
    "user32.lib",
    "gdi32.lib",
    "winspool.lib",
    "comdlg32.lib",
    "advapi32.lib",
    "shell32.lib",
    "ole32.lib",
    "oleaut32.lib",
    "uuid.lib",
    "odbc32.lib",
    "odbccp32.lib",
)
SHARED_SOURCE_LIBRARIES = {
    "hector": ("hector", "golem_*.cpp"),
    "database": ("database", "*.cpp"),
    "libxml": ("libxml", "*.cpp"),
}
ORIGINAL_GAME_LIBRARIES = {
    "ginger sdk.lib",
    *(
        name + suffix + ".lib"
        for name in (*SHARED_SOURCE_LIBRARIES, "map_engine", "sp2_common_lib", "rgapi")
        for suffix in ("", "_d")
    ),
}
XML_PARSER_DESTRUCTOR = "??1GXMLParser@@QAE@XZ"
XML_PARSER_FILE = "?Parse@GXMLParser@@QAEPAV?$GTree@VGXMLNode@@@Hector@@AAVGFile@3@@Z"
XML_NODE_VALUE = (
    "?Get_XML_Node_Value@CXML_Util@@QAE_NPBV?$GTreeNode@VGXMLNode@@@Hector@@"
    "VGString@3@AAV43@@Z"
)
MAP_LTCG_METHODS = {
    "?CloseAllViews@GVectorMap@Map@@QAEXXZ",
    "?CloseAllViews@GRasterMap@Map@@QAEXXZ",
    # Preserve the shipped geometry calling conventions for source callers.
    "?NbInners@GFace@Map@@QBEIXZ",
    "?Outer@GFace@Map@@QBEPBVGPolygon@2@XZ",
    "?BoundingBox@GFace@Map@@QBEABUGBox@2@XZ",
    "?Contains@GFace@Map@@QBE_NABUGPoint@2@@Z",
    "?NbFaces@GMultiface@Map@@QBEIXZ",
    "?Id@GMultiface@Map@@QBEIXZ",
}
MAP_NATIVE_ADAPTERS = {
    "@ConstructMultifaceMapNative@4": "??0GMultifaceMap@Map@@QAE@XZ",
    "@ConstructLoneAreaMapNative@4": "??0GLoneAreaMap@Map@@QAE@XZ",
    "@ConstructCurveMapNative@4": "??0GCurveMap@Map@@QAE@XZ",
    "@DestructMultifaceMapNative@4": "??1GMultifaceMap@Map@@UAE@XZ",
    "@DestructLoneAreaMapNative@4": "??1GLoneAreaMap@Map@@UAE@XZ",
    "@DestructCurveMapNative@4": "??1GCurveMap@Map@@UAE@XZ",
    "@DestructContinuousRasterMapNative@4": "??1GContinuousRasterMap@Map@@UAE@XZ",
}
LTCG_TEMPLATES = {
    # The shipped GUI inlines this Hector header implementation.
    "?Distance@?$GVector2D@M@Hector@@QBEMABV12@@Z",
    # The shipped event handlers specialize the destructor's receiver to ESI.
    "??1?$GSmartPtr@VGGameEvent@Event@SDK@@@Hector@@QAE@XZ",
    # The shipped objective copy takes the source in EDI and the receiver
    # on the stack. Preserve the native SDK event callers' convention.
    "??0GGameObjective@SP2@@QAE@ABV01@@Z",
}
XML_TREE_CLEANUP = {
    # Source and map callers inline the outer tree destructor and specialize
    # the nested cleanup calls. Preserve the native DAL implementations too.
    "??1?$GTree@VGXMLNode@@@Hector@@QAE@XZ",
    "??_G?$GTree@VGXMLNode@@@Hector@@QAEPAXI@Z",
    "??1?$GTreeNode@VGXMLNode@@@Hector@@QAE@XZ",
    "??_G?$GTreeNode@VGXMLNode@@@Hector@@QAEPAXI@Z",
    "?ClearChilds@?$GTreeNode@VGXMLNode@@@Hector@@QAEXXZ",
    "??1GXMLNode@@QAE@XZ",
    "??1GXMLAttribute@@QAE@XZ",
    "??_GGXMLAttribute@@QAEPAXI@Z",
    (
        "??$_Destroy_range@V?$allocator@VGXMLAttribute@@@std@@@std@@YAX"
        "PAVGXMLAttribute@@0AAV?$allocator@VGXMLAttribute@@@0@U_Nonscalar_ptr_iterator_tag@0@@Z"
    ),
}
MODULE_LTCG_TEMPLATES = {
    "server": {
        # The server's missile-statistic callers specialize joined-vector
        # iteration and cleanup receivers to ESI or EAX.
        "?Begin@?$GJoinedVectors@VGNuclearMissile@SP2@@@Hector@@QAEAAVGIterator@12@XZ",
        "??EGIterator@?$GJoinedVectors@VGNuclearMissile@SP2@@@Hector@@QAEAAV012@H@Z",
        "??1?$GJoinedVectors@VGNuclearMissile@SP2@@@Hector@@QAE@XZ",
        "??1GIterator@?$GJoinedVectors@VGNuclearMissile@SP2@@@Hector@@QAE@XZ",
        # SendPlayersList's unwind action passes the player's receiver in ESI.
        "??1Player@GGetPlayersList@Event@SP2@@QAE@XZ",
        # The stock missile copy uses EAX for the receiver and ECX for the
        # source. Preserve the native strategic event callers' convention.
        "??0GLaunchedNuke@SP2@@QAE@ABV01@@Z",
        # The load unwind action passes the missile receiver in EAX.
        "??1GLaunchedNuke@SP2@@QAE@XZ",
        # The server's region loader omits the allocator argument here.
        (
            "??$_Destroy_range@V?$allocator@U?$pair@V?$set@IU?$less@I@std@@V?$allocator@I@2@@std@@"
            "V12@@std@@@std@@@std@@YAXPAU?$pair@V?$set@IU?$less@I@std@@V?$allocator@I@2@@std@@"
            "V12@@0@0AAV?$allocator@U?$pair@V?$set@IU?$less@I@std@@V?$allocator@I@2@@std@@"
            "V12@@std@@@0@U_Nonscalar_ptr_iterator_tag@0@@Z"
        ),
    },
}
MODULE_NATIVE_TEMPLATES = {
    # The client's 119-byte unsigned reserve passes the allocator at this+0xc.
    # The server uses the 117-byte specialization with the count in ECX.
    "client": {"?allocate@?$allocator@I@std@@QAEPAII@Z"},
    # The server's unsigned hash-set insert uses the native ECX receiver.
    "server": {
        (
            "?_Insert@?$_Hash@V?$_Hset_traits@IV?$hash_compare@IU?$less@I@std@@@stdext@@"
            "V?$allocator@I@std@@$0A@@std@@@std@@IAE?AU?$pair@V?$_List_const_iterator@"
            "V?$_List_val@IV?$allocator@I@std@@@std@@@std@@_N@2@ABIV?$_List_const_iterator@"
            "V?$_List_val@IV?$allocator@I@std@@@std@@@2@@Z"
        ),
    },
}


def release_win32(element):
    return element.get("Condition", "").replace(" ", "") in ("", RELEASE_WIN32)


def release_properties(element):
    return {
        child.tag.rsplit("}", 1)[-1]: (child.text or "").strip()
        for child in element
        if release_win32(child)
    }


def project_items(project, directory, item):
    for node in project.findall(f"m:ItemGroup/m:{item}", MSBUILD):
        path = directory / node.attrib["Include"].replace("\\", "/")
        yield path, release_properties(node)


def links_object(options):
    return options.get("LinkCompiled", "true").lower() != "false"


def project_files(target, item, *, linked_only=False):
    project = ET.parse(target.project).getroot()
    return [
        path
        for path, options in project_items(project, target.source, item)
        if not linked_only or links_object(options)
    ]


def project_sources(target, *, linked_only=False):
    return project_files(target, "ClCompile", linked_only=linked_only)


def release_settings(project, path):
    """Read the ordinary project settings shared by the Win32 recovery builds."""
    group_path, _, child_path = path.partition("/")
    settings = {}
    for group in project.findall(group_path, MSBUILD):
        if not release_win32(group):
            continue
        section = group.find(child_path, MSBUILD) if child_path else group
        if section is not None:
            settings.update(release_properties(section))
    return settings


def msbuild_items(value, separator=";"):
    return [
        item.strip()
        for item in value.split(separator)
        if item.strip() and not item.strip().startswith("%(")
    ]


def generated_libraries(target):
    """Resolve the libraries needed before scheduling parallel module links."""
    if target.recovery:
        project = ET.parse(target.project).getroot()
        linker = release_settings(project, "m:ItemDefinitionGroup/m:Link")
        dependencies = msbuild_items(linker.get("AdditionalDependencies", ""))
    else:
        dependencies = target.libraries
    return GENERATED_LIBRARIES.intersection(PureWindowsPath(lib).stem for lib in dependencies)


def build_import_libraries(target, project, out, response, project_path):
    for definition, options in project_items(project, target.source, "CustomBuild"):
        if (
            definition.suffix.lower() != ".def"
            or options.get("ExcludedFromBuild", "false").lower() == "true"
        ):
            continue
        declared_output = options.get("Outputs", "")
        command = (
            f'lib.exe /nologo /machine:x86 /def:"%(FullPath)" /out:"{declared_output}"'
        )
        library = project_path(declared_output.replace("%(Filename)", definition.stem))
        if library.suffix.lower() != ".lib" or not library.is_relative_to(out / "obj"):
            raise ValueError(f"Unsupported import library output for {definition}")
        if options.get("GingerSDKImport", "false").lower() == "true":
            sdk_definition = get_target("ginger_sdk").source / "ginger_sdk.def"
            if definition.resolve() != sdk_definition.resolve():
                raise ValueError(f"Expected the Ginger SDK export definition: {sdk_definition}")
            build_sdk_import_library(library, response)
            continue
        # MSBuild runs the declared librarian command. Reproduce its arguments
        # directly so the host build can invoke lib.exe without a Windows shell.
        if options.get("Command", "").casefold().split() != command.casefold().split():
            raise ValueError(f"Unsupported import library CustomBuild for {definition}")
        inputs = [
            definition,
            tool_path("lib", vc=target.visual_cpp or VC),
            *map(
                project_path, msbuild_items(options.get("AdditionalDependencies", ""))
            ),
        ]
        response(
            "lib",
            [
                "/nologo",
                "/machine:x86",
                "/def:" + win_path(definition),
                "/out:" + win_path(library),
            ],
            cwd=target.source,
            output=library,
            stamp=max(path.stat().st_mtime_ns for path in inputs),
        )


def compile_resources(target, project, out, response, compiler_time, project_path):
    sources = list(project_items(project, target.source, "ResourceCompile"))
    if not sources:
        return []
    # The resource compiler does not use the C++ compiler's include trace.
    header_dirs = {
        target.source,
        SRC / "includes",
        *(path.parent for path, _ in project_items(project, target.source, "ClCompile")),
    }
    header_time = max(
        compiler_time,
        (SRC / "golem_pch.hpp").stat().st_mtime_ns,
        *(
            path.stat().st_mtime_ns
            for directory in header_dirs
            for path in directory.rglob("*")
            if path.suffix.lower() in (".h", ".hpp", ".inl")
        ),
    )
    settings = release_settings(project, "m:ItemDefinitionGroup/m:ResourceCompile")
    inputs = [
        path
        for kind in ("ClInclude", "Image", "None")
        for path, _ in project_items(project, target.source, kind)
    ]
    resources = []
    for path, options in sources:
        options = settings | options
        if options.get("ExcludedFromBuild", "false").lower() == "true":
            continue
        resource = recovery_object(target, out, path).with_suffix(".res")
        args = ["/nologo", "/r", "/fo" + win_path(resource)]
        args.extend(
            "/d" + value
            for value in msbuild_items(options.get("PreprocessorDefinitions", ""))
        )
        args.extend(
            "/i" + win_path(project_path(value))
            for value in msbuild_items(options.get("AdditionalIncludeDirectories", ""))
        )
        if culture := options.get("Culture"):
            args.append(f"/l{int(culture, 0):x}")
        args.extend(msbuild_items(options.get("AdditionalOptions", ""), " "))
        response(
            "rc",
            [*args, win_path(path)],
            cwd=target.source,
            output=resource,
            stamp=max(
                header_time,
                tool_path("rc", vc=target.visual_cpp or VC).stat().st_mtime_ns,
                *(dependency.stat().st_mtime_ns for dependency in (path, *inputs)),
            ),
        )
        resources.append(resource)
    return resources


def common_sources():
    return sorted((SRC / "sp2_common").glob("*.cpp"))


def select_sources(target, names, candidates):
    selected = []
    for name in names:
        found = [path for path in candidates if path.name == name]
        if len(found) != 1:
            issue = "ambiguous" if found else "unknown"
            raise ValueError(f"{issue} source {name!r} for {target.name}")
        if found[0] not in selected:
            selected.append(found[0])
    return selected


def object_path(out: Path, source: Path) -> Path:
    if source.name == "golem_pch.cpp":
        return out / "golem_pch.obj"
    directory = out / "obj"
    if source.parent in (SRC / "sp2_common", SRC / "map_engine"):
        directory /= source.parent.name
    return directory / (source.stem + ".obj")


def recovery_object(target, directory, source):
    source = source.resolve()
    if source.is_relative_to(target.source):
        path = directory / "obj" / source.relative_to(target.source)
    elif source.is_relative_to(SRC):
        path = directory / "shared-obj" / source.relative_to(SRC)
    else:
        raise ValueError(f"Recovery source is outside {SRC}: {source}")
    return path.with_suffix(".obj")


def build_targets(names, jobs, build_target):
    """Overlap independent modules while sharing the compiler worker budget."""
    if jobs == 1 or len(names) == 1:
        for name in names:
            build_target(name, jobs)
        return
    workers = min(jobs, len(names))
    with ThreadPoolExecutor(max_workers=workers) as pool:
        futures = [
            pool.submit(build_target, name, jobs // workers + (index < jobs % workers))
            for index, name in enumerate(names)
        ]
        for future in as_completed(futures):
            future.result()


def recovery_project_path(target, out, value):
    path = (
        value.replace("$(ProjectDir)", str(target.source) + "/")
        .replace("$(OutDir)", str(out) + "/")
        .replace("$(IntDir)", str(out / "obj") + "/")
        .replace("$(TargetName)", target.rebuilt.stem)
        .replace("\\", "/")
    )
    return (target.source / path).resolve()


def recovery_pch(compile_items, compiler, project_path, sources):
    settings_by_source = {}
    producers = {}
    for path, options in compile_items.items():
        settings = compiler | options
        mode = settings.get("PrecompiledHeader", "").lower()
        if mode not in ("create", "use"):
            continue
        header = settings.get("PrecompiledHeaderFile", "stdafx.h")
        output = settings.get("PrecompiledHeaderOutputFile", "$(IntDir)$(TargetName).pch")
        pch = project_path(output)
        settings_by_source[path] = (mode, header, pch)
        if mode == "create":
            if pch in producers:
                raise ValueError(f"Multiple precompiled header producers for {pch}")
            producers[pch] = path

    dependencies = {}
    for path in sources:
        if path in settings_by_source and settings_by_source[path][0] == "use":
            _, _, pch = settings_by_source[path]
            if pch not in producers:
                raise ValueError(f"No precompiled header producer for {path}: {pch}")
            dependencies[path] = producers[pch]
    return settings_by_source, dependencies


def recovery_preview_objects(target, out, sources):
    project = ET.parse(target.project).getroot()
    _, dependencies = recovery_pch(
        dict(project_items(project, target.source, "ClCompile")),
        release_settings(project, "m:ItemDefinitionGroup/m:ClCompile"),
        partial(recovery_project_path, target, out),
        sources,
    )
    # /Z7 records in consumers refer to types in the producer's object.
    return [
        recovery_object(target, out, path)
        for path in dict.fromkeys((*dependencies.values(), *sources))
    ]


def build_recovery(
    target,
    out,
    jobs,
    native,
    source,
    compile_only,
    cxxflag,
    response,
    compiler_time,
    toolchain_libs,
):
    project = ET.parse(target.project).getroot()
    compile_items = dict(project_items(project, target.source, "ClCompile"))
    sources = list(compile_items)
    if not sources:
        raise ValueError(f"No sources in {target.project}")
    if source:
        names = [source] if isinstance(source, str) else source
        sources = select_sources(target, names, sources)
    properties = release_settings(project, "m:PropertyGroup")
    compiler = release_settings(project, "m:ItemDefinitionGroup/m:ClCompile")
    linker = release_settings(project, "m:ItemDefinitionGroup/m:Link")
    default_ltcg = compiler.get(
        "WholeProgramOptimization", properties.get("WholeProgramOptimization", "true")
    )

    def use_ltcg(path):
        return (
            not native
            and compile_items[path]
            .get("WholeProgramOptimization", default_ltcg)
            .lower()
            != "false"
        )

    project_path = partial(recovery_project_path, target, out)

    include_dirs = [
        target.source,
        *map(
            project_path,
            msbuild_items(compiler.get("AdditionalIncludeDirectories", "")),
        ),
    ]
    definitions = msbuild_items(compiler.get("PreprocessorDefinitions", ""))
    dll = properties.get("ConfigurationType") == "DynamicLibrary"
    if dll:
        definitions.append("_USRDLL")
    if properties.get("CharacterSet") == "Unicode":
        definitions.extend(("UNICODE", "_UNICODE"))
    elif properties.get("CharacterSet") == "MultiByte":
        definitions.append("_MBCS")
    flags = [flag for flag in RELEASE_FLAGS if flag not in {"/vmg", "/MD", "/Oy"}]
    flags.append("/MT" if compiler.get("RuntimeLibrary") == "MultiThreaded" else "/MD")
    default_function_linking = compiler.get("FunctionLevelLinking", "false")
    project_flags = ["/D" + item for item in dict.fromkeys(definitions)]
    project_flags += ["/I" + win_path(path) for path in include_dirs if path.is_dir()]
    pch_items, dependencies = recovery_pch(compile_items, compiler, project_path, sources)
    objects = {
        path: recovery_object(target, out, path)
        for path in dict.fromkeys((*dependencies.values(), *sources))
    }

    def compile_one(path):
        options = compile_items[path]
        additional_options = options.get(
            "AdditionalOptions", "%(AdditionalOptions)"
        ).replace("%(AdditionalOptions)", compiler.get("AdditionalOptions", ""))
        omit_frame = options.get(
            "OmitFramePointers", compiler.get("OmitFramePointers", "true")
        )
        function_linking = options.get("FunctionLevelLinking", default_function_linking)
        compile_flags = flags.copy()
        if function_linking.lower() == "true":
            compile_flags[compile_flags.index("/Gy-")] = "/Gy"
        item_flags = ["/Oy-" if omit_frame.lower() == "false" else "/Oy"]
        if use_ltcg(path):
            item_flags.append("/GL")
        stamp = max(compiler_time, path.stat().st_mtime_ns)
        companions = ()
        if path in pch_items:
            mode, header, pch = pch_items[path]
            if mode == "create":
                pch.parent.mkdir(parents=True, exist_ok=True)
                item_flags.append("/Yc" + header)
                companions = (pch,)
            else:
                stamp = max(stamp, pch.stat().st_mtime_ns)
                item_flags.append("/Yu" + header)
            item_flags.append("/Fp" + win_path(pch))
        return response(
            "cl",
            [
                *compile_flags,
                *item_flags,
                *project_flags,
                *msbuild_items(additional_options, " "),
                *(cxxflag or []),
                "/Fo" + win_path(objects[path]),
                win_path(path),
            ],
            cwd=target.source,
            output=objects[path],
            stamp=stamp,
            companions=companions,
        )

    with ThreadPoolExecutor(max_workers=jobs) as pool:
        # Queue producers first so consumers can wait without occupying all workers.
        futures = {}
        for path in objects:
            if path not in dependencies:
                futures[path] = pool.submit(compile_one, path)

        def compile_consumer(path):
            futures[dependencies[path]].result()
            return compile_one(path)

        for path in dependencies:
            futures[path] = pool.submit(compile_consumer, path)
        compiled = sum(future.result() for future in futures.values())
    if source or compile_only:
        print(f"{'Compiled' if compiled else 'Up to date'}: {target.name}", flush=True)
        return
    linked_sources = {path for path in sources if links_object(compile_items[path])}
    linked_sources.update(
        producer for path, producer in dependencies.items() if path in linked_sources
    )
    compile_only_names = [path.name for path in sources if path not in linked_sources]
    if compile_only_names:
        print(
            f"Compile-only items in {target.name} are {', '.join(compile_only_names)}.",
            flush=True,
        )
    link_objects = [objects[path] for path in sources if path in linked_sources]
    if not link_objects:
        return
    resources = compile_resources(
        target, project, out, response, compiler_time, project_path
    )
    link_objects.extend(resources)
    build_import_libraries(target, project, out, response, project_path)

    image, pdb = out / target.rebuilt.name, out / target.pdb.name
    link_map = image.with_suffix(".map")
    link_flags = [
        "/NOLOGO",
        "/MACHINE:X86",
        "/SUBSYSTEM:WINDOWS",
        "/INCREMENTAL:NO",
        "/OPT:REF" if linker.get("OptimizeReferences") == "true" else "/OPT:NOREF",
        "/OPT:ICF" if linker.get("EnableCOMDATFolding") == "true" else "/OPT:NOICF",
        "/DEBUG",
        "/OUT:" + win_path(image),
        "/PDB:" + win_path(pdb),
        "/MAP:" + win_path(link_map),
        "/IMPLIB:" + win_path(image.with_suffix(".lib")),
    ]
    lib_dirs = list(
        map(project_path, msbuild_items(linker.get("AdditionalLibraryDirectories", "")))
    )
    link_flags += ["/LIBPATH:" + win_path(path) for path in lib_dirs]
    link_flags += [
        "/NODEFAULTLIB:" + name
        for name in msbuild_items(linker.get("IgnoreSpecificDefaultLibraries", ""))
    ]
    if dll:
        link_flags.append("/DLL")
    if linker.get("NoEntryPoint") == "true":
        link_flags.append("/NOENTRY")
    if properties.get("GenerateManifest") == "false":
        link_flags.append("/MANIFEST:NO")
    if any(use_ltcg(path) for path in linked_sources):
        link_flags.append("/LTCG")
    link_inputs = [
        *link_objects,
        tool_path("link", vc=target.visual_cpp or VC),
        *toolchain_libs,
    ]
    link_inputs += [lib for directory in lib_dirs for lib in directory.glob("*.lib")]
    if definition := linker.get("ModuleDefinitionFile"):
        definition_file = project_path(definition)
        link_flags.append("/DEF:" + win_path(definition_file))
        link_inputs.append(definition_file)
    libraries = []
    for dependency in msbuild_items(linker.get("AdditionalDependencies", "")):
        if dependency.startswith(("$(ProjectDir)", "$(OutDir)", "$(IntDir)")):
            path = project_path(dependency)
            link_inputs.append(path)
            dependency = win_path(path)
        libraries.append(dependency)
    link_flags += msbuild_items(linker.get("AdditionalOptions", ""), " ")
    linked = response(
        "link",
        [*link_flags, *map(win_path, link_objects), *libraries, *WINDOWS_LIBRARIES],
        cwd=target.source,
        output=image,
        stamp=max(path.stat().st_mtime_ns for path in link_inputs),
        companions=(pdb, link_map),
        label=f"Linking {target.name} recovery image",
    )
    print(
        f"{'Built' if linked else 'Up to date'}: {target.name} recovery image",
        flush=True,
    )


def toolchain_inputs(vc, linking):
    headers = [
        path
        for directory in include_paths(vc)
        for path in directory.rglob("*")
        if path.is_file()
    ]
    compiler_inputs = [
        tool_path("cl", vc=vc),
        vc / "bin/c1xx.dll",
        vc / "bin/c2.dll",
        *headers,
    ]
    libraries = (
        [
            path
            for directory in library_paths(vc)
            for path in directory.rglob("*")
            if path.suffix.lower() == ".lib"
        ]
        if linking
        else []
    )
    return max(path.stat().st_mtime_ns for path in compiler_inputs), libraries


def build_shared_source_libraries(out, workers, compiler_time, response, cxxflag, *, native):
    started = perf_counter()
    print("Checking shared source libraries...", flush=True)
    compile_flags = ["/Gy" if flag == "/Gy-" else flag for flag in RELEASE_FLAGS]
    project_flags = [
        "/DWIN32", "/DNDEBUG", "/DUNICODE", "/D_UNICODE",
        "/I" + win_path(SRC),
        "/I" + win_path(SRC / "includes/XML"),
    ]
    sources = {
        name: sorted((SRC / directory).glob(pattern))
        for name, (directory, pattern) in SHARED_SOURCE_LIBRARIES.items()
    }
    objects = {
        path: out / "obj" / path.relative_to(SRC).with_suffix(".obj")
        for group in sources.values()
        for path in group
    }
    # The supplied Hector and database archives both contain golem_pch.obj.
    # Their native vector cleanup routines retain _Container_base0::_Orphan_all.
    pch_source = SRC / "golem_pch.cpp"
    pch = out / "golem_pch.pch"
    pch_obj = pch.with_suffix(".obj")
    response(
        "cl",
        [
            *compile_flags, "/GL-", *project_flags, *(cxxflag or []),
            "/Ycgolem_pch.hpp", "/Fp" + win_path(pch),
            "/Fo" + win_path(pch_obj), win_path(pch_source),
        ],
        cwd=SRC,
        output=pch_obj,
        stamp=max(compiler_time, pch_source.stat().st_mtime_ns),
        companions=(pch,),
    )
    pch_time = pch.stat().st_mtime_ns

    def compile_object(path):
        obj = objects[path]
        # The database archive groups each object's non-template functions
        # in one .text section. Hector uses individual function sections.
        xml = path.parent.name == "libxml"
        profile = "/GL" if not native and xml else "/GL-"
        flags = compile_flags if path.parent.name == "hector" else RELEASE_FLAGS
        header = "../golem_pch.hpp" if path.parent.name == "database" else "golem_pch.hpp"
        use_pch = [] if xml else ["/Yu" + header, "/Fp" + win_path(pch)]
        return response(
            "cl",
            [
                *flags, profile, *project_flags, *(cxxflag or []), *use_pch,
                "/Fo" + win_path(obj), win_path(path),
            ],
            cwd=SRC,
            output=obj,
            stamp=max(compiler_time if xml else pch_time, path.stat().st_mtime_ns),
        )

    with ThreadPoolExecutor(max_workers=workers) as pool:
        compiled = sum(pool.map(compile_object, objects))

    librarian_time = tool_path("lib").stat().st_mtime_ns
    libraries = []
    archived = 0
    for name, group in sources.items():
        library = out / (name + "_source.lib")
        inputs = [objects[path] for path in group]
        if name != "libxml":
            inputs.append(pch_obj)
        lib_flags = ["/LTCG"] if not native and name == "libxml" else []
        archived += response(
            "lib",
            ["/NOLOGO", *lib_flags, "/OUT:" + win_path(library), *map(win_path, inputs)],
            cwd=SRC,
            output=library,
            stamp=max([librarian_time, *(path.stat().st_mtime_ns for path in inputs)]),
        )
        libraries.append(library)
    print(
        f"{'Built' if compiled or archived else 'Up to date'}: shared source libraries "
        f"({perf_counter() - started:.1f}s)",
        flush=True,
    )
    return libraries


def build_sdk_import_library(library: Path, response) -> Path:
    sdk = get_target("ginger_sdk")
    definition = sdk.source / "ginger_sdk.def"
    library_directive, _, exports = definition.read_text().partition("\n")
    if not library_directive.upper().startswith("LIBRARY "):
        raise ValueError(f"Expected a LIBRARY directive in {definition}")
    # The original consumers import named exports, including those with fixed
    # ordinals in the DLL's .def. LIB treats an explicit ordinal as an import by ordinal.
    exports = re.sub(
        r"(?m)[ \t]+@\d+(?=(?:[ \t]+(?:DATA|PRIVATE|CONSTANT))*[ \t]*$)", "", exports
    )
    game_definition = library.with_suffix(".def")
    game_definition_text = f"LIBRARY {sdk.original.stem}\n{exports}"
    if not game_definition.is_file() or game_definition.read_text() != game_definition_text:
        game_definition.parent.mkdir(parents=True, exist_ok=True)
        game_definition.write_text(game_definition_text)
    librarian_time = tool_path("lib").stat().st_mtime_ns
    response(
        "lib",
        [
            "/NOLOGO", "/MACHINE:X86", "/DEF:" + win_path(game_definition),
            "/OUT:" + win_path(library),
        ],
        cwd=SRC,
        output=library,
        stamp=max(librarian_time, game_definition.stat().st_mtime_ns),
    )
    return library


def build(
    module: str = "gameplay",
    *,
    jobs: int = DEFAULT_JOBS,
    native: bool = False,
    source_only: bool = False,
    source: str | list[str] | None = None,
    compile_only: bool = False,
    rebuild: bool = False,
    cxxflag: list[str] | None = None,
    output: Path | None = None,
    verbose: bool = False,
) -> int:
    if jobs < 1:
        raise ValueError("jobs must be positive")
    response = partial(
        run_step, rebuild=rebuild, verbose=verbose, include_time=cache(msvc_include_time)
    )
    names = ("server", "client") if module == "gameplay" else target_names(module)
    recovery = get_target(names[0]).recovery
    if source_only and recovery:
        raise ValueError("--source-only applies to Client and Server")
    if recovery and not native:
        profile = "recovery"
    elif source_only:
        profile = "source-native" if native else "source"
    else:
        profile = "native" if native else "release"
    base = output.resolve() if output else BUILD / profile
    linking = not (source or compile_only)
    compilers = [get_target(name).visual_cpp or VC for name in names] if recovery else [VC]
    inputs_by_vc = {vc: toolchain_inputs(vc, linking) for vc in dict.fromkeys(compilers)}
    if linking and (source_only or recovery):
        required = set().union(*(generated_libraries(get_target(name)) for name in names))
        imports = required & IMPORT_LIBRARIES
        if imports:
            build_external_imports(base / "lib", imports, rebuild=rebuild, verbose=verbose)
        for name in sorted(required - imports):
            build_static_library(base / "lib" / f"{name}.lib", jobs, response, inputs_by_vc[VC][0])

    def build_recovery_target(name, workers):
        target = get_target(name)
        vc = target.visual_cpp or VC
        out = (
            target.rebuilt.parent
            if not native and output is None
            else base / target.source.name
        )
        build_recovery(
            target,
            out,
            workers,
            native,
            source,
            compile_only,
            cxxflag,
            partial(response, vc=vc),
            *inputs_by_vc[vc],
        )

    if recovery:
        build_targets(names, jobs, build_recovery_target)
        return 0

    compiler_time, toolchain_libs = inputs_by_vc[VC]
    if source_only and linking:
        shared_libraries = build_shared_source_libraries(
            base / "lib", jobs, compiler_time, response, cxxflag, native=native
        )
        sdk_import_library = build_sdk_import_library(base / "lib/ginger_sdk_source.lib", response)
    else:
        shared_libraries, sdk_import_library = [], SRC / "lib/Ginger SDK.lib"
    recovered_sources = common_sources()
    map_sources = sorted((SRC / "map_engine").glob("*.cpp"))
    bridge_sources = [SRC / "hector/xml_parse_forward.cpp"]
    common_library = SRC / "lib/sp2_common_lib.lib"
    native_libraries = (
        [
            common_library,
            SRC / "lib/hector.lib",
            SRC / "lib/database.lib",
        ]
        if recovered_sources and linking and not source_only
        else []
    )
    templates = LTCG_TEMPLATES | XML_TREE_CLEANUP | container_symbols(native_libraries)
    common_members = (
        {
            name
            for name, _ in archive_members(common_library.read_bytes())
            if name.startswith("Debug_In_Release\\sp2_") and name.endswith(".obj")
        }
        if native_libraries
        else set()
    )
    map_members = {f"Release\\{path.stem}.obj" for path in map_sources}
    map_bridge_flags = []
    map_ltcg_methods = MAP_LTCG_METHODS.copy()
    for stem, owner, define in (
        ("CVectorMap", "GVectorMap", "SP2_SOURCE_VECTOR_MAP"),
        ("CRasterMap", "GRasterMap", "SP2_SOURCE_RASTER_MAP"),
        ("CFace", "GFace", "SP2_SOURCE_MAP_FACE"),
        ("CMultiface", "GMultiface", "SP2_SOURCE_MULTIFACE"),
    ):
        if f"Release\\{stem}.obj" in map_members:
            map_bridge_flags.append("/D" + define)
            map_ltcg_methods.difference_update(
                method for method in MAP_LTCG_METHODS if f"@{owner}@Map@@" in method
            )
    common_replacements = (
        replaced_member_symbols(common_library, common_members)
        if native_libraries else set()
    )

    def build_target(name, workers):
        started = perf_counter()
        target = get_target(name)
        directory = target.source
        out = (
            target.rebuilt.parent
            if source_only and not native and output is None
            else base / directory.name
        )
        out.mkdir(parents=True, exist_ok=True)
        sources = project_sources(target)
        pch_source = directory / "golem_pch.cpp"
        if source:
            names = [source] if isinstance(source, str) else source
            sources = select_sources(
                target, names, [*sources, *recovered_sources, *map_sources, *bridge_sources]
            )
        include_dirs = [
            directory,
            directory / "Include",
            SRC / "includes/SDK",
            SRC / "includes/common_lib",
            directory / "BaseClasses",
            SRC / "includes/XML",
        ]
        definitions = [
            "WIN32",
            "NDEBUG",
            "_WINDOWS",
            "_USRDLL",
            "INCLUDE_DATABASE",
            "UNICODE",
            "_UNICODE",
            *target.defines,
        ]
        # Explicit equivalent of Release|Win32 plus MSBuild's standard C++
        # defaults. /Z7 and linker /DEBUG retain local symbols for comparison.
        flags = list(RELEASE_FLAGS)
        if not native:
            flags.append("/GL")
        flags += ["/D" + item for item in definitions]
        flags += ["/I" + win_path(path) for path in include_dirs if path.is_dir()]
        flags += cxxflag or []
        pch = out / "golem_pch.pch"
        pch_object = out / "golem_pch.obj"
        pch_built = response(
            "cl",
            flags
            + [
                "/Ycgolem_pch.hpp",
                "/Fp" + win_path(pch),
                "/Fo" + win_path(pch_object),
                win_path(pch_source),
            ],
            cwd=directory,
            output=pch_object,
            stamp=max(compiler_time, pch_source.stat().st_mtime_ns),
            companions=(pch,),
        )
        pch_time = pch.stat().st_mtime_ns

        def compile_one(source: Path) -> bool:
            obj = object_path(out, source)
            return response(
                "cl",
                flags
                + [
                    "/Yugolem_pch.hpp",
                    "/Fp" + win_path(pch),
                    "/Fo" + win_path(obj),
                    win_path(source),
                ],
                cwd=directory,
                output=obj,
                stamp=max(pch_time, source.stat().st_mtime_ns),
            )

        regular_sources = [source for source in sources if source != pch_source]
        if not source:
            regular_sources.append(SRC / "hector/assert.cpp")
            regular_sources.extend(recovered_sources)
            regular_sources.extend(map_sources)
            regular_sources.extend(bridge_sources)
        with ThreadPoolExecutor(max_workers=workers) as pool:
            futures = {
                pool.submit(compile_one, source): source for source in regular_sources
            }
            compiled = sum(future.result() for future in as_completed(futures))
        if source or compile_only:
            print(
                f"{'Built' if compiled or pch_built else 'Up to date'}: {name}",
                flush=True,
            )
            return
        if compiled or pch_built:
            print(
                f"Compiled: {name} ({compiled + int(pch_built)} files, "
                f"{perf_counter() - started:.1f}s)",
                flush=True,
            )
        objects = [
            object_path(out, path)
            for path in [
                *sources, SRC / "hector/assert.cpp", *recovered_sources,
                *bridge_sources,
            ]
        ]
        if source_only:
            # The native PCH supplies /Z7 type records even when it defines
            # no referenced symbols that would pull it out of an archive.
            objects.insert(0, base / "lib/golem_pch.obj")
        recovered = []
        if native_libraries:
            probe_flags = [flag for flag in flags if flag not in ("/GL", "/Z7")]

            def compile_native(source, extra_flags=()):
                obj = object_path(out, source)
                response(
                    "cl",
                    [*probe_flags, *extra_flags, "/GL-", "/Fo" + win_path(obj), win_path(source)],
                    cwd=directory,
                    output=obj,
                    stamp=max(compiler_time, source.stat().st_mtime_ns),
                )
                return obj

            # Preserve the native DAL convention at the XML and map boundaries.
            sdk_objects = (
                compile_native(SRC / "hector/xml_parser_native.cpp"),
                compile_native(SRC / "hector/xml_util_native.cpp"),
                compile_native(SRC / "hector/map_native.cpp", map_bridge_flags),
            )
            if name == "server":
                # An LTCG definition can satisfy the symbol before archive extraction.
                # Link this instantiation first to keep the stock ECX receiver.
                objects.insert(0, compile_native(SRC / "hector/vector_int_native.cpp"))

            # Common source probes only supply the archive alias symbol set.
            # Give them a PCH built with their native COFF options.
            symbol_flags = [*probe_flags, "/GL-", "/Gy-"]
            symbol_pch = out / "golem_pch.symbols.pch"
            symbol_pch_obj = symbol_pch.with_suffix(".obj")
            response(
                "cl",
                symbol_flags
                + [
                    "/Ycgolem_pch.hpp",
                    "/Fp" + win_path(symbol_pch),
                    "/Fo" + win_path(symbol_pch_obj),
                    win_path(pch_source),
                ],
                cwd=directory,
                output=symbol_pch_obj,
                stamp=max(compiler_time, pch_source.stat().st_mtime_ns),
                companions=(symbol_pch,),
            )
            symbol_pch_time = symbol_pch.stat().st_mtime_ns

            def compile_probe(path):
                probe = out / "obj/sp2_common" / (path.stem + ".symbols.obj")
                response(
                    "cl",
                    symbol_flags
                    + [
                        "/Yugolem_pch.hpp",
                        "/Fp" + win_path(symbol_pch),
                        "/Fo" + win_path(probe),
                        win_path(path),
                    ],
                    cwd=directory,
                    output=probe,
                    stamp=max(symbol_pch_time, path.stat().st_mtime_ns),
                )
                return probe

            with ThreadPoolExecutor(max_workers=workers) as pool:
                probes = list(pool.map(compile_probe, recovered_sources))
            symbols = recovered_symbols(probes) | templates | map_ltcg_methods
            symbols.update((XML_PARSER_DESTRUCTOR, XML_PARSER_FILE, XML_NODE_VALUE))
            symbols.update(MAP_NATIVE_ADAPTERS.values())
            symbols.update(MODULE_LTCG_TEMPLATES.get(name, ()))
            symbols.difference_update(MODULE_NATIVE_TEMPLATES.get(name, ()))
            symbols.difference_update(common_replacements)
            for library in native_libraries:
                common = library.name == "sp2_common_lib.lib"
                recovered.append(
                    recovered_library(
                        library,
                        symbols,
                        out / "lib",
                        native_objects=sdk_objects if common else (),
                        native_adapters=MAP_NATIVE_ADAPTERS if common else None,
                        remove_members=common_members if common else None,
                        rebuild=rebuild,
                        verbose=verbose,
                    )
                )
        map_libraries = []
        if map_members:
            map_objects = [object_path(out, path) for path in map_sources]
            map_source_library = out / "lib/map_engine_source.lib"
            response(
                "lib",
                ["/NOLOGO", "/OUT:" + win_path(map_source_library), *map(win_path, map_objects)],
                cwd=directory,
                output=map_source_library,
                stamp=max(path.stat().st_mtime_ns for path in [tool_path("lib"), *map_objects]),
            )
            map_libraries = [map_source_library]
            if not source_only:
                map_libraries.append(
                    recovered_library(
                        SRC / "lib/map_engine.lib", set(), out / "lib",
                        remove_members=map_members, rebuild=rebuild, verbose=verbose,
                    )
                )
            recovered.extend(map_libraries)
        (resource_source,) = project_files(target, "ResourceCompile")
        manifests = [path for path in project_files(target, "None") if path.suffix == ".manifest"]
        resource = out / (directory.name + ".res")
        response(
            "rc",
            [
                "/nologo",
                "/r",
                "/dWIN32",
                "/dNDEBUG",
                "/dUNICODE",
                "/d_UNICODE",
                "/fo" + win_path(resource),
                win_path(resource_source),
            ],
            cwd=directory,
            output=resource,
            stamp=max(
                compiler_time,
                (directory / "resource.h").stat().st_mtime_ns,
                resource_source.stat().st_mtime_ns,
                *(path.stat().st_mtime_ns for path in manifests),
                tool_path("rc").stat().st_mtime_ns,
            ),
        )
        dll = out / target.rebuilt.name
        pdb = dll.with_suffix(".pdb")
        flags = [
            "/NOLOGO",
            "/DLL",
            "/MANIFEST:NO",
            "/MACHINE:X86",
            "/SUBSYSTEM:WINDOWS",
            "/INCREMENTAL:NO",
            "/OPT:REF",
            "/OPT:ICF",
            "/DEBUG",
            "/TIME",
            "/OUT:" + win_path(dll),
            "/PDB:" + win_path(pdb),
            "/MAP:" + win_path(dll.with_suffix(".map")),
            "/IMPLIB:" + win_path(dll.with_suffix(".lib")),
        ]
        if recovered:
            flags.append("/LIBPATH:" + win_path(out / "lib"))
        if not source_only:
            flags.append("/LIBPATH:" + win_path(SRC / "lib"))
        if not native:
            flags.append("/LTCG")
        flags += [win_path(obj) for obj in objects] + [win_path(resource)]
        if source_only:
            flags += ["/NODEFAULTLIB:" + name for name in sorted(ORIGINAL_GAME_LIBRARIES)]
            # Hector requests zlib in every consumer, but only Ginger uses it.
            flags.append("/NODEFAULTLIB:zlib.lib")
            flags += [*map(win_path, map_libraries), *map(win_path, shared_libraries)]
        elif map_libraries:
            flags += ["/NODEFAULTLIB:map_engine.lib", *map(win_path, map_libraries)]
        flags += [win_path(sdk_import_library), "unicows.lib"]
        external = []
        for library in target.libraries:
            filename = PureWindowsPath(library)
            if source_only and filename.name.lower() in ORIGINAL_GAME_LIBRARIES:
                continue
            if source_only and filename.stem in GENERATED_LIBRARIES:
                path = base / "lib" / filename.name
                external.append(path)
                library = win_path(path)
            flags.append(library)
        if not source_only:
            external.extend((SRC / "lib").glob("*.lib"))
        flags += WINDOWS_LIBRARIES
        link_inputs = (
            objects
            + [resource, tool_path("link")]
            + toolchain_libs
            + external
            + recovered
            + shared_libraries
            + [sdk_import_library]
        )
        linked = response(
            "link",
            flags,
            cwd=directory,
            output=dll,
            stamp=max(p.stat().st_mtime_ns for p in link_inputs),
            companions=(pdb, dll.with_suffix(".map"), dll.with_suffix(".lib")),
            label=f"Linking {name}",
        )
        print(f"{'Built' if linked else 'Up to date'}: {name}", flush=True)

    build_targets(names, jobs, build_target)
    return 0
