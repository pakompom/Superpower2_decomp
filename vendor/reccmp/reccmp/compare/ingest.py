"""Part of the core analysis/comparison logic of `reccmp`.
These functions load the entity and type databases with information from code annotations and PDB files.
"""

import logging
from collections import Counter, defaultdict
from typing import Iterable
from collections.abc import Sequence
from reccmp.formats.exceptions import (
    InvalidStringError,
)
from reccmp.formats import PEImage, TextFile
from reccmp.cvdump import CvdumpTypesParser, CvdumpAnalysis
from reccmp.parser import DecompCodebase
from reccmp.parser.marker import ProjectAliases
from reccmp.parser.node import ParserFunction
from reccmp.types import EntityType, ImageId
from reccmp.compare.event import (
    ReccmpEvent,
    ReccmpReportProtocol,
    reccmp_report_nop,
)
from .csv import ReccmpCsvParserError, ReccmpCsvFatalParserError, csv_parse
from .db import EntityDb, entity_name_from_string
from .lines import LinesDb

logger = logging.getLogger(__name__)


def load_cvdump_types(cvdump_analysis: CvdumpAnalysis, types: CvdumpTypesParser):
    # TODO: Populate the universal type database here when this exists. (#106)
    # For now, just copy the keys into another CvdumpTypesParser so we can use its API.
    types.keys.update(cvdump_analysis.types.keys)
    types.alerted_types = cvdump_analysis.types.alerted_types


def disambiguate_eh_labels(nodes, image, tails):
    from reccmp.analysis.funcinfo import function_eh_handler

    occurrences = Counter(
        name
        for node in nodes
        for name in node.decorated_aliases
        if name.startswith("__ehhandler$")
    )
    for name, count in occurrences.items():
        if count < 2:
            continue
        owner = name.removeprefix("__ehhandler$")
        parents = [node for node in nodes if owner in node.decorated_aliases]
        if not parents:
            parents = [
                node
                for node in nodes
                if "__sp2_native_" + owner in node.decorated_aliases
            ]
        if len(parents) != 1:
            continue
        parent = parents[0]
        if not image.is_valid_section(parent.section) or not parent.size():
            continue
        handler = function_eh_handler(
            image,
            image.get_abs_addr(parent.section, parent.offset),
            parent.size(),
            tails,
        )
        if handler is None:
            continue
        entry, _, info = handler
        owned = {entry, *(unwind.action_addr for unwind in info.unwinds)}
        for node in nodes:
            if not image.is_valid_section(node.section):
                continue
            if image.get_abs_addr(node.section, node.offset) in owned:
                continue
            replaced = {
                alias: "__sp2_native_" + alias
                for alias in node.decorated_aliases
                if alias == name or alias.startswith("__unwindfunclet$" + owner + "$")
            }
            if replaced:
                node.decorated_aliases = [
                    replaced.get(alias, alias) for alias in node.decorated_aliases
                ]
                node.decorated_name = replaced.get(
                    node.decorated_name, node.decorated_name
                )


def load_cvdump(cvdump_analysis: CvdumpAnalysis, db: EntityDb, recomp_bin: PEImage):
    from reccmp.analysis.funcinfo import find_eh_handlers, handler_funcinfo

    # Build the list of entries to insert to the DB.
    # In the rare case we have duplicate symbols for an address, ignore them.
    seen_addrs = set()
    eh_tails = None
    if any(
        node.node_type == EntityType.LABEL
        and (node.decorated_name or "").startswith("__ehhandler$")
        for node in cvdump_analysis.nodes
    ):
        eh_tails = dict(find_eh_handlers(recomp_bin))
        disambiguate_eh_labels(cvdump_analysis.nodes, recomp_bin, eh_tails)
    symbols = {
        name for node in cvdump_analysis.nodes for name in node.decorated_aliases
    }
    eh_alias_targets: dict[str, set[tuple[int, int]]] = defaultdict(set)
    eh_extents: dict[int, set[int]] = defaultdict(set)
    pdb_aliases: dict[int, list[str]] = {}
    pdb_data_extents: dict[int, int] = {}

    with db.batch() as batch:
        for sym in cvdump_analysis.nodes:
            # Skip nodes where we have almost no information.
            # These probably came from SECTION CONTRIBUTIONS.
            if sym.name() is None and sym.node_type is None:
                continue

            # The PDB might contain sections that do not line up with the
            # actual binary. The symbol "__except_list" is one example.
            # In these cases, just skip this symbol and move on because
            # we can't do much with it.
            if not recomp_bin.is_valid_section(sym.section):
                continue

            addr = recomp_bin.get_abs_addr(sym.section, sym.offset)
            sym.addr = addr

            if addr in seen_addrs:
                continue

            seen_addrs.add(addr)
            aliases = list(sym.decorated_aliases)
            for name in sym.decorated_aliases:
                if name.startswith("__sp2_native_"):
                    recovered = name.removeprefix("__sp2_native_")
                    if recovered not in symbols:
                        aliases.append(recovered)
            if aliases:
                pdb_aliases[addr] = aliases
            batch.set(ImageId.RECOMP, addr, symbols=aliases)
            if sym.node_type == EntityType.LABEL and sym.decorated_name.startswith(
                "__ehhandler$"
            ):
                if eh_tails is None:
                    eh_tails = dict(find_eh_handlers(recomp_bin))
                handler = handler_funcinfo(recomp_bin, addr, eh_tails)
                if handler is not None:
                    _, info = handler
                    owner = sym.decorated_name.removeprefix("__ehhandler$")
                    metadata = [("__ehfuncinfo$", info.addr, info.size)]
                    if info.unwinds:
                        metadata.append(
                            ("__unwindmap$", info.header[2], len(info.unwinds) * 8)
                        )
                    handler_owners = {
                        alias.removeprefix("__ehhandler$")
                        for alias in sym.decorated_aliases
                        if alias.startswith("__ehhandler$")
                    }
                    handler_owners.add(owner)
                    for prefix, address, size in metadata:
                        if not address or not size:
                            continue
                        name = prefix + owner
                        batch.set(
                            ImageId.RECOMP,
                            address,
                            type=EntityType.DATA,
                            size=size,
                            name=name,
                            symbol=name,
                        )
                        eh_extents[address].add(size)
                        for alias in handler_owners:
                            eh_alias_targets[prefix + alias].add((address, size))

            # If this symbol is the final one in its section, we were not able to
            # estimate its size because we didn't have the total size of that section.
            # We can get this estimate now and assume that the final symbol occupies
            # the remainder of the section.
            if sym.estimated_size is None:
                sym.estimated_size = (
                    recomp_bin.get_section_extent_by_index(sym.section) - sym.offset
                )
            if sym.node_type == EntityType.DATA and sym.confirmed_size:
                pdb_data_extents[addr] = sym.confirmed_size

            if sym.node_type in (EntityType.STRING, EntityType.WIDECHAR):
                # Use the section contribution size if we have it. It is more accurate
                # than the number embedded in the string symbol:
                #
                #     e.g. ??_C@_0BA@EFDM@MxObjectFactory?$AA@
                #     text: "MxObjectFactory"
                #     reported length: 16 (includes null terminator)
                #
                #     c.f. ??_C@_03DPKJ@enz?$AA@
                #     text: "enz"
                #     reported length: 3 (does NOT include terminator)
                #
                # Using a known length enables us to read strings that include null bytes.
                # If section contribution is null, and no other data source sets the size,
                # the string reading function will read until it hits the null-terminator.

                batch.set(
                    ImageId.RECOMP,
                    addr,
                    type=sym.node_type,
                    symbol=sym.decorated_name,
                    size=sym.section_contribution,
                )

            elif sym.node_type == EntityType.FLOAT:
                # Leave the entity name blank to start. (Don't use the symbol.)
                # We will read the float's value from the binary.
                batch.set(
                    ImageId.RECOMP,
                    addr,
                    type=sym.node_type,
                    symbol=sym.decorated_name,
                    size=sym.size(),
                )
            else:
                # Non-string entities.
                batch.set(
                    ImageId.RECOMP,
                    addr,
                    type=sym.node_type,
                    name=sym.name(),
                    symbol=sym.decorated_name,
                    size=sym.size(),
                )

                # Set the cvdump type key so it can be referenced later.
                if sym.node_type == EntityType.DATA and sym.data_type is not None:
                    assert isinstance(sym.data_type.key, int)
                    batch.set(ImageId.RECOMP, addr, data_type=sym.data_type.key)

        # ICF can give one handler several PDB owners. Each owner names the
        # same decoded metadata, provided every use agrees on its extent.
        metadata_aliases: dict[int, list[str]] = defaultdict(list)
        for name, targets in eh_alias_targets.items():
            if len(targets) != 1 or name in symbols:
                continue
            ((address, size),) = targets
            if eh_extents[address] == {size} and (
                address not in seen_addrs or pdb_data_extents.get(address) == size
            ):
                metadata_aliases[address].append(name)
        for address, aliases in metadata_aliases.items():
            batch.set(
                ImageId.RECOMP,
                address,
                symbols=pdb_aliases.get(address, []) + sorted(aliases),
            )


def load_cvdump_lines(
    cvdump_analysis: CvdumpAnalysis, lines_db: LinesDb, recomp_bin: PEImage
):
    for filename, values in cvdump_analysis.lines.items():
        lines = [
            (v.line_number, recomp_bin.get_abs_addr(v.section, v.offset))
            for v in values
        ]
        lines_db.add_lines(filename, lines)

    # The seen_addrs set has more than functions, but the intersection of
    # these addrs and the code lines should be just the functions.
    seen_addrs = set(
        # TODO: Ideally this conversion and filtering would happen inside CvdumpAnalysis.
        recomp_bin.get_abs_addr(node.section, node.offset)
        for node in cvdump_analysis.nodes
        if recomp_bin.is_valid_section(node.section)
    )

    lines_db.mark_function_starts(tuple(seen_addrs))


# pylint: disable=too-many-positional-arguments, too-many-arguments
def load_markers(
    code_files: Sequence[TextFile],
    lines_db: LinesDb,
    orig_bin: PEImage,
    target_id: str,
    db: EntityDb,
    encoding: str = "latin1",
    project_aliases: ProjectAliases | None = None,
    report: ReccmpReportProtocol = reccmp_report_nop,
    selected_functions: set[int] | None = None,
):
    lines_db.add_local_paths((f.path for f in code_files))
    codebase = DecompCodebase(code_files, target_id, aliases=project_aliases)
    selected = selected_functions or set()

    def include_function(function: ParserFunction) -> bool:
        return function.comparison_enabled() or function.offset in selected

    def has_library_alias(function: ParserFunction) -> bool:
        existing = db.get(ImageId.ORIG, function.offset)
        return (
            existing is not None
            and existing.get("library", False)
            and bool(existing.get("symbol"))
        )

    # If the address of any annotation would cause an exception,
    # remove it and report an error.
    bad_annotations = codebase.prune_invalid_addrs(orig_bin.is_valid_vaddr)

    for sym in bad_annotations:
        report(
            ReccmpEvent.INVALID_USER_DATA,
            sym.offset,
            msg=f"Invalid address 0x{sym.offset:x} on {sym.type.name} annotation in file: {sym.filename}",
        )

    # Make sure each address is used only once
    duplicate_annotations = codebase.prune_reused_addrs()

    for sym in duplicate_annotations:
        report(
            ReccmpEvent.INVALID_USER_DATA,
            sym.offset,
            msg=f"Dropped duplicate address 0x{sym.offset:x} on {sym.type.name} annotation in file: {sym.filename}",
        )

    # Match lineref functions first because this is a guaranteed match.
    # If we have two functions that share the same name, and one is
    # a lineref, we can match the nameref correctly because the lineref
    # was already removed from consideration.
    with db.batch() as batch:
        for fun in codebase.iter_line_functions():
            if has_library_alias(fun):
                continue
            batch.set(
                ImageId.ORIG,
                fun.offset,
                type=EntityType.FUNCTION,
                stub=fun.should_skip(),
                comparison_enabled=include_function(fun),
            )

            assert fun.filename is not None
            recomp_addr = lines_db.find_function(
                fun.filename, fun.line_number, fun.end_line, folded=fun.is_folded
            )

            if recomp_addr is not None:
                batch.match(fun.offset, recomp_addr)

        for fun in codebase.iter_name_functions():
            if has_library_alias(fun):
                continue
            batch.set(
                ImageId.ORIG,
                fun.offset,
                type=EntityType.FUNCTION,
                stub=fun.should_skip(),
                library=fun.is_library(),
                comparison_enabled=include_function(fun),
            )

            if fun.name.startswith("?") or fun.name_is_symbol:
                batch.set(ImageId.ORIG, fun.offset, symbol=fun.name)
            else:
                batch.set(ImageId.ORIG, fun.offset, name=fun.name)

        for var in codebase.iter_variables():
            batch.set(ImageId.ORIG, var.offset, name=var.name, type=EntityType.DATA)
            if var.is_static and var.parent_function is not None:
                batch.set(
                    ImageId.ORIG,
                    var.offset,
                    static_var=True,
                    parent_function=var.parent_function,
                )

        for tbl in codebase.iter_vtables():
            batch.set(
                ImageId.ORIG,
                tbl.offset,
                name=tbl.name,
                base_class=tbl.base_class,
                type=EntityType.VTABLE,
            )

        for string in codebase.iter_strings():
            # Not that we don't trust you, but we're checking the string
            # annotation to make sure it is accurate.
            try:
                if string.is_widechar:
                    string_size = 2 * len(string.name) + 2
                    raw = orig_bin.read(string.offset, string_size)
                    orig = raw.decode("utf-16-le")
                else:
                    string_size = len(string.name.encode(encoding)) + 1
                    raw = orig_bin.read(string.offset, string_size)
                    orig = raw.decode(encoding)

                string_correct = orig[-1] == "\0" and string.name == orig[:-1]

            except InvalidStringError:
                logger.warning(
                    "Could not read string from orig 0x%x, wide=%s",
                    string.offset,
                    string.is_widechar,
                )
                string_correct = False

            except UnicodeDecodeError:
                logger.warning(
                    "Could not decode string: %s, wide=%s",
                    raw,
                    string.is_widechar,
                )
                string_correct = False

            if not string_correct:
                report(
                    ReccmpEvent.INVALID_USER_DATA,
                    string.offset,
                    msg=f"Data at 0x{string.offset:x} does not match string {repr(string.name)}",
                )
                continue

            batch.set(
                ImageId.ORIG,
                string.offset,
                name=entity_name_from_string(string.name, wide=string.is_widechar),
                type=EntityType.STRING,
                size=string_size,
                verified=True,
            )

        for line in codebase.iter_line_symbols():
            batch.set(
                ImageId.ORIG,
                line.offset,
                name=line.name,
                filename=str(line.filename),
                line=line.line_number,
                type=EntityType.LINE,
            )


def load_data_sources(db: EntityDb, data_sources: Iterable[TextFile]):
    for ds_file in data_sources:
        if ds_file.path.suffix.lower() == ".csv":
            load_csv(db, ds_file)
        else:
            logger.error(
                "Skipped data source file '%s'. If this is csv, please add the extension.",
                ds_file.path,
            )


def load_csv(db: EntityDb, csv_file: TextFile):
    rows = []

    try:
        rowgen = csv_parse(csv_file.text)
        while True:
            try:
                rows.append(next(rowgen))
            except StopIteration:
                break
            except ReccmpCsvParserError as ex:
                logger.error(
                    "In csv file %s: %s",
                    str(csv_file.path),
                    str(ex),
                )
                continue

    except ReccmpCsvFatalParserError as ex:
        logger.error(
            "Failed to parse csv file %s (%s)",
            str(csv_file.path),
            ex.__class__.__name__,
        )
        return

    with db.batch() as batch:
        for addr, values in rows:
            batch.set(ImageId.ORIG, addr, **values)
