/* test_func_visual_b.c — functional coverage "B" for the vim engine.
 *
 * Scope (authority: vim/readme.md; sequences cross-checked against
 * vim/testcase.md §2/§5/§6/§7/§8):
 *   §4  insert keys i/I/a/A/o/O -> INSERT and their host key sequence
 *   §5  counts: 3j, 2d3w (pre/post count multiply per readme §5), dw3j
 *       (a count pressed *after* a finished command is a new prefix), 3G
 *       (G drops counts)
 *   §6  prefixes g (gg) and Z (ZZ), strict-clear re-identification, and the
 *       documented "z is not a vim key -> pass through" behaviour
 *   §7  Visual / Visual-Line: v, V, Esc, d/c/y (both modes), o as the
 *       documented illegal key, v<->V toggle
 *   §11 unsupported commands H/M/L, % and * must not be executed: they are
 *       non-vim keycodes and pass through untouched (KC_NO would also be
 *       acceptable; the implementation passes them through)
 *   §10 RGB state colour table, checked by calling vim_rgb_state_color()
 *       directly (no host trace involved), plus the insert-flash window
 *
 * Every assertion is on the *host reports actually received* (host_trace via
 * test/glue/host_frame.c), never on an internal call log.  Taps are emitted
 * with the non-blocking VIM_TAP_GAP_MS hold, so the test advances the virtual
 * 1 kHz clock and drains the emit queue before collecting the trace.
 *
 * Two probes are deliberately expected to be RED (recorded as MISSING, they do
 * not make the readme contract fail): the checklist asks for a `z` prefix and
 * for Visual/Visual-Line `o` (swap the active end), neither of which readme §6/§7 provides
 * (readme §7 classifies unlisted keys in Visual, including `o`, as illegal
 * keys that are swallowed).  The rest is green against this tree.
 *
 * Test-only: no product code is touched.  Standalone translation unit, not
 * part of Makefile GLUE_TESTS.  Build from engine/:
 *   cc -std=c11 -O2 -Iinclude -Isrc -DKV_HOST_FRAME_MODEL -DVIM_TAP_GAP_MS=15 \
 *      -DQMK_KEYBOARD_H='"qmk_stub.h"' -Itest/glue -I/tmp/gluework \
 *      -o /tmp/t_visual_b $(find src -name '*.c') ../qmk/vim_glue.c ../qmk/vim_keymap_common.c \
 *      test/glue/host_frame.c test/glue/test_func_visual_b.c
 */
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "qmk_stub.h"
#include "host_frame.h"
#include "qmk-vim-fn/engine/include/kv.h"
#include "qmk-vim-fn/qmk/vim_glue.h"
#include "emit.h" /* kv_emit_pending() */
#include "qmk-vim-fn/qmk/vim_keymap_common.h"

/* host_frame.c provides the whole host/QMK API; only the layer globals are
 * owned by the test TU (same split as test_host_frames.c). */
layer_state_t layer_state         = 0;
layer_state_t default_layer_state = 0;

/* M is not in qmk_stub.h; 0x10 is the HID usage id used by kv_kc.h (KV_M). */
#define KC_M_HID 0x10

/* ======================================================================
 * Keyboard configuration (legacy engine-driven modes: 0xFF layers).
 * ====================================================================== */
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
    .insert_flash_color = 0xFF8000, /* orange, as both shipped keyboards */
    .hook_pre           = NULL,
    .hook_post_myfn     = NULL,
    .myfn_declared      = NULL,
    .myfn               = NULL,
    .vim_set_enabled    = NULL,
    .shortcuts          = vim_default_shortcuts,
};

/* ======================================================================
 * Bookkeeping: one CASE = one readme requirement, with PASS/FAIL + evidence.
 * ====================================================================== */
static int g_pass, g_fail, g_missing;
static const char *g_case = "-";
static int g_case_fail0;
static int g_case_missing0;

/* Per-case result table (printed at the end: every requirement PASS/FAIL). */
#define CASE_MAX 64
static const char *s_case_id[CASE_MAX];
static char        s_case_status[CASE_MAX]; /* 'P' pass, 'F' fail, 'M' missing */
static int         s_case_n;

#define CHECK(cond)                                                            \
    do {                                                                       \
        if (cond) {                                                            \
            g_pass++;                                                          \
        } else {                                                               \
            g_fail++;                                                          \
            printf("  FAIL %s:%d [%s] %s\n", __FILE__, __LINE__, g_case, #cond); \
        }                                                                      \
    } while (0)

/* A checklist item the readme does not provide: red, recorded, exit code 2. */
#define MISSING(cond, what)                                                    \
    do {                                                                       \
        if (cond) {                                                            \
            g_pass++;                                                          \
        } else {                                                               \
            g_missing++;                                                       \
            printf("  MISSING [%s] %s\n", g_case, what);                       \
        }                                                                      \
    } while (0)

static void case_begin(const char *id, const char *desc) {
    g_case           = id;
    g_case_fail0     = g_fail;
    g_case_missing0  = g_missing;
    printf("\n== %s: %s\n", id, desc);
}

/* case_end() lives after the host-trace helpers (it prints the trace). */

/* ======================================================================
 * Host emulation: feed the pipeline, mirror pass-through keys to the host the
 * way QMK would (register on a passed press, unregister on a passed release).
 * ====================================================================== */
static bool feed_cfg(uint16_t kc, bool pressed, const vim_cfg_t *cfg) {
    keyrecord_t r = {0};
    r.event.pressed = pressed;
    bool pass = vim_pipeline_process(kc, &r, cfg);
    if (pressed) {
        if (pass) register_code(kc);
    } else if (pass) {
        unregister_code(kc);
    }
    return pass;
}

static bool feed(uint16_t kc, bool pressed) { return feed_cfg(kc, pressed, &g_cfg); }

static void tap(uint16_t kc) {
    feed(kc, true);
    feed(kc, false);
}

/* One virtual millisecond, exactly like matrix_scan() at 1 kHz. */
static void run_ms(uint32_t ms) {
    for (uint32_t i = 0; i < ms; i++) {
        host_advance_1ms();
        vim_keymap_common_task(host_now_ms());
    }
}

/* Drain the non-blocking emit queue and release its last held tap. */
static void drain(void) {
    uint32_t start = host_now_ms();
    while ((uint32_t)(host_now_ms() - start) < 2000u) {
        host_advance_1ms();
        vim_keymap_common_task(host_now_ms());
        if (kv_emit_pending() == 0) break;
    }
    run_ms(VIM_TAP_GAP_MS + 3);
}

static void reset_all(void) {
    layer_state         = 0;
    default_layer_state = 0;
    vim_keymap_common_init(); /* engine -> vim on, INSERT; clears layer statics */
    host_reset(1, HOST_KEEP_LAST, HOST_WAIT_YIELD);
    run_ms(2);
}

/* INSERT -> NORMAL: the shared Esc toggle swallows the key (no host Esc). */
static void to_normal(void) {
    tap(KC_ESC);
    run_ms(5);
}

static void shift_down(void) {
    feed(KC_LSFT, true);
    run_ms(2);
}
static void shift_up(void) {
    feed(KC_LSFT, false);
    run_ms(2);
}

/* Tap a key that must survive on its own (passed through): the press has to be
 * sampled by the host before the release, otherwise KEEP_LAST collapses both
 * edges into the released state and the trace loses the key. */
static bool hold_tap(uint16_t kc) {
    bool p1 = feed(kc, true);
    run_ms(3);
    bool p2 = feed(kc, false);
    run_ms(3);
    return p1 && p2;
}

/* Shift held + key: used for I/A/O/V/ZZ/G/... command keys. */
static void shift_tap(uint16_t kc) {
    shift_down();
    tap(kc);
    drain();
    shift_up();
}

/* ======================================================================
 * Host-trace inspection: a "key event" is the first report in which a key
 * appears (reports that only change the modifier byte add no event).
 * ====================================================================== */
typedef struct {
    uint8_t key;
    uint8_t mods;
} ev_t;

#define EV_MAX 256
static ev_t s_ev[EV_MAX];
static int  s_ev_n;

static void collect_events(void) {
    s_ev_n = 0;
    uint8_t prev[6] = {0};
    for (int i = 0; i < host_trace_len(); i++) {
        const kbd_report_t *r = host_trace(i);
        for (int k = 0; k < 6; k++) {
            uint8_t kc = r->keys[k];
            if (!kc) continue;
            int was = 0;
            for (int j = 0; j < 6; j++) {
                if (prev[j] == kc) {
                    was = 1;
                    break;
                }
            }
            if (!was && s_ev_n < EV_MAX) {
                s_ev[s_ev_n].key  = kc;
                s_ev[s_ev_n].mods = r->mods;
                s_ev_n++;
            }
        }
        memcpy(prev, r->keys, sizeof prev);
    }
}

static const char *key_name(uint16_t kc) {
    static char bufs[4][24];
    static int  slot;
    char *b = bufs[slot];
    slot = (slot + 1) & 3;
    switch (kc) {
        case KC_LEFT: return "LEFT";
        case KC_RGHT: return "RGHT";
        case KC_UP:   return "UP";
        case KC_DOWN: return "DOWN";
        case KC_HOME: return "HOME";
        case KC_END:  return "END";
        case KC_ESC:  return "ESC";
        case KC_ENT:  return "ENT";
        case KC_SPC:  return "SPC";
        case KC_TAB:  return "TAB";
        case KC_BSPC: return "BSPC";
        case KC_DEL:  return "DEL";
        case KC_A:    return "a";
        case KC_C:    return "C";
        case KC_F5:   return "F5";
        case KC_5:    return "5";
        case KC_8:    return "8";
        case KC_X:    return "X";
        case KC_S:    return "S";
        case KC_Z:    return "z";
        case KC_H:    return "H";
        case KC_M_HID: return "M";
        case KC_L:    return "L";
        default:
            snprintf(b, 24, "0x%02X", kc);
            return b;
    }
}

static void print_mods(uint8_t mods) {
    if (!(mods & 0x1F)) {
        putchar('-');
        return;
    }
    if (mods & MOD_BIT_LCTRL) putchar('C');
    if (mods & MOD_BIT_LSHIFT) putchar('S');
    if (mods & MOD_BIT_LALT) putchar('A');
    if (mods & MOD_BIT_LGUI) putchar('G');
}

static void print_ev_list(const ev_t *list, int n) {
    if (n == 0) {
        printf("(none)");
        return;
    }
    for (int i = 0; i < n; i++) {
        if (i) printf(" ");
        printf("%s[", key_name(list[i].key));
        print_mods(list[i].mods);
        printf("]");
    }
}

static const char *mode_str(kv_mode_t m) {
    switch (m) {
        case KV_MODE_INSERT: return "INSERT";
        case KV_MODE_NORMAL: return "NORMAL";
        case KV_MODE_VISUAL: return "VISUAL";
        case KV_MODE_VISUAL_LINE: return "VISUAL-LINE";
        case KV_MODE_MOUSE: return "MOUSE";
        default: return "?";
    }
}

/* Exact ordered (key, mods) sequence. */
static bool seq_eq(const ev_t *want, int n) {
    if (s_ev_n != n) return false;
    for (int i = 0; i < n; i++) {
        if (s_ev[i].key != want[i].key || s_ev[i].mods != want[i].mods) return false;
    }
    return true;
}

/* Convenience: build an expected event. */
static ev_t E(uint16_t kc, uint8_t mods) {
    ev_t e = {(uint8_t)kc, mods};
    return e;
}

#define M_CS (MOD_BIT_LCTRL | MOD_BIT_LSHIFT)

/* One line per case: status + state + the exact host key events observed. */
static void case_end(const char *extra) {
    collect_events();
    char status;
    if (g_fail != g_case_fail0) status = 'F';
    else if (g_missing != g_case_missing0) status = 'M';
    else status = 'P';
    if (s_case_n < CASE_MAX) {
        s_case_id[s_case_n]     = g_case;
        s_case_status[s_case_n] = status;
        s_case_n++;
    }
    printf("  => %s %s", status == 'P' ? "PASS" : status == 'F' ? "FAIL" : "MISSING",
           g_case);
    if (status == 'F') printf(" (%d check(s) failed)", g_fail - g_case_fail0);
    if (status == 'M') printf(" (%d checklist gap(s) recorded)", g_missing - g_case_missing0);
    printf("\n  evidence: mode=%s pending=%d vim=%d events=", mode_str(kv_get_mode()),
           kv_pending(), kv_vim_enabled());
    print_ev_list(s_ev, s_ev_n);
    if (extra && extra[0]) printf(" | %s", extra);
    printf("\n");
}

/* ======================================================================
 * §4 INSERT: i I a A o O -> INSERT, with the documented host sequence
 *    i: -, I: Home, a: Right, A: End, o: End,Shift+Enter,
 *    O: Home,Shift+Enter,Up
 * ====================================================================== */
static void test_insert_keys(void) {
    ev_t want[4];

    /* --- i ---------------------------------------------------------- */
    case_begin("B4-i", "readme §4: i -> INSERT in place (no host key)");
    reset_all();
    to_normal();
    tap(KC_I);
    drain();
    collect_events();
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(s_ev_n == 0);
    case_end(NULL);

    /* --- I ---------------------------------------------------------- */
    case_begin("B4-I", "readme §4: I -> Home then INSERT; physical Shift stripped");
    reset_all();
    to_normal();
    shift_down();
    tap(KC_I);
    drain();
    shift_up();
    collect_events();
    want[0] = E(KC_HOME, 0);
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(seq_eq(want, 1));
    case_end(NULL);

    /* --- a ---------------------------------------------------------- */
    case_begin("B4-a", "readme §4: a -> Right then INSERT");
    reset_all();
    to_normal();
    tap(KC_A);
    drain();
    collect_events();
    want[0] = E(KC_RGHT, 0);
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(seq_eq(want, 1));
    case_end(NULL);

    /* --- A ---------------------------------------------------------- */
    case_begin("B4-A", "readme §4: A -> End then INSERT; physical Shift stripped");
    reset_all();
    to_normal();
    shift_down();
    tap(KC_A);
    drain();
    shift_up();
    collect_events();
    want[0] = E(KC_END, 0);
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(seq_eq(want, 1));
    case_end(NULL);

    /* --- o ---------------------------------------------------------- */
    case_begin("B4-o", "readme §4: o -> End, Shift+Enter, INSERT");
    reset_all();
    to_normal();
    tap(KC_O);
    drain();
    collect_events();
    want[0] = E(KC_END, 0);
    want[1] = E(KC_ENT, MOD_BIT_LSHIFT);
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(seq_eq(want, 2));
    case_end(NULL);

    /* --- O ---------------------------------------------------------- */
    case_begin("B4-O", "readme §4: O -> Home, Shift+Enter, Up, INSERT");
    reset_all();
    to_normal();
    shift_down();
    tap(KC_O);
    drain();
    shift_up();
    collect_events();
    want[0] = E(KC_HOME, 0);
    want[1] = E(KC_ENT, MOD_BIT_LSHIFT);
    want[2] = E(KC_UP, 0);
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(seq_eq(want, 3));
    case_end(NULL);

    /* --- count is dropped on insert keys (§5) ----------------------- */
    case_begin("B4-count", "readme §5: the count on an insert key is discarded (3i == i)");
    reset_all();
    to_normal();
    tap(KC_3);
    tap(KC_I);
    drain();
    collect_events();
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(s_ev_n == 0); /* one INSERT entry only: i emits nothing, not 3 of them */
    CHECK(kv_pending() == false);
    case_end(NULL);
}

/* ======================================================================
 * §5 COUNTS
 * ====================================================================== */
static void test_counts(void) {
    ev_t want[10];

    /* --- 3j --------------------------------------------------------- */
    case_begin("B5-3j", "readme §5: 3j taps Down exactly 3 times");
    reset_all();
    to_normal();
    tap(KC_3);
    bool pending_during_count = kv_pending();
    CHECK(pending_during_count == true); /* count digit is a multi-key pending */
    tap(KC_J);
    drain();
    collect_events();
    want[0] = E(KC_DOWN, 0);
    want[1] = E(KC_DOWN, 0);
    want[2] = E(KC_DOWN, 0);
    CHECK(seq_eq(want, 3));
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    CHECK(kv_pending() == false);
    case_end(NULL);

    /* --- 2d3w = d6w (readme §5 says the counts multiply) ------------ */
    case_begin("B5-2d3w", "readme §5: 2d3w = d6w (pre/post counts multiply: 6 words)");
    reset_all();
    to_normal();
    tap(KC_2);
    tap(KC_D);
    tap(KC_3);
    tap(KC_W);
    drain();
    collect_events();
    for (int i = 0; i < 6; i++) want[i] = E(KC_RGHT, M_CS);
    want[6] = E(KC_X, MOD_BIT_LCTRL);
    CHECK(seq_eq(want, 7));
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    CHECK(kv_pending() == false);
    case_end(NULL);

    /* --- dw3j: the trailing 3 starts a NEW count, it does not get
     * multiplied into the finished dw (readme §5 last line). -------- */
    case_begin("B5-dw3j", "readme §5: dw3j = dw then 3j (post count is a new prefix, not folded)");
    reset_all();
    to_normal();
    tap(KC_D);
    tap(KC_W);
    tap(KC_3);
    tap(KC_J);
    drain();
    collect_events();
    want[0] = E(KC_RGHT, M_CS); /* one word selected */
    want[1] = E(KC_X, MOD_BIT_LCTRL);
    want[2] = E(KC_DOWN, 0);
    want[3] = E(KC_DOWN, 0);
    want[4] = E(KC_DOWN, 0);
    CHECK(seq_eq(want, 5));
    CHECK(kv_pending() == false);
    case_end(NULL);

    /* --- 3G: G drops the count (readme §5) -------------------------- */
    case_begin("B5-3G", "readme §5: G drops the count (3G == G, one Ctrl+End)");
    reset_all();
    to_normal();
    tap(KC_3);
    shift_tap(KC_G);
    drain();
    collect_events();
    want[0] = E(KC_END, MOD_BIT_LCTRL);
    CHECK(seq_eq(want, 1));
    CHECK(kv_pending() == false);
    case_end(NULL);
}

/* ======================================================================
 * §6 PREFIX KEYS: g -> gg, Z -> ZZ, strict-clear re-identification
 * ====================================================================== */
static void test_prefixes(void) {
    ev_t want[4];

    /* --- gg --------------------------------------------------------- */
    case_begin("B6-gg", "readme §6: gg -> Ctrl+Home (document start)");
    reset_all();
    to_normal();
    tap(KC_G);
    tap(KC_G);
    drain();
    collect_events();
    want[0] = E(KC_HOME, MOD_BIT_LCTRL);
    CHECK(seq_eq(want, 1));
    CHECK(kv_pending() == false);
    case_end(NULL);

    /* --- ZZ --------------------------------------------------------- */
    case_begin("B6-ZZ", "readme §6: ZZ -> Ctrl+S (save)");
    reset_all();
    to_normal();
    shift_down();
    tap(KC_Z);
    tap(KC_Z);
    drain();
    shift_up();
    collect_events();
    want[0] = E(KC_S, MOD_BIT_LCTRL);
    CHECK(seq_eq(want, 1));
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    CHECK(kv_pending() == false);
    case_end(NULL);

    /* --- g then x: prefix cleared, x re-identified as a command ---- */
    case_begin("B6-g-x", "readme §6: g + x clears g and runs x (Shift+Right, Ctrl+X)");
    reset_all();
    to_normal();
    tap(KC_G);
    tap(KC_X);
    drain();
    collect_events();
    want[0] = E(KC_RGHT, MOD_BIT_LSHIFT);
    want[1] = E(KC_X, MOD_BIT_LCTRL);
    CHECK(seq_eq(want, 2));
    CHECK(kv_pending() == false);
    case_end(NULL);

    /* --- g then F5: prefix cleared, key passes through ------------- */
    case_begin("B6-g-F5", "readme §6: g + F5 clears g and passes F5 through");
    reset_all();
    to_normal();
    tap(KC_G);
    bool f5_ok = hold_tap(KC_F5);
    drain();
    collect_events();
    want[0] = E(KC_F5, 0);
    CHECK(f5_ok == true);
    CHECK(seq_eq(want, 1));
    CHECK(kv_pending() == false);
    case_end(NULL);

    /* --- Z then x -------------------------------------------------- */
    case_begin("B6-Z-x", "readme §6: Z + x clears Z and runs x");
    reset_all();
    to_normal();
    shift_down();
    tap(KC_Z);
    shift_up();
    tap(KC_X);
    drain();
    collect_events();
    want[0] = E(KC_RGHT, MOD_BIT_LSHIFT);
    want[1] = E(KC_X, MOD_BIT_LCTRL);
    CHECK(seq_eq(want, 2));
    CHECK(kv_pending() == false);
    case_end(NULL);

    /* --- z: not a vim keycode -> pass through (readme §11) --------- */
    case_begin("B6-z-passthrough", "readme §6/§11: z is not a vim key: both z presses reach the host");
    reset_all();
    to_normal();
    bool z1 = hold_tap(KC_Z);
    bool z2 = hold_tap(KC_Z);
    drain();
    collect_events();
    want[0] = E(KC_Z, 0);
    want[1] = E(KC_Z, 0);
    CHECK(z1 && z2);
    CHECK(seq_eq(want, 2));
    CHECK(kv_pending() == false);
    case_end(NULL);
}

/* ======================================================================
 * §7 VISUAL / VISUAL-LINE
 * ====================================================================== */
static void test_visual(void) {
    ev_t want[8];

    /* --- v ---------------------------------------------------------- */
    case_begin("B7-v", "readme §7: v enters Visual and pre-selects 1 char (Shift+Right)");
    reset_all();
    to_normal();
    tap(KC_V);
    drain();
    collect_events();
    want[0] = E(KC_RGHT, MOD_BIT_LSHIFT);
    CHECK(kv_get_mode() == KV_MODE_VISUAL);
    CHECK(seq_eq(want, 1));
    case_end(NULL);

    /* --- V ---------------------------------------------------------- */
    case_begin("B7-V", "readme §7: V enters Visual-Line and selects the whole line (Home, Shift+End)");
    reset_all();
    to_normal();
    shift_down();
    tap(KC_V);
    drain();
    shift_up();
    collect_events();
    want[0] = E(KC_HOME, 0);
    want[1] = E(KC_END, MOD_BIT_LSHIFT);
    CHECK(kv_get_mode() == KV_MODE_VISUAL_LINE);
    CHECK(seq_eq(want, 2));
    case_end(NULL);

    /* --- Visual d --------------------------------------------------- */
    case_begin("B7-d", "readme §7: Visual d -> Ctrl+X on the current selection, back to NORMAL");
    reset_all();
    to_normal();
    tap(KC_V);
    drain();
    tap(KC_L);
    drain();
    tap(KC_D);
    drain();
    collect_events();
    want[0] = E(KC_RGHT, MOD_BIT_LSHIFT);
    want[1] = E(KC_RGHT, MOD_BIT_LSHIFT);
    want[2] = E(KC_X, MOD_BIT_LCTRL);
    CHECK(seq_eq(want, 3));
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    case_end(NULL);

    /* --- Visual c --------------------------------------------------- */
    case_begin("B7-c", "readme §7: Visual c -> Ctrl+X then INSERT");
    reset_all();
    to_normal();
    tap(KC_V);
    drain();
    tap(KC_L);
    drain();
    tap(KC_C);
    drain();
    collect_events();
    want[0] = E(KC_RGHT, MOD_BIT_LSHIFT);
    want[1] = E(KC_RGHT, MOD_BIT_LSHIFT);
    want[2] = E(KC_X, MOD_BIT_LCTRL);
    CHECK(seq_eq(want, 3));
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    case_end(NULL);

    /* --- Visual y --------------------------------------------------- */
    case_begin("B7-y", "readme §7: Visual y -> Ctrl+C, Esc cancels host selection, back to NORMAL");
    reset_all();
    to_normal();
    tap(KC_V);
    drain();
    tap(KC_L);
    drain();
    tap(KC_Y);
    drain();
    collect_events();
    want[0] = E(KC_RGHT, MOD_BIT_LSHIFT);
    want[1] = E(KC_RGHT, MOD_BIT_LSHIFT);
    want[2] = E(0x06, MOD_BIT_LCTRL); /* HID 'c' */
    want[3] = E(KC_ESC, 0);
    want[4] = E(KC_LEFT, 0); /* D20: cursor back to the selection start */
    want[5] = E(KC_LEFT, 0);
    CHECK(seq_eq(want, 6));
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    case_end(NULL);

    /* --- Visual-Line d ---------------------------------------------- */
    case_begin("B7-VLINE-d", "readme §7: V d deletes the whole line (Shift+Right first, linewise)");
    reset_all();
    to_normal();
    shift_down();
    tap(KC_V);
    drain();
    shift_up();
    tap(KC_D);
    drain();
    collect_events();
    want[0] = E(KC_HOME, 0);
    want[1] = E(KC_END, MOD_BIT_LSHIFT);
    want[2] = E(KC_RGHT, MOD_BIT_LSHIFT);
    want[3] = E(KC_X, MOD_BIT_LCTRL);
    CHECK(seq_eq(want, 4));
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    case_end(NULL);

    /* --- Visual-Line c ---------------------------------------------- */
    case_begin("B7-VLINE-c", "readme §7: V c (== V s) -> Ctrl+X, Shift+Enter, INSERT");
    reset_all();
    to_normal();
    shift_down();
    tap(KC_V);
    drain();
    shift_up();
    tap(KC_C);
    drain();
    collect_events();
    want[0] = E(KC_HOME, 0);
    want[1] = E(KC_END, MOD_BIT_LSHIFT);
    want[2] = E(KC_RGHT, MOD_BIT_LSHIFT);
    want[3] = E(KC_X, MOD_BIT_LCTRL);
    want[4] = E(KC_ENT, MOD_BIT_LSHIFT);
    CHECK(seq_eq(want, 5));
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    case_end(NULL);

    /* --- Visual-Line y ---------------------------------------------- */
    case_begin("B7-VLINE-y", "readme §7: V y -> linewise Ctrl+C, Esc, back to NORMAL");
    reset_all();
    to_normal();
    shift_down();
    tap(KC_V);
    drain();
    shift_up();
    tap(KC_Y);
    drain();
    collect_events();
    want[0] = E(KC_HOME, 0);
    want[1] = E(KC_END, MOD_BIT_LSHIFT);
    want[2] = E(KC_RGHT, MOD_BIT_LSHIFT);
    want[3] = E(0x06, MOD_BIT_LCTRL);
    want[4] = E(KC_ESC, 0);
    CHECK(seq_eq(want, 5));
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    case_end(NULL);

    /* --- Visual Esc -------------------------------------------------- */
    case_begin("B7-Esc", "readme §7: Esc exits Visual back to NORMAL");
    reset_all();
    to_normal();
    tap(KC_V);
    drain();
    tap(KC_ESC);
    drain();
    collect_events();
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    int esc_n = 0;
    for (int i = 0; i < s_ev_n; i++) if (s_ev[i].key == KC_ESC) esc_n++;
    CHECK(esc_n == 1); /* one Esc tap: cancel the host's residual selection (§4.9) */
    case_end(NULL);

    /* --- Visual-Line Esc -------------------------------------------- */
    case_begin("B7-VLINE-Esc", "readme §7: Esc exits Visual-Line back to NORMAL");
    reset_all();
    to_normal();
    shift_down();
    tap(KC_V);
    drain();
    shift_up();
    tap(KC_ESC);
    drain();
    collect_events();
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    int esc2 = 0;
    for (int i = 0; i < s_ev_n; i++) if (s_ev[i].key == KC_ESC) esc2++;
    CHECK(esc2 == 1); /* cancel the residual whole-line selection (§4.9 / D23) */
    case_end(NULL);

    /* --- o in Visual: readme §7 illegal key (stays in Visual) ------ */
    case_begin("B7-o-illegal", "readme §7: unlisted Visual key o is swallowed (stays VISUAL, no output)");
    reset_all();
    to_normal();
    tap(KC_V);
    drain();
    bool o_pass = feed(KC_O, true);
    run_ms(3);
    bool o_release = feed(KC_O, false);
    run_ms(3);
    drain();
    collect_events();
    want[0] = E(KC_RGHT, MOD_BIT_LSHIFT);
    CHECK(o_pass == false);      /* vim keycode: consumed */
    CHECK(o_release == false);   /* its release is paired */
    CHECK(kv_get_mode() == KV_MODE_VISUAL);
    CHECK(kv_pending() == false);
    CHECK(kv_visual_count_pending() == false);
    CHECK(seq_eq(want, 1));      /* no additional host key */
    case_end(NULL);

    /* --- o in Visual-Line: same illegal-key rule --------------------- */
    case_begin("B7-VLINE-o-illegal", "readme §7: unlisted Visual-Line key o is swallowed (stays VISUAL-LINE, no output)");
    reset_all();
    to_normal();
    shift_down();
    tap(KC_V);
    drain();
    shift_up();
    bool vo_pass = feed(KC_O, true);
    run_ms(3);
    bool vo_release = feed(KC_O, false);
    run_ms(3);
    drain();
    collect_events();
    want[0] = E(KC_HOME, 0);
    want[1] = E(KC_END, MOD_BIT_LSHIFT);
    CHECK(vo_pass == false);
    CHECK(vo_release == false);
    CHECK(kv_get_mode() == KV_MODE_VISUAL_LINE);
    CHECK(kv_pending() == false);
    CHECK(kv_visual_count_pending() == false);
    CHECK(seq_eq(want, 2));      /* only V's own line selection */
    case_end(NULL);

    /* --- v <-> V toggle --------------------------------------------- */
    case_begin("B7-toggle", "readme §7: v V switches to Visual-Line, V v switches back to Visual");
    reset_all();
    to_normal();
    tap(KC_V);
    drain();
    shift_down();
    tap(KC_V);
    drain();
    shift_up();
    collect_events();
    bool to_line = (kv_get_mode() == KV_MODE_VISUAL_LINE);
    want[0] = E(KC_RGHT, MOD_BIT_LSHIFT); /* v */
    want[1] = E(KC_HOME, 0);              /* V entry: whole line */
    want[2] = E(KC_END, MOD_BIT_LSHIFT);
    CHECK(to_line);
    CHECK(seq_eq(want, 3));

    reset_all();
    to_normal();
    shift_down();
    tap(KC_V);
    drain();
    shift_up();
    tap(KC_V);
    drain();
    collect_events();
    bool to_char = (kv_get_mode() == KV_MODE_VISUAL);
    want[0] = E(KC_HOME, 0);
    want[1] = E(KC_END, MOD_BIT_LSHIFT);
    want[2] = E(KC_RGHT, MOD_BIT_LSHIFT);
    CHECK(to_char);
    CHECK(seq_eq(want, 3));
    char ev[64];
    snprintf(ev, sizeof ev, "vV=%s Vv=%s", mode_str(to_line ? KV_MODE_VISUAL_LINE : KV_MODE_INSERT),
             mode_str(to_char ? KV_MODE_VISUAL : KV_MODE_INSERT));
    case_end(ev);
}

/* ======================================================================
 * §11 UNSUPPORTED: H/M/L, %, * must not execute.  readme §11: non-vim
 * keycodes pass through unchanged (KC_NO would be the other legal outcome).
 * ====================================================================== */
static void test_unsupported(void) {
    ev_t want[6];

    case_begin("B11-HML", "readme §11: H/M/L are not provided: they pass through as Shift+h/m/l");
    reset_all();
    to_normal();
    shift_down();
    bool h_ok = hold_tap(KC_H);
    bool m_ok = hold_tap(KC_M_HID);
    bool l_ok = hold_tap(KC_L);
    shift_up();
    drain();
    collect_events();
    want[0] = E(KC_H, MOD_BIT_LSHIFT);
    want[1] = E(KC_M_HID, MOD_BIT_LSHIFT);
    want[2] = E(KC_L, MOD_BIT_LSHIFT);
    CHECK(h_ok && m_ok && l_ok);
    CHECK(seq_eq(want, 3));
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    CHECK(kv_pending() == false);
    /* engine-level statement of the same fact: these are not vim keys */
    CHECK(!kv_is_vim_key(KV_LSFT_KC(KV_H)));
    CHECK(!kv_is_vim_key(KV_LSFT_KC(KV_M)));
    CHECK(!kv_is_vim_key(KV_LSFT_KC(KV_L)));
    case_end(NULL);

    case_begin("B11-pct-star", "readme §11: % and * are not provided: they pass through as Shift+5 / Shift+8");
    reset_all();
    to_normal();
    shift_down();
    bool p_ok = hold_tap(KC_5);
    bool s_ok = hold_tap(KC_8);
    shift_up();
    drain();
    collect_events();
    want[0] = E(KC_5, MOD_BIT_LSHIFT);
    want[1] = E(KC_8, MOD_BIT_LSHIFT);
    CHECK(p_ok && s_ok);
    CHECK(seq_eq(want, 2));
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    CHECK(kv_pending() == false);
    CHECK(!kv_is_vim_key(KV_LSFT_KC(KV_5)));
    CHECK(!kv_is_vim_key(KV_LSFT_KC(KV_8)));
    case_end(NULL);
}

/* ======================================================================
 * §10 RGB STATE COLOURS — the function is called directly, as required (no
 * host trace is involved in the colour decision itself).
 * ====================================================================== */
static void check_rgb(const char *what, bool enabled, kv_mode_t m, bool pending,
                      bool mouse, uint8_t er, uint8_t eg, uint8_t eb) {
    uint8_t r = 0xAA, g = 0xAA, b = 0xAA;
    vim_rgb_state_color(enabled, m, pending, mouse, &r, &g, &b);
    printf("  rgb %-26s -> %02X%02X%02X (want %02X%02X%02X)%s\n", what, r, g, b, er,
           eg, eb, (r == er && g == eg && b == eb) ? "" : "  MISMATCH");
    CHECK(r == er && g == eg && b == eb);
}

static void test_rgb(void) {

    case_begin("B10-table", "readme §10: seven-state colour table + pending never overrides Visual");
    reset_all();
    check_rgb("insert", true, KV_MODE_INSERT, false, false, 0x00, 0xFF, 0x00);
    check_rgb("normal idle", true, KV_MODE_NORMAL, false, false, 0x00, 0x00, 0xFF);
    check_rgb("normal pending", true, KV_MODE_NORMAL, true, false, 0xFF, 0xFF, 0x00);
    check_rgb("visual", true, KV_MODE_VISUAL, false, false, 0x80, 0x00, 0x80);
    check_rgb("visual + pending", true, KV_MODE_VISUAL, true, false, 0x80, 0x00, 0x80);
    check_rgb("visual-line", true, KV_MODE_VISUAL_LINE, false, false, 0xFF, 0x00, 0x80);
    check_rgb("visual-line + pending", true, KV_MODE_VISUAL_LINE, true, false, 0xFF,
              0x00, 0x80);
    check_rgb("mouse", true, KV_MODE_INSERT, false, true, 0x00, 0xFF, 0xFF);
    check_rgb("vim off", false, KV_MODE_INSERT, false, false, 0xFF, 0x00, 0x00);
    check_rgb("vim off + mouse", false, KV_MODE_INSERT, false, true, 0x00, 0xFF, 0xFF);
    case_end("table checked with direct vim_rgb_state_color() calls");

    case_begin("B10-live", "readme §10: the colour tracks the live pipeline state");
    reset_all();
    to_normal();
    check_rgb("live normal idle", kv_vim_enabled(), kv_get_mode(), kv_pending(), false,
              0x00, 0x00, 0xFF);
    tap(KC_3); /* count pending */
    check_rgb("live normal pending", kv_vim_enabled(), kv_get_mode(), kv_pending(),
              false, 0xFF, 0xFF, 0x00);
    tap(KC_J);
    drain();
    check_rgb("live normal idle", kv_vim_enabled(), kv_get_mode(), kv_pending(), false,
              0x00, 0x00, 0xFF);
    tap(KC_V);
    drain();
    check_rgb("live visual", kv_vim_enabled(), kv_get_mode(), kv_pending(), false, 0x80,
              0x00, 0x80);
    shift_down();
    tap(KC_V);
    drain();
    shift_up();
    check_rgb("live visual-line", kv_vim_enabled(), kv_get_mode(), kv_pending(), false,
              0xFF, 0x00, 0x80);
    tap(KC_ESC);
    drain();
    check_rgb("live normal idle", kv_vim_enabled(), kv_get_mode(), kv_pending(), false,
              0x00, 0x00, 0xFF);
    tap(KC_I);
    drain();
    check_rgb("live insert", kv_vim_enabled(), kv_get_mode(), kv_pending(), false, 0x00,
              0xFF, 0x00);
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    case_end(NULL);

    case_begin("B10-flash", "readme §10: orange flash only in the 3 s window after an idle-Normal Esc");
    reset_all();
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(vim_insert_flash() == false); /* boot: INSERT without a window */
    to_normal();
    /* Normal idle Esc: real Esc to the host, back to INSERT, window opens. */
    feed(KC_ESC, true);
    feed(KC_ESC, false);
    uint32_t t0 = host_now_ms();
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(vim_insert_flash() == true);
    uint8_t r = 0, g = 0, b = 0;
    CHECK(vim_insert_flash_color(&r, &g, &b) == true);
    CHECK(r == 0xFF && g == 0x80 && b == 0x00);
    run_ms(2999);
    CHECK(host_now_ms() - t0 == 2999);
    CHECK(vim_insert_flash() == true); /* 2999 ms: still orange */
    run_ms(1);
    CHECK(host_now_ms() - t0 == 3000);
    CHECK(vim_insert_flash() == false); /* 3000 ms: back to INSERT green */
    /* Leaving INSERT for NORMAL drops the window immediately. */
    feed(KC_ESC, true);
    feed(KC_ESC, false);
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    CHECK(vim_insert_flash() == false);
    /* Engine insert entry (i) never flashes. */
    tap(KC_I);
    drain();
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(vim_insert_flash() == false);
    /* cfg colour 0 = keyboard does not override (design §4.12). */
    vim_cfg_t cfg0 = g_cfg;
    cfg0.insert_flash_color = 0;
    /* INSERT -> NORMAL, then Normal idle Esc -> INSERT with a fresh window. */
    feed_cfg(KC_ESC, true, &cfg0);
    feed_cfg(KC_ESC, false, &cfg0);
    feed_cfg(KC_ESC, true, &cfg0);
    feed_cfg(KC_ESC, false, &cfg0);
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(vim_insert_flash() == true);
    CHECK(vim_insert_flash_color(&r, &g, &b) == false); /* 0 = no override */
    case_end(NULL);
}

/* ======================================================================
 * CHECKLIST GAPS — deliberately RED probes for items the checklist names but
 * the readme does not provide.  They are recorded as MISSING (exit code 2),
 * separately from the readme-contract failures above.
 * ====================================================================== */
static void capture_events(ev_t *dst, int *dst_n) {
    collect_events();
    *dst_n = s_ev_n;
    memcpy(dst, s_ev, sizeof(ev_t) * (size_t)(s_ev_n > 0 ? s_ev_n : 0));
}

static bool same_events(const ev_t *a, int an, const ev_t *b, int bn) {
    if (an != bn) return false;
    for (int i = 0; i < an; i++)
        if (a[i].key != b[i].key || a[i].mods != b[i].mods) return false;
    return true;
}

static void test_checklist_gaps(void) {

    /* --- z prefix --------------------------------------------------- */
    case_begin("B6-ZPREFIX-MISSING",
               "checklist asks for a z prefix (zz/zt/zb); readme §6 provides only g and Z");
    reset_all();
    to_normal();
    bool z_pass = feed(KC_Z, true);
    run_ms(3);
    feed(KC_Z, false);
    run_ms(3);
    feed(KC_Z, true);
    run_ms(3);
    feed(KC_Z, false);
    run_ms(3);
    drain();
    collect_events();
    printf("  evidence: first z consumed as a prefix? %s; host key events=", z_pass ? "no" : "yes");
    print_ev_list(s_ev, s_ev_n);
    printf("\n");
    /* A z prefix would consume the first z (pipeline returns false); the
     * current engine classifies z as a non-vim key and passes it through
     * (readme §11), so the two literals reach the host. */
    MISSING(z_pass == false, "z/zz prefix not implemented: z is passed through as a literal key");
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    case_end(NULL);

    /* --- Visual o (swap active end) --------------------------------- */
    case_begin("B7-OVIS-MISSING",
               "checklist asks for Visual o (swap active end); readme §7 lists it as an illegal key");
    ev_t seq_with_o[EV_MAX], seq_without_o[EV_MAX];
    int  n_with_o = 0, n_without_o = 0;

    reset_all();
    to_normal();
    tap(KC_V);
    drain();
    tap(KC_L);
    drain();
    tap(KC_O); /* real Vim: move the active end to the other side */
    drain();
    tap(KC_H);
    drain();
    tap(KC_Y);
    drain();
    capture_events(seq_with_o, &n_with_o);

    reset_all();
    to_normal();
    tap(KC_V);
    drain();
    tap(KC_L);
    drain();
    tap(KC_H); /* same sequence, without o */
    drain();
    tap(KC_Y);
    drain();
    capture_events(seq_without_o, &n_without_o);

    printf("  evidence: v l o h y -> ");
    print_ev_list(seq_with_o, n_with_o);
    printf("\n  evidence: v l   h y -> ");
    print_ev_list(seq_without_o, n_without_o);
    printf("\n");
    /* readme §7 does not define o and its last paragraph says unlisted keys are
     * swallowed; therefore o is observably a no-op here.  A real Vim swap would
     * change the subsequent motion/action (differential probe). */
    MISSING(!same_events(seq_with_o, n_with_o, seq_without_o, n_without_o),
            "Visual o (swap active end) not implemented: same trace with and without o");
    case_end(NULL);
}

/* ====================================================================== */
int main(void) {
    printf("== test_func_visual_b: readme §4/§5/§6/§7/§10/§11 (host_trace) ==\n");
    test_insert_keys();
    test_counts();
    test_prefixes();
    test_visual();
    test_unsupported();
    test_rgb();
    test_checklist_gaps();

    printf("\n== per-case results ==\n");
    for (int i = 0; i < s_case_n; i++) {
        printf("  %-24s %s\n", s_case_id[i],
               s_case_status[i] == 'P' ? "PASS"
               : s_case_status[i] == 'F' ? "FAIL"
                                          : "MISSING");
    }
    printf("\n== summary: pass=%d fail=%d missing=%d ==\n", g_pass, g_fail, g_missing);
    if (g_missing) {
        printf("== recorded gaps (not readme failures):\n");
        printf("   - z/zz prefix (readme §6 has only g and Z; z passes through)\n");
        printf("   - Visual/Visual-Line o = swap active end (readme §7 treats o as an illegal key)\n");
    }
    /* 0 = readme contract green; 2 = contract green but checklist gaps recorded. */
    return g_fail ? 1 : (g_missing ? 2 : 0);
}
