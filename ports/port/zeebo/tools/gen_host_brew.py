#!/usr/bin/env python3
"""Rewrite gen_host.py outputs for a relocatable BREW RAM arena.

This is a local postprocessor: it does not modify the upstream generator. Keep
its output separate from the CMake-generated source until the real game tables
have been generated and audited.
"""

from __future__ import annotations

import argparse
import re
import shutil
import sys
from dataclasses import dataclass
from pathlib import Path


RELOC_ARRAY = re.compile(
    r"(?m)^(?P<start>\s*const HOST_RELOC host_reloc\[\]\s*=\s*\{\s*\n)"
    r"(?P<body>.*?)^(?P<end>\s*\};)",
    re.DOTALL,
)
RELOC_ENTRY = re.compile(
    r"^(?P<indent>\s*)\{\s*\(char \*\)(?P<at>0[xX][0-9a-fA-F]+)"
    r"\s*,\s*(?P<to>.+?)\s*\},(?P<tail>\s*(?:/\*.*\*/\s*)?)$"
)
NUMERIC_POINTER = re.compile(r"^\(char \*\)(0[xX][0-9a-fA-F]+)$")
SYMBOLIC_POINTER = re.compile(r"^[A-Za-z_][A-Za-z0-9_]*\s*\+\s*0[xX][0-9a-fA-F]+$")
DEFSYM = re.compile(
    r"^(?P<prefix>\s*-Wl,--defsym,)(?P<name>[^=\s]+)="
    r"(?P<value>0[xX][0-9a-fA-F]+)(?P<tail>\s*(?:#.*)?)$"
)
NAOMI_INCLUDE = '#include "naomi_host.h"'
RAM_INCLUDE = '#include "cvs2_ram_brew.h"'
DEFAULT_RAM_BASE = 0x0C000000
DEFAULT_RAM_SIZE = 0x01000000
MAIN_RAM_WINDOW = 0x02000000
# The DC code spans from port/tools/gen_host.py's PROGRAMS["dc"], expressed
# as offsets from the RAM base used in the generated output.
DC_CODE_OFFSETS = ((0x00010080, 0x00192DA0), (0x001F3300, 0x0024FCB8))


@dataclass(frozen=True)
class TransformStats:
    reloc_slots: int
    reloc_targets: int
    defsyms: int
    fixed_targets: int


def _address_expr(address: int, base: int, size: int, main_window: int, symbol: str, *, required: bool) -> tuple[str, bool]:
    """Convert a numeric SH-4 RAM address, or preserve a fixed address."""
    if base <= address < base + size:
        return f"(char *)({symbol} + 0x{address - base:x})", True
    if base <= address < base + main_window:
        if required:
            raise ValueError(
                f"HOST_RELOC.at 0x{address:08x} is not in configured RAM "
                f"[0x{base:08x}, 0x{base + size:08x})"
            )
        raise ValueError(
            f"RAM address 0x{address:08x} is outside the configured arena "
            f"[0x{base:08x}, 0x{base + size:08x})"
        )
    if required:
        raise ValueError(
            f"HOST_RELOC.at 0x{address:08x} is not in configured RAM "
            f"[0x{base:08x}, 0x{base + size:08x})"
        )
    return f"(char *)0x{address:08x}", False


def _inject_ram_header(source: str) -> str:
    if source.count(NAOMI_INCLUDE) != 1:
        raise ValueError(f"expected exactly one {NAOMI_INCLUDE!r} in host_data.c")
    if source.count(RAM_INCLUDE) > 1:
        raise ValueError(f"host_data.c already has duplicate {RAM_INCLUDE!r}")
    if RAM_INCLUDE in source:
        return source
    return source.replace(NAOMI_INCLUDE, RAM_INCLUDE + "\n" + NAOMI_INCLUDE, 1)


def transform_host_data(source: str, *, ram_base: int, ram_size: int, ram_symbol: str,
                        main_window: int = MAIN_RAM_WINDOW,
                        code_ranges: tuple[tuple[int, int], ...] = DC_CODE_OFFSETS,
                        preserve_code_pointers: bool = False) -> tuple[str, int, int]:
    """Rewrite only numeric pointers inside gen_host.py's HOST_RELOC array.

    Numeric targets inside DC_CODE_OFFSETS are original-image addresses (the
    upstream host maps the image at the SH-4 address). By default they fail
    closed; preserve_code_pointers=True rebases them into the arena exactly
    as the other image pointers, matching what the upstream host sees when it
    maps the image at RAM_BASE.
    """
    matches = list(RELOC_ARRAY.finditer(source))
    if len(matches) != 1:
        raise ValueError(f"expected one generated HOST_RELOC array, found {len(matches)}")
    match = matches[0]
    lines = match.group("body").splitlines(keepends=True)
    converted_lines: list[str] = []
    reloc_slots = 0
    reloc_targets = 0

    for line_no, line in enumerate(lines, start=1):
        stripped = line.strip()
        if not stripped or stripped.startswith(("//", "/*", "*")):
            converted_lines.append(line)
            continue
        if re.fullmatch(r"\{\s*0\s*,\s*0\s*\},?", stripped):
            converted_lines.append(line)
            continue

        entry = RELOC_ENTRY.fullmatch(line.rstrip("\r\n"))
        if not entry:
            if stripped.startswith("{"):
                raise ValueError(f"unsupported HOST_RELOC initializer on body line {line_no}: {stripped}")
            converted_lines.append(line)
            continue

        at = int(entry.group("at"), 16)
        at_expr, _ = _address_expr(at, ram_base, ram_size, main_window, ram_symbol, required=True)
        to_text = entry.group("to")
        numeric_target = NUMERIC_POINTER.fullmatch(to_text)
        if numeric_target:
            target = int(numeric_target.group(1), 16)
            offset = target - ram_base
            if any(start <= offset < end for start, end in code_ranges) and not preserve_code_pointers:
                raise ValueError(
                    f"unresolved code pointer 0x{target:08x} at HOST_RELOC.at 0x{at:08x}; "
                    "map it to a compiled function symbol before rebasing "
                    "(or pass --preserve-code-pointers to keep the loaded image address)"
                )
            to_expr, converted = _address_expr(
                target, ram_base, ram_size, main_window, ram_symbol, required=False
            )
            reloc_targets += int(converted)
        else:
            if not SYMBOLIC_POINTER.fullmatch(to_text):
                raise ValueError(f"unsupported HOST_RELOC target expression on body line {line_no}: {to_text}")
            to_expr = to_text

        converted_lines.append(
            f"{entry.group('indent')}{{ {at_expr}, {to_expr} }},{entry.group('tail')}\n"
        )
        reloc_slots += 1

    if reloc_slots == 0:
        raise ValueError("generated HOST_RELOC array has no relocation entries")
    result = source[:match.start()] + match.group("start") + "".join(converted_lines) + match.group("end") + source[match.end():]
    result = _inject_ram_header(result)
    return result, reloc_slots, reloc_targets


def transform_defsyms(source: str, *, ram_base: int, ram_size: int, ram_symbol: str,
                       main_window: int = MAIN_RAM_WINDOW) -> tuple[str, int, int]:
    """Rewrite generated numeric defsyms that point into the selected RAM arena."""
    output: list[str] = []
    converted = 0
    fixed_targets = 0

    for line_no, line in enumerate(source.splitlines(keepends=True), start=1):
        content = line.rstrip("\r\n")
        if not content.strip() or content.lstrip().startswith("#"):
            output.append(line)
            continue
        if "-Wl,--defsym," not in content:
            output.append(line)
            continue
        match = DEFSYM.fullmatch(content)
        if not match:
            raise ValueError(f"unsupported defsym line {line_no}: {content}")
        address = int(match.group("value"), 16)
        if ram_base <= address < ram_base + ram_size:
            value = f"{ram_symbol}+0x{address - ram_base:x}"
            converted += 1
        elif ram_base <= address < ram_base + main_window:
            raise ValueError(
                f"defsym {match.group('name')} address 0x{address:08x} is outside "
                f"the configured arena [0x{ram_base:08x}, 0x{ram_base + ram_size:08x})"
            )
        else:
            value = match.group("value")
            fixed_targets += 1
        output.append(f"{match.group('prefix')}{match.group('name')}={value}{match.group('tail')}\n")

    if converted == 0:
        raise ValueError("host_defsyms.rsp contains no symbols inside the configured RAM arena")
    return "".join(output), converted, fixed_targets


def transform_files(host_data: Path, host_defsyms: Path, ram_header: Path, out_dir: Path, *,
                    ram_base: int = DEFAULT_RAM_BASE, ram_size: int = DEFAULT_RAM_SIZE,
                    ram_symbol: str = "cvs2z_game_ram", main_window: int = MAIN_RAM_WINDOW,
                    preserve_code_pointers: bool = False) -> TransformStats:
    """Transform inputs into a separate output directory and copy the arena header."""
    if ram_base < 0 or ram_size <= 0 or main_window < ram_size:
        raise ValueError("require ram_base >= 0 and 0 < ram_size <= main_window")
    if not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", ram_symbol):
        raise ValueError(f"invalid C identifier for RAM symbol: {ram_symbol!r}")
    for input_path in (host_data, host_defsyms, ram_header):
        if not input_path.is_file():
            raise FileNotFoundError(input_path)
    out_dir.mkdir(parents=True, exist_ok=True)
    out_data = out_dir / "host_data.c"
    out_defsyms = out_dir / "host_defsyms.rsp"
    out_header = out_dir / "cvs2_ram_brew.h"
    if any(path.resolve() in {host_data.resolve(), host_defsyms.resolve(), ram_header.resolve()}
           for path in (out_data, out_defsyms, out_header)):
        raise ValueError("output directory must be separate from generated inputs and RAM header")

    data_text, reloc_slots, reloc_targets = transform_host_data(
        host_data.read_text(), ram_base=ram_base, ram_size=ram_size,
        ram_symbol=ram_symbol, main_window=main_window,
        preserve_code_pointers=preserve_code_pointers,
    )
    defsym_text, defsyms, fixed_targets = transform_defsyms(
        host_defsyms.read_text(), ram_base=ram_base, ram_size=ram_size,
        ram_symbol=ram_symbol, main_window=main_window,
    )
    out_data.write_text(data_text, newline="\n")
    out_defsyms.write_text(defsym_text, newline="\n")
    shutil.copyfile(ram_header, out_dir / "cvs2_ram_brew.h")
    return TransformStats(reloc_slots, reloc_targets, defsyms, fixed_targets)


def _parse_int(value: str) -> int:
    try:
        return int(value, 0)
    except ValueError as exc:
        raise argparse.ArgumentTypeError(str(exc)) from exc


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--host-data", type=Path, required=True, help="upstream gen_host.py host_data.c")
    parser.add_argument("--host-defsyms", type=Path, required=True, help="upstream gen_host.py host_defsyms.rsp")
    parser.add_argument("--ram-header", type=Path, required=True, help="local cvs2_ram_brew.h")
    parser.add_argument("--out-dir", type=Path, required=True, help="separate directory for transformed outputs")
    parser.add_argument("--ram-base", type=_parse_int, default=DEFAULT_RAM_BASE)
    parser.add_argument("--ram-size", type=_parse_int, default=DEFAULT_RAM_SIZE)
    parser.add_argument("--main-window", type=_parse_int, default=MAIN_RAM_WINDOW)
    parser.add_argument("--ram-symbol", default="cvs2z_game_ram")
    parser.add_argument(
        "--preserve-code-pointers",
        action="store_true",
        help="rebase numeric SH-4 image code pointers into the arena instead of failing closed",
    )
    args = parser.parse_args(argv)

    try:
        stats = transform_files(
            args.host_data, args.host_defsyms, args.ram_header, args.out_dir,
            ram_base=args.ram_base, ram_size=args.ram_size,
            ram_symbol=args.ram_symbol, main_window=args.main_window,
            preserve_code_pointers=args.preserve_code_pointers,
        )
    except (OSError, ValueError) as exc:
        print(f"gen_host_brew: ERROR: {exc}", file=sys.stderr)
        return 2

    print(
        "gen_host_brew: transformed "
        f"{stats.reloc_slots} HOST_RELOC slots ({stats.reloc_targets} numeric RAM targets), "
        f"{stats.defsyms} defsyms; preserved {stats.fixed_targets} non-arena defsyms. "
        f"Outputs: {args.out_dir / 'host_data.c'}, {args.out_dir / 'host_defsyms.rsp'}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
