# DBM bitmap and DBA/HBA array formats

The parser supports the observed raw 8-bit `.DBM` bitmap and the same bitmap
records in `.DBA`/`.HBA` arrays. Offsets are relative to the VOL member
payload. Integer fields are little-endian.

## Bitmap record

Each bitmap starts with an eight-byte header followed by its body and a
zero-valued alignment byte when the body length is odd.

| Relative offset | Type | Field |
|---|---|---|
| `0x00` | 4 bytes | Tag `0e 00 28 00` |
| `0x04` | `uint32` | Body byte count; excludes the tag/header and alignment |
| `0x08` | `uint16` | Height in pixels |
| `0x0a` | `uint16` | Width in pixels |
| `0x0c` | `uint8` | Bits per pixel; supported value is 8 |
| `0x0d` | `uint8` | Flags; supported value is 0 |
| `0x0e` | `uint8` | Compression kind; supported value is 0 (raw) |
| `0x0f` | `uint32` | Stored pixel byte count; must equal width × height |
| `0x13` | `uint16` | Embedded color count; supported value is 0 |
| `0x15` | variable | One palette index per pixel, row-major |

The bitmap body must contain exactly the fixed fields and declared pixel
bytes. Records are aligned to an even total size; a required alignment byte
must be zero.

## DBA/HBA arrays

An array begins with an eight-byte header, followed by its count and complete
aligned bitmap records. There is no serialized offset table.

| Offset | Type | Field |
|---|---|---|
| `0x00` | 4 bytes | Tag `01 00 28 00` |
| `0x04` | `uint32` | Body byte count; equals member size minus 8 |
| `0x08` | `uint32` | Number of bitmap records |
| `0x0c` | variable | Consecutive bitmap records |

The parser requires the declared count and body length to consume the member
exactly; unexplained trailing bytes are rejected. The parser applies explicit
resource-safety limits of 16 MiB of pixels per bitmap, 64 MiB of decoded
pixels per array, and 4,096 bitmaps per array. These are implementation
limits, not claims about the file format.

## Verified scope and limitations

All 10 standalone `.DBM` members, all images in 252 `.DBA` members, and all
51 `.HBA` members in the supplied archives match the supported layout. The
24 declared images in the anomalous DBA also parse when bounded to its
declared 1,724-byte extent. This covers 10 standalone images, 3,076 DBA
images, and 367 HBA images. Tested dimensions range from 1×1 to 640×480.
Tests use generated fixtures; original asset bytes are not included in the
project.

One member, `SIMVOL0:dba\CORNERS.DBA`, declares an array ending at byte 1,724
but has a 2,330-byte VOL payload. Its 24 declared records end at that boundary;
the remaining 606 bytes are not part of the declared array and have not been
fully interpreted. The parser rejects the complete member because its declared
body length does not match the payload; it does not silently treat unexplained
trailer data as additional images.

Nonzero bitmap flags, compressed records, embedded palettes, alternate
layouts, and non-8-bit pixels are not supported. The meaning of fields outside
the supported raw layout is not inferred.
