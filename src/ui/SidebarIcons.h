#pragma once
// Chunky SNES-style 32×32 sidebar icons (ARGB1555), drawn to match original chrome.
#include <SDL2/SDL.h>
#include <cstdint>
#include <vector>
#include <cmath>
#include <algorithm>
#include "../util/Color.h"

namespace sm {
namespace icons {

constexpr int kIconSize = 32;

inline uint16_t colOutline() { return packARGB1555(4, 4, 6, true); }
inline uint16_t colBody()    { return packARGB1555(28, 28, 30, true); }
inline uint16_t colHi()      { return packARGB1555(31, 31, 31, true); }
inline uint16_t colAccent()  { return packARGB1555(31, 26, 6, true); }
inline uint16_t colMid()     { return packARGB1555(18, 20, 24, true); }

struct IconTex {
    SDL_Texture* tex = nullptr;
    void free() {
        if (tex) { SDL_DestroyTexture(tex); tex = nullptr; }
    }
};

inline void plot(std::vector<uint16_t>& px, int x, int y, uint16_t c) {
    if (x < 0 || y < 0 || x >= kIconSize || y >= kIconSize) return;
    px[static_cast<size_t>(y) * kIconSize + x] = c;
}

inline void fillRect(std::vector<uint16_t>& px, int x, int y, int w, int h, uint16_t c) {
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i)
            plot(px, x + i, y + j, c);
}

inline void hLine(std::vector<uint16_t>& px, int x0, int x1, int y, uint16_t c) {
    if (x0 > x1) std::swap(x0, x1);
    for (int x = x0; x <= x1; ++x) plot(px, x, y, c);
}

inline void vLine(std::vector<uint16_t>& px, int x, int y0, int y1, uint16_t c) {
    if (y0 > y1) std::swap(y0, y1);
    for (int y = y0; y <= y1; ++y) plot(px, x, y, c);
}

// Thick stroke (3px) for chunky look
inline void thickPlot(std::vector<uint16_t>& px, int x, int y, uint16_t c) {
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx)
            plot(px, x + dx, y + dy, c);
}

inline SDL_Texture* upload(SDL_Renderer* ren, const std::vector<uint16_t>& px) {
    SDL_Texture* t = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB1555,
        SDL_TEXTUREACCESS_STATIC, kIconSize, kIconSize);
    if (!t) return nullptr;
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(t, SDL_ScaleModeNearest);
    SDL_UpdateTexture(t, nullptr, px.data(), kIconSize * 2);
    return t;
}

// ── Redo: clockwise curved arrow ──────────────────────────────────
inline SDL_Texture* makeRedo(SDL_Renderer* ren) {
    std::vector<uint16_t> px(kIconSize * kIconSize, 0);
    const uint16_t o = colOutline(), b = colBody(), h = colHi(), a = colAccent();

    // Arc (circle segment) centered ~ (14,16), radius 9
    for (int deg = -40; deg <= 200; ++deg) {
        float rad = deg * 3.14159265f / 180.f;
        int x = 14 + static_cast<int>(std::cos(rad) * 9.0f);
        int y = 16 + static_cast<int>(std::sin(rad) * 9.0f);
        thickPlot(px, x, y, o);
    }
    for (int deg = -35; deg <= 195; ++deg) {
        float rad = deg * 3.14159265f / 180.f;
        int x = 14 + static_cast<int>(std::cos(rad) * 9.0f);
        int y = 16 + static_cast<int>(std::sin(rad) * 9.0f);
        plot(px, x, y, b);
        plot(px, x, y - 1, h);
    }
    // Arrowhead at end of arc (bottom-right going right/up)
    // Tip around (23, 10)
    fillRect(px, 20, 6, 8, 3, o);
    fillRect(px, 21, 7, 6, 1, a);
    // diagonal wing
    for (int i = 0; i < 7; ++i) {
        thickPlot(px, 24 + i / 2, 9 + i, o);
        plot(px, 24 + i / 2, 9 + i, a);
    }
    for (int i = 0; i < 6; ++i) {
        thickPlot(px, 24 - i / 2, 9 + i, o);
        plot(px, 24 - i / 2, 9 + i, h);
    }
    // solid arrow triangle
    for (int row = 0; row < 8; ++row) {
        int w = 7 - row / 2;
        hLine(px, 22, 22 + w, 7 + row, (row < 2) ? o : a);
        if (row > 0 && row < 6) hLine(px, 23, 22 + w - 1, 7 + row, h);
    }
    return upload(ren, px);
}

// ── PNG export: document + down arrow ─────────────────────────────
inline SDL_Texture* makePngExport(SDL_Renderer* ren) {
    std::vector<uint16_t> px(kIconSize * kIconSize, 0);
    const uint16_t o = colOutline(), b = colBody(), h = colHi(), a = colAccent(), m = colMid();

    // Page body
    fillRect(px, 7, 4, 16, 20, o);
    fillRect(px, 8, 5, 14, 18, b);
    fillRect(px, 9, 6, 12, 3, h); // top highlight

    // Folded corner (top-right)
    for (int i = 0; i < 6; ++i) {
        for (int j = 0; j < 6 - i; ++j) {
            plot(px, 18 + i, 4 + j, 0); // cut out
        }
    }
    // fold triangle
    for (int i = 0; i < 6; ++i) {
        hLine(px, 18, 18 + (5 - i), 4 + i, o);
        if (i > 0) hLine(px, 19, 18 + (5 - i), 4 + i, m);
    }
    plot(px, 18, 4, o);

    // Image frame on page
    fillRect(px, 10, 10, 10, 8, o);
    fillRect(px, 11, 11, 8, 6, m);
    // tiny sun + hill
    fillRect(px, 12, 12, 2, 2, a);
    hLine(px, 11, 18, 15, h);
    plot(px, 14, 14, h); plot(px, 15, 14, h); plot(px, 16, 13, h);

    // Export arrow (down) below / overlapping bottom
    fillRect(px, 13, 20, 4, 6, o);
    fillRect(px, 14, 20, 2, 5, a);
    // arrow head
    for (int row = 0; row < 5; ++row) {
        int half = row;
        hLine(px, 15 - half, 16 + half, 25 + row, o);
        if (row > 0) hLine(px, 15 - half + 1, 16 + half - 1, 25 + row, a);
    }
    return upload(ren, px);
}

// ── Line tool (for optional overflow) ─────────────────────────────
inline SDL_Texture* makeLine(SDL_Renderer* ren) {
    std::vector<uint16_t> px(kIconSize * kIconSize, 0);
    const uint16_t o = colOutline(), a = colAccent(), h = colHi();
    for (int i = 4; i <= 26; ++i) {
        thickPlot(px, i, 28 - i, o);
        plot(px, i, 28 - i, a);
        plot(px, i, 27 - i, h);
    }
    fillRect(px, 3, 24, 5, 5, o);
    fillRect(px, 4, 25, 3, 3, a);
    fillRect(px, 24, 3, 5, 5, o);
    fillRect(px, 25, 4, 3, 3, h);
    return upload(ren, px);
}

inline SDL_Texture* makeRect(SDL_Renderer* ren) {
    std::vector<uint16_t> px(kIconSize * kIconSize, 0);
    const uint16_t o = colOutline(), a = colAccent(), h = colHi();
    fillRect(px, 6, 8, 20, 16, o);
    fillRect(px, 8, 10, 16, 12, 0);
    hLine(px, 8, 23, 10, h);
    vLine(px, 8, 10, 21, h);
    // corner accents
    fillRect(px, 6, 8, 3, 3, a);
    fillRect(px, 23, 8, 3, 3, a);
    fillRect(px, 6, 21, 3, 3, a);
    fillRect(px, 23, 21, 3, 3, a);
    return upload(ren, px);
}

inline SDL_Texture* makeEllipse(SDL_Renderer* ren) {
    std::vector<uint16_t> px(kIconSize * kIconSize, 0);
    const uint16_t o = colOutline(), a = colAccent(), h = colHi();
    for (int deg = 0; deg < 360; deg += 3) {
        float rad = deg * 3.14159265f / 180.f;
        int x = 16 + static_cast<int>(std::cos(rad) * 11.0f);
        int y = 16 + static_cast<int>(std::sin(rad) * 8.0f);
        thickPlot(px, x, y, o);
        plot(px, x, y, a);
    }
    for (int deg = 200; deg < 320; deg += 3) {
        float rad = deg * 3.14159265f / 180.f;
        int x = 16 + static_cast<int>(std::cos(rad) * 11.0f);
        int y = 16 + static_cast<int>(std::sin(rad) * 8.0f);
        plot(px, x, y - 1, h);
    }
    return upload(ren, px);
}

inline SDL_Texture* makeSelect(SDL_Renderer* ren) {
    std::vector<uint16_t> px(kIconSize * kIconSize, 0);
    const uint16_t o = colOutline(), a = colAccent(), h = colHi();
    // dashed rect
    for (int i = 6; i <= 25; ++i) {
        if ((i / 2) % 2 == 0) {
            plot(px, i, 6, a); plot(px, i, 7, o);
            plot(px, i, 24, a); plot(px, i, 25, o);
            plot(px, 6, i, a); plot(px, 7, i, o);
            plot(px, 24, i, a); plot(px, 25, i, o);
        }
    }
    // corner handles
    fillRect(px, 5, 5, 4, 4, o);
    fillRect(px, 6, 6, 2, 2, h);
    fillRect(px, 23, 5, 4, 4, o);
    fillRect(px, 24, 6, 2, 2, h);
    fillRect(px, 5, 23, 4, 4, o);
    fillRect(px, 6, 24, 2, 2, h);
    fillRect(px, 23, 23, 4, 4, o);
    fillRect(px, 24, 24, 2, 2, h);
    return upload(ren, px);
}

inline SDL_Texture* makeEyedropper(SDL_Renderer* ren) {
    std::vector<uint16_t> px(kIconSize * kIconSize, 0);
    const uint16_t o = colOutline(), a = colAccent(), h = colHi(), b = colBody();
    // stem diagonal
    for (int i = 0; i < 14; ++i) {
        thickPlot(px, 8 + i, 22 - i, o);
        plot(px, 8 + i, 22 - i, b);
        plot(px, 8 + i, 21 - i, h);
    }
    // tip
    fillRect(px, 6, 22, 5, 5, o);
    fillRect(px, 7, 23, 3, 3, a);
    // bulb
    fillRect(px, 18, 6, 8, 8, o);
    fillRect(px, 19, 7, 6, 6, a);
    fillRect(px, 20, 8, 3, 2, h);
    return upload(ren, px);
}

inline SDL_Texture* makeHelp(SDL_Renderer* ren) {
    std::vector<uint16_t> px(kIconSize * kIconSize, 0);
    const uint16_t o = colOutline(), a = colAccent(), h = colHi(), b = colBody();
    // circle
    for (int deg = 0; deg < 360; deg += 2) {
        float rad = deg * 3.14159265f / 180.f;
        int x = 16 + static_cast<int>(std::cos(rad) * 11.0f);
        int y = 16 + static_cast<int>(std::sin(rad) * 11.0f);
        thickPlot(px, x, y, o);
        plot(px, x, y, b);
    }
    // ?
    fillRect(px, 12, 8, 8, 3, o);
    fillRect(px, 13, 9, 6, 1, h);
    fillRect(px, 17, 10, 3, 5, o);
    fillRect(px, 14, 14, 4, 3, o);
    fillRect(px, 14, 15, 3, 1, a);
    fillRect(px, 14, 20, 4, 4, o);
    fillRect(px, 15, 21, 2, 2, a);
    return upload(ren, px);
}

inline SDL_Texture* makeTileGrid(SDL_Renderer* ren) {
    std::vector<uint16_t> px(kIconSize * kIconSize, 0);
    const uint16_t o = colOutline(), a = colAccent(), h = colHi();
    fillRect(px, 5, 5, 22, 22, o);
    fillRect(px, 6, 6, 20, 20, 0);
    // 8x8 style cross
    vLine(px, 15, 6, 25, a);
    vLine(px, 16, 6, 25, h);
    hLine(px, 6, 25, 15, a);
    hLine(px, 6, 25, 16, h);
    // outer ticks
    for (int i = 6; i <= 25; i += 5) {
        vLine(px, i, 6, 8, a);
        hLine(px, 6, 8, i, a);
    }
    return upload(ren, px);
}

} // namespace icons
} // namespace sm
