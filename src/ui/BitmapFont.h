#pragma once
#include <SDL2/SDL.h>
#include <cstring>
#include <cctype>

namespace sm {

// Minimal 5x7 uppercase font for tool labels (no TTF dependency)
inline void drawChar(SDL_Renderer* r, int x, int y, char ch, int scale = 1) {
    // 5 columns × 7 rows bit patterns for A-Z 0-9 and a few symbols
    static const uint8_t font[96][7] = {
        // space
        {0,0,0,0,0,0,0},
    };
    // We'll use a compact procedural approach for common glyphs
    auto plot = [&](int gx, int gy) {
        SDL_Rect p{x + gx * scale, y + gy * scale, scale, scale};
        SDL_RenderFillRect(r, &p);
    };

    ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    // Simple stroke-based glyphs
    switch (ch) {
    case 'A':
        for (int i = 0; i < 5; ++i) { plot(i, 0); plot(0, i + 1); plot(4, i + 1); }
        for (int i = 1; i < 4; ++i) plot(i, 3);
        break;
    case 'B':
        for (int i = 0; i < 7; ++i) plot(0, i);
        for (int i = 1; i < 4; ++i) { plot(i, 0); plot(i, 3); plot(i, 6); }
        plot(4, 1); plot(4, 2); plot(4, 4); plot(4, 5);
        break;
    case 'C':
        for (int i = 1; i < 4; ++i) { plot(i, 0); plot(i, 6); }
        for (int i = 1; i < 6; ++i) plot(0, i);
        plot(4, 1); plot(4, 5);
        break;
    case 'D':
        for (int i = 0; i < 7; ++i) plot(0, i);
        for (int i = 1; i < 4; ++i) { plot(i, 0); plot(i, 6); }
        plot(4, 1); plot(4, 2); plot(4, 3); plot(4, 4); plot(4, 5);
        break;
    case 'E':
        for (int i = 0; i < 7; ++i) plot(0, i);
        for (int i = 1; i < 5; ++i) { plot(i, 0); plot(i, 6); }
        for (int i = 1; i < 4; ++i) plot(i, 3);
        break;
    case 'F':
        for (int i = 0; i < 7; ++i) plot(0, i);
        for (int i = 1; i < 5; ++i) plot(i, 0);
        for (int i = 1; i < 4; ++i) plot(i, 3);
        break;
    case 'G':
        for (int i = 1; i < 4; ++i) { plot(i, 0); plot(i, 6); }
        for (int i = 1; i < 6; ++i) plot(0, i);
        plot(4, 1); plot(4, 5); plot(4, 4); plot(3, 4); plot(2, 4);
        break;
    case 'H':
        for (int i = 0; i < 7; ++i) { plot(0, i); plot(4, i); }
        for (int i = 1; i < 4; ++i) plot(i, 3);
        break;
    case 'I':
        for (int i = 0; i < 5; ++i) { plot(i, 0); plot(i, 6); }
        for (int i = 1; i < 6; ++i) plot(2, i);
        break;
    case 'K':
        for (int i = 0; i < 7; ++i) plot(0, i);
        plot(1, 3); plot(2, 2); plot(2, 4); plot(3, 1); plot(3, 5); plot(4, 0); plot(4, 6);
        break;
    case 'L':
        for (int i = 0; i < 7; ++i) plot(0, i);
        for (int i = 1; i < 5; ++i) plot(i, 6);
        break;
    case 'M':
        for (int i = 0; i < 7; ++i) { plot(0, i); plot(4, i); }
        plot(1, 1); plot(2, 2); plot(3, 1);
        break;
    case 'N':
        for (int i = 0; i < 7; ++i) { plot(0, i); plot(4, i); }
        plot(1, 2); plot(2, 3); plot(3, 4);
        break;
    case 'O':
        for (int i = 1; i < 6; ++i) { plot(0, i); plot(4, i); }
        for (int i = 1; i < 4; ++i) { plot(i, 0); plot(i, 6); }
        break;
    case 'P':
        for (int i = 0; i < 7; ++i) plot(0, i);
        for (int i = 1; i < 4; ++i) { plot(i, 0); plot(i, 3); }
        plot(4, 1); plot(4, 2);
        break;
    case 'R':
        for (int i = 0; i < 7; ++i) plot(0, i);
        for (int i = 1; i < 4; ++i) { plot(i, 0); plot(i, 3); }
        plot(4, 1); plot(4, 2); plot(2, 4); plot(3, 5); plot(4, 6);
        break;
    case 'S':
        for (int i = 1; i < 5; ++i) { plot(i, 0); plot(i, 3); plot(i, 6); }
        plot(0, 1); plot(0, 2); plot(4, 4); plot(4, 5);
        break;
    case 'T':
        for (int i = 0; i < 5; ++i) plot(i, 0);
        for (int i = 1; i < 7; ++i) plot(2, i);
        break;
    case 'U':
        for (int i = 0; i < 6; ++i) { plot(0, i); plot(4, i); }
        for (int i = 1; i < 4; ++i) plot(i, 6);
        break;
    case 'V':
        for (int i = 0; i < 5; ++i) { plot(0, i); plot(4, i); }
        plot(1, 5); plot(3, 5); plot(2, 6);
        break;
    case 'W':
        for (int i = 0; i < 6; ++i) { plot(0, i); plot(4, i); }
        plot(1, 5); plot(2, 4); plot(3, 5); plot(2, 6);
        break;
    case 'X':
        plot(0, 0); plot(4, 0); plot(1, 1); plot(3, 1); plot(2, 2); plot(2, 3);
        plot(1, 4); plot(3, 4); plot(0, 5); plot(4, 5); plot(0, 6); plot(4, 6);
        break;
    case 'Y':
        plot(0, 0); plot(4, 0); plot(1, 1); plot(3, 1); plot(2, 2);
        for (int i = 3; i < 7; ++i) plot(2, i);
        break;
    case 'Z':
        for (int i = 0; i < 5; ++i) { plot(i, 0); plot(i, 6); }
        plot(3, 1); plot(2, 2); plot(2, 3); plot(1, 4); plot(1, 5);
        break;
    case '0':
        for (int i = 1; i < 6; ++i) { plot(0, i); plot(4, i); }
        for (int i = 1; i < 4; ++i) { plot(i, 0); plot(i, 6); }
        break;
    case '1':
        plot(1, 1); plot(2, 0);
        for (int i = 0; i < 7; ++i) plot(2, i);
        for (int i = 1; i < 4; ++i) plot(i, 6);
        break;
    case '2':
        for (int i = 1; i < 4; ++i) plot(i, 0);
        plot(0, 1); plot(4, 1); plot(4, 2); plot(3, 3); plot(2, 4); plot(1, 5);
        for (int i = 0; i < 5; ++i) plot(i, 6);
        break;
    case '3':
        for (int i = 0; i < 4; ++i) { plot(i, 0); plot(i, 6); }
        plot(4, 1); plot(4, 2); plot(3, 3); plot(4, 4); plot(4, 5);
        for (int i = 1; i < 3; ++i) plot(i, 3);
        break;
    case '4':
        for (int i = 0; i < 4; ++i) plot(0, i);
        for (int i = 0; i < 5; ++i) plot(i, 3);
        for (int i = 0; i < 7; ++i) plot(3, i);
        break;
    case '5':
        for (int i = 0; i < 5; ++i) plot(i, 0);
        for (int i = 1; i < 3; ++i) plot(0, i);
        for (int i = 0; i < 4; ++i) plot(i, 3);
        plot(4, 4); plot(4, 5);
        for (int i = 0; i < 4; ++i) plot(i, 6);
        break;
    case '6':
        for (int i = 1; i < 6; ++i) plot(0, i);
        for (int i = 1; i < 4; ++i) { plot(i, 0); plot(i, 3); plot(i, 6); }
        plot(4, 4); plot(4, 5);
        break;
    case '7':
        for (int i = 0; i < 5; ++i) plot(i, 0);
        plot(4, 1); plot(3, 2); plot(3, 3); plot(2, 4); plot(2, 5); plot(2, 6);
        break;
    case '8':
        for (int i = 1; i < 4; ++i) { plot(i, 0); plot(i, 3); plot(i, 6); }
        plot(0, 1); plot(0, 2); plot(4, 1); plot(4, 2);
        plot(0, 4); plot(0, 5); plot(4, 4); plot(4, 5);
        break;
    case '9':
        for (int i = 1; i < 4; ++i) { plot(i, 0); plot(i, 3); plot(i, 6); }
        plot(0, 1); plot(0, 2); plot(4, 1); plot(4, 2); plot(4, 4); plot(4, 5);
        break;
    case '+':
        plot(2, 1); plot(2, 2); plot(2, 3); plot(2, 4); plot(2, 5);
        plot(0, 3); plot(1, 3); plot(3, 3); plot(4, 3);
        break;
    case '-':
        for (int i = 0; i < 5; ++i) plot(i, 3);
        break;
    case '.':
        plot(2, 6);
        break;
    case '/':
        plot(4, 0); plot(3, 1); plot(3, 2); plot(2, 3); plot(1, 4); plot(1, 5); plot(0, 6);
        break;
    case ':':
        plot(2, 2); plot(2, 5);
        break;
    case '%':
        plot(0, 0); plot(1, 0); plot(0, 1); plot(1, 1);
        plot(4, 5); plot(3, 5); plot(4, 6); plot(3, 6);
        plot(4, 0); plot(3, 1); plot(2, 2); plot(2, 3); plot(1, 4); plot(0, 5); plot(0, 6);
        break;
    default:
        break;
    }
}

inline void drawText(SDL_Renderer* r, int x, int y, const char* text, int scale = 1) {
    int cx = x;
    for (const char* p = text; *p; ++p) {
        if (*p == ' ') { cx += 4 * scale; continue; }
        drawChar(r, cx, y, *p, scale);
        cx += 6 * scale;
    }
}

} // namespace sm
