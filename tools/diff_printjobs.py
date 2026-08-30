#!/usr/bin/env python3
"""
diff_printjobs.py - Differential Analysis Tool for Brother Print Streams
Compares two raw print job captures and identifies invariant headers,
variable configuration fields, and payload differences.
"""

import sys
import os

def parse_pjl_lines(data: bytes):
    lines = []
    pjl_end = 0
    cur = b""
    for i, b in enumerate(data):
        if b == 0x0A: # Newline
            if cur.startswith(b"@PJL") or cur.startswith(b"\x1b%-12345X"):
                lines.append((pjl_end, cur.decode('latin1', errors='replace')))
                cur = b""
                pjl_end = i + 1
                continue
        cur += bytes([b])
        if b"ENTER LANGUAGE" in cur:
            # find end of line
            nl = data.find(b"\n", i)
            if nl != -1:
                lines.append((pjl_end, data[pjl_end:nl].decode('latin1', errors='replace')))
                pjl_end = nl + 1
                break
    return lines, pjl_end

def main():
    if len(sys.argv) < 3:
        print(f"Usage: {sys.argv[0]} <job1.prn> <job2.prn>")
        sys.exit(1)

    file1, file2 = sys.argv[1], sys.argv[2]
    with open(file1, 'rb') as f1, open(file2, 'rb') as f2:
        d1, d2 = f1.read(), f2.read()

    print(f"=== File 1: {file1} ({len(d1)} bytes) ===")
    pjl1, end1 = parse_pjl_lines(d1)
    for off, line in pjl1:
        print(f"  [{off:04x}] {line}")

    print(f"\n=== File 2: {file2} ({len(d2)} bytes) ===")
    pjl2, end2 = parse_pjl_lines(d2)
    for off, line in pjl2:
        print(f"  [{off:04x}] {line}")

    print(f"\n=== Payload Summary ===")
    print(f"File 1 Raster Payload: {len(d1) - end1} bytes")
    print(f"File 2 Raster Payload: {len(d2) - end2} bytes")

if __name__ == "__main__":
    main()
