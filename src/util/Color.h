#pragma once
#include <cstdint>
#include <algorithm>

namespace sm {

// ARGB1555: A(1) R(5) G(5) B(5) — SNES-style, index 0 is transparent
inline uint16_t packARGB1555(uint8_t r5, uint8_t g5, uint8_t b5, bool opaque = true) {
    r5 = std::min<uint8_t>(r5, 31);
    g5 = std::min<uint8_t>(g5, 31);
    b5 = std::min<uint8_t>(b5, 31);
    uint16_t c = (uint16_t(r5) << 10) | (uint16_t(g5) << 5) | uint16_t(b5);
    if (opaque) c |= 0x8000;
    return c;
}

inline void unpackARGB1555(uint16_t c, uint8_t& r5, uint8_t& g5, uint8_t& b5, bool& opaque) {
    opaque = (c & 0x8000) != 0;
    r5 = (c >> 10) & 0x1F;
    g5 = (c >> 5) & 0x1F;
    b5 = c & 0x1F;
}

// Expand 5-bit channel to 8-bit (replicate high bits)
inline uint8_t ch5to8(uint8_t v) { return static_cast<uint8_t>((v << 3) | (v >> 2)); }

inline uint8_t ch8to5_round(uint8_t v) {
    return static_cast<uint8_t>(std::min(31, (static_cast<int>(v) * 31 + 127) / 255));
}

inline void argb1555_to_rgba8888(uint16_t c, uint8_t& r, uint8_t& g, uint8_t& b, uint8_t& a) {
    bool opaque;
    uint8_t r5, g5, b5;
    unpackARGB1555(c, r5, g5, b5, opaque);
    r = ch5to8(r5);
    g = ch5to8(g5);
    b = ch5to8(b5);
    a = opaque ? 255 : 0;
}

inline uint16_t rgba8888_to_argb1555(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
    return packARGB1555(ch8to5_round(r), ch8to5_round(g), ch8to5_round(b), a >= 128);
}

} // namespace sm
