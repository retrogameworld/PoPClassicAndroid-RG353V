// popinput.c - the pad as the Xperia Play keys the game reads (Cocos2dxRenderer.nativeKeyDown/Up with Android
// key codes), a touch cursor on the right stick for anything only touch reaches, Select+Start to quit, and
// scripted input for the test rig.
//
// POP_KEYMAP="a=23,b=4,y=99,x=100,lb=102,rb=103,start=82,back=4" overrides the default (SDL's names; buttons
// by PortMaster's labels on this pad: a = right, b = bottom, x = top, y = left). Android codes the game knows: 4 BACK, 19-22 D-pad
// up/down/left/right, 23 DPAD_CENTER, 82 MENU, 99 BUTTON_X, 100 BUTTON_Y, 102 L1, 103 R1.
// POP_SCRIPT="t:button[:hold];t:touch:x:y;..." (seconds since start; buttons as in POP_KEYMAP plus up/down/
// left/right) drives the game without a pad.
#define _GNU_SOURCE
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL2/SDL.h>
#include "gles1.h"
#include "../pmu/jni/fakejni.h"
#include "pophost.h"

static int keymap[SDL_CONTROLLER_BUTTON_MAX];
static SDL_GameController *pad;
static int held[SDL_CONTROLLER_BUTTON_MAX];
static float cx, cy; static double cursor_seen; static int touching;
static double t0;
typedef struct { double t, hold; int btn; int touch; float x, y; int state; } sev;
static sev script[512]; static int nscript;
static int axis_dir[4];   // left stick as D-pad: up down left right

static const struct { const char *n; int b; } names[] = {
    { "a", SDL_CONTROLLER_BUTTON_A }, { "b", SDL_CONTROLLER_BUTTON_B }, { "x", SDL_CONTROLLER_BUTTON_X },
    { "y", SDL_CONTROLLER_BUTTON_Y }, { "back", SDL_CONTROLLER_BUTTON_BACK }, { "start", SDL_CONTROLLER_BUTTON_START },
    { "lb", SDL_CONTROLLER_BUTTON_LEFTSHOULDER }, { "rb", SDL_CONTROLLER_BUTTON_RIGHTSHOULDER },
    { "up", SDL_CONTROLLER_BUTTON_DPAD_UP }, { "down", SDL_CONTROLLER_BUTTON_DPAD_DOWN },
    { "left", SDL_CONTROLLER_BUTTON_DPAD_LEFT }, { "right", SDL_CONTROLLER_BUTTON_DPAD_RIGHT },
    { "ls", SDL_CONTROLLER_BUTTON_LEFTSTICK }, { "rs", SDL_CONTROLLER_BUTTON_RIGHTSTICK },
};
static int btn_by_name(const char *n)
{
    for (size_t i = 0; i < sizeof names / sizeof *names; i++) if (!strcmp(names[i].n, n)) return names[i].b;
    return -1;
}

// Left/right in a level. ControlsLayer::keyRightClicked: the first press adds the walk event, a second press while
// it is held (Android's key repeat) runs. So a direction press sends two presses at once: the prince starts in his
// run (no walking start), unless the careful-walk button is held (A, or R1: the game's own
// modifier, Triangle / Xperia R): then one press, a step. While held, the direction repeats as on Android, and
// as on Android only the latest key pressed repeats: pressing Up while running stops the repeats, which had cut
// the climb short. POP_REPEAT_DELAY (s, default 0.4) / POP_REPEAT_RATE (s, default 0.05).
static struct { int held, repeating; double since, last; } rep[2];   // 21 left, 22 right
static int careful;   // the careful-walk modifier is held
static void key_send(int code, int down);
static void key(int code, int down)
{
    if (code <= 0) return;
    double now = pop_now();
    if (down) for (int i = 0; i < 2; i++) rep[i].repeating = 0;   // only the latest key repeats
    if (code == 21 || code == 22) {
        int i = code - 21;
        rep[i].held = down; rep[i].repeating = down; rep[i].since = rep[i].last = now;
        if (down && !careful && hooks_play_state() >= 1 && !getenv("POP_WALK_START")) key_send(code, 1);   // run at once; in a fight a full step (no baby steps)
    }
    key_send(code, down);
}
static void key_repeat(double now)
{
    static double delay = -1, rate;
    if (delay < 0) {
        delay = getenv("POP_REPEAT_DELAY") ? atof(getenv("POP_REPEAT_DELAY")) : 0.4;
        rate = getenv("POP_REPEAT_RATE") ? atof(getenv("POP_REPEAT_RATE")) : 0.05;
    }
    for (int i = 0; i < 2; i++)
        if (rep[i].held && rep[i].repeating && !careful && now - rep[i].since >= delay && now - rep[i].last >= rate) { rep[i].last = now; key_send(21 + i, 1); }
}

// What a button sends depends on where the player is:
//  menus (and the pause menu): A confirm (23), B back (4), Y 99, X 100 (POP_KEYMAP changes these)
//  a level, walking:  B jump (cross 23), A careful-walk modifier (triangle 100), Y pick up (square 99 = crouch,
//                     which picks up items), X up (19: grab a ledge, climb)
//  a level, fighting: Y attack (cross 23 = attack with the sword out), X parry (square 99 = block); A, B nothing
// D-pad, Start (pause), Select (back), L1, R1 the same everywhere. A button sends its release to the key it
// pressed, also when the place changed while it was held.
static int sent[SDL_CONTROLLER_BUTTON_MAX];
static int code_for(int b)
{
    int st = hooks_play_state();
    if (st == 0 || getenv("POP_FLAT_KEYS")) return keymap[b];
    switch (b) {
    case SDL_CONTROLLER_BUTTON_A: return st == 1 ? 100 : 0;
    case SDL_CONTROLLER_BUTTON_B: return st == 1 ? 23 : 0;
    case SDL_CONTROLLER_BUTTON_Y: return st == 2 ? 23 : 99;   // fighting: attack; walking: pick up (crouch)
    case SDL_CONTROLLER_BUTTON_X: return st == 2 ? 99 : 19;   // fighting: block; walking: Up (grab, climb)
    default: return keymap[b];
    }
}
static void key_send(int code, int down)
{
    if (code <= 0) return;
    JNIEnv *env = fj_env();
    jvalue a[1]; a[0] = fj_i(code);
    const char *sym = down ? "Java_org_cocos2dx_lib_Cocos2dxRenderer_nativeKeyDown" : "Java_org_cocos2dx_lib_Cocos2dxRenderer_nativeKeyUp";
    fj_invoke_native(pop_native(sym), env, fj_class_find("org/cocos2dx/lib/Cocos2dxRenderer"), "(I)Z", a);
    if (getenv("POP_INPUT_LOG")) pop_log("key %d %s", code, down ? "down" : "up");
}

static void touch(int phase, float x, float y)   // 0 begin, 1 move, 2 end
{
    JNIEnv *env = fj_env();
    jclass ren = fj_class_find("org/cocos2dx/lib/Cocos2dxRenderer");
    if (phase == 1) {
        jarray ids = fj_array_new("I", 1), xs = fj_array_new("F", 1), ys = fj_array_new("F", 1);
        ((jint *)fj_array_data(ids))[0] = 0; ((jfloat *)fj_array_data(xs))[0] = x; ((jfloat *)fj_array_data(ys))[0] = y;
        jvalue a[3]; a[0] = fj_l(ids); a[1] = fj_l(xs); a[2] = fj_l(ys);
        fj_invoke_native(pop_native("Java_org_cocos2dx_lib_Cocos2dxRenderer_nativeTouchesMove"), env, ren, "([I[F[F)V", a);
        return;
    }
    jvalue a[3]; a[0] = fj_i(0); a[1] = fj_f(x); a[2] = fj_f(y);
    fj_invoke_native(pop_native(phase == 0 ? "Java_org_cocos2dx_lib_Cocos2dxRenderer_nativeTouchesBegin"
                                           : "Java_org_cocos2dx_lib_Cocos2dxRenderer_nativeTouchesEnd"), env, ren, "(IFF)V", a);
    if (getenv("POP_INPUT_LOG")) pop_log("touch %s %.0f,%.0f", phase ? "end" : "begin", x, y);
}

void input_init(void)
{
    // PortMaster's retrogame_joypad mapping names the buttons by their Nintendo labels (SDL "a" = the right
    // button A, "b" = the bottom B, "x" = the top X, "y" = the left Y). A confirms, B goes
    // back: A = DPAD_CENTER 23 (the Xperia's cross), B = BACK 4 (its circle); left Y = BUTTON_X 99 (square),
    // top X = BUTTON_Y 100 (triangle)
    keymap[SDL_CONTROLLER_BUTTON_A] = 23;  keymap[SDL_CONTROLLER_BUTTON_B] = 4;
    keymap[SDL_CONTROLLER_BUTTON_Y] = 99;  keymap[SDL_CONTROLLER_BUTTON_X] = 100;
    keymap[SDL_CONTROLLER_BUTTON_LEFTSHOULDER] = 102; keymap[SDL_CONTROLLER_BUTTON_RIGHTSHOULDER] = 103;
    keymap[SDL_CONTROLLER_BUTTON_START] = 82; keymap[SDL_CONTROLLER_BUTTON_BACK] = 4;
    keymap[SDL_CONTROLLER_BUTTON_DPAD_UP] = 19; keymap[SDL_CONTROLLER_BUTTON_DPAD_DOWN] = 20;
    keymap[SDL_CONTROLLER_BUTTON_DPAD_LEFT] = 21; keymap[SDL_CONTROLLER_BUTTON_DPAD_RIGHT] = 22;
    if (getenv("POP_KEYMAP")) {
        char *s = strdup(getenv("POP_KEYMAP"));
        for (char *t = strtok(s, ","); t; t = strtok(NULL, ",")) {
            char *eq = strchr(t, '='); if (!eq) continue; *eq = 0;
            int b = btn_by_name(t); if (b >= 0) keymap[b] = atoi(eq + 1);
        }
        free(s);
    }
    if (getenv("SDL_GAMECONTROLLERCONFIG_FILE")) SDL_GameControllerAddMappingsFromFile(getenv("SDL_GAMECONTROLLERCONFIG_FILE"));
    for (int i = 0; i < SDL_NumJoysticks(); i++)
        if (SDL_IsGameController(i) && (pad = SDL_GameControllerOpen(i))) { pop_log("pad: %s", SDL_GameControllerName(pad)); break; }
    if (!pad) pop_log("no pad (%d joysticks)", SDL_NumJoysticks());
    cx = g_win_w / 2.f; cy = g_win_h / 2.f;
    t0 = pop_now();
    if (getenv("POP_SCRIPT")) {
        char *s = strdup(getenv("POP_SCRIPT"));
        for (char *t = strtok(s, ";"); t && nscript < 512; t = strtok(NULL, ";")) {
            sev *e = &script[nscript]; memset(e, 0, sizeof *e);
            char b[32] = ""; double hold = 0.12;
            if (sscanf(t, "%lf:touch:%f:%f", &e->t, &e->x, &e->y) == 3) { e->touch = 1; e->hold = 0.12; nscript++; continue; }
            int n = sscanf(t, "%lf:%31[a-z]:%lf", &e->t, b, &hold);
            if (n >= 2 && (e->btn = btn_by_name(b)) >= 0) { e->hold = hold; nscript++; }
        }
        free(s);
    }
}

static void button(int b, int down)
{
    if (b < 0 || held[b] == down) return;
    held[b] = down;
    if (g_video_playing) {   // a cut-scene: A / B / Start skip it, nothing reaches the game
        if (down && (b == SDL_CONTROLLER_BUTTON_A || b == SDL_CONTROLLER_BUTTON_B || b == SDL_CONTROLLER_BUTTON_START)) g_video_skip = 1;
        return;
    }
    if (b == SDL_CONTROLLER_BUTTON_LEFTSTICK || b == SDL_CONTROLLER_BUTTON_RIGHTSTICK) {   // stick clicks tap the cursor
        touch(down ? 0 : 2, cx * g_win_w / g_win_w, cy);
        cursor_seen = pop_now();
        return;
    }
    if (down) {
        sent[b] = code_for(b);
        // a jump out of a run: the Android game plays no jump sound there (only the landing); the 360 game does
        if (sent[b] == 23 && hooks_play_state() == 1 && (rep[0].held || rep[1].held) && !careful && !getenv("POP_NO_RUNJUMP_SFX"))
            audio_fx_play("Extra/Audio/SFX/Movement/jump.mp3", 0);
        if (sent[b] == 100 || sent[b] == 103) careful = 1;
        if (getenv("POP_INPUT_LOG")) pop_log("button %d -> %d (state %d)", b, sent[b], hooks_play_state());
        key(sent[b], 1);
    } else {
        if (sent[b] == 100 || sent[b] == 103) careful = 0;
        key(sent[b], 0);
        sent[b] = 0;
    }
}

int input_poll(void)
{
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        switch (ev.type) {
        case SDL_QUIT: return 0;
        case SDL_CONTROLLERDEVICEADDED:
            if (!pad) { pad = SDL_GameControllerOpen(ev.cdevice.which); if (pad) pop_log("pad: %s", SDL_GameControllerName(pad)); }
            break;
        case SDL_CONTROLLERBUTTONDOWN: case SDL_CONTROLLERBUTTONUP:
            button(ev.cbutton.button, ev.type == SDL_CONTROLLERBUTTONDOWN);
            if (held[SDL_CONTROLLER_BUTTON_BACK] && held[SDL_CONTROLLER_BUTTON_START]) return 0;
            break;
        case SDL_CONTROLLERAXISMOTION:
            if (ev.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT || ev.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT) {
                int down = ev.caxis.value > 16000;
                if (down != touching) { touching = down; touch(down ? 0 : 2, cx, cy); cursor_seen = pop_now(); }
            }
            break;
        }
    }
    double now = pop_now(), dt = 1 / 60.0;
    if (pad) {
        // right stick: the touch cursor
        float rx = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_RIGHTX) / 32768.f;
        float ry = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_RIGHTY) / 32768.f;
        if (fabsf(rx) > 0.2f || fabsf(ry) > 0.2f) {
            cx += rx * fabsf(rx) * 600 * dt; cy += ry * fabsf(ry) * 600 * dt;
            if (cx < 0) cx = 0; if (cy < 0) cy = 0; if (cx > g_win_w - 1) cx = g_win_w - 1; if (cy > g_win_h - 1) cy = g_win_h - 1;
            cursor_seen = now;
            if (touching) touch(1, cx, cy);
        }
        // left stick: the D-pad
        float lx = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTX) / 32768.f;
        float ly = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTY) / 32768.f;
        int want[4] = { ly < -0.5f, ly > 0.5f, lx < -0.5f, lx > 0.5f };
        int codes[4] = { 19, 20, 21, 22 };
        for (int i = 0; i < 4; i++) if (want[i] != axis_dir[i]) { axis_dir[i] = want[i]; key(codes[i], want[i]); }
    }
    key_repeat(now);
    // scripted input
    double t = now - t0;
    for (int i = 0; i < nscript; i++) {
        sev *e = &script[i];
        if (e->state == 0 && t >= e->t) {
            e->state = 1;
            if (e->touch) touch(0, e->x, e->y); else button(e->btn, 1);
        } else if (e->state == 1 && t >= e->t + e->hold) {
            e->state = 2;
            if (e->touch) touch(2, e->x, e->y); else button(e->btn, 0);
        }
    }
    return 1;
}

// a small white arrow at the cursor while it is in use (3 s after the last move or tap)
void input_draw_cursor(void)
{
    if (!cursor_seen || pop_now() - cursor_seen > 3) return;
    GLint ab = 0; glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &ab);
    GLboolean tex = glIsEnabled(GL_TEXTURE_2D), carr = glIsEnabled(GL_COLOR_ARRAY), tarr = glIsEnabled(GL_TEXTURE_COORD_ARRAY);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glDisable(GL_TEXTURE_2D); glDisableClientState(GL_COLOR_ARRAY); glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrthof(0, g_win_w, g_win_h, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    GLfloat o[] = { cx, cy, cx, cy + 20, cx + 14, cy + 14 }, in[] = { cx + 2, cy + 5, cx + 2, cy + 15, cx + 10, cy + 12 };
    glVertexPointer(2, GL_FLOAT, 0, o); glColor4f(0, 0, 0, 1); glDrawArrays(GL_TRIANGLES, 0, 3);
    glVertexPointer(2, GL_FLOAT, 0, in); glColor4f(1, 1, 1, 1); glDrawArrays(GL_TRIANGLES, 0, 3);
    glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW);
    if (tex) glEnable(GL_TEXTURE_2D);
    if (carr) glEnableClientState(GL_COLOR_ARRAY);
    if (tarr) glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glBindBuffer(GL_ARRAY_BUFFER, ab);
}
