// pophooks.c - changes to the game for the RG353V, made by catching calls libgame_logic makes into libcocos2d
// (per-module shims, so libcocos2d's own calls are untouched):
//  - CCFileUtils::getFileData: appConfig.txt with the online parts off (Facebook, cross promotion/news, Papaya
//    leaderboards, Flurry, mail, app rater: the main menu's Facebook and news icons and Extras' Leaderboards go);
//    English Localizable.loc: QUICKSTART -> START GAME
//  - CCMenuItemImage::itemFromFramesImage: the main menu's exit "X" is made but hidden and disabled
//  - CCSprite::spriteWithFile: the publisher logo's artwork sits off-centre in its 640x480 picture (x 88-516,
//    y 24-439): its anchor moves so the artwork is centred on the screen
//  - CCKeypadDispatcher::addDelegate/removeDelegate: which keypad delegate is on top, so popinput.c knows when a
//    level is being played (ControlsLayer) and whether a fight is on (its byte at +0x1c9)
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../pmu/loader/so_loader.h"
#include "pophost.h"
static void achv_learn(const unsigned char *d, unsigned long n);

static void *real(const char *sym) { void *p = pop_cocos_sym(sym); if (!p) pop_log("hooks: no %s", sym); return p; }

// ---- files ----------------------------------------------------------------------------------------------
static unsigned char *replace_all(unsigned char *buf, unsigned long *size, const char *from, const char *to)
{
    size_t fl = strlen(from), tl = strlen(to);
    unsigned long n = *size;
    for (unsigned long i = 0; i + fl <= n; i++) {
        if (memcmp(buf + i, from, fl)) continue;
        unsigned char *nb = malloc(n - fl + tl + 1);
        memcpy(nb, buf, i); memcpy(nb + i, to, tl); memcpy(nb + i + tl, buf + i + fl, n - i - fl);
        free(buf); buf = nb; n = n - fl + tl; nb[n] = 0;
        i += tl - 1;
    }
    *size = n;
    return buf;
}
static unsigned char *config_off(unsigned char *buf, unsigned long *size, const char *key)
{
    // <key>K</key>\r\n<string>YES</string> -> NO (the file has CRLF or LF)
    char from[128], to[128];
    const char *nl[] = { "\r\n", "\n" };
    for (int i = 0; i < 2; i++) {
        snprintf(from, sizeof from, "<key>%s</key>%s<string>YES</string>", key, nl[i]);
        snprintf(to, sizeof to, "<key>%s</key>%s<string>NO</string>", key, nl[i]);
        buf = replace_all(buf, size, from, to);
    }
    return buf;
}
// Localizable.loc entry KEY's text -> val (the game's touch wording -> the RG353V's buttons; no '#': the game
// would put a touch-button picture there)
static unsigned char *loc_set(unsigned char *buf, unsigned long *size, const char *key, const char *val)
{
    char k[96]; snprintf(k, sizeof k, "<key>%s</key>", key);
    char *p = memmem(buf, *size, k, strlen(k));
    if (!p) return buf;
    char *s = memmem(p, *size - (p - (char *)buf), "<string>", 8);
    if (!s) return buf;
    s += 8;
    char *e = memmem(s, *size - (s - (char *)buf), "</string>", 9);
    if (!e) return buf;
    size_t pre = s - (char *)buf, old = e - s, vl = strlen(val);
    unsigned char *nb = malloc(*size - old + vl + 1);
    memcpy(nb, buf, pre); memcpy(nb + pre, val, vl); memcpy(nb + pre + vl, e, *size - pre - old);
    *size = *size - old + vl; nb[*size] = 0;
    free(buf);
    return nb;
}
static const char *const prompts[][2] = {
    { "MENU_MAIN_QUICK", "START GAME" },
    { "TUTORIAL_1", "Use the D-pad to move." },
    { "TUTORIAL_2", "Hold A while moving to walk carefully." },
    { "TUTORIAL_01_MOVE", "Press LEFT or RIGHT to run that way. Hold A to walk." },
    { "TUTORIAL_02_CROUCH", "Press DOWN to crouch." },
    { "TUTORIAL_03_DOWN", "Hold DOWN to climb down a floor." },
    { "TUTORIAL_04_JUMP", "Press B to jump. Press X or UP to grab a ledge." },
    { "TUTORIAL_05_CLIMB", "Hold X or UP to climb the ledge." },
    { "TUTORIAL_06_FALL", "If you fall, press the other way to catch the ledge." },
    { "TUTORIAL_07_GRAB", "Press Y or DOWN to pick things up." },
    { "TUTORIAL_12_ATTACK", "Press Y to swing the sword." },
    { "TUTORIAL_13_DEFEND", "Hold X to defend." },
    { "TUTORIAL_14_PARRY", "Press X to block an attack." },
    { "TRIGGER_EXIT_LVL", "PRESS B TO JUMP TO THE EXIT" },
    { "STANDBY_SCREEN", "PRESS A TO CONTINUE" },
    { "MENU_REVIVE", "REVIVE" },          // reviving is free (GetPrinceLivesLeft patched)
    { "MENU_REVIVE_B", "REVIVE" },
    { "LIVES_INFO", "Revive the Prince" },
    { "TIPS_1", "Press X to block, then quickly press Y\\nto strike back." },
    { "TIPS_3", "Press X to block an enemy's counter-attack." },
    { "TIPS_5", "Press X or UP to grab a ledge. Hold it to climb." },
    { "TIPS_6", "Hanging from a ledge, \\npress X or UP to climb up." },
    { "TIPS_7", "Press B while running for a long jump." },
    { "TIPS_13", "Press DOWN while running to dive." },
    { "TIPS_16", "Press the D-pad backwards while jumping \\nfor a back flip." },
    { "TIPS_19", "Press B while walking to jump forward." },
};

static unsigned char *h_getFileData(const char *path, const char *mode, unsigned long *size)
{
    static unsigned char *(*f)(const char *, const char *, unsigned long *);
    if (!f) f = real("_ZN7cocos2d11CCFileUtils11getFileDataEPKcS2_Pm");
    unsigned char *d = f(path, mode, size);
    if (!d || !size || getenv("POP_NO_EDITS")) return d;
    // the game frees these with delete[] (its operator delete is free()): a malloc'd copy is fine
    if (strstr(path, "appConfig.txt")) {
        unsigned char *c = malloc(*size + 1); memcpy(c, d, *size); c[*size] = 0; free(d); d = c;
        const char *off[] = { "ENABLE_FACEBOOK", "ENABLE_CROSSPROMOTION", "ENABLE_PAPAYA", "ENABLE_FLURRY",
                              "ENABLE_MAIL", "ENABLE_APPRATER", "ENABLE_GETMOREGAMES" };
        for (size_t i = 0; i < sizeof off / sizeof *off; i++) d = config_off(d, size, off[i]);
        pop_log("hooks: %s: online features off", path);
    } else if (strstr(path, "Localizable.loc") && strstr(path, "English")) {
        unsigned char *c = malloc(*size + 1); memcpy(c, d, *size); c[*size] = 0; free(d); d = c;
        for (size_t i = 0; i < sizeof prompts / sizeof *prompts; i++) d = loc_set(d, size, prompts[i][0], prompts[i][1]);
        achv_learn(d, *size);
        pop_log("hooks: %s: %d texts changed (buttons instead of taps)", path, (int)(sizeof prompts / sizeof *prompts));
    }
    return d;
}

// ---- the main menu's exit button ------------------------------------------------------------------------
// SEL_MenuHandler is a pointer to member (function, this adjustment): two words, here on the stack
static void *h_itemFromFramesImage(const char *n, const char *s, const char *dis, void *target, uintptr_t sel, intptr_t adj)
{
    static void *(*f)(const char *, const char *, const char *, void *, uintptr_t, intptr_t);
    static void (*vis)(void *, int), (*en)(void *, int);
    static uintptr_t exit_sel;
    if (!f) {
        f = real("_ZN7cocos2d15CCMenuItemImage19itemFromFramesImageEPKcS2_S2_PNS_16SelectorProtocolEMS3_FvPNS_8CCObjectEE");
        vis = real("_ZN7cocos2d6CCNode12setIsVisibleEb");
        en = real("_ZN7cocos2d10CCMenuItem12setIsEnabledEb");
        exit_sel = (uintptr_t)pop_native("_ZN13MainMenuLayer14exitBtnPressedEPN7cocos2d8CCObjectE");
    }
    void *item = f(n, s, dis, target, sel, adj);
    // things to buy (remove everything you have to buy): the game-over BUY button, "earn a life",
    // the lives counter that opens the lives shop
    if (item && n && !getenv("POP_NO_EDITS") && (!strcmp(n, "buy") || !strcmp(n, "earn_life") || !strcmp(n, "life_count_button"))) {
        vis(item, 0); en(item, 0);
        pop_log("hooks: shop button '%s' hidden", n);
        return item;
    }
    if (item && exit_sel && (sel & ~1u) == (exit_sel & ~1u) && !getenv("POP_NO_EDITS")) {
        vis(item, 0); en(item, 0);
        pop_log("hooks: main menu exit button hidden");
        audio_loading(0);   // the main menu is up: no loading screen any more
    }
    return item;
}

// ---- the publisher logo ---------------------------------------------------------------------------------
typedef struct { float x, y; } ccpoint;
typedef struct { float x, y, w, h; } ccrect_t;
static void *h_spriteWithFile(const char *file)
{
    static void *(*f)(const char *);
    static void (*anchor)(void *, const ccpoint *);
    if (!f) { f = real("_ZN7cocos2d8CCSprite14spriteWithFileEPKc"); anchor = real("_ZN7cocos2d6CCNode14setAnchorPointERKNS_7CCPointE"); }
    // the "tap to continue" picture (after the intro text, between levels): a text label with the button instead
    void *sp = f(file);
    // the "tap to continue" picture: hidden (the big PRESS A label that replaced it went too)
    if (sp && file && strstr(file, "tap_to_continue.png") && !getenv("POP_NO_EDITS")) {
        void (*vis)(void *, int) = real("_ZN7cocos2d6CCNode12setIsVisibleEb");
        if (vis) { vis(sp, 0); pop_log("hooks: tap-to-continue picture hidden"); }
        return sp;
    }
    if (sp && file && strstr(file, "Logo/logo.png") && anchor && !getenv("POP_NO_EDITS")) {
        // logo.png (640x480): the emblem + wordmark (rows 24-329) centre at x 332.5, the three copyright lines
        // (rows 395-407, 412-424, 429-438) at x 299, 311.5, 311 (each off by its own amount). The sprite keeps
        // rows 0-349 with the emblem's centre at the screen's (its top edge where it was); each text line becomes
        // a child sprite from the same texture, centred on its own. The wordmark's reflection (below row 330) is left out.
        typedef struct { float x, y, w, h; } ccrect;
        void *(*tex)(void *) = real("_ZN7cocos2d8CCSprite10getTextureEv");
        void (*setrect)(void *, const ccrect *) = real("_ZN7cocos2d8CCSprite14setTextureRectERKNS_6CCRectE");
        void *(*withtex)(void *, const ccrect *) = real("_ZN7cocos2d8CCSprite17spriteWithTextureEPNS_11CCTexture2DERKNS_6CCRectE");
        void (*addchild)(void *, void *) = real("_ZN7cocos2d8CCSprite8addChildEPNS_6CCNodeE");
        void (*setpos)(void *, const ccpoint *) = real("_ZN7cocos2d8CCSprite11setPositionERKNS_7CCPointE");
        void (*setanchor)(void *, const ccpoint *) = real("_ZN7cocos2d8CCSprite14setAnchorPointERKNS_7CCPointE");
        void *t = tex ? tex(sp) : NULL;
        if (t && setrect && withtex && addchild && setpos && setanchor) {
            const float TOP = 332;   // just below the wordmark (rows 289-329): its faint reflection is left out
            ccrect top = { 0, 0, 640, TOP };
            setrect(sp, &top);
            ccpoint a = { 332.5f / 640.0f, 1.0f - 240.0f / TOP };   // emblem centred; top edge 240 above the middle
            setanchor(sp, &a);
            static const struct { float r0, r1, cx; } lines[] = { { 393, 409, 299 }, { 410, 426, 311.5f }, { 427, 440, 311 } };
            for (int i = 0; i < 3; i++) {
                ccrect r = { 0, lines[i].r0, 640, lines[i].r1 - lines[i].r0 };
                void *c = withtex(t, &r);
                if (!c) continue;
                ccpoint ca = { lines[i].cx / 640.0f, 0.5f };
                ccpoint cp = { 332.5f, TOP - (lines[i].r0 + lines[i].r1) / 2 };   // parent-local (y up)
                setanchor(c, &ca); setpos(c, &cp);
                addchild(sp, c);
            }
            pop_log("hooks: logo re-centred: emblem and each text line (%s)", file);
        }
    }
    return sp;
}

// ---- keypad delegates: is a level being played? is a fight on? -------------------------------------------
#define MAXD 32
static void *delegates[MAXD]; static int ndel;
static uintptr_t controls_thunk;   // non-virtual thunk ControlsLayer::keyXClicked (delegate subobject at +260)
static int is_controls(void *dlg)
{
    if (!controls_thunk) controls_thunk = (uintptr_t)pop_native("_ZThn260_N13ControlsLayer11keyXClickedEv");
    uintptr_t *vt = *(uintptr_t **)dlg;
    for (int i = 0; i < 48; i++) if ((vt[i] & ~1u) == (controls_thunk & ~1u)) return 1;
    return 0;
}
static void h_addDelegate(void *disp, void *dlg)
{
    static void (*f)(void *, void *);
    if (!f) f = real("_ZN7cocos2d18CCKeypadDispatcher11addDelegateEPNS_16CCKeypadDelegateE");
    f(disp, dlg);
    for (int i = 0; i < ndel; i++) if (delegates[i] == dlg) { memmove(delegates + i, delegates + i + 1, (ndel - i - 1) * sizeof *delegates); ndel--; break; }
    if (ndel < MAXD) delegates[ndel++] = dlg;
    if (getenv("POP_INPUT_LOG")) pop_log("keypad delegate + %p%s (%d)", dlg, is_controls(dlg) ? " ControlsLayer" : "", ndel);
}
static void h_removeDelegate(void *disp, void *dlg)
{
    static void (*f)(void *, void *);
    if (!f) f = real("_ZN7cocos2d18CCKeypadDispatcher14removeDelegateEPNS_16CCKeypadDelegateE");
    f(disp, dlg);
    for (int i = 0; i < ndel; i++) if (delegates[i] == dlg) { memmove(delegates + i, delegates + i + 1, (ndel - i - 1) * sizeof *delegates); ndel--; break; }
    if (getenv("POP_INPUT_LOG")) pop_log("keypad delegate - %p (%d)", dlg, ndel);
}
// 0: menus; 1: a level, walking; 2: a level, fighting (the sword out)
// The level's ControlsLayer registers through CCLayer::setIsKeypadEnabled inside libcocos2d (not caught above), so
// the dispatcher's own list is read: CCKeypadDispatcher +0x10 = its CCMutableArray of handlers (a std::vector at
// +0x10 begin / +0x14 end), CCKeypadHandler +0x10 = the delegate. The topmost handler decides.
int hooks_play_state(void)
{
    static void *(*shared)(void);
    if (!shared) shared = real("_ZN7cocos2d18CCKeypadDispatcher16sharedDispatcherEv");
    unsigned char *disp = shared ? shared() : NULL;
    if (!disp) return 0;
    unsigned char *arr = *(unsigned char **)(disp + 0x10);
    if (!arr) return 0;
    void **b = *(void ***)(arr + 0x10), **e = *(void ***)(arr + 0x14);
    if (!b || e <= b) return 0;
    void *top = *(void **)((unsigned char *)e[-1] + 0x10);
    if (!top || !is_controls(top)) return 0;
    unsigned char *layer = (unsigned char *)top - 260;
    return layer[0x1c9] ? 2 : 1;
}


// ---- smoother animation: RIFE in-between frames (tools/anim/make_mid.py) slotted into the game's animations ----
// When the game loads a sprite sheet (CCSpriteFrameCache::addSpriteFramesWithFile "…Animations/<x>.plist"), the
// port's anim/<x>.mid (pages of RGBA4444 + frame list) becomes textures + frames named "<frame>_m" in cocos2d's
// frame cache. spriteFrameByName is watched to know each frame's name; when the game makes an animation from
// frames that all have in-betweens (CCAnimation::animationWithFrames), its list becomes
// f0 m0 f1 m1 ... f(n-1) f(n-1) at half the delay: every original frame keeps its start time, the length stays.
// POP_SMOOTH=0 turns it off.
#include <zlib.h>
#define FMAP 16384
static struct { void *frame; char *name; } fmap[FMAP];
static unsigned fslot(void *p) { return (unsigned)(((uintptr_t)p >> 3) * 2654435761u) % FMAP; }
static void fmap_set(void *p, const char *name)
{
    unsigned s = fslot(p);
    for (unsigned i = 0; i < FMAP; i++, s = (s + 1) % FMAP)
        if (!fmap[s].frame || fmap[s].frame == p) {
            if (fmap[s].name && !strcmp(fmap[s].name, name)) return;
            free(fmap[s].name); fmap[s].frame = p; fmap[s].name = strdup(name); return;
        }
}
static const char *fmap_get(void *p)
{
    unsigned s = fslot(p);
    for (unsigned i = 0; i < FMAP; i++, s = (s + 1) % FMAP) {
        if (!fmap[s].frame) return NULL;
        if (fmap[s].frame == p) return fmap[s].name;
    }
    return NULL;
}
// names with an in-between loaded (so the cache is only asked for those)
#define NSET 32768
static char *mids[NSET];
static unsigned nhash(const char *s) { unsigned h = 2166136261u; while (*s) h = (h ^ (unsigned char)*s++) * 16777619u; return h; }
static void mids_add(const char *n) { unsigned s = nhash(n) % NSET; while (mids[s]) { if (!strcmp(mids[s], n)) return; s = (s + 1) % NSET; } mids[s] = strdup(n); }
static int mids_has(const char *n) { unsigned s = nhash(n) % NSET; while (mids[s]) { if (!strcmp(mids[s], n)) return 1; s = (s + 1) % NSET; } return 0; }

static int smooth_on(void) { static int on = -1; if (on < 0) on = !(getenv("POP_SMOOTH") && !atoi(getenv("POP_SMOOTH"))); return on; }

typedef struct { float w, h; } ccsize;
static void load_mid(const char *plist)
{
    const char *a = strstr(plist, "Animations/");
    // the prince (and his sword) did not move fluidly and flickered with in-betweens: his stay
    // as the game draws them (POP_SMOOTH_PRINCE=1 tries them again)
    if (a && strstr(a, "Animations/prince/") && !getenv("POP_SMOOTH_PRINCE")) return;
    if (!a) return;
    char path[1024];
    snprintf(path, sizeof path, "%s/anim/%s", g_base_dir, a);
    char *dot = strrchr(path, '.'); if (!dot) return; strcpy(dot, ".mid");
    FILE *f = fopen(path, "rb");
    if (!f) return;
    static void *(*cnew)(unsigned); static void (*tctor)(void *);
    static int (*tinit)(void *, const void *, int, unsigned, unsigned, const ccsize *);
    static void *(*frame)(void *, const ccrect_t *, int, const ccpoint *, const ccsize *);
    static void *(*cache)(void); static void (*addf)(void *, void *, const char *); static void (*rel)(void *);
    static void *(*byname)(void *, const char *);
    if (!cnew) {
        cnew = real("_Znwj"); tctor = real("_ZN7cocos2d11CCTexture2DC1Ev");
        tinit = real("_ZN7cocos2d11CCTexture2D12initWithDataEPKvNS_22CCTexture2DPixelFormatEjjRKNS_6CCSizeE");
        frame = real("_ZN7cocos2d13CCSpriteFrame16frameWithTextureEPNS_11CCTexture2DERKNS_6CCRectEbRKNS_7CCPointERKNS_6CCSizeE");
        cache = real("_ZN7cocos2d18CCSpriteFrameCache22sharedSpriteFrameCacheEv");
        addf = real("_ZN7cocos2d18CCSpriteFrameCache14addSpriteFrameEPNS_13CCSpriteFrameEPKc");
        rel = real("_ZN7cocos2d8CCObject7releaseEv");
        byname = real("_ZN7cocos2d18CCSpriteFrameCache17spriteFrameByNameEPKc");
    }
    if (!cnew || !tctor || !tinit || !frame || !cache || !addf || !rel || !byname) { fclose(f); return; }
    uint32_t hdr[4];
    if (fread(hdr, 4, 4, f) != 4 || memcmp(hdr, "PMID", 4) || hdr[1] != 1) { fclose(f); return; }
    unsigned np = hdr[2], nf = hdr[3];
    void **tex = calloc(np, sizeof *tex);
    double t0 = pop_now();
    for (unsigned p = 0; p < np; p++) {
        uint32_t ph[3];
        if (fread(ph, 4, 3, f) != 3) break;
        unsigned char *z = malloc(ph[2]);
        if (fread(z, 1, ph[2], f) != ph[2]) { free(z); break; }
        uLongf ul = (uLongf)ph[0] * ph[1] * 2;
        unsigned char *px = malloc(ul);
        if (uncompress(px, &ul, z, ph[2]) == Z_OK) {
            void *t = cnew(512); memset(t, 0, 512); tctor(t);
            ccsize cs = { (float)ph[0], (float)ph[1] };
            if (tinit(t, px, 7 /* RGBA4444 */, ph[0], ph[1], &cs)) tex[p] = t; else rel(t);
        }
        free(px); free(z);
    }
    void *fc = cache();
    int added = 0;
    for (unsigned i = 0; i < nf; i++) {
        struct { char name[64]; uint32_t page, x, y, w, h; float ox, oy; uint32_t sw, sh; } e;
        if (fread(&e, sizeof e, 1, f) != 1) break;
        if (e.page >= np || !tex[e.page]) continue;
        ccrect_t r = { (float)e.x, (float)e.y, (float)e.w, (float)e.h };
        ccpoint o = { e.ox, e.oy }; ccsize s = { (float)e.sw, (float)e.sh };
        void *fr = frame(tex[e.page], &r, 0, &o, &s);
        if (fr) { addf(fc, fr, e.name); mids_add(e.name); added++; }
    }
    fclose(f);
    for (unsigned p = 0; p < np; p++) if (tex[p]) rel(tex[p]);   // the frames hold them now
    free(tex);
    pop_log("smooth: %s: %d in-betweens on %u page(s) (%.0f ms)", a, added, np, (pop_now() - t0) * 1000);
}

static void h_addSpriteFramesWithFile(void *cache, const char *plist)
{
    static void (*f)(void *, const char *);
    if (!f) f = real("_ZN7cocos2d18CCSpriteFrameCache23addSpriteFramesWithFileEPKc");
    f(cache, plist);
    if (!smooth_on() || !plist) return;
    // loaded already and still cached? (the game reloads sheets; the cache may have dropped unused frames)
    static char *done[256]; static int ndone;
    for (int i = 0; i < ndone; i++) if (!strcmp(done[i], plist)) return;
    load_mid(plist);
    if (ndone < 256) done[ndone++] = strdup(plist);
}
static void h_removeSpriteFramesFromFile(void *cache, const char *plist)
{
    static void (*f)(void *, const char *);
    if (!f) f = real("_ZN7cocos2d18CCSpriteFrameCache26removeSpriteFramesFromFileEPKc");
    f(cache, plist);
    // [the in-betweens stay in the cache until removeUnusedSpriteFrames; they are not reloaded twice]
}

static void *h_spriteFrameByName(void *cache, const char *name)
{
    static void *(*f)(void *, const char *);
    if (!f) f = real("_ZN7cocos2d18CCSpriteFrameCache17spriteFrameByNameEPKc");
    void *fr = f(cache, name);
    if (fr && name && smooth_on()) fmap_set(fr, name);
    return fr;
}

typedef void *(SO_ABI *animwf_fn)(void *, float);
static SO_ABI void *h_animationWithFrames(void *arr, float delay)
{
    static animwf_fn f; static void (*retain)(void *); static void *(*byname)(void *, const char *); static void *(*cache)(void);
    if (!f) {
        f = (animwf_fn)real("_ZN7cocos2d11CCAnimation19animationWithFramesEPNS_14CCMutableArrayIPNS_13CCSpriteFrameEEEf");
        retain = real("_ZN7cocos2d8CCObject6retainEv");
        byname = real("_ZN7cocos2d18CCSpriteFrameCache17spriteFrameByNameEPKc");
        cache = real("_ZN7cocos2d18CCSpriteFrameCache22sharedSpriteFrameCacheEv");
    }
    if (arr && smooth_on() && delay > 0) {
        void ***v = (void ***)((unsigned char *)arr + 0x10);   // std::vector: begin, end, end of storage
        void **b = v[0], **e = v[1];
        int n = (int)(e - b);
        if (n >= 2) {
            void **mid = calloc(n, sizeof *mid);
            int have = 0;
            for (int i = 0; i < n - 1; i++) {
                const char *nm = fmap_get(b[i]);
                if (!nm) continue;
                char mn[96]; snprintf(mn, sizeof mn, "%s_m", nm);
                if (mids_has(mn) && (mid[i] = byname(cache(), mn))) have++;
            }
            if (have) {
                void **nb = malloc(2 * n * sizeof *nb);   // freed with the array by the game's operator delete (free)
                int k = 0;
                for (int i = 0; i < n; i++) {
                    nb[k++] = b[i];
                    void *x = (i < n - 1 && mid[i]) ? mid[i] : b[i];   // no in-between: the frame held twice
                    retain(x); nb[k++] = x;
                }
                free(b);
                v[0] = nb; v[1] = nb + k; v[2] = nb + k;
                delay *= 0.5f;
                static int logged; if (logged++ < 40) { const char *nm = fmap_get(nb[0]); pop_log("smooth: animation %s: %d -> %d frames (%d in-betweens)", nm ? nm : "?", n, k, have); }
            }
            free(mid);
        }
    }
    return f(arr, delay);
}
// ---- achievement pop-up: says which one -----------------------------------------------------------------------
// The game's pop-up shows SCORE_ACHV_UNLOCKED ("ACHIEVEMENTS" "UNLOCKED" on two lines) and the icon only. The label is
// made through CCLabelTTF::labelWithString: that text gets the achievement's own description (POP_ACHV_NN_DESC of
// the English text file; the game names achievements by these) for SaveGame's last unlocked achievement.
static char *achv_desc[64];
static void achv_learn(const unsigned char *d, unsigned long n)
{
    for (int i = 1; i < 64; i++) {
        char k[64]; snprintf(k, sizeof k, "<key>POP_ACHV_%02d_DESC</key>", i);
        const char *p = memmem(d, n, k, strlen(k)); if (!p) continue;
        const char *s = memmem(p, n - (p - (const char *)d), "<string>", 8); if (!s) continue; s += 8;
        const char *e = memmem(s, n - (s - (const char *)d), "</string>", 9); if (!e) continue;
        free(achv_desc[i]); achv_desc[i] = strndup(s, e - s);
    }
}
static const char *achv_text(const char *t)
{
    if (!t || getenv("POP_NO_EDITS")) return t;
    // "ACHIEVEMENTS" + newline (or a literal \n) + "UNLOCKED", nothing else
    if (strncmp(t, "ACHIEVEMENTS", 12)) return t;
    const char *r = t + 12;
    if (*r == '\n') r++; else if (r[0] == '\\' && r[1] == 'n') r += 2; else return t;
    if (strcmp(r, "UNLOCKED")) return t;
    void *(*save)(void) = (void *(*)(void))pop_native("_ZN8SaveGame14sharedSaveGameEv");
    int (*last)(void *) = (int (*)(void *))pop_native("_ZN8SaveGame26GetLastUnlockedAchievementEv");
    if (!save || !last) return t;
    int id = last(save());
    const char *d = (id >= 0 && id + 1 < 64) ? achv_desc[id + 1] : NULL;
    if (!d) return t;
    static char buf[512];
    // the pop-up's banner is narrow: a smaller text (\x01 = 0.6x size in poptext.c), the description wrapped at ~25
    char wr[256]; int col = 0, j = 0;
    for (const char *p = d; *p && j < 250; p++) {
        if (*p == ' ' && col >= 14) { const char *q = strchr(p + 1, ' '); int next = q ? (int)(q - p - 1) : (int)strlen(p + 1); if (col + 1 + next > 23) { wr[j++] = '\n'; col = 0; continue; } }
        wr[j++] = *p; col++;
    }
    wr[j] = 0;
    snprintf(buf, sizeof buf, "\x01UNLOCKED:\n%s", wr);   // a longer first line ran under the icon
    pop_log("hooks: achievement pop-up: %d %s", id, d);
    return buf;
}
typedef void *(SO_ABI *lab5_fn)(const char *, const void *, int, const char *, float);
static SO_ABI void *h_label5(const char *t, const void *size, int align, const char *font, float fs)
{
    static lab5_fn f;
    if (!f) f = (lab5_fn)real("_ZN7cocos2d10CCLabelTTF15labelWithStringEPKcRKNS_6CCSizeENS_15CCTextAlignmentES2_f");
    return f(achv_text(t), size, align, font, fs);
}
typedef void *(SO_ABI *lab3_fn)(const char *, const char *, float);
static SO_ABI void *h_label3(const char *t, const char *font, float fs)
{
    static lab3_fn f;
    if (!f) f = (lab3_fn)real("_ZN7cocos2d10CCLabelTTF15labelWithStringEPKcS2_f");
    return f(achv_text(t), font, fs);
}

const so_shim game_shims[] = {
    { "_ZN7cocos2d10CCLabelTTF15labelWithStringEPKcRKNS_6CCSizeENS_15CCTextAlignmentES2_f", (void *)h_label5 },
    { "_ZN7cocos2d10CCLabelTTF15labelWithStringEPKcS2_f", (void *)h_label3 },
    { "_ZN7cocos2d11CCFileUtils11getFileDataEPKcS2_Pm", (void *)h_getFileData },
    { "_ZN7cocos2d15CCMenuItemImage19itemFromFramesImageEPKcS2_S2_PNS_16SelectorProtocolEMS3_FvPNS_8CCObjectEE", (void *)h_itemFromFramesImage },
    { "_ZN7cocos2d8CCSprite14spriteWithFileEPKc", (void *)h_spriteWithFile },
    { "_ZN7cocos2d18CCKeypadDispatcher11addDelegateEPNS_16CCKeypadDelegateE", (void *)h_addDelegate },
    { "_ZN7cocos2d18CCKeypadDispatcher14removeDelegateEPNS_16CCKeypadDelegateE", (void *)h_removeDelegate },
    { "_ZN7cocos2d18CCSpriteFrameCache23addSpriteFramesWithFileEPKc", (void *)h_addSpriteFramesWithFile },
    { "_ZN7cocos2d18CCSpriteFrameCache26removeSpriteFramesFromFileEPKc", (void *)h_removeSpriteFramesFromFile },
    { "_ZN7cocos2d18CCSpriteFrameCache17spriteFrameByNameEPKc", (void *)h_spriteFrameByName },
    { "_ZN7cocos2d11CCAnimation19animationWithFramesEPNS_14CCMutableArrayIPNS_13CCSpriteFrameEEEf", (void *)h_animationWithFrames },
    { NULL, NULL }
};

// ---- the online features' switches, answered "off" in the game's code ---------------------------------------
#include <sys/mman.h>
#include <unistd.h>
#include "popcfgsites.h"
void hooks_patch_game(uintptr_t base)
{
    if (getenv("POP_NO_EDITS")) return;
    long pg = sysconf(_SC_PAGESIZE);
    int done = 0, bad = 0;
    for (size_t i = 0; i < sizeof cfg_sites / sizeof *cfg_sites; i++) {
        unsigned char *p = (unsigned char *)(base + cfg_sites[i].off);
        uint32_t cur; memcpy(&cur, p, 4);
        if (cur != cfg_sites[i].orig) { bad++; continue; }
        uintptr_t a = (uintptr_t)p & ~(uintptr_t)(pg - 1);
        if (mprotect((void *)a, pg * 2, PROT_READ | PROT_WRITE | PROT_EXEC)) { bad++; continue; }
        static const unsigned char off[4] = { 0x00, 0x20, 0xc0, 0x46 };   // movs r0, #0 ; mov r8, r8
        memcpy(p, off, 4);
        mprotect((void *)a, pg * 2, PROT_READ | PROT_EXEC);
        __builtin___clear_cache((char *)p, (char *)p + 4);
        done++;
    }
    pop_log("hooks: %d online-feature checks switched off%s", done, bad ? " (some did not match: other libgame_logic?)" : "");
    // free revive: SaveGame::GetPrinceLivesLeft() always answers 9 lives (movs r0, #9; bx lr), so
    // REVIVE always works and nothing has to be bought
    if (!getenv("POP_LIVES_AS_GAME")) {
        unsigned char *p = (unsigned char *)(base + 0xba8f8);
        static const unsigned char orig[4] = { 0xc8, 0x23, 0x9b, 0x00 }, patch[4] = { 0x09, 0x20, 0x70, 0x47 };
        if (!memcmp(p, orig, 4)) {
            uintptr_t a = (uintptr_t)p & ~(uintptr_t)(pg - 1);
            if (!mprotect((void *)a, pg * 2, PROT_READ | PROT_WRITE | PROT_EXEC)) {
                memcpy(p, patch, 4);
                mprotect((void *)a, pg * 2, PROT_READ | PROT_EXEC);
                __builtin___clear_cache((char *)p, (char *)p + 4);
                pop_log("hooks: free revive (lives always 9)");
            }
        } else pop_log("hooks: GetPrinceLivesLeft did not match: lives left as the game has them");
    }
}

// ---- CCLabelTTF::setString through its vtable (the achievement pop-up re-uses one label: PopUps::SetString) -----
static void (*orig_setString)(void *, const char *), (*orig_setString_thunk)(void *, const char *);
static void w_setString(void *self, const char *s) { orig_setString(self, achv_text(s)); }
static void w_setString_thunk(void *self, const char *s) { orig_setString_thunk(self, achv_text(s)); }
void hooks_patch_cocos(uintptr_t base)
{
    if (getenv("POP_NO_EDITS")) return;
    // libcocos2d.so (md5 of the APK's): _ZTVN7cocos2d10CCLabelTTFE at 0x15d2c8 (0x1a0 bytes), setString 0x8b934,
    // its CCLabelProtocol thunk 0x8b920 (Thumb: bit 0 set in the table)
    uintptr_t *vt = (uintptr_t *)(base + 0x15d2c8);
    uintptr_t fn = base + 0x8b934, th = base + 0x8b920;
    long pg = sysconf(_SC_PAGESIZE);
    uintptr_t a = (uintptr_t)vt & ~(uintptr_t)(pg - 1);
    if (mprotect((void *)a, pg * 2, PROT_READ | PROT_WRITE)) return;
    int n = 0;
    for (int i = 0; i < 0x1a0 / 4; i++) {
        if ((vt[i] | 1) == (fn | 1)) { orig_setString = (void *)vt[i]; vt[i] = (uintptr_t)w_setString; n++; }
        else if ((vt[i] | 1) == (th | 1)) { orig_setString_thunk = (void *)vt[i]; vt[i] = (uintptr_t)w_setString_thunk; n++; }
    }
    mprotect((void *)a, pg * 2, PROT_READ);
    pop_log("hooks: CCLabelTTF::setString caught (%d vtable slots)", n);
}

// the loading screen's picture: kept (retained) to see when the game takes it off the screen (its count falls to ours)
static void *loading_sprite;
void audio_loading_sprite(void *sp)
{
    void (*retain)(void *) = real("_ZN7cocos2d8CCObject6retainEv");
    if (!retain || getenv("POP_SFX_NOW")) return;
    if (loading_sprite) return;
    retain(sp); loading_sprite = sp;
    audio_loading(1);
}
int hooks_loading_gone(void)
{
    if (!loading_sprite) return 1;
    unsigned (*count)(void *) = real("_ZN7cocos2d8CCObject11retainCountEv");
    void (*rel)(void *) = real("_ZN7cocos2d8CCObject7releaseEv");
    int (*running)(void *) = real("_ZN7cocos2d6CCNode12getIsRunningEv");
    int (*visible)(void *) = real("_ZN7cocos2d6CCNode12getIsVisibleEv");
    unsigned char (*opacity)(void *) = real("_ZN7cocos2d8CCSprite10getOpacityEv");
    void *(*parent)(void *) = real("_ZN7cocos2d6CCNode9getParentEv");
    int up = count && count(loading_sprite) > 1 && running && (running(loading_sprite) & 0xff)
             && visible && (visible(loading_sprite) & 0xff) && opacity && opacity(loading_sprite) > 8
             && parent && parent(loading_sprite);
    if (up) return 0;
    if (rel) rel(loading_sprite);
    loading_sprite = NULL;
    return 1;
}
