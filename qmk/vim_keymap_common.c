// Copyright 2026 qmk-vim-fn
// SPDX-License-Identifier: GPL-2.0-or-later
//
// vim_keymap_common.c — the shared keymap layer.
//
// REWRITE 3 (2026-12): written from the user's architecture spec.
//
// What lives here is ONLY what QMK cannot do for itself:
//   * the vim mode state machine (Insert / Normal / Visual / Visual-Line)
//   * the Esc grace window (3 s real-Esc after an idle-Normal Esc)
//   * Fn+Caps (the vim master switch) and Shift+Esc shortcuts
//   * mode <-> layer synchronisation (the layers themselves are QMK's)
//   * the RGB indicator colours and the "back to typing" flash
//
// Everything else is delegated:
//   * layer keys, TO()/MO() switching          -> QMK
//   * single-key mappings (h/j/k/l -> arrows)   -> QMK layers
//   * mouse mode (KC_MS_*, buttons, drag)      -> QMK layers
//   * Caps-as-Ctrl                             -> QMK keymap
//   * plain typing                             -> QMK

#include "qmk-vim-fn/qmk/vim_keymap_common.h"
#include "qmk-vim-fn/qmk/vim_glue.h"

/* ---- timing -------------------------------------------------------------- */

#define VIM_ESC_HOLD_MS  200u
#define VIM_ESC_GRACE_MS 3000u

/* QMK's timer_read() is (uint16_t)timer_read32(); a 16-bit window would
 * resurrect after 65536 ms, so the grace window uses 32-bit stamps. */
uint32_t vim_timer_start32(void) {
    uint32_t t = timer_read32();
    return t ? t : 1;
}

bool vim_timer_elapsed32(uint32_t start, uint32_t ms) {
    return start != 0 && timer_elapsed32(start) >= ms;
}

uint16_t vim_timer_start(void) {
    uint16_t t = timer_read();
    return t ? t : 1;
}

bool vim_timer_elapsed(uint16_t start, uint16_t ms) {
    return start != 0 && timer_elapsed(start) >= ms;
}

/* ---- layer keys ---------------------------------------------------------- */

/* QK layer keys carry no key meaning of their own: the pipeline must always
 * pass them to QMK or the Fn layer stops working (fn readme §3).  QMK provides
 * the individual macros but no combined predicate, so this is the one place
 * that combines them. */
#ifndef IS_QK_MOMENTARY
#    define IS_QK_MOMENTARY(kc) false
#endif
#ifndef IS_QK_LAYER_TAP
#    define IS_QK_LAYER_TAP(kc) false
#endif
#ifndef IS_QK_LAYER_MOD
#    define IS_QK_LAYER_MOD(kc) false
#endif
#ifndef IS_QK_LAYER_TAP_TOGGLE
#    define IS_QK_LAYER_TAP_TOGGLE(kc) false
#endif
#ifndef IS_QK_ONE_SHOT_LAYER
#    define IS_QK_ONE_SHOT_LAYER(kc) false
#endif
#ifndef IS_QK_TO
#    define IS_QK_TO(kc) false
#endif
#ifndef IS_QK_TOGGLE_LAYER
#    define IS_QK_TOGGLE_LAYER(kc) false
#endif
#ifndef IS_QK_DEF_LAYER
#    define IS_QK_DEF_LAYER(kc) false
#endif

bool vim_is_layer_key(uint16_t keycode) {
    return IS_QK_MOMENTARY(keycode) || IS_QK_LAYER_TAP(keycode) ||
           IS_QK_LAYER_MOD(keycode) || IS_QK_LAYER_TAP_TOGGLE(keycode) ||
           IS_QK_ONE_SHOT_LAYER(keycode) || IS_QK_TO(keycode) ||
           IS_QK_TOGGLE_LAYER(keycode) || IS_QK_DEF_LAYER(keycode);
}

/* Keys the mode layers map directly (design §4.19.3): the layer performs the
 * action, the engine must not parse them a second time. */
bool vim_is_direct_mapped(uint16_t keycode) {
    switch (keycode) {
        case KC_LEFT: case KC_DOWN: case KC_UP: case KC_RGHT:
        case KC_HOME: case KC_END: case KC_PGUP: case KC_PGDN:
        case KC_DEL: case KC_BSPC: case KC_ENT: case KC_TAB:
            return true;
        default:
            return false;
    }
}

/* ---- shared state -------------------------------------------------------- */

static const vim_cfg_t *s_cfg;
static kv_mode_t        s_last_mode;
static bool             s_layer_forced_off;

/* Esc state: a press is withheld and the release decides long vs short. */
static bool     s_esc_armed;
static uint32_t s_esc_press_at;
/* Start of the 3 s real-Esc window, 0 = closed. */
static uint32_t s_esc_grace;
static bool     s_vim_toggle_armed;

/* Fn+Caps: the toggle fires on release, never on press. */
static bool s_caps_toggle_armed;

/* ---- host taps ----------------------------------------------------------- */

/* Emit a bare key with the physical modifier set temporarily removed, then put
 * it back.  Used by the Shift+Esc shortcuts so Shift+Esc really produces `~`
 * instead of Shift+Esc. */
void send_plain_tap(uint16_t keycode) {
    const uint8_t saved = get_mods();
    clear_mods();
    tap_code16(keycode);
    set_mods(saved);
}

/* ---- mode <-> layer sync -------------------------------------------------- */

/* Each vim mode is a QMK layer: switching the engine mode must move the layer
 * bit so QMK owns the press/release pairing of the mapped single keys.  When
 * vim is turned off every mode layer must be released, otherwise typing keeps
 * producing arrows (readme §1 "off = vim disabled"). */
static void vim_sync_mode_layers(void) {
    if (!s_cfg) return;

    /* Level-triggered: every tick sets the three mode layers to exactly what
     * the engine mode says, so an external TO()/MO()/init cannot leave a
     * stale layer on (edge-triggered sync could not correct that). */
    const bool enabled = kv_vim_enabled();
    const kv_mode_t m = kv_get_mode();
    const bool normal = enabled && (m == KV_MODE_NORMAL);
    const bool visual = enabled && (m == KV_MODE_VISUAL || m == KV_MODE_VISUAL_LINE);
    const bool mouse  = enabled && (m == KV_MODE_MOUSE);

    if (s_cfg->normal_layer != 0xFF)
        normal ? layer_on(s_cfg->normal_layer) : layer_off(s_cfg->normal_layer);
    if (s_cfg->visual_layer != 0xFF)
        visual ? layer_on(s_cfg->visual_layer) : layer_off(s_cfg->visual_layer);
    /* The MOUSE layer is driven by the keyboard's own TO(7)/TO(0) mapping, not
     * by the engine mode: forcing it off every tick would kill TO(7) after a
     * single scan (audit P0-2).  Leave it alone here. */
    (void)mouse;

    s_last_mode = m;
}

/* ---- Fn+Caps: vim master switch (VIM_TOGGLE keycode) --------------------- */
/* The Fn layer maps its Caps position to VIM_TOGGLE, so the switch is a plain
 * QMK layer mapping -- no KC_CAPS sniffing, no dependence on LT internals. */
static bool vim_toggle_process(uint16_t keycode, keyrecord_t *record) {
    if (keycode != VIM_TOGGLE) return false;

    /* Toggle on the release ("click"), not on the press: holding the chord
     * must not flip the switch back and forth. */
    if (record->event.pressed) {
        s_vim_toggle_armed = true;
        return true;
    }
    if (!s_vim_toggle_armed) return true;
    s_vim_toggle_armed = false;

    if (!kv_vim_enabled()) {
        kv_set_mode(KV_MODE_INSERT);
        s_esc_grace = 0;                       /* "on" has no grace window */
        kv_enable();
    } else {
        vim_glue_release_all();
        kv_disable();
        s_esc_grace = 0;
    }
    return true;
}

/* ---- Esc: the vim mode switch -------------------------------------------- */

/* Insert, no window        -> Normal at once, nothing reaches the host
 * Insert, inside the window-> withhold; release decides (>200 ms -> Normal,
 *                             short -> rebuilt real Esc, stay Insert)
 * Normal, idle             -> real Esc, enter Insert, open the window
 * Normal, pending command  -> cancel the pending command, nothing to the host
 * Visual / Visual-Line     -> Normal (the engine re-anchors the host selection)
 * CAG held                 -> host shortcut, pass through
 * vim off                  -> plain Esc
 *
 * Returns true when the key was consumed by the vim layer. */
static bool esc_process(uint16_t keycode, keyrecord_t *record) {
    if (keycode != KC_ESC) return false;

    if (!record->event.pressed) {
        if (!s_esc_armed) return false;    /* not our press */
        s_esc_armed = false;
        if (!kv_vim_enabled()) return false;
        if (vim_timer_elapsed32(s_esc_press_at, VIM_ESC_HOLD_MS)) {
            /* Long press: only the engine mode changes. */
            s_esc_grace = 0;
            kv_cancel();
            kv_set_mode(KV_MODE_NORMAL);
            return false;                  /* press already swallowed */
        }
        /* Short tap: rebuild the real Esc click the press suppressed. */
        s_esc_grace = vim_timer_start32();
        tap_code16(KC_ESC);
        return false;
    }

    if (!kv_vim_enabled()) return false;
    if (vim_glue_mods() & (MOD_MASK_CTRL | MOD_MASK_ALT | MOD_MASK_GUI)) return false;

    const kv_mode_t m = kv_get_mode();

    if (m == KV_MODE_VISUAL || m == KV_MODE_VISUAL_LINE) return false; /* engine exits */
    if (m == KV_MODE_NORMAL && kv_pending()) return false;             /* engine cancels */

    if (m == KV_MODE_NORMAL) {
        kv_set_mode(KV_MODE_INSERT);
        s_esc_grace = vim_timer_start32();
        return false;                      /* host receives the real Esc */
    }

    /* INSERT. */
    if (s_esc_grace && !vim_timer_elapsed32(s_esc_grace, VIM_ESC_GRACE_MS)) {
        s_esc_armed    = true;
        s_esc_press_at = vim_timer_start32();
        vim_glue_swallow(KC_ESC);
        return true;
    }
    /* No window: Normal immediately (never delayed waiting for a hold). */
    s_esc_grace = 0;
    kv_cancel();
    kv_set_mode(KV_MODE_NORMAL);
    vim_glue_swallow(KC_ESC);
    return true;
}

/* ---- Shift+Esc shortcuts -------------------------------------------------- */

/* QMK combos cannot express "modifier + key", so these live here:
 * LShift+Esc -> `~`, RShift+Esc -> `` ` `` (Insert only, no CAG). */
static bool shift_esc_process(uint16_t keycode, keyrecord_t *record) {
    if (!s_cfg || !s_cfg->shift_esc_enable) return false;
    if (!kv_vim_enabled()) return false;
    if (keycode != KC_ESC || !record->event.pressed) return false;
    if (kv_get_mode() != KV_MODE_INSERT) return false;

    const uint8_t mods = vim_glue_mods();
    if (mods & (MOD_MASK_CTRL | MOD_MASK_ALT | MOD_MASK_GUI)) return false;

    if (mods & MOD_BIT(KC_LSFT)) {
        send_plain_tap(LSFT(KC_GRV));
        vim_glue_swallow(keycode);
        return true;
    }
    if (mods & MOD_BIT(KC_RSFT)) {
        send_plain_tap(KC_GRV);
        vim_glue_swallow(keycode);
        return true;
    }
    return false;
}

/* ---- RGB indicator -------------------------------------------------------- */

void vim_rgb_state_color(bool enabled, kv_mode_t m, bool pending, bool mouse,
                         uint8_t *r, uint8_t *g, uint8_t *b) {
    if (mouse)  { *r = 0x00; *g = 0xFF; *b = 0xFF; return; }  /* cyan  */
    if (!enabled) { *r = 0xFF; *g = 0x00; *b = 0x00; return; } /* red   */
    switch (m) {
        case KV_MODE_VISUAL:      *r = 0x80; *g = 0x00; *b = 0x80; break; /* purple */
        case KV_MODE_VISUAL_LINE: *r = 0xFF; *g = 0x00; *b = 0x80; break; /* rose   */
        case KV_MODE_NORMAL:
            if (pending) { *r = 0xFF; *g = 0xFF; *b = 0x00; }
            else         { *r = 0x00; *g = 0x00; *b = 0xFF; }
            break;
        case KV_MODE_INSERT:
        default:                  *r = 0x00; *g = 0xFF; *b = 0x00; break; /* green */
    }
}

uint16_t vim_rgb_led_index(void) { return s_cfg ? s_cfg->led_index : 0; }

/* ---- "back to typing" flash ---------------------------------------------- */

bool vim_insert_flash(void) {
    if (!s_cfg || !kv_vim_enabled()) return false;
    if (kv_get_mode() != KV_MODE_INSERT) return false;
    if (!s_esc_grace) return false;
    return !vim_timer_elapsed32(s_esc_grace, VIM_ESC_GRACE_MS);
}

bool vim_insert_flash_color(uint8_t *r, uint8_t *g, uint8_t *b) {
    if (!s_cfg || s_cfg->insert_flash_color == 0) return false;
    if (!vim_insert_flash()) return false;
    const uint32_t c = s_cfg->insert_flash_color;
    *r = (uint8_t)((c >> 16) & 0xFF);
    *g = (uint8_t)((c >> 8) & 0xFF);
    *b = (uint8_t)(c & 0xFF);
    return true;
}

/* ---- lifecycle ------------------------------------------------------------ */

void vim_keymap_common_init(void) {
    s_cfg               = NULL;
    s_last_mode         = KV_MODE_INSERT;
    s_layer_forced_off  = false;
    s_esc_armed         = false;
    s_esc_press_at      = 0;
    s_esc_grace         = 0;
    s_caps_toggle_armed = false;
    vim_glue_init();
}

void vim_keymap_common_task(uint32_t now_ms) {
    vim_sync_mode_layers();
    vim_glue_task(now_ms ? now_ms : timer_read32());
}

/* ---- entry point ---------------------------------------------------------- */

bool vim_pipeline_process(uint16_t keycode, keyrecord_t *record, const vim_cfg_t *cfg) {
    s_cfg = cfg;
    /* Every key updates the physical modifier shadow before any decision: the
     * keyboard's myfn layer may swallow modifier keys, so get_mods() cannot be
     * trusted later (design §4.10). */
    vim_glue_mod_update(keycode, record->event.pressed);

    /* hook_pre: the keyboard may own a key outright (bootloader, sleep...). */
    if (cfg && cfg->hook_pre && cfg->hook_pre(keycode, record)) {
        if (kv_pending() || kv_visual_count_pending()) kv_visual_cancel();
        if (record->event.pressed) vim_glue_swallow(keycode);
        return false;
    }

    /* myfn: only while the Fn layer is actually active, and layer keys are
     * always exempt (otherwise MO()/LT() stop working).  A declared key the
     * keyboard does not consume must FALL THROUGH, never short-circuit. */
    const bool fn_active = cfg && cfg->fn_layer != 0xFF &&
                           (layer_state & ((layer_state_t)1u << cfg->fn_layer));
    if (fn_active && !vim_is_layer_key(keycode) &&
        cfg->myfn_declared && cfg->myfn_declared(keycode)) {
        if (cfg->myfn && cfg->myfn(keycode, record->event.pressed)) {
            if (record->event.pressed) vim_glue_swallow(keycode);
            return false;
        }
        /* declared, not consumed: keep going */
    }
    /* Fn+Caps is the vim master switch: it outranks the Fn layer's generic
     * "undeclared key" swallowing below. */
    if (vim_toggle_process(keycode, record)) return false;

    /* Fn layer + undeclared key: only a keyboard that actually declares myfn
     * keys delegates the Fn layer to this layer.  With myfn_declared == NULL
     * (Air75) the whole Fn layer belongs to QMK -- swallowing it would kill
     * every Fn key (F-row, media, Fn+Esc). */
    if (fn_active && cfg->myfn_declared && !vim_is_layer_key(keycode) &&
        !cfg->myfn_declared(keycode)) {
        if (record->event.pressed) {
            if (kv_pending() || kv_visual_count_pending()) kv_visual_cancel();
            vim_glue_swallow(keycode);
            return false;   /* consumed: the Fn layer owns this key */
        }
        vim_glue_pair_drop(keycode);
        return false;
    }

    if (cfg && cfg->hook_post_myfn && cfg->hook_post_myfn(keycode, record)) {
        if (kv_pending() || kv_visual_count_pending()) kv_visual_cancel();
        if (record->event.pressed) vim_glue_swallow(keycode);
        return false;
    }

    if (vim_is_layer_key(keycode)) {
        /* Layer-modifier keys (LM) are the normal Shift/Ctrl.  They must NOT
         * cancel a pending operator, or `d$` / `dG` / `2>` lose the `d` the
         * moment Shift is pressed.  Only real mode layers cancel input. */
        const bool layer_mod = (keycode >= QK_LAYER_MOD && keycode <= QK_LAYER_MOD_MAX);
        if (!layer_mod && (kv_pending() || kv_visual_count_pending()))
            kv_visual_cancel();
        return true;
    }
    if (shift_esc_process(keycode, record)) return false;
    if (esc_process(keycode, record)) return false;

    /* The 3 s window only exists while typing: any key observed outside INSERT
     * must drop it, or a stale window survives a mode round-trip (design §4.13). */
    if (s_esc_grace && kv_get_mode() != KV_MODE_INSERT) s_esc_grace = 0;

    /* Layer-mapped single keys: QMK's mode layer already turned h into
     * KC_LEFT.  Passing it through lets QMK own press/release pairing and the
     * OS auto-repeat (design §4.19.1).  A pending operator/count/prefix must
     * still reach the engine, or `dh` would never execute. */
    /* Only in NORMAL: in VISUAL the engine must see the motion so it can
     * extend the host selection with Shift+arrow (the layer maps a bare arrow,
     * which would cancel the selection). */
    if (s_cfg && s_cfg->normal_layer != 0xFF &&
        kv_get_mode() == KV_MODE_NORMAL && !kv_pending() &&
        !kv_visual_count_pending() && vim_is_direct_mapped(keycode)) {
        return true;
    }

    return vim_glue_engine(keycode, record);
}

/* ---- §2.1 shortcut table (ABI only) ---------------------------------------- */
/* Keyboard shortcuts are expressed as QMK combos / layer mappings now; this
 * empty terminator only keeps keymaps that point at vim_default_shortcuts
 * linking. */
const vim_shortcut_t vim_default_shortcuts[] = {
    {0, 0, 0, NULL},
};
