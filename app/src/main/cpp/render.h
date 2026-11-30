// render.h - Rasterizador por software (SDF anti-aliasing) + UI del panel flotante.
// C++17 puro, sin dependencias de plataforma.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <string>
#include <vector>

namespace pk {

// ------------------------------------------------------------------ colores / lienzo
struct Col { uint8_t r, g, b, a; };
inline Col C(int r, int g, int b, int a = 255) { return Col{(uint8_t)r, (uint8_t)g, (uint8_t)b, (uint8_t)a}; }
inline Col withA(Col c, float k) { c.a = (uint8_t)std::lround(c.a * k); return c; }
inline float clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }
inline float smooth(float a, float b, float x) { float t = clamp01((x - a) / (b - a)); return t * t * (3 - 2 * t); }
inline Col lerp(Col a, Col b, float t) {
    t = clamp01(t);
    return Col{(uint8_t)(a.r + (b.r - a.r) * t + .5f), (uint8_t)(a.g + (b.g - a.g) * t + .5f),
               (uint8_t)(a.b + (b.b - a.b) * t + .5f), (uint8_t)(a.a + (b.a - a.a) * t + .5f)};
}

// Pixeles premultiplicados; bytes en memoria R,G,B,A (compatible con RGBA_8888 de Android)
struct Canvas {
    int w = 0, h = 0;
    std::vector<uint32_t> px;
    void init(int W, int H) { w = W; h = H; px.assign((size_t)W * H, 0u); }

    inline void blend(int x, int y, Col c, float cov) {
        if ((unsigned)x >= (unsigned)w || (unsigned)y >= (unsigned)h) return;
        int a = (int)(c.a * cov + .5f);
        if (a <= 0) return;
        int r = (c.r * a + 127) / 255, g = (c.g * a + 127) / 255, b = (c.b * a + 127) / 255;
        uint32_t& d = px[(size_t)y * w + x];
        if (a >= 255) { d = (uint32_t)r | ((uint32_t)g << 8) | ((uint32_t)b << 16) | 0xFF000000u; return; }
        int ia = 255 - a;
        int dr = d & 255, dg = (d >> 8) & 255, db = (d >> 16) & 255, da = (int)(d >> 24);
        dr = std::min(255, r + (dr * ia + 127) / 255);
        dg = std::min(255, g + (dg * ia + 127) / 255);
        db = std::min(255, b + (db * ia + 127) / 255);
        da = std::min(255, a + (da * ia + 127) / 255);
        d = (uint32_t)dr | ((uint32_t)dg << 8) | ((uint32_t)db << 16) | ((uint32_t)da << 24);
    }
};

inline void blit(Canvas& dst, const Canvas& src, int ox, int oy) {
    for (int y = 0; y < src.h; ++y) {
        int dy = oy + y;
        if (dy < 0 || dy >= dst.h) continue;
        int xs = std::max(0, -ox), xe = std::min(src.w, dst.w - ox);
        for (int x = xs; x < xe; ++x) {
            uint32_t s = src.px[(size_t)y * src.w + x];
            uint32_t a = s >> 24;
            if (!a) continue;
            uint32_t& d = dst.px[(size_t)dy * dst.w + ox + x];
            if (a == 255) { d = s; continue; }
            uint32_t ia = 255 - a;
            uint32_t ch[4];
            for (int k = 0; k < 4; ++k)
                ch[k] = std::min(255u, ((s >> (8 * k)) & 255) + ((((d >> (8 * k)) & 255) * ia + 127) / 255));
            d = ch[0] | (ch[1] << 8) | (ch[2] << 16) | (ch[3] << 24);
        }
    }
}

inline void dimCanvas(Canvas& c, float k) {
    int ki = (int)(k * 256);
    for (auto& p : c.px) {
        uint32_t r = ((p & 255) * ki) >> 8, g = (((p >> 8) & 255) * ki) >> 8, b = (((p >> 16) & 255) * ki) >> 8;
        p = r | (g << 8) | (b << 16) | 0xFF000000u;
    }
}

// oscurece (negro con alfa k) por encima de lo ya dibujado
inline void dimOver(Canvas& c, float k) {
    int ki = (int)((1.f - k) * 256), add = (int)(k * 255);
    for (auto& p : c.px) {
        uint32_t r = ((p & 255) * ki) >> 8, g = (((p >> 8) & 255) * ki) >> 8, b = (((p >> 16) & 255) * ki) >> 8;
        uint32_t a = std::min<uint32_t>(255u, (((p >> 24) * ki) >> 8) + add);
        p = r | (g << 8) | (b << 16) | (a << 24);
    }
}

// ------------------------------------------------------------------ primitivas SDF
template <class SDF, class PAINT>
inline void fill(Canvas& cv, float x0, float y0, float x1, float y1, SDF sdf, PAINT paint) {
    int ix0 = std::max(0, (int)std::floor(x0)), iy0 = std::max(0, (int)std::floor(y0));
    int ix1 = std::min(cv.w, (int)std::ceil(x1)), iy1 = std::min(cv.h, (int)std::ceil(y1));
    for (int y = iy0; y < iy1; ++y)
        for (int x = ix0; x < ix1; ++x) {
            float fx = x + .5f, fy = y + .5f;
            float d = sdf(fx, fy);
            float cov = clamp01(.5f - d);
            if (cov <= 0) continue;
            cv.blend(x, y, paint(fx, fy, d), cov);
        }
}
template <class SDF>
inline void fillS(Canvas& cv, float x0, float y0, float x1, float y1, SDF sdf, Col c) {
    fill(cv, x0, y0, x1, y1, sdf, [&](float, float, float) { return c; });
}

inline float sdRR(float px, float py, float cx, float cy, float hw, float hh, float r) {
    float qx = std::fabs(px - cx) - (hw - r), qy = std::fabs(py - cy) - (hh - r);
    float ox = std::fmax(qx, 0.f), oy = std::fmax(qy, 0.f);
    return std::sqrt(ox * ox + oy * oy) + std::fmin(std::fmax(qx, qy), 0.f) - r;
}

inline void rrect(Canvas& cv, float x, float y, float w, float h, float r, Col c) {
    float cx = x + w / 2, cy = y + h / 2;
    fillS(cv, x - 1, y - 1, x + w + 1, y + h + 1, [&](float px, float py) { return sdRR(px, py, cx, cy, w / 2, h / 2, r); }, c);
}
inline void rrectDiag(Canvas& cv, float x, float y, float w, float h, float r, Col a, Col b) {
    float cx = x + w / 2, cy = y + h / 2;
    fill(cv, x - 1, y - 1, x + w + 1, y + h + 1, [&](float px, float py) { return sdRR(px, py, cx, cy, w / 2, h / 2, r); },
         [&](float px, float py, float) { return lerp(a, b, ((px - x) / w + (py - y) / h) * .5f); });
}
inline void circle(Canvas& cv, float cx, float cy, float r, Col c) {
    fillS(cv, cx - r - 1, cy - r - 1, cx + r + 1, cy + r + 1,
          [&](float px, float py) { return std::hypot(px - cx, py - cy) - r; }, c);
}
inline void segment(Canvas& cv, float ax, float ay, float bx, float by, float t, Col c) {
    float bax = bx - ax, bay = by - ay, bb = bax * bax + bay * bay;
    fillS(cv, std::min(ax, bx) - t - 1, std::min(ay, by) - t - 1, std::max(ax, bx) + t + 1, std::max(ay, by) + t + 1,
          [&](float px, float py) {
              float pax = px - ax, pay = py - ay;
              float h = clamp01((pax * bax + pay * bay) / bb);
              return std::hypot(pax - bax * h, pay - bay * h) - t / 2;
          }, c);
}
inline void ringRR(Canvas& cv, float cx, float cy, float half, float r, float t, Col c) {
    fillS(cv, cx - half - 2, cy - half - 2, cx + half + 2, cy + half + 2,
          [&](float px, float py) { return std::fabs(sdRR(px, py, cx, cy, half, half, r) + t / 2) - t / 2; }, c);
}
inline void shadow(Canvas& cv, float x, float y, float w, float h, float r, float blur, Col c) {
    float cx = x + w / 2, cy = y + h / 2;
    int x0 = std::max(0, (int)std::floor(x - blur)), y0 = std::max(0, (int)std::floor(y - blur));
    int x1 = std::min(cv.w, (int)std::ceil(x + w + blur)), y1 = std::min(cv.h, (int)std::ceil(y + h + blur));
    for (int py = y0; py < y1; ++py)
        for (int px = x0; px < x1; ++px) {
            float d = sdRR(px + .5f, py + .5f, cx, cy, w / 2, h / 2, r);
            if (d >= blur) continue;
            float t = d <= 0 ? 1.f : 1.f - d / blur;
            cv.blend(px, py, c, t * t);
        }
}

struct Poly {  // poligono convexo
    float x[4] = {}, y[4] = {}, nx[4] = {}, ny[4] = {};
    int n = 0;
    Poly(const float* p, int cnt) {
        n = cnt;
        float mx = 0, my = 0;
        for (int i = 0; i < n; ++i) { x[i] = p[2 * i]; y[i] = p[2 * i + 1]; mx += x[i] / n; my += y[i] / n; }
        for (int i = 0; i < n; ++i) {
            int j = (i + 1) % n;
            float ex = x[j] - x[i], ey = y[j] - y[i], l = std::hypot(ex, ey);
            nx[i] = ey / l; ny[i] = -ex / l;
            if (nx[i] * (mx - x[i]) + ny[i] * (my - y[i]) > 0) { nx[i] = -nx[i]; ny[i] = -ny[i]; }
        }
    }
    float d(float px, float py) const {
        float m = -1e9f;
        for (int i = 0; i < n; ++i) m = std::fmax(m, nx[i] * (px - x[i]) + ny[i] * (py - y[i]));
        return m;
    }
};

// ------------------------------------------------------------------ palos
enum Suit { SPADE = 0, HEART = 1, DIAMOND = 2, CLUB = 3 };

inline float heartSD(float px, float py) {  // iq, y hacia arriba, punta en (0,0)
    px = std::fabs(px);
    if (py + px > 1.f) return std::hypot(px - .25f, py - .75f) - 0.35355339f;
    float d1 = px * px + (py - 1.f) * (py - 1.f);
    float m = .5f * std::fmax(px + py, 0.f);
    float d2 = (px - m) * (px - m) + (py - m) * (py - m);
    return std::sqrt(std::fmin(d1, d2)) * ((px - py) > 0 ? 1.f : -1.f);
}

inline void drawSuit(Canvas& cv, int suit, float cx, float cy, float z, Col col) {
    float x0 = cx - z, x1 = cx + z, y0 = cy - z, y1 = cy + z;
    switch (suit) {
    case DIAMOND: {
        float hw = .45f * z, hh = .62f * z, k = hw * hh / std::sqrt(hw * hw + hh * hh);
        fillS(cv, x0, y0, x1, y1, [&](float x, float y) { return (std::fabs(x - cx) / hw + std::fabs(y - cy) / hh - 1.f) * k; }, col);
        break; }
    case HEART: {
        float u = .86f * z;
        fillS(cv, x0, y0, x1, y1, [&](float x, float y) { return heartSD((x - cx) / u, .55f - (y - cy) / u) * u; }, col);
        break; }
    case SPADE: {
        float u = .86f * z, oy = cy - .1f * z;
        float tp[6] = {cx, cy + .05f * z, cx - .22f * z, cy + .58f * z, cx + .22f * z, cy + .58f * z};
        Poly st(tp, 3);
        fillS(cv, x0, y0, x1, y1, [&](float x, float y) {
            return std::fmin(heartSD((x - cx) / u, .55f + (y - oy) / u) * u, st.d(x, y)); }, col);
        break; }
    case CLUB: {
        float r = .27f * z;
        float tp[6] = {cx, cy - .05f * z, cx - .2f * z, cy + .6f * z, cx + .2f * z, cy + .6f * z};
        Poly st(tp, 3);
        fillS(cv, x0, y0, x1, y1, [&](float x, float y) {
            float a = std::hypot(x - cx, y - (cy - .28f * z)) - r;
            float b = std::hypot(x - (cx - .29f * z), y - (cy + .1f * z)) - r;
            float c = std::hypot(x - (cx + .29f * z), y - (cy + .1f * z)) - r;
            return std::fmin(std::fmin(a, b), std::fmin(c, st.d(x, y))); }, col);
        break; }
    }
}

// ------------------------------------------------------------------ texto (fuente 5x7 suavizada)
static const char* const GLYPHS[37] = {
    "01110" "10001" "10001" "11111" "10001" "10001" "10001",  // A
    "11110" "10001" "10001" "11110" "10001" "10001" "11110",  // B
    "01110" "10001" "10000" "10000" "10000" "10001" "01110",  // C
    "11110" "10001" "10001" "10001" "10001" "10001" "11110",  // D
    "11111" "10000" "10000" "11110" "10000" "10000" "11111",  // E
    "11111" "10000" "10000" "11110" "10000" "10000" "10000",  // F
    "01110" "10001" "10000" "10111" "10001" "10001" "01111",  // G
    "10001" "10001" "10001" "11111" "10001" "10001" "10001",  // H
    "01110" "00100" "00100" "00100" "00100" "00100" "01110",  // I
    "00111" "00010" "00010" "00010" "00010" "10010" "01100",  // J
    "10001" "10010" "10100" "11000" "10100" "10010" "10001",  // K
    "10000" "10000" "10000" "10000" "10000" "10000" "11111",  // L
    "10001" "11011" "10101" "10101" "10001" "10001" "10001",  // M
    "10001" "11001" "10101" "10011" "10001" "10001" "10001",  // N
    "01110" "10001" "10001" "10001" "10001" "10001" "01110",  // O
    "11110" "10001" "10001" "11110" "10000" "10000" "10000",  // P
    "01110" "10001" "10001" "10001" "10101" "10010" "01101",  // Q
    "11110" "10001" "10001" "11110" "10100" "10010" "10001",  // R
    "01111" "10000" "10000" "01110" "00001" "00001" "11110",  // S
    "11111" "00100" "00100" "00100" "00100" "00100" "00100",  // T
    "10001" "10001" "10001" "10001" "10001" "10001" "01110",  // U
    "10001" "10001" "10001" "10001" "10001" "01010" "00100",  // V
    "10001" "10001" "10001" "10101" "10101" "10101" "01010",  // W
    "10001" "10001" "01010" "00100" "01010" "10001" "10001",  // X
    "10001" "10001" "01010" "00100" "00100" "00100" "00100",  // Y
    "11111" "00001" "00010" "00100" "01000" "10000" "11111",  // Z
    "01110" "10001" "10011" "10101" "11001" "10001" "01110",  // 0
    "00100" "01100" "00100" "00100" "00100" "00100" "01110",  // 1
    "01110" "10001" "00001" "00010" "00100" "01000" "11111",  // 2
    "11110" "00001" "00001" "01110" "00001" "00001" "11110",  // 3
    "00010" "00110" "01010" "10010" "11111" "00010" "00010",  // 4
    "11111" "10000" "11110" "00001" "00001" "10001" "01110",  // 5
    "00110" "01000" "10000" "11110" "10001" "10001" "01110",  // 6
    "11111" "00001" "00010" "00100" "01000" "01000" "01000",  // 7
    "01110" "10001" "10001" "01110" "10001" "10001" "01110",  // 8
    "01110" "10001" "10001" "01111" "00001" "00010" "01100",  // 9
    "01110" "10001" "00001" "00010" "00100" "00000" "00100",  // ?
};

inline const char* glyphFor(wchar_t ch, int& accent, bool& flip) {
    accent = 0; flip = false;
    switch ((unsigned)ch) {
    case 0xC1: ch = L'A'; accent = 1; break;
    case 0xC9: ch = L'E'; accent = 1; break;
    case 0xCD: ch = L'I'; accent = 1; break;
    case 0xD3: ch = L'O'; accent = 1; break;
    case 0xDA: ch = L'U'; accent = 1; break;
    case 0xBF: ch = L'?'; flip = true; break;
    }
    if (ch >= L'A' && ch <= L'Z') return GLYPHS[ch - L'A'];
    if (ch >= L'0' && ch <= L'9') return GLYPHS[26 + ch - L'0'];
    if (ch == L'?') return GLYPHS[36];
    return nullptr;
}

inline float glyphCell(const char* g, int cx, int cy) {
    if (cx < 0 || cx > 4 || cy < 0 || cy > 6) return 0.f;
    return g[cy * 5 + cx] == '1' ? 1.f : 0.f;
}

inline void drawGlyph(Canvas& cv, const char* g, float gx, float gy, float cell, Col col, bool bold, bool flip) {
    int x0 = (int)std::floor(gx - 1), x1 = (int)std::ceil(gx + 5 * cell + 1);
    int y0 = (int)std::floor(gy - 1), y1 = (int)std::ceil(gy + 7 * cell + 1);
    float lo = bold ? .22f : .38f, hi = bold ? .50f : .66f;
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x) {
            float u = (x + .5f - gx) / cell - .5f, v = (y + .5f - gy) / cell - .5f;
            if (flip) v = 6.f - v;
            int iu = (int)std::floor(u), iv = (int)std::floor(v);
            float fu = u - iu, fv = v - iv;
            float a = glyphCell(g, iu, iv), b = glyphCell(g, iu + 1, iv);
            float c = glyphCell(g, iu, iv + 1), d = glyphCell(g, iu + 1, iv + 1);
            float val = (a * (1 - fu) + b * fu) * (1 - fv) + (c * (1 - fu) + d * fu) * fv;
            float cov = smooth(lo, hi, val);
            if (cov > 0) cv.blend(x, y, col, cov);
        }
}

inline float textWidth(const wchar_t* s, float h) { return ((float)std::wcslen(s) * 6.f - 1.f) * h / 7.f; }

// align: 0 izquierda, 1 centro, 2 derecha. h = alto de las mayusculas en px
inline void drawText(Canvas& cv, const wchar_t* s, float x, float y, float h, Col col, int align = 0, bool bold = true) {
    float cell = h / 7.f, w = textWidth(s, h);
    if (align == 1) x -= w / 2; else if (align == 2) x -= w;
    for (const wchar_t* p = s; *p; ++p, x += 6 * cell) {
        int acc; bool flip;
        const char* g = glyphFor(*p, acc, flip);
        if (!g) continue;
        drawGlyph(cv, g, x, y, cell, col, bold, flip);
        if (acc) segment(cv, x + 3.5f * cell, y - 1.7f * cell, x + 2.3f * cell, y - .5f * cell, cell * .8f, col);
    }
}

// ------------------------------------------------------------------ cartas y datos
struct Card { const wchar_t* rank; int suit; bool dim; };
struct Hand { const wchar_t* name; Card cards[5]; };

static const Hand HANDS[10] = {
    {L"ESCALERA REAL",     {{L"A", SPADE, 0}, {L"K", SPADE, 0}, {L"Q", SPADE, 0}, {L"J", SPADE, 0}, {L"10", SPADE, 0}}},
    {L"ESCALERA DE COLOR", {{L"10", HEART, 0}, {L"9", HEART, 0}, {L"8", HEART, 0}, {L"7", HEART, 0}, {L"6", HEART, 0}}},
    {L"POKER",             {{L"Q", HEART, 0}, {L"Q", SPADE, 0}, {L"Q", DIAMOND, 0}, {L"Q", CLUB, 0}, {L"5", DIAMOND, 1}}},
    {L"FULL",              {{L"A", DIAMOND, 0}, {L"A", SPADE, 0}, {L"A", HEART, 0}, {L"7", CLUB, 0}, {L"7", DIAMOND, 0}}},
    {L"COLOR",             {{L"A", DIAMOND, 0}, {L"J", DIAMOND, 0}, {L"8", DIAMOND, 0}, {L"5", DIAMOND, 0}, {L"7", DIAMOND, 0}}},
    {L"ESCALERA",          {{L"10", HEART, 0}, {L"9", SPADE, 0}, {L"8", DIAMOND, 0}, {L"7", CLUB, 0}, {L"6", SPADE, 0}}},
    {L"TR\u00CDO",         {{L"Q", HEART, 0}, {L"Q", SPADE, 0}, {L"Q", DIAMOND, 0}, {L"7", CLUB, 1}, {L"6", SPADE, 1}}},
    {L"DOBLE PAREJA",      {{L"J", HEART, 0}, {L"J", CLUB, 0}, {L"9", DIAMOND, 0}, {L"9", CLUB, 0}, {L"2", DIAMOND, 1}}},
    {L"PAREJA",            {{L"Q", SPADE, 0}, {L"Q", HEART, 0}, {L"6", HEART, 1}, {L"9", CLUB, 1}, {L"2", DIAMOND, 1}}},
    {L"CARTA ALTA",        {{L"A", HEART, 0}, {L"Q", CLUB, 1}, {L"6", SPADE, 1}, {L"5", DIAMOND, 1}, {L"10", CLUB, 1}}},
};

inline void drawCard(Canvas& cv, float x, float y, float w, float h, const Card& c) {
    float k = c.dim ? .30f : 1.f, rad = w * .14f;
    shadow(cv, x, y + h * .03f, w, h, rad, w * .14f, withA(C(0, 0, 0, 120), k));
    rrectDiag(cv, x, y, w, h, rad, withA(C(255, 255, 255), k), withA(C(214, 221, 238), k));
    bool red = (c.suit == HEART || c.suit == DIAMOND);
    Col ink = withA(red ? C(228, 36, 60) : C(22, 26, 42), k);
    float th = h * .25f;
    drawText(cv, c.rank, x + w * .1f, y + h * .06f, th, ink, 0, true);
    drawSuit(cv, c.suit, x + w * .1f + textWidth(c.rank, th) / 2, y + h * .54f, h * .16f, ink);
    drawSuit(cv, c.suit, x + w * .64f, y + h * .72f, h * .34f, withA(ink, .22f));
}

// ------------------------------------------------------------------ fondo y panel
inline void renderBg(Canvas& cv, int W, int H, float dp) {
    cv.init(W, H);
    float gx = W * .15f, gy = H * .12f, rr = std::max(W, H) * .55f;
    for (int y = 0; y < H; ++y) {
        float t = (float)y / H;
        float br = 10 + 12 * t, bg = 13 + 12 * t, bb = 24 + 26 * t;
        for (int x = 0; x < W; ++x) {
            float dx = x - gx, dy = y - gy;
            float glow = std::exp(-(dx * dx + dy * dy) / (rr * rr)) * 46.f;
            int r = (int)(br + glow * .35f), g = (int)(bg + glow * .6f), b = (int)(bb + glow);
            cv.px[(size_t)y * W + x] = (uint32_t)r | ((uint32_t)g << 8) | ((uint32_t)b << 16) | 0xFF000000u;
        }
    }
    Col f = C(255, 255, 255, 12);
    drawSuit(cv, SPADE, W * .82f, H * .12f, 70 * dp, f);
    drawSuit(cv, HEART, W * .12f, H * .42f, 90 * dp, f);
    drawSuit(cv, DIAMOND, W * .85f, H * .70f, 80 * dp, f);
    drawSuit(cv, CLUB, W * .2f, H * .9f, 75 * dp, f);
}

struct Rect {
    float x = 0, y = 0, w = 0, h = 0;
    bool in(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};

// i: 0 reducir, 1 ampliar, 2 minimizar, 3 maximizar, 4 cerrar
inline void btnPos(const Rect& r, float dp, int i, float& cx, float& cy) {
    float bs = 28 * dp, gap = 6 * dp;
    cx = r.x + r.w - 8 * dp - bs / 2 - (4 - i) * (bs + gap);
    cy = r.y + 46 * dp / 2;
}

inline void renderPanel(Canvas& cv, int rw, int rh, float dp, bool maxi) {
    int M = maxi ? 0 : (int)(20 * dp);
    cv.init(rw + 2 * M, rh + 2 * M);
    float x = (float)M, y = (float)M, w = (float)rw, h = (float)rh;
    float rad = maxi ? 0.f : 18 * dp, tb = 46 * dp, cx = x + w / 2, cy = y + h / 2;
    if (!maxi) shadow(cv, x, y + 6 * dp, w, h, rad, 16 * dp, C(0, 0, 0, 150));

    auto body = [&](float px, float py) { return sdRR(px, py, cx, cy, w / 2, h / 2, rad); };
    fill(cv, x - 1, y - 1, x + w + 1, y + h + 1, body, [&](float, float py, float d) {
        Col c = lerp(C(22, 27, 48), C(11, 14, 27), (py - y) / h);
        if (d > -1.f * dp) c = lerp(c, C(255, 255, 255), .16f);
        return c; });

    // barra de titulo
    fill(cv, x - 1, y - 1, x + w + 1, y + tb + 1,
         [&](float px, float py) { return std::max(body(px, py), py - (y + tb)); },
         [&](float px, float, float) { return lerp(C(36, 130, 248), C(14, 74, 196), (px - x) / w); });

    // botones: [-] [+] [_] [ ] [x]
    Rect pr{x, y, w, h};
    float bs = 28 * dp, bcx[5], bcy[5];
    for (int i = 0; i < 5; ++i) btnPos(pr, dp, i, bcx[i], bcy[i]);
    for (int i = 0; i < 5; ++i)
        circle(cv, bcx[i], bcy[i], bs / 2, i == 4 ? C(255, 80, 96, 110) : (i < 2 ? C(255, 255, 255, 70) : C(255, 255, 255, 50)));
    Col wh = C(255, 255, 255);
    float t = 2.2f * dp, z = .2f * bs;
    segment(cv, bcx[0] - z, bcy[0], bcx[0] + z, bcy[0], t, wh);                        // reducir
    segment(cv, bcx[1] - z, bcy[1], bcx[1] + z, bcy[1], t, wh);                        // ampliar
    segment(cv, bcx[1], bcy[1] - z, bcx[1], bcy[1] + z, t, wh);
    segment(cv, bcx[2] - .17f * bs, bcy[2] + .17f * bs, bcx[2] + .17f * bs, bcy[2] + .17f * bs, t, wh);  // minimizar
    if (!maxi) ringRR(cv, bcx[3], bcy[3], .17f * bs, 2.5f * dp, t * .85f, wh);
    else {
        ringRR(cv, bcx[3] + .06f * bs, bcy[3] - .06f * bs, .13f * bs, 2 * dp, t * .8f, wh);
        ringRR(cv, bcx[3] - .04f * bs, bcy[3] + .04f * bs, .13f * bs, 2 * dp, t * .8f, wh);
    }
    float q = .15f * bs;
    segment(cv, bcx[4] - q, bcy[4] - q, bcx[4] + q, bcy[4] + q, t, wh);
    segment(cv, bcx[4] - q, bcy[4] + q, bcx[4] + q, bcy[4] - q, t, wh);

    const wchar_t* title = L"RANKING DE MANOS";
    float availT = bcx[0] - bs / 2 - 8 * dp - (x + 14 * dp);
    float th = std::min(tb * .34f, availT * 7.f / (16 * 6 - 1));
    drawText(cv, title, x + 14 * dp, y + (tb - th) / 2, th, C(255, 255, 255));

    // filas
    float pad = 12 * dp, top = y + tb + pad * .6f, bottom = y + h - pad * .9f;
    float rowH = (bottom - top) / 10.f;
    float cw = std::min(rowH * .80f * .72f, (w * .5f) / 5.4f), chh = cw / .72f, gap = cw * .12f;
    float cardsW = 5 * cw + 4 * gap, cardsX = x + w - pad - cardsW;

    for (int i = 0; i < 10; ++i) {
        float ry = top + i * rowH + 2, rh = rowH - 4;
        rrect(cv, x + pad * .5f, ry, w - pad, rh, rh * .22f, i % 2 ? C(255, 255, 255, 38) : C(255, 255, 255, 20));

        float tt = i / 9.f;
        float d = std::min(rh * .5f, 34 * dp), bx = x + pad, by = ry + (rh - d) / 2;
        circle(cv, bx + d / 2, by + d / 2, d / 2,
               lerp(C(255, 200, 40), C(70, 140, 255), tt));
        wchar_t num[3] = {(wchar_t)(L'0' + (i + 1) % 10), 0, 0};
        if (i == 9) { num[0] = L'1'; num[1] = L'0'; }
        float nh = d * (i == 9 ? .36f : .46f);
        drawText(cv, num, bx + d / 2, by + (d - nh) / 2, nh, C(14, 17, 30), 1);

        // nombre: una o dos lineas segun lo que quede mas grande
        float nx = bx + d + pad * .45f, avail = cardsX - nx - 6 * dp;
        const wchar_t* nm = HANDS[i].name;
        int n = (int)std::wcslen(nm);
        float hS = std::min(rh * .30f, avail * 7.f / (n * 6 - 1));
        int best = -1;
        for (int k = 1; k < n; ++k)
            if (nm[k] == L' ' && (best < 0 || std::abs(k - n / 2) < std::abs(best - n / 2))) best = k;
        float hD = 0;
        if (best > 0) hD = std::min(rh * .24f, avail * 7.f / (std::max(best, n - best - 1) * 6 - 1));
        Col nc = C(236, 241, 255);
        if (hD > hS * 1.02f) {
            std::wstring a(nm, best), b(nm + best + 1);
            float tot = 2 * hD + .35f * hD, sy = ry + (rh - tot) / 2;
            drawText(cv, a.c_str(), nx, sy, hD, nc);
            drawText(cv, b.c_str(), nx, sy + 1.35f * hD, hD, nc);
        } else {
            drawText(cv, nm, nx, ry + (rh - hS) / 2, hS, nc);
        }

        float cyy = ry + (rh - chh) / 2;
        for (int k = 0; k < 5; ++k) drawCard(cv, cardsX + k * (cw + gap), cyy, cw, chh, HANDS[i].cards[k]);
    }

    if (!maxi) {  // asa de redimensionado
        float X = x + w - 8 * dp, Y = y + h - 8 * dp;
        for (int i = 1; i <= 3; ++i) segment(cv, X - 6 * dp * i, Y, X, Y - 6 * dp * i, 2.2f * dp, C(255, 255, 255, 150));
    }
}

// ------------------------------------------------------------------ UI / estado
struct Ui {
    int W = 0, H = 0;
    float dp = 2.75f;
    float px = 0, py = 0, pw = 0, ph = 0;  // geometria ventana
    float bx = 0, by = 0;                  // burbuja (minimizado)
    bool minimized = false, maximized = false, confirm = false, quit = false, inited = false;
    Canvas bg, pcv;
    int pcw = 0, pch = 0;
    bool pcMax = false;
    float pcDp = 0;

    enum Mode { NONE, B_0, B_1, B_2, B_3, B_4, DRAG, RESIZE, BUBBLE, D_NO, D_YES } mode = NONE;
    float gx = 0, gy = 0, moved = 0, lx = 0, ly = 0;

    float tbH() const { return 46 * dp; }
    float bubR() const { return 30 * dp; }
    int margin() const { return maximized ? 0 : (int)(20 * dp); }

    Rect panelRect() const {
        if (maximized) { float t = 28 * dp; return Rect{0, t, (float)W, H - t}; }
        return Rect{px, py, pw, ph};
    }

    void clampAll() {
        pw = std::min(std::max(pw, std::min(240 * dp, (float)W)), (float)W);
        ph = std::min(std::max(ph, std::min(400 * dp, (float)H)), (float)H);
        px = std::min(std::max(px, 0.f), W - pw);
        py = std::min(std::max(py, 0.f), H - ph);
        float r = bubR() + 4 * dp;
        bx = std::min(std::max(bx, r), W - r);
        by = std::min(std::max(by, r), H - r);
    }

    void resize(int w, int h, float d) {
        W = w; H = h; dp = d;
        if (!inited) {
            pw = std::min(W - 24 * dp, 420 * dp);
            ph = std::min(H - 80 * dp, pw * 1.75f);
            px = (W - pw) / 2; py = (H - ph) / 2;
            bx = W - bubR() - 8 * dp; by = H * .3f;
            inited = true;
        }
        clampAll();
        bg.w = 0;  // invalida fondo
    }

    // Cambia el tamano de la ventana manteniendo su centro (botones +/- y gesto de pellizco)
    void scaleWindow(float k) {
        float cx = px + pw / 2, cy = py + ph / 2;
        pw *= k; ph *= k;
        clampAll();
        px = cx - pw / 2; py = cy - ph / 2;
        clampAll();
    }
    void pinch(float k) { if (!minimized && !confirm && !maximized) scaleWindow(k); }

    void back() { confirm = !confirm; }

    void dlgRects(Rect& d, Rect& no, Rect& yes) const {
        float dw = std::min(W - 40 * dp, 320 * dp), dh = 190 * dp;
        d = Rect{(W - dw) / 2, (H - dh) / 2, dw, dh};
        float m = 16 * dp, bw = (dw - 3 * m) / 2, bh = 46 * dp;
        no = Rect{d.x + m, d.y + dh - m - bh, bw, bh};
        yes = Rect{d.x + 2 * m + bw, no.y, bw, bh};
    }

    // action: 0 down, 1 move, 2 up. Devuelve true si hay que redibujar.
    bool touch(int action, float x, float y) {
        if (action == 0) {
            mode = NONE; moved = 0; lx = x; ly = y;
            if (confirm) {
                Rect d, no, yes; dlgRects(d, no, yes);
                if (no.in(x, y)) mode = D_NO; else if (yes.in(x, y)) mode = D_YES;
                return false;
            }
            if (minimized) {
                if (std::hypot(x - bx, y - by) <= bubR() + 8 * dp) { mode = BUBBLE; gx = x - bx; gy = y - by; }
                return false;
            }
            Rect r = panelRect();
            if (!r.in(x, y)) return false;
            for (int i = 0; i < 5; ++i) {
                float cx, cy; btnPos(r, dp, i, cx, cy);
                if (std::hypot(x - cx, y - cy) <= 17 * dp) { mode = (Mode)(B_0 + i); return false; }
            }
            if (y < r.y + tbH()) { if (!maximized) { mode = DRAG; gx = x - px; gy = y - py; } return false; }
            if (!maximized && x > r.x + r.w - 56 * dp && y > r.y + r.h - 56 * dp) {
                mode = RESIZE; gx = r.x + r.w - x; gy = r.y + r.h - y;
            }
            return false;
        }
        if (action == 1) {
            moved += std::hypot(x - lx, y - ly); lx = x; ly = y;
            if (mode == DRAG) { px = x - gx; py = y - gy; clampAll(); return true; }
            if (mode == RESIZE) { pw = x + gx - px; ph = y + gy - py; clampAll(); return true; }
            if (mode == BUBBLE) { bx = x - gx; by = y - gy; clampAll(); return true; }
            return false;
        }
        // up
        Mode m = mode; mode = NONE;
        if (m == D_NO || m == D_YES) {
            Rect d, no, yes; dlgRects(d, no, yes);
            if (m == D_NO && no.in(x, y)) { confirm = false; return true; }
            if (m == D_YES && yes.in(x, y)) { quit = true; return true; }
            return false;
        }
        if (m >= B_0 && m <= B_4) {
            int idx = m - B_0;
            Rect r = panelRect(); float cx, cy; btnPos(r, dp, idx, cx, cy);
            if (std::hypot(x - cx, y - cy) > 20 * dp) return false;
            if (idx == 0) { if (maximized) maximized = false; else scaleWindow(1.f / 1.15f); }
            else if (idx == 1) { if (!maximized) scaleWindow(1.15f); }
            else if (idx == 2) { minimized = true; bx = std::min(std::max(px + pw - bubR(), bubR()), W - bubR()); by = py + tbH() / 2; clampAll(); }
            else if (idx == 3) maximized = !maximized;
            else confirm = true;
            return true;
        }
        if (m == BUBBLE) {
            if (moved < 10 * dp) { minimized = false; clampAll(); }
            else { bx = (bx < W / 2.f) ? bubR() + 8 * dp : W - bubR() - 8 * dp; }  // se pega al borde
            return true;
        }
        return false;
    }

    // ---- composicion (modo overlay: la ventana del sistema solo cubre lo que se dibuja)
    struct WinRect { int x, y, w, h; };

    WinRect windowRect() const {
        if (confirm) return WinRect{0, 0, W, H};
        if (minimized) {
            int s = (int)std::lround(2 * (bubR() + 18 * dp));
            return WinRect{(int)std::lround(bx) - s / 2, (int)std::lround(by) - s / 2, s, s};
        }
        Rect r = panelRect();
        int M = margin();
        return WinRect{(int)std::lround(r.x) - M, (int)std::lround(r.y) - M,
                       (int)std::lround(r.w) + 2 * M, (int)std::lround(r.h) + 2 * M};
    }

    void show() { minimized = false; confirm = false; clampAll(); }

    void drawBubble(Canvas& fr, float cx, float cy) {
        float r = bubR();
        shadow(fr, cx - r, cy - r + 4 * dp, 2 * r, 2 * r, r, 12 * dp, C(0, 0, 0, 160));
        fill(fr, cx - r - 1, cy - r - 1, cx + r + 1, cy + r + 1,
             [&](float x, float y) { return std::hypot(x - cx, y - cy) - r; },
             [&](float, float y, float d) {
                 Col c = lerp(C(48, 148, 255), C(14, 70, 200), (y - (cy - r)) / (2 * r));
                 return d > -1.2f * dp ? lerp(c, C(255, 255, 255), .35f) : c; });
        drawSuit(fr, SPADE, cx, cy, r * .5f, C(255, 255, 255));
    }

    // La ventana de confirmacion ocupa toda la pantalla, asi que usa coordenadas de pantalla.
    void drawDialog(Canvas& fr) {
        Rect d, no, yes; dlgRects(d, no, yes);
        shadow(fr, d.x, d.y + 8 * dp, d.w, d.h, 20 * dp, 22 * dp, C(0, 0, 0, 190));
        float cx = d.x + d.w / 2, cy = d.y + d.h / 2, rad = 20 * dp;
        fill(fr, d.x - 1, d.y - 1, d.x + d.w + 1, d.y + d.h + 1,
             [&](float x, float y) { return sdRR(x, y, cx, cy, d.w / 2, d.h / 2, rad); },
             [&](float, float y, float dd) {
                 Col c = lerp(C(30, 36, 64), C(18, 22, 42), (y - d.y) / d.h);
                 return dd > -1.f * dp ? lerp(c, C(255, 255, 255), .2f) : c; });
        float aw = d.w - 40 * dp;
        const wchar_t* t1 = L"\u00BFCERRAR PANEL?";
        const wchar_t* t2 = L"PUEDES MINIMIZARLO";
        float h1 = std::min(20 * dp, aw * 7.f / (std::wcslen(t1) * 6 - 1));
        float h2 = std::min(11 * dp, aw * 7.f / (std::wcslen(t2) * 6 - 1));
        drawText(fr, t1, cx, d.y + 26 * dp, h1, C(255, 255, 255), 1);
        drawText(fr, t2, cx, d.y + 26 * dp + h1 + 14 * dp, h2, C(170, 182, 214), 1);
        rrect(fr, no.x, no.y, no.w, no.h, 14 * dp, C(36, 130, 248));
        rrect(fr, yes.x, yes.y, yes.w, yes.h, 14 * dp, C(255, 255, 255, 30));
        float bh = 17 * dp;
        drawText(fr, L"NO", no.x + no.w / 2, no.y + (no.h - bh) / 2, bh, C(255, 255, 255), 1);
        drawText(fr, L"S\u00CD", yes.x + yes.w / 2, yes.y + (yes.h - bh) / 2, bh, C(255, 120, 132), 1);
    }

    // Dibuja el contenido de la ventana del sistema (fondo transparente).
    void composeWindow(Canvas& out) {
        if (W <= 0 || H <= 0) return;
        WinRect wr = windowRect();
        out.init(wr.w, wr.h);
        if (minimized) {
            drawBubble(out, bx - wr.x, by - wr.y);
        } else {
            Rect r = panelRect();
            int rw = (int)std::lround(r.w), rh = (int)std::lround(r.h);
            if (pcv.w == 0 || pcw != rw || pch != rh || pcMax != maximized || pcDp != dp) {
                renderPanel(pcv, rw, rh, dp, maximized);
                pcw = rw; pch = rh; pcMax = maximized; pcDp = dp;
            }
            blit(out, pcv, (int)std::lround(r.x) - margin() - wr.x, (int)std::lround(r.y) - margin() - wr.y);
        }
        if (confirm) { dimOver(out, .55f); drawDialog(out); }
    }
};

}  // namespace pk
