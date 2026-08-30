# Brother HL-2140 Protocol & Raster Specification

## 1. Device Identification
* **Manufacturer**: Brother
* **Model**: HL-2140 series
* **USB Vendor ID (VID)**: `0x04F9`
* **USB Product ID (PID)**: `0x0033`
* **IEEE-1284 Device ID**:
  ```text
  MFG:Brother;CMD:PJL,HBP;MDL:HL-2140 series;CLS:PRINTER;
  ```
* **Supported Languages**:
  * **PJL**: HP Printer Job Language (Brother dialect)
  * **HBP**: Host-Based Printing (Brother GDI raster protocol)

## 2. USB Transport Architecture
* **USB Class**: `0x07` (Printer), SubClass `0x01`, Protocol `0x02` (Bidirectional)
* **Configuration**: 1
* **Interface**: 0 (Alternate Setting 0)
* **Endpoints**:
  * **EP 1 OUT** (`0x01`): Bulk OUT, 64-byte max packet size. Used for PJL commands and HBP raster data.
  * **EP 2 IN** (`0x82`): Bulk IN, 16-byte max packet size. Used for bidirectional status queries (`@PJL USTATUS`, `@PJL INFO`).
* **Control Requests**:
  * `0xA1` / `0x00` (GET_DEVICE_ID): Returns the 1284 Device ID string prefixed by a 2-byte big-endian length.
  * `0xA1` / `0x01` (GET_PORT_STATUS): Returns 1-byte printer port status bits.
  * `0x21` / `0x02` (SOFT_RESET): Resets printer interface.

## 3. Job Framing (PJL Outer Envelope)

Every print job is framed inside an HP PJL envelope with Brother-specific variables:

```text
%-12345X@PJL 

@PJL JOB NAME = "<Job Title>"

@PJL SET RESOLUTION = <300 | 600 | 1200>

@PJL SET MEDIATYPE = <REGULAR | THIN | THICK | THICKERPAPER | BOND | TRANSPARENCY | ENV | ENVTHICK | ENVTHIN | RECYCLED>

@PJL SET PAPER = <LETTER | LEGAL | EXECUTIVE | A4 | A5 | A6 | B5 | JISB5>

@PJL SET ECONOMODE = <ON | OFF>

@PJL ENTER LANGUAGE = HBP

[HBP Binary Page Stream]
%-12345X@PJL EOJ NAME = "<Job Title>"

%-12345X
```

### Media Types:
* `REGULAR` (Plain Paper)
* `THIN` (Thin Paper)
* `THICK` (Thick Paper)
* `THICKERPAPER` (Thicker Paper)
* `BOND` (Bond Paper)
* `TRANSPARENCY` (Transparencies)
* `ENV` (Envelopes)
* `ENVTHICK` (Envelope Thick)
* `ENVTHIN` (Envelope Thin)
* `RECYCLED` (Recycled Paper)

### Resolutions:
* `300`: 300 x 300 dpi
* `600`: 600 x 600 dpi
* `1200`: 1200 x 1200 dpi (Requires `@PJL SET RAS1200MODE = ON`)

---

## 4. HBP Raster Stream Specification

Inside `@PJL ENTER LANGUAGE = HBP`, print data is delivered page by page:

### 4.1 Page Initialization
* Enter graphics mode: `*r1U`
* Set page format and margins:
  - Brother command sequence defining printable width, height, and offsets.

### 4.2 Raster Block & Compression Format
Monochrome image data consists of 1-bit per pixel (0 = white/no toner, 1 = black/toner), packed MSB-first into bytes (8 pixels per byte, padded to byte boundary).

To avoid internal buffer overflow on the HL-2140's embedded memory, lines are grouped into **blocks** (maximum 64–128 lines per block):
* Each block contains a block header:
  - Block identifier / line count
  - Compression mode indicator:
    - **PackBits / RLE Compression**: Standard byte-run compression.
      - Length byte `L` (0x00 to 0x7F): Followed by `L + 1` literal uncompressed bytes.
      - Length byte `L` (0x81 to 0xFF): Followed by 1 byte, repeated `(257 - L)` times.
      - Length byte `0x80`: No-operation / padding.
    - **Uncompressed Mode**: Direct raw bitmap transfer `*b<length>W<bytes>`.

### 4.3 Page Termination
* End of page raster: `*rB`
* Form Feed: `` (ejects the printed sheet).

---

## 5. Bidirectional Status Monitoring
* Query device condition:
  ```text
  %-12345X@PJL INFO STATUS
%-12345X
  ```
* Enable asynchronous unsolicited status:
  ```text
  @PJL USTATUS DEVICE = ON

  @PJL USTATUS PAGE = ON

  @PJL USTATUS JOB = ON

  ```
