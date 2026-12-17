// popvideo.c - Cocos2dxVideo.playVideo in C: plays $POP_BASE/video/<name>.mpg (the game's H.264 .mp4 cut-scene
// converted once to MPEG-1 + MP2 by the setup) with pl_mpeg, letterboxed on the GLES 1.1 surface, its sound
// through the mixer. A / B / Start skip it. No .mpg: the video completes at once (as before).
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define PL_MPEG_IMPLEMENTATION
#include "pl_mpeg.h"
#include "gles1.h"
#include "pophost.h"

static plm_t *plm;
static uint8_t *rgba;
static GLuint tex;
static int vw, vh, tw, th, have_frame;
static double last_t;

static long nframes;
static void on_video(plm_t *p, plm_frame_t *f, void *u)
{
    plm_frame_to_rgba(f, rgba, vw * 4);
    have_frame = 1; nframes++;
}
static void on_audio(plm_t *p, plm_samples_t *s, void *u) { audio_stream_push(s->interleaved, s->count); }

static int pot(int v) { int p = 1; while (p < v) p <<= 1; return p; }

int video_start(const char *path)
{
    char name[1024];
    const char *dot = strrchr(path, '.');
    snprintf(name, sizeof name, "%s/video/%.*s.mpg", g_base_dir, (int)(dot ? dot - path : (long)strlen(path)), path);
    plm = plm_create_with_filename(name);
    if (!plm) { pop_log("video: no %s (skipped)", name); return 0; }
    vw = plm_get_width(plm); vh = plm_get_height(plm);
    tw = pot(vw); th = pot(vh);
    rgba = malloc((size_t)vw * vh * 4);
    memset(rgba, 0xff, (size_t)vw * vh * 4);   // pl_mpeg writes R, G, B only: alpha stays opaque
    plm_set_video_decode_callback(plm, on_video, NULL);
    plm_set_audio_enabled(plm, !getenv("POP_NOAUDIO"));
    plm_set_audio_decode_callback(plm, on_audio, NULL);
    plm_set_audio_lead_time(plm, 0.05);
    plm_set_loop(plm, 0);
    audio_stream_begin(plm_get_samplerate(plm));
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, tw, th, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    last_t = pop_now(); have_frame = 0;
    pop_log("video: %s %dx%d %.1f fps, %.1f s", name, vw, vh, plm_get_framerate(plm), plm_get_duration(plm));
    return 1;
}

void video_stop(void)
{
    if (!plm) return;
    plm_destroy(plm); plm = NULL;
    free(rgba); rgba = NULL;
    glDeleteTextures(1, &tex); tex = 0;
    audio_stream_end();
}

// one frame of the video; 0 when it has ended
int video_frame(void)
{
    if (!plm) return 0;
    double now = pop_now(), dt = now - last_t; last_t = now;
    if (dt > 0.1) dt = 0.1;
    plm_decode(plm, dt);
    static double dbg_t; if (getenv("POP_VIDEO_DEBUG") && now - dbg_t > 1) { dbg_t = now; pop_log("video: t %.2f decoded %ld ended %d", plm_get_time(plm), nframes, plm_has_ended(plm)); }
    if (plm_has_ended(plm)) return 0;
    GLint prevtex = 0; glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevtex);
    GLboolean blend = glIsEnabled(GL_BLEND), carr = glIsEnabled(GL_COLOR_ARRAY), tarr = glIsEnabled(GL_TEXTURE_COORD_ARRAY), t2d = glIsEnabled(GL_TEXTURE_2D);
    GLint ab = 0; glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &ab);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glViewport(0, 0, g_win_w, g_win_h);
    // the game's own state may have depth / alpha / scissor tests on: off for the film, put back after
    GLboolean dpt = glIsEnabled(GL_DEPTH_TEST), at = glIsEnabled(GL_ALPHA_TEST), st = glIsEnabled(GL_SCISSOR_TEST), cf = glIsEnabled(GL_CULL_FACE);
    glDisable(GL_DEPTH_TEST); glDisable(GL_ALPHA_TEST); glDisable(GL_SCISSOR_TEST); glDisable(GL_CULL_FACE);
    static int fb_logged;
    if (!fb_logged) { GLint fb = 0; glGetIntegerv(GL_FRAMEBUFFER_BINDING_OES, &fb); pop_log("video: framebuffer %d, depth %d alpha %d scissor %d cull %d", fb, dpt, at, st, cf); fb_logged = 1; }
    glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glBindTexture(GL_TEXTURE_2D, tex);
    if (have_frame) { glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, vw, vh, GL_RGBA, GL_UNSIGNED_BYTE, rgba); have_frame = 0; }
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
    glEnable(GL_TEXTURE_2D); glDisable(GL_BLEND);
    GLboolean varr = glIsEnabled(GL_VERTEX_ARRAY);
    glDisableClientState(GL_COLOR_ARRAY); glEnableClientState(GL_TEXTURE_COORD_ARRAY); glEnableClientState(GL_VERTEX_ARRAY);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrthof(0, g_win_w, g_win_h, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    float s = (float)g_win_w / vw; if (vh * s > g_win_h) s = (float)g_win_h / vh;
    float w = vw * s, h = vh * s, x = (g_win_w - w) / 2, y = (g_win_h - h) / 2;
    float u = (float)vw / tw, v = (float)vh / th;
    GLfloat vert[] = { x, y, x + w, y, x, y + h, x + w, y + h };
    GLfloat tc[] = { 0, 0, u, 0, 0, v, u, v };
    glColor4f(1, 1, 1, 1);
    glVertexPointer(2, GL_FLOAT, 0, vert); glTexCoordPointer(2, GL_FLOAT, 0, tc);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);   // cocos2d's own setting
    if (dpt) glEnable(GL_DEPTH_TEST);
    if (at) glEnable(GL_ALPHA_TEST);
    if (st) glEnable(GL_SCISSOR_TEST);
    if (cf) glEnable(GL_CULL_FACE);
    if (blend) glEnable(GL_BLEND);
    if (carr) glEnableClientState(GL_COLOR_ARRAY);
    if (!varr) glDisableClientState(GL_VERTEX_ARRAY);
    if (!tarr) glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    if (!t2d) glDisable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, prevtex);
    glBindBuffer(GL_ARRAY_BUFFER, ab);
    return 1;
}
