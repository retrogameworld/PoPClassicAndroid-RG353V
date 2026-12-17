// popzip.c - read single entries out of a zip (the APK): stored or deflated, by exact name.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>
#include "pophost.h"

typedef struct { char *name; uint32_t off, csize, usize; uint16_t method; } zent;
struct popzip { FILE *f; zent *e; int n; };

static uint16_t u16(const uint8_t *p) { return p[0] | p[1] << 8; }
static uint32_t u32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

popzip *zip_open(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    long tail = size < 66000 ? size : 66000;
    uint8_t *buf = malloc(tail);
    fseek(f, size - tail, SEEK_SET);
    if (fread(buf, 1, tail, f) != (size_t)tail) { free(buf); fclose(f); return NULL; }
    long i;
    for (i = tail - 22; i >= 0; i--) if (u32(buf + i) == 0x06054b50) break;
    if (i < 0) { free(buf); fclose(f); return NULL; }
    uint32_t cnt = u16(buf + i + 10), cdsize = u32(buf + i + 12), cdoff = u32(buf + i + 16);
    free(buf);
    uint8_t *cd = malloc(cdsize);
    fseek(f, cdoff, SEEK_SET);
    if (fread(cd, 1, cdsize, f) != cdsize) { free(cd); fclose(f); return NULL; }
    popzip *z = calloc(1, sizeof *z);
    z->f = f; z->e = calloc(cnt, sizeof(zent));
    uint8_t *p = cd;
    for (uint32_t k = 0; k < cnt && p + 46 <= cd + cdsize; k++) {
        if (u32(p) != 0x02014b50) break;
        uint16_t nl = u16(p + 28), xl = u16(p + 30), cl = u16(p + 32);
        zent *e = &z->e[z->n++];
        e->method = u16(p + 10); e->csize = u32(p + 20); e->usize = u32(p + 24); e->off = u32(p + 42);
        e->name = malloc(nl + 1); memcpy(e->name, p + 46, nl); e->name[nl] = 0;
        p += 46 + nl + xl + cl;
    }
    free(cd);
    return z;
}

static zent *find(popzip *z, const char *name)
{
    for (int i = 0; i < z->n; i++) if (!strcmp(z->e[i].name, name)) return &z->e[i];
    return NULL;
}

int zip_has(popzip *z, const char *name) { return z && find(z, name) != NULL; }

void *zip_read(popzip *z, const char *name, size_t *len)
{
    if (!z) return NULL;
    zent *e = find(z, name);
    if (!e) return NULL;
    uint8_t lh[30];
    fseek(z->f, e->off, SEEK_SET);
    if (fread(lh, 1, 30, z->f) != 30 || u32(lh) != 0x04034b50) return NULL;
    fseek(z->f, e->off + 30 + u16(lh + 26) + u16(lh + 28), SEEK_SET);
    uint8_t *c = malloc(e->csize ? e->csize : 1);
    if (fread(c, 1, e->csize, z->f) != e->csize) { free(c); return NULL; }
    if (e->method == 0) { if (len) *len = e->csize; return c; }
    uint8_t *u = malloc(e->usize + 1);
    z_stream s; memset(&s, 0, sizeof s);
    inflateInit2(&s, -15);
    s.next_in = c; s.avail_in = e->csize; s.next_out = u; s.avail_out = e->usize;
    int r = inflate(&s, Z_FINISH);
    inflateEnd(&s);
    free(c);
    if (r != Z_STREAM_END) { free(u); return NULL; }
    u[e->usize] = 0;
    if (len) *len = e->usize;
    return u;
}
