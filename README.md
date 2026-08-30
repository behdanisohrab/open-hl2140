# Brother HL-2140 Native Linux Driver & Halftoning Engine

A complete, native C11 open-source CUPS driver, raster filter, and diagnostic suite for the **Brother HL-2140** USB laser printer.

> **AI Attribution**:
> This entire clean-room driver, protocol reverse engineering, Floyd-Steinberg dithering engine, and documentation were created by **AI using Gemini 3.7 Flash**.

---

## Key Features

* **High-Quality Floyd-Steinberg Halftoning**: Solves the common "images print as coarse dots" problem by accepting 8-bit continuous Grayscale and 24-bit sRGB from CUPS and performing real-time error-diffusion halftoning.
* **100% Native Clean-Room C**: Zero proprietary 32-bit binaries, zero binary blobs, and no compatibility wrappers needed. Runs natively on x86_64, ARM64, and any POSIX Linux system.
* **Native Modern CUPS Filter (`rastertohl2140`)**: Conforms to standard CUPS filter pipelines (`application/vnd.cups-raster` and `image/pwg-raster`).
* **Standalone Diagnostic Utility (`hl2140-tool`)**: Inspect hardware descriptors, poll live printer status (toner, paper, cover, jams), and print test pages directly via `libusb-1.0` without requiring CUPS.
* **Full Resolution & Media Support**: Supports 300 DPI, 600 DPI, and 1200HQ, Toner Save mode, and all standard paper sizes (A4, Letter, Legal, Executive, A5, A6, Envelopes).

---

## Installation & Setup with CUPS

### 1. Build and Install the Filter & PPD

```bash
cd /home/sohi/reverese/hl2140-driver
mkdir -p build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
make -j$(nproc)

# Install rastertohl2140 filter and CLI tool
sudo make install

# Copy PPD into CUPS model directory and restart CUPS
sudo cp ../ppd/brother-hl2140.ppd /usr/share/cups/model/
sudo systemctl restart cups
```

### 2. Add the Printer Queue

Find your printer's USB URI:
```bash
lpinfo -v | grep -i brother
# Example output: direct usb://Brother/HL-2140%20series?serial=L7J157389
```

Create and enable the print queue:
```bash
sudo lpadmin -p Brother_HL-2140 -E \
  -v "usb://Brother/HL-2140%20series?serial=L7J157389" \
  -P /usr/share/cups/model/brother-hl2140.ppd

# Set as default printer (optional)
sudo lpoptions -d Brother_HL-2140
```

### 3. Print with Smooth Grayscale

Print any PDF, document, or image from any application or via terminal:
```bash
# Print a document
lp -d Brother_HL-2140 -o media=A4 document.pdf

# Print an image with smooth 8-bit Floyd-Steinberg grayscale
lp -d Brother_HL-2140 -o ColorModel=Gray -o resolution=600dpi photo.png
```

---

## Standalone Diagnostic Tool (`hl2140-tool`)

You can query the printer and print directly without CUPS using `hl2140-tool`:

```bash
cd build

# Query IEEE-1284 Device ID and USB configuration
./hl2140-tool --info

# Query live status (Toner Low, Cover Open, Paper Jam, Ready)
./hl2140-tool --status

# Print hardware calibration test page directly
./hl2140-tool --print-test-page --resolution 600 --paper A4

# Send a raw pre-rendered PRN file to the printer
./hl2140-tool --send-raw job.prn
```

---

## Running Automated Tests

```bash
cd build
ctest --output-on-failure
```

---

## Technical Documentation

For in-depth reverse-engineering details, USB command specifications, and halftoning algorithms:
* [**docs/ARCHITECTURE_AND_DEVELOPMENT.md**](docs/ARCHITECTURE_AND_DEVELOPMENT.md) — Architecture, reverse-engineering methodology, and dithering math.
* [**docs/HL2140_PROTOCOL_SPEC.md**](docs/HL2140_PROTOCOL_SPEC.md) — Exact PJL and 1030m stream protocol specification.

---

## License

This project is licensed under the [MIT License](LICENSE).
