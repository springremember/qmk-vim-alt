/* test_func_prefix_b.c — functional tests for vim readme.md §6 (前缀键).
 *
 * Scope (readme §6 "前缀键", §1/§5/§11):
 *   P1  `g` 前缀:  `gg` -> 文档首 = host Ctrl+Home (§2 移动表)
 *   P2  `Z` 前缀:  `ZZ` -> 保存   = host Ctrl+S   (§6 只承诺"保存")
 *   P3  `z` 前缀:  readme §6 只定义 g/Z，`z` 不是引擎前缀 —— 不支持时按
 *                  §11「其余非 vim 键码一律原样透传」处理（或等价的 KC_NO 吞键）；
 *                  两种都接受，但**不得**产生 pending、不得偷换成别的命令。
 *   P4  非法前缀组合: 「按到其它键则清空前缀并把该键当新命令重新识别；
 *                  非 vim 键则原样透传」——含 vim 键重新识别、非 vim 键透传、
 *                  pending 中按 Esc 只取消不发送、g+Z 重新识别为新的 Z 前缀。
 *
 * Assertions are made on the reports the HOST actually received (host_frame.c):
 * the firmware is driven one virtual millisecond at a time through
 * vim_keymap_common_task(); the host samples the single-slot endpoint every
 * 1 ms (KEEP_LAST).  A consumed press must not reach the host; an emitted
 * command must reach it as an intact report (modifier + key in one report),
 * and the final report must be empty (no stuck key / modifier).
 *
 * This file only adds a test; no product code is touched.
 *
 * Build (from engine/):
 *   cc -std=c11 -O2 -Iinclude -Isrc -DKV_HOST_FRAME_MODEL -DVIM_TAP_GAP_MS=15 \
 *      -DQMK_KEYBOARD_H='"qmk_stub.h"' -Itest/glue -I/tmp/gluework \
 *      -o /tmp/t_pfx_b src/engine.c src/command.c src/classify.c src/ctx.c \
 *      src/emit.c ../qmk/vim_glue.c ../qmk/vim_keymap_common.c \
 *      test/glue/host_frame.c test/glue/test_func_prefix_b.c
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

static int g_pass, g_fail, g_case_fail;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (cond) {                                                          \
            g_pass++;                                                        \
        } else {                                                             \
            g_fail++;                                                        \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);           \
        }                                                                    \
    } while (0)

/* 0xFF = keep the mode in the engine state machine (legacy path, same as
 * test_glue.c).  The layer-mapped-mode experiments (design §4.19) are not what
 * §6 tests: here the engine itself must parse `g` / `Z` / `z`. */
static const vim_cfg_t g_cfg = {
    .fn_layer           = 4,
    .normal_layer       = 0xFF,
    .visual_layer       = 0xFF,
    .mouse_layer        = 0xFF,
    .shift_layer        = 0xFF,
    .ctrl_layer         = 0xFF,
    .trigger_kc         = TEST_TRIGGER_KC,
    .mod_win            = KC_RALT,
    .mod_mac            = KC_RGUI,
    .is_mac             = NULL,
    .link_ok            = NULL,
    .hold_ms            = 200,
    .shift_esc_enable   = true,
    .led_index          = 0,
    .insert_flash_color = 0,
    .hook_pre           = NULL,
    .hook_post_myfn     = NULL,
    .myfn_declared      = NULL,
    .myfn               = NULL,
    .vim_set_enabled    = NULL,
    .shortcuts          = vim_default_shortcuts,
};

/* ------------------------------------------------------------------ driving */

static bool press(uint16_t kc) {
    keyrecord_t r      = {0};
    r.event.pressed    = true;
    bool pass          = vim_pipeline_process(kc, &r, &g_cfg);
    if (pass) register_code(kc); /* pass-through: QMK would register it itself */
    return pass;
}

static bool release(uint16_t kc) {
    keyrecord_t r   = {0};
    r.event.pressed = false;
    bool pass       = vim_pipeline_process(kc, &r, &g_cfg);
    if (pass) unregister_code(kc);
    return pass;
}

/* Drive the firmware one virtual millisecond at a time.  The host samples at
 * its own 1 ms period inside host_advance_1ms(); the engine's emit queue is
 * serviced by vim_keymap_common_task (never kv_emit_flush_now, which would
 * collapse a whole command into one host frame). */
static void run_ms(uint32_t ms) {
    for (uint32_t i = 0; i < ms; i++) {
        host_advance_1ms();
        vim_keymap_common_task(host_now_ms());
    }
}

/* Realistic tap: hold the key for 2 ms so a pass-through key is visible to the
 * host, then release and let the queue/endpoint settle. */
static void tap(uint16_t kc) {
    press(kc);
    run_ms(2);
    release(kc);
    run_ms(2);
}

/* Shift-folded tap (Z): press physical Left Shift, then the key; the glue
 * folds the held Shift into KV_MOD_LSFT (=> KV_C_Z for z). */
static void tap_shifted(uint16_t kc) {
    press(KC_LSFT);
    run_ms(1);
    press(kc);
    run_ms(1);
    release(kc);
    release(KC_LSFT);
    run_ms(1);
}

/* Same, but the caller keeps physical Shift held across the call and releases
 * it later.  Needed when the key COMPLETES a command: vim_emit() drops the
 * physically-held Shift for the tap and restores it on the release report, so
 * releasing Shift inside the 15 ms hold window would restore a modifier the
 * host already saw released (stuck-Shift artifact of the host model).  A real
 * user keeps Shift down for the whole ZZ chord. */
static void tap_shifted_held(uint16_t kc) {
    press(kc);
    run_ms(2);
    release(kc);
    run_ms(2);
}

static void reset(void) {
    layer_state         = 0;
    default_layer_state = 0;
    host_reset(1, HOST_KEEP_LAST, HOST_WAIT_YIELD);
    vim_keymap_common_init();
}

static void enter_normal(void) {
    tap(KC_ESC); /* Insert -> Normal: the layer swallows the Esc, host sees none */
    run_ms(5);
}

/* -------------------------------------------------------------- trace utils */

static int report_has_key(const kbd_report_t *r, uint8_t kc) {
    for (int i = 0; i < 6; i++)
        if (r->keys[i] == kc) return 1;
    return 0;
}

static int report_is_empty(const kbd_report_t *r) {
    if (r->mods != 0) return 0;
    for (int i = 0; i < 6; i++)
        if (r->keys[i] != 0) return 0;
    return 1;
}

/* Number of host reports that contain `kc`. */
static int count_key(uint8_t kc) {
    int n = 0;
    for (int i = 0; i < host_trace_len(); i++)
        if (report_has_key(host_trace(i), kc)) n++;
    return n;
}

/* Number of host reports that contain `kc` AND all bits of `mod`. */
static int count_key_mod(uint8_t kc, uint8_t mod) {
    int n = 0;
    for (int i = 0; i < host_trace_len(); i++) {
        const kbd_report_t *r = host_trace(i);
        if (report_has_key(r, kc) && (r->mods & mod) == mod) n++;
    }
    return n;
}

/* Number of host reports that contain `kc` WITHOUT any bit of `mod`. */
static int count_key_nomod(uint8_t kc, uint8_t mod) {
    int n = 0;
    for (int i = 0; i < host_trace_len(); i++) {
        const kbd_report_t *r = host_trace(i);
        if (report_has_key(r, kc) && (r->mods & mod) == 0) n++;
    }
    return n;
}

static int last_report_empty(void) {
    if (host_trace_len() == 0) return 0;
    return report_is_empty(host_trace(host_trace_len() - 1));
}

/* Compact evidence dump: one bracket per report actually received. */
static void print_trace(const char *tag) {
    printf("  %s: reports=%d", tag, host_trace_len());
    for (int i = 0; i < host_trace_len(); i++) {
        const kbd_report_t *r = host_trace(i);
        printf(" [m=%02X", r->mods);
        for (int k = 0; k < 6; k++)
            if (r->keys[k]) printf(" k=%02X", r->keys[k]);
        printf("]");
    }
    printf("\n");
}

/* ---------------------------------------------------------------- P1: `gg` */

static void test_g_prefix_gg(void) {
    reset();
    enter_normal();
    CHECK(kv_get_mode() == KV_MODE_NORMAL);

    /* First `g`: consumed as the prefix; it must NOT be typed into the host. */
    press(KC_G);
    run_ms(3);
    CHECK(kv_pending() == true);      /* g prefix pending (readme §6) */
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    CHECK(count_key(KC_G) == 0);      /* prefix key never reaches the host */
    CHECK(host_trace_len() == 0);     /* and it emits nothing on its own */
    release(KC_G);
    run_ms(2);

    /* Second `g`: `gg` -> Ctrl+Home (readme §2: 文档首). */
    press(KC_G);
    run_ms(3);
    CHECK(kv_pending() == false);     /* prefix consumed when completed */
    release(KC_G);
    run_ms(120);                      /* drain the emit queue + 15 ms tap hold */

    int home_ctrl = count_key_mod(KC_HOME, MOD_BIT_LCTRL);
    int home_bare = count_key_nomod(KC_HOME, MOD_BIT_LCTRL);
    printf("  P1 evidence: Ctrl+Home reports=%d, bare-Home=%d, G leaked=%d, last-empty=%d\n",
           home_ctrl, home_bare, count_key(KC_G), last_report_empty());
    print_trace("P1 gg");
    CHECK(home_ctrl == 1);            /* exactly one Ctrl+Home to the host */
    CHECK(home_bare == 0);            /* never a bare Home (wrong direction/range) */
    CHECK(count_key(KC_G) == 0);      /* no `g` characters typed */
    CHECK(kv_get_mode() == KV_MODE_NORMAL); /* gg is a move: stays in Normal */
    CHECK(last_report_empty());       /* no stuck Ctrl / Home */
}

/* ---------------------------------------------------------------- P2: `ZZ` */

static void test_Z_prefix_ZZ(void) {
    reset();
    enter_normal();

    /* First `Z`: consumed as the prefix; must not type `Z` nor save early. */
    tap_shifted(KC_Z);
    CHECK(kv_pending() == true);      /* Z prefix pending (readme §6) */
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    CHECK(count_key(KC_Z) == 0);      /* prefix key never reaches the host */
    CHECK(count_key(KC_S) == 0);      /* no save before the second Z */

    /* Second `Z`: `ZZ` -> 保存 (readme §6) = host Ctrl+S.  Keep Shift held
     * until the Ctrl+S chord has completed its 15 ms tap hold (the engine
     * restores the held Shift on the chord's release report). */
    press(KC_LSFT);
    run_ms(1);
    tap_shifted_held(KC_Z);
    CHECK(kv_pending() == false);
    run_ms(120);
    release(KC_LSFT);
    run_ms(5);

    int s_ctrl = count_key_mod(KC_S, MOD_BIT_LCTRL);
    int s_bare = count_key_nomod(KC_S, MOD_BIT_LCTRL);
    printf("  P2 evidence: Ctrl+S reports=%d, bare-S=%d, Z leaked=%d, last-empty=%d\n",
           s_ctrl, s_bare, count_key(KC_Z), last_report_empty());
    print_trace("P2 ZZ");
    CHECK(s_ctrl == 1);               /* exactly one save chord */
    CHECK(s_bare == 0);               /* never a bare `s` (would insert text) */
    CHECK(count_key(KC_Z) == 0);      /* no `Z` characters typed */
    CHECK(kv_get_mode() == KV_MODE_NORMAL); /* save does not enter Insert */
    CHECK(last_report_empty());       /* no stuck Ctrl / S */

    /* Readme §6 only promises "保存" (save).  Vim's full ZZ also quits; record
     * what the engine actually emits instead of failing on an unspecified bit. */
    printf("  P2 note: readme §6 = 'ZZ（保存）'; emitted Ctrl+S only, quit-key reports:"
           " Q=%d W=%d (informational; §6 does not require a quit chord)\n",
           count_key(KV_Q), count_key(KV_W));
}

/* --------------------------------------------------- P3: `z` is not a prefix */

static void test_z_not_supported(void) {
    reset();
    enter_normal();

    /* readme §6 defines ONLY g and Z as prefixes.  `z` must therefore be a
     * plain non-vim key: either passed through (§11) or swallowed as a no-op.
     * Either way it must not become a pending prefix. */
    bool pass = press(KC_Z);
    CHECK(kv_pending() == false);     /* z must NOT create/keep pending */
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    run_ms(3);
    release(KC_Z);
    run_ms(3);

    int z_host = count_key(KC_Z);
    int z_ctrl = count_key_mod(KC_Z, MOD_MASK_CTRL);
    printf("  P3 evidence: press-pass=%d, host-Z reports=%d (Ctrl+Z=%d), pending-after=%d\n",
           pass, z_host, z_ctrl, kv_pending());
    if (pass) {
        /* Documented behaviour (§11): unsupported/non-vim key passes through. */
        CHECK(z_host == 1);
        CHECK(z_ctrl == 0);
    } else {
        /* Alternative allowed outcome: consumed as KC_NO (nothing emitted). */
        CHECK(z_host == 0);
    }
    CHECK(count_key(KC_S) == 0);      /* z is not a hidden save prefix */
    CHECK(count_key(KC_HOME) == 0);   /* ...nor a hidden motion prefix */

    /* The critical part: `z` must not swallow or alter the NEXT key.  `j` is a
     * fresh Normal motion and must produce exactly one Down arrow. */
    tap(KC_J);
    run_ms(80);
    int down = count_key(KC_DOWN);
    printf("  P3 evidence: after z, `j` -> Down reports=%d, pending=%d, last-empty=%d\n",
           down, kv_pending(), last_report_empty());
    print_trace("P3 z + j");
    CHECK(down == 1);
    CHECK(count_key_nomod(KC_DOWN, MOD_MASK_CTRL | MOD_MASK_SHIFT) == 1);
    CHECK(kv_pending() == false);
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    CHECK(last_report_empty());
}

/* ------------------------------- P4a: g + vim key -> clear + re-identify --- */

static void test_illegal_prefix_reidentify_x(void) {
    reset();
    enter_normal();

    press(KC_G);
    run_ms(2);
    release(KC_G);
    run_ms(2);
    CHECK(kv_pending() == true);

    /* `gx` is not a command: g prefix must be cleared and `x` re-identified as
     * the delete-char command (Shift+Right then Ctrl+X). */
    tap(KC_X);
    CHECK(kv_pending() == false);
    run_ms(120);

    int right_shift = count_key_mod(KC_RGHT, MOD_BIT_LSHIFT);
    int right_plain = count_key_nomod(KC_RGHT, MOD_BIT_LSHIFT);
    int x_ctrl      = count_key_mod(KC_X, MOD_BIT_LCTRL);
    int x_plain     = count_key_nomod(KC_X, MOD_BIT_LCTRL);
    printf("  P4a evidence: Shift+Right=%d, bare-Right=%d, Ctrl+X=%d, bare-X=%d, G leaked=%d\n",
           right_shift, right_plain, x_ctrl, x_plain, count_key(KC_G));
    print_trace("P4a g+x");
    CHECK(right_shift == 1);          /* x really executed as delete-char */
    CHECK(right_plain == 0);
    CHECK(x_ctrl == 1);
    CHECK(x_plain == 0);              /* not a literal `x` character */
    CHECK(count_key(KC_G) == 0);      /* prefix produced no output */
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    CHECK(last_report_empty());
}

/* ------------------------------- P4b: Z + vim key -> clear + re-identify --- */

static void test_illegal_prefix_Z_then_j(void) {
    reset();
    enter_normal();

    tap_shifted(KC_Z);
    CHECK(kv_pending() == true);

    /* `Zj` is not a command: clear Z, then treat `j` as a fresh motion. */
    tap(KC_J);
    CHECK(kv_pending() == false);
    run_ms(80);

    printf("  P4b evidence: Down=%d, Ctrl+S=%d, Z leaked=%d, last-empty=%d\n",
           count_key(KC_DOWN), count_key(KC_S), count_key(KC_Z), last_report_empty());
    print_trace("P4b Z+j");
    CHECK(count_key(KC_DOWN) == 1);   /* j executed exactly once */
    CHECK(count_key_nomod(KC_DOWN, MOD_MASK_CTRL | MOD_MASK_SHIFT) == 1);
    CHECK(count_key(KC_S) == 0);      /* no partial ZZ save */
    CHECK(count_key(KC_Z) == 0);
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    CHECK(last_report_empty());
}

/* ----------------------------- P4c: prefix + non-vim key -> pass through --- */

static void test_illegal_prefix_passthrough_f5(void) {
    reset();
    enter_normal();

    press(KC_G);
    run_ms(2);
    release(KC_G);
    run_ms(2);
    CHECK(kv_pending() == true);

    /* readme §6: a non-vim key clears the prefix and is passed through as-is. */
    bool pass = press(KC_F5);
    CHECK(pass == true);              /* strict clear then passthrough */
    CHECK(kv_pending() == false);     /* pending cleared by the non-vim key */
    run_ms(3);
    release(KC_F5);
    run_ms(3);

    printf("  P4c evidence: F5 host reports=%d, Home=%d, G leaked=%d, pending=%d\n",
           count_key(KC_F5), count_key(KC_HOME), count_key(KC_G), kv_pending());
    print_trace("P4c g+F5");
    CHECK(count_key(KC_F5) == 1);     /* F5 reached the host unchanged */
    CHECK(count_key(KC_HOME) == 0);   /* no `gg` was fabricated */
    CHECK(count_key(KC_G) == 0);
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    CHECK(last_report_empty());
}

/* ----------------------- P4d: pending + Esc -> cancel only, emit nothing --- */

static void test_illegal_prefix_esc_cancel(void) {
    reset();
    enter_normal();

    press(KC_G);
    run_ms(2);
    release(KC_G);
    run_ms(2);
    CHECK(kv_pending() == true);

    /* readme §1: pending + Esc cancels the pending command and sends NOTHING. */
    bool pass = press(KC_ESC);
    CHECK(pass == false);             /* consumed by the engine, not the host */
    CHECK(kv_pending() == false);     /* pending cleared */
    CHECK(kv_get_mode() == KV_MODE_NORMAL); /* stays in Normal (not a mode toggle) */
    run_ms(2);
    release(KC_ESC);
    run_ms(10);

    printf("  P4d evidence: Esc passed=%d, host reports=%d, mode=%d\n",
           pass, host_trace_len(), (int)kv_get_mode());
    print_trace("P4d g+Esc");
    CHECK(host_trace_len() == 0);     /* cancel must not emit a key */
    CHECK(kv_pending() == false);
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
}

/* ------------------- P4e: g + Z -> re-identify as a NEW Z prefix -> ZZ --- */

static void test_illegal_prefix_then_new_prefix(void) {
    reset();
    enter_normal();

    press(KC_G);
    run_ms(2);
    release(KC_G);
    run_ms(2);
    CHECK(kv_pending() == true);

    /* `g` + `Z`: the Z clears the g prefix and becomes a fresh Z prefix. */
    tap_shifted(KC_Z);
    CHECK(kv_pending() == true);      /* re-identified as the Z prefix */
    CHECK(count_key(KC_S) == 0);      /* not a completed command yet */

    /* Third key Z completes the new prefix: ZZ -> save.  Shift stays held
     * across the emitted chord (see tap_shifted_held). */
    press(KC_LSFT);
    run_ms(1);
    tap_shifted_held(KC_Z);
    CHECK(kv_pending() == false);
    run_ms(120);
    release(KC_LSFT);
    run_ms(5);

    printf("  P4e evidence: Ctrl+S=%d, Home=%d, Z leaked=%d, last-empty=%d\n",
           count_key_mod(KC_S, MOD_BIT_LCTRL), count_key(KC_HOME),
           count_key(KC_Z), last_report_empty());
    print_trace("P4e g+Z+Z");
    CHECK(count_key_mod(KC_S, MOD_BIT_LCTRL) == 1);
    CHECK(count_key(KC_HOME) == 0);   /* g did NOT combine into gg */
    CHECK(count_key(KC_Z) == 0);
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    CHECK(last_report_empty());
}

/* ------------------------------------------------------------------- runner */

typedef void (*test_fn)(void);

static void run_case(const char *id, const char *name, test_fn fn) {
    int p0 = g_pass, f0 = g_fail;
    printf("\n-- %s: %s --\n", id, name);
    fn();
    int p = g_pass - p0;
    int f = g_fail - f0;
    printf("RESULT %s %s: %s (checks: %d passed, %d failed)\n",
           id, name, f ? "FAIL" : "PASS", p, f);
    if (f) g_case_fail++;
}

int main(void) {
    printf("== test_func_prefix_b (readme §6: g / Z / z / illegal prefixes) ==\n");

    run_case("P1", "g prefix: gg -> Ctrl+Home", test_g_prefix_gg);
    run_case("P2", "Z prefix: ZZ -> save (Ctrl+S)", test_Z_prefix_ZZ);
    run_case("P3", "z prefix: unsupported -> KC_NO / pass-through", test_z_not_supported);
    run_case("P4a", "illegal g+x -> clear pending + re-identify x", test_illegal_prefix_reidentify_x);
    run_case("P4b", "illegal Z+j -> clear pending + fresh j", test_illegal_prefix_Z_then_j);
    run_case("P4c", "illegal g+F5 -> clear pending + pass F5", test_illegal_prefix_passthrough_f5);
    run_case("P4d", "pending g+Esc -> cancel only, emit nothing", test_illegal_prefix_esc_cancel);
    run_case("P4e", "g+Z -> re-identify Z prefix; ZZ saves", test_illegal_prefix_then_new_prefix);

    printf("\n== test_func_prefix_b: pass=%d fail=%d, cases failed=%d ==\n",
           g_pass, g_fail, g_case_fail);
    return g_fail ? 1 : 0;
}
