#define _GNU_SOURCE
#include <stdbool.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <dlfcn.h>
#include "so_util.h"
#include "jni.h"
#include "offsets.h"
#include "menu_nav.h"

static JNIEnv *je;
static jobject ja;
static so_module *module;
static uintptr_t core;
static void ABI_ATTR (*pointer)(JNIEnv *, jobject, int, int, int, float, float);
static void ABI_ATTR (*back)(JNIEnv *, jobject);
static unsigned char (*button)(void *, int);
static short (*axis)(void *, int);
static void (*show_cursor)(int, float, float);
static int down_id, move_id, up_id, held_l3, held_b, show_touch_buttons = 1;
static int verified_136, diag_logs, test_input;
static int test_setpiece_override = -1; /* -1 = normal (auto 1 in matches), 0/1 = test override */
static float cx = 320, cy = 240;
static float pad_anchor_x = 100.0f, pad_anchor_y = 377.0f, pad_travel = 48.0f;
static struct timespec last;

typedef struct { int down; float x, y; int down_bmode; } Contact;
static Contact contacts[10];

/* Test-only virtual gamepad injection (active only when FIFA14_TEST_INPUT=1). */
static int vpad_frames, vpad_active;
static unsigned vpad_mask;
static float vpad_sx, vpad_sy;
static int vnav_cmd; /* 1=U,2=D,3=L,4=R,5=A,6=B,7=X,8=Y,9=L1,10=R1,11=START */

static uintptr_t lookup(const char *n) {
    uintptr_t (*fn)(so_module *, const char *) = (void *)(core + HOST_symbol);
    return fn(module, n);
}

static int native_id(const char *n) {
    int ABI_ATTR (*fn)(JNIEnv *, jobject) = (void *)lookup(n);
    return fn ? fn(je, ja) : 0;
}

static int hud_valid_ptr(uintptr_t hud) {
    return hud >= 0x10000u && (hud & 3u) == 0;
}

static void hud_rect_center(uintptr_t hud, uintptr_t ox, uintptr_t oy, uintptr_t ow, uintptr_t oh,
                            float def_x, float def_y, float *out_x, float *out_y) {
    if (hud_valid_ptr(hud)) {
        int rx = *(const int *)(hud + ox);
        int ry = *(const int *)(hud + oy);
        int rw = *(const int *)(hud + ow);
        int rh = *(const int *)(hud + oh);
        if (rw >= 16 && rw <= 280 && rh >= 16 && rh <= 280 &&
            rx >= -20 && ry >= -20 && rx + rw <= 660 && ry + rh <= 500) {
            float tx = rx + rw * 0.5f;
            float ty = ry + rh * 0.5f;
            if (tx < 2.0f) tx = 2.0f;
            if (tx > 638.0f) tx = 638.0f;
            if (ty < 2.0f) ty = 2.0f;
            if (ty > 478.0f) ty = 478.0f;
            *out_x = tx;
            *out_y = ty;
            return;
        }
    }
    *out_x = def_x;
    *out_y = def_y;
}

static void hud_pad_home(uintptr_t hud, float *out_x, float *out_y, float *out_travel) {
    float ax = 100.0f, ay = 377.0f, tr = 48.0f;
    if (hud_valid_ptr(hud)) {
        int rx = *(const int *)(hud + 0xc7a8u);
        int ry = *(const int *)(hud + 0xc7acu);
        int rw = *(const int *)(hud + 0xc7b0u);
        int rh = *(const int *)(hud + 0xc7b4u);
        int rad = *(const int *)(hud + 0xc79cu);
        unsigned char floating = *(const unsigned char *)(hud + 0xb7dbu);
        if (rad >= 20 && rad <= 120) {
            tr = (float)rad * 1.10f;
            if (tr < 42.0f) tr = 42.0f;
            if (tr > 68.0f) tr = 68.0f;
        }
        if (rw >= 24 && rw <= 300 && rh >= 24 && rh <= 300 &&
            rx >= -20 && ry >= -20 && rx + rw <= 660 && ry + rh <= 500) {
            ax = rx + rw * 0.5f;
            ay = ry + rh * 0.5f;
            if (floating) {
                int minx = *(const int *)(hud + 0xc7c8u);
                int miny = *(const int *)(hud + 0xc7ccu);
                int maxx = *(const int *)(hud + 0xc7d0u);
                int maxy = *(const int *)(hud + 0xc7d4u);
                if (minx >= 10 && maxx <= 630 && minx < maxx &&
                    miny >= 10 && maxy <= 470 && miny < maxy) {
                    /* Keep anchor safely inside floating clamp box with room for full travel. */
                    float lo_x = (float)minx;
                    float hi_x = (float)maxx;
                    float lo_y = (float)miny;
                    float hi_y = (float)maxy;
                    if (lo_x < tr + 4.0f && hi_x >= tr + 4.0f) lo_x = tr + 4.0f;
                    if (hi_x > 636.0f - tr && lo_x <= 636.0f - tr) hi_x = 636.0f - tr;
                    if (lo_y < tr + 4.0f && hi_y >= tr + 4.0f) lo_y = tr + 4.0f;
                    if (hi_y > 476.0f - tr && lo_y <= 476.0f - tr) hi_y = 476.0f - tr;
                    if (ax < lo_x) ax = lo_x;
                    if (ax > hi_x) ax = hi_x;
                    if (ay < lo_y) ay = lo_y;
                    if (ay > hi_y) ay = hi_y;
                }
            }
        }
    }
    *out_x = ax;
    *out_y = ay;
    *out_travel = tr;
}

static void contact_ex(int id, int pressed, float x, float y, int bmode) {
    if (!pointer || id < 0 || id >= 10) return;
    Contact *c = contacts + id;
    if (pressed) {
        if (!c->down) {
            c->x = x;
            c->y = y;
            c->down_bmode = bmode;
            pointer(je, ja, down_id, 1000, id, x, y);
        } else if (id == 0 || id == 7 || x != c->x || y != c->y) {
            c->x = x;
            c->y = y;
            pointer(je, ja, move_id, 1000, id, x, y);
        }
    } else if (c->down) {
        pointer(je, ja, up_id, 1000, id, c->x, c->y);
        c->down_bmode = -1;
    }
    if (diag_logs && pressed != c->down)
        fprintf(stderr, "[fifa14/controls] contact=%d down=%d x=%.0f y=%.0f bmode=%d\n",
                id, pressed, pressed ? x : c->x, pressed ? y : c->y, bmode);
    c->down = pressed;
}

static void contact(int id, int pressed, float x, float y) {
    contact_ex(id, pressed, x, y, -1);
}

/* For action buttons (2..5), keep coordinates locked while held so layout jitter never
 * triggers an unintended swipe-off gesture during OnPointerMove. */
static void button_contact(int id, int pressed, float x, float y, int bmode) {
    if (id >= 0 && id < 10 && contacts[id].down && pressed) {
        x = contacts[id].x;
        y = contacts[id].y;
    }
    contact_ex(id, pressed, x, y, bmode);
}

/* FIFA 14 (136), HudController mode table: 3 PEN, 4 opponent PEN,
 * 5 FK, 6 goal kick, 7 corner, 8 opponent FK. Only intercept our shots.
 * The native PEN gesture resolves the endpoint in the projected goal.
 * FK uses the direction of the first segments and the speed of the swipe.
 * Never send DOWN to the ball while still charging: a long-press has a
 * different meaning to the touch recognizer. */
typedef struct {
    int mode, held, step, steps, preview;
    float x, y, age, charge, bx, by, tx, ty;
} ShotAim;
static ShotAim aim;

static float shot_limit(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static void reset_aim(void) {
    if (aim.step) contact(3, 0, 0, 0);
    aim = (ShotAim){0};
}

static void aim_point(uintptr_t hud) {
    const int *p = (const int *)(hud + 0xb380u);
    float bx = p[0], by = p[1], left = p[2], top = p[3], right = p[4], bottom = p[5];
    int pen = aim.mode == 3;
    if (bx < 2 || bx > 638 || by < 32 || by > 478) {
        bx = 320; by = pen ? 314 : 340;
    }
    aim.bx = bx;
    aim.by = by;
    if (right - left > 12 && right - left < 630 && bottom - top > 4 &&
        bottom - top < 270 && top > -120 && bottom < by && left < 630 && right > 10) {
        aim.tx = (left + right) * .5f + (right - left) * .36f * aim.x;
        aim.ty = (top + bottom) * .5f + (bottom - top) * .32f * aim.y;
    } else {
        aim.tx = (pen ? 320.0f : bx) + (pen ? 160.0f : 78.0f) * aim.x;
        aim.ty = (pen ? 168.0f : by - 175.0f) + (pen ? 49.0f : 46.0f) * aim.y;
    }
    aim.tx = shot_limit(aim.tx, 4, 636);
    aim.ty = shot_limit(aim.ty, 4, by - 20);
}

/* Return true while contact 3 is owned by the swipe. The native button
 * layout remains available for passes, keeper dives and the pause menu. */
static int aimed_shot(uintptr_t hud, int mode, float x, float y, float rx, float ry,
                      int shoot, int pause, float dt) {
    if (!hud || !pointer || test_setpiece_override >= 0 || (mode != 3 && mode != 5) || pause) {
        reset_aim();
        return 0;
    }
    if (aim.mode != mode) {
        reset_aim();
        aim.mode = mode;
        aim.age = 1.0f;
    }
    /* Do not turn a held button from the preceding cutscene into a
     * stationary shot, even if the user started aiming a frame early. */
    if (!aim.step && contacts[3].down) contact(3, 0, 0, 0);
    if (!aim.step) {
        if (x == 0 && y == 0) { x = rx; y = ry; }
        if (x != 0 || y != 0) {
            aim.x = shot_limit(x, -1, 1);
            aim.y = shot_limit(y, -1, 1);
            aim.age = 0;
        } else if (!aim.held) {
            aim.age += dt;
            if (aim.age > .14f) aim.x = aim.y = 0;
        }
        aim_point(hud);
        aim.preview = shoot || aim.held || aim.age <= .14f;
        if (!shoot && !aim.held) return 0;
    }
    for (int i = 0; i <= 5; ++i)
        if (i != 3 && contacts[i].down) contact(i, 0, 0, 0);
    *(volatile int *)(module->text_base + 0x1181c0cu) = 0;
    if (shoot && !aim.step) {
        aim.held = 1;
        aim.charge = shot_limit(aim.charge + dt, 0, .7f);
        return 1;
    }
    if (!aim.step) {
        float dx = aim.tx - aim.bx, dy = aim.ty - aim.by;
        /* A free kick consumes a normalized heading: two vertical swipes
         * can share the same heading. Use vertical intent for pace too. */
        float speed = mode == 3 ? 140.0f + aim.charge * 175.0f
                                : 130.0f + aim.charge * 105.0f - 46.0f * aim.y;
        /* 30 Hz. Native speed is measured in pixels per 100 ms. */
        aim.steps = (int)shot_limit(3.0f * __builtin_sqrtf(dx*dx + dy*dy) / speed + .5f, 2, 8);
        aim.held = 0;
        if (diag_logs)
            fprintf(stderr, "[fifa14/aim] mode=%d stick=%.2f,%.2f ball=%.0f,%.0f target=%.0f,%.0f frames=%d\n",
                    mode, aim.x, aim.y, aim.bx, aim.by, aim.tx, aim.ty, aim.steps);
        contact_ex(3, 1, aim.bx, aim.by, mode);
    } else if (aim.step < aim.steps) {
        float t = (float)aim.step / aim.steps;
        contact_ex(3, 1, aim.bx + (aim.tx - aim.bx) * t, aim.by + (aim.ty - aim.by) * t, mode);
    } else {
        /* UP has its own coordinates. contact_ex normally reuses the
         * previous MOVE location for a stationary action button. */
        contacts[3].x = aim.tx;
        contacts[3].y = aim.ty;
        reset_aim();
        return 1;
    }
    ++aim.step;
    return 1;
}

static void release_all(void) {
    reset_aim();
    for (int i = 0; i < 10; i++) contact(i, 0, contacts[i].x, contacts[i].y);
    nav_gest.active = 0;
}

static void nav_step_gesture(void) {
    if (!nav_gest.active) return;
    if (!nav_gest.is_swipe) {
        /* Use primary finger id=0 and hold DOWN for 2 frames (>34ms FIFA debounce) before UP. */
        if (nav_gest.step == 0) {
            contact(0, 1, nav_gest.sx, nav_gest.sy);
            nav_gest.step = 1;
        } else if (nav_gest.step + 1 < nav_gest.total_steps) {
            nav_gest.step++;
        } else {
            contact(0, 0, nav_gest.sx, nav_gest.sy);
            nav_gest.active = 0;
        }
        return;
    }
    /* Multi-frame smooth swipe/scroll gesture on primary finger id=0 */
    if (nav_gest.step < nav_gest.total_steps) {
        float t = (float)nav_gest.step / (float)(nav_gest.total_steps - 1);
        float gx = nav_gest.sx + (nav_gest.ex - nav_gest.sx) * t;
        float gy = nav_gest.sy + (nav_gest.ey - nav_gest.sy) * t;
        contact(0, 1, gx, gy);
        nav_gest.step++;
    } else {
        contact(0, 0, nav_gest.ex, nav_gest.ey);
        nav_gest.active = 0;
    }
}

static void nav_dump_state(uintptr_t hud, int hud_ok, int bmode) {
    (void)hud_ok;
    fprintf(stderr,
            "[fifa14/nav] mode=%s hud=%p bmode=%d widgets=%d vps=%d focus=%d(%.0f,%.0f)\n",
            nav_in_gameplay ? "gameplay" : (nav_manual_cursor ? "cursor" : "menu_nav"),
            (void *)hud, bmode, nav_count, nav_vp_count, nav_focus_idx,
            nav_focus_idx >= 0 ? nav_widgets[nav_focus_idx].tx : -1.0f,
            nav_focus_idx >= 0 ? nav_widgets[nav_focus_idx].ty : -1.0f);
    for (int i = 0; i < nav_vp_count; i++) {
        fprintf(stderr, "[fifa14/nav]   VP[%d] (%.0f,%.0f,%.0f,%.0f) above=%d below=%d\n",
                i, nav_vps[i].x0, nav_vps[i].y0, nav_vps[i].x1, nav_vps[i].y1,
                nav_vps[i].has_above, nav_vps[i].has_below);
    }
    for (int i = 0; i < nav_count; i++) {
        const NavWidget *w = &nav_widgets[i];
        fprintf(stderr, "[fifa14/nav]   %s[%2d] role=%d act=%d layer=%d vp=%d rect=(%.0f,%.0f,%.0f,%.0f) tap=(%.0f,%.0f) leaf=%s\n",
                (i == nav_focus_idx) ? "*" : " ", i, w->role, w->tab_active, w->layer, w->vp_idx,
                w->x0, w->y0, w->x1, w->y1, w->tx, w->ty, w->leaf);
    }
}

static void nav_handle_activate(void) {
    if (nav_count <= 0) {
        /* Title splash / loading screen ("Toca para continuar") */
        nav_start_tap(320.0f, 240.0f);
        return;
    }
    if (nav_focus_idx < 0 || nav_focus_idx >= nav_count) {
        nav_set_focus(nav_pick_initial_focus());
    }
    if (nav_focus_idx < 0 || nav_focus_idx >= nav_count) return;
    const NavWidget *w = &nav_widgets[nav_focus_idx];
    if (w->role == NAV_ROLE_CAROUSEL) {
        /* Pure swipe carousel (team crest, kit, half length): A advances next item! */
        nav_swipe_carousel(w, 1);
    } else {
        nav_start_tap(w->tx, w->ty);
        if (w->role == NAV_ROLE_TAB) {
            nav_tab_old_content_sig = nav_content_signature(NULL);
            nav_tab_switch_pending = 1;
            nav_tab_switch_timer = 1.6f;
            nav_user_on_chrome = 0;
        }
    }
}

static void nav_handle_back(void) {
    nav_user_on_chrome = 0;
    int bi = nav_find_role(NAV_ROLE_BACK);
    if (bi >= 0) {
        nav_start_tap(nav_widgets[bi].tx, nav_widgets[bi].ty);
    } else if (back) {
        back(je, ja);
    }
}

static void nav_handle_start(void) {
    int oi = nav_find_role(NAV_ROLE_OK);
    if (oi >= 0) {
        nav_start_tap(nav_widgets[oi].tx, nav_widgets[oi].ty);
    } else {
        nav_handle_activate();
    }
}

static void nav_handle_cycle(int dir_next, int allow_tabs) {
    if (nav_focus_idx >= 0 && nav_focus_idx < nav_count) {
        const NavWidget *w = &nav_widgets[nav_focus_idx];
        /* Pure swipe carousels (team crest, kit, match time): L1/R1, X/Y, L2/R2, R-Stick ALL swipe! */
        if (w->role == NAV_ROLE_CAROUSEL) {
            nav_swipe_carousel(w, dir_next);
            return;
        }
        /* For promo tile carousels or arrow controls on tabbed screens: L1/R1 switches tabs first,
         * while X/Y/L2/R2/R-Stick flips carousel pages or sibling arrows. */
        if (!allow_tabs) {
            if (w->role == NAV_ROLE_TILE_CAROUSEL) {
                nav_swipe_carousel(w, dir_next);
                return;
            }
            if (w->role == NAV_ROLE_ARROW_L || w->role == NAV_ROLE_ARROW_R) {
                if (nav_trigger_sibling_arrow(w, dir_next)) return;
            }
        }
    }
    if (allow_tabs && nav_switch_tab(dir_next ? 1 : -1)) {
        return;
    }
    if (nav_focus_idx >= 0 && nav_focus_idx < nav_count) {
        const NavWidget *w = &nav_widgets[nav_focus_idx];
        if (w->role == NAV_ROLE_TILE_CAROUSEL) {
            nav_swipe_carousel(w, dir_next);
        } else if (w->role == NAV_ROLE_ARROW_L || w->role == NAV_ROLE_ARROW_R) {
            nav_trigger_sibling_arrow(w, dir_next);
        }
    }
}

void fifa14_controls_init(JNIEnv *e, jobject a, so_module *m, uintptr_t h, int initial_cursor) {
    (void)initial_cursor;
    je = e;
    ja = a;
    module = m;
    core = h;
    nav_manual_cursor = 0; /* Always start in clean controller-driven UI mode (no cursor!) */
    nav_in_gameplay = 0;
    nav_zero_frames = 0;
    const char *touch = getenv("FIFA14_TOUCH_BUTTONS");
    show_touch_buttons = !touch || strcmp(touch, "0");
    const char *diag = getenv("FIFA14_DIAGNOSTIC");
    diag_logs = diag && !strcmp(diag, "1");
    const char *tin = getenv("FIFA14_TEST_INPUT");
    test_input = tin && !strcmp(tin, "1");
    verified_136 = module && module->text_base &&
                   (*(const uint32_t *)(module->text_base + 0x49eadc) == 0xe92d48f0u);
    fprintf(stderr, "[fifa14/controls] touchscreen graphics=%s (verified_136=%d, draw-only patch, native SETPIECE_BUTTONS)\n",
            show_touch_buttons ? "visible" : "hidden", verified_136);
    pointer = (void *)lookup("Java_com_ea_blast_TouchSurfaceAndroid_NativeOnPointerEvent");
    back = (void *)lookup("Java_com_ea_blast_MainActivity_NativeOnBackPressed");
    down_id = native_id("Java_com_ea_blast_TouchSurfaceAndroid_NativeGetIdRawPointerDown");
    move_id = native_id("Java_com_ea_blast_TouchSurfaceAndroid_NativeGetIdRawPointerMove");
    up_id = native_id("Java_com_ea_blast_TouchSurfaceAndroid_NativeGetIdRawPointerUp");

    /* Resolve EA Apt / Juice UI introspection symbols dynamically */
    apt_sim_ptr = (uintptr_t *)lookup("gpCurrentTargetSim");
    apt_bil_arr = (uintptr_t *)lookup("_ZN18AptAnimationTarget20saButtonInstanceListE");
    apt_bil_cnt = (int *)lookup("_ZN18AptAnimationTarget10snBILCountE");
    apt_bool_false_ptr = (uintptr_t *)lookup("_ZN10AptBoolean14spBooleanFalseE");
    apt_get_global_rect = (void *)lookup("_ZNK6AptCIH21GetGlobalBoundingRectEP7AptRect");
    apt_is_masked = (void *)lookup("_ZN18AptAnimationTarget13IsInputMaskedEP6AptCIH");
    apt_get_dls = (void *)lookup("_ZN6AptCIH19GetDisplayListStateEv");

    button = dlsym(RTLD_DEFAULT, "SDL_GameControllerGetButton");
    axis = dlsym(RTLD_DEFAULT, "SDL_GameControllerGetAxis");
    show_cursor = dlsym(RTLD_DEFAULT, "fifa14_cursor_state");
    /* Bypass the old SDL cursor filter; input ownership is exclusively here. */
    void *sdl = dlopen("libSDL2-2.0.so.0", RTLD_NOW | RTLD_NOLOAD);
    if (sdl) {
        void *sb = dlsym(sdl, "SDL_GameControllerGetButton");
        void *sa = dlsym(sdl, "SDL_GameControllerGetAxis");
        if (sb) button = sb;
        if (sa) axis = sa;
    }
    clock_gettime(CLOCK_MONOTONIC, &last);
    fprintf(stderr,
            "[fifa14/controls] controller menu UI active (apt=%d); "
            "Menus: D-pad/Stick navigate, A confirm, B back, L1/R1 tabs/carousels, X/Y/L2/R2 cycle, START ok; "
            "Match: auto-switch gamepad, L3 optional cursor, R3 FPS\n",
            (apt_sim_ptr && apt_get_global_rect && apt_get_dls) ? 1 : 0);
}

void fifa14_controls_tick(void *pad) {
    if (!je || !module) return;

    uintptr_t hud = 0;
    int hud_ok = 0;
    int bmode = -1;
    int gmode = -1;
    int sp_val = -1;

    static uintptr_t last_hud;
    static int last_bmode = -1;

    if (verified_136) {
        volatile int *setpiece_buttons = (void *)(module->text_base + 0x1181c0cu);
        hud = *(uintptr_t *)(module->text_base + 0x1181938u);
        hud_ok = hud_valid_ptr(hud);

        if (hud_ok) {
            bmode = *(const int *)(hud + 0x5c08u);
            gmode = *(const int *)(hud + 0x5c0cu);
            int is_tutorial = (gmode == 1 || gmode == 0x1e);
            int use_swipe = aim.mode == bmode && (aim.held || aim.step);
            int want_sp = (test_setpiece_override >= 0) ? test_setpiece_override : ((is_tutorial || use_swipe) ? 0 : 1);
            if (*setpiece_buttons != want_sp) *setpiece_buttons = want_sp;
        } else {
            int want_sp = (test_setpiece_override >= 0) ? test_setpiece_override : 1;
            if (*setpiece_buttons != want_sp) *setpiece_buttons = want_sp;
        }
        sp_val = *setpiece_buttons;

        if (hud != last_hud) {
            if (last_hud != 0) release_all();
            last_hud = hud;
            last_bmode = bmode;
        }

        if (diag_logs && hud_ok) {
            static int prev_bm = -99, prev_gm = -99, prev_sp = -99, prev_flags = -99;
            static uint32_t prev_act = 0xFFFFFFFFu;
            static int prev_rel = -99;
            int pad_en = *(const unsigned char *)(hud + 0xc788u);
            int btn_en = *(const unsigned char *)(hud + 0xc789u);
            int classic = *(const unsigned char *)(hud + 0xb7d9u);
            int flt = *(const unsigned char *)(hud + 0xb7dbu);
            int big = *(const unsigned char *)(hud + 0xb7deu);
            int flags = (pad_en << 4) | (btn_en << 3) | (classic << 2) | (flt << 1) | big;
            if (bmode != prev_bm || gmode != prev_gm || sp_val != prev_sp || flags != prev_flags) {
                float b1x, b1y, b2x, b2y, b3x, b3y, b5x, b5y, px, py, ptr;
                hud_rect_center(hud, 0xaf10u, 0xaf14u, 0xaf18u, 0xaf1cu, 515.0f, 444.0f, &b1x, &b1y);
                hud_rect_center(hud, 0xaf28u, 0xaf2cu, 0xaf30u, 0xaf34u, 605.0f, 356.0f, &b2x, &b2y);
                hud_rect_center(hud, 0xaf40u, 0xaf44u, 0xaf48u, 0xaf4cu, 533.0f, 371.0f, &b3x, &b3y);
                hud_rect_center(hud, 0xb168u, 0xb16cu, 0xb170u, 0xb174u, 591.0f, 435.0f, &b5x, &b5y);
                hud_pad_home(hud, &px, &py, &ptr);
                fprintf(stderr,
                        "[fifa14/hud] HUD=%p bmode=%d gmode=%d setpiece=%d pad_en=%d btn_en=%d classic=%d float=%d big=%d "
                        "pad=(%.0f,%.0f r=%.0f) b1=(%.0f,%.0f) b2=(%.0f,%.0f) b3=(%.0f,%.0f) b5=(%.0f,%.0f)\n",
                        (void *)hud, bmode, gmode, sp_val, pad_en, btn_en, classic, flt, big,
                        px, py, ptr, b1x, b1y, b2x, b2y, b3x, b3y, b5x, b5y);
                prev_bm = bmode;
                prev_gm = gmode;
                prev_sp = sp_val;
                prev_flags = flags;
            }
            uint32_t act = *(const uint32_t *)(hud + 0xc978u);
            int rel = *(const int *)(hud + 0xc988u);
            if (act != prev_act || rel != prev_rel) {
                fprintf(stderr, "[fifa14/action] bmode=%d mask=0x%08x last_rel=%d pad_idle=%d\n",
                        bmode, act, rel, *(const int *)(hud + 0x5c10u));
                prev_act = act;
                prev_rel = rel;
            }
        }
    }

    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    float dt = (now.tv_sec - last.tv_sec) + (now.tv_nsec - last.tv_nsec) / 1e9f;
    last = now;
    if (dt < 0.0f) dt = 0.0f;
    if (dt > 0.05f) dt = 0.05f;
    if (nav_flash_timer > 0.0f) {
        nav_flash_timer -= dt;
        if (nav_flash_timer < 0.0f) nav_flash_timer = 0.0f;
    }
    if (nav_rstick_cd > 0.0f) {
        nav_rstick_cd -= dt;
        if (nav_rstick_cd < 0.0f) nav_rstick_cd = 0.0f;
    }
    if (nav_scroll_settle > 0.0f) {
        nav_scroll_settle -= dt;
        if (nav_scroll_settle <= 0.0f) {
            nav_scroll_settle = 0.0f;
            if (nav_scroll_pending != 0) nav_focus_cih = 0; /* let sync pick newly exposed item */
        }
    }
    if (nav_screen_settle_timer > 0.0f) {
        nav_screen_settle_timer -= dt;
        if (nav_screen_settle_timer < 0.0f) nav_screen_settle_timer = 0.0f;
    }
    if (nav_tab_switch_pending && nav_tab_switch_timer > 0.0f) {
        nav_tab_switch_timer -= dt;
        if (nav_tab_switch_timer <= 0.0f) {
            nav_tab_switch_timer = 0.0f;
            nav_tab_switch_pending = 0;
        }
    }

    /* Refresh live Apt UI widget snapshot & auto-detect Menu vs Gameplay! */
    int apt_ready = (apt_sim_ptr && apt_get_global_rect && apt_get_dls);
    if (apt_ready) {
        nav_refresh_widgets();
        if (hud_ok && nav_count == 0) {
            if (++nav_zero_frames >= 3 && !nav_in_gameplay) {
                release_all();
                nav_in_gameplay = 1;
                nav_manual_cursor = 0;
                fprintf(stderr, "[fifa14/controls] auto-mode=classic gamepad (match active)\n");
            }
        } else {
            nav_zero_frames = 0;
            if (nav_in_gameplay) {
                release_all();
                nav_in_gameplay = 0;
                nav_focus_cih = 0;
                nav_focus_hash = 0;
                fprintf(stderr, "[fifa14/controls] auto-mode=controller menu UI (widgets=%d)\n", nav_count);
            }
        }
        if (!nav_in_gameplay && !nav_manual_cursor) {
            nav_sync_focus();
        }
    }

    /* Advance any in-flight tap/swipe/scroll gesture first */
    nav_step_gesture();

    /* Read test commands first so test inputs take effect on this exact frame. */
    vnav_cmd = 0;
    if (test_input) {
        FILE *f = fopen("controls.req", "r");
        if (f) {
            char kind[24], arg1[24];
            int a = 0, b = 0, c = 0, d = 0;
            kind[0] = arg1[0] = 0;
            int n = fscanf(f, "%23s %23s", kind, arg1);
            if (n >= 2 && strcmp(kind, "nav") != 0) {
                rewind(f);
                n = fscanf(f, "%23s %d %d %d %d", kind, &a, &b, &c, &d);
            }
            fclose(f);
            unlink("controls.req");
            if (n >= 1 && !strcmp(kind, "dumpnav")) {
                nav_dump_state(hud, hud_ok, bmode);
            } else if (n >= 2 && !strcmp(kind, "nav")) {
                if (!strcmp(arg1, "up")) vnav_cmd = 1;
                else if (!strcmp(arg1, "down")) vnav_cmd = 2;
                else if (!strcmp(arg1, "left")) vnav_cmd = 3;
                else if (!strcmp(arg1, "right")) vnav_cmd = 4;
                else if (!strcmp(arg1, "a")) vnav_cmd = 5;
                else if (!strcmp(arg1, "b")) vnav_cmd = 6;
                else if (!strcmp(arg1, "x")) vnav_cmd = 7;
                else if (!strcmp(arg1, "y")) vnav_cmd = 8;
                else if (!strcmp(arg1, "l1")) vnav_cmd = 9;
                else if (!strcmp(arg1, "r1")) vnav_cmd = 10;
                else if (!strcmp(arg1, "start")) vnav_cmd = 11;
                fprintf(stderr, "[fifa14/test] nav %s (cmd=%d)\n", arg1, vnav_cmd);
            } else if (n >= 2) {
                if (!strcmp(kind, "cursor")) {
                    release_all();
                    nav_manual_cursor = (a != 0);
                    fprintf(stderr, "[fifa14/controls] manual_cursor=%d\n", nav_manual_cursor);
                } else if (!strcmp(kind, "tap") && n >= 3 && pointer) {
                    nav_start_tap((float)a, (float)b);
                } else if (!strcmp(kind, "setpiece")) {
                    test_setpiece_override = (a != 0) ? 1 : 0;
                    fprintf(stderr, "[fifa14/test] SETPIECE_BUTTONS override=%d\n", test_setpiece_override);
                } else if (!strcmp(kind, "pad") && n >= 5) {
                    vpad_mask = (unsigned)a;
                    vpad_sx = (float)b / 100.0f;
                    vpad_sy = (float)c / 100.0f;
                    vpad_frames = d > 0 ? d : 1;
                    fprintf(stderr, "[fifa14/test] vpad mask=0x%x stick=(%.2f,%.2f) frames=%d\n",
                            vpad_mask, vpad_sx, vpad_sy, vpad_frames);
                }
            }
        }
    }

    int have_input = (pad && button) || (vpad_frames > 0) || vpad_active || (vnav_cmd != 0) || aim.step || aim.held;
    if (have_input) {
        unsigned char s[15];
        memset(s, 0, sizeof(s));
        float x = 0.0f, y = 0.0f;
        float rx = 0.0f, ry = 0.0f;
        int l2 = 0, r2 = 0;

        if (pad && button) {
            for (int i = 0; i < 15; i++) s[i] = button(pad, i);
            if (axis) {
                short ax = axis(pad, 0), ay = axis(pad, 1);
                short ax2 = axis(pad, 2), ay2 = axis(pad, 3);
                short tr_l = axis(pad, 4), tr_r = axis(pad, 5);
                if (abs(ax) > 6500) x = ax / 32767.f;
                if (abs(ay) > 6500) y = ay / 32767.f;
                if (abs(ax2) > 9000) rx = ax2 / 32767.f;
                if (abs(ay2) > 9000) ry = ay2 / 32767.f;
                l2 = tr_l > 12000;
                r2 = tr_r > 12000;
            }
            x += s[14] - s[13];
            y += s[12] - s[11];
        }
        if (vpad_frames > 0) {
            if (vpad_mask & 1u) s[1] = 1;  /* PASS / SWITCH (physical A) */
            if (vpad_mask & 2u) s[0] = 1;  /* SHOOT / SLIDE (physical B) */
            if (vpad_mask & 4u) s[3] = 1;  /* THROUGH / 2ND DEF (physical X) */
            if (vpad_mask & 8u) s[2] = 1;  /* SPRINT / TACKLE (physical Y) */
            if (vpad_mask & 16u) s[6] = 1; /* PAUSE (START) */
            if (vpad_mask & 32u) s[7] = 1; /* L3 */
            if (vpad_sx != 0.0f || vpad_sy != 0.0f) { x = vpad_sx; y = vpad_sy; }
            vpad_frames--;
            vpad_active = 1;
        } else {
            vpad_active = 0;
        }

        /* L3: optional emergency free-cursor toggle in menus (or exit cursor back to gamepad/menu). */
        if (s[7] && !held_l3) {
            release_all();
            if (nav_in_gameplay) {
                nav_manual_cursor = !nav_manual_cursor;
            } else {
                nav_manual_cursor = !nav_manual_cursor;
                if (nav_manual_cursor && nav_focus_idx >= 0 && nav_focus_idx < nav_count) {
                    cx = nav_widgets[nav_focus_idx].tx;
                    cy = nav_widgets[nav_focus_idx].ty;
                }
            }
            fprintf(stderr, "[fifa14/controls] L3 manual_cursor=%d (in_gameplay=%d)\n",
                    nav_manual_cursor, nav_in_gameplay);
        }
        held_l3 = s[7];

        float shot_x = x, shot_y = y;
        float length = __builtin_sqrtf(x * x + y * y);
        if (length > 1.0f) { x /= length; y /= length; }

        if (nav_manual_cursor) {
            /* Optional emergency free cursor (only if user explicitly pressed L3) */
            cx += x * 280.0f * dt;
            cy += y * 280.0f * dt;
            if (cx < 1.0f) cx = 1.0f;
            if (cx > 638.0f) cx = 638.0f;
            if (cy < 1.0f) cy = 1.0f;
            if (cy > 478.0f) cy = 478.0f;
            contact(0, s[1], cx, cy);
            if (s[0] && !held_b && back) back(je, ja);
        } else if (!nav_in_gameplay && apt_ready) {
            /* Native controller-driven Menu UI navigation (NO CURSOR!) */
            int dir = 0;
            if (s[11] || vnav_cmd == 1) dir = 1;
            else if (s[12] || vnav_cmd == 2) dir = 2;
            else if (s[13] || vnav_cmd == 3) dir = 3;
            else if (s[14] || vnav_cmd == 4) dir = 4;
            else if (fabsf(x) > 0.48f || fabsf(y) > 0.48f) {
                if (fabsf(x) >= fabsf(y)) dir = (x < 0.0f) ? 3 : 4;
                else dir = (y < 0.0f) ? 1 : 2;
            }

            if (!nav_gest.active) {
                if (dir != 0) {
                    if (dir != nav_repeat_dir || vnav_cmd != 0) {
                        nav_move_direction(dir);
                        nav_repeat_dir = dir;
                        nav_repeat_timer = 0.26f;
                    } else {
                        nav_repeat_timer -= dt;
                        if (nav_repeat_timer <= 0.0f) {
                            nav_move_direction(dir);
                            nav_repeat_timer = 0.11f;
                        }
                    }
                } else {
                    nav_repeat_dir = 0;
                    nav_repeat_timer = 0.0f;
                }

                int press_a     = (s[1] && !nav_prev_s[1]) || (vnav_cmd == 5);
                int press_b     = (s[0] && !nav_prev_s[0]) || (vnav_cmd == 6);
                int press_x     = (s[3] && !nav_prev_s[3]) || (vnav_cmd == 7);
                int press_y     = (s[2] && !nav_prev_s[2]) || (vnav_cmd == 8);
                int press_l1    = (s[9] && !nav_prev_s[9]) || (vnav_cmd == 9);
                int press_r1    = (s[10] && !nav_prev_s[10]) || (vnav_cmd == 10);
                int press_l2    = (l2 && !nav_prev_l2);
                int press_r2    = (r2 && !nav_prev_r2);
                int press_start = ((s[6] && !s[4]) && !nav_prev_s[6]) || (vnav_cmd == 11);

                if (press_a) {
                    nav_handle_activate();
                } else if (press_b) {
                    nav_handle_back();
                } else if (press_start) {
                    nav_handle_start();
                } else if (press_l1) {
                    nav_handle_cycle(0, 1);
                } else if (press_r1) {
                    nav_handle_cycle(1, 1);
                } else if (press_x || press_l2) {
                    nav_handle_cycle(0, press_l2);
                } else if (press_y || press_r2) {
                    nav_handle_cycle(1, press_r2);
                } else if (nav_rstick_cd <= 0.0f && (fabsf(rx) > 0.55f || fabsf(ry) > 0.55f)) {
                    if (fabsf(rx) >= fabsf(ry)) {
                        nav_handle_cycle(rx > 0.0f ? 1 : 0, 0);
                        nav_rstick_cd = 0.24f;
                    } else if (nav_vp_count > 0) {
                        const NavViewport *vp = &nav_vps[0];
                        float drag_x = ((vp->x1 - vp->x0) > 300.0f) ? (vp->x0 + 110.0f) : ((vp->x0 + vp->x1) * 0.5f);
                        if (ry > 0.0f && vp->has_below) {
                            nav_start_swipe(drag_x, vp->y1 - 55.0f, drag_x, vp->y0 + 85.0f, 7);
                            nav_scroll_pending = 1;
                            nav_scroll_settle = 0.28f;
                            nav_rstick_cd = 0.30f;
                        } else if (ry < 0.0f && vp->has_above) {
                            nav_start_swipe(drag_x, vp->y0 + 55.0f, drag_x, vp->y1 - 85.0f, 7);
                            nav_scroll_pending = -1;
                            nav_scroll_settle = 0.28f;
                            nav_rstick_cd = 0.30f;
                        }
                    }
                }
            }
        } else {
            /* Classic Match Gamepad: live HUD hitboxes + floating pad + setpiece buttons */
            float b1x, b1y, b2x, b2y, b3x, b3y, b5x, b5y;
            hud_rect_center(hud, 0xaf10u, 0xaf14u, 0xaf18u, 0xaf1cu, 515.0f, 444.0f, &b1x, &b1y);
            hud_rect_center(hud, 0xaf28u, 0xaf2cu, 0xaf30u, 0xaf34u, 605.0f, 356.0f, &b2x, &b2y);
            hud_rect_center(hud, 0xaf40u, 0xaf44u, 0xaf48u, 0xaf4cu, 533.0f, 371.0f, &b3x, &b3y);
            hud_rect_center(hud, 0xb168u, 0xb16cu, 0xb170u, 0xb174u, 591.0f, 435.0f, &b5x, &b5y);

            if (hud_ok && last_bmode == 10 && bmode >= 0 && bmode != 10) {
                for (int bi = 2; bi <= 5; bi++) {
                    if (contacts[bi].down && contacts[bi].down_bmode == 10)
                        contact(bi, 0, contacts[bi].x, contacts[bi].y);
                }
            }

            int aiming = aimed_shot(hud_ok ? hud : 0, bmode, shot_x, shot_y, rx, ry,
                                    s[0], s[6], dt);
            if (!aiming) {
                int moving = (x != 0.0f || y != 0.0f);
                if (moving && contacts[0].down && hud_ok &&
                    *(const int *)(hud + 0x5c10u) == 1 &&
                    *(const unsigned char *)(hud + 0xc788u) != 0) {
                    contact(0, 0, contacts[0].x, contacts[0].y);
                }
                if (moving && !contacts[0].down) {
                    hud_pad_home(hud, &pad_anchor_x, &pad_anchor_y, &pad_travel);
                    contact_ex(0, 1, pad_anchor_x, pad_anchor_y, bmode);
                }
                float px = pad_anchor_x + x * pad_travel;
                float py = pad_anchor_y + y * pad_travel;
                if (px < 1.0f) px = 1.0f;
                if (px > 638.0f) px = 638.0f;
                if (py < 1.0f) py = 1.0f;
                if (py > 478.0f) py = 478.0f;
                contact_ex(0, moving, px, py, bmode);

                button_contact(2, s[1], b1x, b1y, bmode);          /* PASS / SWITCH */
                button_contact(3, s[0], b2x, b2y, bmode);          /* SHOOT / SLIDE */
                button_contact(4, s[3] || s[9], b3x, b3y, bmode);  /* THROUGH / CALL 2nd DEF */
                button_contact(5, s[2] || s[10], b5x, b5y, bmode); /* SPRINT / TACKLE */
            }
            contact(6, s[6] && !s[4], 616.0f, 18.0f);          /* Pause in match */
        }

        memcpy(nav_prev_s, s, sizeof(nav_prev_s));
        nav_prev_l2 = l2;
        nav_prev_r2 = r2;
        held_b = s[0];
    }

    if (hud_ok) last_bmode = bmode;

    /* Update renderer overlay: focus border in menu nav, optional crosshair ONLY if L3 toggled, nothing in match */
    if (!nav_in_gameplay && !nav_manual_cursor && nav_focus_idx >= 0 && nav_focus_idx < nav_count) {
        const NavWidget *w = &nav_widgets[nav_focus_idx];
        int hflags = 0;
        if (w->role == NAV_ROLE_CAROUSEL || w->role == NAV_ROLE_TILE_CAROUSEL)
            hflags |= NAV_HIGHLIGHT_CAROUSEL;
        if (w->vp_idx >= 0 && w->vp_idx < nav_vp_count) {
            if (nav_vps[w->vp_idx].has_below) hflags |= NAV_HIGHLIGHT_SCROLL_DN;
            if (nav_vps[w->vp_idx].has_above) hflags |= NAV_HIGHLIGHT_SCROLL_UP;
        }
        if (nav_flash_timer > 0.0f) hflags |= NAV_HIGHLIGHT_FLASH;
        fifa14_focus_rect_state(1, w->x0, w->y0, w->x1, w->y1, hflags);
    } else if (nav_in_gameplay && !nav_manual_cursor && aim.preview) {
        float r = 7.0f + 5.0f * aim.charge;
        fifa14_focus_rect_state(1, aim.tx-r, aim.ty-r, aim.tx+r, aim.ty+r,
                                aim.held ? NAV_HIGHLIGHT_FLASH : 0);
    } else {
        fifa14_focus_rect_state(0, 0.0f, 0.0f, 0.0f, 0.0f, 0);
    }
    if (show_cursor) show_cursor(nav_manual_cursor, cx, cy);
}
