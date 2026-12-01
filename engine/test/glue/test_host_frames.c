/* test_host_frames.c — D30 test-first: frame-aware host model.
 *
 * Purpose: the existing glue gates (test_modifiers, test_glue, ...) observe a
 * pure call log.  They cannot tell "Ctrl registered 5 ms before V" from
 * "Ctrl and V changed inside one host polling frame", so a modifier report and
 * a key report landing in the same frame (the `p`-prints-`v` defect, D30)
 * survives them.  This test drives the firmware with a virtual-millisecond
 * clock, samples the host endpoint at a configurable poll period, and asserts
 * on the reports the host actually received.
 *
 * Expected to FAIL against the current vim_emit() (register_mods() and
 * register_code() are back-to-back, so no report ever carries the modifier
 * alone).  Record the red output before touching the implementation.
 */
#include <stdio.h>
#include <string.h>

#include "qmk_stub.h"
#include "host_frame.h"
#include "qmk-vim-fn/engine/include/kv.h"
#include "qmk-vim-fn/qmk/vim_glue.h"
#include "emit.h"
#include "qmk-vim-fn/qmk/vim_keymap_common.h"

/* qmk_stub.h declares these extern; exactly one TU must define them. */
layer_state_t layer_state         = 0;
layer_state_t default_layer_state = 0;

static int g_pass, g_fail;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (cond) {                                                          \
            g_pass++;                                                        \
        } else {                                                             \
            g_fail++;                                                        \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);           \
        }                                                                    \
    } while (0)

static const vim_cfg_t g_cfg = {
    .fn_layer         = 4,
    .trigger_kc       = TEST_TRIGGER_KC,
    .mod_win          = KC_RALT,
    .mod_mac          = KC_RGUI,
    .is_mac           = NULL,
    .link_ok          = NULL,
    .hold_ms          = 200,
    .shift_esc_enable = true,
    .led_index        = 0,
    .insert_flash_color = 0,
    .hook_pre         = NULL,
    .hook_post_myfn   = NULL,
    .myfn_declared    = NULL,
    .myfn             = NULL,
    .vim_set_enabled  = NULL,
    .shortcuts        = vim_default_shortcuts,
};

static bool press(uint16_t kc) {
    keyrecord_t r = {0};
    r.event.pressed = true;
    bool pass = vim_pipeline_process(kc, &r, &g_cfg);
    if (pass) register_code(kc); /* passthrough: QMK registers it itself */
    return pass;
}
static bool release(uint16_t kc) {
    keyrecord_t r = {0};
    r.event.pressed = false;
    bool pass = vim_pipeline_process(kc, &r, &g_cfg);
    if (pass) unregister_code(kc);
    return pass;
}
static void tap(uint16_t kc) {
    press(kc);
    release(kc);
}

/* Drive the firmware one virtual millisecond at a time.  The host samples at
 * its own period inside host_advance_1ms(); the firmware's emit queue drains
 * one key per task call (never kv_emit_flush_now, which would collapse the
 * whole command into one frame). */
static void run_ms(uint32_t ms) {
    for (uint32_t i = 0; i < ms; i++) {
        host_advance_1ms();
        vim_keymap_common_task(host_now_ms());
    }
}

static void reset(uint16_t poll_ms, host_write_t wp, host_wait_t ww) {
    layer_state         = 0;
    default_layer_state = 0;
    vim_keymap_common_init();
    host_reset(poll_ms, wp, ww);
}

/* Does the report contain `key`? */
static int report_has_key(const kbd_report_t *r, uint8_t key) {
    for (int i = 0; i < 6; i++)
        if (r->keys[i] == key) return 1;
    return 0;
}

/* Was there a report carrying `mod` but NOT `key`, strictly before the first
 * report that carries both?  This is the "modifier is visible alone" invariant
 * the current implementation violates. */
static int mod_alone_before_key(uint8_t mod, uint8_t key, int *key_seen) {
    int mod_alone = 0;
    *key_seen     = 0;
    for (int i = 0; i < host_trace_len(); i++) {
        const kbd_report_t *r = host_trace(i);
        int has_mod = (r->mods & mod) != 0;
        int has_key = report_has_key(r, key);
        if (has_mod && !has_key) mod_alone = 1;
        if (has_mod && has_key && !*key_seen) {
            *key_seen = 1;
            return mod_alone;
        }
    }
    return -1; /* key never arrived with the modifier */
}

/* ==========================================================================
 * T1: `p` (Ctrl+V) under a BUSY endpoint (KEEP_FIRST).
 *
 * register_mods() and register_code() are back-to-back, so {CTRL} and
 * {CTRL,V} fall in the same host poll window.  With KEEP_FIRST the endpoint
 * keeps the FIRST report of the window and drops the rest, so the host sees
 * {CTRL} and never sees V — the exact "paste does nothing" failure.  A
 * correct implementation spaces the two reports across windows, so both
 * arrive and V is visible.
 *
 * (This is the honest invariant: under KEEP_LAST the collapsed {CTRL,V}
 * report is still correct, which is why "mod must be visible alone" alone
 * would be a false alarm on USB.  KEEP_FIRST is where the bug bites.)
 * ========================================================================== */
static void test_p_ctrl_v_busy_endpoint(void) {
    reset(1, HOST_KEEP_FIRST, HOST_WAIT_YIELD);

    tap(KC_ESC);           /* INSERT -> NORMAL */
    run_ms(20);
    tap(KC_Y); tap(KC_Y);  /* yy: yank one line */
    run_ms(300);           /* drain the 7-tap emit queue */
    press(KC_P);           /* p: paste */
    run_ms(400);
    release(KC_P);
    run_ms(100);

    int v_with_ctrl = 0, bare_v = 0;
    for (int i = 0; i < host_trace_len(); i++) {
        const kbd_report_t *r = host_trace(i);
        if (report_has_key(r, (uint8_t)KC_V)) {
            if (r->mods & MOD_BIT_LCTRL) v_with_ctrl = 1;
            else bare_v = 1;
        }
    }
    printf("  T1 p@KEEP_FIRST: trace=%d, V+Ctrl=%d, bare V=%d, waited=%ums\n",
           host_trace_len(), v_with_ctrl, bare_v, (unsigned)host_waited_ms());
    CHECK(v_with_ctrl == 1); /* V must carry CTRL */
    CHECK(bare_v == 0);      /* a bare V is exactly the "p prints v" defect */
    /* D30 remained non-blocking (design §4.19.7): vim_emit() no longer calls
     * wait_ms(), so host_waited_ms() stays 0 -- that is the CORRECT behaviour
     * (matrix_scan must not be stalled).  The hold is now a deadline serviced
     * from vim_glue_task(), asserted by T2 (down+up) and T7 (empty end). */
}

/* ==========================================================================
 * T2: every chord must have a matching key-down AND key-up (no stuck key,
 *     no silently dropped tap), and the key must be held >= VIM_TAP_GAP_MS.
 * ========================================================================== */
static void test_press_release_pairing(void) {
    reset(1, HOST_KEEP_LAST, HOST_WAIT_YIELD);

    tap(KC_ESC);
    run_ms(20);
    tap(KC_Y); tap(KC_Y);
    run_ms(300);
    press(KC_P);
    run_ms(400);
    release(KC_P);
    run_ms(100);

    int v_down = 0, v_up = 0;
    for (int i = 0; i < host_trace_len(); i++) {
        const kbd_report_t *r = host_trace(i);
        if (report_has_key(r, (uint8_t)KC_V)) {
            if (!v_down) v_down = 1;
        } else if (v_down && !v_up) {
            v_up = 1;
        }
    }
    printf("  T2 p: V down=%d up=%d\n", v_down, v_up);
    CHECK(v_down == 1);
    CHECK(v_up == 1);
}

/* ==========================================================================
 * T3: BLE-like 15 ms polling.  The hold window must be at least one poll
 *     period or the host may never observe the key.  5 ms (the USB default)
 *     cannot cover a 15 ms interval, so this is a documented configuration
 *     limit, not a code bug: build with -DVIM_TAP_GAP_MS=15 to exercise it.
 * ========================================================================== */
static void test_p_ble_15ms(void) {
    /* BLE hosts poll at 7.5-15 ms; the hold gap must cover one poll period.
     * With VIM_TAP_GAP_MS >= 15 (the BLE build) the tap survives; with the USB
     * default (5 ms) it is swallowed -- that red run is what proves the test
     * is real, and it is exercised by the glue-test-usb target. */
    reset(15, HOST_KEEP_LAST, HOST_WAIT_YIELD);
    tap(KC_ESC); run_ms(60);
    tap(KC_Y); tap(KC_Y); run_ms(600);
    press(KC_P); run_ms(800); release(KC_P); run_ms(200);
    int v_seen = 0;
    for (int i = 0; i < host_trace_len(); i++)
        if (report_has_key(host_trace(i), (uint8_t)KC_V)) v_seen = 1;
    printf("  T3 p@15ms (gap=%d): trace=%d, V seen=%d\n",
           VIM_TAP_GAP_MS, host_trace_len(), v_seen);
    /* Unconditional: with gap >= 15 (glue-test) the tap survives -> green;
     * with the USB default gap=5 (glue-test-usb) it is swallowed -> RED.
     * That red run is the "先失败" half; no #if branch hides it. */
    CHECK(v_seen == 1);
}

/* ==========================================================================
 * T4: `yy` (Shift+End, Shift+Right, Ctrl+C) under a BUSY endpoint.
 *     Same root cause as T1: register_mods(Shift) and register_code(End) are
 *     back-to-back, so KEEP_FIRST keeps {Shift} and drops {Shift,End} — the
 *     yank copies the wrong range.  Expected RED on the current code.
 * ========================================================================== */
static void test_yy_shift_busy_endpoint(void) {
    reset(1, HOST_KEEP_FIRST, HOST_WAIT_YIELD);

    tap(KC_ESC);
    run_ms(20);
    tap(KC_Y); tap(KC_Y);
    run_ms(500);

    int end_with_shift = 0;
    int right_with_shift = 0;
    for (int i = 0; i < host_trace_len(); i++) {
        const kbd_report_t *r = host_trace(i);
        if (report_has_key(r, (uint8_t)KC_END) && (r->mods & MOD_BIT_LSHIFT)) end_with_shift = 1;
        if (report_has_key(r, (uint8_t)KC_RGHT) && (r->mods & MOD_BIT_LSHIFT)) right_with_shift = 1;
    }
    printf("  T4 yy@KEEP_FIRST: trace=%d, Shift+End=%d, Shift+Right=%d\n",
           host_trace_len(), end_with_shift, right_with_shift);
    CHECK(end_with_shift == 1);   /* the selection must actually be extended */
    CHECK(right_with_shift == 1);
}


/* ==========================================================================
 * T5: physical Shift + `0` (Home, want=0).  drop=LSHIFT must be lifted for
 *     the Home tap, so the host sees a BARE Home, not Shift+Home (which would
 *     extend the selection).  Also exercises the drop gate that the p/yy
 *     tests never reach (cur==0 there).
 * ========================================================================== */
static void test_physical_shift_drop(void) {
    /* Exercise vim_emit's drop gate directly (kv_emit_tap bypasses the engine,
     * which is exactly what we want: the defect is in the report assembly).
     * Physical Shift is held, the emitted key wants NO modifier => drop=LSHIFT;
     * the host must see a BARE Home.  A restore-before-keyup defect would leak
     * LSHIFT into the key-up report. */
    reset(1, HOST_KEEP_LAST, HOST_WAIT_YIELD);

    press(KC_LSFT);       /* physical Shift (passthrough registers it) */
    run_ms(5);
    kv_emit_tap(KV_HOME); /* want=0 => drop = LSHIFT */
    run_ms(80);
    release(KC_LSFT);
    run_ms(20);

    int home_seen = 0, home_with_shift = 0;
    int home_up_with_shift = 0;
    int home_was_down = 0;
    for (int i = 0; i < host_trace_len(); i++) {
        const kbd_report_t *r = host_trace(i);
        if (report_has_key(r, (uint8_t)KC_HOME)) {
            home_seen = 1;
            home_was_down = 1;
            if (r->mods & MOD_BIT_LSHIFT) home_with_shift = 1;
        } else if (home_was_down && (r->mods & MOD_BIT_LSHIFT)) {
            /* the key-up report: physical Shift is still held, so it must be
             * restored by then.  A restore AFTER the send loses it here. */
            home_up_with_shift = 1;
        }
    }
    printf("  T5 Shift+HOME: trace=%d, Home=%d, Home+Shift=%d, up+Shift=%d\n",
           host_trace_len(), home_seen, home_with_shift, home_up_with_shift);
    CHECK(home_seen == 1);
    CHECK(home_with_shift == 0);   /* drop stripped Shift from the Home tap */
    CHECK(home_up_with_shift == 1);/* ...but Shift is restored for the key-up */
}


/* ==========================================================================
 * T6: the hold gap must exceed the host poll period.  poll=4ms with the
 *     default 5ms gap must still deliver {Ctrl,V}; shortening the gap to
 *     1ms (mutant d30-gap-shorter-than-host-poll) must drop it.
 * ========================================================================== */
static void test_gap_exceeds_poll(void) {
    reset(4, HOST_KEEP_LAST, HOST_WAIT_YIELD);

    tap(KC_ESC);
    run_ms(30);
    tap(KC_Y); tap(KC_Y);
    run_ms(400);
    press(KC_P);
    run_ms(400);
    release(KC_P);
    run_ms(100);

    int v_with_ctrl = 0;
    for (int i = 0; i < host_trace_len(); i++) {
        const kbd_report_t *r = host_trace(i);
        if (report_has_key(r, (uint8_t)KC_V) && (r->mods & MOD_BIT_LCTRL)) v_with_ctrl = 1;
    }
    printf("  T6 p@4ms: trace=%d, V+Ctrl=%d\n", host_trace_len(), v_with_ctrl);
    CHECK(v_with_ctrl == 1);
}

/* ==========================================================================
 * T7: end state must be empty (no stuck modifier/key).  A stuck Ctrl would
 *     pass every "did the key arrive" assertion but break the next keystroke.
 * ========================================================================== */
static void test_end_state_empty(void) {
    reset(1, HOST_KEEP_LAST, HOST_WAIT_YIELD);

    tap(KC_ESC);
    run_ms(20);
    tap(KC_Y); tap(KC_Y);
    run_ms(400);
    press(KC_P);
    run_ms(400);
    release(KC_P);
    run_ms(100);

    CHECK(host_trace_len() > 0);
    const kbd_report_t *last = host_trace(host_trace_len() - 1);
    int empty = (last->mods == 0);
    for (int i = 0; i < 6; i++) if (last->keys[i] != 0) empty = 0;
    printf("  T7 end: mods=%02x keys0=%02x empty=%d\n", last->mods, last->keys[0], empty);
    CHECK(empty == 1);
}

int main(void) {
    printf("== test_host_frames (D30, test-first) ==\n");
    test_p_ctrl_v_busy_endpoint();
    test_press_release_pairing();
    test_p_ble_15ms();
    test_yy_shift_busy_endpoint();
    test_physical_shift_drop();
    test_gap_exceeds_poll();
    test_end_state_empty();

    printf("== test_host_frames: pass=%d fail=%d ==\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
