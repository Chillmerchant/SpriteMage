#pragma once
#include <string>
#include <vector>
#include <fstream>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <map>
#include "../editor/Document.h"
#include "../util/Color.h"

// stb for PNG
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../../third_party/stb/stb_image.h"
#include "../../third_party/stb/stb_image_write.h"

namespace sm {
namespace io {

// ---- RLE matching original SpriteMage format ----
inline std::vector<uint8_t> compressRLE(const std::vector<uint8_t>& bytes) {
    std::vector<uint8_t> out;
    if (bytes.empty()) return out;
    size_t i = 0;
    while (i < bytes.size()) {
        uint8_t current = bytes[i];
        int run = 0;
        while (i + run < bytes.size() && bytes[i + run] == current && run < 15)
            ++run;
        // Store run count in high nibble (1..15), color in low nibble
        uint8_t packed = static_cast<uint8_t>((run << 4) | (current & 0x0F));
        out.push_back(packed);
        i += run;
    }
    return out;
}

inline std::vector<uint8_t> decompressRLE(const std::vector<uint8_t>& bytes) {
    std::vector<uint8_t> out;
    for (uint8_t b : bytes) {
        int run = (b >> 4); // stored as consecutiveBytes from compressor
        // Original decoder: consecutiveBytes = (b>>4)+1; loop j=1..count-1 → run times
        // Our compressor stores actual run length; decoder:
        int count = run; // we store actual length
        // Match original: if they stored N and decoded N times via (N+1) with j from 1:
        // we store N and expand N times for clarity — files we write use this.
        // For reading *original* files, original stores N and expands N times (via their loop).
        uint8_t color = b & 0x0F;
        for (int j = 0; j < count; ++j)
            out.push_back(color);
    }
    return out;
}

// Original-compatible decompress for legacy files
inline std::vector<uint8_t> decompressRLE_legacy(const std::vector<uint8_t>& bytes) {
    std::vector<uint8_t> out;
    for (uint8_t b : bytes) {
        int consecutive = (b >> 4) + 1;
        uint8_t color = b & 0x0F;
        for (int j = 1; j < consecutive; ++j)
            out.push_back(color);
    }
    return out;
}

inline bool loadPalette(const std::string& path, Palette& pal) {
    // Original SpriteMage writes size as decimal text via iostream (e.g. "16"),
    // then 2 bytes per color. Support that plus a pure-binary single-byte size.
    std::ifstream file(path, std::ios::binary);
    if (!file) return false;
    std::vector<uint8_t> data((std::istreambuf_iterator<char>(file)),
                              std::istreambuf_iterator<char>());
    if (data.empty()) return false;

    auto readColors = [&](size_t offset, int size) -> bool {
        if (size <= 0 || size > 16) return false;
        if (offset + static_cast<size_t>(size) * 2 > data.size()) return false;
        pal.color.clear();
        for (int i = 0; i < size; ++i) {
            uint16_t c = (uint16_t(data[offset + i * 2]) << 8) | data[offset + i * 2 + 1];
            pal.color.push_back(c);
        }
        pal.size = static_cast<uint16_t>(size);
        return true;
    };

    // Text size path (original)
    size_t i = 0;
    while (i < data.size() && (data[i] == ' ' || data[i] == '\t' || data[i] == '\n' || data[i] == '\r'))
        ++i;
    if (i < data.size() && data[i] >= '0' && data[i] <= '9') {
        int size = 0;
        while (i < data.size() && data[i] >= '0' && data[i] <= '9') {
            size = size * 10 + (data[i] - '0');
            ++i;
        }
        if (readColors(i, size)) return true;
    }

    // Binary size byte path
    return readColors(1, data[0]);
}

inline bool savePalette(const std::string& path, const Palette& pal) {
    // Match original: decimal size text + binary color pairs
    std::ofstream file(path, std::ios::binary);
    if (!file) return false;
    int size = static_cast<int>(std::min<uint16_t>(pal.size, 16));
    file << size;
    for (int i = 0; i < size; ++i) {
        uint16_t c = pal.color[i];
        file.put(static_cast<char>((c >> 8) & 0xFF));
        file.put(static_cast<char>(c & 0xFF));
    }
    return static_cast<bool>(file);
}

inline bool loadHexPalette(const std::string& path, Palette& pal) {
    std::ifstream file(path);
    if (!file) return false;
    pal.color.assign(16, 0);
    pal.size = 1;
    std::string line;
    for (int i = 1; i < 16 && std::getline(file, line); ++i) {
        // strip whitespace
        line.erase(std::remove_if(line.begin(), line.end(), ::isspace), line.end());
        if (line.empty()) break;
        unsigned long hexcode = 0;
        try { hexcode = std::stoul(line, nullptr, 16); }
        catch (...) { break; }
        uint8_t r = (hexcode >> 16) & 0xFF;
        uint8_t g = (hexcode >> 8) & 0xFF;
        uint8_t b = hexcode & 0xFF;
        pal.color[i] = rgba8888_to_argb1555(r, g, b, 255);
        ++pal.size;
    }
    return pal.size > 1;
}

inline bool loadSM(const std::string& path, Document& doc) {
    std::ifstream file(path, std::ios::binary);
    if (!file) return false;
    uint8_t tw = 0, th = 0;
    file.read(reinterpret_cast<char*>(&tw), 1);
    file.read(reinterpret_cast<char*>(&th), 1);
    if (!file) return false;
    bool compressed = false;
    if (th & 0x80) {
        th ^= 0x80;
        compressed = true;
    }
    int tilesW = tw + 1;
    int tilesH = th + 1;
    int w = tilesW * 8;
    int h = tilesH * 8;
    std::vector<uint8_t> raw;
    uint8_t byte;
    while (file.read(reinterpret_cast<char*>(&byte), 1)) {
        if (!compressed) {
            raw.push_back(byte >> 4);
            raw.push_back(byte & 0x0F);
        } else {
            raw.push_back(byte);
        }
    }
    if (compressed) {
        auto decomp = decompressRLE_legacy(raw);
        // fallback if size mismatch
        if (decomp.size() < static_cast<size_t>(w) * h)
            decomp = decompressRLE(raw);
        raw.swap(decomp);
    }
    raw.resize(static_cast<size_t>(w) * h, 0);
    doc.width = w;
    doc.height = h;
    doc.pixels = std::move(raw);
    doc.path = path;
    doc.dirty = false;
    doc.history.setBaseline(doc.pixels);
    return true;
}

inline bool saveSM(const std::string& path, Document& doc, bool compress) {
    // Require dimensions multiple of 8
    int w = doc.width, h = doc.height;
    int tw = (w + 7) / 8, th = (h + 7) / 8;
    // Pad if needed
    std::vector<uint8_t> px(static_cast<size_t>(tw * 8) * (th * 8), 0);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            px[y * (tw * 8) + x] = doc.pixels[y * w + x];

    std::ofstream file(path, std::ios::binary);
    if (!file) return false;
    uint8_t outW = static_cast<uint8_t>(tw - 1);
    uint8_t outH = static_cast<uint8_t>(th - 1);
    if (compress) outH |= 0x80;
    file.put(static_cast<char>(outW));
    file.put(static_cast<char>(outH));

    if (compress) {
        auto packed = compressRLE(px);
        // Use legacy-compatible encoding: store run as actual count (1-15)
        // Writer uses our compressRLE; pair with decompress that expands `run` times
        // For max compatibility with original decoder: original expands (nibble)+1-1 = nibble times if nibble is run...
        // Original compress sets consecutiveBytes to count then stores count<<4.
        // Original decompress: (>>4)+1 then j=1..count-1 → count pushes? 
        // consecutiveBytes=N, loop j=1; j<N+1; ++j → N iterations. Good.
        file.write(reinterpret_cast<const char*>(packed.data()), packed.size());
    } else {
        for (size_t i = 0; i < px.size(); i += 2) {
            uint8_t a = px[i] & 0x0F;
            uint8_t b = (i + 1 < px.size()) ? (px[i + 1] & 0x0F) : 0;
            file.put(static_cast<char>((a << 4) | b));
        }
    }
    if (!file) return false;
    doc.path = path;
    doc.dirty = false;
    return true;
}

inline bool savePNG(const std::string& path, const Document& doc) {
    const int w = doc.width, h = doc.height;
    std::vector<uint8_t> rgba(static_cast<size_t>(w) * h * 4);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            uint8_t idx = doc.pixels[y * w + x];
            uint16_t c = (idx < doc.palette.size) ? doc.palette.color[idx] : 0;
            uint8_t r, g, b, a;
            argb1555_to_rgba8888(c, r, g, b, a);
            if (idx == 0) a = 0;
            size_t o = (static_cast<size_t>(y) * w + x) * 4;
            rgba[o + 0] = r;
            rgba[o + 1] = g;
            rgba[o + 2] = b;
            rgba[o + 3] = a;
        }
    }
    return stbi_write_png(path.c_str(), w, h, 4, rgba.data(), w * 4) != 0;
}

inline int nearestPaletteIndex(const Palette& pal, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (a < 128) return 0;
    int best = 1;
    int bestD = 1 << 30;
    for (int i = 1; i < pal.size; ++i) {
        uint8_t pr, pg, pb, pa;
        argb1555_to_rgba8888(pal.color[i], pr, pg, pb, pa);
        int dr = int(r) - pr, dg = int(g) - pg, db = int(b) - pb;
        int d = dr * dr + dg * dg + db * db;
        if (d < bestD) { bestD = d; best = i; }
    }
    return best;
}

inline bool loadPNG(const std::string& path, Document& doc, bool buildPalette) {
    int w = 0, h = 0, n = 0;
    unsigned char* data = stbi_load(path.c_str(), &w, &h, &n, 4);
    if (!data || w <= 0 || h <= 0) {
        if (data) stbi_image_free(data);
        return false;
    }
    if (buildPalette || doc.palette.size <= 1) {
        // Collect unique colors (up to 15 + transparent)
        doc.palette.color.assign(1, 0);
        doc.palette.size = 1;
        std::map<uint32_t, uint8_t> map;
        map[0] = 0;
        for (int i = 0; i < w * h && doc.palette.size < 16; ++i) {
            uint8_t r = data[i * 4 + 0], g = data[i * 4 + 1], b = data[i * 4 + 2], a = data[i * 4 + 3];
            if (a < 128) continue;
            uint16_t c = rgba8888_to_argb1555(r, g, b, 255);
            uint32_t key = c;
            if (map.count(key)) continue;
            map[key] = static_cast<uint8_t>(doc.palette.size);
            doc.palette.color.push_back(c);
            ++doc.palette.size;
        }
        if (doc.palette.size < 2) doc.palette.ensureDefault();
    }
    doc.width = w;
    doc.height = h;
    doc.pixels.resize(static_cast<size_t>(w) * h);
    for (int i = 0; i < w * h; ++i) {
        uint8_t r = data[i * 4 + 0], g = data[i * 4 + 1], b = data[i * 4 + 2], a = data[i * 4 + 3];
        doc.pixels[i] = static_cast<uint8_t>(nearestPaletteIndex(doc.palette, r, g, b, a));
    }
    stbi_image_free(data);
    doc.path = path;
    doc.dirty = false;
    doc.history.setBaseline(doc.pixels);
    return true;
}

} // namespace io
} // namespace sm
