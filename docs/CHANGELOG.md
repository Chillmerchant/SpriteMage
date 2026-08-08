# Changelog — SpriteMage Overhaul

## 1.0.0-overhaul (local fork)

### Architecture
- Replaced monolithic `main.cc` with modular sources under `src/`
- Document, history, tools, geometry, I/O, and UI separated
- Portable `dist/` package with SDL2 + MinGW runtimes

### Correctness
- Safe undo/redo (never pops empty history)
- Dirty-document prompts on quit / new / open
- Unified screen→canvas coordinate mapping (zoom/pan aware)
- Checkerboard transparency backdrop
- Flood fill bounds-safe
- Pen/brush plotting with correct bounds

### Features
- Redo (Ctrl+Y / Ctrl+Shift+Z)
- Tools: pen, eraser, fill, spray, line, rect, ellipse, select, eyedropper
- Selection copy/cut/paste, delete, flip H/V, rotate 90°
- Pan (middle mouse / Space+drag), zoom to cursor
- Pixel grid + 8×8 tile grid
- Docked palette strip + keyboard 0–9
- PNG import/export, BMP export
- Status in window title (tool, size, coords, zoom, undo/redo)
- Bitmap UI labels (no TTF dependency)

### Formats
- Native `.sm` / `.plt` load & save
- Lospec `.hex` palette import
- Documented in `docs/FORMAT.md`
