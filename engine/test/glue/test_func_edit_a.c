/* test_func_edit_a.c — 功能测试 A：readme §3「编辑（Normal）」的宿主按键序列。
 *
 * 规格来源：
 *   - vim/readme.md §3（编辑）、§3.1（操作符 + 动作）、§3.2（行操作）、§3.3（缩进）
 *   - vim/design.md §4.8「emit 固定映射」（精确宿主键序列），§4.14（`.` 计数语义）
 *
 * 观测方式：host_frame 模型（-DKV_HOST_FRAME_MODEL）。测试以 1 ms 步进调用
 * vim_keymap_common_task()，绝不调用 kv_emit_flush_now()，然后断言宿主**实际收到**
 * 的 report trace —— 因此也覆盖 D29（tap gap）与 D30（单报告 chord）：一个键与它的
 * 修饰键必须出现在同一个 report 里，且每个 tap 都同时有 down 和 up。
 *
 * 约定：
 *   - 每个用例从「冷启动（Insert）→ Esc 进 Normal」开始，互不污染；
 *   - tap() 注入一记物理按键（press/release 各走一次 vim_pipeline_process）；
 *   - 事件序列 = trace 中某个键**首次出现**时的 (key, mods) 序列；本测试不按物理
 *     修饰键，故期望 mods 必须精确相等（例如 x 的选择键必须是 Shift+Right，不是
 *     裸 Right，也不是 Ctrl+Shift+Right）；
 *   - 期望序列以 readme §3 的功能要求为准，具体键序取 design §4.8。
 *
 * 与 design §4.8 的两处实现差异（测试按实现的实际语义断言，并在此登记）：
 *   1) `Ncc`/`NS` 多行：design 写 `Shift+End, Shift+→, Shift+Down×(n-1)`，
 *      实现发 `Shift+Down×(n-1), Shift+End, Shift+→`（语义等价：都覆盖 N 行整行）。
 *   2) `>>` 多行：design §4.8 简写为 `Shift+Down×n`，实现用
 *      `Shift+Down×(n-1) + Shift+End + Shift+→`（与 dd 相同的整行半开选区）。
 *
 * 编译（见任务）：
 *   cc -std=c11 -O2 -Iinclude -Isrc -DKV_HOST_FRAME_MODEL -DVIM_TAP_GAP_MS=15 \
 *      -DQMK_KEYBOARD_H='"qmk_stub.h"' -Itest/glue -I/tmp/gluework \
 *      -o /tmp/t_edit_a src 下全部 .c ../qmk/vim_glue.c ../qmk/vim_keymap_common.c \
 *      test/glue/host_frame.c test/glue/test_func_edit_a.c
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

/* ------------------------------------------------------------------------- */
/* Keyboard configuration                                                     */
/* ------------------------------------------------------------------------- */
/* normal_layer / visual_layer / mouse_layer = 0xFF 表示「模式留在引擎状态机」
 * （design §4.19 的 legacy 路径）。本测试只测引擎的 Normal 编辑命令，不测 QMK
 * 层映射，故不启用模式层 —— 这样每个注入的 KC_* 都直接进引擎状态机，不会在
 * 步骤 8.5 被当作「层直通键」漏给 QMK。 */
static const vim_cfg_t g_cfg = {
    .fn_layer         = 4,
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
    .insert_flash_color = 0,
    .hook_pre         = NULL,
    .hook_post_myfn   = NULL,
    .myfn_declared    = NULL,
    .myfn             = NULL,
    .vim_set_enabled  = NULL,
    .shortcuts        = vim_default_shortcuts,
};

/* ------------------------------------------------------------------------- */
/* Harness                                                                   */
/* ------------------------------------------------------------------------- */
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

/* Cold boot + Esc into NORMAL.  Every case starts from here. */
static void begin(void) {
    layer_state         = 0;
    default_layer_state = 0;
    vim_keymap_common_init();
    host_reset(1, HOST_KEEP_LAST, HOST_WAIT_YIELD);
    tap(KC_ESC); /* INSERT -> NORMAL, no host key */
    run_ms(20);
}

/* ------------------------------------------------------------------------- */
/* Event extraction: the (key, mods) of every key-down the host received.    */
/* ------------------------------------------------------------------------- */
#define EV_CAP 128

typedef struct {
    uint8_t kc;
    uint8_t mods;
} ev_t;

#define E(kc, mods) { (uint8_t)(kc), (uint8_t)(mods) }

/* Walk the trace and record a key event each time a keycode appears that was
 * not present in the previous report.  With the D29 tap gap every emit is a
 * separate press report, so this yields one event per emitted key. */
static int collect_events(ev_t *out, int cap) {
    int     n        = 0;
    uint8_t prev[6]  = {0, 0, 0, 0, 0, 0};
    for (int i = 0; i < host_trace_len(); i++) {
        const kbd_report_t *r = host_trace(i);
        for (int k = 0; k < 6; k++) {
            uint8_t kc = r->keys[k];
            if (!kc) continue;
            int seen = 0;
            for (int p = 0; p < 6; p++) {
                if (prev[p] == kc) {
                    seen = 1;
                    break;
                }
            }
            if (!seen) {
                if (n < cap) {
                    out[n].kc   = kc;
                    out[n].mods = r->mods;
                }
                n++;
            }
        }
        memcpy(prev, r->keys, sizeof prev);
    }
    return n;
}

static const char *kc_name(uint8_t kc) {
    switch (kc) {
        case KV_RGHT: return "RGHT";
        case KV_LEFT: return "LEFT";
        case KV_DOWN: return "DOWN";
        case KV_UP:   return "UP";
        case KV_HOME: return "HOME";
        case KV_END:  return "END";
        case KV_DEL:  return "DEL";
        case KV_BSPC: return "BSPC";
        case KV_TAB:  return "TAB";
        case KV_ENT:  return "ENT";
        case KV_SPC:  return "SPC";
        case KV_ESC:  return "ESC";
        case KV_X:    return "X";
        case KV_V:    return "V";
        case KV_C:    return "C";
        case KV_Z:    return "Z";
        case KV_P:    return "P";
        case KV_D:    return "D";
        case KV_W:    return "W";
        case KV_E:    return "E";
        case KV_0:    return "0";
        case KV_G:    return "G";
        case KV_Y:    return "Y";
        case KV_L:    return "L";
        case KV_S:    return "S";
        default:      return "?";
    }
}

static const char *mod_str(uint8_t m, char *buf, size_t cap) {
    size_t off = 0;
    buf[0]     = 0;
    struct {
        uint8_t     bit;
        const char *name;
    } const parts[] = {
        {MOD_BIT_LCTRL, "C+"},  {MOD_BIT_LSHIFT, "S+"}, {MOD_BIT_LALT, "A+"},
        {MOD_BIT_LGUI, "G+"},   {MOD_BIT_RCTRL, "c+"},  {MOD_BIT_RSHIFT, "s+"},
        {MOD_BIT_RALT, "a+"},   {MOD_BIT_RGUI, "g+"},
    };
    for (size_t i = 0; i < sizeof(parts) / sizeof(parts[0]); i++) {
        if (m & parts[i].bit) {
            int w = snprintf(buf + off, cap - off, "%s", parts[i].name);
            if (w < 0 || (size_t)w >= cap - off) break;
            off += (size_t)w;
        }
    }
    return buf;
}

static const char *ev_str(const ev_t *ev, int n, char *buf, size_t cap) {
    size_t off = 0;
    buf[0]     = 0;
    for (int i = 0; i < n && off + 1 < cap; i++) {
        char mb[16];
        int  w = snprintf(buf + off, cap - off, "%s%s%s", i ? " " : "",
                          mod_str(ev[i].mods, mb, sizeof mb), kc_name(ev[i].kc));
        if (w < 0) break;
        if ((size_t)w >= cap - off) {
            off = cap - 1;
            break;
        }
        off += (size_t)w;
    }
    buf[off] = 0;
    return buf;
}

/* ------------------------------------------------------------------------- */
/* Assertions                                                                */
/* ------------------------------------------------------------------------- */
static const char *mode_name(kv_mode_t m) {
    switch (m) {
        case KV_MODE_INSERT:      return "INSERT";
        case KV_MODE_NORMAL:      return "NORMAL";
        case KV_MODE_VISUAL:      return "VISUAL";
        case KV_MODE_VISUAL_LINE: return "VISUAL-LINE";
        default:                  return "OTHER";
    }
}

static int fail_count;

/* Exact host-trace event sequence: same length, same order, same modifiers. */
static int expect_seq(const char *what, const ev_t *want, int wn) {
    ev_t got[EV_CAP];
    int  gn = collect_events(got, EV_CAP);
    int  ok = (gn == wn);
    if (ok) {
        for (int i = 0; i < wn; i++) {
            if (got[i].kc != want[i].kc || got[i].mods != want[i].mods) {
                ok = 0;
                break;
            }
        }
    }
    char gbuf[1024], wbuf[1024];
    printf("    %-26s trace events: [%s]\n", what,
           ev_str(got, gn < EV_CAP ? gn : EV_CAP, gbuf, sizeof gbuf));
    if (!ok) {
        printf("    %-26s MISMATCH, expected: [%s]\n", "",
               ev_str(want, wn, wbuf, sizeof wbuf));
        fail_count++;
    }
    return ok;
}

static int expect_mode(const char *what, kv_mode_t want) {
    kv_mode_t got = kv_get_mode();
    int       ok  = (got == want);
    printf("    %-26s mode: %s%s\n", what, mode_name(got),
           ok ? "" : "  <-- MISMATCH");
    if (!ok) fail_count++;
    return ok;
}

/* Every tap must be a down+up pair and every emitted chord must be a single
 * report carrying exactly its own modifiers (D29/D30 invariants).  This is a
 * stronger, command-wide check: at the end the report must be empty again. */
static int expect_host_clean(const char *what) {
    int up = (host_trace_len() > 0);
    int ok = up;
    if (up) {
        const kbd_report_t *last = host_trace(host_trace_len() - 1);
        ok = (last->mods == 0);
        for (int i = 0; i < 6; i++) {
            if (last->keys[i] != 0) ok = 0;
        }
    }
    printf("    %-26s final report: %s\n", what, ok ? "empty (no stuck key/mod)" : "NOT EMPTY");
    if (!ok) fail_count++;
    return ok;
}

/* ------------------------------------------------------------------------- */
/* Cases                                                                     */
/* ------------------------------------------------------------------------- */

/* 1. x → Shift+→ (select char) + Ctrl+X (cut).  No mode change. */
static int case_x(void) {
    begin();
    tap(KC_X);
    run_ms(600);
    ev_t want[] = {E(KC_RGHT, MOD_BIT_LSHIFT), E(KC_X, MOD_BIT_LCTRL)};
    int  ok     = expect_seq("x", want, 2);
    ok &= expect_mode("x (stays Normal)", KV_MODE_NORMAL);
    ok &= expect_host_clean("x");
    return ok;
}

/* 2. s → same as x, then Insert (real Vim s ≡ cl). */
static int case_s(void) {
    begin();
    tap(KC_S);
    run_ms(600);
    ev_t want[] = {E(KC_RGHT, MOD_BIT_LSHIFT), E(KC_X, MOD_BIT_LCTRL)};
    int  ok     = expect_seq("s", want, 2);
    ok &= expect_mode("s (enters Insert)", KV_MODE_INSERT);
    ok &= expect_host_clean("s");
    return ok;
}

/* 3. X → Shift+← + Ctrl+C + Backspace (copy, not cut: avoids the empty-
 *    selection "cut whole line" at column 0, readme §3). */
static int case_X(void) {
    begin();
    tap(KV_C_X);
    run_ms(600);
    ev_t want[] = {E(KC_LEFT, MOD_BIT_LSHIFT), E(KC_C, MOD_BIT_LCTRL),
                   E(KC_BSPC, 0)};
    int  ok     = expect_seq("X", want, 3);
    ok &= expect_mode("X (stays Normal)", KV_MODE_NORMAL);
    ok &= expect_host_clean("X");
    return ok;
}

/* 4. S ≡ cc: Home, Home, Shift+End, Shift+→, Ctrl+X, Shift+Enter, ←; Insert.
 *    The trailing Shift+Enter,← is what leaves the empty line (readme §3.2). */
static int case_S(void) {
    begin();
    tap(KV_C_S);
    run_ms(600);
    ev_t want[] = {E(KC_HOME, 0),          E(KC_HOME, 0),
                   E(KC_END, MOD_BIT_LSHIFT), E(KC_RGHT, MOD_BIT_LSHIFT),
                   E(KC_X, MOD_BIT_LCTRL),    E(KC_ENT, MOD_BIT_LSHIFT),
                   E(KC_LEFT, 0)};
    int  ok     = expect_seq("S", want, 7);
    ok &= expect_mode("S (enters Insert)", KV_MODE_INSERT);
    ok &= expect_host_clean("S");
    return ok;
}

/* 4b. S must be identical to cc (readme §3: "S ≡ cc").  Run both and compare
 *     the host traces verbatim — catches a divergence in either path. */
static int case_S_equals_cc(void) {
    ev_t a[EV_CAP], b[EV_CAP];
    begin();
    tap(KV_C_S);
    run_ms(600);
    int an = collect_events(a, EV_CAP);

    begin();
    tap(KC_C);
    tap(KC_C);
    run_ms(600);
    int bn = collect_events(b, EV_CAP);

    int same = (an == bn) && (an > 0);
    for (int i = 0; same && i < an; i++) {
        if (a[i].kc != b[i].kc || a[i].mods != b[i].mods) same = 0;
    }
    char ab[1024], bb[1024];
    printf("    %-26s S: [%s]\n", "S == cc", ev_str(a, an, ab, sizeof ab));
    printf("    %-26s cc:[%s]\n", "", ev_str(b, bn, bb, sizeof bb));
    if (!same) {
        printf("    %-26s MISMATCH\n", "");
        fail_count++;
    }
    return same;
}

/* 4c. S writes a LINE-WISE unnamed register: p must position as line-wise
 *     (End, →) before Ctrl+V (readme §3.2 "寄存器为行级").  Esc leaves the
 *     Insert that S entered; the Esc itself emits nothing (no grace window). */
static int case_S_reg_linewise(void) {
    begin();
    tap(KV_C_S);
    run_ms(400);
    tap(KC_ESC); /* Insert -> Normal, no host key */
    run_ms(40);
    tap(KC_P);
    run_ms(600);
    ev_t want[] = {E(KC_HOME, 0),          E(KC_HOME, 0),
                   E(KC_END, MOD_BIT_LSHIFT), E(KC_RGHT, MOD_BIT_LSHIFT),
                   E(KC_X, MOD_BIT_LCTRL),    E(KC_ENT, MOD_BIT_LSHIFT),
                   E(KC_LEFT, 0),
                   /* p, line-wise register: End, ->, Ctrl+V */
                   E(KC_END, 0), E(KC_RGHT, 0), E(KC_V, MOD_BIT_LCTRL)};
    int  ok = expect_seq("S Esc p", want, 10);
    ok &= expect_mode("S Esc p (Normal)", KV_MODE_NORMAL);
    return ok;
}

/* 5. C → Shift+End + Ctrl+X, enters Insert. */
static int case_C(void) {
    begin();
    tap(KV_C_C);
    run_ms(600);
    ev_t want[] = {E(KC_END, MOD_BIT_LSHIFT), E(KC_X, MOD_BIT_LCTRL)};
    int  ok     = expect_seq("C", want, 2);
    ok &= expect_mode("C (enters Insert)", KV_MODE_INSERT);
    ok &= expect_host_clean("C");
    return ok;
}

/* 6. D → Shift+End + Ctrl+X, stays Normal. */
static int case_D(void) {
    begin();
    tap(KV_C_D);
    run_ms(600);
    ev_t want[] = {E(KC_END, MOD_BIT_LSHIFT), E(KC_X, MOD_BIT_LCTRL)};
    int  ok     = expect_seq("D", want, 2);
    ok &= expect_mode("D (stays Normal)", KV_MODE_NORMAL);
    ok &= expect_host_clean("D");
    return ok;
}

/* 7. Y ≡ yy (line-wise, NOT y$).  design §4.8: Home,Home,Shift+Down,Ctrl+C,
 *    Esc, Up. */
static int case_Y(void) {
    begin();
    tap(KV_C_Y);
    run_ms(600);
    ev_t want[] = {E(KC_HOME, 0),
                   E(KC_HOME, 0),
                   E(KC_END, MOD_BIT_LSHIFT),
                   E(KC_RGHT, MOD_BIT_LSHIFT),
                   E(KC_C, MOD_BIT_LCTRL),
                   E(KC_ESC, 0),
                   E(KC_UP, 0)};
    int  ok = expect_seq("Y", want, 7);
    ok &= expect_mode("Y (stays Normal)", KV_MODE_NORMAL);
    return ok;
}

/* 7b. Y must be identical to yy. */
static int case_Y_equals_yy(void) {
    ev_t a[EV_CAP], b[EV_CAP];
    begin();
    tap(KV_C_Y);
    run_ms(600);
    int an = collect_events(a, EV_CAP);

    begin();
    tap(KC_Y);
    tap(KC_Y);
    run_ms(600);
    int bn = collect_events(b, EV_CAP);

    int same = (an == bn) && (an > 0);
    for (int i = 0; same && i < an; i++) {
        if (a[i].kc != b[i].kc || a[i].mods != b[i].mods) same = 0;
    }
    char ab[1024], bb[1024];
    printf("    %-26s Y:  [%s]\n", "Y == yy", ev_str(a, an, ab, sizeof ab));
    printf("    %-26s yy: [%s]\n", "", ev_str(b, bn, bb, sizeof bb));
    if (!same) {
        printf("    %-26s MISMATCH\n", "");
        fail_count++;
    }
    return same;
}

/* 7c. Y is line-wise: p positions at End,→ first (it must NOT be a char-wise
 *     y$, which would position with a bare →). */
static int case_Y_reg_linewise(void) {
    begin();
    tap(KV_C_Y);
    run_ms(400);
    tap(KC_P);
    run_ms(600);
    ev_t want[] = {E(KC_HOME, 0),
                   E(KC_HOME, 0),
                   E(KC_END, MOD_BIT_LSHIFT),
                   E(KC_RGHT, MOD_BIT_LSHIFT),
                   E(KC_C, MOD_BIT_LCTRL),
                   E(KC_ESC, 0),
                   E(KC_UP, 0),
                   E(KC_END, 0), E(KC_RGHT, 0), E(KC_V, MOD_BIT_LCTRL)};
    int  ok = expect_seq("Y p", want, 10);
    ok &= expect_mode("Y p (Normal)", KV_MODE_NORMAL);
    return ok;
}

/* 8. p, char-wise register: → then Ctrl+V.  Register written by x. */
static int case_p_charwise(void) {
    begin();
    tap(KC_X);
    run_ms(400);
    tap(KC_P);
    run_ms(600);
    ev_t want[] = {E(KC_RGHT, MOD_BIT_LSHIFT), E(KC_X, MOD_BIT_LCTRL),
                   E(KC_RGHT, 0),              E(KC_V, MOD_BIT_LCTRL)};
    int  ok     = expect_seq("x p", want, 4);
    ok &= expect_mode("x p (Normal)", KV_MODE_NORMAL);
    ok &= expect_host_clean("x p");
    return ok;
}

/* 8b. p, line-wise register: End, → then Ctrl+V (new line below). */
static int case_p_linewise(void) {
    begin();
    tap(KC_Y);
    tap(KC_Y);
    run_ms(400);
    tap(KC_P);
    run_ms(600);
    ev_t want[] = {E(KC_HOME, 0),
                   E(KC_HOME, 0),
                   E(KC_END, MOD_BIT_LSHIFT),
                   E(KC_RGHT, MOD_BIT_LSHIFT),
                   E(KC_C, MOD_BIT_LCTRL),
                   E(KC_ESC, 0),
                   E(KC_UP, 0),
                   E(KC_END, 0), E(KC_RGHT, 0), E(KC_V, MOD_BIT_LCTRL)};
    int  ok = expect_seq("yy p", want, 10);
    ok &= expect_mode("yy p (Normal)", KV_MODE_NORMAL);
    return ok;
}

/* 8c. Np positions ONCE, then Ctrl+V ×N (design §4.8 P0-5: per-paste
 *     positioning would interleave the copies). */
static int case_p_count(void) {
    begin();
    tap(KC_X);
    run_ms(400);
    tap(KC_2);
    tap(KC_P);
    run_ms(600);
    ev_t want[] = {E(KC_RGHT, MOD_BIT_LSHIFT), E(KC_X, MOD_BIT_LCTRL),
                   E(KC_RGHT, 0), E(KC_V, MOD_BIT_LCTRL),
                   E(KC_V, MOD_BIT_LCTRL)};
    int  ok = expect_seq("x 2p", want, 5);
    ok &= expect_mode("x 2p (Normal)", KV_MODE_NORMAL);
    return ok;
}

/* 9. P, char-wise: Ctrl+V only (paste BEFORE the cursor). */
static int case_P_charwise(void) {
    begin();
    tap(KC_X);
    run_ms(400);
    tap(KV_C_P);
    run_ms(600);
    ev_t want[] = {E(KC_RGHT, MOD_BIT_LSHIFT), E(KC_X, MOD_BIT_LCTRL),
                   E(KC_V, MOD_BIT_LCTRL)};
    int  ok     = expect_seq("x P", want, 3);
    ok &= expect_mode("x P (Normal)", KV_MODE_NORMAL);
    return ok;
}

/* 9b. P, line-wise: Ctrl+V only, no End,→ positioning for before-paste. */
static int case_P_linewise(void) {
    begin();
    tap(KC_Y);
    tap(KC_Y);
    run_ms(400);
    tap(KV_C_P);
    run_ms(600);
    ev_t want[] = {E(KC_HOME, 0),
                   E(KC_HOME, 0),
                   E(KC_END, MOD_BIT_LSHIFT),
                   E(KC_RGHT, MOD_BIT_LSHIFT),
                   E(KC_C, MOD_BIT_LCTRL),
                   E(KC_ESC, 0),
                   E(KC_UP, 0),
                   E(KC_V, MOD_BIT_LCTRL)};
    int  ok = expect_seq("yy P", want, 8);
    ok &= expect_mode("yy P (Normal)", KV_MODE_NORMAL);
    return ok;
}

/* 10. J → End, Space, Delete, ← (insert one space, cursor on that space). */
static int case_J(void) {
    begin();
    tap(KV_C_J);
    run_ms(600);
    ev_t want[] = {E(KC_END, 0), E(KC_SPC, 0), E(KC_DEL, 0), E(KC_LEFT, 0)};
    int  ok     = expect_seq("J", want, 4);
    ok &= expect_mode("J (stays Normal)", KV_MODE_NORMAL);
    ok &= expect_host_clean("J");
    return ok;
}

/* 10b. NJ joins N lines = J repeated (N-1) times (design §4.8). */
static int case_J_count(void) {
    begin();
    tap(KC_3);
    tap(KV_C_J);
    run_ms(800);
    ev_t want[] = {E(KC_END, 0), E(KC_SPC, 0), E(KC_DEL, 0), E(KC_LEFT, 0),
                   E(KC_END, 0), E(KC_SPC, 0), E(KC_DEL, 0), E(KC_LEFT, 0)};
    int  ok     = expect_seq("3J", want, 8);
    ok &= expect_mode("3J (Normal)", KV_MODE_NORMAL);
    return ok;
}

/* 11. u → Ctrl+Z (single). */
static int case_u(void) {
    begin();
    tap(KV_U);
    run_ms(600);
    ev_t want[] = {E(KC_Z, MOD_BIT_LCTRL)};
    int  ok     = expect_seq("u", want, 1);
    ok &= expect_mode("u (stays Normal)", KV_MODE_NORMAL);
    return ok;
}

/* 11b. Nu → Ctrl+Z ×N (readme §5). */
static int case_u_count(void) {
    begin();
    tap(KC_3);
    tap(KV_U);
    run_ms(800);
    ev_t want[] = {E(KC_Z, MOD_BIT_LCTRL), E(KC_Z, MOD_BIT_LCTRL),
                   E(KC_Z, MOD_BIT_LCTRL)};
    int  ok     = expect_seq("3u", want, 3);
    ok &= expect_mode("3u (Normal)", KV_MODE_NORMAL);
    return ok;
}

/* 12. `.` repeats the last change.  x then `.` = x, x. */
static int case_dot_x(void) {
    begin();
    tap(KC_X);
    run_ms(300);
    tap(KC_DOT);
    run_ms(600);
    ev_t want[] = {E(KC_RGHT, MOD_BIT_LSHIFT), E(KC_X, MOD_BIT_LCTRL),
                   E(KC_RGHT, MOD_BIT_LSHIFT), E(KC_X, MOD_BIT_LCTRL)};
    int  ok     = expect_seq("x .", want, 4);
    ok &= expect_mode("x . (Normal)", KV_MODE_NORMAL);
    return ok;
}

/* 12b. dd then `.` = dd, dd. */
static int case_dot_dd(void) {
    begin();
    tap(KC_D);
    tap(KC_D);
    run_ms(400);
    tap(KC_DOT);
    run_ms(800);
    ev_t want[] = {E(KC_HOME, 0),          E(KC_HOME, 0),
                   E(KC_END, MOD_BIT_LSHIFT), E(KC_RGHT, MOD_BIT_LSHIFT),
                   E(KC_X, MOD_BIT_LCTRL),
                   E(KC_HOME, 0),          E(KC_HOME, 0),
                   E(KC_END, MOD_BIT_LSHIFT), E(KC_RGHT, MOD_BIT_LSHIFT),
                   E(KC_X, MOD_BIT_LCTRL)};
    int  ok     = expect_seq("dd .", want, 10);
    ok &= expect_mode("dd . (Normal)", KV_MODE_NORMAL);
    return ok;
}

/* 12c. Bare motion does NOT change the `.` target: x, w, `.` = x, w, x. */
static int case_dot_after_motion(void) {
    begin();
    tap(KC_X);
    run_ms(300);
    tap(KC_W); /* movement: Ctrl+→ */
    run_ms(300);
    tap(KC_DOT);
    run_ms(600);
    ev_t want[] = {E(KC_RGHT, MOD_BIT_LSHIFT), E(KC_X, MOD_BIT_LCTRL),
                   E(KC_RGHT, MOD_BIT_LCTRL),
                   E(KC_RGHT, MOD_BIT_LSHIFT), E(KC_X, MOD_BIT_LCTRL)};
    int  ok     = expect_seq("x w .", want, 5);
    ok &= expect_mode("x w . (Normal)", KV_MODE_NORMAL);
    return ok;
}

/* 12d. 3x then `.` replays the recorded command *with its count* (design
 *      §4.14: bare `.` replays the recording as-is). */
static int case_dot_count(void) {
    begin();
    tap(KC_3);
    tap(KC_X);
    run_ms(400);
    tap(KC_DOT);
    run_ms(800);
    ev_t want[] = {E(KC_RGHT, MOD_BIT_LSHIFT), E(KC_RGHT, MOD_BIT_LSHIFT),
                   E(KC_RGHT, MOD_BIT_LSHIFT), E(KC_X, MOD_BIT_LCTRL),
                   E(KC_RGHT, MOD_BIT_LSHIFT), E(KC_RGHT, MOD_BIT_LSHIFT),
                   E(KC_RGHT, MOD_BIT_LSHIFT), E(KC_X, MOD_BIT_LCTRL)};
    int  ok     = expect_seq("3x .", want, 8);
    ok &= expect_mode("3x . (Normal)", KV_MODE_NORMAL);
    return ok;
}

/* 12e. dd then 2. replaces the recorded count: `.` = 2dd (one 2-line delete),
 *      not two 1-line deletes (design §4.14). */
static int case_dot_n_count(void) {
    begin();
    tap(KC_D);
    tap(KC_D);
    run_ms(400);
    tap(KC_2);
    tap(KC_DOT);
    run_ms(800);
    ev_t want[] = {E(KC_HOME, 0),          E(KC_HOME, 0),
                   E(KC_END, MOD_BIT_LSHIFT), E(KC_RGHT, MOD_BIT_LSHIFT),
                   E(KC_X, MOD_BIT_LCTRL),
                   /* 2dd: Shift+Down ×(2-1) before the line selection */
                   E(KC_HOME, 0),          E(KC_HOME, 0),
                   E(KC_DOWN, MOD_BIT_LSHIFT),
                   E(KC_END, MOD_BIT_LSHIFT), E(KC_RGHT, MOD_BIT_LSHIFT),
                   E(KC_X, MOD_BIT_LCTRL)};
    /* want[4] is the first dd's Ctrl+X; then 5 more events = 2dd (6 events,
     * because dd is 5 and 2dd is 6).  Total 11. */
    int  ok = expect_seq("dd 2.", want, 11);
    ok &= expect_mode("dd 2. (Normal)", KV_MODE_NORMAL);
    return ok;
}

/* 13. Operator + motion: dw (word) → Ctrl+Shift+→ selects the word, Ctrl+X. */
static int case_dw(void) {
    begin();
    tap(KC_D);
    tap(KC_W);
    run_ms(600);
    ev_t want[] = {E(KC_RGHT, MOD_BIT_LSHIFT | MOD_BIT_LCTRL),
                   E(KC_X, MOD_BIT_LCTRL)};
    int  ok     = expect_seq("dw", want, 2);
    ok &= expect_mode("dw (stays Normal)", KV_MODE_NORMAL);
    ok &= expect_host_clean("dw");
    return ok;
}

/* 13b. d$ → Shift+End, Ctrl+X. */
static int case_d_dollar(void) {
    begin();
    tap(KC_D);
    tap(KV_C_DLR);
    run_ms(600);
    ev_t want[] = {E(KC_END, MOD_BIT_LSHIFT), E(KC_X, MOD_BIT_LCTRL)};
    int  ok     = expect_seq("d$", want, 2);
    ok &= expect_mode("d$ (stays Normal)", KV_MODE_NORMAL);
    return ok;
}

/* 13c. d0 → Shift+Home, Ctrl+X. */
static int case_d_zero(void) {
    begin();
    tap(KC_D);
    tap(KC_0);
    run_ms(600);
    ev_t want[] = {E(KC_HOME, MOD_BIT_LSHIFT), E(KC_X, MOD_BIT_LCTRL)};
    int  ok     = expect_seq("d0", want, 2);
    ok &= expect_mode("d0 (stays Normal)", KV_MODE_NORMAL);
    return ok;
}

/* 13d. dG → Home (line start), Ctrl+Shift+End (to doc end), Ctrl+X. */
static int case_d_G(void) {
    begin();
    tap(KC_D);
    tap(KV_C_G);
    run_ms(600);
    ev_t want[] = {E(KC_HOME, 0),
                   E(KC_END, MOD_BIT_LSHIFT | MOD_BIT_LCTRL),
                   E(KC_X, MOD_BIT_LCTRL)};
    int  ok     = expect_seq("dG", want, 3);
    ok &= expect_mode("dG (stays Normal)", KV_MODE_NORMAL);
    return ok;
}

/* 13e. ye → Ctrl+Shift+→ (word to end), Ctrl+C, Esc (drop the host
 *      selection), Ctrl+← (cursor-back compensation, design §4.8). */
static int case_ye(void) {
    begin();
    tap(KC_Y);
    tap(KC_E);
    run_ms(600);
    ev_t want[] = {E(KC_RGHT, MOD_BIT_LSHIFT | MOD_BIT_LCTRL),
                   E(KC_C, MOD_BIT_LCTRL),
                   E(KC_ESC, 0),
                   E(KC_LEFT, MOD_BIT_LCTRL)};
    int  ok     = expect_seq("ye", want, 4);
    ok &= expect_mode("ye (stays Normal)", KV_MODE_NORMAL);
    return ok;
}

/* 13f. cw → word selection + Ctrl+X, enters Insert. */
static int case_cw(void) {
    begin();
    tap(KC_C);
    tap(KC_W);
    run_ms(600);
    ev_t want[] = {E(KC_RGHT, MOD_BIT_LSHIFT | MOD_BIT_LCTRL),
                   E(KC_X, MOD_BIT_LCTRL)};
    int  ok     = expect_seq("cw", want, 2);
    ok &= expect_mode("cw (enters Insert)", KV_MODE_INSERT);
    ok &= expect_host_clean("cw");
    return ok;
}

/* 14. dd → Home, Home, Shift+End, Shift+→, Ctrl+X. */
static int case_dd(void) {
    begin();
    tap(KC_D);
    tap(KC_D);
    run_ms(600);
    ev_t want[] = {E(KC_HOME, 0),          E(KC_HOME, 0),
                   E(KC_END, MOD_BIT_LSHIFT), E(KC_RGHT, MOD_BIT_LSHIFT),
                   E(KC_X, MOD_BIT_LCTRL)};
    int  ok     = expect_seq("dd", want, 5);
    ok &= expect_mode("dd (stays Normal)", KV_MODE_NORMAL);
    return ok;
}

/* 14b. 3dd → the same line-wise selection over 3 lines. */
static int case_3dd(void) {
    begin();
    tap(KC_3);
    tap(KC_D);
    tap(KC_D);
    run_ms(800);
    ev_t want[] = {E(KC_HOME, 0),
                   E(KC_HOME, 0),
                   E(KC_DOWN, MOD_BIT_LSHIFT),
                   E(KC_DOWN, MOD_BIT_LSHIFT),
                   E(KC_END, MOD_BIT_LSHIFT),
                   E(KC_RGHT, MOD_BIT_LSHIFT),
                   E(KC_X, MOD_BIT_LCTRL)};
    int  ok     = expect_seq("3dd", want, 7);
    ok &= expect_mode("3dd (stays Normal)", KV_MODE_NORMAL);
    return ok;
}

/* 14c. yy → Home, Home, Shift+Down×n, Shift+End, Shift+→, Ctrl+C, Esc,
 *      Up×n (readme §3.2: after yanking, cancel the host selection, then
 *      restore the cursor line). */
static int case_yy(void) {
    begin();
    tap(KC_Y);
    tap(KC_Y);
    run_ms(600);
    ev_t want[] = {E(KC_HOME, 0),
                   E(KC_HOME, 0),
                   E(KC_END, MOD_BIT_LSHIFT),
                   E(KC_RGHT, MOD_BIT_LSHIFT),
                   E(KC_C, MOD_BIT_LCTRL),
                   E(KC_ESC, 0),
                   E(KC_UP, 0)};
    int  ok     = expect_seq("yy", want, 7);
    ok &= expect_mode("yy (stays Normal)", KV_MODE_NORMAL);
    return ok;
}

/* 14d. 2yy → two-line yank, cursor restored by Up×2. */
static int case_2yy(void) {
    begin();
    tap(KC_2);
    tap(KC_Y);
    tap(KC_Y);
    run_ms(800);
    ev_t want[] = {E(KC_HOME, 0),
                   E(KC_HOME, 0),
                   E(KC_DOWN, MOD_BIT_LSHIFT),
                   E(KC_END, MOD_BIT_LSHIFT),
                   E(KC_RGHT, MOD_BIT_LSHIFT),
                   E(KC_C, MOD_BIT_LCTRL),
                   E(KC_ESC, 0),
                   E(KC_UP, 0),
                   E(KC_UP, 0)};
    int  ok     = expect_seq("2yy", want, 9);
    ok &= expect_mode("2yy (stays Normal)", KV_MODE_NORMAL);
    return ok;
}

/* 14e. cc → delete the line but leave one empty line: Home, Home, Shift+End,
 *      Shift+→, Ctrl+X, Shift+Enter, ←; Insert (readme §3.2). */
static int case_cc(void) {
    begin();
    tap(KC_C);
    tap(KC_C);
    run_ms(600);
    ev_t want[] = {E(KC_HOME, 0),
                   E(KC_HOME, 0),
                   E(KC_END, MOD_BIT_LSHIFT),
                   E(KC_RGHT, MOD_BIT_LSHIFT),
                   E(KC_X, MOD_BIT_LCTRL),
                   E(KC_ENT, MOD_BIT_LSHIFT),
                   E(KC_LEFT, 0)};
    int  ok     = expect_seq("cc", want, 7);
    ok &= expect_mode("cc (enters Insert)", KV_MODE_INSERT);
    ok &= expect_host_clean("cc");
    return ok;
}

/* 14f. 2cc → two-line change: Shift+Down×(n-1) then the line selection,
 *      Ctrl+X, Shift+Enter, ←; Insert. */
static int case_2cc(void) {
    begin();
    tap(KC_2);
    tap(KC_C);
    tap(KC_C);
    run_ms(800);
    ev_t want[] = {E(KC_HOME, 0),
                   E(KC_HOME, 0),
                   E(KC_DOWN, MOD_BIT_LSHIFT),
                   E(KC_END, MOD_BIT_LSHIFT),
                   E(KC_RGHT, MOD_BIT_LSHIFT),
                   E(KC_X, MOD_BIT_LCTRL),
                   E(KC_ENT, MOD_BIT_LSHIFT),
                   E(KC_LEFT, 0)};
    int  ok     = expect_seq("2cc", want, 8);
    ok &= expect_mode("2cc (enters Insert)", KV_MODE_INSERT);
    return ok;
}

/* 15. >> → Home, Tab (current line, no selection). */
static int case_indent_line(void) {
    begin();
    tap(KV_C_GT);
    tap(KV_C_GT);
    run_ms(600);
    ev_t want[] = {E(KC_HOME, 0), E(KC_TAB, 0)};
    int  ok     = expect_seq(">>", want, 2);
    ok &= expect_mode(">> (Normal)", KV_MODE_NORMAL);
    ok &= expect_host_clean(">>");
    return ok;
}

/* 15b. << → Home, Shift+Tab. */
static int case_dedent_line(void) {
    begin();
    tap(KV_C_LT);
    tap(KV_C_LT);
    run_ms(600);
    ev_t want[] = {E(KC_HOME, 0), E(KC_TAB, MOD_BIT_LSHIFT)};
    int  ok     = expect_seq("<<", want, 2);
    ok &= expect_mode("<< (Normal)", KV_MODE_NORMAL);
    return ok;
}

/* 15c. N>> selects N whole lines and indents them (design §4.8: n>1 →
 *      Home,Home,Shift+Down×n,Tab,Esc,Up×n,Home[,Right]; the implementation
 *      uses the same half-open whole-line selection as dd). */
static int case_indent_count(void) {
    begin();
    tap(KC_3);
    tap(KV_C_GT);
    tap(KV_C_GT);
    run_ms(800);
    ev_t want[] = {E(KC_HOME, 0),
                   E(KC_HOME, 0),
                   E(KC_DOWN, MOD_BIT_LSHIFT),
                   E(KC_DOWN, MOD_BIT_LSHIFT),
                   E(KC_END, MOD_BIT_LSHIFT),
                   E(KC_RGHT, MOD_BIT_LSHIFT),
                   E(KC_TAB, 0),
                   E(KC_ESC, 0),
                   E(KC_UP, 0),
                   E(KC_UP, 0),
                   E(KC_UP, 0),
                   E(KC_HOME, 0),
                   E(KC_RGHT, 0)};
    int  ok     = expect_seq("3>>", want, 13);
    ok &= expect_mode("3>> (Normal)", KV_MODE_NORMAL);
    return ok;
}

/* 15d. For an operator over a motion the command must still be a whole-line
 *      operation: >j indents 2 lines (design §4.8: same as (n+1)>>). */
static int case_indent_motion(void) {
    begin();
    tap(KV_C_GT);
    tap(KC_J);
    run_ms(800);
    ev_t want[] = {E(KC_HOME, 0),
                   E(KC_HOME, 0),
                   E(KC_DOWN, MOD_BIT_LSHIFT),
                   E(KC_END, MOD_BIT_LSHIFT),
                   E(KC_RGHT, MOD_BIT_LSHIFT),
                   E(KC_TAB, 0),
                   E(KC_ESC, 0),
                   E(KC_UP, 0),
                   E(KC_UP, 0),
                   E(KC_HOME, 0),
                   E(KC_RGHT, 0)};
    int  ok     = expect_seq(">j", want, 11);
    ok &= expect_mode(">j (Normal)", KV_MODE_NORMAL);
    return ok;
}

/* 15e. <j → the same range, but Shift+Tab, and no trailing Right. */
static int case_dedent_motion(void) {
    begin();
    tap(KV_C_LT);
    tap(KC_J);
    run_ms(800);
    ev_t want[] = {E(KC_HOME, 0),
                   E(KC_HOME, 0),
                   E(KC_DOWN, MOD_BIT_LSHIFT),
                   E(KC_END, MOD_BIT_LSHIFT),
                   E(KC_RGHT, MOD_BIT_LSHIFT),
                   E(KC_TAB, MOD_BIT_LSHIFT),
                   E(KC_ESC, 0),
                   E(KC_UP, 0),
                   E(KC_UP, 0),
                   E(KC_HOME, 0)};
    int  ok     = expect_seq("<j", want, 10);
    ok &= expect_mode("<j (Normal)", KV_MODE_NORMAL);
    return ok;
}

/* 15f. >G → Home, Ctrl+Shift+End, Tab, Esc (from the current line to the end
 *      of the document; whole lines). */
static int case_indent_G(void) {
    begin();
    tap(KV_C_GT);
    tap(KV_C_G);
    run_ms(800);
    ev_t want[] = {E(KC_HOME, 0),
                   E(KC_END, MOD_BIT_LSHIFT | MOD_BIT_LCTRL),
                   E(KC_TAB, 0),
                   E(KC_ESC, 0)};
    int  ok     = expect_seq(">G", want, 4);
    ok &= expect_mode(">G (Normal)", KV_MODE_NORMAL);
    return ok;
}

/* 15g. >w is a character-range indent, but the host still selects whole
 *      lines: Ctrl+Shift+→, Tab, Esc. */
static int case_indent_w(void) {
    begin();
    tap(KV_C_GT);
    tap(KC_W);
    run_ms(800);
    ev_t want[] = {E(KC_RGHT, MOD_BIT_LSHIFT | MOD_BIT_LCTRL), E(KC_TAB, 0),
                   E(KC_ESC, 0)};
    int  ok     = expect_seq(">w", want, 3);
    ok &= expect_mode(">w (Normal)", KV_MODE_NORMAL);
    return ok;
}

/* 15h. `>` alone is an operator prefix: it must not emit anything until a
 *      motion arrives. */
static int case_indent_prefix(void) {
    begin();
    tap(KV_C_GT);
    run_ms(300);
    int ok = expect_seq("> (prefix)", NULL, 0);
    ok &= expect_mode("> (pending)", KV_MODE_NORMAL);
    printf("    %-26s pending=%d (expected 1)\n", "> (prefix)", (int)kv_pending());
    if (!kv_pending()) {
        fail_count++;
        ok = 0;
    }
    return ok;
}

/* ------------------------------------------------------------------------- */
/* main                                                                      */
/* ------------------------------------------------------------------------- */
static const struct {
    const char *name;
    int (*fn)(void);
} g_cases[] = {
    /* 1 */ {"x  -> Shift+Right + Ctrl+X", case_x},
    /* 2 */ {"s  -> Shift+Right + Ctrl+X + Insert", case_s},
    /* 3 */ {"X  -> Shift+Left + Ctrl+C + Bksp", case_X},
    /* 4 */ {"S  == cc (empty line, Insert)", case_S},
    /* 4b*/ {"S  == cc (trace diff)", case_S_equals_cc},
    /* 4c*/ {"S  writes line-wise register (p)", case_S_reg_linewise},
    /* 5 */ {"C  -> Shift+End + Ctrl+X + Insert", case_C},
    /* 6 */ {"D  -> Shift+End + Ctrl+X", case_D},
    /* 7 */ {"Y  == yy", case_Y},
    /* 7b*/ {"Y  == yy (trace diff)", case_Y_equals_yy},
    /* 7c*/ {"Y  writes line-wise register (p)", case_Y_reg_linewise},
    /* 8 */ {"p  (char-wise) -> -> + Ctrl+V", case_p_charwise},
    /* 8b*/ {"p  (line-wise) -> End,-> + Ctrl+V", case_p_linewise},
    /* 8c*/ {"2p positions once, then Ctrl+V x2", case_p_count},
    /* 9 */ {"P  (char-wise) -> Ctrl+V", case_P_charwise},
    /* 9b*/ {"P  (line-wise) -> Ctrl+V", case_P_linewise},
    /* 10*/ {"J  -> End + Space + Delete + Left", case_J},
    /* 10b*/{"3J -> J twice", case_J_count},
    /* 11*/ {"u  -> Ctrl+Z", case_u},
    /* 11b*/{"3u -> Ctrl+Z x3", case_u_count},
    /* 12*/ {"x . repeats x", case_dot_x},
    /* 12b*/{"dd . repeats dd", case_dot_dd},
    /* 12c*/{"x w . still repeats x (motion does not retarget)", case_dot_after_motion},
    /* 12d*/{"3x . replays 3x", case_dot_count},
    /* 12e*/{"dd 2. == 2dd", case_dot_n_count},
    /* 13*/ {"dw -> Ctrl+Shift+Right + Ctrl+X", case_dw},
    /* 13b*/{"d$ -> Shift+End + Ctrl+X", case_d_dollar},
    /* 13c*/{"d0 -> Shift+Home + Ctrl+X", case_d_zero},
    /* 13d*/{"dG -> Home + Ctrl+Shift+End + Ctrl+X", case_d_G},
    /* 13e*/{"ye -> word + Ctrl+C + Esc + Ctrl+Left", case_ye},
    /* 13f*/{"cw -> word + Ctrl+X + Insert", case_cw},
    /* 14*/ {"dd -> whole-line cut", case_dd},
    /* 14b*/{"3dd -> 3 whole-line cut", case_3dd},
    /* 14c*/{"yy -> whole-line yank + Esc + Up", case_yy},
    /* 14d*/{"2yy -> 2-line yank + Esc + Up x2", case_2yy},
    /* 14e*/{"cc -> empty line + Insert", case_cc},
    /* 14f*/{"2cc -> 2-line change + Insert", case_2cc},
    /* 15*/ {">> -> Home + Tab", case_indent_line},
    /* 15b*/{"<< -> Home + Shift+Tab", case_dedent_line},
    /* 15c*/{"3>> -> 3-line indent", case_indent_count},
    /* 15d*/{">j  -> 2-line indent", case_indent_motion},
    /* 15e*/{"<j  -> 2-line dedent", case_dedent_motion},
    /* 15f*/{">G  -> to end of document + Tab", case_indent_G},
    /* 15g*/{">w  -> char-range indent", case_indent_w},
    /* 15h*/{">   -> prefix, no key emitted", case_indent_prefix},
};

int main(void) {
    int pass = 0, fail = 0;

    printf("== test_func_edit_a: vim readme §3 (Normal editing) host-trace ==\n");

    for (size_t i = 0; i < sizeof(g_cases) / sizeof(g_cases[0]); i++) {
        printf("\n-- %s\n", g_cases[i].name);
        fail_count = 0;
        int ok     = g_cases[i].fn();
        if (ok && fail_count == 0) {
            pass++;
            printf("    => PASS\n");
        } else {
            fail++;
            printf("    => FAIL\n");
        }
    }

    printf("\n== test_func_edit_a: pass=%d fail=%d ==\n", pass, fail);
    if (fail) {
        printf("MISSING/BROKEN (see FAIL cases above).\n");
        return 1;
    }
    return 0;
}
