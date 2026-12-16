#!/usr/bin/env python3
"""Reject ARM VFP/coprocessor instructions in a Zeebo ARM1136J-S ELF."""

import argparse
import re
import subprocess
import sys

VFP_MNEMONICS = {
    "vabs", "vadd", "vcmp", "vcmpe", "vcvt", "vdiv", "vldr", "vldm",
    "vmax", "vmin", "vmla", "vmls", "vmov", "vmrs", "vmsr", "vmul",
    "vneg", "vnmla", "vnmls", "vnmul", "vpop", "vpush", "vsqrt",
    "vstm", "vstr",
}
COPROCESSOR = {"mrc", "mcr", "ldc", "stc", "cdp"}


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("elf")
    parser.add_argument("--objdump", default="arm-none-eabi-objdump")
    args = parser.parse_args()

    result = subprocess.run([args.objdump, "-d", args.elf], check=True,
                            text=True, capture_output=True)
    hits = []
    for line in result.stdout.splitlines():
        fields = line.split("\t")
        if len(fields) < 3:
            continue
        mnemonic = fields[2].strip().split(" ", 1)[0].lower()
        operands = fields[3].strip().lower() if len(fields) > 3 else ""
        if mnemonic in VFP_MNEMONICS:
            hits.append(line)
        elif mnemonic in COPROCESSOR and re.match(r"p1[01],", operands):
            hits.append(line)

    if hits:
        print(f"VFP gate: FAIL ({len(hits)} instruction(s))", file=sys.stderr)
        print("\n".join(hits[:12]), file=sys.stderr)
        return 1
    print(f"VFP gate: PASS (0 VFP/coprocessor-10/11 instructions): {args.elf}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
