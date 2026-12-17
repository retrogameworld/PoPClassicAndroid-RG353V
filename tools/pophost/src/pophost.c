// pophost.c - runs Prince of Persia Classic's Android native code (armeabi: libcocos2d, libcocosdenshion,
// libgame_logic) on ArkOS's 32-bit userland: portmaster-unity's last-armhf so_loader loads the libraries,
// fakejni stands in for the Java side (popjava.c), SDL2 gives the GLES 1.1 surface, the pad and the sound.
//
// Environment:
//   POP_BASE  port folder (default: the executable's folder); libs in $POP_BASE/lib, APK $POP_BASE/game/base.apk,
//             OBB folder $POP_BASE/game/obb, writable data $POP_BASE/data
//   POP_W/POP_H  game surface (default: the window's size)
//   POP_FPS_LOG=1  frame rate on stderr every 5 s (default on); POP_FPS_OSD=1 a counter in the corner
//   POP_SHOTS="t1,t2,.."  screenshots (seconds since start) -> $POP_SHOT_DIR/shot-N.ppm
//   POP_QUIT_AFTER=s  quit after s seconds (tests)
#define _GNU_SOURCE
#include <dlfcn.h>
#include <pthread.h>
#include <dirent.h>
#include <sys/syscall.h>
#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <SDL2/SDL.h>
#include "gles1.h"
#include "../pmu/loader/so_loader.h"
#include "../pmu/jni/fakejni.h"
#include "pophost.h"
extern const so_shim game_shims[];

popzip *g_apk;
const char *g_apk_path, *g_obb_dir, *g_data_dir, *g_base_dir;
int g_win_w = 640, g_win_h = 480;
double g_anim_interval = 1.0 / 60;
static SDL_Window *g_win;
static so_module *m_cocos, *m_denshion, *m_game;

double pop_now(void)
{
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}

void pop_log(const char *fmt, ...)
{
    va_list ap; va_start(ap, fmt);
    fprintf(stderr, "[pop] ");
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    va_end(ap);
}

void *pop_native(const char *sym)
{
    so_module *ms[] = { m_game, m_cocos, m_denshion };
    for (int i = 0; i < 3; i++) if (ms[i]) { void *p = so_sym(ms[i], sym); if (p) return p; }
    return NULL;
}

void *pop_asset(const char *path, size_t *len)
{
    if (path[0] == '/') {
        FILE *f = fopen(path, "rb");
        if (!f) return NULL;
        fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
        char *b = malloc(n + 1);
        if (fread(b, 1, n, f) != (size_t)n) { free(b); fclose(f); return NULL; }
        fclose(f); b[n] = 0; if (len) *len = n;
        return b;
    }
    char name[1024];
    snprintf(name, sizeof name, "assets/%s", path);
    void *d = zip_read(g_apk, name, len);
    if (!d) { snprintf(name, sizeof name, "%s/assets/%s", g_base_dir, path); FILE *f = fopen(name, "rb"); if (f) { fclose(f); return pop_asset(name, len); } }
    return d;
}

// ---- liblog --------------------------------------------------------------------------------------------
static int log_write(int prio, const char *tag, const char *text)
{
    static const char lv[] = "??VDIWEFS";
    fprintf(stderr, "%c/%s: %s%s", lv[prio & 7], tag ? tag : "?", text, (*text && text[strlen(text) - 1] == '\n') ? "" : "\n");
    return 1;
}
static int log_vprint(int prio, const char *tag, const char *fmt, va_list ap)
{
    char buf[2048]; vsnprintf(buf, sizeof buf, fmt, ap);
    return log_write(prio, tag, buf);
}
static int log_print(int prio, const char *tag, const char *fmt, ...)
{
    va_list ap; va_start(ap, fmt); int r = log_vprint(prio, tag, fmt, ap); va_end(ap); return r;
}
static void log_assert(const char *cond, const char *tag, const char *fmt, ...)
{
    char buf[1024] = ""; if (fmt) { va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap); }
    pop_log("assert %s %s: %s", cond ? cond : "", tag ? tag : "", buf);
    abort();
}
static const so_shim log_shims[] = {
    { "__android_log_print", (void *)log_print },
    { "__android_log_vprint", (void *)log_vprint },
    { "__android_log_write", (void *)log_write },
    { "__android_log_assert", (void *)log_assert },
    { NULL, NULL }
};

// ---- the app's private folder (/data/data/<package>) -> $POP_BASE/data ------------------------------------
// The game's saves go to /data/data/org.ubisoft.premium.POPClassic/...; its imports fopen/stat/remove get the
// path rewritten, then go on to the bionic stand-ins (bionic's FILE / struct stat layouts).
static const char app_dir[] = "/data/data/org.ubisoft.premium.POPClassic";
static const char *map_path(const char *p, char *buf, size_t n)
{
    size_t l = sizeof app_dir - 1;
    if (p && !strncmp(p, app_dir, l) && (p[l] == '/' || !p[l])) {
        snprintf(buf, n, "%s%s", g_data_dir, p + l);
        if (getenv("POP_PATH_LOG")) pop_log("path %s -> %s", p, buf);
        return buf;
    }
    return p;
}
static void *bionic_fn(const char *name)
{
    for (const so_shim *s = bionic_compat_table(); s->name; s++) if (!strcmp(s->name, name)) return s->fn;
    return dlsym(RTLD_DEFAULT, name);
}
static void *p_fopen(const char *path, const char *mode)
{
    static void *(*f)(const char *, const char *); if (!f) f = bionic_fn("fopen");
    char b[PATH_MAX]; return f(map_path(path, b, sizeof b), mode);
}
static int p_stat(const char *path, void *st)
{
    static int (*f)(const char *, void *); if (!f) f = bionic_fn("stat");
    char b[PATH_MAX]; return f(map_path(path, b, sizeof b), st);
}
static int p_remove(const char *path)
{
    char b[PATH_MAX]; return remove(map_path(path, b, sizeof b));
}
// POP_MUTEX_DEBUG=1: the game's pthread_mutex_lock/unlock remember who holds each mutex; a lock the calling
// thread already holds (a self-deadlock) is reported with both callers
#define MX 4096
static struct { void *m; long tid; void *caller; } mx[MX];
static unsigned mx_slot(void *m) { unsigned h = ((uintptr_t)m >> 2) * 2654435761u; for (unsigned i = 0; i < MX; i++) { unsigned s = (h + i) % MX; if (mx[s].m == m || !mx[s].m) return s; } return 0; }
static void where(void *a, char *b, size_t n) { uintptr_t bias = 0; const char *mm = so_module_at(a, &bias); const char *s = mm ? strrchr(mm, '/') : NULL; snprintf(b, n, "%s+0x%lx", s ? s + 1 : "?", (unsigned long)((uintptr_t)a - bias)); }
static int d_lock(void *m)
{
    static int (*f)(void *), (*tl)(void *); if (!f) { f = bionic_fn("pthread_mutex_lock"); tl = bionic_fn("pthread_mutex_trylock"); }
    void *caller = __builtin_return_address(0);
    long me = (long)pthread_self();
    if (tl(m) != 0) {
        unsigned s = mx_slot(m);
        if (mx[s].m == m && mx[s].tid == me) {
            char a[64], b[64]; where(caller, a, sizeof a); where(mx[s].caller, b, sizeof b);
            pop_log("SELF-DEADLOCK mutex %p (word 0x%x) locked again at %s, held since %s", m, *(unsigned *)m, a, b);
        }
        int r = f(m); if (r) return r;
    }
    unsigned s = mx_slot(m); mx[s].m = m; mx[s].tid = me; mx[s].caller = caller;
    return 0;
}
static int d_unlock(void *m)
{
    static int (*f)(void *); if (!f) f = bionic_fn("pthread_mutex_unlock");
    unsigned s = mx_slot(m); if (mx[s].m == m) mx[s].tid = 0;
    return f(m);
}
static const so_shim mutex_shims[] = { { "pthread_mutex_lock", (void *)d_lock }, { "pthread_mutex_unlock", (void *)d_unlock }, { NULL, NULL } };

static const so_shim path_shims[] = {
    { "fopen", (void *)p_fopen }, { "stat", (void *)p_stat }, { "remove", (void *)p_remove }, { NULL, NULL }
};

// ---- screenshots / fps ---------------------------------------------------------------------------------
static double shots[32]; static int nshots, shot_i;
static void take_shot(int n)
{
    int w = g_win_w, h = g_win_h;
    uint8_t *px = malloc(w * h * 4);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px);
    const char *dir = getenv("POP_SHOT_DIR"); char path[PATH_MAX];
    snprintf(path, sizeof path, "%s/shot-%d.ppm", dir ? dir : "/tmp", n);
    FILE *f = fopen(path, "wb");
    if (f) {
        fprintf(f, "P6\n%d %d\n255\n", w, h);
        for (int y = h - 1; y >= 0; y--) for (int x = 0; x < w; x++) fwrite(px + (y * w + x) * 4, 1, 3, f);
        fclose(f);
        pop_log("shot %s", path);
    }
    free(px);
}

static void dump_ctx(const char *what, int sig, void *addr, ucontext_t *uc)
{
    uintptr_t pc = uc->uc_mcontext.arm_pc, lr = uc->uc_mcontext.arm_lr, bias = 0, lbias = 0;
    const char *m = so_module_at((void *)pc, &bias), *lm = so_module_at((void *)lr, &lbias);
    Dl_info di; char hb[300] = "";
    if (!m && dladdr((void *)pc, &di)) snprintf(hb, sizeof hb, "%s+0x%lx %s", di.dli_fname ? di.dli_fname : "?",
        (unsigned long)(pc - (uintptr_t)di.dli_fbase), di.dli_sname ? di.dli_sname : "");
    Dl_info dl; if (!lm && dladdr((void *)lr, &dl)) { size_t k = strlen(hb); snprintf(hb + k, sizeof hb - k, " | lr %s+0x%lx %s",
        dl.dli_fname ? dl.dli_fname : "?", (unsigned long)(lr - (uintptr_t)dl.dli_fbase), dl.dli_sname ? dl.dli_sname : ""); }
    const char *hn = hb;
    fprintf(stderr, "[pop] %s signal %d addr %p pc %p (%s+0x%lx %s) lr %p (%s+0x%lx)\n", what, sig, addr,
            (void *)pc, m ? m : "?", (unsigned long)(pc - bias), hn, (void *)lr, lm ? lm : "?", (unsigned long)(lr - lbias));
    uintptr_t *sp = (uintptr_t *)uc->uc_mcontext.arm_sp;
    int shown = 0;
    for (int i = 0; i < 4096 && shown < 24; i++) {
        uintptr_t v = sp[i], b = 0;
        const char *mm = so_module_at((void *)v, &b);
        if (mm) { const char *base = strrchr(mm, '/'); fprintf(stderr, "[pop]   sp+%04x %s+0x%lx\n", i * 4, base ? base + 1 : mm, (unsigned long)(v - b)); shown++; }
    }
}

// watchdog: a frame that takes over 15 s gets the main thread's place printed (SIGUSR1), once a minute
static volatile double g_frame_start;
static pthread_t g_main_thread;
static void on_usr1(int sig, siginfo_t *si, void *uc) { char w[32]; snprintf(w, sizeof w, "STALL tid %ld", (long)syscall(SYS_gettid)); dump_ctx(w, sig, NULL, uc); }
static void *watchdog(void *u)
{
    for (;;) {
        sleep(5);
        double s = g_frame_start;
        if (s > 0 && pop_now() - s > 15) {
            DIR *d = opendir("/proc/self/task"); struct dirent *e; long me = syscall(SYS_gettid);
            while (d && (e = readdir(d))) { long t = atol(e->d_name); if (t > 0 && t != me) { syscall(SYS_tgkill, getpid(), t, SIGUSR1); usleep(300000); } }
            if (d) closedir(d);
            sleep(60);
        }
    }
    return NULL;
}

static void crash(int sig, siginfo_t *si, void *uc_)
{
    ucontext_t *uc = uc_;
    dump_ctx("CRASH", sig, si->si_addr, uc);
    signal(sig, SIG_DFL);
    _exit(128 + sig);
}

int main(int argc, char **argv)
{
    (void)argc;
    setvbuf(stderr, NULL, _IOLBF, 0);
    static char base[PATH_MAX];
    if (getenv("POP_BASE")) snprintf(base, sizeof base, "%s", getenv("POP_BASE"));
    else { if (!realpath(argv[0], base)) strcpy(base, "."); char *s = strrchr(base, '/'); if (s) *s = 0; }
    g_base_dir = base;
    static char apk[PATH_MAX], obb[PATH_MAX], data[PATH_MAX], libdir[PATH_MAX];
    snprintf(apk, sizeof apk, "%s/game/base.apk", base);
    snprintf(obb, sizeof obb, "%s/game/obb", base);
    snprintf(data, sizeof data, "%s/data", base);
    snprintf(libdir, sizeof libdir, "%s/game/lib", base);
    g_apk_path = apk; g_obb_dir = obb; g_data_dir = data;
    mkdir(data, 0755);
    if (chdir(data)) pop_log("chdir %s: %s", data, strerror(errno));
    g_apk = zip_open(apk);
    if (!g_apk) { pop_log("cannot open %s", apk); return 1; }

    struct sigaction sa; memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = crash; sa.sa_flags = SA_SIGINFO;
    sigaction(SIGSEGV, &sa, NULL); sigaction(SIGILL, &sa, NULL); sigaction(SIGBUS, &sa, NULL); sigaction(SIGABRT, &sa, NULL);
    sa.sa_sigaction = on_usr1; sa.sa_flags = SA_SIGINFO | SA_RESTART; sigaction(SIGUSR1, &sa, NULL);
    g_main_thread = pthread_self();
    { pthread_t wd; pthread_create(&wd, NULL, watchdog, NULL); pthread_detach(wd); }

    // ---- window + GLES 1.1 first: the libraries' GL imports bind to the driver SDL loaded
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER | SDL_INIT_JOYSTICK | SDL_INIT_TIMER) < 0) {
        pop_log("SDL_Init: %s", SDL_GetError()); return 1;
    }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 1);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 16);
    SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8); SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8); SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
    SDL_DisplayMode dm;
    if (SDL_GetDesktopDisplayMode(0, &dm) == 0 && dm.w > 0) { g_win_w = dm.w; g_win_h = dm.h; }
    if (getenv("POP_WIN")) sscanf(getenv("POP_WIN"), "%dx%d", &g_win_w, &g_win_h);
    g_win = SDL_CreateWindow("POPClassic", 0, 0, g_win_w, g_win_h, SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN);
    if (!g_win) { pop_log("SDL_CreateWindow: %s", SDL_GetError()); return 1; }
    SDL_GLContext ctx = SDL_GL_CreateContext(g_win);
    if (!ctx) { pop_log("SDL_GL_CreateContext: %s", SDL_GetError()); return 1; }
    if (gl_load()) return 1;
    SDL_GL_SetSwapInterval(getenv("POP_NOVSYNC") ? 0 : 1);
    SDL_ShowCursor(0);
    pop_log("window %dx%d GL %s / %s", g_win_w, g_win_h, glGetString(GL_VERSION), glGetString(GL_RENDERER));

    // POP_VIDEO_TEST=<asset path>: play one film with the host's player alone (no game), then quit (tests)
    if (getenv("POP_VIDEO_TEST")) {
        audio_init();
        if (getenv("POP_SHOTS")) { char *s = strdup(getenv("POP_SHOTS")); for (char *t = strtok(s, ","); t && nshots < 32; t = strtok(NULL, ",")) shots[nshots++] = atof(t); }
        if (!video_start(getenv("POP_VIDEO_TEST"))) return 1;
        double v0 = pop_now(); long n = 0;
        while (video_frame()) {
            double t = pop_now() - v0;
            if (shot_i < nshots && t >= shots[shot_i]) take_shot(++shot_i);
            SDL_GL_SwapWindow(g_win); n++;
            if (getenv("POP_QUIT_AFTER") && t > atof(getenv("POP_QUIT_AFTER"))) break;
        }
        pop_log("video test: %ld frames in %.1f s", n, pop_now() - v0);
        _exit(0);
    }

    // ---- loader
    so_set_library_path(libdir);
    so_add_shims(log_shims);
    so_add_shims(path_shims);
    if (getenv("POP_MUTEX_DEBUG")) so_add_shims(mutex_shims);
    so_add_shims(bionic_compat_table());
    so_register_fake_lib("liblog.so", log_shims);
    so_map_library("libGLESv1_CM.so", getenv("POP_GLES1") ? getenv("POP_GLES1") : "libGLESv1_CM.so.1");
    so_map_library("libz.so", "libz.so.1");
    so_map_library("libstdc++.so", NULL);
    static char p[PATH_MAX];
    const char *libs[] = { "libcocos2d.so", "libcocosdenshion.so", "libgame_logic.so" };
    so_module **mods[] = { &m_cocos, &m_denshion, &m_game };
    for (int i = 0; i < 3; i++) {
        snprintf(p, sizeof p, "%s/%s", libdir, libs[i]);
        // libcocos2d and libgame_logic each carry gnustl; strings cross between them, so both must see the
        // same empty-string representation (POP_SHARE_EMPTY=0 keeps them apart, as the libraries are)
        // libgame_logic also gets pophooks.c's stand-ins for some of its calls into libcocos2d
        static so_shim share[32];
        int k = 0;
        void *empty = m_cocos ? so_sym(m_cocos, "_ZNSs4_Rep20_S_empty_rep_storageE") : NULL;
        if (i == 2 && empty && !(getenv("POP_SHARE_EMPTY") && !atoi(getenv("POP_SHARE_EMPTY")))) {
            share[k].name = "_ZNSs4_Rep20_S_empty_rep_storageE"; share[k++].fn = empty;
        }
        if (i == 2 && !getenv("POP_NO_HOOKS"))
            for (const so_shim *s = game_shims; s->name && k < 31; s++) share[k++] = *s;
        share[k].name = NULL; share[k].fn = NULL;
        *mods[i] = so_load(p, k ? share : NULL);
        if (!*mods[i]) { pop_log("so_load %s: %s", p, so_error()); return 1; }
        pop_log("loaded %s at %p (%d unresolved)", libs[i], (void *)so_base(*mods[i]), so_unresolved_count(*mods[i]));
    }
    hooks_patch_cocos(so_base(m_cocos));
    hooks_patch_game(so_base(m_game));
    for (int i = 0; i < 3; i++) so_run_init(*mods[i]);

    // ---- Java side
    fj_init();
    java_setup();
    audio_init();
    input_init();
    JNIEnv *env = fj_env();
    for (int i = 0; i < 2; i++) {
        jint (*onload)(JavaVM *, void *) = (jint (*)(JavaVM *, void *))so_sym(*mods[i], "JNI_OnLoad");
        if (onload) pop_log("%s JNI_OnLoad -> 0x%x", libs[i], onload(fj_vm(), NULL));
    }

    // Cocos2dxActivity.onCreate / setPackageName, in the game's order
    const char *pkg = "org.ubisoft.premium.POPClassic";
    jclass act = fj_class_find("org/cocos2dx/lib/Cocos2dxActivity");
    jclass ren = fj_class_find("org/cocos2dx/lib/Cocos2dxRenderer");
    jvalue a[4];
    static char obbpkg[PATH_MAX]; snprintf(obbpkg, sizeof obbpkg, "%s", obb);
    a[0] = fj_l(fj_string(obbpkg)); a[1] = fj_l(fj_string(apk)); a[2] = fj_l(fj_string(getenv("POP_DEVICE") ? getenv("POP_DEVICE") : "R800i"));
    fj_invoke_native(pop_native("Java_org_cocos2dx_lib_Cocos2dxActivity_nativeSetPaths"), env, act, "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)V", a);
    a[0] = fj_l(fj_string(pkg));
    fj_invoke_native(pop_native("Java_org_cocos2dx_lib_Cocos2dxActivity_nativeSetPackageName"), env, act, "(Ljava/lang/String;)V", a);
    a[0] = fj_z(getenv("POP_GOOGLE") ? atoi(getenv("POP_GOOGLE")) : 1);
    fj_invoke_native(pop_native("Java_org_cocos2dx_lib_Cocos2dxActivity_nativeSetIsGoogleLauncherBuild"), env, act, "(Z)V", a);
    a[0] = fj_i(4);
    fj_invoke_native(pop_native("Java_org_cocos2dx_lib_Cocos2dxActivity_nativeSetNumOfCPUCores"), env, act, "(I)V", a);
    a[0] = fj_f(getenv("POP_DENSITY") ? atof(getenv("POP_DENSITY")) : 1.0f);
    fj_invoke_native(pop_native("Java_org_cocos2dx_lib_Cocos2dxActivity_nativeSetDensityScaleValue"), env, act, "(F)V", a);
    a[0] = fj_f(getenv("POP_PPI") ? atof(getenv("POP_PPI")) : 228.0f);   // 3.5" 640x480
    fj_invoke_native(pop_native("Java_org_cocos2dx_lib_Cocos2dxActivity_nativeSetDevicePixelsPerInch"), env, act, "(F)V", a);
    // Build.DEVICE "R800i" (Sony Xperia Play) turns on the game's pad mode (libcocos2d nativeSetPaths -> director +0xad);
    // SetControlInVisible = the pad slid out: the level hides its touch buttons and takes the keys
    if (!getenv("POP_TOUCH_UI"))
        fj_invoke_native(pop_native("Java_org_cocos2dx_lib_Cocos2dxActivity_SetControlInVisible"), env, act, "()V", a);

    // the surface (Cocos2dxRenderer.onSurfaceCreated)
    int gw = g_win_w, gh = g_win_h;
    if (getenv("POP_W")) gw = atoi(getenv("POP_W"));
    if (getenv("POP_H")) gh = atoi(getenv("POP_H"));
    glViewport(0, 0, g_win_w, g_win_h);
    a[0] = fj_i(gw); a[1] = fj_i(gh);
    pop_log("nativeInit(%d, %d)", gw, gh);
    fj_invoke_native(pop_native("Java_org_cocos2dx_lib_Cocos2dxRenderer_nativeInit"), env, ren, "(II)V", a);

    // ---- frame loop
    if (getenv("POP_SHOTS")) {
        char *s = strdup(getenv("POP_SHOTS"));
        for (char *t = strtok(s, ","); t && nshots < 32; t = strtok(NULL, ",")) shots[nshots++] = atof(t);
    }
    double quit_after = getenv("POP_QUIT_AFTER") ? atof(getenv("POP_QUIT_AFTER")) : 0;
    int fps_log = getenv("POP_FPS_LOG") ? atoi(getenv("POP_FPS_LOG")) : 1;
    void (*render)(JNIEnv *, jclass) = pop_native("Java_org_cocos2dx_lib_Cocos2dxRenderer_nativeRender");
    double t0 = pop_now(), last = t0, fps_t = t0; long frames = 0, fps_n = 0;
    while (input_poll()) {
        double now = pop_now();
        if (quit_after > 0 && now - t0 > quit_after) { while (shot_i < nshots) take_shot(++shot_i); break; }
        g_frame_start = now;
        if (!java_video_tick()) {
            fj_push_frame();
            render(env, ren);
            fj_pop_frame();
        }
        input_draw_cursor();
        if (shot_i < nshots && now - t0 >= shots[shot_i]) take_shot(++shot_i);
        static int achv_done;   // tests: POP_TEST_ACHV=<s>:<id> unlocks an achievement (the test folder's save)
        if (!achv_done && getenv("POP_TEST_ACHV") && now - t0 >= atof(getenv("POP_TEST_ACHV"))) {
            achv_done = 1;
            const char *c = strchr(getenv("POP_TEST_ACHV"), ':');
            void *(*am)(void) = pop_native("_ZN18AchievementManager24sharedAchievementManagerEv");
            void (*un)(void *, int, int) = pop_native("_ZN18AchievementManager17UnLockAchievementEib");
            if (am && un && c) { pop_log("test: unlock achievement %d", atoi(c + 1)); un(am(), atoi(c + 1), 1); }
        }
        SDL_GL_SwapWindow(g_win);
        audio_frame_presented(pop_now() - now);
        frames++; fps_n++;
        if (fps_log && now - fps_t >= 5) {
            pop_log("fps %.1f (t=%.0f s)", fps_n / (now - fps_t), now - t0);
            fps_t = now; fps_n = 0;
        }
        // the game's own pace (setAnimationInterval), on top of vsync
        double next = last + g_anim_interval - 0.002;
        now = pop_now();
        if (getenv("POP_NOVSYNC") && now < next) usleep((useconds_t)((next - now) * 1e6));
        last = pop_now();
    }
    pop_log("quit after %ld frames", frames);
    if (getenv("FJ_DUMP")) fj_dump(stderr);
    alarm(3);   // SDL_Quit can hang on some drivers: never keep the process
    SDL_Quit();
    fflush(stderr);
    _exit(0);
}

// ---- the host's own GL calls (gles1.h)
#define GLDEF(r, n, a) PFN_##n p_##n;
GLFN(GLDEF)
int gl_load(void)
{
    int bad = 0;
#define GLGET(r, n, a) if (!(p_##n = (PFN_##n)SDL_GL_GetProcAddress(#n))) { pop_log("GL: no %s", #n); bad++; }
    GLFN(GLGET)
    return bad;
}

void *pop_cocos_sym(const char *sym) { return m_cocos ? so_sym(m_cocos, sym) : NULL; }
