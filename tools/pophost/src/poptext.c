// poptext.c - Cocos2dxBitmap.createTextBitmap in C: lays text out as Android's Paint/Canvas code of
// cocos2d-x 0.x does (lines split at '\n' and wrapped at the width, line height = descent - ascent) and
// renders it white, premultiplied, RGBA, with stb_truetype. Fonts: a .ttf name is read from the APK's
// assets (or the port's fonts/), anything else gets the game's UbisoftText.ttf; missing glyphs fall back
// to msmincho.ttf (Japanese).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
#include "pophost.h"

typedef struct { char name[256]; unsigned char *data; stbtt_fontinfo info; int ok; } font;
static font fonts[8]; static int nfonts;

static font *get_font(const char *name)
{
    for (int i = 0; i < nfonts; i++) if (!strcmp(fonts[i].name, name)) return fonts[i].ok ? &fonts[i] : NULL;
    if (nfonts == 8) return NULL;
    font *f = &fonts[nfonts++];
    snprintf(f->name, sizeof f->name, "%s", name);
    size_t len = 0;
    f->data = pop_asset(name, &len);
    if (!f->data) { char p[512]; snprintf(p, sizeof p, "Extra/font/%s", name); f->data = pop_asset(p, &len); }
    f->ok = f->data && stbtt_InitFont(&f->info, f->data, stbtt_GetFontOffsetForIndex(f->data, 0));
    pop_log("font %s: %s", name, f->ok ? "ok" : "missing");
    return f->ok ? f : NULL;
}

static int utf8_next(const char **s)
{
    const unsigned char *p = (const unsigned char *)*s;
    int c = *p++;
    if (c >= 0xF0) { c = (c & 7) << 18 | (p[0] & 63) << 12 | (p[1] & 63) << 6 | (p[2] & 63); p += 3; }
    else if (c >= 0xE0) { c = (c & 15) << 12 | (p[0] & 63) << 6 | (p[1] & 63); p += 2; }
    else if (c >= 0xC0) { c = (c & 31) << 6 | (p[0] & 63); p += 1; }
    *s = (const char *)p;
    return c;
}

typedef struct { font *f; float scale; } face;
static face pick(face *main, face *alt, int cp)
{
    if (stbtt_FindGlyphIndex(&main->f->info, cp) || !alt->f) return *main;
    return stbtt_FindGlyphIndex(&alt->f->info, cp) ? *alt : *main;
}
static float advance(face *m, face *a, int cp, int next)
{
    face f = pick(m, a, cp);
    int adv, lsb; stbtt_GetCodepointHMetrics(&f.f->info, cp, &adv, &lsb);
    float x = adv * f.scale;
    if (next) x += stbtt_GetCodepointKernAdvance(&f.f->info, cp, next) * f.scale;
    return x;
}
static float measure(face *m, face *a, const char *s, const char *end)
{
    float w = 0;
    while (s < end) { int c = utf8_next(&s); const char *t = s; int n = t < end ? utf8_next(&t) : 0; w += advance(m, a, c, n); }
    return w;
}

typedef struct { const char *s, *e; } line;

int text_bitmap(const char *text, const char *fontname, int size, int align, int width, int height,
                int *ow, int *oh, uint8_t **rgba)
{
    const char *fn = (fontname && strstr(fontname, ".ttf")) ? fontname : "Extra/font/UbisoftText.ttf";
    font *f = get_font(fn);
    if (!f) f = get_font("Extra/font/UbisoftText.ttf");
    if (!f) return -1;
    font *jf = get_font("Extra/font/msmincho.ttf");
    if (size <= 0) size = 16;
    if (text && text[0] == '\x01') { text++; size = size * 6 / 10; }   // pophooks.c: a small text (the achievement pop-up)
    face m = { f, stbtt_ScaleForMappingEmToPixels(&f->info, size) };
    face a = { jf, jf ? stbtt_ScaleForMappingEmToPixels(&jf->info, size) : 0 };
    int asc, desc, gap; stbtt_GetFontVMetrics(&f->info, &asc, &desc, &gap);
    float ascent = asc * m.scale, descent = -desc * m.scale;
    int lh = (int)ceilf(ascent + descent);

    // lines: hard breaks, then word wrap at width (characters when a word alone is too long)
    int cap = 64, n = 0; line *ls = malloc(cap * sizeof *ls);
    const char *p = text;
    for (;;) {
        const char *nl = strchr(p, '\n'); const char *end = nl ? nl : p + strlen(p);
        const char *s = p;
        do {
            const char *e = end;
            if (width > 0 && measure(&m, &a, s, e) > width) {
                const char *q = s, *lastsp = NULL, *fit = s;
                while (q < end) {
                    const char *r = q; utf8_next(&r);
                    if (measure(&m, &a, s, r) > width) break;
                    if (*q == ' ') lastsp = q;
                    fit = r; q = r;
                }
                e = lastsp && lastsp > s ? lastsp : (fit > s ? fit : q + 1);
            }
            if (n == cap) { cap *= 2; ls = realloc(ls, cap * sizeof *ls); }
            ls[n].s = s; ls[n].e = e; n++;
            s = e; while (s < end && *s == ' ' && width > 0) s++;
        } while (s < end);
        if (!nl) break;
        p = nl + 1;
    }
    int maxw = 0;
    for (int i = 0; i < n; i++) { int w = (int)ceilf(measure(&m, &a, ls[i].s, ls[i].e)); if (w > maxw) maxw = w; }
    int W = width > 0 ? width : maxw, H = height > 0 ? height : lh * n;
    if (W <= 0) W = 1; if (H <= 0) H = 1;
    uint8_t *alpha = calloc((size_t)W * H, 1);
    int halign = align & 0x0f, valign = (align >> 4) & 0x0f;   // 1 left/top, 2 right/bottom, 3 center
    int total = lh * n, y0 = 0;
    if (valign == 3) y0 = (H - total) / 2; else if (valign == 2) y0 = H - total;
    for (int i = 0; i < n; i++) {
        float lw = measure(&m, &a, ls[i].s, ls[i].e), x = 0;
        if (halign == 3) x = (W - lw) / 2; else if (halign == 2) x = W - lw;
        float base = y0 + i * lh + ascent;
        const char *s = ls[i].s;
        while (s < ls[i].e) {
            int c = utf8_next(&s); const char *t = s; int nx = t < ls[i].e ? utf8_next(&t) : 0;
            face fc = pick(&m, &a, c);
            int x0, y0g, x1, y1;
            stbtt_GetCodepointBitmapBoxSubpixel(&fc.f->info, c, fc.scale, fc.scale, x - floorf(x), 0, &x0, &y0g, &x1, &y1);
            int gw = x1 - x0, gh = y1 - y0g;
            if (gw > 0 && gh > 0) {
                uint8_t *g = malloc(gw * gh);
                stbtt_MakeCodepointBitmapSubpixel(&fc.f->info, g, gw, gh, gw, fc.scale, fc.scale, x - floorf(x), 0, c);
                for (int yy = 0; yy < gh; yy++) {
                    int py = (int)base + y0g + yy; if (py < 0 || py >= H) continue;
                    for (int xx = 0; xx < gw; xx++) {
                        int px = (int)floorf(x) + x0 + xx; if (px < 0 || px >= W) continue;
                        int v = alpha[py * W + px] + g[yy * gw + xx]; alpha[py * W + px] = v > 255 ? 255 : v;
                    }
                }
                free(g);
            }
            x += advance(&m, &a, c, nx);
        }
    }
    uint8_t *out = malloc((size_t)W * H * 4);
    for (int i = 0; i < W * H; i++) memset(out + i * 4, alpha[i], 4);
    free(alpha); free(ls);
    *ow = W; *oh = H; *rgba = out;
    return 0;
}
