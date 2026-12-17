// pophost.h - shared declarations of the Prince of Persia Classic (Android) host for ArkOS armhf.
#ifndef POPHOST_H
#define POPHOST_H
#include <stddef.h>
#include <stdint.h>

// popzip.c
typedef struct popzip popzip;
popzip *zip_open(const char *path);
void   *zip_read(popzip *z, const char *name, size_t *len);   // malloc'd, NUL-terminated past len
int     zip_has(popzip *z, const char *name);

// pophost.c
extern popzip *g_apk;
extern const char *g_apk_path, *g_obb_dir, *g_data_dir, *g_base_dir;
extern int g_win_w, g_win_h;            // game surface size
extern double g_anim_interval;          // Cocos2dxRenderer.setAnimationInterval
void  *pop_native(const char *sym);     // exported symbol of the loaded game libraries
void  *pop_asset(const char *path, size_t *len);   // assets/<path> of the APK, or a file path
void   pop_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
double pop_now(void);

// popjava.c
void java_setup(void);
int  java_video_tick(void);            // 1 = a video frame was drawn instead of the game's

// poptext.c
int  text_bitmap(const char *utf8, const char *font, int size, int align, int w, int h,
                 int *ow, int *oh, uint8_t **rgba);

// popaudio.c
void  audio_init(void);
void  audio_music_play(const char *path, int loop);
void  audio_music_preload(const char *path);
void  audio_music_stop(void);
void  audio_music_pause(void);
void  audio_music_resume(void);
void  audio_music_rewind(void);
int   audio_music_playing(void);
void  audio_music_volume(float v);
float audio_music_get_volume(void);
int   audio_fx_play(const char *path, int loop);
void  audio_fx_preload(const char *path);
void  audio_fx_unload(const char *path);
void  audio_fx_stop(int id);
void  audio_fx_pause(int id);
void  audio_fx_resume(int id);
void  audio_fx_pause_all(void);
void  audio_fx_resume_all(void);
void  audio_fx_stop_all(void);
void  audio_fx_volume(float v);
float audio_fx_get_volume(void);
void  audio_pause_device(int paused);
void  audio_loading(int on);             // the game's loading screen is up (1) or gone (0)
int   audio_loading_hold(void);
void  audio_loading_sprite(void *sp);  // pophooks.c: the loading screen's picture was made
int   hooks_loading_gone(void);
void  audio_frame_presented(double frame_s);   // after each swap (the frame's time): held sounds may start
void  audio_stream_begin(int rate);
void  audio_stream_end(void);
void  audio_stream_push(const float *interleaved, int frames);

// popvideo.c
int  video_start(const char *path);   // 0: no playable copy
int  video_frame(void);               // draws one frame; 0 = ended
void video_stop(void);
extern volatile int g_video_skip;     // set by the pad (A/B/Start) while a video plays
extern int g_video_playing;


// pophooks.c


int   hooks_play_state(void);           // 0 menus, 1 a level (walking), 2 a level (fighting)
void  hooks_patch_game(uintptr_t base);  // libgame_logic loaded, before its init
void  hooks_patch_cocos(uintptr_t base); // libcocos2d loaded
void *pop_cocos_sym(const char *sym);   // a libcocos2d definition (the original behind a hook)
// popinput.c
void input_init(void);
int  input_poll(void);                 // handles SDL events + scripted input; 0 = quit
void input_draw_cursor(void);
#endif
