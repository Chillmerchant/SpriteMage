# Changelog — SpriteMage Better Original

## 1.1.0-better-original

### Visual identity (restored)
- Classic **pixel sidebar** (`sidebar.sm`) instead of text-only tool list
- Original **tool cursors** (pen / erase / fill / spray) with fixed pixel lifetime
- Black chrome, checkerboard transparency (improved solid-gray alpha backdrop)
- Active-tool yellow highlight over classic icon cells
- Extension strip under classic icons for new tools (keeps original layout intact)
- Docked palette strip + status bar text; title shows filename + dirty `*`

### Correctness
- Original `.plt` load (decimal size text + binary colors) fixed
- Undo/redo never pops empty history
- Dirty prompts on quit / new / open; cancel-safe dialogs
- Unified screen→canvas mapping with pan/zoom
- Cursor surface pixels owned for full lifetime (no use-after-free)

### Features (kept from overhaul)
- Tools: pen, eraser, fill, spray, line, rect, ellipse, select, eyedropper
- History: undo + redo (50)
- Pan, zoom-to-cursor, pixel + tile grids
- Selection transforms; PNG / BMP / `.sm` / `.plt` / `.hex`
- New image uses classic **8×8 tile** sizing

### Packaging
- `build.ps1` + `dist/` with SDL2 + MinGW runtime DLLs

## 1.0.0-overhaul (superseded UI)

Modular rewrite with features, but chrome had drifted to text buttons.
1.1 restores original look while keeping the modular core.

## 1.2.0 — portable + original-style icons

- Redo/PNG glyphs baked into `sidebar.sm` (mirror of Undo; Save-family export art)
- Removed mismatched procedural overlays on those slots
- `Run-SpriteMage.bat` one-click launcher
- `scripts/package-portable.ps1` builds `SpriteMage-Windows-Portable.zip`
- `Get-SpriteMage.ps1` dev bootstrap
