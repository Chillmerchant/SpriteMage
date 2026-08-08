// SpriteMage — style-preserving overhaul of the original SNES-style editor.
// Keeps the classic left icon sidebar, tool cursors, and ARGB1555 identity
// while adding modern editor reliability and features.
#include <SDL2/SDL.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <cmath>
#include <ctime>
#include <algorithm>

#include "tinyfiledialogs.h"
#include "editor/Document.h"
#include "editor/Tools.h"
#include "io/ImageIO.h"
#include "util/Color.h"
#include "util/Geometry.h"
#include "ui/BitmapFont.h"
#include "ui/SidebarIcons.h"

#ifdef _WIN32
#include <windows.h>
#endif

namespace {

// Classic SpriteMage layout (matches original 160×480 chrome scaled from 64×192 art)
constexpr int kSidebarW = 160;
constexpr int kStatusH = 22;
constexpr int kPaletteH = 40;
constexpr int kClassicSidebarH = 480; // original logical height for sidebar art
constexpr int kBtn = 80;              // original button cell at scale 1
constexpr int kGridCols = 2;
constexpr int kGridRows = 6;

// Action IDs for chrome buttons (not just tools)
enum class ChromeAction : int {
    None = 0,
    Tool,
    Weight,
    Undo,
    Redo,
    New,
    Open,
    Save,
    ExportPng,
    Help,
    ToggleGrid,
    ToggleTileGrid,
    ToggleShapeFill,
};

// Which custom pixel icon to stamp (empty classic slots + overflow tools)
enum class IconId : int {
    None = 0,
    Redo,
    Png,
    Line,
    Rect,
    Ellipse,
    Select,
    Eyedropper,
    Help,
    TileGrid,
};

struct ChromeBtn {
    SDL_Rect r{};                   // screen rect (scaled)
    int col = 0, row = 0;           // grid cell if in classic grid (-1 = overflow)
    bool inGrid = true;
    ChromeAction action = ChromeAction::None;
    sm::Tool tool = sm::Tool::Pen;
    IconId icon = IconId::None;
    const char* tip = "";
};

struct OwnedCursor {
    SDL_Cursor* cursor = nullptr;
    SDL_Surface* surface = nullptr;
    std::vector<uint32_t> pixels; // keeps surface pixels alive
    void free() {
        if (cursor) { SDL_FreeCursor(cursor); cursor = nullptr; }
        if (surface) { SDL_FreeSurface(surface); surface = nullptr; }
        pixels.clear();
    }
};

// Load .sm + .plt into ARGB1555 texture (for UI chrome)
bool loadSmTexture(SDL_Renderer* ren, const char* smPath, const char* pltPath,
                   SDL_Texture** outTex, int* outW, int* outH) {
    sm::Document d;
    sm::Palette pal;
    if (!sm::io::loadSM(smPath, d)) return false;
    if (!sm::io::loadPalette(pltPath, pal)) pal.ensureDefault();
    d.palette = pal;
    auto buf = d.buildPixelBuffer();
    for (size_t i = 0; i < buf.size(); ++i)
        if (d.pixels[i] == 0) buf[i] = 0;
    SDL_Texture* tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB1555,
        SDL_TEXTUREACCESS_STATIC, d.width, d.height);
    if (!tex) return false;
    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(tex, SDL_ScaleModeNearest);
    SDL_UpdateTexture(tex, nullptr, buf.data(), d.width * 2);
    *outTex = tex;
    if (outW) *outW = d.width;
    if (outH) *outH = d.height;
    return true;
}

// Build a color cursor from .sm art (pixels owned by OwnedCursor)
bool loadSmCursor(const char* smPath, const char* pltPath, int hotX, int hotY, OwnedCursor& out) {
    out.free();
    sm::Document d;
    sm::Palette pal;
    if (!sm::io::loadSM(smPath, d)) return false;
    if (!sm::io::loadPalette(pltPath, pal)) pal.ensureDefault();
    out.pixels.resize(static_cast<size_t>(d.width) * d.height);
    for (int y = 0; y < d.height; ++y) {
        for (int x = 0; x < d.width; ++x) {
            uint8_t idx = d.get(x, y);
            uint8_t r = 0, g = 0, b = 0, a = 0;
            if (idx > 0 && idx < pal.size)
                sm::argb1555_to_rgba8888(pal.color[idx], r, g, b, a);
            // SDL color cursor expects RGBA8888 in platform order; use ABGR on little-endian via masks
            out.pixels[y * d.width + x] =
                (uint32_t(a) << 24) | (uint32_t(r) << 16) | (uint32_t(g) << 8) | uint32_t(b);
        }
    }
    out.surface = SDL_CreateRGBSurfaceFrom(
        out.pixels.data(), d.width, d.height, 32, d.width * 4,
        0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000);
    if (!out.surface) return false;
    out.cursor = SDL_CreateColorCursor(out.surface, hotX, hotY);
    return out.cursor != nullptr;
}

struct App {
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    SDL_Texture* canvasTex = nullptr;
    SDL_Texture* sidebarTex = nullptr;
    int sidebarArtW = 64, sidebarArtH = 192;

    // Custom pixel icons for empty classic slots + overflow tools
    sm::icons::IconTex iconRedo, iconPng, iconLine, iconRect, iconEllipse;
    sm::icons::IconTex iconSelect, iconEye, iconHelp, iconTile;

    float uiScale = 1.0f; // scales classic 160×480 grid into available sidebar height

    sm::Document doc;
    sm::ToolState tools;

    float zoom = 8.0f;
    float panX = 0.0f;
    float panY = 0.0f;

    bool running = true;
    bool leftDown = false;
    bool middleDown = false;
    bool spaceDown = false;
    bool ctrl = false;
    bool shift = false;
    bool showGrid = true;
    bool showTileGrid = false;
    bool shapePreview = false;
    int mouseX = 0, mouseY = 0;
    int lastPanMX = 0, lastPanMY = 0;
    int canvasMX = 0, canvasMY = 0;
    bool hoverCanvas = false;
    int winW = 960, winH = 640;
    bool verbose = false;

    std::vector<ChromeBtn> buttons;

    OwnedCursor penCur, eraseCur, fillCur, sprayCur;
    SDL_Cursor* defaultCur = nullptr;

    void log(const char* msg) { if (verbose) std::printf("%s\n", msg); }

    bool init(int argc, char** argv) {
        std::srand(static_cast<unsigned>(std::time(nullptr)));
        for (int i = 1; i < argc; ++i) {
            if (!std::strcmp(argv[i], "--verbose") || !std::strcmp(argv[i], "-v"))
                verbose = true;
        }

        if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
            std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
            return false;
        }
        defaultCur = SDL_GetDefaultCursor();

        window = SDL_CreateWindow(
            "SpriteMage",
            SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
            winW, winH,
            SDL_WINDOW_RESIZABLE | SDL_WINDOW_SHOWN);
        if (!window) return false;

        renderer = SDL_CreateRenderer(window, -1,
            SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
        if (!renderer)
            renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
        if (!renderer) return false;
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

        // Classic chrome art
        if (!loadSmTexture(renderer, "assets/sidebar.sm", "assets/default.plt",
                           &sidebarTex, &sidebarArtW, &sidebarArtH)) {
            loadSmTexture(renderer, "sidebar.sm", "default.plt",
                          &sidebarTex, &sidebarArtW, &sidebarArtH);
        }

        // Pixel icons for empty slots (and optional overflow tools)
        iconRedo.tex = sm::icons::makeRedo(renderer);
        iconPng.tex = sm::icons::makePngExport(renderer);
        iconLine.tex = sm::icons::makeLine(renderer);
        iconRect.tex = sm::icons::makeRect(renderer);
        iconEllipse.tex = sm::icons::makeEllipse(renderer);
        iconSelect.tex = sm::icons::makeSelect(renderer);
        iconEye.tex = sm::icons::makeEyedropper(renderer);
        iconHelp.tex = sm::icons::makeHelp(renderer);
        iconTile.tex = sm::icons::makeTileGrid(renderer);

        // Tool cursors (hotspots match original)
        loadSmCursor("assets/pen.sm", "assets/cursor.plt", 0, 15, penCur);
        loadSmCursor("assets/erase.sm", "assets/cursor.plt", 6, 13, eraseCur);
        loadSmCursor("assets/fill.sm", "assets/cursor.plt", 2, 14, fillCur);
        loadSmCursor("assets/spray.sm", "assets/cursor.plt", 0, 3, sprayCur);
        // fallbacks without assets/ prefix
        if (!penCur.cursor) loadSmCursor("pen.sm", "cursor.plt", 0, 15, penCur);
        if (!eraseCur.cursor) loadSmCursor("erase.sm", "cursor.plt", 6, 13, eraseCur);
        if (!fillCur.cursor) loadSmCursor("fill.sm", "cursor.plt", 2, 14, fillCur);
        if (!sprayCur.cursor) loadSmCursor("spray.sm", "cursor.plt", 0, 3, sprayCur);

        // Document
        if (argc >= 2 && argv[1][0] != '-') {
            if (!sm::io::loadSM(argv[1], doc)) {
                if (!sm::io::loadPNG(argv[1], doc, true))
                    doc.create(64, 64);
            }
            if (argc >= 3 && argv[2][0] != '-')
                sm::io::loadPalette(argv[2], doc.palette);
            else if (doc.palette.size <= 1) {
                if (!sm::io::loadPalette("assets/default.plt", doc.palette) &&
                    !sm::io::loadPalette("default.plt", doc.palette))
                    doc.palette.ensureDefault();
            }
        } else {
            doc.create(64, 64);
            if (!sm::io::loadPalette("assets/default.plt", doc.palette) &&
                !sm::io::loadPalette("default.plt", doc.palette))
                doc.palette.ensureDefault();
        }

        rebuildCanvasTexture();
        centerView();
        buildButtons();
        applyToolCursor();
        updateTitle();
        return true;
    }

    void shutdown() {
        if (canvasTex) SDL_DestroyTexture(canvasTex);
        if (sidebarTex) SDL_DestroyTexture(sidebarTex);
        iconRedo.free(); iconPng.free(); iconLine.free(); iconRect.free();
        iconEllipse.free(); iconSelect.free(); iconEye.free(); iconHelp.free(); iconTile.free();
        penCur.free(); eraseCur.free(); fillCur.free(); sprayCur.free();
        if (renderer) SDL_DestroyRenderer(renderer);
        if (window) SDL_DestroyWindow(window);
        SDL_Quit();
    }

    void recomputeUiScale() {
        int avail = std::max(1, winH - kStatusH);
        // Fit classic 480px chrome; never scale up past 1 (letterbox below if taller)
        uiScale = std::min(1.0f, static_cast<float>(avail) / static_cast<float>(kClassicSidebarH));
    }

    int cellPx() const {
        return std::max(1, static_cast<int>(std::lround(kBtn * uiScale)));
    }

    int gridPixelH() const { return cellPx() * kGridRows; }

    SDL_Rect cellRect(int col, int row) const {
        const int cs = cellPx();
        return {col * cs, row * cs, cs, cs};
    }

    void buildButtons() {
        buttons.clear();
        recomputeUiScale();

        auto addTool = [&](int col, int row, sm::Tool t, const char* tip, IconId ic = IconId::None) {
            ChromeBtn b;
            b.col = col; b.row = row; b.inGrid = true;
            b.r = cellRect(col, row);
            b.action = ChromeAction::Tool;
            b.tool = t;
            b.icon = ic;
            b.tip = tip;
            buttons.push_back(b);
        };
        auto addAct = [&](int col, int row, ChromeAction a, const char* tip, IconId ic = IconId::None) {
            ChromeBtn b;
            b.col = col; b.row = row; b.inGrid = true;
            b.r = cellRect(col, row);
            b.action = a;
            b.icon = ic;
            b.tip = tip;
            buttons.push_back(b);
        };

        // Full classic 2×6 — every slot filled
        // Row 0–1: drawing tools (art already in sidebar.sm)
        addTool(0, 0, sm::Tool::Pen, "Pen (P)");
        addTool(1, 0, sm::Tool::Fill, "Fill (F)");
        addTool(0, 1, sm::Tool::Spray, "Spray (S)");
        addTool(1, 1, sm::Tool::Eraser, "Eraser (E)");
        // Row 2: weight + grid
        addAct(0, 2, ChromeAction::Weight, "Pixel-perfect (W)");
        addAct(1, 2, ChromeAction::ToggleGrid, "Toggle pixel grid (G)");
        // Row 3: undo + redo (redo glyph baked into sidebar.sm, mirror of undo)
        addAct(0, 3, ChromeAction::Undo, "Undo (Ctrl+Z)");
        addAct(1, 3, ChromeAction::Redo, "Redo (Ctrl+Y)");
        // Row 4: PNG export (glyph baked into sidebar.sm) + new
        addAct(0, 4, ChromeAction::ExportPng, "Export PNG (Ctrl+E)");
        addAct(1, 4, ChromeAction::New, "New (Ctrl+N)");
        // Row 5: save + open
        addAct(0, 5, ChromeAction::Save, "Save (Ctrl+S)");
        addAct(1, 5, ChromeAction::Open, "Open (Ctrl+O)");

        // Overflow shape tools only when window is taller than classic chrome
        int avail = winH - kStatusH;
        int gridH = gridPixelH();
        int room = avail - gridH;
        if (room >= 40) {
            const int iconS = std::min(36, std::max(28, room - 8));
            const int pad = 4;
            int y = gridH + pad;
            const struct { sm::Tool t; IconId ic; const char* tip; } extra[] = {
                {sm::Tool::Line, IconId::Line, "Line (L)"},
                {sm::Tool::Rect, IconId::Rect, "Rect (R)"},
                {sm::Tool::Ellipse, IconId::Ellipse, "Ellipse (O)"},
                {sm::Tool::Select, IconId::Select, "Select (M)"},
                {sm::Tool::Eyedropper, IconId::Eyedropper, "Eyedropper (I)"},
            };
            int n = 5;
            int totalW = n * iconS + (n - 1) * 2;
            int x = std::max(2, (kSidebarW - totalW) / 2);
            for (auto& e : extra) {
                ChromeBtn b;
                b.inGrid = false;
                b.col = b.row = -1;
                b.r = {x, y, iconS, iconS};
                b.action = ChromeAction::Tool;
                b.tool = e.t;
                b.icon = e.ic;
                b.tip = e.tip;
                buttons.push_back(b);
                x += iconS + 2;
            }
            // Second overflow row: help + tile grid if space
            if (room >= iconS + 48) {
                int y2 = y + iconS + 4;
                int bw = (kSidebarW - 12) / 2;
                ChromeBtn help;
                help.inGrid = false;
                help.r = {4, y2, bw, iconS};
                help.action = ChromeAction::Help;
                help.icon = IconId::Help;
                help.tip = "Help (H / F1)";
                buttons.push_back(help);
                ChromeBtn tile;
                tile.inGrid = false;
                tile.r = {8 + bw, y2, bw, iconS};
                tile.action = ChromeAction::ToggleTileGrid;
                tile.icon = IconId::TileGrid;
                tile.tip = "Tile grid 8x8 (T)";
                buttons.push_back(tile);
            }
        }
    }

    SDL_Texture* textureForIcon(IconId id) const {
        switch (id) {
        case IconId::Redo: return iconRedo.tex;
        case IconId::Png: return iconPng.tex;
        case IconId::Line: return iconLine.tex;
        case IconId::Rect: return iconRect.tex;
        case IconId::Ellipse: return iconEllipse.tex;
        case IconId::Select: return iconSelect.tex;
        case IconId::Eyedropper: return iconEye.tex;
        case IconId::Help: return iconHelp.tex;
        case IconId::TileGrid: return iconTile.tex;
        default: return nullptr;
        }
    }

    SDL_Rect contentRect() const {
        return {kSidebarW, 0, winW - kSidebarW, winH - kStatusH - kPaletteH};
    }
    SDL_Rect paletteRect() const {
        return {kSidebarW, winH - kStatusH - kPaletteH, winW - kSidebarW, kPaletteH};
    }
    SDL_Rect statusRect() const {
        return {0, winH - kStatusH, winW, kStatusH};
    }

    void centerView() {
        SDL_Rect c = contentRect();
        panX = (c.w - doc.width * zoom) * 0.5f;
        panY = (c.h - doc.height * zoom) * 0.5f;
    }

    void rebuildCanvasTexture() {
        if (canvasTex) { SDL_DestroyTexture(canvasTex); canvasTex = nullptr; }
        canvasTex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB1555,
            SDL_TEXTUREACCESS_STREAMING, doc.width, doc.height);
        SDL_SetTextureBlendMode(canvasTex, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(canvasTex, SDL_ScaleModeNearest);
        uploadCanvas();
    }

    void uploadCanvas() {
        if (!canvasTex) return;
        auto buf = doc.buildPixelBuffer();
        for (size_t i = 0; i < buf.size(); ++i)
            if (doc.pixels[i] == 0) buf[i] = 0;
        SDL_UpdateTexture(canvasTex, nullptr, buf.data(), doc.width * 2);
    }

    void updateTitle() {
        std::string t = "SpriteMage";
        if (!doc.path.empty()) {
            auto pos = doc.path.find_last_of("/\\");
            t += " — ";
            t += (pos == std::string::npos) ? doc.path : doc.path.substr(pos + 1);
        } else {
            t += " — Untitled";
        }
        if (doc.dirty) t += " *";
        SDL_SetWindowTitle(window, t.c_str());
    }

    void applyToolCursor() {
        SDL_Cursor* c = defaultCur;
        switch (tools.current) {
        case sm::Tool::Pen: c = penCur.cursor ? penCur.cursor : defaultCur; break;
        case sm::Tool::Eraser: c = eraseCur.cursor ? eraseCur.cursor : defaultCur; break;
        case sm::Tool::Fill: c = fillCur.cursor ? fillCur.cursor : defaultCur; break;
        case sm::Tool::Spray: c = sprayCur.cursor ? sprayCur.cursor : defaultCur; break;
        default: c = defaultCur; break;
        }
        if (c) SDL_SetCursor(c);
    }

    bool screenToCanvas(int mx, int my, int& cx, int& cy) const {
        SDL_Rect c = contentRect();
        if (mx < c.x || my < c.y || mx >= c.x + c.w || my >= c.y + c.h)
            return false;
        float lx = (mx - c.x - panX) / zoom;
        float ly = (my - c.y - panY) / zoom;
        cx = static_cast<int>(std::floor(lx));
        cy = static_cast<int>(std::floor(ly));
        return doc.inBounds(cx, cy);
    }

    bool screenToCanvasClamped(int mx, int my, int& cx, int& cy) const {
        SDL_Rect c = contentRect();
        float lx = (mx - c.x - panX) / zoom;
        float ly = (my - c.y - panY) / zoom;
        cx = static_cast<int>(std::floor(lx));
        cy = static_cast<int>(std::floor(ly));
        cx = std::max(0, std::min(cx, doc.width - 1));
        cy = std::max(0, std::min(cy, doc.height - 1));
        return true;
    }

    void zoomAt(int mx, int my, float factor) {
        SDL_Rect c = contentRect();
        float beforeX = (mx - c.x - panX) / zoom;
        float beforeY = (my - c.y - panY) / zoom;
        zoom = std::max(1.0f, std::min(zoom * factor, 64.0f));
        panX = (mx - c.x) - beforeX * zoom;
        panY = (my - c.y) - beforeY * zoom;
    }

    bool confirmLoseChanges() {
        if (!doc.dirty) return true;
        int r = tinyfd_messageBox("Unsaved changes",
            "You have unsaved changes. Discard them?",
            "yesno", "warning", 0);
        return r == 1;
    }

    void actionNew() {
        if (!confirmLoseChanges()) return;
        char* w = tinyfd_inputBox("New image",
            "Width in 8x8 tiles (1-128), like original SpriteMage:", "8");
        if (!w) return;
        char* h = tinyfd_inputBox("New image",
            "Height in 8x8 tiles (1-128):", "8");
        if (!h) return;
        int tw = std::atoi(w), th = std::atoi(h);
        if (tw < 1 || th < 1 || tw > 128 || th > 128) {
            tinyfd_messageBox("Invalid size", "Tiles must be 1-128.", "ok", "error", 1);
            return;
        }
        doc.createFromTiles(tw, th);
        tools.selection.clear();
        rebuildCanvasTexture();
        centerView();
        updateTitle();
    }

    void actionOpen() {
        if (!confirmLoseChanges()) return;
        const char* filters[] = {"*.sm", "*.png"};
        char* path = tinyfd_openFileDialog("Open", "", 2, filters, "SpriteMage / PNG", 0);
        if (!path) return;
        sm::Document nd;
        nd.palette = doc.palette;
        std::string p(path);
        bool ok = false;
        if (p.size() >= 4 && (p.substr(p.size() - 4) == ".png" || p.substr(p.size() - 4) == ".PNG"))
            ok = sm::io::loadPNG(p, nd, true);
        else
            ok = sm::io::loadSM(p, nd);
        if (!ok) {
            tinyfd_messageBox("Open failed", "Could not open file.", "ok", "error", 1);
            return;
        }
        if (nd.palette.size <= 1) nd.palette = doc.palette;
        doc = std::move(nd);
        if (doc.palette.size <= 1) doc.palette.ensureDefault();
        tools.selection.clear();
        rebuildCanvasTexture();
        centerView();
        updateTitle();
    }

    void actionSave(bool saveAs) {
        std::string path = doc.path;
        bool isSm = path.size() >= 3 &&
            (path.substr(path.size() - 3) == ".sm" || path.substr(path.size() - 3) == ".SM");
        if (saveAs || path.empty() || !isSm) {
            const char* filters[] = {"*.sm"};
            char* p = tinyfd_saveFileDialog("Save SpriteMage", "sprite.sm", 1, filters, "SpriteMage");
            if (!p) return;
            path = p;
        }
        int compress = tinyfd_messageBox("Compression", "Compress image (RLE)?", "yesno", "question", 0);
        if (!sm::io::saveSM(path, doc, compress == 1)) {
            tinyfd_messageBox("Save failed", "Could not save file.", "ok", "error", 1);
            return;
        }
        updateTitle();
    }

    void actionExportPNG() {
        const char* filters[] = {"*.png"};
        char* p = tinyfd_saveFileDialog("Export PNG", "sprite.png", 1, filters, "PNG");
        if (!p) return;
        if (!sm::io::savePNG(p, doc))
            tinyfd_messageBox("Export failed", "Could not write PNG.", "ok", "error", 1);
    }

    void actionExportBMP() {
        const char* filters[] = {"*.bmp"};
        char* p = tinyfd_saveFileDialog("Export BMP", "sprite.bmp", 1, filters, "BMP");
        if (!p) return;
        auto buf = doc.buildPixelBuffer();
        SDL_Surface* surf = SDL_CreateRGBSurfaceWithFormatFrom(
            buf.data(), doc.width, doc.height, 16, doc.width * 2, SDL_PIXELFORMAT_ARGB1555);
        if (!surf) return;
        SDL_SaveBMP(surf, p);
        SDL_FreeSurface(surf);
    }

    void showHelp() {
        const char* msg =
            "SpriteMage — Keybinds (classic + new)\n\n"
            "P Pen   E Eraser   F Fill   S Spray\n"
            "L Line   R Rect   O Ellipse   M Select   I Eyedropper\n"
            "W Pixel-perfect stroke   G Pixel grid   T Tile grid\n"
            "Right-click: sample color\n"
            "Middle-drag / Space-drag: pan\n"
            "Wheel: zoom toward cursor (brush size over sidebar)\n"
            "Ctrl+Z undo   Ctrl+Y / Ctrl+Shift+Z redo\n"
            "Ctrl+S save   Ctrl+Shift+S save as\n"
            "Ctrl+O open   Ctrl+N new (tile size, classic)\n"
            "Ctrl+E export PNG (also sidebar slot next to New)\n"
            "Ctrl+Y redo (sidebar slot next to Undo)\n"
            "Ctrl+B export BMP\n"
            "Ctrl+C/X/V copy/cut/paste   Delete clear selection\n"
            "Shift+H / Shift+V flip   Ctrl+R rotate 90\n"
            "[ ] brush size   0-9 palette   H / F1 help";
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "Help", msg, window);
    }

    void handleChrome(const ChromeBtn& b) {
        switch (b.action) {
        case ChromeAction::Tool:
            tools.current = b.tool;
            if (b.tool == sm::Tool::Eraser) tools.color = 0;
            else if (tools.color == 0 && b.tool != sm::Tool::Eyedropper) tools.color = 1;
            applyToolCursor();
            break;
        case ChromeAction::Weight:
            tools.pixelPerfect = !tools.pixelPerfect;
            break;
        case ChromeAction::Undo:
            if (doc.undo()) { uploadCanvas(); updateTitle(); }
            break;
        case ChromeAction::Redo:
            if (doc.redo()) { uploadCanvas(); updateTitle(); }
            break;
        case ChromeAction::New: actionNew(); break;
        case ChromeAction::Open: actionOpen(); break;
        case ChromeAction::Save: actionSave(false); break;
        case ChromeAction::ExportPng: actionExportPNG(); break;
        case ChromeAction::Help: showHelp(); break;
        case ChromeAction::ToggleGrid: showGrid = !showGrid; break;
        case ChromeAction::ToggleTileGrid: showTileGrid = !showTileGrid; break;
        case ChromeAction::ToggleShapeFill: tools.shapeFilled = !tools.shapeFilled; break;
        default: break;
        }
    }

    const ChromeBtn* hitButton(int mx, int my) const {
        for (auto& b : buttons) {
            if (mx >= b.r.x && mx < b.r.x + b.r.w && my >= b.r.y && my < b.r.y + b.r.h)
                return &b;
        }
        return nullptr;
    }

    void onMouseDown(const SDL_MouseButtonEvent& e) {
        mouseX = e.x; mouseY = e.y;

        if (e.button == SDL_BUTTON_LEFT && e.x < kSidebarW) {
            if (const ChromeBtn* b = hitButton(e.x, e.y)) {
                handleChrome(*b);
                return;
            }
            return;
        }

        // Palette strip
        SDL_Rect pr = paletteRect();
        if (e.button == SDL_BUTTON_LEFT && e.y >= pr.y && e.y < pr.y + pr.h && e.x >= pr.x) {
            int n = std::max(1, static_cast<int>(doc.palette.size));
            int slotW = std::max(8, pr.w / n);
            int idx = (e.x - pr.x) / slotW;
            if (idx >= 0 && idx < doc.palette.size) {
                tools.color = static_cast<uint8_t>(idx);
                if (idx == 0) tools.current = sm::Tool::Eraser;
                else if (tools.current == sm::Tool::Eraser) tools.current = sm::Tool::Pen;
                applyToolCursor();
            }
            return;
        }

        if (e.button == SDL_BUTTON_MIDDLE || (e.button == SDL_BUTTON_LEFT && spaceDown)) {
            middleDown = true;
            lastPanMX = e.x;
            lastPanMY = e.y;
            return;
        }

        int cx, cy;
        if (e.button == SDL_BUTTON_RIGHT) {
            if (screenToCanvas(e.x, e.y, cx, cy)) {
                tools.color = doc.get(cx, cy);
                if (tools.color == 0) tools.current = sm::Tool::Eraser;
                else if (tools.current == sm::Tool::Eraser) tools.current = sm::Tool::Pen;
                applyToolCursor();
            }
            return;
        }

        if (e.button != SDL_BUTTON_LEFT) return;
        leftDown = true;

        bool onCanvas = screenToCanvas(e.x, e.y, cx, cy);
        if (!onCanvas) {
            screenToCanvasClamped(e.x, e.y, cx, cy);
            SDL_Rect c = contentRect();
            float lx = (e.x - c.x - panX) / zoom;
            float ly = (e.y - c.y - panY) / zoom;
            if (lx < -1 || ly < -1 || lx > doc.width || ly > doc.height) {
                leftDown = false;
                return;
            }
        }

        tools.startX = tools.lastX = tools.lastPlotX = cx;
        tools.startY = tools.lastY = tools.lastPlotY = cy;
        tools.drawing = true;
        shapePreview = false;

        if (shift && (tools.current == sm::Tool::Rect || tools.current == sm::Tool::Ellipse))
            tools.shapeFilled = true;

        switch (tools.current) {
        case sm::Tool::Pen:
        case sm::Tool::Eraser:
        case sm::Tool::Spray:
            sm::applyToolPoint(doc, tools, cx, cy);
            uploadCanvas();
            break;
        case sm::Tool::Fill:
            sm::applyToolPoint(doc, tools, cx, cy);
            uploadCanvas();
            doc.commitStroke();
            updateTitle();
            tools.drawing = false;
            leftDown = false;
            break;
        case sm::Tool::Eyedropper:
            sm::applyToolPoint(doc, tools, cx, cy);
            if (tools.color != 0) tools.current = sm::Tool::Pen;
            applyToolCursor();
            tools.drawing = false;
            leftDown = false;
            break;
        case sm::Tool::Line:
        case sm::Tool::Rect:
        case sm::Tool::Ellipse:
        case sm::Tool::Select:
            shapePreview = true;
            break;
        default:
            break;
        }
    }

    void onMouseUp(const SDL_MouseButtonEvent& e) {
        if (e.button == SDL_BUTTON_MIDDLE) {
            middleDown = false;
            return;
        }
        if (e.button != SDL_BUTTON_LEFT) return;
        if (middleDown && spaceDown) middleDown = false;

        int cx, cy;
        screenToCanvasClamped(e.x, e.y, cx, cy);

        if (tools.drawing) {
            switch (tools.current) {
            case sm::Tool::Pen:
            case sm::Tool::Eraser:
            case sm::Tool::Spray:
                if (tools.pixelPerfect && tools.current == sm::Tool::Pen) {
                    auto plot = [&](int px, int py) {
                        sm::plotBrush(doc.pixels, doc.width, doc.height,
                            px - tools.size / 2, py - tools.size / 2,
                            tools.size, tools.paintColor(), tools.circularBrush);
                    };
                    sm::drawLine(tools.lastPlotX, tools.lastPlotY, tools.lastX, tools.lastY, plot);
                    uploadCanvas();
                }
                doc.commitStroke();
                updateTitle();
                break;
            case sm::Tool::Line:
            case sm::Tool::Rect:
            case sm::Tool::Ellipse:
                sm::commitShape(doc, tools, cx, cy);
                uploadCanvas();
                doc.commitStroke();
                updateTitle();
                break;
            case sm::Tool::Select:
                sm::commitShape(doc, tools, cx, cy);
                break;
            default:
                break;
            }
        }
        tools.drawing = false;
        shapePreview = false;
        leftDown = false;
    }

    void onMouseMove(const SDL_MouseMotionEvent& e) {
        mouseX = e.x; mouseY = e.y;
        int cx, cy;
        hoverCanvas = screenToCanvas(e.x, e.y, cx, cy);
        if (hoverCanvas) { canvasMX = cx; canvasMY = cy; }

        // Cursor: default over sidebar, tool cursor on canvas
        if (e.x < kSidebarW) {
            if (defaultCur) SDL_SetCursor(defaultCur);
        } else {
            applyToolCursor();
        }

        if (middleDown) {
            panX += (e.x - lastPanMX);
            panY += (e.y - lastPanMY);
            lastPanMX = e.x;
            lastPanMY = e.y;
            return;
        }

        if (!leftDown || !tools.drawing) return;
        screenToCanvasClamped(e.x, e.y, cx, cy);

        if (tools.current == sm::Tool::Pen || tools.current == sm::Tool::Eraser ||
            tools.current == sm::Tool::Spray) {
            sm::strokeTo(doc, tools, cx, cy);
            uploadCanvas();
        } else if (shapePreview) {
            tools.lastX = cx;
            tools.lastY = cy;
        }
    }

    void onWheel(const SDL_MouseWheelEvent& e) {
        if (mouseX < kSidebarW) {
            if (e.y > 0) tools.size = std::min(64, tools.size + 1);
            else tools.size = std::max(1, tools.size - 1);
            return;
        }
        float factor = (e.y > 0) ? 1.25f : 0.8f;
        zoomAt(mouseX, mouseY, factor);
    }

    void onKeyDown(const SDL_KeyboardEvent& e) {
        SDL_Keycode k = e.keysym.sym;
        if (k == SDLK_LCTRL || k == SDLK_RCTRL) ctrl = true;
        if (k == SDLK_LSHIFT || k == SDLK_RSHIFT) shift = true;
        if (k == SDLK_SPACE) spaceDown = true;

        if (ctrl) {
            switch (k) {
            case SDLK_z:
                if (shift) { if (doc.redo()) { uploadCanvas(); updateTitle(); } }
                else { if (doc.undo()) { uploadCanvas(); updateTitle(); } }
                return;
            case SDLK_y:
                if (doc.redo()) { uploadCanvas(); updateTitle(); }
                return;
            case SDLK_s: actionSave(shift); return;
            case SDLK_o: actionOpen(); return;
            case SDLK_n: actionNew(); return;
            case SDLK_e: actionExportPNG(); return;
            case SDLK_b: actionExportBMP(); return;
            case SDLK_c: sm::copySelection(doc, tools); return;
            case SDLK_x:
                sm::cutSelection(doc, tools);
                uploadCanvas(); updateTitle();
                return;
            case SDLK_v: {
                int cx = hoverCanvas ? canvasMX : 0;
                int cy = hoverCanvas ? canvasMY : 0;
                sm::pasteClipboard(doc, tools, cx, cy);
                uploadCanvas(); updateTitle();
                return;
            }
            case SDLK_r:
                sm::rotateSelection(doc, tools);
                uploadCanvas(); updateTitle();
                return;
            default: break;
            }
        }

        switch (k) {
        case SDLK_p:
            tools.current = sm::Tool::Pen;
            if (tools.color == 0) tools.color = 1;
            applyToolCursor();
            break;
        case SDLK_e:
            tools.current = sm::Tool::Eraser;
            tools.color = 0;
            applyToolCursor();
            break;
        case SDLK_f:
            tools.current = sm::Tool::Fill;
            if (tools.color == 0) tools.color = 1;
            applyToolCursor();
            break;
        case SDLK_s:
            if (!ctrl) {
                tools.current = sm::Tool::Spray;
                if (tools.color == 0) tools.color = 1;
                applyToolCursor();
            }
            break;
        case SDLK_l: tools.current = sm::Tool::Line; applyToolCursor(); break;
        case SDLK_r: if (!ctrl) { tools.current = sm::Tool::Rect; applyToolCursor(); } break;
        case SDLK_o: if (!ctrl) { tools.current = sm::Tool::Ellipse; applyToolCursor(); } break;
        case SDLK_m: tools.current = sm::Tool::Select; applyToolCursor(); break;
        case SDLK_i: tools.current = sm::Tool::Eyedropper; applyToolCursor(); break;
        case SDLK_g: showGrid = !showGrid; break;
        case SDLK_t: showTileGrid = !showTileGrid; break;
        case SDLK_w: tools.pixelPerfect = !tools.pixelPerfect; break;
        case SDLK_h:
            if (shift) {
                sm::flipSelectionH(doc, tools);
                uploadCanvas(); updateTitle();
            } else {
                showHelp();
            }
            break;
        case SDLK_v:
            if (!ctrl && shift) {
                sm::flipSelectionV(doc, tools);
                uploadCanvas(); updateTitle();
            }
            break;
        case SDLK_DELETE:
        case SDLK_BACKSPACE:
            sm::deleteSelection(doc, tools);
            uploadCanvas(); updateTitle();
            break;
        case SDLK_ESCAPE:
            tools.selection.clear();
            break;
        case SDLK_LEFTBRACKET:
            tools.size = std::max(1, tools.size - 1);
            break;
        case SDLK_RIGHTBRACKET:
            tools.size = std::min(64, tools.size + 1);
            break;
        case SDLK_EQUALS:
        case SDLK_PLUS:
            if (ctrl) zoomAt(winW / 2, winH / 2, 1.25f);
            break;
        case SDLK_MINUS:
            if (ctrl) zoomAt(winW / 2, winH / 2, 0.8f);
            break;
        case SDLK_F1:
        case SDLK_SLASH:
            showHelp();
            break;
        case SDLK_0: case SDLK_1: case SDLK_2: case SDLK_3: case SDLK_4:
        case SDLK_5: case SDLK_6: case SDLK_7: case SDLK_8: case SDLK_9: {
            int idx = (k == SDLK_0) ? 0 : (k - SDLK_0);
            if (idx < doc.palette.size) {
                tools.color = static_cast<uint8_t>(idx);
                if (idx == 0) tools.current = sm::Tool::Eraser;
                else if (tools.current == sm::Tool::Eraser) tools.current = sm::Tool::Pen;
                applyToolCursor();
            }
            break;
        }
        default:
            break;
        }
    }

    void onKeyUp(const SDL_KeyboardEvent& e) {
        SDL_Keycode k = e.keysym.sym;
        if (k == SDLK_LCTRL || k == SDLK_RCTRL) ctrl = false;
        if (k == SDLK_LSHIFT || k == SDLK_RSHIFT) shift = false;
        if (k == SDLK_SPACE) spaceDown = false;
    }

    void drawIconInRect(IconId id, const SDL_Rect& cell, int insetPct = 18) {
        SDL_Texture* t = textureForIcon(id);
        if (!t || cell.w < 8 || cell.h < 8) return;
        int inset = std::max(2, (cell.w * insetPct) / 100);
        SDL_Rect dst{cell.x + inset, cell.y + inset, cell.w - inset * 2, cell.h - inset * 2};
        // Keep square glyph centered
        int side = std::min(dst.w, dst.h);
        dst.x = cell.x + (cell.w - side) / 2;
        dst.y = cell.y + (cell.h - side) / 2;
        dst.w = dst.h = side;
        SDL_RenderCopy(renderer, t, nullptr, &dst);
    }

    void drawSidebar() {
        recomputeUiScale();

        // Classic black chrome
        SDL_Rect side{0, 0, kSidebarW, winH - kStatusH};
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderFillRect(renderer, &side);

        // Original sidebar art scaled uniformly with the grid
        const int gridH = gridPixelH();
        if (sidebarTex) {
            SDL_Rect dst{0, 0, kSidebarW, gridH};
            SDL_RenderCopy(renderer, sidebarTex, nullptr, &dst);
        }

        // Active highlights + stamp custom icons into empty slots / overflow
        for (auto& b : buttons) {
            bool active = false;
            if (b.action == ChromeAction::Tool && tools.current == b.tool) active = true;
            if (b.action == ChromeAction::Weight && tools.pixelPerfect) active = true;
            if (b.action == ChromeAction::ToggleGrid && showGrid) active = true;
            if (b.action == ChromeAction::ToggleTileGrid && showTileGrid) active = true;

            // Overflow buttons need a bezel (not part of sidebar.sm)
            if (!b.inGrid) {
                SDL_SetRenderDrawColor(renderer, active ? 48 : 20, active ? 44 : 20, active ? 16 : 20, 255);
                SDL_RenderFillRect(renderer, &b.r);
                SDL_SetRenderDrawColor(renderer, active ? 255 : 70, active ? 210 : 70, active ? 40 : 70, 255);
                SDL_RenderDrawRect(renderer, &b.r);
            }

            if (b.icon != IconId::None)
                drawIconInRect(b.icon, b.r, b.inGrid ? 20 : 12);

            if (active) {
                SDL_SetRenderDrawColor(renderer, 255, 220, 40, b.inGrid ? 70 : 100);
                SDL_RenderFillRect(renderer, &b.r);
                // re-draw icon above dim fill for readability
                if (b.icon != IconId::None)
                    drawIconInRect(b.icon, b.r, b.inGrid ? 20 : 12);
                SDL_SetRenderDrawColor(renderer, 255, 220, 40, 230);
                SDL_RenderDrawRect(renderer, &b.r);
            }
        }

        // Weight indicator pip on classic W cell
        if (tools.pixelPerfect) {
            SDL_Rect cell = cellRect(0, 2);
            SDL_Rect pip{cell.x + 4, cell.y + 4, std::max(6, cell.w / 8), std::max(6, cell.h / 8)};
            SDL_SetRenderDrawColor(renderer, 80, 200, 120, 255);
            SDL_RenderFillRect(renderer, &pip);
        }
    }

    void drawCanvas() {
        SDL_Rect c = contentRect();
        SDL_RenderSetClipRect(renderer, &c);

        // Original dark canvas backdrop
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderFillRect(renderer, &c);

        SDL_Rect dst{
            c.x + static_cast<int>(panX),
            c.y + static_cast<int>(panY),
            static_cast<int>(doc.width * zoom),
            static_cast<int>(doc.height * zoom)
        };

        // Checkerboard transparency (classic improvement over solid gray)
        for (int y = 0; y < doc.height; ++y) {
            for (int x = 0; x < doc.width; ++x) {
                SDL_Rect cell{
                    dst.x + static_cast<int>(x * zoom),
                    dst.y + static_cast<int>(y * zoom),
                    static_cast<int>(std::ceil(zoom)),
                    static_cast<int>(std::ceil(zoom))
                };
                bool dark = ((x + y) & 1) != 0;
                if (dark) SDL_SetRenderDrawColor(renderer, 0xEE, 0xEE, 0xEE, 255);
                else SDL_SetRenderDrawColor(renderer, 0xCC, 0xCC, 0xCC, 255);
                SDL_RenderFillRect(renderer, &cell);
            }
        }

        if (canvasTex)
            SDL_RenderCopy(renderer, canvasTex, nullptr, &dst);

        if (showGrid && zoom >= 4.0f) {
            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 40);
            for (int x = 0; x <= doc.width; ++x) {
                int px = dst.x + static_cast<int>(x * zoom);
                SDL_RenderDrawLine(renderer, px, dst.y, px, dst.y + dst.h);
            }
            for (int y = 0; y <= doc.height; ++y) {
                int py = dst.y + static_cast<int>(y * zoom);
                SDL_RenderDrawLine(renderer, dst.x, py, dst.x + dst.w, py);
            }
        }
        if (showTileGrid) {
            SDL_SetRenderDrawColor(renderer, 40, 80, 160, 90);
            for (int x = 0; x <= doc.width; x += 8) {
                int px = dst.x + static_cast<int>(x * zoom);
                SDL_RenderDrawLine(renderer, px, dst.y, px, dst.y + dst.h);
            }
            for (int y = 0; y <= doc.height; y += 8) {
                int py = dst.y + static_cast<int>(y * zoom);
                SDL_RenderDrawLine(renderer, dst.x, py, dst.x + dst.w, py);
            }
        }

        if (tools.selection.active) {
            auto& s = tools.selection;
            SDL_Rect sr{
                dst.x + static_cast<int>(s.x0 * zoom),
                dst.y + static_cast<int>(s.y0 * zoom),
                static_cast<int>((s.x1 - s.x0 + 1) * zoom),
                static_cast<int>((s.y1 - s.y0 + 1) * zoom)
            };
            SDL_SetRenderDrawColor(renderer, 255, 220, 40, 200);
            SDL_RenderDrawRect(renderer, &sr);
            SDL_SetRenderDrawColor(renderer, 255, 220, 40, 40);
            SDL_RenderFillRect(renderer, &sr);
        }

        if (shapePreview && tools.drawing) {
            int x0 = tools.startX, y0 = tools.startY, x1 = tools.lastX, y1 = tools.lastY;
            SDL_SetRenderDrawColor(renderer, 255, 255, 255, 180);
            auto toS = [&](int cx, int cy) {
                return SDL_Point{
                    dst.x + static_cast<int>((cx + 0.5f) * zoom),
                    dst.y + static_cast<int>((cy + 0.5f) * zoom)
                };
            };
            if (tools.current == sm::Tool::Line) {
                auto a = toS(x0, y0), b = toS(x1, y1);
                SDL_RenderDrawLine(renderer, a.x, a.y, b.x, b.y);
            } else if (tools.current == sm::Tool::Rect || tools.current == sm::Tool::Select ||
                       tools.current == sm::Tool::Ellipse) {
                int ax = std::min(x0, x1), ay = std::min(y0, y1);
                int bx = std::max(x0, x1), by = std::max(y0, y1);
                SDL_Rect r{
                    dst.x + static_cast<int>(ax * zoom),
                    dst.y + static_cast<int>(ay * zoom),
                    static_cast<int>((bx - ax + 1) * zoom),
                    static_cast<int>((by - ay + 1) * zoom)
                };
                SDL_RenderDrawRect(renderer, &r);
            }
        }

        // Brush ghost — original used a 1px color cursor; we outline brush bounds
        if (hoverCanvas && (tools.current == sm::Tool::Pen || tools.current == sm::Tool::Eraser ||
                            tools.current == sm::Tool::Spray)) {
            int s = tools.size;
            SDL_Rect br{
                dst.x + static_cast<int>((canvasMX - s / 2) * zoom),
                dst.y + static_cast<int>((canvasMY - s / 2) * zoom),
                static_cast<int>(s * zoom),
                static_cast<int>(s * zoom)
            };
            uint8_t r, g, b, a;
            uint16_t col = (tools.color < doc.palette.size) ? doc.palette.color[tools.color] : 0xFFFF;
            sm::argb1555_to_rgba8888(col, r, g, b, a);
            SDL_SetRenderDrawColor(renderer, r, g, b, 200);
            SDL_RenderDrawRect(renderer, &br);
        }

        SDL_RenderSetClipRect(renderer, nullptr);
    }

    void drawPalette() {
        SDL_Rect pr = paletteRect();
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderFillRect(renderer, &pr);
        SDL_SetRenderDrawColor(renderer, 40, 40, 40, 255);
        SDL_RenderDrawLine(renderer, pr.x, pr.y, pr.x + pr.w, pr.y);

        int n = std::max(1, static_cast<int>(doc.palette.size));
        int slotW = std::max(8, pr.w / n);
        for (int i = 0; i < doc.palette.size; ++i) {
            SDL_Rect slot{pr.x + i * slotW + 2, pr.y + 4, slotW - 4, pr.h - 8};
            if (i == 0) {
                SDL_SetRenderDrawColor(renderer, 0xEE, 0xEE, 0xEE, 255);
                SDL_RenderFillRect(renderer, &slot);
                SDL_SetRenderDrawColor(renderer, 0x99, 0x99, 0x99, 255);
                SDL_RenderDrawLine(renderer, slot.x, slot.y, slot.x + slot.w, slot.y + slot.h);
            } else {
                uint8_t r, g, b, a;
                sm::argb1555_to_rgba8888(doc.palette.color[i], r, g, b, a);
                SDL_SetRenderDrawColor(renderer, r, g, b, 255);
                SDL_RenderFillRect(renderer, &slot);
            }
            if (i == tools.color) {
                SDL_SetRenderDrawColor(renderer, 255, 220, 40, 255);
                SDL_RenderDrawRect(renderer, &slot);
                SDL_Rect outer{slot.x - 1, slot.y - 1, slot.w + 2, slot.h + 2};
                SDL_RenderDrawRect(renderer, &outer);
            }
        }
    }

    void drawStatus() {
        SDL_Rect sr = statusRect();
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderFillRect(renderer, &sr);
        SDL_SetRenderDrawColor(renderer, 60, 60, 60, 255);
        SDL_RenderDrawLine(renderer, 0, sr.y, winW, sr.y);

        // Color swatch
        uint8_t r, g, b, a;
        uint16_t col = (tools.color < doc.palette.size) ? doc.palette.color[tools.color] : 0;
        sm::argb1555_to_rgba8888(col, r, g, b, a);
        SDL_Rect sw{6, sr.y + 3, 16, 16};
        if (tools.color == 0) {
            SDL_SetRenderDrawColor(renderer, 0xEE, 0xEE, 0xEE, 255);
            SDL_RenderFillRect(renderer, &sw);
        } else {
            SDL_SetRenderDrawColor(renderer, r, g, b, 255);
            SDL_RenderFillRect(renderer, &sw);
        }
        SDL_SetRenderDrawColor(renderer, 200, 200, 200, 255);
        SDL_RenderDrawRect(renderer, &sw);

        char buf[192];
        std::snprintf(buf, sizeof(buf),
            "%s  %dx%d  XY %d,%d  C%d  BR%d  Z%.0f%%%s%s%s%s",
            sm::toolName(tools.current),
            doc.width, doc.height,
            hoverCanvas ? canvasMX : -1, hoverCanvas ? canvasMY : -1,
            tools.color, tools.size, zoom * 100.0f,
            tools.pixelPerfect ? "  PP" : "",
            showGrid ? "  G" : "",
            showTileGrid ? "  T8" : "",
            doc.dirty ? "  *" : "");
        SDL_SetRenderDrawColor(renderer, 220, 220, 220, 255);
        sm::drawText(renderer, 28, sr.y + 7, buf, 1);
    }

    void render() {
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);
        drawSidebar();
        drawCanvas();
        drawPalette();
        drawStatus();
        SDL_RenderPresent(renderer);
    }

    void run() {
        SDL_Event e;
        while (running) {
            while (SDL_PollEvent(&e)) {
                switch (e.type) {
                case SDL_QUIT:
                    if (confirmLoseChanges()) running = false;
                    break;
                case SDL_WINDOWEVENT:
                    if (e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED ||
                        e.window.event == SDL_WINDOWEVENT_RESIZED) {
                        winW = e.window.data1;
                        winH = e.window.data2;
                        buildButtons();
                    }
                    break;
                case SDL_MOUSEBUTTONDOWN:
                    onMouseDown(e.button);
                    break;
                case SDL_MOUSEBUTTONUP:
                    onMouseUp(e.button);
                    break;
                case SDL_MOUSEMOTION:
                    onMouseMove(e.motion);
                    break;
                case SDL_MOUSEWHEEL:
                    onWheel(e.wheel);
                    break;
                case SDL_KEYDOWN:
                    onKeyDown(e.key);
                    break;
                case SDL_KEYUP:
                    onKeyUp(e.key);
                    break;
                default:
                    break;
                }
            }
            render();
        }
    }
};

} // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
    char path[MAX_PATH];
    if (GetModuleFileNameA(nullptr, path, MAX_PATH)) {
        std::string p(path);
        auto pos = p.find_last_of("/\\");
        if (pos != std::string::npos) {
            p.resize(pos);
            SetCurrentDirectoryA(p.c_str());
        }
    }
#endif
    App app;
    if (!app.init(argc, argv)) {
        std::fprintf(stderr, "Failed to initialize SpriteMage.\n");
        return 1;
    }
    app.run();
    app.shutdown();
    return 0;
}
