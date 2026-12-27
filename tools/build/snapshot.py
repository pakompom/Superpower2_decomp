"""Freeze linker inputs and archive inactive experiments."""

from __future__ import annotations

import argparse
import json
import shutil
import stat
import subprocess
import sys
import tarfile
from pathlib import Path, PurePosixPath, PureWindowsPath
from tempfile import TemporaryDirectory

from .compare_functions import validate_pdb
from .pdb import OUTPUT as PDB_INDEX
from .pdb import SOURCE as PDB_SOURCE
from .pdb import build as build_pdb_index
from .project import BUILD, Target, get_target, targets
from .toolchain import win_path


def copy_input(source: Path, destination: Path) -> None:
    destination.parent.mkdir(parents=True, exist_ok=True)
    if sys.platform == "darwin":
        result = subprocess.run(
            ["cp", "-c", "-p", str(source), str(destination)],
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
            check=False,
        )
        if not result.returncode:
            return
    shutil.copy2(source, destination)


def input_stamp(paths):
    result = {}
    for path in paths:
        info = path.stat()
        if not info.st_size:
            raise ValueError(f"Empty linker input during snapshot: {path}")
        result[path] = info.st_ino, info.st_size, info.st_mtime_ns, info.st_ctime_ns
    return result


def write_response(response: Path, lines: list[str]) -> Path:
    response.parent.mkdir(parents=True, exist_ok=True)
    response.write_text("\n".join(lines) + "\n")
    return response


def response_argument(value: str) -> str:
    return subprocess.list2cmdline([value])


def variant_path(path: Path, role: str, *protected_roots: Path) -> Path:
    path = path.resolve()
    protected = (
        *protected_roots,
        *(
            BUILD / profile
            for profile in ("release", "native", "source", "source-native", "recovery")
        ),
    )
    if any(path.is_relative_to(directory.resolve()) for directory in protected):
        raise ValueError(f"Variant {role} overlaps a build graph: {path}")
    return path


def _compile_override_lines(
    lines: list[str], obj: Path, source: Path, output: Path
) -> list[str]:
    arguments = [line.strip('"') for line in lines]
    if any(arg.startswith("/Yc") for arg in arguments):
        raise ValueError("A compile override cannot create or replace the PCH")
    sources = [
        i for i, arg in enumerate(arguments)
        if arg.startswith("Z:") and PureWindowsPath(arg).suffix.lower() in (".c", ".cpp", ".cxx")
    ]
    outputs = [i for i, arg in enumerate(arguments) if arg == "/Fo" + win_path(obj)]
    if len(sources) != 1 or len(outputs) != 1 or source == output:
        raise ValueError(f"Expected one source and object output in the response for {obj}")
    lines[sources[0]] = response_argument(win_path(source))
    lines[outputs[0]] = response_argument("/Fo" + win_path(output))
    return lines


def compile_override(
    module: str, snapshot_output: Path, original_object: Path, source: Path, output: Path
) -> Path:
    """Write a compile response using the frozen PCH and original compiler flags."""
    snapshot_output = snapshot_output.resolve()
    frozen = snapshot_output / get_target(module).source.name
    output = variant_path(output, "output", snapshot_output)
    source = variant_path(source, "input")
    obj = (frozen / original_object).resolve()
    if not obj.is_relative_to(frozen) or obj.suffix.lower() != ".obj":
        raise ValueError(f"Expected an object path in the snapshot: {original_object}")
    lines = obj.with_suffix(".obj.rsp").read_text().splitlines()
    response = variant_path(output.with_suffix(output.suffix + ".rsp"), "output", snapshot_output)
    for path in (output, response):
        if path.exists() and path.stat().st_nlink > 1:
            raise ValueError(f"Variant compiler output has multiple hard links: {path}")
    return write_response(response, _compile_override_lines(lines, obj, source, output))


def link_override(
    module: str,
    snapshot_output: Path,
    variant: Path,
    replacements: dict[Path, Path] | None = None,
    additional_objects: tuple[Path, ...] = (),
) -> Path:
    """Write a variant link response around the original frozen inputs and order."""
    target = get_target(module)
    snapshot_output = snapshot_output.resolve()
    frozen = snapshot_output / target.source.name
    output = variant_path(variant / target.source.name / target.rebuilt.name, "output", snapshot_output)
    response = frozen / (target.rebuilt.name + ".rsp")
    substitutions = {
        win_path(frozen / before): win_path(variant_path(after, "input"))
        for before, after in (replacements or {}).items()
    }
    lines = []
    for line in response.read_text().splitlines():
        argument = line.strip('"')
        flag, _, value = argument.partition(":")
        if flag.upper() in ("/OUT", "/PDB", "/MAP", "/IMPLIB"):
            relocated = variant_path(output.parent / PureWindowsPath(value).name, "output", snapshot_output)
            argument = flag + ":" + win_path(relocated)
        elif argument in substitutions:
            argument = substitutions.pop(argument)
        elif flag.upper() == "/LIBPATH" and value in substitutions:
            argument = flag + ":" + substitutions.pop(value)
        lines.append(line if line.strip('"') == argument else response_argument(argument))
    if substitutions:
        raise ValueError(f"Cannot replace inputs missing from {response}: {', '.join(substitutions)}")
    lines.extend(response_argument(win_path(variant_path(path, "input"))) for path in additional_objects)
    response = variant_path(output.with_suffix(output.suffix + ".rsp"), "output", snapshot_output)
    return write_response(response, lines)


def validate_products(binary: Path, pdb: Path) -> None:
    if (
        not PDB_INDEX.exists()
        or PDB_INDEX.stat().st_mtime_ns < PDB_SOURCE.stat().st_mtime_ns
    ):
        build_pdb_index()
    index = json.loads(
        subprocess.check_output([str(PDB_INDEX), "--no-types", str(pdb)])
    )
    validate_pdb(binary, index)


def snapshot(module: str, output: Path, source_output: Path | None = None) -> Path:
    target = get_target(module)
    release = (
        source_output.resolve() / target.source.name
        if source_output is not None
        else target.rebuilt.parent
    )
    destination = output.resolve() / target.source.name
    return _copy_link_graph(target, release, destination, include_products=True)


def stage_variant(
    module: str,
    snapshot_output: Path,
    variant: Path,
    *,
    sources: dict[Path, Path] | None = None,
) -> Path:
    """Stage private linker inputs and return the relocated link response.

    Map snapshot-relative object paths to replacement source paths in ``sources``.
    Run each replacement object's ``.obj.rsp`` from the module source directory
    before linking. The existing project source path can be passed to preserve
    its line provenance in the PDB.
    """
    target = get_target(module)
    snapshot_output = snapshot_output.resolve()
    frozen = snapshot_output / target.source.name
    destination = variant_path(variant / target.source.name, "output", snapshot_output)
    overrides = {
        (frozen / obj).resolve(): variant_path(source, "input")
        for obj, source in (sources or {}).items()
    }
    return _copy_link_graph(
        target, frozen, destination, include_products=False, overrides=overrides
    )


def _copy_link_graph(
    target: Target,
    release: Path,
    destination: Path,
    *,
    include_products: bool,
    overrides: dict[Path, Path] | None = None,
) -> Path:
    overrides = overrides or {}
    if destination.exists():
        raise FileExistsError(destination)
    response = release / (target.rebuilt.name + ".rsp")
    response_stamp = input_stamp((response,))
    text = response.read_text()
    prefix = win_path(release) + "\\"
    shared_libraries = release.parent / "lib"
    shared_prefix = win_path(shared_libraries) + "\\"
    products = {
        release / target.rebuilt.name,
        release / target.pdb.name,
    }
    inputs = set((release / "lib").glob("*.lib"))
    shared_inputs = {}
    for line in text.splitlines():
        argument = line.strip('"')
        if argument.startswith(prefix):
            relative = PureWindowsPath(argument[len(prefix) :])
            if relative.suffix.lower() in (".obj", ".res", ".lib"):
                inputs.add(release.joinpath(*relative.parts))
        elif argument.startswith(shared_prefix):
            relative = PureWindowsPath(argument[len(shared_prefix) :])
            if relative.suffix.lower() == ".lib":
                archive = shared_libraries.joinpath(*relative.parts)
                inputs.add(archive)
                shared_inputs[archive] = Path("lib", "shared", *relative.parts)
    probes = {
        probe
        for obj in inputs
        if obj.suffix == ".obj" and obj.parent.name == "sp2_common"
        if (probe := obj.with_suffix(".symbols.obj")).is_file()
    }
    compile_responses = {
        path: obj
        for obj in inputs | probes
        if obj.suffix.lower() == ".obj"
        if (path := obj.with_suffix(".obj.rsp")).is_file()
    }
    overridable = set(compile_responses.values()) & inputs
    if missing := overrides.keys() - overridable:
        paths = ", ".join(map(str, sorted(missing)))
        raise ValueError(f"Expected linked objects with compiler responses: {paths}")
    response_stamps = input_stamp(compile_responses)
    compile_texts = {path: path.read_text() for path in compile_responses}
    for path, contents in compile_texts.items():
        files = inputs if compile_responses[path] in inputs else probes
        for line in contents.splitlines():
            argument = line.strip('"')
            if argument[:3].lower() == "/fp" and argument[3:].startswith(prefix):
                relative = PureWindowsPath(argument[3 + len(prefix) :])
                files.add(release.joinpath(*relative.parts))
    snapshot_files = inputs | probes | products | compile_responses.keys() | {response}
    before = input_stamp(snapshot_files)
    if before[response] != response_stamp[response]:
        raise RuntimeError("Link response changed while taking snapshot")
    if any(before[path] != stamp for path, stamp in response_stamps.items()):
        raise RuntimeError("Compile response changed while taking snapshot")
    linked_time = before[release / target.rebuilt.name][2]
    # Refreshed native probes can leave the linked archive unchanged.
    linked_responses = {path for path, obj in compile_responses.items() if obj in inputs}
    for item in inputs | linked_responses | {response}:
        if before[item][2] > linked_time:
            raise RuntimeError(f"Link input is newer than the DLL: {item}")
    destination.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(prefix=".snapshot-", dir=destination.parent) as temporary:
        staging = Path(temporary) / target.source.name
        files = (inputs | probes) - overrides.keys()
        if include_products:
            files |= products
        for item in sorted(files):
            relative = shared_inputs[item] if item in shared_inputs else item.relative_to(release)
            copy_input(item, staging / relative)
        new_prefix = win_path(destination) + "\\"
        shared_arguments = {
            win_path(path): win_path(destination / relative)
            for path, relative in shared_inputs.items()
        }
        for path in (*sorted(compile_responses), response):
            contents = text if path == response else compile_texts[path]
            lines = []
            for line in contents.splitlines():
                argument = line.strip('"')
                if path == response and argument in shared_arguments:
                    line = response_argument(shared_arguments[argument])
                elif prefix in line:
                    line = response_argument(argument.replace(prefix, new_prefix))
                lines.append(line)
            obj = compile_responses.get(path)
            if obj is not None and obj in overrides:
                variant_object = destination / obj.relative_to(release)
                lines = _compile_override_lines(
                    lines, variant_object, overrides[obj], variant_object,
                )
            copied_response = write_response(staging / path.relative_to(release), lines)
            shutil.copystat(path, copied_response)
        if input_stamp(snapshot_files) != before:
            raise RuntimeError("Build inputs changed while taking snapshot")
        if include_products:
            validate_products(staging / target.rebuilt.name, staging / target.pdb.name)
        staging.rename(destination)
    return destination / response.name


def experiment_paths(path: Path) -> tuple[Path, Path]:
    parent = (BUILD / "experiments").resolve()
    if path.parent.resolve() != parent or path.name.startswith("."):
        raise ValueError(f"Choose a directory directly under {parent}")
    directory = parent / path.name
    archive = parent / f"{path.name}.tar.gz"
    if directory.is_symlink() or archive.is_symlink():
        raise ValueError(f"Experiment and archive paths must be local: {directory}")
    return directory, archive


def experiment_tree(directory: Path) -> dict[str, tuple[int, ...]]:
    tree = {}
    for path in (directory, *directory.rglob("*")):
        info = path.lstat()
        if not (stat.S_ISREG(info.st_mode) or stat.S_ISDIR(info.st_mode)):
            raise ValueError(f"Unsupported experiment file: {path}")
        name = path.relative_to(directory.parent).as_posix()
        tree[name] = (
            info.st_mode,
            info.st_ino,
            info.st_size,
            info.st_mtime_ns,
            info.st_ctime_ns,
        )
    return tree


def experiment_members(archive: tarfile.TarFile, root: str) -> dict[str, tarfile.TarInfo]:
    members = {}
    for member in archive.getmembers():
        path = PurePosixPath(member.name)
        if (
            not path.parts
            or path.parts[0] != root
            or ".." in path.parts
            or member.name != path.as_posix()
            or not (member.isfile() or member.isdir())
            or member.name in members
        ):
            raise ValueError(f"Invalid experiment archive member: {member.name}")
        members[member.name] = member
    if root not in members or not members[root].isdir():
        raise ValueError(f"Missing experiment archive directory: {root}")
    return members


def archive_experiment(path: Path) -> Path:
    """Retire one inactive experiment after verifying its archive contents."""
    directory, destination = experiment_paths(path)
    if not directory.is_dir():
        raise FileNotFoundError(directory)
    if destination.exists():
        raise FileExistsError(destination)
    before = experiment_tree(directory)
    with TemporaryDirectory(prefix=".archive-", dir=directory.parent) as temporary:
        staging = Path(temporary) / destination.name
        with tarfile.open(staging, "w:gz", compresslevel=1) as archive:
            archive.add(directory, arcname=directory.name)
        with tarfile.open(staging, "r:gz") as archive:
            members = experiment_members(archive, directory.name)
            if members.keys() != before.keys():
                raise RuntimeError(f"Experiment paths changed during archival: {directory}")
            for name, member in members.items():
                mode, _, size, _, _ = before[name]
                if member.isfile() != stat.S_ISREG(mode) or (
                    member.isfile() and member.size != size
                ):
                    raise RuntimeError(f"Experiment file changed during archival: {name}")
                if member.isfile():
                    with (
                        archive.extractfile(member) as saved,
                        (directory.parent / name).open("rb") as source,
                    ):
                        while chunk := saved.read(1024 * 1024):
                            if chunk != source.read(len(chunk)):
                                raise RuntimeError(f"Experiment file changed during archival: {name}")
        if experiment_tree(directory) != before:
            raise RuntimeError(f"Experiment changed during archival: {directory}")
        # Publish without replacing an existing archive from another invocation.
        destination.hardlink_to(staging)
        directory.rename(Path(temporary) / directory.name)
    return destination


def restore_experiment(path: Path) -> Path:
    directory, source = experiment_paths(path)
    if directory.exists():
        raise FileExistsError(directory)
    with TemporaryDirectory(prefix=".restore-", dir=directory.parent) as temporary:
        with tarfile.open(source, "r:gz") as archive:
            members = experiment_members(archive, directory.name)
            archive.extractall(temporary, members.values(), filter="data")
        (Path(temporary) / directory.name).rename(directory)
    return directory


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("target", choices=(*targets(), "archive", "restore"))
    parser.add_argument("output", type=Path)
    parser.add_argument(
        "--source-output", type=Path, help="snapshot a separate build output tree"
    )
    args = parser.parse_args()
    try:
        if args.target in ("archive", "restore"):
            if args.source_output is not None:
                parser.error("--source-output applies only to module snapshots")
            operation = archive_experiment if args.target == "archive" else restore_experiment
            print(operation(args.output))
        else:
            print(snapshot(args.target, args.output, args.source_output))
    except (OSError, RuntimeError, ValueError, subprocess.CalledProcessError, tarfile.TarError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
