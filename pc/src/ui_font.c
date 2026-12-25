/* The letters of the menu, drawn for this program: each character is a few strokes of a round pen.
 *
 * m x y: put the pen down;  l x y: a straight line;  h x y, v x y: a quarter of an ellipse that begins horizontally, or vertically.
 * 70 units are a capital's height, 50 a small letter's, 0 is the line, y goes up. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "ui_api.h"

const float font_pen = 8.5f, font_side = 7.5f, font_units = 96;

typedef struct { unsigned short code; const char *path; } Drawn;
static const Drawn drawn[] = {
    {'!', "m1 70 l1 22 m1 1 l1 2"}, {'"', "m0 72 l0 56 m14 72 l14 56"}, {'#', "m16 70 l8 0 m38 70 l30 0 m2 47 l46 47 m0 23 l44 23"},
    {'$', "m42 58 v23 68 h2 52 v23 36 h44 18 v23 2 h0 14 m23 78 l23 -8"},
    {'%', "m12 70 h0 57 v12 44 h24 57 v12 70 m46 26 h34 13 v46 0 h58 13 v46 26 m48 70 l10 0"},
    {'&', "m48 0 l13 44 l10 54 v21 70 h32 57 l27 45 l6 30 l0 18 v18 0 h46 28"}, {'\'', "m0 72 l0 56"},
    {'(', "m14 78 h2 32 v14 -14"}, {')', "m0 78 h12 32 v0 -14"}, {'*', "m16 70 l16 42 m4 63 l28 49 m28 63 l4 49"},
    {'+', "m0 30 l40 30 m20 50 l20 10"}, {',', "m4 2 l0 -12"}, {'-', "m0 28 l20 28"}, {'.', "m0 0 l0 1"}, {'/', "m0 -8 l30 76"},
    {'0', "m20 70 h0 44 l0 26 v20 0 h40 26 l40 44 v20 70"}, {'1', "m6 56 l22 70 l22 0"},
    {'2', "m2 54 v20 70 h39 51 l37 41 l0 0 l40 0"}, {'3', "m2 58 v20 70 h38 53 v20 37 h40 18 v20 0 h0 13 m14 37 l20 37"},
    {'4', "m30 0 l30 70 l0 20 l41 20"}, {'5', "m36 70 l6 70 l3 37 v20 44 h40 22 v20 0 h0 11"},
    {'6', "m35 60 v22 70 h0 40 l0 22 v20 0 h40 22 v20 43 h0 24"}, {'7', "m0 70 l40 70 l14 0"},
    {'8', "m20 70 h3 54 v20 38 h37 54 v20 70 m20 38 h0 19 v20 0 h40 19 v20 38"}, {'9', "m5 10 v18 0 h40 30 l40 48 v20 70 h0 48 v20 27 h40 46"},
    {':', "m0 2 l0 3 m0 44 l0 45"}, {';', "m4 2 l0 -12 m4 44 l4 45"}, {'<', "m34 54 l0 30 l34 6"}, {'=', "m0 40 l40 40 m0 21 l40 21"}, {'>', "m0 54 l34 30 l0 6"},
    {'?', "m0 56 v18 70 h36 53 l33 43 l18 32 l18 20 m18 1 l18 2"},
    {'@', "m42 30 v31 46 h19 33 v31 20 h42 33 l42 28 v51 18 h62 36 v32 70 h0 32 v34 -8 l46 -6"},
    {'A', "m0 0 l25 70 l50 0 m8 22 l42 22"}, {'B', "m22 37 h40 53 v22 70 l0 70 l0 0 l22 0 m0 37 l22 37 h44 18 v22 0"},
    {'C', "m49 57 v28 70 h0 44 l0 26 v28 0 h49 13"}, {'D', "m0 0 l0 70 l20 70 h48 42 l48 28 v20 0 l0 0"}, {'E', "m41 70 l0 70 l0 0 l41 0 m0 37 l35 37"},
    {'F', "m40 70 l0 70 l0 0 m0 36 l34 36"}, {'G', "m49 58 v28 70 h0 44 l0 26 v28 0 h51 20 l51 32 l32 32"}, {'H', "m0 0 l0 70 m48 0 l48 70 m0 37 l48 37"},
    {'I', "m0 0 l0 70"}, {'J', "m30 70 l30 18 v14 0 h0 13"}, {'K', "m0 0 l0 70 m44 70 l0 26 m14 39 l46 0"}, {'L', "m0 70 l0 0 l38 0"},
    {'M', "m0 0 l0 70 l30 22 l60 70 l60 0"}, {'N', "m0 0 l0 70 l48 0 l48 70"}, {'O', "m28 70 h0 42 l0 28 v28 0 h56 28 l56 42 v28 70"},
    {'P', "m0 0 l0 70 l22 70 h44 50 v22 30 l0 30"}, {'Q', "m28 70 h0 42 l0 28 v28 0 h56 28 l56 42 v28 70 m36 16 l56 -5"},
    {'R', "m0 0 l0 70 l22 70 h44 50 v22 30 l0 30 m24 30 l46 0"}, {'S', "m44 58 v24 70 h2 53 v24 36 h46 18 v24 0 h0 13"}, {'T', "m0 70 l50 70 m25 70 l25 0"},
    {'U', "m0 70 l0 24 v24 0 h48 24 l48 70"}, {'V', "m0 70 l25 0 l50 70"}, {'W', "m0 70 l17 0 l34 56 l51 0 l68 70"}, {'X', "m0 70 l46 0 m46 70 l0 0"},
    {'Y', "m0 70 l24 34 l48 70 m24 34 l24 0"}, {'Z', "m2 70 l44 70 l0 0 l46 0"},
    {'[', "m14 78 l0 78 l0 -14 l14 -14"}, {'\\', "m0 76 l30 -8"}, {']', "m0 78 l14 78 l14 -14 l0 -14"}, {'^', "m0 50 l16 70 l32 50"}, {'_', "m0 -10 l44 -10"}, {'`', "m0 72 l10 60"},
    {'a', "m38 50 l38 0 m38 30 v19 50 h0 28 l0 22 v19 0 h38 20"}, {'b', "m0 72 l0 0 m0 30 v19 50 h38 28 l38 22 v19 0 h0 20"},
    {'c', "m36 41 v20 50 h0 28 l0 22 v20 0 h36 9"}, {'d', "m38 72 l38 0 m38 30 v19 50 h0 28 l0 22 v19 0 h38 20"},
    {'e', "m0 27 l38 27 l38 30 v19 50 h0 28 l0 22 v20 0 h36 8"}, {'f', "m27 72 h11 58 l11 0 m0 50 l25 50"},
    {'g', "m38 50 l38 0 v19 -18 h3 -11 m38 30 v19 50 h0 28 l0 22 v19 2 h38 21"}, {'h', "m0 72 l0 0 m0 28 v18 50 h35 30 l35 0"},
    {'i', "m0 50 l0 0 m0 69 l0 70"}, {'j', "m12 50 l12 -6 v0 -18 m12 69 l12 70"}, {'k', "m0 72 l0 0 m33 50 l0 18 m12 30 l35 0"}, {'l', "m0 72 l0 11 v10 0"},
    {'m', "m0 50 l0 0 m0 30 v16 50 h30 32 l30 0 m30 30 v46 50 h60 32 l60 0"}, {'n', "m0 50 l0 0 m0 28 v18 50 h35 30 l35 0"},
    {'o', "m20 50 h0 28 l0 22 v20 0 h40 22 l40 28 v20 50"}, {'p', "m0 50 l0 -18 m0 30 v19 50 h38 28 l38 22 v19 0 h0 20"},
    {'q', "m38 50 l38 -18 m38 30 v19 50 h0 28 l0 22 v19 0 h38 20"}, {'r', "m0 50 l0 0 m0 28 v22 50"}, {'s', "m32 42 v17 50 h1 38 v17 26 h34 13 v17 0 h0 8"},
    {'t', "m11 66 l11 14 v24 0 m0 50 l25 50"}, {'u', "m0 50 l0 20 v17 0 h35 22 m35 50 l35 0"}, {'v', "m0 50 l19 0 l38 50"}, {'w', "m0 50 l14 0 l28 40 l42 0 l56 50"},
    {'x', "m0 50 l36 0 m36 50 l0 0"}, {'y', "m0 50 l19 2 m38 50 l12 -18"}, {'z', "m0 50 l34 50 l0 0 l36 0"},
    {'{', "m18 78 h8 66 l8 44 v0 32 h8 20 l8 -2 v18 -14"}, {'|', "m0 78 l0 -14"}, {'}', "m0 78 h10 66 l10 44 v18 32 h10 20 l10 -2 v0 -14"}, {'~', "m0 26 l10 34 l24 26 l34 34"},
    {0xB0, "m10 72 h0 62 v10 52 h20 62 v10 72"}, {0xB7, "m0 30 l0 31"}, {0xD7, "m0 46 l32 14 m32 46 l0 14"},
    {0xDF, "m0 0 l0 54 v16 72 h31 57 v18 41 h36 20 v14 0"}, {0xC6, "m0 0 l32 70 l66 70 m36 70 l36 0 l66 0 m9 22 l36 22 m36 37 l62 37"}, {0xD8, "m28 70 h0 42 l0 28 v28 0 h56 28 l56 42 v28 70 m50 74 l6 -4"},
    {0xE6, "m34 27 l70 27 l70 30 v52 50 h34 28 l34 22 v53 0 h68 8 m34 30 v17 50 h0 28 l0 22 v17 0 h34 20"}, {0xF8, "m20 50 h0 28 l0 22 v20 0 h40 22 l40 28 v20 50 m36 55 l4 -5"},
    {0x2013, "m0 28 l36 28"}, {0x2014, "m0 28 l70 28"}, {0x2018, "m4 72 l0 60"}, {0x2019, "m4 72 l0 60"}, {0x201C, "m4 72 l0 60 m18 72 l14 60"}, {0x201D, "m4 72 l0 60 m18 72 l14 60"},
    {0x2026, "m0 0 l0 1 m20 0 l20 1 m40 0 l40 1"}, {0x2190, "m52 30 l0 30 m18 48 l0 30 l18 12"}, {0x2191, "m18 2 l18 62 m0 44 l18 62 l36 44"},
    {0x2192, "m0 30 l52 30 m34 48 l52 30 l34 12"}, {0x2193, "m18 62 l18 2 m0 20 l18 2 l36 20"},
    {0x25C0, "m22 54 l0 30 l22 6"}, {0x25B6, "m0 54 l22 30 l0 6"}, {0x2713, "m0 32 l16 12 l44 58"}, {0xFFFD, "m0 0 l0 64 l34 64 l34 0 l0 0"},
};
/* U+00C0 to U+00FF: a letter and a mark above it (below it for the cedilla). ' ': is in the table above, or not known */
static const char letters[] = "AAAAAA CEEEEIIII NOOOOO  UUUUY  aaaaaa ceeeeiiii nooooo  uuuuy y";
static const char marks[]   = "`'^~:o ,`'^:`'^: ~`'^~:  `'^:'  `'^~:o ,`'^:`'^: ~`'^~:  `'^:' :";
static const struct { char mark; const char *path; } mark_paths[] = {       /* x = 0 is the letter's middle, y = 0 the lowest place of a mark */
    {'`', "m-9 14 l3 3"}, {'\'', "m-3 3 l9 14"}, {'^', "m-11 3 l0 13 l11 3"}, {'~', "m-13 5 l-5 11 l5 5 l13 11"}, {':', "m-10 8 l-10 9 m10 8 l10 9"},
    {'o', "m0 18 h-8 10 v0 2 h8 10 v0 18"},
};

static const char *find(unsigned code)
{
    for (size_t i = 0; i < sizeof drawn / sizeof *drawn; i++) if (drawn[i].code == code) return drawn[i].path;
    return NULL;
}
static int trace(const char *path, float dx, float dy, Stroke *out, int n, float *right)
{
    float x = 0, y = 0;
    while (*path) {
        char what = *path++, *end;
        float to_x = strtof(path, &end), to_y = strtof(end, &end);
        path = end;
        while (*path == ' ') path++;
        if (to_x > *right) *right = to_x;
        if (what == 'l' && n < FONT_STROKES) out[n++] = (Stroke){ x + dx, y + dy, to_x + dx, to_y + dy };
        if (what == 'h' || what == 'v') {
            enum { STEPS = 10 };
            float px = x, py = y;
            for (int i = 1; i <= STEPS && n < FONT_STROKES; i++) {
                float a = i * 1.57079633f / STEPS, fast = sinf(a), slow = 1 - cosf(a);
                float qx = x + (to_x - x) * (what == 'h' ? fast : slow), qy = y + (to_y - y) * (what == 'h' ? slow : fast);
                out[n++] = (Stroke){ px + dx, py + dy, qx + dx, qy + dy };
                px = qx; py = qy;
            }
        }
        x = to_x; y = to_y;
    }
    return n;
}

int font_glyph(unsigned code, Stroke *out, float *advance)
{
    float right = 0, none = 0;
    int n = 0;
    if (code == ' ' || code == 0xA0) { *advance = 27; return 0; }
    const char *path = find(code);
    if (path) n = trace(path, font_side, 0, out, 0, &right);
    else if (code >= 0xC0 && code <= 0xFF && letters[code - 0xC0] != ' ') {
        char letter = letters[code - 0xC0], mark = marks[code - 0xC0];
        bool small = letter >= 'a';
        const char *base = letter == 'i' ? "m0 50 l0 0" : find((unsigned char)letter);
        n = trace(base, font_side, 0, out, 0, &right);
        if (mark == ',') n = trace("m0 0 l0 -8 l6 -11 v0 -20 l-6 -18", font_side + right / 2, 0, out, n, &none);
        for (size_t i = 0; i < sizeof mark_paths / sizeof *mark_paths; i++)
            if (mark_paths[i].mark == mark) n = trace(mark_paths[i].path, font_side + right / 2, small ? 58 : 76, out, n, &none);
        if (letter == 'i' || letter == 'I') { right += 8; for (int i = 0; i < n; i++) { out[i].x0 += 4; out[i].x1 += 4; } }
    } else return -1;
    *advance = right + 2 * font_side;
    if (code >= '0' && code <= '9') {                  /* all digits equally wide */
        float shift = (40 - right) / 2;
        for (int i = 0; i < n; i++) { out[i].x0 += shift; out[i].x1 += shift; }
        *advance = 40 + 2 * font_side;
    }
    return n;
}
