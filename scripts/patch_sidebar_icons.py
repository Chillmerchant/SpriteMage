#!/usr/bin/env python3
"""Bake Redo + PNG glyphs into sidebar.sm using the original index art style."""
from __future__ import annotations
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
SIDEBAR = ROOT / "assets" / "sidebar.sm"


def load_sm(path: pathlib.Path):
    data = path.read_bytes()
    tw, th = data[0] + 1, data[1] + 1
    w, h = tw * 8, th * 8
    raw = data[2:]
    px = []
    for b in raw:
        px.append(b >> 4)
        px.append(b & 0x0F)
    px = px[: w * h]
    if len(px) < w * h:
        px.extend([0] * (w * h - len(px)))
    return tw, th, w, h, px


def save_sm(path: pathlib.Path, tw: int, th: int, w: int, h: int, px: list[int]):
    # Uncompressed nibble pack (same as non-RLE .sm)
    out = bytearray()
    out.append((tw - 1) & 0xFF)
    out.append((th - 1) & 0xFF)
    for i in range(0, w * h, 2):
        a = px[i] & 0x0F
        b = px[i + 1] & 0x0F if i + 1 < w * h else 0
        out.append((a << 4) | b)
    path.write_bytes(bytes(out))


def cell_slice(px, w, h, col, row, cw, ch):
    """Return a deep-copy 2D list of the cell."""
    grid = []
    for y in range(ch):
        rowp = []
        for x in range(cw):
            rowp.append(px[(row * ch + y) * w + (col * cw + x)])
        grid.append(rowp)
    return grid


def write_cell(px, w, col, row, cw, ch, grid):
    for y in range(ch):
        for x in range(cw):
            px[(row * ch + y) * w + (col * cw + x)] = grid[y][x] & 0x0F


def is_frame(v: int) -> bool:
    # Original chrome frame / face bases
    return v in (0xA, 0xB)


def flip_h_glyph(src_grid):
    """Horizontal flip of non-frame pixels; keep frame from destination later."""
    ch = len(src_grid)
    cw = len(src_grid[0])
    out = [[src_grid[y][x] for x in range(cw)] for y in range(ch)]
    # Build flipped content only
    flipped = [[0] * cw for _ in range(ch)]
    for y in range(ch):
        for x in range(cw):
            v = src_grid[y][x]
            if is_frame(v):
                continue
            # face background B stays as face
            nx = cw - 1 - x
            flipped[y][nx] = v
    return flipped


def paint_redo_from_undo(px, w, h, cw, ch):
    """Redo cell (1,3) = flipped Undo glyph (0,3) on empty bezel (1,3)."""
    undo = cell_slice(px, w, h, 0, 3, cw, ch)
    dest = cell_slice(px, w, h, 1, 3, cw, ch)
    flipped = flip_h_glyph(undo)

    # Start from destination bezel/face, stamp flipped non-frame glyph
    out = [row[:] for row in dest]
    for y in range(ch):
        for x in range(cw):
            v = flipped[y][x]
            if v == 0:
                continue
            if is_frame(v):
                continue
            # Only paint onto face (B) or existing empty face
            if out[y][x] in (0xB, 0xA) or not is_frame(out[y][x]):
                # Don't overwrite outer frame A ring if dest has A
                if out[y][x] == 0xA:
                    continue
                out[y][x] = v
    write_cell(px, w, 1, 3, cw, ch, out)


def paint_png_glyph(px, w, h, cw, ch):
    """
    PNG export cell (0,4): same chrome as neighbors, glyph in save colors 1/2/F.
    Metaphor: small framed picture + chunky export arrow (matches save weight).
    """
    dest = cell_slice(px, w, h, 0, 4, cw, ch)
    # Clear inner face to B (keep A frame)
    out = [row[:] for row in dest]
    for y in range(ch):
        for x in range(cw):
            if out[y][x] != 0xA:
                out[y][x] = 0xB

    def p(x, y, v):
        if 0 <= x < cw and 0 <= y < ch and out[y][x] != 0xA:
            out[y][x] = v

    def rect(x0, y0, x1, y1, v):
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                p(x, y, v)

    # Picture frame (like save's outer body weight) — indices 1 and F
    # inset similar to save icon (~5–6 px from edges)
    rect(6, 5, 20, 18, 1)       # dark frame
    rect(7, 6, 19, 17, 0xF)     # light face
    rect(8, 7, 18, 16, 1)       # inner border
    rect(9, 8, 17, 15, 0xB)     # hole (face showing through) — wait use mid
    # fill scene with 2 (accent like save label window)
    rect(9, 8, 17, 15, 2)
    # sun
    rect(10, 9, 12, 11, 0xF)
    # hills
    for x, y in [(9, 14), (10, 13), (11, 13), (12, 14), (13, 12), (14, 12),
                 (15, 13), (16, 14), (17, 14)]:
        p(x, y, 1)
    for x, y in [(11, 14), (12, 13), (13, 13), (14, 14), (15, 14)]:
        p(x, y, 0xF)

    # Chunky down-right export arrow using 1/F (save family)
    # shaft
    rect(14, 19, 17, 24, 1)
    rect(15, 19, 16, 23, 0xF)
    # head
    for i in range(6):
        for j in range(i, 6):
            p(12 + j, 22 + i, 1)
        for j in range(i + 1, 5):
            p(12 + j, 22 + i, 0xF)

    write_cell(px, w, 0, 4, cw, ch, out)


def dump_cell(px, w, col, row, cw, ch, name):
    print(f"=== {name} col={col} row={row} ===")
    g = cell_slice(px, w, h if False else 0, col, row, cw, ch)  # noqa — fix below


def dump(px, w, col, row, cw, ch, name):
    print(f"=== {name} ===")
    for y in range(ch):
        line = ""
        for x in range(cw):
            v = px[(row * ch + y) * w + (col * cw + x)]
            line += format(v, "X") if v else "."
        print(line)


def main():
    tw, th, w, h, px = load_sm(SIDEBAR)
    cw, ch = w // 2, h // 6
    print(f"sidebar {w}x{h} cells {cw}x{ch}")

    print("\nBEFORE redo/png:")
    dump(px, w, 1, 3, cw, ch, "redo empty")
    dump(px, w, 0, 4, cw, ch, "png empty")

    paint_redo_from_undo(px, w, h, cw, ch)
    paint_png_glyph(px, w, h, cw, ch)

    print("\nAFTER:")
    dump(px, w, 0, 3, cw, ch, "undo ref")
    dump(px, w, 1, 3, cw, ch, "redo")
    dump(px, w, 0, 4, cw, ch, "png")
    dump(px, w, 0, 5, cw, ch, "save ref")

    out_path = SIDEBAR
    save_sm(out_path, tw, th, w, h, px)
    print(f"\nWrote {out_path}")

    # Also copy to dist if present
    dist = ROOT / "dist" / "assets" / "sidebar.sm"
    if dist.parent.exists():
        save_sm(dist, tw, th, w, h, px)
        print(f"Wrote {dist}")


if __name__ == "__main__":
    main()
