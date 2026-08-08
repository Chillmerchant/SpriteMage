# SpriteMage File Formats

## `.sm` — Indexed sprite image

### Header (2 bytes)

| Offset | Size | Description |
|--------|------|-------------|
| 0 | 1 | `tilesW - 1` (width in 8×8 tiles, minus one) |
| 1 | 1 | `tilesH - 1` in low 7 bits; bit 7 set ⇒ RLE compressed |

Pixel dimensions: `width = (tilesW) * 8`, `height = (tilesH) * 8`.

### Body

**Uncompressed:** each byte holds two 4-bit palette indices (high nibble first):

```
byte = (index0 << 4) | index1
```

**RLE compressed:** each byte is `(run << 4) | (color & 0x0F)` where `run` is 1–15.

Index `0` is always transparent. Indices `1..15` map into the palette.

### Limits

- Classic mode: 16 colors (4-bit indices).
- Max practical size: 128×128 tiles (1024×1024 px) in this fork.

## `.plt` — Palette

| Offset | Size | Description |
|--------|------|-------------|
| 0 | 1 | `size` — number of colors including transparent slot |
| 1.. | 2×size | ARGB1555 colors, big-endian (`hi`, `lo`) |

ARGB1555 layout: `A RRRRR GGGGG BBBBB` (1+5+5+5).  
Color 0 is transparent (usually `0x0000`).

## `.hex` — Lospec-style text palette

One `#RRGGBB` or `RRGGBB` hex color per line. First 15 opaque colors are converted to ARGB1555. Index 0 remains transparent.

## Export formats

- **PNG** — RGBA8, index 0 fully transparent.
- **BMP** — via SDL (`SDL_SaveBMP`), ARGB1555 surface.
