// popjava.c - the Java side of Prince of Persia Classic, in C on fakejni: Cocos2dxActivity's static
// sound/music/system methods, Cocos2dxBitmap text, Cocos2dxRenderer's frame interval, Cocos2dxVideo, and quiet
// stand-ins for the online/store utilities (Flurry, Papaya, cross promotion, sharing, in-app).
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../pmu/jni/fakejni.h"
#include "pophost.h"

#define ACT "org/cocos2dx/lib/Cocos2dxActivity"
static jvalue V(void) { jvalue r; r.j = 0; return r; }
static const char *S(const jvalue *a, int i) { return a[i].l ? fj_cstr((jstring)a[i].l) : ""; }

// ---- music / effects -------------------------------------------------------------------------------------
static jvalue m_play(JNIEnv *e, jobject s, const jvalue *a, void *u) { audio_music_play(S(a, 0), a[1].z); return V(); }
static jvalue m_preload(JNIEnv *e, jobject s, const jvalue *a, void *u) { audio_music_preload(S(a, 0)); return V(); }
static jvalue m_stop(JNIEnv *e, jobject s, const jvalue *a, void *u) { audio_music_stop(); return V(); }
static jvalue m_pause(JNIEnv *e, jobject s, const jvalue *a, void *u) { audio_music_pause(); return V(); }
static jvalue m_resume(JNIEnv *e, jobject s, const jvalue *a, void *u) { audio_music_resume(); return V(); }
static jvalue m_rewind(JNIEnv *e, jobject s, const jvalue *a, void *u) { audio_music_rewind(); return V(); }
static jvalue m_playing(JNIEnv *e, jobject s, const jvalue *a, void *u) { return fj_z(audio_music_playing()); }
static jvalue m_getvol(JNIEnv *e, jobject s, const jvalue *a, void *u) { return fj_f(audio_music_get_volume()); }
static jvalue m_setvol(JNIEnv *e, jobject s, const jvalue *a, void *u) { audio_music_volume(a[0].f); return V(); }
static jvalue x_play(JNIEnv *e, jobject s, const jvalue *a, void *u) { return fj_i(audio_fx_play(S(a, 0), a[1].z)); }
static jvalue x_preload(JNIEnv *e, jobject s, const jvalue *a, void *u) { audio_fx_preload(S(a, 0)); return V(); }
static jvalue x_unload(JNIEnv *e, jobject s, const jvalue *a, void *u) { audio_fx_unload(S(a, 0)); return V(); }
static jvalue x_stop(JNIEnv *e, jobject s, const jvalue *a, void *u) { audio_fx_stop(a[0].i); return V(); }
static jvalue x_pause(JNIEnv *e, jobject s, const jvalue *a, void *u) { audio_fx_pause(a[0].i); return V(); }
static jvalue x_resume(JNIEnv *e, jobject s, const jvalue *a, void *u) { audio_fx_resume(a[0].i); return V(); }
static jvalue x_pauseall(JNIEnv *e, jobject s, const jvalue *a, void *u) { audio_fx_pause_all(); return V(); }
static jvalue x_resumeall(JNIEnv *e, jobject s, const jvalue *a, void *u) { audio_fx_resume_all(); return V(); }
static jvalue x_stopall(JNIEnv *e, jobject s, const jvalue *a, void *u) { audio_fx_stop_all(); return V(); }
static jvalue x_getvol(JNIEnv *e, jobject s, const jvalue *a, void *u) { return fj_f(audio_fx_get_volume()); }
static jvalue x_setvol(JNIEnv *e, jobject s, const jvalue *a, void *u) { audio_fx_volume(a[0].f); return V(); }
static jvalue a_end(JNIEnv *e, jobject s, const jvalue *a, void *u) { audio_music_stop(); audio_fx_stop_all(); return V(); }

// ---- system ---------------------------------------------------------------------------------------------
static jvalue s_lang(JNIEnv *e, jobject s, const jvalue *a, void *u)
{
    const char *l = getenv("POP_LANG");     // ISO 639 code: en fr de it es ja ...
    return fj_l(fj_string(l && *l ? l : "en"));
}
static jvalue s_locale(JNIEnv *e, jobject s, const jvalue *a, void *u)
{
    const char *l = getenv("POP_LOCALE");
    return fj_l(fj_string(l && *l ? l : "en_US"));
}
static jvalue s_pkg(JNIEnv *e, jobject s, const jvalue *a, void *u) { return fj_l(fj_string("org.ubisoft.premium.POPClassic")); }
static jvalue s_msg(JNIEnv *e, jobject s, const jvalue *a, void *u) { pop_log("message box: %s | %s", S(a, 0), S(a, 1)); return V(); }
static jvalue s_url(JNIEnv *e, jobject s, const jvalue *a, void *u) { pop_log("openURL %s (ignored)", S(a, 0)); return V(); }
static jvalue s_quit(JNIEnv *e, jobject s, const jvalue *a, void *u) { pop_log("terminateProcess"); fflush(stderr); _exit(0); }
static jvalue s_nop(JNIEnv *e, jobject s, const jvalue *a, void *u) { return V(); }
static jvalue s_false(JNIEnv *e, jobject s, const jvalue *a, void *u) { return fj_z(0); }
static jvalue s_empty(JNIEnv *e, jobject s, const jvalue *a, void *u) { return fj_l(fj_string("")); }
static jvalue s_device(JNIEnv *e, jobject s, const jvalue *a, void *u) { return fj_l(fj_string("RG353V")); }
static jvalue s_interval(JNIEnv *e, jobject s, const jvalue *a, void *u)
{
    if (a[0].d > 0.001 && a[0].d < 1) g_anim_interval = a[0].d;
    pop_log("setAnimationInterval %.4f", a[0].d);
    return V();
}

// ---- text: Cocos2dxBitmap.createTextBitmap(text, font, size, alignment, width, height) -> nativeInitBitmapDC
static jvalue b_text(JNIEnv *e, jobject s, const jvalue *a, void *u)
{
    int w = 0, h = 0; uint8_t *px = NULL;
    if (text_bitmap(S(a, 0), S(a, 1), a[2].i, a[3].i, a[4].i, a[5].i, &w, &h, &px) != 0 || !px) {
        w = h = 1; px = calloc(1, 4);
    }
    jarray arr = fj_array_new("B", w * h * 4);
    memcpy(fj_array_data(arr), px, (size_t)w * h * 4);
    free(px);
    jvalue v[3]; v[0] = fj_i(w); v[1] = fj_i(h); v[2] = fj_l(arr);
    fj_invoke_native(pop_native("Java_org_cocos2dx_lib_Cocos2dxBitmap_nativeInitBitmapDC"), e,
                     fj_class_find("org/cocos2dx/lib/Cocos2dxBitmap"), "(II[B)V", v);
    return V();
}

// ---- video: Cocos2dxVideo.playVideo(path, ?, ?) -> popvideo.c; completion -> onVideoCompleted
static int video_pending;
volatile int g_video_skip;
int g_video_playing;
static jvalue v_play(JNIEnv *e, jobject s, const jvalue *a, void *u)
{
    pop_log("playVideo %s %d %d", S(a, 0), a[1].z, a[2].z);
    g_video_skip = 0;
    if (!getenv("POP_NOVIDEO") && video_start(S(a, 0))) g_video_playing = 1;
    else video_pending = 2;   // nothing to play: completes on the next frame
    return V();
}
static void video_done(void)
{
    void *fn = pop_native("Java_org_cocos2dx_lib_Cocos2dxVideo_onVideoCompleted");
    if (fn) fj_invoke_native(fn, fj_env(), fj_class_find("org/cocos2dx/lib/Cocos2dxVideo"), "()V", NULL);
}
// before each frame: 1 = a video frame was drawn instead of the game's
int java_video_tick(void)
{
    if (g_video_playing) {
        if (!g_video_skip && video_frame()) return 1;
        video_stop(); g_video_playing = 0; g_video_skip = 0;
        pop_log("video done");
        video_done();
        return 0;
    }
    if (video_pending && --video_pending == 0) video_done();
    return 0;
}

void java_setup(void)
{
    const char *classes[] = { ACT, "org/cocos2dx/lib/Cocos2dxRenderer", "org/cocos2dx/lib/Cocos2dxBitmap",
        "org/cocos2dx/lib/Cocos2dxGLSurfaceView", "org/cocos2dx/lib/Cocos2dxVideo", "org/cocos2dx/lib/Cocos2dxAccelerometer",
        "org/cocos2dx/lib/ShareUtility", "org/cocos2dx/lib/UbiPapayaUtility", "org/cocos2dx/lib/CrossPromotionUtility",
        "org/cocos2dx/lib/FlurryUtility", "org/cocos2dx/lib/InAppUtility", "org/ubisoft/InApp/InAppHandler" };
    for (size_t i = 0; i < sizeof classes / sizeof *classes; i++) fj_class_define(classes[i], NULL);

    FJ_STATIC(ACT, "playBackgroundMusic", "(Ljava/lang/String;Z)V", m_play);
    FJ_STATIC(ACT, "preloadBackgroundMusic", "(Ljava/lang/String;)V", m_preload);
    FJ_STATIC(ACT, "stopBackgroundMusic", "()V", m_stop);
    FJ_STATIC(ACT, "pauseBackgroundMusic", "()V", m_pause);
    FJ_STATIC(ACT, "resumeBackgroundMusic", "()V", m_resume);
    FJ_STATIC(ACT, "rewindBackgroundMusic", "()V", m_rewind);
    FJ_STATIC(ACT, "isBackgroundMusicPlaying", "()Z", m_playing);
    FJ_STATIC(ACT, "getBackgroundMusicVolume", "()F", m_getvol);
    FJ_STATIC(ACT, "setBackgroundMusicVolume", "(F)V", m_setvol);
    FJ_STATIC(ACT, "playEffect", "(Ljava/lang/String;Z)I", x_play);
    FJ_STATIC(ACT, "preloadEffect", "(Ljava/lang/String;)V", x_preload);
    FJ_STATIC(ACT, "unloadEffect", "(Ljava/lang/String;)V", x_unload);
    FJ_STATIC(ACT, "stopEffect", "(I)V", x_stop);
    FJ_STATIC(ACT, "pauseEffect", "(I)V", x_pause);
    FJ_STATIC(ACT, "resumeEffect", "(I)V", x_resume);
    FJ_STATIC(ACT, "pauseAllEffects", "()V", x_pauseall);
    FJ_STATIC(ACT, "resumeAllEffects", "()V", x_resumeall);
    FJ_STATIC(ACT, "stopAllEffects", "()V", x_stopall);
    FJ_STATIC(ACT, "getEffectsVolume", "()F", x_getvol);
    FJ_STATIC(ACT, "setEffectsVolume", "(F)V", x_setvol);
    FJ_STATIC(ACT, "end", "()V", a_end);
    FJ_STATIC(ACT, "getCurrentLanguage", "()Ljava/lang/String;", s_lang);
    FJ_STATIC(ACT, "getCurrentLocale", "()Ljava/lang/String;", s_locale);
    FJ_STATIC(ACT, "getCocos2dxPackageName", "()Ljava/lang/String;", s_pkg);
    FJ_STATIC(ACT, "showMessageBox", "(Ljava/lang/String;Ljava/lang/String;)V", s_msg);
    FJ_STATIC(ACT, "openURL", "(Ljava/lang/String;)V", s_url);
    FJ_STATIC(ACT, "terminateProcess", "()V", s_quit);
    FJ_STATIC(ACT, "enableAccelerometer", "()V", s_nop);
    FJ_STATIC(ACT, "disableAccelerometer", "()V", s_nop);
    FJ_STATIC(ACT, "displayBannerAds", "()V", s_nop);
    FJ_STATIC(ACT, "displayFullPageAds", "()V", s_nop);
    FJ_STATIC(ACT, "startStaticLoadingDialogueBox", "()V", s_nop);
    FJ_STATIC(ACT, "stopStaticLoadingDialogueBox", "()V", s_nop);
    FJ_STATIC(ACT, "checkInternetConnection", "()Z", s_false);
    FJ_STATIC(ACT, "getDeviceName", "()Ljava/lang/String;", s_device);
    FJ_STATIC("org/cocos2dx/lib/Cocos2dxRenderer", "setAnimationInterval", "(D)V", s_interval);
    FJ_STATIC("org/cocos2dx/lib/Cocos2dxBitmap", "createTextBitmap", "(Ljava/lang/String;Ljava/lang/String;IIII)V", b_text);
    FJ_STATIC("org/cocos2dx/lib/Cocos2dxGLSurfaceView", "openIMEKeyboard", "()V", s_nop);
    FJ_STATIC("org/cocos2dx/lib/Cocos2dxGLSurfaceView", "closeIMEKeyboard", "()V", s_nop);
    FJ_STATIC("org/cocos2dx/lib/Cocos2dxVideo", "playVideo", "(Ljava/lang/String;ZZ)V", v_play);
    FJ_STATIC("org/cocos2dx/lib/Cocos2dxVideo", "openURL", "(Ljava/lang/String;)V", s_url);
    FJ_STATIC("org/cocos2dx/lib/ShareUtility", "openURL", "(Ljava/lang/String;)V", s_url);
    FJ_STATIC("org/cocos2dx/lib/ShareUtility", "getDeviceName", "()Ljava/lang/String;", s_device);
    FJ_STATIC("org/cocos2dx/lib/ShareUtility", "playVideo", "(Ljava/lang/String;ZZ)V", v_play);   // the game starts its films here
    // online features: answered "not available" (the placeholders already return 0 / null)
    FJ_STATIC("org/cocos2dx/lib/CrossPromotionUtility", "hasNewWebNews", "()Z", s_false);
    FJ_STATIC("org/cocos2dx/lib/CrossPromotionUtility", "isWebNewsAvailable", "()Z", s_false);
    (void)s_empty;
}
