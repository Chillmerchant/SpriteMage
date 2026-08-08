# SpriteMage (Overhaul Fork)

A SNES-inspired pixel art editor — local overhaul of [Eroseion/SpriteMage](https://github.com/Eroseion/SpriteMage).

**15 ARGB1555 colors + 1 transparent** per palette. Built for retro game sprites.

> This fork keeps **SDL2 + C++** and rebuilds the app for reliability and modern editor features.  
> It is **not** the original alpha release binary.

## Features

- **Tools:** pen, eraser, fill, spray, line, rect, ellipse, select, eyedropper  
- **History:** undo + redo (50 steps)  
- **View:** pan (middle-mouse / Space-drag), zoom to cursor (wheel), pixel + 8×8 tile grids  
- **Selection:** copy / cut / paste, delete, flip H/V, rotate 90°  
- **I/O:** native `.sm` / `.plt`, Lospec `.hex` palettes, PNG import/export, BMP export  
- **UX:** dirty-document prompts, docked palette strip, status in window title, checkerboard transparency  

## Run (Windows)

```text
dist\SpriteMage.exe
```

Or build:

```powershell
.\build.ps1
cd dist
.\SpriteMage.exe
```

### Requirements to build

- MinGW-w64 (`g++`)
- SDL2 devel (bundled under `third_party/SDL2` after setup)
- Submodule: `depends/tinyfd` (tinyfiledialogs)

## Keybinds

| Key | Action |
|-----|--------|
| P / E / F / S | Pen / Eraser / Fill / Spray |
| L / R / O / M / I | Line / Rect / Ellipse / Select / Eyedropper |
| Right-click | Sample color |
| Middle-drag, Space-drag | Pan |
| Wheel | Zoom (canvas) or brush size (over sidebar) |
| [ ] | Brush size |
| G / T | Toggle pixel grid / tile grid |
| W | Pixel-perfect stroke mode |
| Ctrl+Z / Ctrl+Y | Undo / Redo |
| Ctrl+S / Ctrl+Shift+S | Save / Save As |
| Ctrl+O / Ctrl+N | Open / New |
| Ctrl+E / Ctrl+B | Export PNG / BMP |
| Ctrl+C / X / V | Copy / Cut / Paste |
| H / V | Flip horizontal / vertical |
| Ctrl+R | Rotate 90° CW |
| Delete | Clear selection |
| 0–9 | Palette indices |
| F1 / ? | Help |

## Project layout

```text
src/           application + editor modules
assets/        default palette + legacy icons
third_party/   SDL2, stb
depends/tinyfd file dialogs
dist/          portable build output
docs/FORMAT.md .sm / .plt specification
```

## Original notice

Upstream planned an FLTK rework. This fork deliberately improves the **SDL2** line with a modular architecture so it stays shippable and extensible (layers/animation still possible later).

## License

See `LICENSE` (inherits original project license).
