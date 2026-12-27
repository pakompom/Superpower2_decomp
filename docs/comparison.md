# Comparing the reconstruction

## Setup

Complete the [build setup](build.md#requirements). Put the unmodified Steam
1.5.7 installation under `game/` or symlink it there. The expected paths
are in [targets.toml](../config/targets.toml).

Install LLVM development libraries and Clang for the native PDB reader.
The build looks for `llvm-config` on `PATH` and in Homebrew's LLVM installation.
Set `LLVM_CONFIG` or `CXX` to choose different executables. Install the
vendored [reccmp](../vendor/reccmp) with [uv](https://docs.astral.sh/uv/).

```sh
uv venv --python 3.13 .local/venv
uv pip install --python .local/venv/bin/python -e vendor/reccmp
python3 build.py doctor --compare
python3 build.py compare
```

The default `compare` command builds all eight modules, compares them with
the Steam binaries and updates the [coverage table](../README.md#coverage).
Use `--no-build` to compare existing outputs without updating the README.

## Inspect a mismatch

```sh
python3 build.py compare server
python3 build.py compare server 'SP2::GCountryData::ReadjustDesiredExportsImports'
python3 build.py compare --no-build server 0x10080b20
```

A function name or original address selects an assembly diff. A whole-module
comparison writes a JSON report with source locations, diffs and coverage.

| Module | Report |
| --- | --- |
| Client and server | `build/source/reccmp/<module>/report.json` |
| Engine and utilities | `build/reccmp/<module>/report.json` |

To find differences in calls, strings or data, run

```sh
python3 -m tools.build.semantic_diff server
.local/venv/bin/python -m tools.build.semantic_diff --scalar-reads
```

The first command lists imported calls and string literals found on only one
side. The second compares initial values at corresponding memory loads, even
when the instructions match.

## Reading the numbers

Each [target map](../target) pairs original addresses with rebuilt symbols.
The README counts only ranges marked `game` in each `-inventory.csv`.
The report also gives a conservative score counting unclassified code as unmatched.

- **Exact** requires matching instructions, resolved references and exception
  handling across the full original function, including disjoint chunks.
  Addresses may move when linking.
- **Fuzzy** includes exact matches. It also recognizes register copies,
  equivalent address terms, padding, branch widths, block order and selected
  instruction scheduling differences. Register values must agree on every
  incoming path. The [implementation](../tools/build/fuzzy.py) lists the checks.
- **Byte coverage** divides the original size of matching functions by the
  total size of identified game code. Shared ranges count once per module.
  The separate instruction count in JSON includes partial matches.
