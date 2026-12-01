/* test_glue.c — host tests for the shared QMK keymap layer (vim_glue.c +
 * vim_keymap_common.c) using qmk_stub.h.
 *
 * These tests exercise contracts that the pure engine tests cannot reach:
 * pipeline polarity, press/release pairing, modifier shadow timing, mouse
 * mode, Caps tap/hold and the myfn skeleton.  Test-only; no product code. */
#include "qmk_stub.h"
#include "emit.h" /* test helper: kv_emit_flush_now() */
#include "qmk-vim-fn/engine/include/kv.h"
#include "qmk-vim-fn/qmk/vim_glue.h"
#include "qmk-vim-fn/qmk/vim_keymap_common.h"

/* ---------------- host state ---------------- */
layer_state_t layer_state         = 0;
layer_state_t default_layer_state = 0;

static uint8_t s_mods;
uint8_t get_mods(void) { return s_mods; }
void    clear_mods(void) { s_mods = 0; }
void    set_mods(uint8_t m) { s_mods = m; }
void    register_mods(uint8_t m) { s_mods |= m; }
void    unregister_mods(uint8_t m) { s_mods &= (uint8_t)~m; }

#define REG_CAP 64
static uint16_t s_reg[REG_CAP];
static int      s_reg_n;

/* Physical keys whose press the pipeline let through to the host, plus the
 * orphan-key-up counter (mirrors test_glue_falsify.c, design §4.10 E3): a
 * physical release the pipeline lets through for a key whose physical press it
 * had consumed is an orphan.  Only feed_cfg() (used by the release-default
 * branch test) drives this; internal register/unregister calls are invisible. */
static uint16_t s_phys[REG_CAP];
static int      s_phys_n;
static int      s_orphan;

/* Cumulative number of register_code() calls per keycode (keycodes < 256).
 * A "tap" is register+unregister, which leaves reg_count() unchanged; this
 * counter lets a test tell a real tap apart from a silently dropped emit
 * (template copied from test_glue_falsify.c). */
#define HIT_CAP 256
static int s_hits[HIT_CAP];

/* Full 16-bit keycodes handed to tap_code16() (e.g. LSFT(KC_GRV) for Shift+Esc
 * ~).  The stub's tap_code16() only applies the low byte to the host, so the
 * high (modifier) bits are otherwise unobservable; recording the raw argument
 * preserves the existing host behaviour while allowing a content assertion. */
#define TAP16_CAP 64
static uint16_t s_tap16[TAP16_CAP];
static int      s_tap16_n;

void register_code(uint16_t kc) {
    if (IS_MODIFIER_KEYCODE(kc)) s_mods |= (uint8_t)(1u << (kc - KC_LCTL));
    if (kc < HIT_CAP) s_hits[kc]++;
    if (s_reg_n < REG_CAP) s_reg[s_reg_n++] = kc;
}
void unregister_code(uint16_t kc) {
    if (IS_MODIFIER_KEYCODE(kc)) s_mods &= (uint8_t)~(1u << (kc - KC_LCTL));
    for (int i = 0; i < s_reg_n; i++) {
        if (s_reg[i] == kc) { s_reg[i] = s_reg[--s_reg_n]; break; }
    }
}
void tap_code(uint16_t kc) { register_code(kc); unregister_code(kc); }
void tap_code16(uint16_t kc) {
    if (s_tap16_n < TAP16_CAP) s_tap16[s_tap16_n++] = kc;
    tap_code((uint16_t)(kc & 0xFF));
}

static uint32_t g_now;
uint16_t timer_read(void) { return (uint16_t)g_now; }
uint16_t timer_elapsed(uint16_t since) { return (uint16_t)((uint16_t)g_now - since); }
uint32_t timer_read32(void) { return g_now; }
uint32_t timer_elapsed32(uint32_t since) { return g_now - since; }

static int reg_count(uint16_t kc) {
    int n = 0;
    for (int i = 0; i < s_reg_n; i++) if (s_reg[i] == kc) n++;
    return n;
}

static void phys_add(uint16_t kc) { if (s_phys_n < REG_CAP) s_phys[s_phys_n++] = kc; }
static bool phys_take(uint16_t kc) {
    for (int i = 0; i < s_phys_n; i++) {
        if (s_phys[i] == kc) { s_phys[i] = s_phys[--s_phys_n]; return true; }
    }
    return false;
}

/* ---------------- test bookkeeping ---------------- */
static int g_pass, g_fail;
#define CHECK(cond)                                                        \
    do {                                                                   \
        if (cond) { g_pass++; }                                            \
        else { g_fail++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } \
    } while (0)
#define NOTE(...) do { printf("NOTE " __VA_ARGS__); } while (0)

/* ---------------- generic test cfg ---------------- */
static int  s_myfn_calls;
static bool s_fn_active;

static bool test_declared(uint16_t kc) {
    if (kc >= KC_F1 && kc <= KC_F12) return true;
    if (kc == KC_VOLD || kc == KC_VOLU) return true;
    if (kc == KC_SPC || kc == KC_CAPS || kc == KC_ESC) return true;
    if (kc == KC_T) return true;
    return false;
}
static bool test_myfn(uint16_t kc, bool pressed) {
    if (kc == KC_SPC) {          /* consume (e.g. a declared function key) */
        if (pressed) s_myfn_calls++;
        return true;
    }
    return false;                /* pass (e.g. F-keys) */
}

/* --- test-only callback state (hook_pre / link_ok / vim_set_enabled / order) --- */
static bool s_link_ok;
static bool test_link_ok(void) { return s_link_ok; }

static int  s_set_enabled_calls;
static bool s_set_enabled_last;
static void test_set_enabled(bool enabled) {
    s_set_enabled_calls++;
    s_set_enabled_last = enabled;
}

static int  s_hook_pre_calls;
static bool hook_pre_f1(uint16_t kc, keyrecord_t *r) {
    if (kc != KC_F1) return false;
    s_hook_pre_calls++;
    return r->event.pressed;     /* claim the press; release falls through */
}

/* hook_pre that claims BOTH edges of KC_T, to prove hook_process() deliberately
 * ignores a hook's release claim (design §4.12: releases are owned by the shared
 * press/release pairing table). */
static int  s_hook_both_calls;
static bool hook_pre_both(uint16_t kc, keyrecord_t *r) {
    (void)r;
    if (kc != KC_T) return false;
    s_hook_both_calls++;
    return true;
}

/* hook_pre that consumes the press of the MOUSE movement keys and Space.  Used
 * to reach their release-switch arms while s_move_reg[]/s_lbtn_timer are still
 * zero (the mouse FSM never saw a press).  The consumed press is paired by
 * hook_process() -> vim_glue_swallow(), so the matching release is swallowed by
 * the shared pairing table instead of leaking an orphan key-up. */
static bool hook_pre_mouse_own(uint16_t kc, keyrecord_t *r) {
    (void)r;
    switch (kc) {
        case KC_H:
        case KC_J:
        case KC_K:
        case KC_L:
        case KC_SPC:
            return true; /* claim both edges; hook_process() ignores the release */
        default:
            return false;
    }
}

/* Separate myfn used to prove pipeline ordering (hook_pre runs before myfn). */
static uint16_t s_ord_myfn_seen[16];
static int      s_ord_myfn_n;
static bool ord_declared(uint16_t kc) { return kc == KC_F1 || kc == KC_X; }
static bool ord_myfn(uint16_t kc, bool pressed) {
    if (pressed && s_ord_myfn_n < 16) s_ord_myfn_seen[s_ord_myfn_n++] = kc;
    return false;                /* pass */
}

/* Ordering probe: myfn (step 2) and hook_post_myfn (step 3) each stamp a shared
 * sequence counter so the test can prove step 3 runs after step 2. */
static int s_order_seq;
static int s_myfn_order_at;
static int s_post_order_at;
static int s_post_calls;
static bool order_myfn(uint16_t kc, bool pressed) {
    if (kc == KC_X && pressed) s_myfn_order_at = ++s_order_seq;
    return false;                /* declared key: pass to QMK */
}
static bool order_post(uint16_t kc, keyrecord_t *r) {
    (void)kc;
    if (r->event.pressed) {
        s_post_calls++;
        s_post_order_at = ++s_order_seq;
    }
    return false;                /* never consume */
}

static const vim_cfg_t g_cfg = {
    .fn_layer         = 4,
    /* Design §4.19 layer-based modes.  0xFF = legacy engine state machine:
     * these tests drive the engine directly (h/j/k/l arrive unmapped), so the
     * layer sync must be a no-op.  test_normal_layer_direct_mapped() opts in
     * with an explicit layer config. */
    .normal_layer     = 0xFF,
    .visual_layer     = 0xFF,
    .mouse_layer      = 0xFF,
    .shift_layer      = 0xFF,
    .ctrl_layer       = 0xFF,
    .trigger_kc       = TEST_TRIGGER_KC,
    .mod_win          = KC_RALT,
    .mod_mac          = KC_RGUI,
    .is_mac           = NULL,
    .link_ok          = NULL,
    .hold_ms          = 200,
    .shift_esc_enable = true,
    .led_index        = 0,
    .hook_pre         = NULL,
    .hook_post_myfn   = NULL, /* keyboard-specific post-myfn hooks are added per keyboard */
    .myfn_declared    = test_declared,
    .myfn             = test_myfn,
    .vim_set_enabled  = NULL,
    .shortcuts        = vim_default_shortcuts,
};

static bool pipeline_cfg(uint16_t kc, bool pressed, const vim_cfg_t *cfg) {
    keyrecord_t r = {0};
    r.event.pressed = pressed;
    return vim_pipeline_process(kc, &r, cfg);
}

static bool pipeline(uint16_t kc, bool pressed) {
    keyrecord_t r = {0};
    r.event.pressed = pressed;
    return vim_pipeline_process(kc, &r, &g_cfg);
}

/* pipeline + host emulation (mirrors test_glue_falsify.c): a passed press is
 * registered and tracked as physically down; a passed release of an untracked
 * key is an orphan key-up (design §4.10 E3). */
static bool feed_cfg(uint16_t kc, bool pressed, const vim_cfg_t *cfg) {
    bool pass = pipeline_cfg(kc, pressed, cfg);
    if (pressed) {
        if (pass) { register_code(kc); phys_add(kc); }
    } else if (pass) {
        if (!phys_take(kc)) s_orphan++;
        unregister_code(kc);
    }
    return pass;
}

static void reset_engine(void) {
    g_now = 1000;
    s_mods = 0;
    s_reg_n = 0;
    s_phys_n = 0;
    s_orphan = 0;
    s_tap16_n = 0;
    for (int i = 0; i < HIT_CAP; i++) s_hits[i] = 0;
    s_myfn_calls = 0;
    s_fn_active = false;
    s_link_ok = false;
    s_set_enabled_calls = 0;
    s_set_enabled_last = false;
    s_hook_pre_calls = 0;
    s_hook_both_calls = 0;
    s_ord_myfn_n = 0;
    s_order_seq = 0;
    s_myfn_order_at = 0;
    s_post_order_at = 0;
    s_post_calls = 0;
    layer_state = 0;
    default_layer_state = 0;
    /* ensure a previous test cannot leave mouse/Caps/grace state latched */
    vim_keymap_common_init(); /* resets shared statics + kv_init/enable/INSERT */
}

static void fn_on(void) { s_fn_active = true; layer_state = (1UL << 4); }
static void fn_off(void) { s_fn_active = false; layer_state = 0; }

/* vim_emit() is non-blocking (design §4.19.7): it registers the host key and
 * leaves the release to vim_glue_task() once VIM_TAP_GAP_MS has elapsed.  A
 * test that asserts on the *released* host state must advance the clock and
 * pump the task the way matrix_scan() does at 1 kHz. */
static void settle_tap(void) {
    g_now += VIM_TAP_GAP_MS + 1;
    vim_keymap_common_task(g_now);
}

/* vim 开关的唯一键盘入口 = Fn + Caps 单击（caps/readme.md §2）。 */
/* Fn+Caps is a plain QMK layer mapping now: the Fn layer's Caps position
 * emits VIM_TOGGLE, so the helper feeds that keycode directly. */
static void caps_toggle_vim(void) {
    fn_on();
    CHECK(pipeline(VIM_TOGGLE, true) == false);
    CHECK(pipeline(VIM_TOGGLE, false) == false);
    fn_off();
}

/* ================= tests ================= */

static void test_polarity_pairing(void) {
    /* non-vim key: pass on both edges */
    reset_engine();
    CHECK(pipeline(KC_Z, true) == true);
    CHECK(pipeline(KC_Z, false) == true);

    /* vim key in NORMAL: consumed on press.  The emitted host arrow is a tap
     * (held motion is gone: the mode layer maps h/j/k/l and QMK owns the
     * auto-repeat), so the press registers the arrow and the non-blocking
     * emitter releases it from vim_glue_task().  The physical release of a
     * consumed press stays swallowed by the pairing table. */
    reset_engine();
    kv_set_mode(KV_MODE_NORMAL);
    CHECK(pipeline(KC_H, true) == false);
    kv_emit_flush_now(); /* drain emit -> vim_emit() registers KC_LEFT */
    CHECK(reg_count(KC_LEFT) == 1);
    settle_tap();
    CHECK(reg_count(KC_LEFT) == 0);       /* released by vim_glue_task */
    CHECK(pipeline(KC_H, false) == false); /* consumed press -> release swallowed */

    /* Normal idle Esc: pass-through both edges */
    reset_engine();
    kv_set_mode(KV_MODE_NORMAL);
    CHECK(pipeline(KC_ESC, true) == true);
    CHECK(pipeline(KC_ESC, false) == true);

    /* pending d + Esc: consumed press; both releases paired */
    reset_engine();
    kv_set_mode(KV_MODE_NORMAL);
    CHECK(pipeline(KC_D, true) == false);
    CHECK(pipeline(KC_ESC, true) == false);
    CHECK(pipeline(KC_ESC, false) == false);
    CHECK(pipeline(KC_D, false) == false);

    /* Insert Esc (no grace window): swallowed, drops to NORMAL, no host Esc */
    reset_engine();
    CHECK(pipeline(KC_ESC, true) == false);
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    CHECK(pipeline(KC_ESC, false) == false);

    /* keymap-layer shortcuts now live in QMK combos / layer mappings; the
     * shared layer no longer consumes Space. */

    /* Shift+Esc (Insert): press changed to ~ and consumed; release paired */
    reset_engine();
    CHECK(pipeline(KC_LSFT, true) == true);   /* shadow records LSFT */
    CHECK(pipeline(KC_ESC, true) == false);   /* -> ~ , swallow */
    CHECK(pipeline(KC_ESC, false) == false);  /* paired release */
    CHECK(pipeline(KC_LSFT, false) == true);
}




/* design.md §4.12 / readme.md §1: Caps long press = momentary Normal, on
 * release return to the ORIGINAL mode.  Starting from VISUAL must return to
 * VISUAL. */
static void test_caps_long_from_visual(void) {
    reset_engine();
    kv_set_mode(KV_MODE_VISUAL);
    g_now = 2000;
    CHECK(pipeline(KC_CAPS, true) == false);
    g_now += 250;
    CHECK(pipeline(KC_CAPS, false) == false);
    if (kv_get_mode() != KV_MODE_VISUAL) {
        g_fail++;
        printf("FAIL %s:%d  Caps long from VISUAL: expected VISUAL, got mode=%d\n",
               __FILE__, __LINE__, (int)kv_get_mode());
    } else {
        g_pass++;
    }
}


/* Every Ctrl/Alt/GUI (both sides) exits MOUSE on press and is re-identified;
 * Shift (both sides) never exits.  Shift + a non-J/K key still exits via the
 * generic "other key" branch. */

/* A mode switch that happens while a non-blocking tap is still in flight must
 * not leave the host key stuck: vim_glue_task() keeps servicing the pending
 * release regardless of the new mode.  (Held motion is gone, so a mode switch
 * no longer has an arrow of its own to unregister.) */
static void test_mode_change_with_pending_tap(void) {
    reset_engine();
    kv_set_mode(KV_MODE_NORMAL);
    CHECK(pipeline(KC_H, true) == false);
    kv_emit_flush_now();
    CHECK(reg_count(KC_LEFT) == 1);   /* emitter still holds the tap */
    caps_toggle_vim();                /* Fn+Caps: 关 vim mid-tap */
    CHECK(kv_vim_enabled() == false);
    settle_tap();                     /* 1 kHz task releases the pending tap */
    CHECK(reg_count(KC_LEFT) == 0);
    caps_toggle_vim();                /* 再开：restart INSERT */
    CHECK(kv_vim_enabled() == true);
}

/* design §4.10 / readme §4: Shift+Esc is gated on kv_vim_enabled() inside
 * shift_esc_process() (the same gate shortcuts_process() uses).  With vim
 * disabled (mode left at INSERT) the combo must pass through unchanged. */
static void test_shift_esc_vim_off(void) {
    reset_engine();
    kv_disable();
    CHECK(pipeline(KC_LSFT, true) == true);
    if (pipeline(KC_ESC, true) != true) {
        g_fail++;
        printf("FAIL %s:%d  Shift+Esc with vim OFF: press consumed (expected pass)\n",
               __FILE__, __LINE__);
    } else {
        g_pass++;
    }
    CHECK(pipeline(KC_ESC, false) == true);
    CHECK(pipeline(KC_LSFT, false) == true);
}

/* Sample post-myfn hook: a chord (Ctrl+Alt+BSPC) consumes its press and (on
 * the release edge) its release, used as cfg->hook_post_myfn to reproduce the
 * press/release pairing contract through the real vim_pipeline_process(). */
static bool chord_hook(uint16_t keycode, keyrecord_t *record) {
    if (keycode == KC_BSPC && (get_mods() & MOD_BIT(KC_LCTL)) && (get_mods() & MOD_BIT(KC_LALT))) {
        if (record->event.pressed) tap_code(KC_DEL);
        return true;
    }
    return false;
}


/* Visual Esc and CAG handling (design §4.9 / §4.10).  Held motion is gone
 * (design §4.19): the mode layer maps h/j/k/l to host arrows and QMK owns
 * their press/release pairing, so the glue only ever *taps* an emitted arrow
 * (via the non-blocking vim_glue_task() release). */
static void test_visual_esc_and_cag(void) {
    /* Visual Esc: consumed, returns to NORMAL, release paired (no real Esc) */
    reset_engine();
    kv_set_mode(KV_MODE_NORMAL);
    CHECK(pipeline(KC_V, true) == false);
    CHECK(kv_get_mode() == KV_MODE_VISUAL);
    CHECK(pipeline(KC_ESC, true) == false);
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    CHECK(pipeline(KC_ESC, false) == false); /* paired: never a host Esc */

    /* testcase §9: Shift+Esc inside Visual exits (not swallowed dead).
     * Non-vim keys (here the LSFT modifier) pass through even in Visual
     * (design §4.10); the engine still sees Esc and exits Visual. */
    reset_engine();
    kv_set_mode(KV_MODE_NORMAL);
    CHECK(pipeline(KC_V, true) == false);
    CHECK(pipeline(KC_LSFT, true) == true);  /* non-vim: passes to QMK in Visual too */
    CHECK(pipeline(KC_ESC, true) == false);
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    CHECK(pipeline(KC_ESC, false) == false);
    CHECK(pipeline(KC_LSFT, false) == true); /* passed through */

    /* CAG (Ctrl/Alt/Gui) held: engine not fed, key passes through */
    reset_engine();
    kv_set_mode(KV_MODE_NORMAL);
    CHECK(pipeline(KC_LCTL, true) == true); /* shadow records Ctrl */
    CHECK(pipeline(KV_D, true) == true);    /* d not fed -> pass */
    CHECK(pipeline(KV_D, false) == true);
    CHECK(pipeline(KC_LCTL, false) == true);
}

/* CAG chords that are *not* a fresh bare NORMAL motion still reach the host
 * untouched.  With held motion deleted the bare h/j/k/l case is the layer's
 * job (test_normal_layer_direct_mapped), so only these passthrough contracts
 * remain in the glue. */
static void test_cag_passthrough(void) {
    /* A pending prefix still wins: `d` then Ctrl+h abandons the operator and
     * passes the chord to the host (no arrow tapped). */
    reset_engine();
    kv_set_mode(KV_MODE_NORMAL);
    CHECK(pipeline(KC_D, true) == false);     /* operator pending */
    CHECK(pipeline(KC_LCTL, true) == true);
    CHECK(pipeline(KC_H, true) == true);      /* passthrough, not a motion */
    CHECK(reg_count(KC_LEFT) == 0);
    CHECK(kv_pending() == false);             /* strict clear dropped `d` */
    CHECK(pipeline(KC_H, false) == true);
    CHECK(pipeline(KC_LCTL, false) == true);

    /* Insert + Ctrl is untouched: h is a plain letter, passes through. */
    reset_engine(); /* INSERT */
    CHECK(pipeline(KC_LCTL, true) == true);
    CHECK(pipeline(KC_H, true) == true);
    CHECK(reg_count(KC_LEFT) == 0);
    CHECK(pipeline(KC_H, false) == true);
    CHECK(pipeline(KC_LCTL, false) == true);

    /* Visual + GUI: not the bare-NORMAL case -> chord still passes through. */
    reset_engine();
    kv_set_mode(KV_MODE_VISUAL);
    CHECK(pipeline(KC_LGUI, true) == true);
    CHECK(pipeline(KC_H, true) == true);
    CHECK(reg_count(KC_LEFT) == 0);
    CHECK(pipeline(KC_H, false) == true);
    CHECK(pipeline(KC_LGUI, false) == true);
}

/* Design §4.19: each vim mode is a QMK layer.  vim_keymap_common_task() drives
 * the layer bits from the engine mode, and keys the NORMAL layer maps directly
 * (arrows, Home/End, Del, ...) are plain QMK actions: the glue must pass both
 * edges through so QMK owns press/release pairing and the OS auto-repeat. */
static void test_normal_layer_direct_mapped(void) {
    const uint8_t NORMAL_LAYER = 5;
    const uint8_t VISUAL_LAYER = 6;
    vim_cfg_t cfg = g_cfg;
    cfg.normal_layer = NORMAL_LAYER;
    cfg.visual_layer = VISUAL_LAYER;

    reset_engine();
    /* First dispatch installs cfg in the shared layer. */
    CHECK(pipeline_cfg(KC_F1, true, &cfg) == true);
    CHECK(pipeline_cfg(KC_F1, false, &cfg) == true);
    kv_set_mode(KV_MODE_NORMAL);
    vim_keymap_common_task(g_now);            /* sync: NORMAL layer on */
    CHECK(layer_state_cmp(layer_state, NORMAL_LAYER));
    CHECK(!layer_state_cmp(layer_state, VISUAL_LAYER));

    /* A bare h/j/k/l arrives here already mapped to KC_LEFT/KC_DOWN/...; the
     * glue passes it through and never taps a second copy of the arrow. */
    int left_hits = s_hits[KC_LEFT];
    CHECK(pipeline_cfg(KC_LEFT, true, &cfg) == true);
    CHECK(pipeline_cfg(KC_LEFT, false, &cfg) == true);
    CHECK(pipeline_cfg(KC_DOWN, true, &cfg) == true);
    CHECK(pipeline_cfg(KC_DOWN, false, &cfg) == true);
    CHECK(s_hits[KC_LEFT] == left_hits);      /* engine did not re-emit it */
    CHECK(pipeline_cfg(KC_HOME, true, &cfg) == true);
    CHECK(pipeline_cfg(KC_HOME, false, &cfg) == true);

    /* A key the engine must parse still goes to the engine (not direct-mapped):
     * `d` is a custom VIM_* keycode on the layer, never a plain pass-through. */
    CHECK(pipeline_cfg(VIM_D, true, &cfg) == false);

    /* Mode switch moves the layer bits: both are idempotent and exclusive. */
    kv_set_mode(KV_MODE_VISUAL);
    vim_keymap_common_task(g_now);
    CHECK(!layer_state_cmp(layer_state, NORMAL_LAYER));
    CHECK(layer_state_cmp(layer_state, VISUAL_LAYER));
    kv_set_mode(KV_MODE_NORMAL);
    vim_keymap_common_task(g_now);
    CHECK(layer_state_cmp(layer_state, NORMAL_LAYER));
    CHECK(!layer_state_cmp(layer_state, VISUAL_LAYER));

    /* vim off: the vim mode layer is released. */
    kv_disable();
    vim_keymap_common_task(g_now);
    CHECK(!layer_state_cmp(layer_state, NORMAL_LAYER));
    CHECK(!layer_state_cmp(layer_state, VISUAL_LAYER));
}


/* ================= added coverage ================= */

/* Tap the mouse trigger key and report whether MOUSE was entered. */
static bool mouse_tap(void) {
    bool a = pipeline(TEST_TRIGGER_KC, true);
    bool b = pipeline(TEST_TRIGGER_KC, false);
    return a == false && b == false && kv_get_mode() == KV_MODE_MOUSE;
}

/* design §4.9 task must early-return when no cfg has been seen yet (s_cfg is
 * only assigned by vim_pipeline_process).  Runs first in main, before any
 * pipeline call leaves s_cfg non-NULL. */
static void test_task_null_cfg_guard(void) {
    vim_glue_init();
    vim_keymap_common_task(1234); /* must not dereference a NULL s_cfg */
    vim_keymap_common_task(9999);
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(reg_count(MS_BTN1) == 0);
    CHECK(reg_count(KC_RALT) == 0);
}

/* design §4.10 / §4.12: shared timer helper guards a zero timer_read() and a
 * zero start never counts as elapsed. */
static void test_timer_helpers(void) {
    reset_engine();
    g_now = 0;
    CHECK(vim_timer_start() == 1);            /* t ? t : 1 zero guard */
    g_now = 1000;
    CHECK(vim_timer_start() == 1000);
    CHECK(vim_timer_elapsed(1000, 200) == false);
    g_now = 1199;
    CHECK(vim_timer_elapsed(1000, 200) == false);  /* hold_ms - 1 */
    g_now = 1200;
    CHECK(vim_timer_elapsed(1000, 200) == true);   /* exactly hold_ms */
    CHECK(vim_timer_elapsed(0, 1) == false);       /* start == 0 -> never */
}

/* design §4.9: the pointer/wheel/button half of the mouse FSM that the existing
 * test_mouse() did not cover (K/L/Enter/plain-and-long Space + force-release). */

/* design §4.9: mouse_link_ok() gates entry (cfg->link_ok). */

/* design §4.9: with vim OFF the trigger must still be owned (consumed on both
 * edges) but must never enter MOUSE.  Polarity note: mouse_process() returning
 * true = consumed => vim_pipeline_process() returns false. */

/* design §4.9: MOUSE restores the exact mode it was entered from (not only
 * INSERT/NORMAL, which test_mouse() covered). */

/* design §4.9: a trigger release with no live hold timer (s_mouse_timer == 0)
 * is a consumed no-op and must not toggle MOUSE. */

/* design §4.10 / readme §4: Shift+Esc (Insert only) => ~ / `, gated on vim and
 * on cfg->shift_esc_enable, and never in a CAG combo. */

/* fn_layer_active() reads (layer_state | default_layer_state); the fn layer may
 * be the active default layer with no momentary layer_state bit set. */

/* cfg->myfn_declared == NULL: every key under Fn is treated as undeclared and
 * swallowed; cfg->myfn() is never dispatched. */

/* cfg->vim_set_enabled != NULL: the callback owns the switch; the shared layer
 * must call it with the inverse of kv_vim_enabled() and not touch the engine. */

/* cfg->hook_pre: runs before myfn (a press it consumes never reaches myfn) and
 * its consumed press is owned by the shared pairing table on release. */



/* caps/readme.md + caps/design.md §3: Caps tap keeps the keyboard's existing
 * short-press semantics; Caps hold enters the Caps mode and never changes the
 * vim mode.  (Detailed mapping cases live in test_rgb.c.) */
static bool sim_held(uint16_t kc) {
    /* add_mods() takes a MOD_BIT_* mask (not KC_LCTL), so modifiers have to be
     * checked against s_mods; plain keys go through s_reg unchanged. */
    if (kc >= KC_LCTL && kc <= KC_RGUI) {
        uint8_t bit = (uint8_t)(1u << (kc - KC_LCTL));
        return (s_mods & bit) != 0;
    }
    for (int i = 0; i < s_reg_n; i++)
        if (s_reg[i] == kc) return true;
    return false;
}


/* caps/testcase.md「拦截优先」：Caps 模式**激活中**，按下一个 **myfn 已声明**的键，
 * 必须由 Caps 模块接管（发成 `Ctrl+<key>`），且**绝不进入 myfn 分发**。
 *
 * 组合的构造：`Fn` 已按住时按 `Caps` 是"开关 vim"而不是进入模式
 * （caps/design.md §3：`caps_armed = !fn_layer_active()`），所以"myfn 层激活 + Caps 模式激活"
 * 只能**先按 Caps 进模式、再按住 Fn**；此时 `myfn_process()` 的条件（层激活 + 已声明）已满足，
 * 若 Caps 拦截不是"优先"，该键就会落到 myfn。 */

/* design §4.12: vim_keymap_common_task() long-press timing for the mouse
 * trigger — below the threshold no modifier, at/above it one registration, and
 * an already-held trigger is never re-registered. */

/* design §4.12 / fn readme §3: every QK layer-key flavour (MO() is already
 * covered by test_myfn_skeleton) is exempt under Fn on BOTH edges — 
 * vim_is_layer_key() must report true and the pipeline must pass it so QMK can
 * latch the layer (a layer key must never be swallowed by myfn). */
static void test_layer_key_exempt(void) {
    const uint16_t keys[] = {LT(1, KC_A), LM(1, MOD_BIT_LCTRL), TT(1), OSL(1)};
    for (unsigned i = 0; i < sizeof(keys) / sizeof(keys[0]); i++) {
        reset_engine();
        fn_on();
        CHECK(vim_is_layer_key(keys[i]) == true);
        CHECK(pipeline(keys[i], true) == true);
        CHECK(pipeline(keys[i], false) == true);
        fn_off();
    }

    /* (c5) Each IS_QK_* predicate must select exactly its own layer-key flavour,
     * otherwise vim_is_layer_key()'s corresponding arm is unreachable.  The
     * stub previously used 0xF000 for IS_QK_LAYER_MOD (which also swallowed
     * TT(1) = 0x5801) and 0xFF00 for IS_QK_ONE_SHOT_LAYER (which never matched
     * OSL(l)); assert both the positive arm and the absence of cross-hits. */
    CHECK(IS_QK_LAYER_TAP(LT(1, KC_A)) == true);
    CHECK(IS_QK_LAYER_MOD(LM(1, MOD_BIT_LCTRL)) == true);
    CHECK(IS_QK_LAYER_TAP_TOGGLE(TT(1)) == true);
    CHECK(IS_QK_ONE_SHOT_LAYER(OSL(1)) == true);
    /* No cross-hits: the old masks let LAYER_MOD claim TT, and LAYER_TAP /
     * LAYER_TAP_TOGGLE / ONE_SHOT_LAYER never claimed each other. */
    CHECK(IS_QK_LAYER_MOD(TT(1)) == false);
    CHECK(IS_QK_LAYER_TAP_TOGGLE(OSL(1)) == false);
    CHECK(IS_QK_LAYER_TAP(LM(1, MOD_BIT_LCTRL)) == false);
    CHECK(IS_QK_LAYER_TAP(TT(1)) == false);
    CHECK(IS_QK_LAYER_TAP_TOGGLE(LT(1, KC_A)) == false);
    CHECK(IS_QK_ONE_SHOT_LAYER(LT(1, KC_A)) == false);

    /* (c5-v) The MO/LT/LM/TT/OSL arms of vim_is_layer_key() are a short-circuit
     * `||` chain; an arm is only *reachable* if every earlier predicate is false
     * for the key it is supposed to recognise.  Assert each arm's own positive
     * AND that all earlier arms reject it, so no arm can be dead.  The OSL arm
     * was the regression: with the old masks OSL(1)=0x5281 was claimed by both
     * IS_QK_MOMENTARY (0x5281 & 0xFF00 == 0x5200) and IS_QK_LAYER_MOD
     * (0x5281 & 0xF800 == 0x5000), so vim_is_layer_key() never needed the OSL
     * predicate.  OSL(1) must be the ONLY flavour that matches. */
    const uint16_t osl = OSL(1);
    CHECK(IS_QK_MOMENTARY(MO(4)) == true);
    CHECK(IS_QK_LAYER_TAP(LT(1, KC_A)) == true);
    CHECK(IS_QK_LAYER_MOD(LM(1, MOD_BIT_LCTRL)) == true);
    CHECK(IS_QK_LAYER_TAP_TOGGLE(TT(1)) == true);
    CHECK(IS_QK_ONE_SHOT_LAYER(osl) == true);

    /* MO arm: first in the chain, no earlier predicate. */
    CHECK(IS_QK_LAYER_TAP(MO(4)) == false);
    CHECK(IS_QK_LAYER_MOD(MO(4)) == false);
    CHECK(IS_QK_LAYER_TAP_TOGGLE(MO(4)) == false);
    CHECK(IS_QK_ONE_SHOT_LAYER(MO(4)) == false);

    /* LT arm: only MOMENTARY precedes it. */
    CHECK(IS_QK_MOMENTARY(LT(1, KC_A)) == false);

    /* LM arm: MOMENTARY + LAYER_TAP precede it. */
    CHECK(IS_QK_MOMENTARY(LM(1, MOD_BIT_LCTRL)) == false);
    CHECK(IS_QK_LAYER_TAP(LM(1, MOD_BIT_LCTRL)) == false);
    CHECK(IS_QK_LAYER_TAP_TOGGLE(LM(1, MOD_BIT_LCTRL)) == false);
    CHECK(IS_QK_ONE_SHOT_LAYER(LM(1, MOD_BIT_LCTRL)) == false);

    /* TT arm: MOMENTARY + LAYER_TAP + LAYER_MOD precede it (the old 0xF000
     * LAYER_MOD mask used to steal it). */
    CHECK(IS_QK_MOMENTARY(TT(1)) == false);
    CHECK(IS_QK_LAYER_TAP(TT(1)) == false);
    CHECK(IS_QK_LAYER_MOD(TT(1)) == false);
    CHECK(IS_QK_ONE_SHOT_LAYER(TT(1)) == false);

    /* OSL arm is isolated: every other flavour must reject OSL(1). */
    CHECK(IS_QK_MOMENTARY(osl) == false);
    CHECK(IS_QK_LAYER_TAP(osl) == false);
    CHECK(IS_QK_LAYER_MOD(osl) == false);
    CHECK(IS_QK_LAYER_TAP_TOGGLE(osl) == false);
    CHECK(IS_QK_TO(osl) == false);
    CHECK(IS_QK_TOGGLE_LAYER(osl) == false);
    CHECK(IS_QK_DEF_LAYER(osl) == false);
    CHECK(vim_is_layer_key(osl) == true); /* reached via the OSL arm alone */

    /* G8: the TO/TG/DF arms of vim_is_layer_key() must be reachable.  First
     * prove the stub's new ranges are not shadowed by the earlier IS_QK_*
     * predicates (otherwise the TO/TG/DF branch would be dead code). */
    CHECK(IS_QK_TO(TO(4)) == true);
    CHECK(IS_QK_TOGGLE_LAYER(TG(4)) == true);
    CHECK(IS_QK_DEF_LAYER(DF(4)) == true);
    CHECK(IS_QK_MOMENTARY(TO(4)) == false);
    CHECK(IS_QK_LAYER_TAP(TO(4)) == false);
    CHECK(IS_QK_LAYER_MOD(TO(4)) == false);
    CHECK(IS_QK_LAYER_TAP_TOGGLE(TO(4)) == false);
    CHECK(IS_QK_ONE_SHOT_LAYER(TO(4)) == false);
    CHECK(IS_QK_MOMENTARY(TG(4)) == false);
    CHECK(IS_QK_LAYER_TAP(TG(4)) == false);
    CHECK(IS_QK_LAYER_MOD(TG(4)) == false);
    CHECK(IS_QK_LAYER_TAP_TOGGLE(TG(4)) == false);
    CHECK(IS_QK_ONE_SHOT_LAYER(TG(4)) == false);
    CHECK(IS_QK_MOMENTARY(DF(4)) == false);
    CHECK(IS_QK_LAYER_TAP(DF(4)) == false);
    CHECK(IS_QK_LAYER_MOD(DF(4)) == false);
    CHECK(IS_QK_LAYER_TAP_TOGGLE(DF(4)) == false);
    CHECK(IS_QK_ONE_SHOT_LAYER(DF(4)) == false);

    /* Same exempt contract as MO/LT/LM/TT/OSL: recognised and passed on both
     * edges so QMK can latch the layer. */
    const uint16_t to_tg_df[] = {TO(4), TG(4), DF(4)};
    for (unsigned i = 0; i < sizeof(to_tg_df) / sizeof(to_tg_df[0]); i++) {
        reset_engine();
        fn_on();
        CHECK(vim_is_layer_key(to_tg_df[i]) == true);
        CHECK(pipeline(to_tg_df[i], true) == true);
        CHECK(pipeline(to_tg_df[i], false) == true);
        fn_off();
    }
}

/* design §4.12 hook_process(): a hook may consume a press, but its claim to
 * consume the *release* is deliberately ignored — releases are governed solely
 * by the shared press/release pairing table. */

/* design §4.9 mouse_process() release default: a non-mouse key whose press was
 * consumed by a pre-hook never exits MOUSE, so its release reaches the mouse
 * release switch's default arm (not consumed there, then paired by step 8 — no
 * orphan key-up). */

/* (a1) design §4.9 mouse_process() L184: the "above the modifier range" arm of
 * IS_MODIFIER_KEYCODE().  A key >= KC_LCTL but > KC_RGUI (here MO(4)=0x5204) is
 * not a modifier, so it takes the generic "other key" branch: exit MOUSE and
 * re-identify the key in the entry mode (the layer key then passes to QMK). */

/* (a2) design §4.9: the four release arms whose s_move_reg[MV_*] is still zero.
 * Enter MOUSE, let a pre-hook consume each movement key's press (so the mouse
 * FSM never stores a registration), then release it: the release switch hits
 * the `if (s_move_reg[...])` false arm, returns "not consumed", and step 8's
 * pairing table swallows the paired release.  No host axis is ever touched and
 * no orphan key-up escapes. */

/* (a3) design §4.9 mouse_process() L263-271: releasing Space with no live hold
 * timer (s_lbtn_timer == 0) takes the `else if (s_lbtn_timer)` false arm and
 * must not emit a left-click tap. */

/* (a4) design §4.9 mouse_process() L161: the `if (s_mouse_mod_reg)` false arm
 * when neither Win nor Mac modifier is configured (mod_win == mod_mac == 0).
 * Not a real keyboard cfg, but constructible: a long-press records 0 as the
 * registered code, so release must skip the unregister and still not toggle. */

/* design §4.9: once the Space long-press has registered MS_BTN1 (s_lbtn_held),
 * vim_keymap_common_task() must never register it again while the key is held. */

/* G5 — design §4.9: the H press/release pairing inside MOUSE.  Pressing H
 * registers the host pointer-left; releasing H unregisters exactly it, stays in
 * MOUSE, and is swallowed by the shared pairing table (so QMK never receives an
 * orphan key-up for a press it never saw). */

/* G7 — design §4.9/§4.12: the Space long-press inside MOUSE registers nothing
 * below hold_ms; at/after the threshold task() holds MS_BTN1 (drag). */

/* design §4.10: Shift+Esc is hijacked only in INSERT.  In NORMAL the ~/` combo
 * is skipped; the Esc then takes the shared Esc-toggle path (real Esc back to
 * INSERT) and no ~ / ` is emitted. */
static void test_shift_esc_normal_passthrough(void) {
    reset_engine();
    kv_set_mode(KV_MODE_NORMAL);
    int grv_before = s_hits[KC_GRV];
    CHECK(pipeline(KC_LSFT, true) == true);
    CHECK(pipeline(KC_ESC, true) == true);       /* NORMAL idle -> real Esc, to INSERT */
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(s_hits[KC_GRV] == grv_before);
    CHECK(pipeline(KC_ESC, false) == true);
    CHECK(pipeline(KC_LSFT, false) == true);
}

/* design §4.12 / test_caps_long_from_visual: Caps long press restores the exact
 * entry mode; from VISUAL_LINE it must return to VISUAL_LINE. */
static void test_caps_long_from_visual_line(void) {
    reset_engine();
    kv_set_mode(KV_MODE_VISUAL_LINE);
    g_now = 2000;
    CHECK(pipeline(KC_CAPS, true) == false);
    g_now += 250;
    CHECK(pipeline(KC_CAPS, false) == false);
    CHECK(kv_get_mode() == KV_MODE_VISUAL_LINE);
}

/* design §2.1: the `/` -> Ctrl+F shortcut requires no Shift; a physically held
 * Shift must disable it (mods_req == 0 => no masked modifier may be down). */

/* design §4.12: pipeline steps are ordered myfn (2) before hook_post_myfn (3).
 * A declared key myfn passes must still reach the post hook; a key myfn
 * consumes must never reach it. */

/* ================= Esc toggle + grace window ================= */

/* INSERT with no window: Esc is swallowed and drops to NORMAL (no host Esc). */
static void test_esc_insert_no_window(void) {
    reset_engine(); /* INSERT, no grace window */
    CHECK(pipeline(KC_ESC, true) == false);
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    CHECK(pipeline(KC_ESC, false) == false);
}

/* NORMAL idle Esc: real Esc and back to INSERT, opening the grace window. */
static void test_esc_normal_to_insert(void) {
    reset_engine();
    kv_set_mode(KV_MODE_NORMAL);
    CHECK(pipeline(KC_ESC, true) == true);     /* passes -> host Esc */
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(pipeline(KC_ESC, false) == true);
}

/* Grace window: within 3 s of a Normal->Insert Esc, Insert Esc stays a real
 * Esc (and resets the window); past 3 s it toggles to NORMAL again. */
static void test_esc_grace_window(void) {
    reset_engine();
    kv_set_mode(KV_MODE_NORMAL);
    g_now = 1000;
    CHECK(pipeline(KC_ESC, true) == true);     /* open window at t=1000 */
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(pipeline(KC_ESC, false) == true);

    /* 2999 ms later: still in window -> real Esc, stays INSERT.  §4.13 moved the
     * decision to the release, so the press is now withheld (returns false) and
     * the short tap is rebuilt as a real host Esc on the release. */
    g_now = 1000 + 2999;
    CHECK(pipeline(KC_ESC, true) == false);    /* press withheld for the 200 ms decision */
    CHECK(kv_get_mode() == KV_MODE_INSERT);    /* mode unchanged until the release */
    CHECK(pipeline(KC_ESC, false) == false);   /* short: real Esc rebuilt, window reset */
    CHECK(kv_get_mode() == KV_MODE_INSERT);

    /* exactly 3000 ms after the reset: window expired -> swallow, NORMAL */
    g_now += 3000;
    CHECK(pipeline(KC_ESC, true) == false);
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    CHECK(pipeline(KC_ESC, false) == false);
}

/* Entering INSERT another way (Caps enable) grants no window. */
static void test_esc_no_window_other_paths(void) {
    reset_engine();
    kv_disable();
    caps_toggle_vim();                          /* Fn+Caps: 重新开启 vim -> INSERT */
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    /* No window: Esc immediately toggles to NORMAL. */
    CHECK(pipeline(KC_ESC, true) == false);
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    CHECK(pipeline(KC_ESC, false) == false);
}

/* ================= Esc long press (design §4.13) ================= */

/* Normal idle Esc: real host Esc + back to INSERT with the 3 s window open.
 * Leaves the engine in INSERT with the window stamped at the current g_now. */
static void open_grace_window(void) {
    kv_set_mode(KV_MODE_NORMAL);
    CHECK(feed_cfg(KC_ESC, true, &g_cfg) == true);
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(feed_cfg(KC_ESC, false, &g_cfg) == true);
    CHECK(vim_insert_flash());
}

/* ① window open + hold >= 200 ms: NORMAL and the host receives nothing; the
 * window is cleared.  The threshold is fixed at exactly 200 ms (>= counts). */
static void test_esc_long_press_in_window(void) {
    reset_engine();
    g_now = 5000;
    open_grace_window();
    int hits = s_hits[KC_ESC];

    /* 199 ms hold: still a short tap -> the real Esc is rebuilt on the release. */
    g_now += 199;
    CHECK(feed_cfg(KC_ESC, true, &g_cfg) == false);   /* press withheld */
    CHECK(s_hits[KC_ESC] == hits);                    /* nothing emitted yet */
    g_now += 199;
    CHECK(feed_cfg(KC_ESC, false, &g_cfg) == false);  /* paired release */
    CHECK(s_hits[KC_ESC] == hits + 1);                /* 199 ms = short: real Esc */
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(s_orphan == 0);

    /* exactly 200 ms hold: long press -> NORMAL, host receives nothing. */
    hits = s_hits[KC_ESC];
    g_now += 100;
    CHECK(feed_cfg(KC_ESC, true, &g_cfg) == false);
    CHECK(s_hits[KC_ESC] == hits);
    g_now += 200;                                     /* now - press == 200 ms */
    CHECK(feed_cfg(KC_ESC, false, &g_cfg) == false);
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    CHECK(s_hits[KC_ESC] == hits);                    /* host got nothing */
    CHECK(!vim_insert_flash());                       /* window cleared */
    CHECK(s_orphan == 0);
}

/* ② window open + short tap: real host Esc still reaches the host and the
 * window is reset — unchanged behaviour, only the emission moved to release. */
static void test_esc_short_tap_in_window(void) {
    reset_engine();
    g_now = 5000;
    open_grace_window();
    int hits = s_hits[KC_ESC];

    g_now += 50;
    CHECK(feed_cfg(KC_ESC, true, &g_cfg) == false);   /* press withheld */
    CHECK(s_hits[KC_ESC] == hits);
    g_now += 50;                                      /* 50 ms hold */
    CHECK(feed_cfg(KC_ESC, false, &g_cfg) == false);  /* consumed release */
    CHECK(s_hits[KC_ESC] == hits + 1);                /* real Esc rebuilt for host */
    CHECK(reg_count(KC_ESC) == 0);                    /* a tap, not a held key */
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(vim_insert_flash());                        /* window reset at t=5100 */

    g_now += 2999;
    CHECK(vim_insert_flash());                        /* still inside the reset window */
    g_now += 1;
    CHECK(!vim_insert_flash());                       /* 3000 ms after reset: gone */
    CHECK(s_orphan == 0);
}

/* ③ no window + short press: swallowed immediately -> NORMAL with no delay for
 * the long-press decision, and the matching release is paired and silent. */
static void test_esc_no_window_immediate(void) {
    reset_engine();                                   /* INSERT, no window */
    int hits = s_hits[KC_ESC];

    CHECK(feed_cfg(KC_ESC, true, &g_cfg) == false);   /* swallowed at once */
    CHECK(kv_get_mode() == KV_MODE_NORMAL);           /* not delayed */
    CHECK(s_hits[KC_ESC] == hits);                    /* nothing to the host */
    g_now += 1000;                                    /* even held "long" ... */
    CHECK(feed_cfg(KC_ESC, false, &g_cfg) == false);  /* ... release stays paired */
    CHECK(kv_get_mode() == KV_MODE_NORMAL);           /* and emits nothing */
    CHECK(s_hits[KC_ESC] == hits);
    CHECK(s_orphan == 0);
}

/* (a) Another key pressed during the hold does not cancel the pending long
 * press (design §4.13 决策 a): the hold keeps counting wall-clock time. */
static void test_esc_hold_other_key_no_cancel(void) {
    reset_engine();
    g_now = 5000;
    open_grace_window();
    int hits = s_hits[KC_ESC];

    g_now += 10;
    CHECK(feed_cfg(KC_ESC, true, &g_cfg) == false);   /* hold starts, withheld */
    g_now += 10;
    CHECK(feed_cfg(KC_A, true, &g_cfg) == true);      /* typing still passes through */
    CHECK(feed_cfg(KC_A, false, &g_cfg) == true);
    CHECK(kv_get_mode() == KV_MODE_INSERT);           /* still typing */

    g_now += 200;                                     /* 210 ms since the Esc press */
    CHECK(feed_cfg(KC_ESC, false, &g_cfg) == false);
    CHECK(kv_get_mode() == KV_MODE_NORMAL);           /* the hold still became long */
    CHECK(s_hits[KC_ESC] == hits);                    /* host got no Esc */
    CHECK(s_orphan == 0);
}

/* (b) vim disabled between press and release: the pending decision is dropped,
 * the release is still consumed by the pairing table (no orphan) and nothing is
 * emitted (design §4.13 决策 b). */
static void test_esc_hold_vim_disabled_mid_hold(void) {
    reset_engine();
    g_now = 5000;
    open_grace_window();
    int hits = s_hits[KC_ESC];

    g_now += 10;
    CHECK(feed_cfg(KC_ESC, true, &g_cfg) == false);   /* withheld */
    caps_toggle_vim();                                /* vim off mid-hold */
    CHECK(!kv_vim_enabled());

    g_now += 300;                                     /* well past the threshold */
    CHECK(feed_cfg(KC_ESC, false, &g_cfg) == false);  /* still consumed: no orphan */
    CHECK(s_hits[KC_ESC] == hits);                    /* nothing emitted */
    CHECK(s_orphan == 0);
}

/* ⑤ CAG / Visual / pending-NORMAL Esc are untouched by the §4.13 hold path. */
static void test_esc_long_press_untouched_paths(void) {
    /* CAG (Ctrl+Esc) in INSERT: neither edge dies in esc_process — a real
     * Ctrl+Esc reaches the host no matter how long it is held. */
    reset_engine();
    int hits = s_hits[KC_ESC];
    CHECK(feed_cfg(KC_LCTL, true, &g_cfg) == true);
    CHECK(feed_cfg(KC_ESC, true, &g_cfg) == true);
    CHECK(s_hits[KC_ESC] == hits + 1);
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    g_now += 500;                                     /* long hold changes nothing */
    CHECK(feed_cfg(KC_ESC, false, &g_cfg) == true);
    CHECK(feed_cfg(KC_LCTL, false, &g_cfg) == true);
    CHECK(s_orphan == 0);

    /* Visual Esc: the engine exits to NORMAL and emits nothing. */
    reset_engine();
    kv_set_mode(KV_MODE_VISUAL);
    hits = s_hits[KC_ESC];
    CHECK(feed_cfg(KC_ESC, true, &g_cfg) == false);
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    g_now += 500;                                     /* long hold: still silent */
    CHECK(feed_cfg(KC_ESC, false, &g_cfg) == false);
    CHECK(s_hits[KC_ESC] == hits);
    CHECK(s_orphan == 0);

    /* NORMAL with a pending prefix/operator: Esc cancels it, nothing emitted. */
    reset_engine();
    kv_set_mode(KV_MODE_NORMAL);
    CHECK(feed_cfg(KC_D, true, &g_cfg) == false);     /* pending operator */
    hits = s_hits[KC_ESC];
    CHECK(feed_cfg(KC_ESC, true, &g_cfg) == false);
    g_now += 500;                                     /* long hold: still silent */
    CHECK(feed_cfg(KC_ESC, false, &g_cfg) == false);
    CHECK(s_hits[KC_ESC] == hits);
    CHECK(s_orphan == 0);
}

/* ================= Right Shift lazy send ================= */

static bool lshift_down(void) { return (get_mods() & MOD_BIT_LSHIFT) != 0; }

/* RShift alone: never registered, both edges consumed, no lone Shift. */
static void test_rshift_alone_silent(void) {
    reset_engine(); /* INSERT */
    CHECK(pipeline(KC_RSFT, true) == false);   /* swallowed */
    CHECK(!lshift_down());                     /* no lazy Shift yet */
    CHECK(pipeline(KC_RSFT, false) == false);  /* paired release */
    CHECK(!lshift_down());
    CHECK(s_orphan == 0);
}

/* RShift+a in INSERT: host gets Shift+a (A), never a lone Shift. */
static void test_rshift_letter_uppercase(void) {
    reset_engine(); /* INSERT */
    CHECK(pipeline(KC_RSFT, true) == false);
    CHECK(!lshift_down());
    CHECK(pipeline(KC_A, true) == true);       /* passes (a) with lazy Shift added */
    CHECK(lshift_down());                      /* lazily asserted */
    CHECK(pipeline(KC_A, false) == true);
    CHECK(lshift_down());                      /* still held for the combo */
    CHECK(pipeline(KC_RSFT, false) == false);
    CHECK(!lshift_down());                     /* dropped on RShift release */
    CHECK(s_orphan == 0);
}

/* RShift + Ctrl + C: lazy Shift adds to the chord -> Ctrl+Shift+C. */
static void test_rshift_with_ctrl(void) {
    reset_engine(); /* INSERT */
    CHECK(pipeline(KC_RSFT, true) == false);
    CHECK(pipeline(KC_LCTL, true) == true);    /* modifier passes, no lazy yet */
    CHECK(!lshift_down());
    CHECK(pipeline(KC_C, true) == true);       /* Ctrl+C with lazy Shift */
    CHECK(lshift_down());
    CHECK(pipeline(KC_C, false) == true);
    CHECK(pipeline(KC_LCTL, false) == true);
    CHECK(pipeline(KC_RSFT, false) == false);
    CHECK(!lshift_down());
}

/* Modifiers / Esc / layer keys are exempt: RShift never wraps them. */
static void test_rshift_exempt_keys(void) {
    reset_engine(); /* INSERT */
    CHECK(pipeline(KC_RSFT, true) == false);
    CHECK(pipeline(KC_LALT, true) == true);    /* modifier: exempt */
    CHECK(!lshift_down());
    CHECK(pipeline(KC_LALT, false) == true);
    CHECK(pipeline(KC_RSFT, false) == false);
    CHECK(!lshift_down());
}

/* If the physical Left Shift is already held, RShift must not steal/undo it:
 * releasing RShift must leave the physical LShift intact. */
static void test_rshift_lshift_coexist(void) {
    reset_engine(); /* INSERT */
    CHECK(pipeline(KC_LSFT, true) == true);    /* physical LShift: passes */
    register_code(KC_LSFT);                    /* QMK registers it on the host */
    CHECK(lshift_down());
    CHECK(pipeline(KC_RSFT, true) == false);   /* RShift swallowed */
    CHECK(pipeline(KC_A, true) == true);       /* Shift+a: LShift already suffices */
    CHECK(lshift_down());
    CHECK(pipeline(KC_A, false) == true);
    CHECK(pipeline(KC_RSFT, false) == false);  /* must NOT drop the physical LShift */
    CHECK(lshift_down());
    unregister_code(KC_LSFT);
    CHECK(pipeline(KC_LSFT, false) == true);   /* physical LShift up */
    CHECK(!lshift_down());
}

/* With vim off, Right Shift is an ordinary modifier. */
static void test_rshift_normal_when_vim_off(void) {
    reset_engine();
    kv_disable();
    CHECK(pipeline(KC_RSFT, true) == true);    /* passes as a normal modifier */
    CHECK(pipeline(KC_RSFT, false) == true);
}

/* AUDIT GAP (mutation V08) — vim_glue.c rshift_exempt(): Esc must never be
 * wrapped by the lazy Left Shift.  A NORMAL-idle Esc is a real host Esc; with
 * RShift physically held the lazy Shift must stay off.  test_rshift_exempt_keys
 * only covers a modifier key (LALT), so dropping KC_ESC from the exemption
 * survives. */
static void test_rshift_esc_exempt(void) {
    reset_engine();
    kv_set_mode(KV_MODE_NORMAL);
    CHECK(pipeline(KC_RSFT, true) == false);    /* RShift swallowed */
    CHECK(pipeline(KC_ESC, true) == true);      /* real host Esc */
    CHECK((get_mods() & MOD_BIT_LSHIFT) == 0);  /* mutation asserts lazy Shift */
    CHECK(pipeline(KC_ESC, false) == true);
    CHECK(pipeline(KC_RSFT, false) == false);
    CHECK(!lshift_down());
}

/* AUDIT GAP (mutation V25) — vim_glue.c vim_glue_release_all(): a mode/enable
 * transition while the lazy Right-Shift Left-Shift is asserted must unregister
 * it, or the host Shift sticks forever.  test_release_all_motion only covers
 * the arrow axes. */
static void test_release_all_lazy_rshift(void) {
    reset_engine();                             /* INSERT, vim on */
    CHECK(pipeline(KC_RSFT, true) == false);
    CHECK(pipeline(KC_A, true) == true);        /* lazy LShift asserted */
    CHECK(lshift_down());
    caps_toggle_vim();                          /* vim off -> vim_glue_release_all */
    CHECK(!lshift_down());                      /* mutation leaves it stuck */
    CHECK(!kv_vim_enabled());
}

/* Entering MOUSE while a non-blocking tap is still in flight must not leave
 * the host arrow stuck: mouse_enter() force-releases held motion (none now),
 * and vim_glue_task() still services the pending vim_emit() release. */

/* AUDIT GAP (mutation R40) — vim_keymap_common.c vim_pipeline_process(): the
 * Esc grace window only exists while typing, so any key observed outside
 * INSERT must drop it.  Otherwise a stale window survives a mode round-trip and
 * Esc stops toggling to NORMAL. */
static void test_grace_cleared_outside_insert(void) {
    reset_engine();
    kv_set_mode(KV_MODE_NORMAL);
    g_now = 1000;
    CHECK(pipeline(KC_ESC, true) == true);   /* open window at t=1000 -> INSERT */
    CHECK(vim_insert_flash());
    (void)pipeline(KC_ESC, false);
    kv_set_mode(KV_MODE_NORMAL);             /* leave INSERT directly */
    CHECK(pipeline(KC_Z, true) == true);     /* key outside INSERT invalidates */
    (void)pipeline(KC_Z, false);
    kv_set_mode(KV_MODE_INSERT);             /* back to INSERT, same 3 s */
    CHECK(pipeline(KC_ESC, true) == false);  /* must swallow -> NORMAL */
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    (void)pipeline(KC_ESC, false);
}


int main(void) {
    /* Must run before any pipeline call so s_cfg is still NULL. */
    test_task_null_cfg_guard();
    test_timer_helpers();
    test_polarity_pairing();
    test_caps_long_from_visual();
    test_mode_change_with_pending_tap();
    test_shift_esc_vim_off();
    test_visual_esc_and_cag();
    test_cag_passthrough();
    test_normal_layer_direct_mapped();
    /* added coverage */
    /* second-round audit branch coverage */
    test_layer_key_exempt();             /* + G8 TO/TG/DF */
    test_shift_esc_normal_passthrough();
    test_caps_long_from_visual_line();
    /* fourth-round audit: (a) mouse branch coverage + (c) layer-key predicates */
    /* Esc toggle + grace window */
    test_esc_insert_no_window();
    test_esc_normal_to_insert();
    test_esc_grace_window();
    test_esc_no_window_other_paths();
    /* Esc long press (design §4.13) */
    test_esc_long_press_in_window();
    test_esc_short_tap_in_window();
    test_esc_no_window_immediate();
    test_esc_hold_other_key_no_cancel();
    test_esc_hold_vim_disabled_mid_hold();
    test_esc_long_press_untouched_paths();
    /* Right Shift lazy send */
    test_rshift_alone_silent();
    test_rshift_letter_uppercase();
    test_rshift_with_ctrl();
    test_rshift_exempt_keys();
    test_rshift_lshift_coexist();
    test_rshift_normal_when_vim_off();
    test_rshift_esc_exempt();                    /* V08 */
    test_release_all_lazy_rshift();              /* V25 */
    test_grace_cleared_outside_insert();         /* R40 */
    printf("glue: pass=%d fail=%d\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
