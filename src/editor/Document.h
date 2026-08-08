#pragma once
#include <vector>
#include <string>
#include <cstdint>
#include <algorithm>
#include "History.h"
#include "../util/Color.h"

namespace sm {

struct Palette {
    // color[0] is transparent; color[1..size-1] are opaque entries
    std::vector<uint16_t> color; // ARGB1555
    uint16_t size = 0;

    void ensureDefault() {
        color.clear();
        color.push_back(0); // transparent
        // A small default SNES-like set
        color.push_back(packARGB1555(31, 31, 31)); // white
        color.push_back(packARGB1555(0, 0, 0));    // black
        color.push_back(packARGB1555(31, 0, 0));
        color.push_back(packARGB1555(0, 31, 0));
        color.push_back(packARGB1555(0, 0, 31));
        color.push_back(packARGB1555(31, 31, 0));
        color.push_back(packARGB1555(31, 0, 31));
        color.push_back(packARGB1555(0, 31, 31));
        color.push_back(packARGB1555(16, 16, 16));
        color.push_back(packARGB1555(31, 16, 0));
        color.push_back(packARGB1555(16, 8, 0));
        color.push_back(packARGB1555(31, 24, 16));
        color.push_back(packARGB1555(8, 16, 31));
        color.push_back(packARGB1555(8, 31, 8));
        color.push_back(packARGB1555(24, 8, 24));
        size = static_cast<uint16_t>(color.size());
    }

    uint8_t maxIndex() const {
        return size > 0 ? static_cast<uint8_t>(size - 1) : 0;
    }
};

struct Document {
    int width = 64;   // pixels
    int height = 64;  // pixels
    // Stored as tile counts for classic .sm (w/h in 8px tiles)
    int tilesW() const { return (width + 7) / 8; }
    int tilesH() const { return (height + 7) / 8; }

    std::vector<uint8_t> pixels; // row-major indices
    Palette palette;
    History history;
    bool dirty = false;
    std::string path; // empty if unsaved

    void create(int w, int h) {
        width = std::max(1, std::min(w, 1024));
        height = std::max(1, std::min(h, 1024));
        // Snap to multiple of 8 for .sm compatibility when saving
        pixels.assign(static_cast<size_t>(width) * height, 0);
        dirty = false;
        path.clear();
        history.setBaseline(pixels);
    }

    void createFromTiles(int tw, int th) {
        create(tw * 8, th * 8);
    }

    size_t index(int x, int y) const {
        return static_cast<size_t>(y) * width + x;
    }

    bool inBounds(int x, int y) const {
        return x >= 0 && y >= 0 && x < width && y < height;
    }

    uint8_t get(int x, int y) const {
        if (!inBounds(x, y)) return 0;
        return pixels[index(x, y)];
    }

    void set(int x, int y, uint8_t c) {
        if (!inBounds(x, y)) return;
        pixels[index(x, y)] = c;
    }

    void commitStroke() {
        history.push(pixels);
        dirty = true;
    }

    bool undo() {
        if (!history.undo(pixels)) return false;
        dirty = true;
        return true;
    }

    bool redo() {
        if (!history.redo(pixels)) return false;
        dirty = true;
        return true;
    }

    // Build ARGB1555 buffer for rendering
    std::vector<uint16_t> buildPixelBuffer() const {
        std::vector<uint16_t> out(pixels.size());
        for (size_t i = 0; i < pixels.size(); ++i) {
            uint8_t idx = pixels[i];
            if (idx < palette.size)
                out[i] = palette.color[idx];
            else
                out[i] = 0;
        }
        return out;
    }

    void remapIndex(uint8_t from, uint8_t to) {
        for (auto& p : pixels)
            if (p == from) p = to;
    }
};

} // namespace sm
