#!/usr/bin/env python3
"""Cross-reference host_unplaced slots with symbols and CMake objects.

This is a source/object-set audit, not a proof of runtime unreachability.
"""

from __future__ import annotations

import argparse
from bisect import bisect_right
from collections import Counter
from pathlib import Path
import sys

# Source definitions/consumers for the 12 labels observed in the DC candidate set.
OWNER_SOURCES = {
    "at_func": "src/dc/lib/tcp/tcp_disp.c",
    "sygStartBuild": "src/dc/strt2.c",
    "PP_fcstab": "src/dc/lib/ppp/ppp.c",
    "mwg_nm_vtbl": "src/dc/lib/cri_adxn/mw_sdnm.c",
    "__0ShinobiVersion": "src/dc/lib/shinobi/_0sbver_.c",
    "DspImage": "src/dc/lib/dmcast/mdmOpt_.c",
    "dld_send_timeout": "src/dc/lib/dclan/Dld_main.c",
    "mdmDdalApi": "src/dc/lib/dmcast/mdmModem_.c",
    "mwg_nmlib_vtbl": "src/dc/lib/cri_adxn/mw_sdnm.c",
    "_D_ROM": "src/dc/strt1.src",
    "START_SYS": "src/dc/strt1.src",
    "_DSGLH_BGN": "src/dc/strt1.src",
}


def parse_pairs(path: Path) -> list[tuple[int, int]]:
    pairs = []
    for number, line in enumerate(path.read_text().splitlines(), 1):
        fields = line.split()
        if not fields or fields[0].startswith("#"):
            continue
        if len(fields) != 2:
            raise ValueError(f"{path}:{number}: expected two addresses")
        try:
            pairs.append((int(fields[0], 16), int(fields[1], 16)))
        except ValueError as exc:
            raise ValueError(f"{path}:{number}: invalid hexadecimal address") from exc
    return pairs


def parse_symbols(path: Path) -> list[tuple[int, str]]:
    symbols = []
    for number, line in enumerate(path.read_text().splitlines(), 1):
        fields = line.split()
        if len(fields) < 2:
            continue
        try:
            address = int(fields[0], 16)
        except ValueError:
            continue
        symbols.append((address, fields[1]))
    symbols.sort()
    return symbols


def parse_object_list(path: Path) -> list[str]:
    return [line.strip().strip('"') for line in path.read_text().splitlines() if line.strip()]


def source_owner(address: int, symbols: list[tuple[int, str]], starts: list[int]) -> str | None:
    index = bisect_right(starts, address) - 1
    return symbols[index][1] if index >= 0 else None


def owner_source_is_compiled(owner: str, object_paths: list[str]) -> bool:
    source = OWNER_SOURCES[owner]
    token = Path(source).stem if source.endswith(".src") else source
    return any(token in object_path for object_path in object_paths)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--host-unplaced", required=True, type=Path)
    parser.add_argument("--symbols-dc", required=True, type=Path)
    parser.add_argument("--nm-all", required=True, type=Path, help="generated nm_all.rsp")
    parser.add_argument("--upstream", required=True, type=Path, help="upstream checkout root")
    args = parser.parse_args()

    for path in (args.host_unplaced, args.symbols_dc, args.nm_all):
        if not path.is_file():
            parser.error(f"not a file: {path}")

    pairs = parse_pairs(args.host_unplaced)
    symbols = parse_symbols(args.symbols_dc)
    starts = [address for address, _ in symbols]
    object_paths = parse_object_list(args.nm_all)
    owners = Counter()
    unresolved = []
    for at, _target in pairs:
        owner = source_owner(at, symbols, starts)
        if owner not in OWNER_SOURCES:
            unresolved.append((at, owner))
        else:
            owners[owner] += 1

    print(f"candidate slots: {len(pairs)}; distinct targets: {len({target for _, target in pairs})}")
    print(f"CMake object entries: {len(object_paths)}")
    print("source-owner slots:")
    for owner, count in owners.most_common():
        source = OWNER_SOURCES[owner]
        if not (args.upstream / source).is_file():
            print(f"  ERROR: missing mapped source {source} ({owner})")
            unresolved.append((0, owner))
            continue
        state = "PRESENT" if owner_source_is_compiled(owner, object_paths) else "absent"
        print(f"  {count:3d} {owner}: {source} [{state} from nm_all.rsp]")

    if unresolved:
        print(f"ERROR: {len(unresolved)} source slots have unmapped owners")
        for at, owner in unresolved[:20]:
            print(f"  at=0x{at:08x} owner={owner}")
        return 1

    present = [owner for owner in owners if owner_source_is_compiled(owner, object_paths)]
    if present:
        print("ERROR: owner source(s) occur in this generated object set: " + ", ".join(present))
        return 1

    print("SOURCE-SET RESULT: every candidate owner maps to an excluded source file.")
    print("This supports, but does not prove, that naomi_main never reads these tables.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
