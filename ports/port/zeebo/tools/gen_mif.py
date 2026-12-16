#!/usr/bin/env python3
"""Write the 60-byte BREW MIF applet manifest used by the Zeebo SDK."""

import argparse
import struct
from pathlib import Path

HEADER_SIZE = 0x20
TABLE_OFFSET = HEADER_SIZE
SECTION_OFFSET = TABLE_OFFSET + 8
RECORD_SIZE = 20
APP_ID = 1000


def make_mif(class_id: int) -> bytes:
    end = SECTION_OFFSET + RECORD_SIZE
    header = bytearray(HEADER_SIZE)
    struct.pack_into("<H", header, 0x00, 0x0011)
    struct.pack_into("<I", header, 0x10, TABLE_OFFSET)
    struct.pack_into("<I", header, 0x14, 1)
    limits = struct.pack("<II", SECTION_OFFSET, end)
    record = struct.pack("<IIIII", class_id, 0, APP_ID, 0, 0)
    result = bytes(header) + limits + record
    assert len(result) == end == 60
    return result


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("output", type=Path)
    parser.add_argument("--class-id", type=lambda s: int(s, 0), default=0x0BE07C52)
    args = parser.parse_args()
    data = make_mif(args.class_id)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(data)
    table = struct.unpack_from("<I", data, 0x10)[0]
    sections = struct.unpack_from("<I", data, 0x14)[0]
    start = struct.unpack_from("<I", data, table)[0]
    found = struct.unpack_from("<I", data, start)[0]
    if found != args.class_id:
        raise SystemExit("MIF ClassID did not round-trip")
    print(f"MIF {args.output} bytes={len(data)} class_id={found:#010x} sections={sections}")


if __name__ == "__main__":
    main()
