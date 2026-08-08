#pragma once
#include <string>
#include "Document.h"
#include "../util/Geometry.h"

namespace sm {

enum class Tool : int {
    Pen = 0,
    Eraser,
    Fill,
    Spray,
    Line,
    Rect,
    Ellipse,
    Select,
    Eyedropper,
    COUNT
};

inline const char* toolName(Tool t) {
    switch (t) {
    case Tool::Pen: return "Pen";
    case Tool::Eraser: return "Eraser";
    case Tool::Fill: return "Fill";
    case Tool::Spray: return "Spray";
    case Tool::Line: return "Line";
    case Tool::Rect: return "Rect";
    case Tool::Ellipse: return "Ellipse";
    case Tool::Select: return "Select";
    case Tool::Eyedropper: return "Eyedropper";
    default: return "?";
    }
}

struct Selection {
    bool active = false;
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    void normalize() {
        if (x0 > x1) std::swap(x0, x1);
        if (y0 > y1) std::swap(y0, y1);
    }
    void clear() { active = false; }
};

struct ToolState {
    Tool current = Tool::Pen;
    uint8_t color = 1;
    int size = 1;
    bool circularBrush = false;
    bool pixelPerfect = false; // weighted mode
    bool shapeFilled = false;
    bool drawing = false;
    int startX = 0, startY = 0;
    int lastX = 0, lastY = 0;
    int lastPlotX = 0, lastPlotY = 0;
    Selection selection;
    std::vector<uint8_t> clipboard;
    int clipW = 0, clipH = 0;

    uint8_t paintColor() const {
        return current == Tool::Eraser ? 0 : color;
    }
};

inline void applyToolPoint(Document& doc, ToolState& ts, int x, int y) {
    switch (ts.current) {
    case Tool::Pen:
    case Tool::Eraser:
        plotBrush(doc.pixels, doc.width, doc.height, x - ts.size / 2, y - ts.size / 2,
                  ts.size, ts.paintColor(), ts.circularBrush);
        break;
    case Tool::Spray:
        spray(doc.pixels, doc.width, doc.height, x, y, ts.size, ts.paintColor());
        break;
    case Tool::Fill:
        floodFill(doc.pixels, doc.width, doc.height, x, y, ts.paintColor());
        break;
    case Tool::Eyedropper:
        if (doc.inBounds(x, y)) {
            uint8_t c = doc.get(x, y);
            ts.color = c;
            if (c == 0) ts.current = Tool::Eraser;
            else if (ts.current == Tool::Eyedropper) { /* keep */ }
        }
        break;
    default:
        break;
    }
}

inline void strokeTo(Document& doc, ToolState& ts, int x, int y) {
    if (ts.current == Tool::Fill || ts.current == Tool::Eyedropper ||
        ts.current == Tool::Line || ts.current == Tool::Rect ||
        ts.current == Tool::Ellipse || ts.current == Tool::Select)
        return;

    auto plot = [&](int px, int py) {
        plotBrush(doc.pixels, doc.width, doc.height, px - ts.size / 2, py - ts.size / 2,
                  ts.size, ts.paintColor(), ts.circularBrush);
    };

    if (ts.current == Tool::Spray) {
        spray(doc.pixels, doc.width, doc.height, x, y, ts.size, ts.paintColor());
        ts.lastX = x; ts.lastY = y;
        return;
    }

    if (ts.pixelPerfect && ts.current == Tool::Pen) {
        // Simple pixel-perfect: only connect when moved by >1
        if (std::abs(x - ts.lastPlotX) > 1 || std::abs(y - ts.lastPlotY) > 1) {
            drawLine(ts.lastPlotX, ts.lastPlotY, ts.lastX, ts.lastY, plot);
            ts.lastPlotX = ts.lastX;
            ts.lastPlotY = ts.lastY;
        }
        ts.lastX = x;
        ts.lastY = y;
        return;
    }

    drawLine(ts.lastX, ts.lastY, x, y, plot);
    ts.lastX = x;
    ts.lastY = y;
}

inline void commitShape(Document& doc, ToolState& ts, int x, int y) {
    auto plot = [&](int px, int py) {
        if (doc.inBounds(px, py))
            doc.pixels[py * doc.width + px] = ts.paintColor();
    };
    switch (ts.current) {
    case Tool::Line:
        drawLine(ts.startX, ts.startY, x, y, [&](int px, int py) {
            plotBrush(doc.pixels, doc.width, doc.height, px - ts.size / 2, py - ts.size / 2,
                      ts.size, ts.paintColor(), ts.circularBrush);
        });
        break;
    case Tool::Rect:
        drawRect(ts.startX, ts.startY, x, y, ts.shapeFilled, plot);
        break;
    case Tool::Ellipse:
        drawEllipse(ts.startX, ts.startY, x, y, ts.shapeFilled, plot);
        break;
    case Tool::Select:
        ts.selection.active = true;
        ts.selection.x0 = ts.startX;
        ts.selection.y0 = ts.startY;
        ts.selection.x1 = x;
        ts.selection.y1 = y;
        ts.selection.normalize();
        // clamp
        ts.selection.x0 = std::max(0, std::min(ts.selection.x0, doc.width - 1));
        ts.selection.y0 = std::max(0, std::min(ts.selection.y0, doc.height - 1));
        ts.selection.x1 = std::max(0, std::min(ts.selection.x1, doc.width - 1));
        ts.selection.y1 = std::max(0, std::min(ts.selection.y1, doc.height - 1));
        break;
    default:
        break;
    }
}

inline void copySelection(Document& doc, ToolState& ts) {
    if (!ts.selection.active) return;
    auto& s = ts.selection;
    s.normalize();
    ts.clipW = s.x1 - s.x0 + 1;
    ts.clipH = s.y1 - s.y0 + 1;
    ts.clipboard.resize(static_cast<size_t>(ts.clipW) * ts.clipH);
    for (int y = 0; y < ts.clipH; ++y)
        for (int x = 0; x < ts.clipW; ++x)
            ts.clipboard[y * ts.clipW + x] = doc.get(s.x0 + x, s.y0 + y);
}

inline void cutSelection(Document& doc, ToolState& ts) {
    if (!ts.selection.active) return;
    copySelection(doc, ts);
    auto& s = ts.selection;
    for (int y = s.y0; y <= s.y1; ++y)
        for (int x = s.x0; x <= s.x1; ++x)
            doc.set(x, y, 0);
    doc.commitStroke();
}

inline void pasteClipboard(Document& doc, ToolState& ts, int atX, int atY) {
    if (ts.clipboard.empty()) return;
    for (int y = 0; y < ts.clipH; ++y)
        for (int x = 0; x < ts.clipW; ++x) {
            uint8_t c = ts.clipboard[y * ts.clipW + x];
            if (c != 0) doc.set(atX + x, atY + y, c);
        }
    doc.commitStroke();
}

inline void deleteSelection(Document& doc, ToolState& ts) {
    if (!ts.selection.active) return;
    auto& s = ts.selection;
    for (int y = s.y0; y <= s.y1; ++y)
        for (int x = s.x0; x <= s.x1; ++x)
            doc.set(x, y, 0);
    doc.commitStroke();
}

inline void flipSelectionH(Document& doc, ToolState& ts) {
    if (!ts.selection.active) {
        flipH(doc.pixels, doc.width, doc.height, 0, 0, doc.width - 1, doc.height - 1);
    } else {
        auto& s = ts.selection;
        flipH(doc.pixels, doc.width, doc.height, s.x0, s.y0, s.x1, s.y1);
    }
    doc.commitStroke();
}

inline void flipSelectionV(Document& doc, ToolState& ts) {
    if (!ts.selection.active) {
        flipV(doc.pixels, doc.width, doc.height, 0, 0, doc.width - 1, doc.height - 1);
    } else {
        auto& s = ts.selection;
        flipV(doc.pixels, doc.width, doc.height, s.x0, s.y0, s.x1, s.y1);
    }
    doc.commitStroke();
}

inline void rotateSelection(Document& doc, ToolState& ts) {
    if (!ts.selection.active) {
        rotate90CW(doc.pixels, doc.width, doc.height, 0, 0, doc.width - 1, doc.height - 1);
    } else {
        auto& s = ts.selection;
        rotate90CW(doc.pixels, doc.width, doc.height, s.x0, s.y0, s.x1, s.y1);
    }
    doc.commitStroke();
}

} // namespace sm
