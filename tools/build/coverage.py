"""Summarize the project reports and refresh the published coverage table."""

import json
from collections import Counter
from pathlib import Path

from .compare_functions import coverage_fraction
from .project import ROOT, targets

TABLE_START = "<!-- build.py compare: coverage -->"
TABLE_END = "<!-- end coverage -->"


def summarize_comparison(reports: dict[str, Path], *, update_document: bool) -> None:
    if reports.keys() != targets().keys():
        raise ValueError("The project summary requires a report for every component")
    lines = [
        "| Module | Exact functions | Exact bytes | Fuzzy functions | Fuzzy bytes |",
        "| --- | ---: | ---: | ---: | ---: |",
    ]
    totals = Counter()
    components = {}
    for name in targets():
        game = json.loads(reports[name].read_bytes())["ownership_coverage"]["game"]
        components[f"`{name}`"] = game
        totals.update(game)
    components["**Total**"] = totals
    for label, game in components.items():
        count = game["original_functions"]
        size = game["original_bytes"]
        cells = (
            label,
            coverage_fraction(game["exact_functions"], count),
            f'{game["exact_bytes"] / size:.2%}' if size else "—",
            f'{game["fuzzy_functions"] / count:.2%}' if count else "—",
            f'{game["fuzzy_bytes"] / size:.2%}' if size else "—",
        )
        lines.append("| " + " | ".join(cells) + " |")
    table = "\n".join(lines)
    print("\n" + table)
    if update_document:
        document = ROOT / "README.md"
        contents = document.read_text(encoding="utf-8")
        if contents.count(TABLE_START) != 1 or contents.count(TABLE_END) != 1:
            raise ValueError(f"Expected one marked coverage table in {document}")
        before, _, rest = contents.partition(TABLE_START)
        _, end, after = rest.partition(TABLE_END)
        if not end:
            raise ValueError(f"Misordered coverage table markers in {document}")
        updated = f"{before}{TABLE_START}\n\n{table}\n\n{TABLE_END}{after}"
        if contents != updated:
            document.write_text(updated, encoding="utf-8")
