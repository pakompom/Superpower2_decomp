"""Paths shared by compilation, function comparison, and PE inspection."""

from __future__ import annotations

from dataclasses import dataclass
from functools import cache
from pathlib import Path

import tomllib

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / "src"
BUILD = ROOT / "build"
VENDOR = ROOT / "vendor"
TARGET_GROUPS = ("gameplay", "recovery")


@dataclass(frozen=True)
class Target:
    name: str
    original: Path
    rebuilt: Path
    pdb: Path
    source: Path
    project: Path
    map: Path
    defines: tuple[str, ...]
    libraries: tuple[str, ...]
    original_function_count: int
    original_function_bytes: int
    recovery: bool = False
    visual_cpp: Path | None = None


@cache
def targets() -> dict[str, Target]:
    with (ROOT / "config/targets.toml").open("rb") as stream:
        config = tomllib.load(stream)
    return {
        name: Target(
            name=name,
            **{
                key: ROOT / values[key]
                for key in ("original", "rebuilt", "pdb", "source", "project", "map")
            },
            defines=tuple(values.get("defines", ())),
            libraries=tuple(values.get("libraries", ())),
            original_function_count=values["original_function_count"],
            original_function_bytes=values["original_function_bytes"],
            recovery=values.get("recovery", False),
            visual_cpp=ROOT / values["visual_cpp"] if "visual_cpp" in values else None,
        )
        for name, values in config.items()
    }


def get_target(name: str) -> Target:
    try:
        return targets()[name.lower()]
    except KeyError as error:
        raise ValueError(
            f"Unknown target {name!r}; choose {', '.join(targets())}"
        ) from error


def target_names(selection: str) -> tuple[str, ...]:
    if selection in TARGET_GROUPS:
        recovery = selection == "recovery"
        return tuple(
            name for name, target in targets().items() if target.recovery == recovery
        )
    return (get_target(selection).name,)
