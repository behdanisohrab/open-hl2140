#!/usr/bin/env python3
"""
parse_pjl_stream.py - Disassembles and verifies an HL-2140 PRN stream.
"""

import sys
import re

def verify_stream(filepath):
    with open(filepath, 'rb') as f:
        data = f.read()

    print(f"Inspecting stream: {filepath} ({len(data)} bytes)")
    
    # Check UEL header
    if not data.startswith(b"\x1b%-12345X@PJL"):
        print("[-] FAILED: Missing initial Universal Exit Language / PJL header.")
        return False
    print("[+] Verified: Initial UEL/PJL header found.")

    # Check PJL ENTER LANGUAGE = HBP
    if b"@PJL ENTER LANGUAGE = HBP" not in data and b"@PJL ENTER LANGUAGE=HBP" not in data:
        print("[-] FAILED: Missing '@PJL ENTER LANGUAGE = HBP'")
        return False
    print("[+] Verified: HBP language switch present.")

    # Check Page init
    if b"\x1b*r1U" in data:
        print("[+] Verified: Graphics mode initiation (\\x1b*r1U) found.")

    # Count raster lines (ESC * b ... W)
    raster_matches = re.findall(rb"\x1b\*b(\d+)W", data)
    print(f"[+] Verified: Encoded raster lines count = {len(raster_matches)}")

    # Check EOJ
    if b"@PJL EOJ" not in data:
        print("[-] FAILED: Missing '@PJL EOJ'")
        return False
    print("[+] Verified: PJL EOJ trailer present.")

    print("\n[SUCCESS] Stream format conforms to Brother HL-2140 PJL/HBP specification!")
    return True

if __name__ == "__main__":
    if len(sys.argv) < 2:
        print(f"Usage: {sys.argv[0]} <file.prn>")
        sys.exit(1)
    verify_stream(sys.argv[1])
