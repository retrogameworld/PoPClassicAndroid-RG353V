// popaudio.c - SimpleAudioEngine's Java side (Cocos2dxMusic = MediaPlayer, Cocos2dxSound = SoundPool) on
// SDL2 audio: one music stream decoded from MP3 as it plays, up to 24 effect voices from decoded clips.
// Paths are the game's asset names (Extra/Audio/...). An .mp4/.m4a clip (AAC) plays its .mp3/.ogg
// stand-in from the port's audio/ folder when one is there (the setup makes them), else nothing.
#define _GNU_SOURCE
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL2/SDL.h>
#define DR_MP3_IMPLEMENTATION
#include "dr_mp3.h"
#include "pophost.h"
#include <unistd.h>

#define RATE 44100
#define VOICES 24
typedef struct { char *name; int16_t *pcm; size_t frames; } clip;   // stereo frames
typedef struct { clip *c; double pos, step; int loop, paused, id, pending; } voice;   // pending: not started until the frame is shown

static SDL_AudioDeviceID dev;
static pthread_mutex_t lk = PTHREAD_MUTEX_INITIALIZER;
static clip *clips; static int nclips, capclips;
static voice voices[VOICES]; static int next_id = 1;
static float fx_vol = 1, mus_vol = 1;
// music: the whole MP3 kept compressed in memory, decoded in the callback
static struct { char *name; void *data; size_t len; drmp3 mp3; int open, playing, paused, loop;
                int16_t sbuf[4100 * 2]; int sn, pending; double spos; } mus;

static void *read_audio(const char *path, size_t *len, char *used, size_t usedsz)
{
    char alt[1024];
    const char *dot = strrchr(path, '.');
    // the Xbox 360 game's own sound of the same name (made from the player's own 360 copy by tools/x360/make360set.py) wins;
    // POP_ANDROID_SOUNDS=1 keeps the Android ones
    if (!getenv("POP_ANDROID_SOUNDS")) {
        snprintf(alt, sizeof alt, "%s/audio360/%.*s.mp3", g_base_dir, (int)(dot ? dot - path : (long)strlen(path)), path);
        void *d = pop_asset(alt, len);
        if (d) { snprintf(used, usedsz, "%s", alt); return d; }
    }
    if (dot && (!strcasecmp(dot, ".mp4") || !strcasecmp(dot, ".m4a"))) {
        snprintf(alt, sizeof alt, "%s/audio/%.*s.mp3", g_base_dir, (int)(dot - path), path);
        void *d = pop_asset(alt, len);
        if (d) { snprintf(used, usedsz, "%s", alt); return d; }
        pop_log("audio: no stand-in for %s (%s)", path, alt);
        return NULL;
    }
    snprintf(used, usedsz, "%s", path);
    return pop_asset(path, len);
}

static clip *load_clip(const char *path)
{
    for (int i = 0; i < nclips; i++) if (!strcmp(clips[i].name, path)) return &clips[i];
    size_t len; char used[1024];
    void *d = read_audio(path, &len, used, sizeof used);
    if (!d) { pop_log("audio: cannot read %s", path); return NULL; }
    drmp3_config cfg; drmp3_uint64 frames = 0;
    drmp3 m;
    if (!drmp3_init_memory(&m, d, len, NULL)) { free(d); pop_log("audio: not mp3 %s", used); return NULL; }
    cfg.channels = m.channels; cfg.sampleRate = m.sampleRate;
    drmp3_uninit(&m);
    int16_t *src = drmp3_open_memory_and_read_pcm_frames_s16(d, len, &cfg, &frames, NULL);
    free(d);
    if (!src) return NULL;
    // to 44.1 kHz stereo (linear)
    size_t outn = (size_t)((double)frames * RATE / cfg.sampleRate);
    int16_t *pcm = malloc((outn + 1) * 4);
    for (size_t i = 0; i < outn; i++) {
        double sp = (double)i * cfg.sampleRate / RATE; size_t k = (size_t)sp; double fr = sp - k;
        size_t k2 = k + 1 < frames ? k + 1 : k;
        for (int ch = 0; ch < 2; ch++) {
            int c = cfg.channels == 1 ? 0 : ch;
            double v = src[k * cfg.channels + c] * (1 - fr) + src[k2 * cfg.channels + c] * fr;
            pcm[i * 2 + ch] = (int16_t)v;
        }
    }
    drmp3_free(src, NULL);
    if (nclips == capclips) { capclips = capclips ? capclips * 2 : 64; clips = realloc(clips, capclips * sizeof *clips); }
    clip *c = &clips[nclips++];
    c->name = strdup(path); c->pcm = pcm; c->frames = outn;
    return c;
}

static void stream_mix(float *acc, int n);
static void mix(void *ud, Uint8 *stream, int bytes)
{
    int n = bytes / 4;
    int16_t *out = (int16_t *)stream;
    static float acc[8192 * 2];
    if (n > 8192) n = 8192;
    memset(acc, 0, n * 2 * sizeof(float));
    pthread_mutex_lock(&lk);
    if (mus.open && mus.playing && !mus.paused && !mus.pending) {
        // music at its own rate, kept in a small stereo buffer across callbacks, resampled linearly
        static int16_t tmp[2048 * 2];
        double step = (double)mus.mp3.sampleRate / RATE;
        int ch = mus.mp3.channels, empty = 0;
        for (int i = 0; i < n; i++) {
            while (mus.spos + 1 >= mus.sn) {
                int drop = (int)mus.spos;
                if (drop > mus.sn) drop = mus.sn;
                memmove(mus.sbuf, mus.sbuf + drop * 2, (mus.sn - drop) * 4);
                mus.sn -= drop; mus.spos -= drop;
                drmp3_uint64 got = drmp3_read_pcm_frames_s16(&mus.mp3, 2048, tmp);
                if (!got) {
                    if (mus.loop && empty++ < 2) { drmp3_seek_to_pcm_frame(&mus.mp3, 0); continue; }
                    mus.playing = 0; goto music_done;
                }
                empty = 0;
                for (drmp3_uint64 k = 0; k < got; k++) {
                    mus.sbuf[(mus.sn + k) * 2] = tmp[k * ch];
                    mus.sbuf[(mus.sn + k) * 2 + 1] = tmp[k * ch + (ch > 1)];
                }
                mus.sn += (int)got;
            }
            int k = (int)mus.spos; float fr = (float)(mus.spos - k);
            acc[i * 2] += (mus.sbuf[k * 2] + (mus.sbuf[k * 2 + 2] - mus.sbuf[k * 2]) * fr) * mus_vol;
            acc[i * 2 + 1] += (mus.sbuf[k * 2 + 1] + (mus.sbuf[k * 2 + 3] - mus.sbuf[k * 2 + 1]) * fr) * mus_vol;
            mus.spos += step;
        }
    }
music_done:
    stream_mix(acc, n);
    for (int v = 0; v < VOICES; v++) {
        voice *vc = &voices[v];
        if (!vc->c || vc->paused) continue;
        for (int i = 0; i < n; i++) {
            if (vc->pending) break;
            if (vc->pos >= vc->c->frames) { if (vc->loop) vc->pos -= vc->c->frames; else { vc->c = NULL; break; } }
            size_t k = (size_t)vc->pos;
            acc[i * 2] += vc->c->pcm[k * 2] * fx_vol;
            acc[i * 2 + 1] += vc->c->pcm[k * 2 + 1] * fx_vol;
            vc->pos += vc->step;
        }
    }
    pthread_mutex_unlock(&lk);
    for (int i = 0; i < n * 2; i++) { float v = acc[i]; out[i] = v > 32767 ? 32767 : v < -32768 ? -32768 : (int16_t)v; }
    if (bytes / 4 > n) memset(stream + n * 4, 0, bytes - n * 4);
}

void audio_init(void)
{
    if (getenv("POP_NOAUDIO")) return;
    SDL_AudioSpec want = { 0 }, got;
    want.freq = RATE; want.format = AUDIO_S16SYS; want.channels = 2; want.samples = 1024; want.callback = mix;
    dev = SDL_OpenAudioDevice(NULL, 0, &want, &got, 0);
    if (!dev) { pop_log("audio: %s", SDL_GetError()); return; }
    pop_log("audio: %d Hz, %d samples", got.freq, got.samples);
    SDL_PauseAudioDevice(dev, 0);
}

static void music_open(const char *path)
{
    if (mus.name && !strcmp(mus.name, path) && mus.open) return;
    if (mus.open) { drmp3_uninit(&mus.mp3); mus.open = 0; }
    free(mus.data); mus.data = NULL; free(mus.name); mus.name = strdup(path);
    char used[1024];
    mus.data = read_audio(path, &mus.len, used, sizeof used);
    if (mus.data && drmp3_init_memory(&mus.mp3, mus.data, mus.len, NULL)) mus.open = 1;
    else pop_log("music: cannot open %s", path);
}
void audio_music_preload(const char *path) { pthread_mutex_lock(&lk); music_open(path); pthread_mutex_unlock(&lk); }
void audio_music_play(const char *path, int loop)
{
    pthread_mutex_lock(&lk);
    music_open(path);
    if (mus.open) { drmp3_seek_to_pcm_frame(&mus.mp3, 0); mus.sn = 0; mus.spos = 0; mus.playing = 1; mus.paused = 0; mus.loop = loop; mus.pending = !getenv("POP_SFX_NOW"); }
    pthread_mutex_unlock(&lk);
    pop_log("music %s%s", path, loop ? " (loop)" : "");
}
void audio_music_stop(void) { pthread_mutex_lock(&lk); mus.playing = 0; pthread_mutex_unlock(&lk); }
void audio_music_pause(void) { pthread_mutex_lock(&lk); mus.paused = 1; pthread_mutex_unlock(&lk); }
void audio_music_resume(void) { pthread_mutex_lock(&lk); mus.paused = 0; pthread_mutex_unlock(&lk); }
void audio_music_rewind(void) { pthread_mutex_lock(&lk); if (mus.open) { drmp3_seek_to_pcm_frame(&mus.mp3, 0); mus.sn = 0; mus.spos = 0; mus.playing = 1; mus.paused = 0; } pthread_mutex_unlock(&lk); }
int  audio_music_playing(void) { return mus.playing && !mus.paused; }
void audio_music_volume(float v) { mus_vol = v < 0 ? 0 : v > 1 ? 1 : v; }
float audio_music_get_volume(void) { return mus_vol; }

void audio_fx_preload(const char *path) { pthread_mutex_lock(&lk); load_clip(path); pthread_mutex_unlock(&lk); }
void audio_fx_unload(const char *path) { (void)path; }   // clips stay (they are small)
int audio_fx_play_(const char *path, int loop);
int audio_fx_play(const char *path, int loop)
{
    if (getenv("POP_SFX_LOG")) pop_log("sfx %s%s (t=%.2f)", path, loop ? " (loop)" : "", pop_now());
    // the jump: both games have one jump sound (the Android file is the 360's 73_jump re-encoded); the port's 360 set
    // adds jump_2 (lower, darker) and jump_3 (higher, with the 360's woosh under it): one of the three at random,
    // never the same twice in a row
    static int variants = -1;   // the 360 set's jump_2 / jump_3 there?
    if (variants < 0) { char p[1024]; snprintf(p, sizeof p, "%s/audio360/Extra/Audio/SFX/Movement/jump_2.mp3", g_base_dir);
                        variants = !access(p, R_OK) && !getenv("POP_ANDROID_SOUNDS"); }
    if (variants && strstr(path, "SFX/Movement/jump.mp3")) {
        static int last = -1;
        int k = rand() % 3; if (k == last) k = (k + 1 + rand() % 2) % 3;
        last = k;
        if (k) {
            char alt[256]; snprintf(alt, sizeof alt, "Extra/Audio/SFX/Movement/jump_%d.mp3", k + 1);
            int id = audio_fx_play_(alt, loop);
            if (id) return id;
        }
    }
    return audio_fx_play_(path, loop);
}
int audio_fx_play_(const char *path, int loop)
{
    pthread_mutex_lock(&lk);
    clip *c = load_clip(path);
    int id = 0;
    if (c) {
        int v, best = 0;
        for (v = 0; v < VOICES && voices[v].c; v++) if (voices[v].id < voices[best].id) best = v;
        if (v == VOICES) v = best;   // all busy: the oldest
        voices[v].c = c; voices[v].pos = 0; voices[v].loop = loop; voices[v].paused = 0; voices[v].id = id = next_id++;
        voices[v].pending = !getenv("POP_SFX_NOW");

        voices[v].step = 1.0;
    }
    pthread_mutex_unlock(&lk);
    return id;
}
static voice *by_id(int id) { for (int v = 0; v < VOICES; v++) if (voices[v].c && voices[v].id == id) return &voices[v]; return NULL; }
void audio_fx_stop(int id) { pthread_mutex_lock(&lk); voice *v = by_id(id); if (v) v->c = NULL; pthread_mutex_unlock(&lk); }
void audio_fx_pause(int id) { pthread_mutex_lock(&lk); voice *v = by_id(id); if (v) v->paused = 1; pthread_mutex_unlock(&lk); }
void audio_fx_resume(int id) { pthread_mutex_lock(&lk); voice *v = by_id(id); if (v) v->paused = 0; pthread_mutex_unlock(&lk); }
void audio_fx_pause_all(void) { pthread_mutex_lock(&lk); for (int v = 0; v < VOICES; v++) voices[v].paused = 1; pthread_mutex_unlock(&lk); }
void audio_fx_resume_all(void) { pthread_mutex_lock(&lk); for (int v = 0; v < VOICES; v++) voices[v].paused = 0; pthread_mutex_unlock(&lk); }
void audio_fx_stop_all(void) { pthread_mutex_lock(&lk); for (int v = 0; v < VOICES; v++) voices[v].c = NULL; pthread_mutex_unlock(&lk); }
void audio_fx_volume(float v) { fx_vol = v < 0 ? 0 : v > 1 ? 1 : v; }
float audio_fx_get_volume(void) { return fx_vol; }
void audio_pause_device(int p) { if (dev) SDL_PauseAudioDevice(dev, p); }

// ---- a cut-scene's sound (popvideo.c): float stereo at the video's rate, queued, mixed at 44.1 kHz ----
#define SQ (1 << 17)
static float sq[SQ * 2]; static volatile unsigned sq_w, sq_r; static double sq_step = 1, sq_frac; static int sq_on;
void audio_stream_begin(int rate) { pthread_mutex_lock(&lk); sq_w = sq_r = 0; sq_frac = 0; sq_step = rate > 0 ? (double)rate / RATE : 1; sq_on = 1; pthread_mutex_unlock(&lk); }
void audio_stream_end(void) { pthread_mutex_lock(&lk); sq_on = 0; sq_w = sq_r = 0; pthread_mutex_unlock(&lk); }
void audio_stream_push(const float *s, int frames)
{
    pthread_mutex_lock(&lk);
    for (int i = 0; i < frames && sq_w - sq_r < SQ - 1; i++) { unsigned k = sq_w % SQ; sq[k * 2] = s[i * 2]; sq[k * 2 + 1] = s[i * 2 + 1]; sq_w++; }
    pthread_mutex_unlock(&lk);
}
// called with lk held, from mix()
static void stream_mix(float *acc, int n)
{
    if (!sq_on) return;
    for (int i = 0; i < n && sq_r + 1 < sq_w; i++) {
        unsigned a = sq_r % SQ, b = (sq_r + 1) % SQ; float f = (float)sq_frac;
        acc[i * 2] += (sq[a * 2] + (sq[b * 2] - sq[a * 2]) * f) * 32767 * mus_vol;
        acc[i * 2 + 1] += (sq[a * 2 + 1] + (sq[b * 2 + 1] - sq[a * 2 + 1]) * f) * 32767 * mus_vol;
        sq_frac += sq_step; while (sq_frac >= 1) { sq_frac -= 1; sq_r++; }
    }
}
// The game starts a level's ambience and torches while its LOADING screen is still up (seconds before the level
// shows). pophooks.c marks the loading screen; new sounds wait until the level's controls are up (the level is on
// screen: its picture left the screen, was hidden or faded out), the main menu is back, or 12 s.
static int loading; static double loading_since;
void audio_loading(int on) { loading = on && !getenv("POP_SFX_NOW"); loading_since = pop_now(); }
int audio_loading_hold(void)
{
    if (!loading) return 0;
    if (hooks_loading_gone() || pop_now() - loading_since > 12) {
        loading = 0;
        if (getenv("POP_SFX_LOG")) pop_log("loading over after %.1f s: sounds start", pop_now() - loading_since);
        return 0;
    }
    return 1;
}

// When sounds start (a level's sound came before its picture). Sounds and music the game starts are
// held (pending) and begin after a frame is shown. After a frame over 0.1 s (a level or screen being built) they wait
// until 40 frames in a row ran at full speed (under 22 ms; 15 was not enough: the loading screen has short fast runs):
// a level loads behind its LOADING screen at 25-35 fps for
// seconds and starts its ambience meanwhile; full speed means its picture is up. At most 12 s. In play: one frame.
void audio_frame_presented(double frame_s)
{
    static int waiting, fast; static double since;
    if (frame_s > 0.1) {
        if (!waiting && getenv("POP_SFX_LOG")) pop_log("long frame %.0f ms (t=%.2f): sounds wait for full speed", frame_s * 1000, pop_now());
        waiting = 1; fast = 0; since = pop_now();
    } else if (waiting) {
        fast = frame_s < 0.022 ? fast + 1 : 0;
        if (getenv("POP_SFX_LOG") && !fast && frame_s > 0.03) pop_log("slow frame %.0f ms while waiting", frame_s * 1000);
        if (fast >= 40 || pop_now() - since > 12) {
            waiting = 0;
            if (getenv("POP_SFX_LOG")) pop_log("full speed again after %.1f s: sounds start", pop_now() - since);
        }
    }
    if (waiting) return;
    pthread_mutex_lock(&lk);
    for (int v = 0; v < VOICES; v++) voices[v].pending = 0;
    mus.pending = 0;
    pthread_mutex_unlock(&lk);
}
