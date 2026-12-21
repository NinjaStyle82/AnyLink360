#include "renderer.h"
#include "manager_layout.h"
#include "shaders_compiled.h"

#include <math.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

namespace {

static const float kPi = 3.14159265358979323846f;

static void MakeOrtho2DColMajor(float out[16], float w, float h) {
    // Mapea x:[0..w] -> [-1..1], y:[0..h] -> [1..-1], z:[0..1] -> [0..1]
    memset(out, 0, sizeof(float) * 16);
    out[0]  = 2.0f / w;
    out[5]  = -2.0f / h;
    out[10] = 1.0f;
    out[12] = -1.0f;
    out[13] = 1.0f;
    out[15] = 1.0f;
}

static void MatMulColMajor(float out[16], const float a[16], const float b[16]) {
    float r[16];
    for (int col = 0; col < 4; ++col) {
        for (int row = 0; row < 4; ++row) {
            r[col * 4 + row] =
                a[0 * 4 + row] * b[col * 4 + 0] +
                a[1 * 4 + row] * b[col * 4 + 1] +
                a[2 * 4 + row] * b[col * 4 + 2] +
                a[3 * 4 + row] * b[col * 4 + 3];
        }
    }
    memcpy(out, r, sizeof(r));
}

static void MakeLookAtColMajor(
    float out[16],
    float eyeX, float eyeY, float eyeZ,
    float atX, float atY, float atZ
) {
    // Left-handed look-at (Direct3D Z+)
    float zx = atX - eyeX;
    float zy = atY - eyeY;
    float zz = atZ - eyeZ;
    float zLen = sqrtf(zx * zx + zy * zy + zz * zz);
    if (zLen < 1e-6f) zLen = 1.0f;
    zx /= zLen; zy /= zLen; zz /= zLen;

    // up = (0, 1, 0) -> xAxis = normalize(cross(up, zAxis))
    float xx = zz;
    float xy = 0.0f;
    float xz = -zx;
    float xLen = sqrtf(xx * xx + xy * xy + xz * xz);
    if (xLen < 1e-6f) {
        xx = 1.0f; xy = 0.0f; xz = 0.0f;
    } else {
        xx /= xLen; xy /= xLen; xz /= xLen;
    }

    // yAxis = cross(zAxis, xAxis)
    float yx = zy * xz - zz * xy;
    float yy = zz * xx - zx * xz;
    float yz = zx * xy - zy * xx;

    out[0] = xx; out[4] = xy; out[8]  = xz; out[12] = -(xx * eyeX + xy * eyeY + xz * eyeZ);
    out[1] = yx; out[5] = yy; out[9]  = yz; out[13] = -(yx * eyeX + yy * eyeY + yz * eyeZ);
    out[2] = zx; out[6] = zy; out[10] = zz; out[14] = -(zx * eyeX + zy * eyeY + zz * eyeZ);
    out[3] = 0;  out[7] = 0;  out[11] = 0;  out[15] = 1.0f;
}

static void MakePerspectiveLHColMajor(
    float out[16],
    float fovYRad,
    float aspect,
    float zn,
    float zf
) {
    float yScale = 1.0f / tanf(fovYRad * 0.5f);
    float xScale = yScale / aspect;
    memset(out, 0, sizeof(float) * 16);
    out[0]  = xScale;
    out[5]  = yScale;
    out[10] = zf / (zf - zn);
    out[11] = 1.0f;
    out[14] = -(zn * zf) / (zf - zn);
}

static void RotateXYZ(
    float x, float y, float z,
    float rx, float ry, float rz,
    float& ox, float& oy, float& oz
) {
    float cx = cosf(rx), sx = sinf(rx);
    float cy = cosf(ry), sy = sinf(ry);
    float cz = cosf(rz), sz = sinf(rz);

    // X
    float y1 = y * cx - z * sx;
    float z1 = y * sx + z * cx;
    float x1 = x;
    // Y
    float x2 = x1 * cy + z1 * sy;
    float z2 = -x1 * sy + z1 * cy;
    float y2 = y1;
    // Z
    ox = x2 * cz - y2 * sz;
    oy = x2 * sz + y2 * cz;
    oz = z2;
}

// Fuente bitmap 8x8 ASCII (0x20..0x7E, 95 caracteres)
static const unsigned char kFont8x8[95][8] = {
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, // ' '
    {0x18,0x18,0x18,0x18,0x18,0x00,0x18,0x00}, // '!'
    {0x6C,0x6C,0x24,0x00,0x00,0x00,0x00,0x00}, // '"'
    {0x6C,0xFE,0x6C,0x6C,0xFE,0x6C,0x00,0x00}, // '#'
    {0x18,0x3E,0x60,0x3C,0x06,0x7C,0x18,0x00}, // '$'
    {0x62,0x64,0x08,0x10,0x26,0x46,0x00,0x00}, // '%'
    {0x30,0x48,0x30,0x5A,0x44,0x3A,0x00,0x00}, // '&'
    {0x18,0x18,0x30,0x00,0x00,0x00,0x00,0x00}, // '\''
    {0x0C,0x18,0x30,0x30,0x30,0x18,0x0C,0x00}, // '('
    {0x30,0x18,0x0C,0x0C,0x0C,0x18,0x30,0x00}, // ')'
    {0x00,0x66,0x3C,0xFF,0x3C,0x66,0x00,0x00}, // '*'
    {0x00,0x18,0x18,0x7E,0x18,0x18,0x00,0x00}, // '+'
    {0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x30}, // ','
    {0x00,0x00,0x00,0x7E,0x00,0x00,0x00,0x00}, // '-'
    {0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x00}, // '.'
    {0x02,0x04,0x08,0x10,0x20,0x40,0x00,0x00}, // '/'
    {0x3C,0x66,0x6E,0x76,0x66,0x66,0x3C,0x00}, // '0'
    {0x18,0x38,0x18,0x18,0x18,0x18,0x7E,0x00}, // '1'
    {0x3C,0x66,0x06,0x1C,0x30,0x60,0x7E,0x00}, // '2'
    {0x3C,0x66,0x06,0x1C,0x06,0x66,0x3C,0x00}, // '3'
    {0x0C,0x1C,0x3C,0x6C,0x7E,0x0C,0x0C,0x00}, // '4'
    {0x7E,0x60,0x7C,0x06,0x06,0x66,0x3C,0x00}, // '5'
    {0x3C,0x60,0x7C,0x66,0x66,0x66,0x3C,0x00}, // '6'
    {0x7E,0x06,0x0C,0x18,0x30,0x30,0x30,0x00}, // '7'
    {0x3C,0x66,0x66,0x3C,0x66,0x66,0x3C,0x00}, // '8'
    {0x3C,0x66,0x66,0x3E,0x06,0x0C,0x38,0x00}, // '9'
    {0x00,0x18,0x18,0x00,0x18,0x18,0x00,0x00}, // ':'
    {0x00,0x18,0x18,0x00,0x18,0x18,0x30,0x00}, // ';'
    {0x0C,0x18,0x30,0x60,0x30,0x18,0x0C,0x00}, // '<'
    {0x00,0x00,0x7E,0x00,0x7E,0x00,0x00,0x00}, // '='
    {0x30,0x18,0x0C,0x06,0x0C,0x18,0x30,0x00}, // '>'
    {0x3C,0x66,0x0C,0x18,0x18,0x00,0x18,0x00}, // '?'
    {0x3C,0x66,0x6E,0x6A,0x6E,0x60,0x3C,0x00}, // '@'
    {0x18,0x3C,0x66,0x66,0x7E,0x66,0x66,0x00}, // 'A'
    {0x7C,0x66,0x66,0x7C,0x66,0x66,0x7C,0x00}, // 'B'
    {0x3C,0x66,0x60,0x60,0x60,0x66,0x3C,0x00}, // 'C'
    {0x78,0x6C,0x66,0x66,0x66,0x6C,0x78,0x00}, // 'D'
    {0x7E,0x60,0x60,0x78,0x60,0x60,0x7E,0x00}, // 'E'
    {0x7E,0x60,0x60,0x78,0x60,0x60,0x60,0x00}, // 'F'
    {0x3C,0x66,0x60,0x6E,0x66,0x66,0x3E,0x00}, // 'G'
    {0x66,0x66,0x66,0x7E,0x66,0x66,0x66,0x00}, // 'H'
    {0x3C,0x18,0x18,0x18,0x18,0x18,0x3C,0x00}, // 'I'
    {0x1E,0x0C,0x0C,0x0C,0x6C,0x6C,0x38,0x00}, // 'J'
    {0x66,0x6C,0x78,0x70,0x78,0x6C,0x66,0x00}, // 'K'
    {0x60,0x60,0x60,0x60,0x60,0x60,0x7E,0x00}, // 'L'
    {0x63,0x77,0x7F,0x6B,0x63,0x63,0x63,0x00}, // 'M'
    {0x66,0x76,0x7E,0x7E,0x6E,0x66,0x66,0x00}, // 'N'
    {0x3C,0x66,0x66,0x66,0x66,0x66,0x3C,0x00}, // 'O'
    {0x7C,0x66,0x66,0x7C,0x60,0x60,0x60,0x00}, // 'P'
    {0x3C,0x66,0x66,0x66,0x6A,0x6C,0x36,0x00}, // 'Q'
    {0x7C,0x66,0x66,0x7C,0x6C,0x66,0x66,0x00}, // 'R'
    {0x3C,0x66,0x60,0x3C,0x06,0x66,0x3C,0x00}, // 'S'
    {0x7E,0x18,0x18,0x18,0x18,0x18,0x18,0x00}, // 'T'
    {0x66,0x66,0x66,0x66,0x66,0x66,0x3C,0x00}, // 'U'
    {0x66,0x66,0x66,0x66,0x66,0x3C,0x18,0x00}, // 'V'
    {0x63,0x63,0x63,0x6B,0x7F,0x77,0x63,0x00}, // 'W'
    {0x66,0x66,0x3C,0x18,0x3C,0x66,0x66,0x00}, // 'X'
    {0x66,0x66,0x66,0x3C,0x18,0x18,0x18,0x00}, // 'Y'
    {0x7E,0x06,0x0C,0x18,0x30,0x60,0x7E,0x00}, // 'Z'
    {0x3C,0x30,0x30,0x30,0x30,0x30,0x3C,0x00}, // '['
    {0x40,0x20,0x10,0x08,0x04,0x02,0x00,0x00}, // '\\'
    {0x3C,0x0C,0x0C,0x0C,0x0C,0x0C,0x3C,0x00}, // ']'
    {0x18,0x3C,0x66,0x00,0x00,0x00,0x00,0x00}, // '^'
    {0x00,0x00,0x00,0x00,0x00,0x00,0x7E,0x00}, // '_'
    {0x30,0x18,0x0C,0x00,0x00,0x00,0x00,0x00}, // '`'
    {0x00,0x00,0x3C,0x06,0x3E,0x66,0x3E,0x00}, // 'a'
    {0x60,0x60,0x7C,0x66,0x66,0x66,0x7C,0x00}, // 'b'
    {0x00,0x00,0x3C,0x66,0x60,0x66,0x3C,0x00}, // 'c'
    {0x06,0x06,0x3E,0x66,0x66,0x66,0x3E,0x00}, // 'd'
    {0x00,0x00,0x3C,0x66,0x7E,0x60,0x3C,0x00}, // 'e'
    {0x1C,0x30,0x7C,0x30,0x30,0x30,0x30,0x00}, // 'f'
    {0x00,0x00,0x3E,0x66,0x66,0x3E,0x06,0x3C}, // 'g'
    {0x60,0x60,0x7C,0x66,0x66,0x66,0x66,0x00}, // 'h'
    {0x18,0x00,0x38,0x18,0x18,0x18,0x3C,0x00}, // 'i'
    {0x0C,0x00,0x1C,0x0C,0x0C,0x6C,0x38,0x00}, // 'j'
    {0x60,0x60,0x66,0x6C,0x78,0x6C,0x66,0x00}, // 'k'
    {0x38,0x18,0x18,0x18,0x18,0x18,0x3C,0x00}, // 'l'
    {0x00,0x00,0x6C,0x7E,0x6B,0x63,0x63,0x00}, // 'm'
    {0x00,0x00,0x7C,0x66,0x66,0x66,0x66,0x00}, // 'n'
    {0x00,0x00,0x3C,0x66,0x66,0x66,0x3C,0x00}, // 'o'
    {0x00,0x00,0x7C,0x66,0x66,0x7C,0x60,0x60}, // 'p'
    {0x00,0x00,0x3E,0x66,0x66,0x3E,0x06,0x06}, // 'q'
    {0x00,0x00,0x5C,0x66,0x60,0x60,0x60,0x00}, // 'r'
    {0x00,0x00,0x3E,0x60,0x3C,0x06,0x7C,0x00}, // 's'
    {0x30,0x30,0x7C,0x30,0x30,0x34,0x18,0x00}, // 't'
    {0x00,0x00,0x66,0x66,0x66,0x66,0x3E,0x00}, // 'u'
    {0x00,0x00,0x66,0x66,0x66,0x3C,0x18,0x00}, // 'v'
    {0x00,0x00,0x63,0x63,0x6B,0x7F,0x36,0x00}, // 'w'
    {0x00,0x00,0x66,0x3C,0x18,0x3C,0x66,0x00}, // 'x'
    {0x00,0x00,0x66,0x66,0x66,0x3E,0x06,0x3C}, // 'y'
    {0x00,0x00,0x7E,0x0C,0x18,0x30,0x7E,0x00}, // 'z'
    {0x0E,0x18,0x18,0x70,0x18,0x18,0x0E,0x00}, // '{'
    {0x18,0x18,0x18,0x18,0x18,0x18,0x18,0x00}, // '|'
    {0x70,0x18,0x18,0x0E,0x18,0x18,0x70,0x00}, // '}'
    {0x32,0x4C,0x00,0x00,0x00,0x00,0x00,0x00}  // '~'
};

// Glifos extendidos 8x8 (slots 95..119): polaco (18) + aleman (7)
static const unsigned char kFontExt8x8[25][8] = {
    {0x18,0x3C,0x66,0x66,0x7E,0x66,0x66,0x03}, // 95:  U+0104 (A ogonek)
    {0x00,0x00,0x3C,0x06,0x3E,0x66,0x3E,0x03}, // 96:  U+0105 (a ogonek)
    {0x0C,0x18,0x3C,0x66,0x60,0x66,0x3C,0x00}, // 97:  U+0106 (C acute)
    {0x0C,0x18,0x00,0x3C,0x60,0x60,0x3C,0x00}, // 98:  U+0107 (c acute)
    {0x7E,0x60,0x60,0x78,0x60,0x60,0x7E,0x0C}, // 99:  U+0118 (E ogonek)
    {0x00,0x00,0x3C,0x66,0x7E,0x60,0x3C,0x06}, // 100: U+0119 (e ogonek)
    {0x60,0x60,0x6C,0x78,0xF0,0x60,0x7E,0x00}, // 101: U+0141 (L stroke)
    {0x38,0x18,0x1C,0x38,0x70,0x18,0x3C,0x00}, // 102: U+0142 (l stroke)
    {0x0C,0x18,0x66,0x76,0x7E,0x6E,0x66,0x00}, // 103: U+0143 (N acute)
    {0x0C,0x18,0x00,0x7C,0x66,0x66,0x66,0x00}, // 104: U+0144 (n acute)
    {0x0C,0x18,0x3C,0x66,0x66,0x66,0x3C,0x00}, // 105: U+00D3 (O acute)
    {0x0C,0x18,0x00,0x3C,0x66,0x66,0x3C,0x00}, // 106: U+00F3 (o acute)
    {0x0C,0x18,0x3C,0x66,0x3C,0x06,0x7C,0x00}, // 107: U+015A (S acute)
    {0x0C,0x18,0x3E,0x60,0x3C,0x06,0x7C,0x00}, // 108: U+015B (s acute)
    {0x0C,0x18,0x7E,0x0C,0x18,0x30,0x7E,0x00}, // 109: U+0179 (Z acute)
    {0x0C,0x18,0x00,0x7E,0x0C,0x30,0x7E,0x00}, // 110: U+017A (z acute)
    {0x18,0x00,0x7E,0x0C,0x18,0x30,0x7E,0x00}, // 111: U+017B (Z dot above)
    {0x00,0x18,0x00,0x7E,0x0C,0x30,0x7E,0x00}, // 112: U+017C (z dot above)
    {0x66,0x00,0x3C,0x66,0x7E,0x66,0x66,0x00}, // 113: U+00C4 (A diaeresis)
    {0x66,0x00,0x3C,0x06,0x3E,0x66,0x3E,0x00}, // 114: U+00E4 (a diaeresis)
    {0x66,0x00,0x3C,0x66,0x66,0x66,0x3C,0x00}, // 115: U+00D6 (O diaeresis)
    {0x00,0x66,0x00,0x3C,0x66,0x66,0x3C,0x00}, // 116: U+00F6 (o diaeresis)
    {0x66,0x00,0x66,0x66,0x66,0x66,0x3C,0x00}, // 117: U+00DC (U diaeresis)
    {0x00,0x66,0x00,0x66,0x66,0x66,0x3E,0x00}, // 118: U+00FC (u diaeresis)
    {0x3C,0x66,0x66,0x7C,0x66,0x66,0x6C,0x60}  // 119: U+00DF (sharp s)
};

static const int kFontGlyphCount = 95 + 25;

static unsigned int DecodeUtf8Next(const char*& p) {
    unsigned char b0 = static_cast<unsigned char>(*p);
    if (b0 == 0u) return 0u;
    if (b0 < 0x80u) {
        ++p;
        return b0;
    }
    if ((b0 & 0xE0u) == 0xC0u) {
        unsigned char b1 = static_cast<unsigned char>(p[1]);
        if ((b1 & 0xC0u) == 0x80u) {
            unsigned int cp = (static_cast<unsigned int>(b0 & 0x1Fu) << 6) |
                              static_cast<unsigned int>(b1 & 0x3Fu);
            if (cp >= 0x80u) {
                p += 2;
                return cp;
            }
        }
    } else if ((b0 & 0xF0u) == 0xE0u) {
        unsigned char b1 = static_cast<unsigned char>(p[1]);
        if ((b1 & 0xC0u) == 0x80u) {
            unsigned char b2 = static_cast<unsigned char>(p[2]);
            if ((b2 & 0xC0u) == 0x80u) {
                unsigned int cp = (static_cast<unsigned int>(b0 & 0x0Fu) << 12) |
                                  (static_cast<unsigned int>(b1 & 0x3Fu) << 6) |
                                  static_cast<unsigned int>(b2 & 0x3Fu);
                if (cp >= 0x800u) {
                    p += 3;
                    return cp;
                }
            }
        }
    } else if ((b0 & 0xF8u) == 0xF0u) {
        unsigned char b1 = static_cast<unsigned char>(p[1]);
        if ((b1 & 0xC0u) == 0x80u) {
            unsigned char b2 = static_cast<unsigned char>(p[2]);
            if ((b2 & 0xC0u) == 0x80u) {
                unsigned char b3 = static_cast<unsigned char>(p[3]);
                if ((b3 & 0xC0u) == 0x80u) {
                    unsigned int cp = (static_cast<unsigned int>(b0 & 0x07u) << 18) |
                                      (static_cast<unsigned int>(b1 & 0x3Fu) << 12) |
                                      (static_cast<unsigned int>(b2 & 0x3Fu) << 6) |
                                      static_cast<unsigned int>(b3 & 0x3Fu);
                    if (cp >= 0x10000u && cp <= 0x10FFFFu) {
                        p += 4;
                        return cp;
                    }
                }
            }
        }
    }
    ++p;
    return '?';
}

static int CountUtf8Chars(const char* text) {
    if (!text) return 0;
    int count = 0;
    const char* p = text;
    while (*p != '\0') {
        DecodeUtf8Next(p);
        ++count;
    }
    return count;
}

static int MapCodepointToGlyphIndex(unsigned int cp) {
    if (cp >= 0x20u && cp <= 0x7Eu) {
        return static_cast<int>(cp - 0x20u);
    }
    switch (cp) {
        case 0x0104u: return 95;
        case 0x0105u: return 96;
        case 0x0106u: return 97;
        case 0x0107u: return 98;
        case 0x0118u: return 99;
        case 0x0119u: return 100;
        case 0x0141u: return 101;
        case 0x0142u: return 102;
        case 0x0143u: return 103;
        case 0x0144u: return 104;
        case 0x00D3u: return 105;
        case 0x00F3u: return 106;
        case 0x015Au: return 107;
        case 0x015Bu: return 108;
        case 0x0179u: return 109;
        case 0x017Au: return 110;
        case 0x017Bu: return 111;
        case 0x017Cu: return 112;
        case 0x00C4u: return 113;
        case 0x00E4u: return 114;
        case 0x00D6u: return 115;
        case 0x00F6u: return 116;
        case 0x00DCu: return 117;
        case 0x00FCu: return 118;
        case 0x00DFu: return 119;
        // Respaldo ASCII para otros caracteres Latin-1 o puntuacion externa (nombres BT)
        case 0x00C0u: case 0x00C1u: case 0x00C2u: case 0x00C3u: case 0x00C5u: return 'A' - 0x20;
        case 0x00E0u: case 0x00E1u: case 0x00E2u: case 0x00E3u: case 0x00E5u: return 'a' - 0x20;
        case 0x00C7u: return 'C' - 0x20;
        case 0x00E7u: return 'c' - 0x20;
        case 0x00C8u: case 0x00C9u: case 0x00CAu: case 0x00CBu: return 'E' - 0x20;
        case 0x00E8u: case 0x00E9u: case 0x00EAu: case 0x00EBu: return 'e' - 0x20;
        case 0x00CCu: case 0x00CDu: case 0x00CEu: case 0x00CFu: return 'I' - 0x20;
        case 0x00ECu: case 0x00EDu: case 0x00EEu: case 0x00EFu: return 'i' - 0x20;
        case 0x00D1u: return 'N' - 0x20;
        case 0x00F1u: return 'n' - 0x20;
        case 0x00D2u: case 0x00D4u: case 0x00D5u: return 'O' - 0x20;
        case 0x00F2u: case 0x00F4u: case 0x00F5u: return 'o' - 0x20;
        case 0x00D9u: case 0x00DAu: case 0x00DBu: return 'U' - 0x20;
        case 0x00F9u: case 0x00FAu: case 0x00FBu: return 'u' - 0x20;
        case 0x00DDu: case 0x0178u: return 'Y' - 0x20;
        case 0x00FDu: case 0x00FFu: return 'y' - 0x20;
        case 0x00A0u: return ' ' - 0x20;
        case 0x2013u: case 0x2014u: return '-' - 0x20;
        case 0x2018u: case 0x2019u: return '\'' - 0x20;
        case 0x201Cu: case 0x201Du: return '"' - 0x20;
        default: return '?' - 0x20;
    }
}

} // namespace

XboxClassicRenderer::XboxClassicRenderer()
    : m_device(NULL),
      m_declColor(NULL),
      m_declTex(NULL),
      m_vsColor(NULL),
      m_psColor(NULL),
      m_vsTex(NULL),
      m_psTex(NULL),
      m_glowTex(NULL),
      m_fontTex(NULL),
      m_width(1280),
      m_height(720),
      m_aspect(16.0f / 9.0f),
      m_is4x3(false),
      m_scaleX(1.0f),
      m_scaleY(1.0f),
      m_uiScale(1.0f),
      m_textScaleFloor(0.9f),
      m_safeMarginX(64.0f),
      m_safeMarginY(36.0f),
      m_texModeActive(false),
      m_boundTex(NULL) {
    memset(m_mvp, 0, sizeof(m_mvp));
}

XboxClassicRenderer::~XboxClassicRenderer() {
    Shutdown();
}

bool XboxClassicRenderer::Initialize() {
    ManagerLog("[RENDER] Initialize");
    IDirect3D9* d3d = Direct3DCreate9(D3D_SDK_VERSION);
    ManagerLog("[RENDER] Direct3DCreate9=%p", d3d);
    if (!d3d) {
        return false;
    }

    XVIDEO_MODE vm;
    memset(&vm, 0, sizeof(vm));
    __try {
        XGetVideoMode(&vm);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        memset(&vm, 0, sizeof(vm));
    }
    ManagerLog("[RENDER] video=%ux%u wide=%d", vm.dwDisplayWidth, vm.dwDisplayHeight,
               vm.fIsWideScreen ? 1 : 0);

    ManagerVideoModeIn modeIn;
    modeIn.width = vm.dwDisplayWidth;
    modeIn.height = vm.dwDisplayHeight;
    modeIn.wideScreen = (vm.fIsWideScreen != FALSE);
    int candidates[3][2];
    const int candidateCount = Manager_BuildBackbufferCandidates(modeIn, candidates);

    int chosenW = 0;
    int chosenH = 0;
    bool created = false;
    for (int attempt = 0; attempt < candidateCount && !created; ++attempt) {
        const int tryW = candidates[attempt][0];
        const int tryH = candidates[attempt][1];
        if (tryW <= 0 || tryH <= 0) continue;
        if (m_device) {
            m_device->Release();
            m_device = NULL;
        }
        D3DPRESENT_PARAMETERS d3dpp;
        memset(&d3dpp, 0, sizeof(d3dpp));
        d3dpp.BackBufferWidth        = static_cast<UINT>(tryW);
        d3dpp.BackBufferHeight       = static_cast<UINT>(tryH);
        d3dpp.BackBufferFormat       = D3DFMT_A8R8G8B8;
        d3dpp.BackBufferCount        = 1;
        d3dpp.MultiSampleType        = D3DMULTISAMPLE_NONE;
        d3dpp.SwapEffect             = D3DSWAPEFFECT_DISCARD;
        d3dpp.hDeviceWindow          = NULL;
        d3dpp.Windowed               = FALSE;
        // Sin depth buffer para caber holgadamente en los 10 MB de EDRAM hasta 1920x1080 nativo
        d3dpp.EnableAutoDepthStencil = FALSE;
        d3dpp.PresentationInterval   = D3DPRESENT_INTERVAL_ONE;

        HRESULT hr = d3d->CreateDevice(0, D3DDEVTYPE_HAL, NULL, 0, &d3dpp, &m_device);
        ManagerLog("[RENDER] CreateDevice attempt=%d %dx%d hr=0x%08X dev=%p",
                   attempt + 1, tryW, tryH, static_cast<unsigned>(hr), m_device);
        if (SUCCEEDED(hr) && m_device) {
            chosenW = tryW;
            chosenH = tryH;
            created = true;
        } else if (m_device) {
            m_device->Release();
            m_device = NULL;
        }
    }
    d3d->Release();
    if (!created || !m_device || chosenW <= 0 || chosenH <= 0) {
        m_device = NULL;
        ManagerLog("[RENDER] CreateDevice FAILED");
        return false;
    }

    const ManagerLayoutInfo layout = Manager_ComputeLayout(chosenW, chosenH, modeIn.wideScreen);
    m_width  = layout.width;
    m_height = layout.height;
    m_aspect = layout.aspect;
    m_is4x3  = layout.is4x3;
    m_scaleX = layout.scaleX;
    m_scaleY = layout.scaleY;
    m_uiScale = layout.uiScale;
    m_textScaleFloor = layout.textScaleFloor;
    m_safeMarginX = layout.safeMarginX;
    m_safeMarginY = layout.safeMarginY;
    ManagerLog("[RENDER] layout %dx%d aspect=%.3f 4x3=%d scaleX=%.3f scaleY=%.3f ui=%.3f",
               m_width, m_height, m_aspect, m_is4x3 ? 1 : 0, m_scaleX, m_scaleY, m_uiScale);

    if (!CreateShaders() || !CreateProceduralTextures()) {
        ManagerLog("[RENDER] shaders/textures FAILED");
        Shutdown();
        return false;
    }
    ManagerLog("[RENDER] fonts/textures OK");
    ManagerLog("[RENDER] Init OK %dx%d", m_width, m_height);

    m_device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    SetBlendAlpha();
    SetDepthTest(false);
    SetOrtho2D();
    return true;
}

void XboxClassicRenderer::Shutdown() {
    if (m_device) {
        m_device->BlockUntilIdle();
        m_device->SetTexture(0, NULL);
        m_device->SetVertexShader(NULL);
        m_device->SetPixelShader(NULL);
        m_device->SetVertexDeclaration(NULL);
    }
    m_texModeActive = false;
    m_boundTex = NULL;
    if (m_glowTex)   { m_glowTex->Release();   m_glowTex = NULL; }
    if (m_fontTex)   { m_fontTex->Release();   m_fontTex = NULL; }
    if (m_vsColor)   { m_vsColor->Release();   m_vsColor = NULL; }
    if (m_psColor)   { m_psColor->Release();   m_psColor = NULL; }
    if (m_vsTex)     { m_vsTex->Release();     m_vsTex = NULL; }
    if (m_psTex)     { m_psTex->Release();     m_psTex = NULL; }
    if (m_declColor) { m_declColor->Release(); m_declColor = NULL; }
    if (m_declTex)   { m_declTex->Release();   m_declTex = NULL; }
    if (m_device)    { m_device->Release();    m_device = NULL; }
}

bool XboxClassicRenderer::CreateShaders() {
    static const D3DVERTEXELEMENT9 kColorElems[] = {
        { 0, 0,  D3DDECLTYPE_FLOAT4,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
        { 0, 16, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR,    0 },
        D3DDECL_END()
    };
    static const D3DVERTEXELEMENT9 kTexElems[] = {
        { 0, 0,  D3DDECLTYPE_FLOAT4,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
        { 0, 16, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR,    0 },
        { 0, 20, D3DDECLTYPE_FLOAT2,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0 },
        D3DDECL_END()
    };

    if (FAILED(m_device->CreateVertexDeclaration(kColorElems, &m_declColor))) return false;
    if (FAILED(m_device->CreateVertexDeclaration(kTexElems,   &m_declTex)))   return false;
    if (FAILED(m_device->CreateVertexShader(g_vsColorCode, &m_vsColor))) return false;
    if (FAILED(m_device->CreatePixelShader (g_psColorCode, &m_psColor))) return false;
    if (FAILED(m_device->CreateVertexShader(g_vsTexCode,   &m_vsTex)))   return false;
    if (FAILED(m_device->CreatePixelShader (g_psTexCode,   &m_psTex)))   return false;
    return true;
}

bool XboxClassicRenderer::CreateProceduralTextures() {
    // 1. Textura glow radial 128x128 lineal en RAM
    if (FAILED(m_device->CreateTexture(128, 128, 1, 0, D3DFMT_LIN_A8R8G8B8, D3DPOOL_DEFAULT, &m_glowTex, NULL))) {
        return false;
    }
    D3DLOCKED_RECT lr;
    if (SUCCEEDED(m_glowTex->LockRect(0, &lr, NULL, 0))) {
        BYTE* dst = reinterpret_cast<BYTE*>(lr.pBits);
        for (int y = 0; y < 128; ++y) {
            DWORD* row = reinterpret_cast<DWORD*>(dst + y * lr.Pitch);
            float dy = (static_cast<float>(y) + 0.5f - 64.0f) / 62.0f;
            for (int x = 0; x < 128; ++x) {
                float dx = (static_cast<float>(x) + 0.5f - 64.0f) / 62.0f;
                float r = sqrtf(dx * dx + dy * dy);
                float f = 1.0f - r;
                if (f < 0.0f) f = 0.0f;
                float a = powf(f, 2.0f);
                DWORD alpha = static_cast<DWORD>(a * 255.0f);
                if (alpha > 255u) alpha = 255u;
                row[x] = D3DCOLOR_ARGB(alpha, 255, 255, 255);
            }
        }
        m_glowTex->UnlockRect(0);
    }

    // 2. Atlas de fuente 8x8 -> 256x128 (celdas de 16x16 con padding)
    if (FAILED(m_device->CreateTexture(256, 128, 1, 0, D3DFMT_LIN_A8R8G8B8, D3DPOOL_DEFAULT, &m_fontTex, NULL))) {
        return false;
    }
    if (SUCCEEDED(m_fontTex->LockRect(0, &lr, NULL, 0))) {
        BYTE* dst = reinterpret_cast<BYTE*>(lr.pBits);
        for (int y = 0; y < 128; ++y) {
            memset(dst + y * lr.Pitch, 0, 256u * 4u);
        }
        for (int ch = 0; ch < kFontGlyphCount; ++ch) {
            int gx = (ch % 16) * 16;
            int gy = (ch / 16) * 16;
            const unsigned char* glyph = (ch < 95) ? kFont8x8[ch] : kFontExt8x8[ch - 95];
            for (int row = 0; row < 8; ++row) {
                unsigned char bits = glyph[row];
                for (int col = 0; col < 8; ++col) {
                    if (bits & (0x80u >> col)) {
                        int px = gx + 1 + col;
                        int py = gy + 1 + row;
                        DWORD* pRow = reinterpret_cast<DWORD*>(dst + py * lr.Pitch);
                        pRow[px] = D3DCOLOR_ARGB(255, 255, 255, 255);
                    }
                }
            }
        }
        m_fontTex->UnlockRect(0);
    }

    return true;
}

void XboxClassicRenderer::BeginFrame() {
    if (!m_device) return;
    m_device->Clear(0, NULL, D3DCLEAR_TARGET, D3DCOLOR_ARGB(255, 2, 16, 4), 1.0f, 0);
    m_device->BeginScene();
    m_texModeActive = false;
    m_boundTex      = NULL;
    SetColorMode();
}

void XboxClassicRenderer::EndFrame() {
    if (!m_device) return;
    m_device->EndScene();
    m_device->Present(NULL, NULL, NULL, NULL);
}

void XboxClassicRenderer::SetColorMode() {
    m_device->SetVertexDeclaration(m_declColor);
    m_device->SetVertexShader(m_vsColor);
    m_device->SetPixelShader(m_psColor);
    m_device->SetVertexShaderConstantF(0, m_mvp, 4);
    m_texModeActive = false;
}

void XboxClassicRenderer::SetTexMode(IDirect3DTexture9* tex) {
    if (!m_texModeActive) {
        m_device->SetVertexDeclaration(m_declTex);
        m_device->SetVertexShader(m_vsTex);
        m_device->SetPixelShader(m_psTex);
        m_device->SetVertexShaderConstantF(0, m_mvp, 4);
        m_texModeActive = true;
    }
    if (m_boundTex != tex) {
        m_device->SetTexture(0, tex);
        m_device->SetSamplerState(0, D3DSAMP_MINFILTER, (tex == m_fontTex) ? D3DTEXF_POINT : D3DTEXF_LINEAR);
        m_device->SetSamplerState(0, D3DSAMP_MAGFILTER, (tex == m_fontTex) ? D3DTEXF_POINT : D3DTEXF_LINEAR);
        m_device->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
        m_device->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
        m_boundTex = tex;
    }
}

void XboxClassicRenderer::SetOrtho2D() {
    MakeOrtho2DColMajor(m_mvp, static_cast<float>(m_width), static_cast<float>(m_height));
    if (m_device) {
        m_device->SetVertexShaderConstantF(0, m_mvp, 4);
    }
}

void XboxClassicRenderer::SetPerspective3D(
    float fovYRad,
    float aspect,
    float nearZ,
    float farZ,
    float eyeX, float eyeY, float eyeZ,
    float lookX, float lookY, float lookZ
) {
    float view[16], proj[16];
    MakeLookAtColMajor(view, eyeX, eyeY, eyeZ, lookX, lookY, lookZ);
    MakePerspectiveLHColMajor(proj, fovYRad, aspect, nearZ, farZ);
    MatMulColMajor(m_mvp, proj, view);
    if (m_device) {
        m_device->SetVertexShaderConstantF(0, m_mvp, 4);
    }
}

void XboxClassicRenderer::SetBlendAlpha() {
    if (!m_device) return;
    m_device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    m_device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    m_device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
}

void XboxClassicRenderer::SetBlendAdditive() {
    if (!m_device) return;
    m_device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    m_device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    m_device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
}

void XboxClassicRenderer::SetDepthTest(bool enable) {
    if (!m_device) return;
    m_device->SetRenderState(D3DRS_ZENABLE, enable ? TRUE : FALSE);
    m_device->SetRenderState(D3DRS_ZWRITEENABLE, enable ? TRUE : FALSE);
}

void XboxClassicRenderer::DrawRectGrad(float x, float y, float w, float h, D3DCOLOR topCol, D3DCOLOR botCol) {
    if (!m_device) return;
    SetColorMode();
    ColorVertex v[4] = {
        { x,     y,     0.0f, 1.0f, topCol },
        { x + w, y,     0.0f, 1.0f, topCol },
        { x,     y + h, 0.0f, 1.0f, botCol },
        { x + w, y + h, 0.0f, 1.0f, botCol }
    };
    m_device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, v, sizeof(ColorVertex));
}

void XboxClassicRenderer::DrawRectSolid(float x, float y, float w, float h, D3DCOLOR col) {
    DrawRectGrad(x, y, w, h, col, col);
}

void XboxClassicRenderer::DrawLine2D(float x0, float y0, float x1, float y1, D3DCOLOR c0, D3DCOLOR c1) {
    if (!m_device) return;
    SetColorMode();
    ColorVertex v[2] = {
        { x0, y0, 0.0f, 1.0f, c0 },
        { x1, y1, 0.0f, 1.0f, c1 }
    };
    m_device->DrawPrimitiveUP(D3DPT_LINELIST, 1, v, sizeof(ColorVertex));
}

void XboxClassicRenderer::DrawBeveledPanel(
    float x, float y, float w, float h,
    float cutTL, float cutBR,
    D3DCOLOR fillTop, D3DCOLOR fillBot,
    D3DCOLOR borderCol, D3DCOLOR highlightCol
) {
    if (!m_device || w < 4.0f || h < 4.0f) return;
    SetColorMode();

    // Polígono convexo biselado: TL recortada (cutTL) y BR recortada (cutBR)
    const float cx = x + w * 0.5f;
    const float cy = y + h * 0.5f;
    D3DCOLOR fillMid = D3DCOLOR_ARGB(
        (((fillTop >> 24) & 0xFF) + ((fillBot >> 24) & 0xFF)) / 2,
        (((fillTop >> 16) & 0xFF) + ((fillBot >> 16) & 0xFF)) / 2,
        (((fillTop >> 8)  & 0xFF) + ((fillBot >> 8)  & 0xFF)) / 2,
        ((fillTop & 0xFF)         + (fillBot & 0xFF)) / 2
    );

    ColorVertex fan[8] = {
        { cx,         cy,          0.0f, 1.0f, fillMid },
        { x + cutTL,  y,           0.0f, 1.0f, fillTop },
        { x + w,      y,           0.0f, 1.0f, fillTop },
        { x + w,      y + h - cutBR, 0.0f, 1.0f, fillBot },
        { x + w - cutBR, y + h,    0.0f, 1.0f, fillBot },
        { x,          y + h,       0.0f, 1.0f, fillBot },
        { x,          y + cutTL,   0.0f, 1.0f, fillTop },
        { x + cutTL,  y,           0.0f, 1.0f, fillTop }
    };
    m_device->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 6, fan, sizeof(ColorVertex));

    // Reflejo metálico sutil en tercio superior
    ColorVertex sheen[4] = {
        { x + cutTL + 2.0f, y + 2.0f,        0.0f, 1.0f, highlightCol },
        { x + w - 2.0f,     y + 2.0f,        0.0f, 1.0f, highlightCol },
        { x + 2.0f,         y + h * 0.42f,   0.0f, 1.0f, D3DCOLOR_ARGB(0, 120, 255, 120) },
        { x + w - 2.0f,     y + h * 0.42f,   0.0f, 1.0f, D3DCOLOR_ARGB(0, 120, 255, 120) }
    };
    m_device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, sheen, sizeof(ColorVertex));

    // Borde exterior definido
    ColorVertex outline[7] = {
        { x + cutTL,     y,           0.0f, 1.0f, borderCol },
        { x + w,         y,           0.0f, 1.0f, borderCol },
        { x + w,         y + h - cutBR, 0.0f, 1.0f, borderCol },
        { x + w - cutBR, y + h,       0.0f, 1.0f, borderCol },
        { x,             y + h,       0.0f, 1.0f, borderCol },
        { x,             y + cutTL,   0.0f, 1.0f, borderCol },
        { x + cutTL,     y,           0.0f, 1.0f, borderCol }
    };
    m_device->DrawPrimitiveUP(D3DPT_LINESTRIP, 6, outline, sizeof(ColorVertex));
}

void XboxClassicRenderer::DrawCircleGlow(float cx, float cy, float radius, D3DCOLOR col) {
    if (!m_device || !m_glowTex) return;
    SetTexMode(m_glowTex);
    TexVertex v[4] = {
        { cx - radius, cy - radius, 0.0f, 1.0f, col, 0.0f, 0.0f },
        { cx + radius, cy - radius, 0.0f, 1.0f, col, 1.0f, 0.0f },
        { cx - radius, cy + radius, 0.0f, 1.0f, col, 0.0f, 1.0f },
        { cx + radius, cy + radius, 0.0f, 1.0f, col, 1.0f, 1.0f }
    };
    m_device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, v, sizeof(TexVertex));
}

void XboxClassicRenderer::DrawCircleSolid(float cx, float cy, float radius, D3DCOLOR innerCol, D3DCOLOR outerCol, int segs) {
    if (!m_device || segs < 8 || segs > 48) return;
    SetColorMode();
    ColorVertex v[50];
    v[0].x = cx; v[0].y = cy; v[0].z = 0.0f; v[0].w = 1.0f; v[0].color = innerCol;
    for (int i = 0; i <= segs; ++i) {
        float a = (2.0f * kPi * static_cast<float>(i)) / static_cast<float>(segs);
        v[i + 1].x = cx + cosf(a) * radius;
        v[i + 1].y = cy + sinf(a) * radius;
        v[i + 1].z = 0.0f;
        v[i + 1].w = 1.0f;
        v[i + 1].color = outerCol;
    }
    m_device->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, static_cast<UINT>(segs), v, sizeof(ColorVertex));
}

void XboxClassicRenderer::DrawEllipseSolid(float cx, float cy, float rx, float ry, D3DCOLOR innerCol, D3DCOLOR outerCol, int segs) {
    if (!m_device || segs < 8 || segs > 48 || rx <= 0.0f || ry <= 0.0f) return;
    SetColorMode();
    ColorVertex v[50];
    v[0].x = cx; v[0].y = cy; v[0].z = 0.0f; v[0].w = 1.0f; v[0].color = innerCol;
    for (int i = 0; i <= segs; ++i) {
        const float a = (2.0f * kPi * static_cast<float>(i)) / static_cast<float>(segs);
        v[i + 1].x = cx + cosf(a) * rx;
        v[i + 1].y = cy + sinf(a) * ry;
        v[i + 1].z = 0.0f;
        v[i + 1].w = 1.0f;
        v[i + 1].color = outerCol;
    }
    m_device->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, static_cast<UINT>(segs), v, sizeof(ColorVertex));
}

void XboxClassicRenderer::DrawTriangleGrad(float x0, float y0, D3DCOLOR c0,
                                           float x1, float y1, D3DCOLOR c1,
                                           float x2, float y2, D3DCOLOR c2) {
    if (!m_device) return;
    SetColorMode();
    ColorVertex v[3] = {
        { x0, y0, 0.0f, 1.0f, c0 },
        { x1, y1, 0.0f, 1.0f, c1 },
        { x2, y2, 0.0f, 1.0f, c2 }
    };
    m_device->DrawPrimitiveUP(D3DPT_TRIANGLELIST, 1, v, sizeof(ColorVertex));
}

IDirect3DTexture9* XboxClassicRenderer::CreateTextureFromRGBA(int w, int h, const unsigned char* pixels) {
    if (!m_device || w <= 0 || h <= 0 || !pixels) return NULL;
    IDirect3DTexture9* tex = NULL;
    if (FAILED(m_device->CreateTexture(static_cast<UINT>(w), static_cast<UINT>(h), 1, 0,
                                       D3DFMT_LIN_A8R8G8B8, D3DPOOL_DEFAULT, &tex, NULL))) {
        return NULL;
    }
    D3DLOCKED_RECT lr;
    if (FAILED(tex->LockRect(0, &lr, NULL, 0))) {
        tex->Release();
        return NULL;
    }
    for (int y = 0; y < h; ++y) {
        const unsigned char* src = pixels + static_cast<size_t>(y) * static_cast<size_t>(w) * 4u;
        unsigned char* dst = reinterpret_cast<unsigned char*>(lr.pBits) + y * lr.Pitch;
        for (int x = 0; x < w; ++x) {
            // RGBA de entrada -> ARGB en memoria (formato LIN_A8R8G8B8 de Xbox 360).
            dst[x * 4 + 0] = src[x * 4 + 3];
            dst[x * 4 + 1] = src[x * 4 + 0];
            dst[x * 4 + 2] = src[x * 4 + 1];
            dst[x * 4 + 3] = src[x * 4 + 2];
        }
    }
    tex->UnlockRect(0);
    return tex;
}

void XboxClassicRenderer::DrawTexture2D(IDirect3DTexture9* tex, float x, float y, float w, float h, D3DCOLOR tint) {
    if (!m_device || !tex || w <= 0.0f || h <= 0.0f) return;
    SetTexMode(tex);
    TexVertex v[4] = {
        { x,     y,     0.0f, 1.0f, tint, 0.0f, 0.0f },
        { x + w, y,     0.0f, 1.0f, tint, 1.0f, 0.0f },
        { x,     y + h, 0.0f, 1.0f, tint, 0.0f, 1.0f },
        { x + w, y + h, 0.0f, 1.0f, tint, 1.0f, 1.0f }
    };
    m_device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, v, sizeof(TexVertex));
}

void XboxClassicRenderer::ReleaseTexture(IDirect3DTexture9*& tex) {
    if (tex) {
        tex->Release();
        tex = NULL;
    }
}

void XboxClassicRenderer::DrawButtonPrompt(float x, float y, char btnChar, D3DCOLOR btnCol, const char* label, float uiScale) {
    if (!m_device) return;
    if (uiScale < 0.55f) uiScale = 0.55f;
    float rGlow = 20.0f * uiScale;
    float rCirc = 12.0f * uiScale;

    // Aura suave + esfera brillante estilo joya Xbox
    SetBlendAdditive();
    DrawCircleGlow(x, y, rGlow, D3DCOLOR_ARGB(140, (btnCol >> 16) & 0xFF, (btnCol >> 8) & 0xFF, btnCol & 0xFF));
    SetBlendAlpha();

    D3DCOLOR rimCol = D3DCOLOR_ARGB(255, 210, 245, 200);
    DrawCircleSolid(x, y, rCirc, btnCol, D3DCOLOR_ARGB(255, 16, 40, 14), 20);
    SetColorMode();
    ColorVertex ring[21];
    for (int i = 0; i <= 20; ++i) {
        float a = (2.0f * kPi * static_cast<float>(i)) / 20.0f;
        ring[i].x = x + cosf(a) * rCirc;
        ring[i].y = y + sinf(a) * rCirc;
        ring[i].z = 0.0f; ring[i].w = 1.0f;
        ring[i].color = rimCol;
    }
    m_device->DrawPrimitiveUP(D3DPT_LINESTRIP, 20, ring, sizeof(ColorVertex));

    char glyph[2] = { btnChar, '\0' };
    float glyphScale = 1.85f * uiScale;
    float labelScale = 1.90f * uiScale;
    DrawText(x + 0.5f, y - 4.0f * glyphScale, glyphScale, D3DCOLOR_ARGB(255, 250, 255, 245), glyph, TEXT_ALIGN_CENTER, true);
    if (label && label[0] != '\0') {
        DrawText(x + rCirc + 7.0f * uiScale, y - 4.0f * labelScale, labelScale, D3DCOLOR_ARGB(245, 210, 245, 195), label, TEXT_ALIGN_LEFT, true);
    }
}

float XboxClassicRenderer::EffectiveTextScale(float scale) const {
    return Manager_EffectiveTextScale(scale, m_textScaleFloor, m_is4x3);
}

float XboxClassicRenderer::MeasureTextWidth(const char* text, float scale) const {
    if (!text || text[0] == '\0') return 0.0f;
    return Manager_MeasureTextWidth(CountUtf8Chars(text), scale, m_textScaleFloor, m_is4x3);
}

void XboxClassicRenderer::DrawTextFitted(
    float x, float y,
    float maxWidthPx,
    float maxScale,
    float minScale,
    D3DCOLOR col,
    const char* text,
    TextAlign align,
    bool dropShadow
) {
    if (!text || text[0] == '\0' || maxWidthPx <= 8.0f) return;
    const int chars = CountUtf8Chars(text);
    if (chars <= 0) return;
    const ManagerTextFitResult fit = Manager_ComputeTextFit(
        chars, maxWidthPx, maxScale, minScale, m_is4x3, m_textScaleFloor);
    if (!fit.canDraw) return;
    if (fit.truncated) {
        // No cabe ni al tamano minimo legible: truncado limpio con "...".
        DrawTextTruncated(x, y, maxWidthPx, fit.scale, col, text, align, dropShadow);
        return;
    }
    DrawText(x, y, fit.scale, col, text, align, dropShadow);
}

void XboxClassicRenderer::DrawTextTruncated(
    float x, float y,
    float maxWidthPx,
    float scale,
    D3DCOLOR col,
    const char* text,
    TextAlign align,
    bool dropShadow
) {
    if (!text || text[0] == '\0' || maxWidthPx <= 8.0f) return;
    const float effScale = EffectiveTextScale(scale);
    if (!(effScale > 0.0f) || !Manager_FiniteF(effScale)) return;
    if (MeasureTextWidth(text, scale) <= maxWidthPx) {
        DrawText(x, y, scale, col, text, align, dropShadow);
        return;
    }
    const float charW = 8.0f * effScale;
    if (!(charW > 0.0f) || !Manager_FiniteF(charW)) return;
    int maxChars = static_cast<int>(maxWidthPx / charW);
    if (maxChars <= 0) return;

    char buf[256];
    if (maxChars >= static_cast<int>(sizeof(buf)) - 4) {
        maxChars = static_cast<int>(sizeof(buf)) - 5;
    }
    if (maxChars <= 3) {
        for (int i = 0; i < maxChars; ++i) buf[i] = '.';
        buf[maxChars] = '\0';
    } else {
        int keepChars = maxChars - 3;
        const char* p = text;
        int charsTaken = 0;
        int byteLen = 0;
        while (*p != '\0' && charsTaken < keepChars) {
            const char* prev = p;
            DecodeUtf8Next(p);
            int seqLen = static_cast<int>(p - prev);
            if (byteLen + seqLen + 4 > static_cast<int>(sizeof(buf))) break;
            byteLen += seqLen;
            ++charsTaken;
        }
        memcpy(buf, text, static_cast<size_t>(byteLen));
        buf[byteLen]     = '.';
        buf[byteLen + 1] = '.';
        buf[byteLen + 2] = '.';
        buf[byteLen + 3] = '\0';
    }
    DrawText(x, y, scale, col, buf, align, dropShadow);
}

void XboxClassicRenderer::DrawTextFit(
    float x, float y,
    float maxWidthPx,
    float maxScale,
    float minScale,
    D3DCOLOR col,
    const char* text,
    TextAlign align,
    bool dropShadow
) {
    if (!text || text[0] == '\0' || maxWidthPx <= 8.0f) return;
    const int charCount = CountUtf8Chars(text);
    if (charCount <= 0) return;
    const ManagerTextFitResult fit = Manager_ComputeTextFit(
        charCount, maxWidthPx, maxScale, minScale, m_is4x3, m_textScaleFloor);
    if (!fit.canDraw) return;
    if (fit.truncated) {
        DrawTextTruncated(x, y, maxWidthPx, fit.scale, col, text, align, dropShadow);
        return;
    }
    DrawText(x, y, fit.scale, col, text, align, dropShadow);
}

void XboxClassicRenderer::DrawTextWrapped(
    float x, float y,
    float maxWidthPx,
    float scale,
    float lineHeight,
    D3DCOLOR col,
    const char* text,
    int maxLines,
    TextAlign align,
    bool dropShadow
) {
    if (!text || text[0] == '\0' || maxWidthPx <= 8.0f || maxLines <= 0) return;
    const float effScale = EffectiveTextScale(scale);
    if (!(effScale > 0.0f) || !Manager_FiniteF(effScale)) return;
    int maxChars = static_cast<int>(maxWidthPx / (8.0f * effScale));
    if (maxChars < 1) maxChars = 1;
    if (maxChars > 190) maxChars = 190;

    const char* p = text;
    int line = 0;
    char buf[256];
    while (*p != '\0' && line < maxLines) {
        while (*p == ' ') ++p;
        if (*p == '\0') break;

        const char* cur = p;
        const char* lastSpaceEnd = NULL;
        int chars = 0;
        while (*cur != '\0' && chars < maxChars) {
            const char* prev = cur;
            unsigned int cp = DecodeUtf8Next(cur);
            if (static_cast<int>(cur - p) > 248) {
                cur = prev;
                break;
            }
            if (cp == ' ') lastSpaceEnd = prev;
            ++chars;
        }

        const char* splitPtr = cur;
        bool truncated = false;
        if (*cur != '\0') {
            if (lastSpaceEnd && lastSpaceEnd > p) {
                splitPtr = lastSpaceEnd;
            } else if (line == maxLines - 1) {
                truncated = true;
            }
        }

        int blen = static_cast<int>(splitPtr - p);
        if (blen > 250) blen = 250;
        memcpy(buf, p, static_cast<size_t>(blen));
        if (truncated && blen + 3 <= 255) {
            buf[blen++] = '.';
            buf[blen++] = '.';
            buf[blen++] = '.';
        }
        buf[blen] = '\0';

        DrawText(x, y + static_cast<float>(line) * lineHeight, scale, col, buf, align, dropShadow);
        p = splitPtr;
        while (*p == ' ') ++p;
        ++line;
    }
}

void XboxClassicRenderer::DrawText(
    float x, float y,
    float scale,
    D3DCOLOR col,
    const char* text,
    TextAlign align,
    bool dropShadow
) {
    if (!m_device || !m_fontTex || !text || text[0] == '\0') return;
    scale = EffectiveTextScale(scale);
    if (!(scale > 0.0f) || !Manager_FiniteF(scale)) return;

    float adv = 8.0f * scale;
    float glyphW = 8.0f * scale;
    float glyphH = 8.0f * scale;
    float totalW = static_cast<float>(CountUtf8Chars(text)) * adv;
    float startX = x;
    if (align == TEXT_ALIGN_CENTER) startX -= totalW * 0.5f;
    else if (align == TEXT_ALIGN_RIGHT) startX -= totalW;

    SetTexMode(m_fontTex);

    const float uStep = 1.0f / 256.0f;
    const float vStep = 1.0f / 128.0f;

    int passCount = dropShadow ? 2 : 1;
    for (int pass = 0; pass < passCount; ++pass) {
        D3DCOLOR passCol = (dropShadow && pass == 0) ? D3DCOLOR_ARGB(195, 2, 10, 3) : col;
        float ox = (dropShadow && pass == 0) ? 2.0f : 0.0f;
        float oy = (dropShadow && pass == 0) ? 2.0f : 0.0f;

        float curX = startX + ox;
        float curY = y + oy;

        const char* p = text;
        while (*p != '\0') {
            unsigned int cp = DecodeUtf8Next(p);
            if (cp != ' ') {
                int idx = MapCodepointToGlyphIndex(cp);
                int gx = (idx % 16) * 16 + 1;
                int gy = (idx / 16) * 16 + 1;

                float u0 = static_cast<float>(gx) * uStep;
                float v0 = static_cast<float>(gy) * vStep;
                float u1 = static_cast<float>(gx + 8) * uStep;
                float v1 = static_cast<float>(gy + 8) * vStep;

                TexVertex q[4] = {
                    { curX,          curY,          0.0f, 1.0f, passCol, u0, v0 },
                    { curX + glyphW, curY,          0.0f, 1.0f, passCol, u1, v0 },
                    { curX,          curY + glyphH, 0.0f, 1.0f, passCol, u0, v1 },
                    { curX + glyphW, curY + glyphH, 0.0f, 1.0f, passCol, u1, v1 }
                };
                m_device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, q, sizeof(TexVertex));
            }
            curX += adv;
        }
    }
}

void XboxClassicRenderer::DrawLine3D(
    float x0, float y0, float z0,
    float x1, float y1, float z1,
    D3DCOLOR c0, D3DCOLOR c1
) {
    if (!m_device) return;
    SetColorMode();
    ColorVertex v[2] = {
        { x0, y0, z0, 1.0f, c0 },
        { x1, y1, z1, 1.0f, c1 }
    };
    m_device->DrawPrimitiveUP(D3DPT_LINELIST, 1, v, sizeof(ColorVertex));
}

void XboxClassicRenderer::DrawWireframeSphereGrid(
    float cx, float cy, float cz,
    float radius,
    float rotY, float rotX,
    D3DCOLOR colMajor, D3DCOLOR colMinor
) {
    const int stacks = 10;
    const int slices = 18;
    for (int st = 0; st < stacks; ++st) {
        float phi0 = (kPi * static_cast<float>(st)) / static_cast<float>(stacks) - kPi * 0.5f;
        float phi1 = (kPi * static_cast<float>(st + 1)) / static_cast<float>(stacks) - kPi * 0.5f;
        float y0 = sinf(phi0) * radius, r0 = cosf(phi0) * radius;
        float y1 = sinf(phi1) * radius, r1 = cosf(phi1) * radius;

        for (int sl = 0; sl < slices; ++sl) {
            float th0 = (2.0f * kPi * static_cast<float>(sl)) / static_cast<float>(slices);
            float th1 = (2.0f * kPi * static_cast<float>(sl + 1)) / static_cast<float>(slices);

            float ax, ay, az, bx, by, bz, dx, dy, dz;
            RotateXYZ(cosf(th0) * r0, y0, sinf(th0) * r0, rotX, rotY, 0.0f, ax, ay, az);
            RotateXYZ(cosf(th1) * r0, y0, sinf(th1) * r0, rotX, rotY, 0.0f, bx, by, bz);
            RotateXYZ(cosf(th0) * r1, y1, sinf(th0) * r1, rotX, rotY, 0.0f, dx, dy, dz);

            ax += cx; ay += cy; az += cz;
            bx += cx; by += cy; bz += cz;
            dx += cx; dy += cy; dz += cz;

            if (st > 0) {
                DrawLine3D(ax, ay, az, bx, by, bz, colMajor, colMajor);
            }
            DrawLine3D(ax, ay, az, dx, dy, dz, colMajor, colMajor);
            // Triangulación estilo malla Xbox Clásica
            if (st > 0 && st + 1 < stacks && ((st + sl) & 1) == 0) {
                float ex, ey, ez;
                RotateXYZ(cosf(th1) * r1, y1, sinf(th1) * r1, rotX, rotY, 0.0f, ex, ey, ez);
                DrawLine3D(ax, ay, az, ex + cx, ey + cy, ez + cz, colMinor, colMinor);
            }
        }
    }
}

void XboxClassicRenderer::DrawOrbitalRing3D(
    float cx, float cy, float cz,
    float radius, float thickness,
    float rotX, float rotY, float rotZ,
    D3DCOLOR colInner, D3DCOLOR colOuter
) {
    if (!m_device) return;
    SetColorMode();
    const int segs = 40;
    ColorVertex strip[82];
    for (int i = 0; i <= segs; ++i) {
        float a = (2.0f * kPi * static_cast<float>(i)) / static_cast<float>(segs);
        float c = cosf(a), s = sinf(a);
        float ix, iy, iz, ox, oy, oz;
        RotateXYZ(c * radius, 0.0f, s * radius, rotX, rotY, rotZ, ix, iy, iz);
        RotateXYZ(c * (radius + thickness), 0.0f, s * (radius + thickness), rotX, rotY, rotZ, ox, oy, oz);
        strip[i * 2].x = cx + ix; strip[i * 2].y = cy + iy; strip[i * 2].z = cz + iz;
        strip[i * 2].w = 1.0f; strip[i * 2].color = colInner;
        strip[i * 2 + 1].x = cx + ox; strip[i * 2 + 1].y = cy + oy; strip[i * 2 + 1].z = cz + oz;
        strip[i * 2 + 1].w = 1.0f; strip[i * 2 + 1].color = colOuter;
    }
    m_device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, segs * 2, strip, sizeof(ColorVertex));
}

void XboxClassicRenderer::DrawXboxCenterX3D(float cx, float cy, float cz, float size, float rotY, D3DCOLOR col) {
    static const float kPts[4][6] = {
        { -0.7f,  0.75f,  0.0f,  0.7f, -0.75f, 0.0f },
        {  0.7f,  0.75f,  0.0f, -0.7f, -0.75f, 0.0f },
        { -0.7f,  0.75f,  0.14f, 0.7f, -0.75f, -0.14f },
        {  0.7f,  0.75f,  0.14f,-0.7f, -0.75f, -0.14f }
    };
    for (int i = 0; i < 4; ++i) {
        float ax, ay, az, bx, by, bz;
        RotateXYZ(kPts[i][0] * size, kPts[i][1] * size, kPts[i][2] * size, 0.15f, rotY, 0.0f, ax, ay, az);
        RotateXYZ(kPts[i][3] * size, kPts[i][4] * size, kPts[i][5] * size, 0.15f, rotY, 0.0f, bx, by, bz);
        DrawLine3D(cx + ax, cy + ay, cz + az, cx + bx, cy + by, cz + bz, col, col);
    }
}

void XboxClassicRenderer::DrawBluetoothIcon3D(float cx, float cy, float cz, float size, float rotY, float pulsePhase, bool scanning) {
    // Runa Bluetooth 3D wireframe + profundidad
    static const float kRune[5][4] = {
        {  0.0f, -1.0f,  0.0f,  1.0f },
        {  0.0f,  1.0f,  0.58f, 0.45f },
        {  0.58f, 0.45f,-0.52f,-0.45f },
        {  0.0f, -1.0f,  0.58f,-0.45f },
        {  0.58f,-0.45f,-0.52f, 0.45f }
    };
    D3DCOLOR cFront = D3DCOLOR_ARGB(255, 194, 238, 42);
    D3DCOLOR cBack  = D3DCOLOR_ARGB(170, 50, 200, 75);
    for (int zPass = 0; zPass < 2; ++zPass) {
        float zOff = (zPass == 0) ? -0.09f * size : 0.09f * size;
        D3DCOLOR col = (zPass == 0) ? cBack : cFront;
        for (int i = 0; i < 5; ++i) {
            float ax, ay, az, bx, by, bz;
            RotateXYZ(kRune[i][0] * size, kRune[i][1] * size, zOff, 0.1f, rotY, 0.0f, ax, ay, az);
            RotateXYZ(kRune[i][2] * size, kRune[i][3] * size, zOff, 0.1f, rotY, 0.0f, bx, by, bz);
            DrawLine3D(cx + ax, cy + ay, cz + az, cx + bx, cy + by, cz + bz, col, col);
        }
    }
    if (scanning) {
        for (int w = 0; w < 2; ++w) {
            float t = fmodf(pulsePhase + static_cast<float>(w) * 0.5f, 1.0f);
            float rad = size * (0.65f + t * 0.95f);
            DWORD a = static_cast<DWORD>((1.0f - t) * 200.0f);
            DrawOrbitalRing3D(cx, cy, cz, rad, size * 0.05f, 0.4f, rotY, 0.0f,
                              D3DCOLOR_ARGB(a, 194, 238, 42), D3DCOLOR_ARGB(0, 40, 180, 60));
        }
    }
}

void XboxClassicRenderer::DrawAudioVisualizerIcon3D(float cx, float cy, float cz, float size, float rotY, float levelL, float levelR) {
    float avg = (levelL + levelR) * 0.5f;
    float baseR = size * (0.55f + avg * 0.35f);
    DrawOrbitalRing3D(cx, cy, cz, baseR, size * 0.08f, 0.25f, rotY, 0.15f,
                      D3DCOLOR_ARGB(220, 194, 238, 42), D3DCOLOR_ARGB(60, 40, 200, 70));
    DrawOrbitalRing3D(cx, cy, cz, baseR * 0.72f, size * 0.06f, -0.55f, -rotY * 1.4f, 0.0f,
                      D3DCOLOR_ARGB(200, 100, 255, 130), D3DCOLOR_ARGB(20, 20, 150, 45));

    // Barras verticales 3D reactivas L/R en el centro
    for (int i = -3; i <= 3; ++i) {
        float x = static_cast<float>(i) * (size * 0.20f);
        float lvl = (i < 0) ? levelL : ((i > 0) ? levelR : avg);
        float h = size * (0.22f + lvl * 0.85f * (1.0f - fabsf(static_cast<float>(i)) * 0.14f));
        float ax, ay, az, bx, by, bz;
        RotateXYZ(x, -h, 0.0f, 0.12f, rotY * 0.6f, 0.0f, ax, ay, az);
        RotateXYZ(x,  h, 0.0f, 0.12f, rotY * 0.6f, 0.0f, bx, by, bz);
        DrawLine3D(cx + ax, cy + ay, cz + az, cx + bx, cy + by, cz + bz,
                   D3DCOLOR_ARGB(255, 194, 238, 42), D3DCOLOR_ARGB(255, 65, 220, 85));
    }
}

void XboxClassicRenderer::DrawDiagCubeIcon3D(float cx, float cy, float cz, float size, float rotX, float rotY) {
    static const int kEdges[12][2] = {
        {0,1},{1,2},{2,3},{3,0},{4,5},{5,6},{6,7},{7,4},{0,4},{1,5},{2,6},{3,7}
    };
    static const float kVerts[8][3] = {
        {-1,-1,-1},{1,-1,-1},{1,1,-1},{-1,1,-1},
        {-1,-1, 1},{1,-1, 1},{1,1, 1},{-1,1, 1}
    };
    float p[8][3];
    float hs = size * 0.62f;
    for (int i = 0; i < 8; ++i) {
        RotateXYZ(kVerts[i][0] * hs, kVerts[i][1] * hs, kVerts[i][2] * hs, rotX, rotY, 0.0f, p[i][0], p[i][1], p[i][2]);
    }
    D3DCOLOR c1 = D3DCOLOR_ARGB(235, 194, 238, 42);
    D3DCOLOR c2 = D3DCOLOR_ARGB(200, 58, 200, 78);
    for (int e = 0; e < 12; ++e) {
        int a = kEdges[e][0], b = kEdges[e][1];
        DrawLine3D(cx + p[a][0], cy + p[a][1], cz + p[a][2], cx + p[b][0], cy + p[b][1], cz + p[b][2], c1, c2);
    }
}

void XboxClassicRenderer::DrawSettingsGearIcon3D(float cx, float cy, float cz, float size, float rotZ, float rotY) {
    const int teeth = 12;
    D3DCOLOR c1 = D3DCOLOR_ARGB(240, 194, 238, 42);
    D3DCOLOR c2 = D3DCOLOR_ARGB(200, 62, 205, 82);
    for (int i = 0; i < teeth; ++i) {
        float a0 = (2.0f * kPi * static_cast<float>(i)) / static_cast<float>(teeth);
        float a1 = (2.0f * kPi * static_cast<float>(i + 1)) / static_cast<float>(teeth);
        float rIn = size * 0.45f;
        float rOut = (i & 1) ? size * 0.92f : size * 0.68f;
        float ax, ay, az, bx, by, bz, ix, iy, iz;
        RotateXYZ(cosf(a0) * rOut, sinf(a0) * rOut, 0.0f, 0.25f, rotY, rotZ, ax, ay, az);
        RotateXYZ(cosf(a1) * rOut, sinf(a1) * rOut, 0.0f, 0.25f, rotY, rotZ, bx, by, bz);
        RotateXYZ(cosf(a0) * rIn,  sinf(a0) * rIn,  0.0f, 0.25f, rotY, rotZ, ix, iy, iz);
        DrawLine3D(cx + ax, cy + ay, cz + az, cx + bx, cy + by, cz + bz, c1, c2);
        DrawLine3D(cx + ix, cy + iy, cz + iz, cx + ax, cy + ay, cz + az, c2, c1);
    }
}
