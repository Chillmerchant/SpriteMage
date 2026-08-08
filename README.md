# SpriteMage (Better Original)

A style-preserving upgrade of [Eroseion/SpriteMage](https://github.com/Eroseion/SpriteMage) **v0.2.0-alpha**.

Same SNES-inspired identity — **left pixel-art sidebar**, tool cursors, **15 ARGB1555 colors + 1 transparent**, native `.sm` / `.plt` — made reliable and more capable.

> Someone who used the alpha should open this and think *“same SpriteMage, finally finished.”*

---

## Quick start (Windows) — download and run

**You do not need to install a compiler.**

1. Download **`SpriteMage-Windows-Portable.zip`** from this repo’s **Releases**
2. Unzip anywhere
3. Double-click **`Run-SpriteMage.bat`**

That launches SpriteMage with assets and DLLs included.  
(You can also double-click `SpriteMage.exe` if everything stays in the same folder.)

| File | Role |
|------|------|
| `Run-SpriteMage.bat` | One-click launcher (recommended) |
| `SpriteMage.exe` | The editor |
| `assets\` | Sidebar, cursors, palettes |
| `*.dll` | SDL2 + runtime |

---

## What stayed

- Classic left icon chrome (`sidebar.sm`) with active-tool highlight  
- **Redo** and **Export PNG** slots use glyphs **baked into** `sidebar.sm` (same palette / bezel language as Undo and Save)  
- Pen / fill / spray / erase cursors from original assets  
- Weighted (pixel-perfect) strokes, right-click sample, tile-based New  
- ARGB1555 palette discipline and `.sm` document format  

## What got better

- **Stable:** undo/redo (50), dirty-document prompts, safe coords under pan/zoom  
- **View:** pan (middle / Space-drag), zoom to cursor, pixel + 8×8 tile grids, checkerboard transparency  
- **Tools:** line, rect, ellipse, select, eyedropper (overflow when the window is tall)  
- **Selection:** copy / cut / paste, flip (Shift+H / Shift+V), rotate (Ctrl+R)  
- **I/O:** PNG import/export, BMP export, Lospec `.hex` palettes  
- **UX:** docked palette strip, status bar, window title with filename + dirty `*`  
- **Portable zip** — no MinGW required for end users  

## Run from a git clone (developers)

```powershell
# If dist already built:
.\Run-SpriteMage.bat
# or
.\Get-SpriteMage.ps1

# Build from source:
.\build.ps1
cd dist
.\Run-SpriteMage.bat

# Make the portable zip for Releases:
.\scripts\package-portable.ps1
```

### Build requirements (devs only)

- MinGW-w64 (`g++`)
- Bundled `third_party/SDL2`
- Submodule `depends/tinyfd` (tinyfiledialogs)

## Keybinds

| Key | Action |
|-----|--------|
| P / E / F / S | Pen / Eraser / Fill / Spray |
| L / R / O / M / I | Line / Rect / Ellipse / Select / Eyedropper |
| W | Pixel-perfect stroke |
| G / T | Pixel grid / 8×8 tile grid |
| Right-click | Sample color |
| Middle-drag, Space-drag | Pan |
| Wheel | Zoom (canvas) or brush size (over sidebar) |
| [ ] | Brush size |
| Ctrl+Z / Ctrl+Y | Undo / Redo |
| Ctrl+S / Ctrl+Shift+S | Save / Save As |
| Ctrl+O / Ctrl+N | Open / New (tile size) |
| Ctrl+E / Ctrl+B | Export PNG / BMP |
| Ctrl+C / X / V | Copy / Cut / Paste |
| Shift+H / Shift+V | Flip horizontal / vertical |
| Ctrl+R | Rotate 90° CW |
| Delete | Clear selection |
| 0–9 | Palette indices |
| **H** / F1 / ? | Help |

## Layout

```text
src/           application + editor modules
assets/        original sidebar (with baked redo/png), cursors, default.plt
scripts/       patch_sidebar_icons.py, package-portable.ps1
third_party/   SDL2, stb
depends/tinyfd file dialogs
dist/          portable build output
docs/FORMAT.md .sm / .plt specification
```

## License

See `LICENSE` (inherits original project license).
