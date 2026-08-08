// SpriteMage Overhaul — modular SNES-style pixel editor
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

#ifdef _WIN32
#include <windows.h>
#endif

namespace {

// Layout constants (window pixels)
constexpr int kSidebarW = 168;
constexpr int kStatusH = 28;
constexpr int kPaletteH = 56;
constexpr int kBtn = 40;
constexpr int kBtnPad = 4;

struct App {
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    SDL_Texture* canvasTex = nullptr;
    SDL_Texture* checkerTex = nullptr;

    sm::Document doc;
    sm::ToolState tools;

    // View transform (canvas pixels → content area)
    float zoom = 8.0f;
    float panX = 0.0f; // offset of canvas top-left in content area
    float panY = 0.0f;

    bool running = true;
    bool leftDown = false;
    bool middleDown = false;
    bool spaceDown = false;
    bool ctrl = false;
    bool shift = false;
    bool alt = false;
    bool showGrid = true;
    bool showTileGrid = true;
    bool shapePreview = false;
    int mouseX = 0, mouseY = 0;
    int lastPanMX = 0, lastPanMY = 0;
    int canvasMX = 0, canvasMY = 0; // last canvas coords
    bool hoverCanvas = false;

    int winW = 1024, winH = 720;
    bool verbose = false;

    // UI button hit rects
    struct Btn { SDL_Rect r; sm::Tool tool; const char* label; bool isToggle; int toggleId; };
    std::vector<Btn> toolButtons;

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

        // Checker texture 2x2
        checkerTex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888,
            SDL_TEXTUREACCESS_STATIC, 2, 2);
        uint32_t checks[4] = {
            0xFF2A2A2A, 0xFF3A3A3A,
            0xFF3A3A3A, 0xFF2A2A2A
        };
        SDL_UpdateTexture(checkerTex, nullptr, checks, 2 * 4);
        SDL_SetTextureScaleMode(checkerTex, SDL_ScaleModeNearest);

        // Document
        if (argc >= 2 && argv[1][0] != '-') {
            if (!sm::io::loadSM(argv[1], doc)) {
                if (!sm::io::loadPNG(argv[1], doc, true)) {
                    doc.create(64, 64);
                }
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
        buildToolButtons();
        updateTitle();
        return true;
    }

    void shutdown() {
        if (canvasTex) SDL_DestroyTexture(canvasTex);
        if (checkerTex) SDL_DestroyTexture(checkerTex);
        if (renderer) SDL_DestroyRenderer(renderer);
        if (window) SDL_DestroyWindow(window);
        SDL_Quit();
    }

    void buildToolButtons() {
        toolButtons.clear();
        const struct { sm::Tool t; const char* l; } items[] = {
            {sm::Tool::Pen, "Pen"},
            {sm::Tool::Eraser, "Eraser"},
            {sm::Tool::Fill, "Fill"},
            {sm::Tool::Spray, "Spray"},
            {sm::Tool::Line, "Line"},
            {sm::Tool::Rect, "Rect"},
            {sm::Tool::Ellipse, "Ellipse"},
            {sm::Tool::Select, "Select"},
            {sm::Tool::Eyedropper, "Pick"},
        };
        int y = 8;
        for (auto& it : items) {
            Btn b;
            b.r = {8, y, kSidebarW - 16, kBtn};
            b.tool = it.t;
            b.label = it.l;
            b.isToggle = false;
            b.toggleId = 0;
            toolButtons.push_back(b);
            y += kBtn + kBtnPad;
        }
        // toggles
        Btn g;
        g.r = {8, y, kSidebarW - 16, 28};
        g.tool = sm::Tool::Pen;
        g.label = "Grid";
        g.isToggle = true;
        g.toggleId = 1;
        toolButtons.push_back(g);
        y += 32;
        Btn pp;
        pp.r = {8, y, kSidebarW - 16, 28};
        pp.tool = sm::Tool::Pen;
        pp.label = "PixelPerfect";
        pp.isToggle = true;
        pp.toggleId = 2;
        toolButtons.push_back(pp);
        y += 32;
        Btn fill;
        fill.r = {8, y, kSidebarW - 16, 28};
        fill.tool = sm::Tool::Pen;
        fill.label = "ShapeFill";
        fill.isToggle = true;
        fill.toggleId = 3;
        toolButtons.push_back(fill);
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
        if (canvasTex) {
            SDL_DestroyTexture(canvasTex);
            canvasTex = nullptr;
        }
        canvasTex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB1555,
            SDL_TEXTUREACCESS_STREAMING, doc.width, doc.height);
        SDL_SetTextureBlendMode(canvasTex, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(canvasTex, SDL_ScaleModeNearest);
        uploadCanvas();
    }

    void uploadCanvas() {
        if (!canvasTex) return;
        auto buf = doc.buildPixelBuffer();
        // Clear alpha bit for index 0 so blend works as transparent
        for (size_t i = 0; i < buf.size(); ++i) {
            if (doc.pixels[i] == 0) buf[i] = 0;
        }
        SDL_UpdateTexture(canvasTex, nullptr, buf.data(), doc.width * 2);
    }

    void updateTitle() {
        std::string t = "SpriteMage";
        if (!doc.path.empty()) {
            // basename
            auto pos = doc.path.find_last_of("/\\");
            t += " — ";
            t += (pos == std::string::npos) ? doc.path : doc.path.substr(pos + 1);
        } else {
            t += " — Untitled";
        }
        if (doc.dirty) t += " *";
        SDL_SetWindowTitle(window, t.c_str());
    }

    // Map window mouse to canvas pixel. Returns false if outside canvas.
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
        char* w = tinyfd_inputBox("New image", "Width in pixels (8-1024):", "64");
        if (!w) return;
        char* h = tinyfd_inputBox("New image", "Height in pixels (8-1024):", "64");
        if (!h) return;
        int iw = std::atoi(w), ih = std::atoi(h);
        if (iw < 1 || ih < 1) return;
        doc.create(iw, ih);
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
        if (saveAs || path.empty() || path.size() < 4 ||
            (path.substr(path.size() - 3) != ".sm" && path.substr(path.size() - 3) != ".SM")) {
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

    void actionSavePalette() {
        const char* filters[] = {"*.plt"};
        char* p = tinyfd_saveFileDialog("Save Palette", "palette.plt", 1, filters, "Palette");
        if (!p) return;
        sm::io::savePalette(p, doc.palette);
    }

    void actionOpenPalette() {
        const char* filters[] = {"*.plt", "*.hex"};
        char* p = tinyfd_openFileDialog("Open Palette", "", 2, filters, "Palette", 0);
        if (!p) return;
        std::string path(p);
        sm::Palette pal;
        bool ok = false;
        if (path.size() >= 4 && (path.substr(path.size() - 4) == ".hex" || path.substr(path.size() - 4) == ".HEX"))
            ok = sm::io::loadHexPalette(path, pal);
        else
            ok = sm::io::loadPalette(path, pal);
        if (!ok) {
            tinyfd_messageBox("Open failed", "Could not load palette.", "ok", "error", 1);
            return;
        }
        doc.palette = pal;
        uploadCanvas();
        doc.dirty = true;
        updateTitle();
    }

    void showHelp() {
        const char* msg =
            "SpriteMage Overhaul — Keybinds\n\n"
            "P Pen   E Eraser   F Fill   S Spray\n"
            "L Line   R Rect   O Ellipse   M Select   I Eyedropper\n"
            "Right-click: sample color\n"
            "Middle-drag / Space-drag: pan\n"
            "Wheel: zoom toward cursor\n"
            "Ctrl+Z undo   Ctrl+Y / Ctrl+Shift+Z redo\n"
            "Ctrl+S save   Ctrl+Shift+S save as\n"
            "Ctrl+O open   Ctrl+N new\n"
            "Ctrl+E export PNG   Ctrl+B export BMP\n"
            "Ctrl+C/X/V copy/cut/paste selection\n"
            "Delete: clear selection\n"
            "H/V: flip horizontal/vertical\n"
            "Ctrl+R: rotate 90 CW\n"
            "[ ] brush size   G grid   W pixel-perfect\n"
            "1-9 / 0: palette colors   Shift+click shape: filled\n"
            "H or F1: this help";
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "Help", msg, window);
    }

    void handleToolButton(const Btn& b) {
        if (b.isToggle) {
            if (b.toggleId == 1) showGrid = !showGrid;
            if (b.toggleId == 2) tools.pixelPerfect = !tools.pixelPerfect;
            if (b.toggleId == 3) tools.shapeFilled = !tools.shapeFilled;
            return;
        }
        tools.current = b.tool;
        if (b.tool == sm::Tool::Eraser) tools.color = 0;
        else if (tools.color == 0 && b.tool != sm::Tool::Eyedropper) tools.color = 1;
    }

    void onMouseDown(const SDL_MouseButtonEvent& e) {
        mouseX = e.x; mouseY = e.y;

        // Sidebar buttons
        if (e.button == SDL_BUTTON_LEFT && e.x < kSidebarW) {
            for (auto& b : toolButtons) {
                if (e.x >= b.r.x && e.x < b.r.x + b.r.w && e.y >= b.r.y && e.y < b.r.y + b.r.h) {
                    handleToolButton(b);
                    return;
                }
            }
            // File buttons area bottom of sidebar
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
            }
            return;
        }

        if (e.button != SDL_BUTTON_LEFT) return;
        leftDown = true;

        if (!screenToCanvas(e.x, e.y, cx, cy) &&
            tools.current != sm::Tool::Select &&
            tools.current != sm::Tool::Line &&
            tools.current != sm::Tool::Rect &&
            tools.current != sm::Tool::Ellipse) {
            // allow shapes to start slightly outside
            if (!screenToCanvasClamped(e.x, e.y, cx, cy)) return;
            SDL_Rect c = contentRect();
            float lx = (e.x - c.x - panX) / zoom;
            float ly = (e.y - c.y - panY) / zoom;
            if (lx < -1 || ly < -1 || lx > doc.width || ly > doc.height) {
                leftDown = false;
                return;
            }
        } else if (!screenToCanvas(e.x, e.y, cx, cy)) {
            screenToCanvasClamped(e.x, e.y, cx, cy);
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

        if (middleDown && spaceDown) {
            middleDown = false;
        }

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
            // preview handled in render
            tools.lastX = cx;
            tools.lastY = cy;
        }
    }

    void onWheel(const SDL_MouseWheelEvent& e) {
        if (mouseX < kSidebarW) {
            // brush size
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
        if (k == SDLK_LALT || k == SDLK_RALT) alt = true;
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
            case SDLK_s:
                actionSave(shift);
                return;
            case SDLK_o:
                actionOpen();
                return;
            case SDLK_n:
                actionNew();
                return;
            case SDLK_e:
                actionExportPNG();
                return;
            case SDLK_b:
                actionExportBMP();
                return;
            case SDLK_c:
                sm::copySelection(doc, tools);
                return;
            case SDLK_x:
                sm::cutSelection(doc, tools);
                uploadCanvas();
                updateTitle();
                return;
            case SDLK_v: {
                int cx = hoverCanvas ? canvasMX : 0;
                int cy = hoverCanvas ? canvasMY : 0;
                sm::pasteClipboard(doc, tools, cx, cy);
                uploadCanvas();
                updateTitle();
                return;
            }
            case SDLK_r:
                sm::rotateSelection(doc, tools);
                uploadCanvas();
                updateTitle();
                return;
            default:
                break;
            }
        }

        switch (k) {
        case SDLK_p: tools.current = sm::Tool::Pen; if (tools.color == 0) tools.color = 1; break;
        case SDLK_e: tools.current = sm::Tool::Eraser; tools.color = 0; break;
        case SDLK_f: tools.current = sm::Tool::Fill; if (tools.color == 0) tools.color = 1; break;
        case SDLK_s: if (!ctrl) { tools.current = sm::Tool::Spray; if (tools.color == 0) tools.color = 1; } break;
        case SDLK_l: tools.current = sm::Tool::Line; break;
        case SDLK_r: if (!ctrl) tools.current = sm::Tool::Rect; break;
        case SDLK_o: if (!ctrl) tools.current = sm::Tool::Ellipse; break;
        case SDLK_m: tools.current = sm::Tool::Select; break;
        case SDLK_i: tools.current = sm::Tool::Eyedropper; break;
        case SDLK_g: showGrid = !showGrid; break;
        case SDLK_t: showTileGrid = !showTileGrid; break;
        case SDLK_w: tools.pixelPerfect = !tools.pixelPerfect; break;
        case SDLK_h: if (!ctrl) sm::flipSelectionH(doc, tools); uploadCanvas(); updateTitle(); break;
        case SDLK_v: if (!ctrl) { sm::flipSelectionV(doc, tools); uploadCanvas(); updateTitle(); } break;
        case SDLK_DELETE:
        case SDLK_BACKSPACE:
            sm::deleteSelection(doc, tools);
            uploadCanvas();
            updateTitle();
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
        if (k == SDLK_LALT || k == SDLK_RALT) alt = false;
        if (k == SDLK_SPACE) {
            spaceDown = false;
            if (!middleDown) { /* ok */ }
        }
    }

    void drawSidebar() {
        SDL_Rect side{0, 0, kSidebarW, winH - kStatusH};
        SDL_SetRenderDrawColor(renderer, 32, 34, 40, 255);
        SDL_RenderFillRect(renderer, &side);
        SDL_SetRenderDrawColor(renderer, 60, 64, 72, 255);
        SDL_RenderDrawLine(renderer, kSidebarW - 1, 0, kSidebarW - 1, winH);

        // crude text via rect labels — draw buttons
        for (auto& b : toolButtons) {
            bool active = !b.isToggle && tools.current == b.tool;
            bool on = false;
            if (b.isToggle) {
                if (b.toggleId == 1) on = showGrid;
                if (b.toggleId == 2) on = tools.pixelPerfect;
                if (b.toggleId == 3) on = tools.shapeFilled;
            }
            if (active || on)
                SDL_SetRenderDrawColor(renderer, 70, 120, 200, 255);
            else
                SDL_SetRenderDrawColor(renderer, 48, 50, 58, 255);
            SDL_RenderFillRect(renderer, &b.r);
            SDL_SetRenderDrawColor(renderer, 90, 94, 104, 255);
            SDL_RenderDrawRect(renderer, &b.r);

            SDL_SetRenderDrawColor(renderer, 230, 232, 240, 255);
            sm::drawText(renderer, b.r.x + 14, b.r.y + (b.r.h - 7) / 2, b.label, 1);

            if (active) {
                SDL_Rect chip{b.r.x + 4, b.r.y + 4, 6, b.r.h - 8};
                uint8_t r, g, bl, a;
                uint16_t col = (tools.color < doc.palette.size) ? doc.palette.color[tools.color] : 0;
                sm::argb1555_to_rgba8888(col, r, g, bl, a);
                SDL_SetRenderDrawColor(renderer, r, g, bl, 255);
                SDL_RenderFillRect(renderer, &chip);
            }
        }

        // File action buttons
        int y = winH - kStatusH - 160;
        const char* labels[] = {"NEW", "OPEN", "SAVE", "PNG", "HELP"};
        for (int i = 0; i < 5; ++i) {
            SDL_Rect r{8, y + i * 30, kSidebarW - 16, 26};
            SDL_SetRenderDrawColor(renderer, 48, 50, 58, 255);
            SDL_RenderFillRect(renderer, &r);
            SDL_SetRenderDrawColor(renderer, 90, 94, 104, 255);
            SDL_RenderDrawRect(renderer, &r);
            SDL_SetRenderDrawColor(renderer, 230, 232, 240, 255);
            sm::drawText(renderer, r.x + 14, r.y + 9, labels[i], 1);
        }
        fileBtnY_ = y;
    }
    int fileBtnY_ = 0;

    void handleFileButtons(int mx, int my) {
        if (mx >= kSidebarW) return;
        int y = fileBtnY_;
        if (my < y) return;
        int idx = (my - y) / 30;
        if (idx < 0 || idx > 4) return;
        if ((my - y) % 30 > 26) return;
        switch (idx) {
        case 0: actionNew(); break;
        case 1: actionOpen(); break;
        case 2: actionSave(false); break;
        case 3: actionExportPNG(); break;
        case 4: showHelp(); break;
        }
    }

    void drawCanvas() {
        SDL_Rect c = contentRect();
        SDL_RenderSetClipRect(renderer, &c);

        // background
        SDL_SetRenderDrawColor(renderer, 22, 22, 26, 255);
        SDL_RenderFillRect(renderer, &c);

        // canvas dest
        SDL_Rect dst{
            c.x + static_cast<int>(panX),
            c.y + static_cast<int>(panY),
            static_cast<int>(doc.width * zoom),
            static_cast<int>(doc.height * zoom)
        };

        // checkerboard
        if (checkerTex) {
            SDL_Rect src{0, 0, 2, 2};
            // tile checker
            int cw = std::max(1, static_cast<int>(zoom));
            for (int y = 0; y < doc.height; ++y) {
                for (int x = 0; x < doc.width; ++x) {
                    SDL_Rect cell{
                        dst.x + static_cast<int>(x * zoom),
                        dst.y + static_cast<int>(y * zoom),
                        static_cast<int>(std::ceil(zoom)),
                        static_cast<int>(std::ceil(zoom))
                    };
                    bool dark = ((x + y) & 1) != 0;
                    if (dark) SDL_SetRenderDrawColor(renderer, 42, 42, 48, 255);
                    else SDL_SetRenderDrawColor(renderer, 58, 58, 64, 255);
                    SDL_RenderFillRect(renderer, &cell);
                }
            }
        }

        if (canvasTex)
            SDL_RenderCopy(renderer, canvasTex, nullptr, &dst);

        // grids
        if (showGrid && zoom >= 4.0f) {
            SDL_SetRenderDrawColor(renderer, 255, 255, 255, 28);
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
            SDL_SetRenderDrawColor(renderer, 100, 180, 255, 60);
            for (int x = 0; x <= doc.width; x += 8) {
                int px = dst.x + static_cast<int>(x * zoom);
                SDL_RenderDrawLine(renderer, px, dst.y, px, dst.y + dst.h);
            }
            for (int y = 0; y <= doc.height; y += 8) {
                int py = dst.y + static_cast<int>(y * zoom);
                SDL_RenderDrawLine(renderer, dst.x, py, dst.x + dst.w, py);
            }
        }

        // selection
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

        // shape preview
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
            } else if (tools.current == sm::Tool::Rect || tools.current == sm::Tool::Select) {
                int ax = std::min(x0, x1), ay = std::min(y0, y1);
                int bx = std::max(x0, x1), by = std::max(y0, y1);
                SDL_Rect r{
                    dst.x + static_cast<int>(ax * zoom),
                    dst.y + static_cast<int>(ay * zoom),
                    static_cast<int>((bx - ax + 1) * zoom),
                    static_cast<int>((by - ay + 1) * zoom)
                };
                SDL_RenderDrawRect(renderer, &r);
            } else if (tools.current == sm::Tool::Ellipse) {
                int ax = std::min(x0, x1), ay = std::min(y0, y1);
                int bx = std::max(x0, x1), by = std::max(y0, y1);
                SDL_Rect r{
                    dst.x + static_cast<int>(ax * zoom),
                    dst.y + static_cast<int>(ay * zoom),
                    static_cast<int>((bx - ax + 1) * zoom),
                    static_cast<int>((by - ay + 1) * zoom)
                };
                SDL_RenderDrawRect(renderer, &r); // approximate
            }
        }

        // cursor brush outline
        if (hoverCanvas && (tools.current == sm::Tool::Pen || tools.current == sm::Tool::Eraser ||
                            tools.current == sm::Tool::Spray)) {
            int s = tools.size;
            SDL_Rect br{
                dst.x + static_cast<int>((canvasMX - s / 2) * zoom),
                dst.y + static_cast<int>((canvasMY - s / 2) * zoom),
                static_cast<int>(s * zoom),
                static_cast<int>(s * zoom)
            };
            SDL_SetRenderDrawColor(renderer, 255, 255, 255, 160);
            SDL_RenderDrawRect(renderer, &br);
        }

        SDL_RenderSetClipRect(renderer, nullptr);
    }

    void drawPalette() {
        SDL_Rect pr = paletteRect();
        SDL_SetRenderDrawColor(renderer, 28, 30, 36, 255);
        SDL_RenderFillRect(renderer, &pr);
        int n = std::max(1, static_cast<int>(doc.palette.size));
        int slotW = std::max(8, pr.w / n);
        for (int i = 0; i < doc.palette.size; ++i) {
            SDL_Rect slot{pr.x + i * slotW, pr.y + 4, slotW - 2, pr.h - 8};
            if (i == 0) {
                // transparent checker mini
                SDL_SetRenderDrawColor(renderer, 40, 40, 40, 255);
                SDL_RenderFillRect(renderer, &slot);
                SDL_SetRenderDrawColor(renderer, 80, 80, 80, 255);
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
            }
        }
    }

    void drawStatus() {
        SDL_Rect sr = statusRect();
        SDL_SetRenderDrawColor(renderer, 24, 26, 32, 255);
        SDL_RenderFillRect(renderer, &sr);
        SDL_SetRenderDrawColor(renderer, 60, 64, 72, 255);
        SDL_RenderDrawLine(renderer, 0, sr.y, winW, sr.y);

        // Status drawn as colored indicators (no font atlas): use title + simple bars
        // Encode info into window title already; draw color swatch + size bars
        uint8_t r, g, b, a;
        uint16_t col = (tools.color < doc.palette.size) ? doc.palette.color[tools.color] : 0;
        sm::argb1555_to_rgba8888(col, r, g, b, a);
        SDL_Rect sw{8, sr.y + 6, 16, 16};
        if (tools.color == 0) {
            SDL_SetRenderDrawColor(renderer, 40, 40, 40, 255);
            SDL_RenderFillRect(renderer, &sw);
        } else {
            SDL_SetRenderDrawColor(renderer, r, g, b, 255);
            SDL_RenderFillRect(renderer, &sw);
        }
        SDL_SetRenderDrawColor(renderer, 200, 200, 200, 255);
        SDL_RenderDrawRect(renderer, &sw);

        // brush size indicator
        int bw = std::min(100, tools.size * 4);
        SDL_Rect bar{32, sr.y + 10, bw, 8};
        SDL_SetRenderDrawColor(renderer, 70, 120, 200, 255);
        SDL_RenderFillRect(renderer, &bar);

        // zoom bar
        int zw = static_cast<int>(zoom * 2);
        SDL_Rect zbar{150, sr.y + 10, std::min(200, zw), 8};
        SDL_SetRenderDrawColor(renderer, 100, 180, 120, 255);
        SDL_RenderFillRect(renderer, &zbar);

        // dirty
        if (doc.dirty) {
            SDL_Rect d{winW - 24, sr.y + 8, 12, 12};
            SDL_SetRenderDrawColor(renderer, 220, 80, 60, 255);
            SDL_RenderFillRect(renderer, &d);
        }

        // Update status via title subtitle using SDL — also set a tooltip-like title periodically
        char buf[256];
        std::snprintf(buf, sizeof(buf),
            "SpriteMage%s | %s | %dx%d | xy %d,%d | color %d | size %d | zoom %.0f%% | undo %zu redo %zu%s",
            doc.dirty ? " *" : "",
            sm::toolName(tools.current),
            doc.width, doc.height,
            hoverCanvas ? canvasMX : -1, hoverCanvas ? canvasMY : -1,
            tools.color, tools.size, zoom * 100.0f,
            doc.history.undoDepth(), doc.history.redoDepth(),
            tools.pixelPerfect ? " | PP" : "");
        // Keep filename in title — use status only when no path churn
        static char last[256];
        if (std::strcmp(last, buf) != 0) {
            std::strncpy(last, buf, sizeof(last));
            // Don't thrash title every frame with path — use secondary: set as window title base
            std::string full = buf;
            if (!doc.path.empty()) {
                auto pos = doc.path.find_last_of("/\\");
                full = (pos == std::string::npos ? doc.path : doc.path.substr(pos + 1));
                if (doc.dirty) full += " *";
                full += " — ";
                full += buf;
            }
            SDL_SetWindowTitle(window, full.c_str());
        }
    }

    void render() {
        SDL_SetRenderDrawColor(renderer, 20, 20, 24, 255);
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
                case SDL_QUIT: {
                    if (confirmLoseChanges()) running = false;
                    break;
                }
                case SDL_WINDOWEVENT:
                    if (e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED ||
                        e.window.event == SDL_WINDOWEVENT_RESIZED) {
                        winW = e.window.data1;
                        winH = e.window.data2;
                        buildToolButtons();
                    }
                    break;
                case SDL_MOUSEBUTTONDOWN:
                    if (e.button.x < kSidebarW && e.button.button == SDL_BUTTON_LEFT)
                        handleFileButtons(e.button.x, e.button.y);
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

// Fix missing Tool alias in main
using Tool = sm::Tool;

} // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
    // Ensure assets resolve when launched from elsewhere: chdir to exe dir
    char path[MAX_PATH];
    if (GetModuleFileNameA(nullptr, path, MAX_PATH)) {
        std::string p(path);
        auto pos = p.find_last_of("/\\");
        if (pos != std::string::npos) {
            p.resize(pos);
            SetCurrentDirectoryA(p.c_str());
            // also try parent if in dist/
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
