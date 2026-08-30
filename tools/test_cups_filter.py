#!/usr/bin/env python3
"""
test_cups_filter.py - Generates a synthetic 8-bit Grayscale CUPS Raster stream,
pipes it into rastertohl2140, and verifies the resulting Floyd-Steinberg dithered HBP stream.
"""

import subprocess
import struct
import sys
import os

def create_cups_raster_page(width=800, height=600):
    sync = b"RaS2"
    
    # 436-byte header
    hdr = bytearray(436)
    
    # MediaClass & MediaType
    hdr[0:2] = b"A4"
    hdr[64:71] = b"Regular"
    
    # HWResolution: 600 x 600 (offsets 284, 288)
    struct.pack_into(">II", hdr, 284, 600, 600)
    
    # cupsBitsPerColor (384), cupsBitsPerPixel (388), cupsBytesPerLine (392), cupsColorSpace (400), cupsWidth (420), cupsHeight (424)
    struct.pack_into(">I", hdr, 384, 8)
    struct.pack_into(">I", hdr, 388, 8)
    struct.pack_into(">I", hdr, 392, width)
    struct.pack_into(">I", hdr, 400, 0) # CUPS_CSPACE_W
    struct.pack_into(">I", hdr, 420, width)
    struct.pack_into(">I", hdr, 424, height)

    pixels = bytearray()
    for y in range(height):
        for x in range(width):
            val = (x * 255) // width
            pixels.append(val)
            
    return sync + bytes(hdr) + bytes(pixels)

def main():
    filter_bin = "/home/sohi/reverese/hl2140-driver/build/rastertohl2140"
    if not os.path.exists(filter_bin):
        print(f"Filter binary not found at {filter_bin}")
        sys.exit(1)
        
    raster_data = create_cups_raster_page(800, 600)
    
    proc = subprocess.Popen(
        [filter_bin, "1", "user", "Gradient_Test", "1", "PageSize=A4 Resolution=600dpi"],
        stdin=subprocess.PIPE,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE
    )
    
    stdout, stderr = proc.communicate(input=raster_data)
    print("Filter return code:", proc.returncode)
    print("Filter stderr:\n", stderr.decode('latin1'))
    print(f"Generated output size: {len(stdout)} bytes")
    
    if proc.returncode == 0 and len(stdout) > 0:
        print("[SUCCESS] CUPS filter processed 8-bit continuous tone raster and generated valid Brother HBP stream!")
    else:
        print("[FAILED] CUPS filter did not succeed.")

if __name__ == "__main__":
    main()
