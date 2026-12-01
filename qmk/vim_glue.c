// Copyright 2026 qmk-vim-fn
// SPDX-License-Identifier: GPL-2.0-or-later
//
// vim_glue.c — QMK adapter for the keyboard-agnostic vim engine.
//
// REWRITE 3 (2026-12): written from the user's architecture spec, not from the
// previous implementation.  The spec is:
//   * 7 vim layers (BASE / NORMAL / VISUAL / MOUSE / NORMAL_SHIFT /
//     VISUAL_SHIFT / NORMAL_CTRL / FN -- Air75 maps them to 0..11)
//   * single keys are QMK layer mappings; TO()/MO() own the switching
//   * the state machine only owns operator / count / prefix / timing
//   * vim_emit is non-blocking (press now, release from vim_glue_task)
//   * admission is a layer check, never a key-state check
//   * anything QMK can do natively stays in QMK
//
// This file therefore owns exactly four things:
//   1. physical modifier shadow (get_mods() is unreliable: myfn eats mods)
//   2. press/release pairing, keyed by *physical* QMK keycodes
//   3. non-blocking host emit that saves/restores the physical modifier set
//   4. right-Shift lazy assert
//
// No mode state machine, no operator logic, no keymap policy.

#include "qmk-vim-fn/qmk/vim_glue.h"
#include "qmk-vim-fn/qmk/vim_keymap_common.h"
#include "qmk-vim-fn/engine/src/emit.h"
#include "qmk-vim-fn/engine/include/kv.h"

#ifndef time_after32
#    define time_after32(a, b) ((int32_t)((a) - (b)) >= 0)
#endif

/* ------------------------------------------------------------------------- */
/* 1. Physical modifier shadow                                                 */
/* ------------------------------------------------------------------------- */

static uint8_t s_mods_shadow;

void vim_glue_mod_update(uint16_t keycode, bool pressed) {
    uint8_t bit;

    if (keycode >= KC_LCTL && keycode <= KC_RGUI) {
        bit = (uint8_t)(1u << (keycode - KC_LCTL));
    } else if (keycode >= QK_LAYER_MOD && keycode <= QK_LAYER_MOD_MAX) {
        /* LM(layer, MOD_x): QMK keeps the mod in the low 4 bits, which is
         * exactly the shadow layout for LCTL/LSFT/LALT/LGUI.  Without this the
         * layer-modifier Shift/Ctrl are invisible and every uppercase command
         * degrades to lowercase (audit P0-3). */
        bit = (uint8_t)(keycode & 0x0F);
        if (!bit) return;
    } else {
        return;
    }

    if (pressed) {
        s_mods_shadow |= bit;
    } else {
        s_mods_shadow &= (uint8_t)~bit;
    }
}

uint8_t vim_glue_mods(void) { return s_mods_shadow; }

/* ------------------------------------------------------------------------- */
/* 2. Press / release pairing                                                  */
/* ------------------------------------------------------------------------- */

/* A consumed press must swallow its release.  Entries are physical QMK
 * keycodes, never engine keycodes, so a later press of the same physical key
 * can never match a stale engine entry.  Adding is idempotent; a full table
 * overwrites the oldest slot instead of silently dropping the new press. */
#define PAIR_CAP 32
static uint16_t s_pair[PAIR_CAP];
static uint8_t  s_pair_n;
static uint8_t  s_pair_next;

static void pair_add(uint16_t keycode) {
    for (uint8_t i = 0; i < s_pair_n; i++)
        if (s_pair[i] == keycode) return;   /* idempotent */
    if (s_pair_n < PAIR_CAP) {
        s_pair[s_pair_n++] = keycode;
    } else {
        s_pair[s_pair_next] = keycode;
        s_pair_next = (uint8_t)((s_pair_next + 1) % PAIR_CAP);
    }
}

static bool pair_take(uint16_t keycode) {
    for (uint8_t i = 0; i < s_pair_n; i++) {
        if (s_pair[i] == keycode) {
            s_pair[i] = s_pair[--s_pair_n];
            return true;
        }
    }
    return false;
}

void vim_glue_swallow(uint16_t keycode) { pair_add(keycode); }
void vim_glue_pair_drop(uint16_t keycode) { pair_take(keycode); }

/* ------------------------------------------------------------------------- */
/* 3. Right Shift lazy assert                                                  */
/* ------------------------------------------------------------------------- */

/* A lone right Shift must never reach the host (isolated Shift toggles the IME
 * on some hosts).  It is asserted only while another key is pressed, using the
 * *left* bit because the engine already speaks LShift; releasing RShift
 * withdraws it, unless the user is physically holding LShift. */
static bool s_rshift_held;
static bool s_rshift_asserted;

static bool lshift_physically_held(void) {
    return (s_mods_shadow & MOD_BIT(KC_LSFT)) != 0;
}

static bool rshift_exempt(uint16_t keycode) {
    return keycode == KC_RSFT || keycode == KC_ESC ||
           (keycode >= KC_LCTL && keycode <= KC_RGUI) ||
           vim_is_layer_key(keycode);
}

static void rshift_lazy_assert(void) {
    if (!s_rshift_held || s_rshift_asserted) return;
    if (!kv_vim_enabled()) return;
    if (lshift_physically_held()) return;   /* real LShift already present */
    add_mods(MOD_BIT(KC_LSFT));
    send_keyboard_report();
    s_rshift_asserted = true;
}

static void rshift_withdraw(void) {
    if (!s_rshift_asserted) return;
    if (!lshift_physically_held()) {
        del_mods(MOD_BIT(KC_LSFT));
        send_keyboard_report();
    }
    s_rshift_asserted = false;
}

/* ------------------------------------------------------------------------- */
/* 4. Non-blocking emit                                                        */
/* ------------------------------------------------------------------------- */

/* The emit callback must never block: it runs inside matrix_scan(), so any
 * wait_ms() there stalls every key.  A tap is: save the physical modifier set,
 * emit one single-report chord, and let vim_glue_task() restore the saved set
 * VIM_TAP_GAP_MS later.  Saving `saved` (rather than blindly deleting `add`)
 * is what keeps a physically held Shift/Ctrl alive across the tap. */
typedef struct {
    bool     active;
    uint8_t  basic;
    uint8_t  add;     /* modifier bits this tap added on top of the physical set */
    uint8_t  drop;    /* physical bits masked out for this tap */
    uint8_t  saved;   /* physical modifier set captured at press time */
    uint32_t deadline;
} vim_pending_t;

static vim_pending_t s_pending;
static uint32_t      s_tap_gap_ms;

/* Engine modifier encoding (kv_kc.h): 0x0100 LCTL, 0x0200 LSFT, 0x0400 LALT,
 * 0x0800 LGUI; bit 12 marks the right-hand side. */
static uint8_t kv_mods_to_qmk(uint8_t hi) {
    const bool right = (hi & 0x10) != 0;
    uint8_t m = 0;
    if (hi & 0x01) m |= right ? MOD_BIT(KC_RCTL) : MOD_BIT(KC_LCTL);
    if (hi & 0x02) m |= right ? MOD_BIT(KC_RSFT) : MOD_BIT(KC_LSFT);
    if (hi & 0x04) m |= right ? MOD_BIT(KC_RALT) : MOD_BIT(KC_LALT);
    if (hi & 0x08) m |= right ? MOD_BIT(KC_RGUI) : MOD_BIT(KC_LGUI);
    return m;
}

static void vim_emit(kv_keycode_t kc) {
    const uint8_t basic = (uint8_t)(kc & 0xFF);
    const uint8_t hi    = (uint8_t)((kc >> 8) & 0xFF);
    const uint8_t saved = get_mods();

    /* Only the modifiers this chord asked for reach the host.  A physical
     * Shift/Ctrl the engine did not request is masked out for the duration of
     * the tap (design §4.11: a bare motion must not inherit Shift), and
     * restored from `saved` on release. */
    const uint8_t wanted = kv_mods_to_qmk(hi);
    const uint8_t add    = (uint8_t)(wanted & (uint8_t)~saved);
    const uint8_t drop   = (uint8_t)(saved & (uint8_t)~wanted &
                                     (MOD_BIT(KC_LSFT) | MOD_BIT(KC_RSFT) |
                                      MOD_BIT(KC_LCTL) | MOD_BIT(KC_RCTL)));

    if (drop) del_mods(drop);
    if (add) add_mods(add);
    add_key(basic);
    send_keyboard_report();

    s_pending.active   = true;
    s_pending.basic    = basic;
    s_pending.add      = add;
    s_pending.drop     = drop;
    s_pending.saved    = saved;
    s_pending.deadline = timer_read32() + VIM_TAP_GAP_MS;
}

void vim_glue_task(uint32_t now_ms) {
    if (s_pending.active && time_after32(now_ms, s_pending.deadline)) {
        del_key(s_pending.basic);
        if (s_pending.add || s_pending.drop) {
            /* Restore exactly the physical set captured at press time: this
             * removes our bits and puts the masked-out ones back. */
            set_mods(s_pending.saved);
        }
        send_keyboard_report();
        s_pending.active = false;
        s_tap_gap_ms += VIM_TAP_GAP_MS;   /* counted when released, not scheduled */
        /* Do NOT drain the next entry in the same tick: the host must sample
         * this release report first (design §4.17 D30). */
        return;
    }
    if (!s_pending.active) kv_task(now_ms);
}

uint32_t vim_glue_tap_gap_ms(void) { return s_tap_gap_ms; }

/* ------------------------------------------------------------------------- */
/* Engine dispatch                                                             */
/* ------------------------------------------------------------------------- */

/* Translate the custom VIM_* keycodes the mode layers emit into engine
 * keycodes.  QMK has no action for QK_KB_*, so without this every d/c/y on the
 * NORMAL layer would be a silent no-op. */
static bool vim_keycode_translate(uint16_t keycode, uint16_t *eng) {
    switch (keycode) {
        case VIM_D:       *eng = KV_D;    return true;
        case VIM_C:       *eng = KV_C;    return true;
        case VIM_Y:       *eng = KV_Y;    return true;
        case VIM_X:       *eng = KV_X;    return true;
        case VIM_I:       *eng = KV_I;    return true;
        case VIM_A:       *eng = KV_A;    return true;
        case VIM_O:       *eng = KV_O;    return true;
        case VIM_V:       *eng = KV_V;    return true;
        case VIM_W:       *eng = KV_W;    return true;
        case VIM_B:       *eng = KV_B;    return true;
        case VIM_E:       *eng = KV_E;    return true;
        case VIM_ZERO:    *eng = KV_0;    return true;
        case VIM_DOLLAR:  *eng = KV_C_DLR; return true;
        case VIM_G_LOWER: *eng = KV_G;    return true;
        case VIM_G:       *eng = KV_C_G;  return true;
        case VIM_D_UPPER: *eng = KV_C_D;  return true;
        case VIM_C_UPPER: *eng = KV_C_C;  return true;
        case VIM_Y_UPPER: *eng = KV_C_Y;  return true;
        case VIM_CTRL_F:  *eng = KV_PGDN; return true;
        case VIM_CTRL_B:  *eng = KV_PGUP; return true;
        default:          return false;
    }
}

bool vim_glue_engine(uint16_t keycode, keyrecord_t *record) {
    const bool pressed = record->event.pressed;

    /* Right Shift bookkeeping MUST precede the generic pairing: its release
     * has to run rshift_withdraw() (otherwise the lazy LShift sticks), and a
     * generic pair_take would swallow the release first. */
    if (keycode == KC_RSFT) {
        if (pressed) {
            if (!kv_vim_enabled()) return true;
            s_rshift_held = true;
            pair_add(keycode);
            return false;
        }
        const bool paired = pair_take(keycode);
        s_rshift_held = false;
        rshift_withdraw();
        return paired ? false : true;
    }

    /* Pairing for everything else: a press swallowed while vim was enabled must
     * still have its release swallowed even if vim got disabled in between. */
    if (!pressed && pair_take(keycode)) return false;
    if (pressed && s_rshift_held && !rshift_exempt(keycode)) {
        rshift_lazy_assert();
    }

    /* Pure modifiers belong to QMK. */
    if (keycode >= KC_LCTL && keycode <= KC_RGUI) return true;

    /* vim off: plain QMK behaviour. */
    if (!kv_vim_enabled()) return true;

    /* Ctrl / Alt / GUI chords are host shortcuts, not vim commands.  A pending
     * operator/count/prefix is abandoned first (strict clear, design §4.10). */
    if (s_mods_shadow & (MOD_BIT(KC_LCTL) | MOD_BIT(KC_RCTL) |
                         MOD_BIT(KC_LALT) | MOD_BIT(KC_RALT) |
                         MOD_BIT(KC_LGUI) | MOD_BIT(KC_RGUI))) {
        if (kv_pending() || kv_visual_count_pending()) kv_visual_cancel();
        return true;
    }

    /* The mode layers emit VIM_* keycodes for commands. */
    uint16_t eng = 0;
    if (vim_keycode_translate(keycode, &eng)) {
        if (!pressed) return false;             /* press already paired */
        /* Ctrl+f / Ctrl+b are host Page keys, not engine commands: the engine
         * would pass a plain PGDN through and QMK has no action for QK_KB. */
        if (eng == KV_PGDN || eng == KV_PGUP) {
            kv_emit_tap((kv_keycode_t)eng);
            pair_add(keycode);
            return false;
        }
        if (kv_kbd((kv_keycode_t)eng) == KV_CONSUMED) {
            pair_add(keycode);
            return false;
        }
        return true;
    }

    /* Layer-mapped single keys arrive as their already-mapped QMK keycode; the
     * engine must see the same vim keycode either way (design §4.19.3). */
    kv_keycode_t kc = kv_normalize((kv_keycode_t)keycode);

    /* Only a press is fed; a consumed press pairs its release.  A pass-through
     * press/release is QMK's own business. */
    if (!pressed) return true;

    if (s_mods_shadow & (MOD_BIT(KC_LSFT) | MOD_BIT(KC_RSFT))) {
        kc |= KV_MOD_LSFT;
    }

    if (kv_kbd(kc) == KV_CONSUMED) {
        pair_add(keycode);
        return false;
    }
    return true;
}

/* ------------------------------------------------------------------------- */
/* Lifecycle                                                                   */
/* ------------------------------------------------------------------------- */

void vim_glue_release_all(void) {
    rshift_withdraw();
    s_rshift_held = false;

    /* Release the in-flight tap directly: draining the engine queue with the
     * test helper would collapse several taps into one pending slot and leave
     * the earlier keys stuck down. */
    if (s_pending.active) {
        del_key(s_pending.basic);
        if (s_pending.add) set_mods(s_pending.saved);
        send_keyboard_report();
        s_pending.active = false;
    }
    /* Do NOT clear the pairing table: keys that were swallowed while vim was
     * enabled still need their release consumed after vim is turned off
     * (otherwise the host sees an orphan key-up). */
    kv_emit_clear();
}

void vim_glue_init(void) {
    s_mods_shadow      = 0;
    s_pair_n           = 0;
    s_pair_next        = 0;
    s_rshift_held      = false;
    s_rshift_asserted  = false;
    s_pending.active   = false;
    s_pending.basic    = 0;
    s_pending.add      = 0;
    s_pending.saved    = 0;
    s_pending.deadline = 0;
    s_tap_gap_ms       = 0;

    kv_init();
    kv_set_emit(vim_emit);
    kv_enable();
}
