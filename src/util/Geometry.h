#pragma once
#include <cstdint>
#include <vector>
#include <array>
#include <cmath>
#include <algorithm>
#include <cstdlib>

namespace sm {

inline bool inBounds(int x, int y, int w, int h) {
    return x >= 0 && y >= 0 && x < w && y < h;
}

// Plot a filled square brush of given size (top-left origin at x,y for size match with classic)
inline void plotBrush(std::vector<uint8_t>& img, int w, int h, int x, int y,
                      int size, uint8_t color, bool circular = false) {
    if (size < 1) size = 1;
    const int r = size / 2;
    for (int j = 0; j < size; ++j) {
        for (int i = 0; i < size; ++i) {
            int px = x + i;
            int py = y + j;
            if (!inBounds(px, py, w, h)) continue;
            if (circular && size > 1) {
                float cx = (size - 1) * 0.5f;
                float cy = (size - 1) * 0.5f;
                float dx = i - cx, dy = j - cy;
                if (dx * dx + dy * dy > (cx + 0.5f) * (cx + 0.5f)) continue;
            }
            img[py * w + px] = color;
        }
    }
}

// Bresenham line; for each pixel calls plot(x,y)
template <typename F>
void drawLine(int x0, int y0, int x1, int y1, F plot) {
    int dx = std::abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -std::abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        plot(x0, y0);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

template <typename F>
void drawRect(int x0, int y0, int x1, int y1, bool filled, F plot) {
    if (x0 > x1) std::swap(x0, x1);
    if (y0 > y1) std::swap(y0, y1);
    if (filled) {
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x)
                plot(x, y);
    } else {
        for (int x = x0; x <= x1; ++x) { plot(x, y0); plot(x, y1); }
        for (int y = y0; y <= y1; ++y) { plot(x0, y); plot(x1, y); }
    }
}

template <typename F>
void drawEllipse(int x0, int y0, int x1, int y1, bool filled, F plot) {
    if (x0 > x1) std::swap(x0, x1);
    if (y0 > y1) std::swap(y0, y1);
    double cx = (x0 + x1) * 0.5, cy = (y0 + y1) * 0.5;
    double rx = (x1 - x0) * 0.5, ry = (y1 - y0) * 0.5;
    if (rx < 0.5) rx = 0.5;
    if (ry < 0.5) ry = 0.5;
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            double nx = (x - cx) / rx, ny = (y - cy) / ry;
            double d = nx * nx + ny * ny;
            if (filled) {
                if (d <= 1.0) plot(x, y);
            } else {
                // thin ring
                if (d <= 1.0 && d >= 0.70) plot(x, y);
            }
        }
    }
    // better outline: midpoint-style by checking neighbors for outline only
    if (!filled) {
        for (int y = y0; y <= y1; ++y) {
            for (int x = x0; x <= x1; ++x) {
                double nx = (x - cx) / rx, ny = (y - cy) / ry;
                double d = nx * nx + ny * ny;
                if (d > 1.0) continue;
                bool edge = false;
                for (int oy = -1; oy <= 1 && !edge; ++oy)
                    for (int ox = -1; ox <= 1 && !edge; ++ox) {
                        if (!ox && !oy) continue;
                        double nx2 = (x + ox - cx) / rx, ny2 = (y + oy - cy) / ry;
                        if (nx2 * nx2 + ny2 * ny2 > 1.0) edge = true;
                    }
                if (edge) plot(x, y);
            }
        }
    }
}

// Flood fill (4-connected). Returns true if any pixel changed.
inline bool floodFill(std::vector<uint8_t>& img, int w, int h, int x, int y, uint8_t newColor) {
    if (!inBounds(x, y, w, h)) return false;
    const uint8_t oldColor = img[y * w + x];
    if (oldColor == newColor) return false;

    std::vector<std::array<int, 2>> stack;
    stack.reserve(static_cast<size_t>(w) * h / 4 + 16);
    stack.push_back({x, y});
    img[y * w + x] = newColor;

    static const int xm[4] = {0, -1, 0, 1};
    static const int ym[4] = {-1, 0, 1, 0};

    for (size_t i = 0; i < stack.size(); ++i) {
        int cx = stack[i][0], cy = stack[i][1];
        for (int k = 0; k < 4; ++k) {
            int nx = cx + xm[k], ny = cy + ym[k];
            if (!inBounds(nx, ny, w, h)) continue;
            size_t idx = static_cast<size_t>(ny) * w + nx;
            if (img[idx] != oldColor) continue;
            img[idx] = newColor;
            stack.push_back({nx, ny});
        }
    }
    return true;
}

inline void spray(std::vector<uint8_t>& img, int w, int h, int x, int y,
                  int size, uint8_t color) {
    if (size < 1) size = 1;
    int dots = 3 + static_cast<int>(1.5f * size);
    int spread = size + 3;
    for (int i = 0; i < dots; ++i) {
        int jx = (std::rand() % spread) - 2;
        int jy = (std::rand() % spread) - 2;
        int px = x + jx, py = y + jy;
        if (inBounds(px, py, w, h)) img[py * w + px] = color;
    }
}

inline void flipH(std::vector<uint8_t>& img, int w, int h, int x0, int y0, int x1, int y1) {
    if (x0 > x1) std::swap(x0, x1);
    if (y0 > y1) std::swap(y0, y1);
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0, xr = x1; x < xr; ++x, --xr) {
            if (!inBounds(x, y, w, h) || !inBounds(xr, y, w, h)) continue;
            std::swap(img[y * w + x], img[y * w + xr]);
        }
    }
}

inline void flipV(std::vector<uint8_t>& img, int w, int h, int x0, int y0, int x1, int y1) {
    if (x0 > x1) std::swap(x0, x1);
    if (y0 > y1) std::swap(y0, y1);
    for (int y = y0, yb = y1; y < yb; ++y, --yb) {
        for (int x = x0; x <= x1; ++x) {
            if (!inBounds(x, y, w, h) || !inBounds(x, yb, w, h)) continue;
            std::swap(img[y * w + x], img[yb * w + x]);
        }
    }
}

// Rotate selection 90° clockwise within its bounding box (square-padded conceptually:
// uses width/height of selection; result may need same bounds)
inline void rotate90CW(std::vector<uint8_t>& img, int w, int h, int x0, int y0, int x1, int y1) {
    if (x0 > x1) std::swap(x0, x1);
    if (y0 > y1) std::swap(y0, y1);
    int sw = x1 - x0 + 1, sh = y1 - y0 + 1;
    std::vector<uint8_t> tmp(static_cast<size_t>(sw) * sh);
    for (int y = 0; y < sh; ++y)
        for (int x = 0; x < sw; ++x)
            tmp[y * sw + x] = inBounds(x0 + x, y0 + y, w, h) ? img[(y0 + y) * w + (x0 + x)] : 0;
    // clear region
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x)
            if (inBounds(x, y, w, h)) img[y * w + x] = 0;
    // place rotated into same top-left (clipped)
    for (int y = 0; y < sh; ++y)
        for (int x = 0; x < sw; ++x) {
            int nx = y;
            int ny = sw - 1 - x;
            int dx = x0 + nx, dy = y0 + ny;
            if (inBounds(dx, dy, w, h) && nx < sh && ny < sw)
                img[dy * w + dx] = tmp[y * sw + x];
        }
}

} // namespace sm
