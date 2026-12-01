/* test_func_unsupported_b.c — readme §11「不提供的功能」可执行规格（B 份）。
 *
 * 目的：把 /tmp/gluework/qmk-vim-fn/vim/readme.md §11 的“不提供”承诺变成可执行的
 * host_trace 断言，并覆盖 §3 的已知限制「`.` 不重复插入内容」：
 *   1. H / M / L          —— 屏幕顶/中/底行移动不提供
 *   2. %                  —— 匹配括号跳转不提供
 *   3. * / #              —— 搜索光标下词不提供
 *   4. 命名寄存器 `"`     —— 不提供（`"` 必须当普通键处理，不吞后续键）
 *   5. 宏录制 q           —— 不提供（q 不是前缀，不吞后续键）
 *   6. `.` 不重复插入内容 —— §3 已知限制（固件记录不到插入文本）
 *   7. zz / zt / zb      —— 滚动/居中不提供
 *
 * 判据（每条都只对 host_trace 断言）：
 *   - “不支持” = 引擎不得产生该命令应有的动作键序列（导航键、Ctrl 组合、滚动键…）；
 *   - 该物理键允许两种合法结局：透传给 QMK（host 能看到该键）或 KC_NO（吞键，无报告）；
 *   - 不得引入额外的按键/修饰键，也不得留下 pending 状态拖坏后续命令。
 *
 * 观察：host_trace = 宿主真正收到的报告（单槽端点、1 ms 轮询、KEEP_LAST）。
 * 驱动：vim_pipeline_process()（0..10 完整管线）+ 每毫秒 vim_keymap_common_task()。
 *       全程不调用 kv_emit_flush_now()（否则整条命令会塌进一个宿主帧）。
 *
 * 预期：1–5、7 项在“不提供”的当前实现上应当 PASS；第 6 项按 readme §3 的
 * 已知限制“`.` 不重复插入内容”断言，若实现（D26/D28）已经支持插入回放则会
 * FAIL —— 这正好把 readme 与实现的不一致记录成可执行证据，而不是改文档。
 *
 * 构建（在 engine/ 目录）：
 *   cc -std=c11 -O2 -Iinclude -Isrc -DKV_HOST_FRAME_MODEL -DVIM_TAP_GAP_MS=15 \
 *      -DQMK_KEYBOARD_H='"qmk_stub.h"' -Itest/glue -I/tmp/gluework \
 *      -o /tmp/t_unsup_b src/[a-z]*.c ../qmk/vim_glue.c ../qmk/vim_keymap_common.c \
 *      test/glue/host_frame.c test/glue/test_func_unsupported_b.c
 *   /tmp/t_unsup_b
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#include "qmk_stub.h"
#include "host_frame.h"
#include "emit.h"
#include "qmk-vim-fn/engine/include/kv.h"
#include "qmk-vim-fn/qmk/vim_glue.h"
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

/* Legacy 引擎路径（normal_layer = 0xFF）：引擎直接解析 h/j/k/l 等单键，
 * 这是没有空余层的键盘（以及引擎核心功能）的路径。层映射由键盘 keymap 负责，
 * 不在本测试的范围内。 */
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

/* ---- driver -------------------------------------------------------------- */

/* Feed a press through the real pipeline.  When the pipeline returns true
 * (QMK polarity: keep processing), register the key exactly like QMK's
 * process_action() would, so the host trace reflects the passthrough. */
static bool press(uint16_t kc) {
    keyrecord_t r = {0};
    r.event.pressed = true;
    bool pass = vim_pipeline_process(kc, &r, &g_cfg);
    if (pass) register_code(kc);
    return pass;
}

static bool release(uint16_t kc) {
    keyrecord_t r = {0};
    r.event.pressed = false;
    bool pass = vim_pipeline_process(kc, &r, &g_cfg);
    if (pass) unregister_code(kc);
    return pass;
}

/* Drive the firmware one virtual millisecond at a time; the host samples the
 * endpoint at its own (1 ms) poll period inside host_advance_1ms(). */
static void run_ms(uint32_t ms) {
    for (uint32_t i = 0; i < ms; i++) {
        host_advance_1ms();
        vim_keymap_common_task(host_now_ms());
    }
}

/* A quick tap with just enough host time for both edges to be sampled. */
static void tap(uint16_t kc) {
    press(kc);
    run_ms(2);
    release(kc);
    run_ms(2);
}

static void reset(void) {
    layer_state         = 0;
    default_layer_state = 0;
    vim_keymap_common_init();
    host_reset(1, HOST_KEEP_LAST, HOST_WAIT_YIELD);
}

/* INSERT -> NORMAL; this path emits no host key (readme §1). */
static void enter_normal(void) {
    tap(KV_ESC);
    run_ms(5);
}

/* ---- trace observers ----------------------------------------------------- */

static int report_has_key(const kbd_report_t *r, uint8_t key) {
    for (int i = 0; i < 6; i++)
        if (r->keys[i] == key) return 1;
    return 0;
}

static int report_has_mod(const kbd_report_t *r, uint8_t mod) {
    return (r->mods & mod) != 0;
}

/* 0->1 edges of `key` in the host trace from index `start` on.  One press of a
 * passed-through key yields exactly one edge; an engine-emitted tap also yields
 * one (press report), so this counts "the host saw this key go down". */
static int trace_key_edges_from(int start, uint8_t key) {
    int prev = 0, n = 0;
    for (int i = start; i < host_trace_len(); i++) {
        int has = report_has_key(host_trace(i), key);
        if (has && !prev) n++;
        prev = has;
    }
    return n;
}

/* 0->1 edges of a chord: report carries BOTH `mod` and `key`. */
static int trace_chord_edges_from(int start, uint8_t mod, uint8_t key) {
    int prev = 0, n = 0;
    for (int i = start; i < host_trace_len(); i++) {
        const kbd_report_t *r = host_trace(i);
        int has = report_has_key(r, key) && report_has_mod(r, mod);
        if (has && !prev) n++;
        prev = has;
    }
    return n;
}

/* First key in the trace from `start` that is not in `allowed`.
 * Returns -1 when every host-visible key is an expected passthrough key. */
static int trace_bad_key_from(int start, const uint8_t *allowed, int n_allowed) {
    for (int i = start; i < host_trace_len(); i++) {
        const kbd_report_t *r = host_trace(i);
        for (int k = 0; k < 6; k++) {
            uint8_t key = r->keys[k];
            if (!key) continue;
            int ok = 0;
            for (int j = 0; j < n_allowed; j++)
                if (key == allowed[j]) { ok = 1; break; }
            if (!ok) return (int)key;
        }
    }
    return -1;
}

/* First report from `start` holding modifier bits outside `allowed_mods`.
 * Returns the offending mask (0 = clean).  Catches an engine action that
 * smuggles Ctrl/Alt/GUI onto the wire. */
static int trace_bad_mods_from(int start, uint8_t allowed_mods) {
    for (int i = start; i < host_trace_len(); i++) {
        uint8_t bad = (uint8_t)(host_trace(i)->mods & (uint8_t)~allowed_mods);
        if (bad) return (int)bad;
    }
    return 0;
}

static int trace_has_nav(void) {
    static const uint8_t nav[] = {KC_LEFT, KC_RGHT, KC_UP, KC_DOWN,
                                  KC_HOME, KC_END, KC_PGUP, KC_PGDN};
    int found = 0;
    for (int i = 0; i < host_trace_len(); i++)
        for (size_t k = 0; k < sizeof(nav) / sizeof(nav[0]); k++)
            if (report_has_key(host_trace(i), nav[k])) found = 1;
    return found;
}

static void dump_trace(const char *tag) {
    printf("  %s trace=%d:\n", tag, host_trace_len());
    for (int i = 0; i < host_trace_len(); i++) {
        const kbd_report_t *r = host_trace(i);
        printf("   [%02d] mods=%02x keys=%02x %02x %02x %02x %02x %02x\n", i, r->mods,
               r->keys[0], r->keys[1], r->keys[2], r->keys[3], r->keys[4], r->keys[5]);
    }
}

/* ==========================================================================
 * 1. H / M / L —— 屏幕顶/中/底行移动不提供（readme §11：需要读文本）。
 *
 * 物理 H/M/L = Shift + h/m/l。引擎读不到屏幕行，必须把它当普通键处理：
 * 要么透传（宿主收到 Shift+h），要么吞掉（KC_NO）；绝不许发出任何
 * Home/End/方向键/Ctrl 组合形式的“屏幕行移动”。
 * ========================================================================== */
static void expect_unsupported_shift_letter(const char *name, uint8_t base) {
    reset();
    enter_normal();
    CHECK(host_trace_len() == 0); /* precondition: Insert->Normal is silent */

    press(KV_LSFT);
    run_ms(2);
    bool pass = press(base);
    run_ms(2);
    release(base);
    run_ms(2);
    release(KV_LSFT);
    run_ms(5);

    int key_edges   = trace_key_edges_from(0, base);
    int chord_edges = trace_chord_edges_from(0, MOD_BIT_LSHIFT, base);
    uint8_t allowed[1] = {base};

    dump_trace(name);
    printf("  %s: pass=%d key_edges=%d chord_edges=%d nav=%d bad_key=%d bad_mods=%02x\n",
           name, pass, key_edges, chord_edges, trace_has_nav(),
           trace_bad_key_from(0, allowed, 1), trace_bad_mods_from(0, MOD_BIT_LSHIFT));

    /* 合法结局二选一：透传 => 宿主必须看到 Shift+base；KC_NO => 宿主看不到 base。 */
    CHECK(pass ? (chord_edges == 1) : (key_edges == 0));
    /* 不支持的硬性判据：不得有动作键（含任何导航键）。 */
    CHECK(trace_bad_key_from(0, allowed, 1) < 0);
    CHECK(trace_has_nav() == 0);
    CHECK(trace_bad_mods_from(0, MOD_BIT_LSHIFT) == 0);
    /* 不能留下 pending（H/M/L 不是前缀），模式仍是 Normal。 */
    CHECK(kv_pending() == false);
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
}

static void test_unsupported_H_M_L(void) {
    expect_unsupported_shift_letter("H", KV_H);
    expect_unsupported_shift_letter("M", KV_M);
    expect_unsupported_shift_letter("L", KV_L);

    /* 附加证据：H 之后 w 仍是一条完整命令（Ctrl+Right），说明 H 没有把
     * 待决/模式状态弄脏。若 H 被错误地当成某个前缀，w 不会执行。 */
    reset();
    enter_normal();
    press(KV_LSFT); run_ms(2);
    press(KV_H);    run_ms(2);
    release(KV_H);  run_ms(2);
    release(KV_LSFT); run_ms(2);
    int before = host_trace_len();
    tap(KV_W);
    run_ms(40);
    printf("  H then w: ctrl+right edges=%d\n",
           trace_chord_edges_from(before, MOD_BIT_LCTRL, KV_RGHT));
    CHECK(trace_chord_edges_from(before, MOD_BIT_LCTRL, KV_RGHT) == 1);
}

/* ==========================================================================
 * 2. % —— 匹配括号跳转不提供（readme §11：需要读文本）。
 * 物理 % = Shift+5。同 H/M/L 判据。
 * ========================================================================== */
static void expect_unsupported_shift_digit(const char *name, uint8_t base) {
    reset();
    enter_normal();
    CHECK(host_trace_len() == 0);

    press(KV_LSFT);
    run_ms(2);
    bool pass = press(base);
    run_ms(2);
    release(base);
    run_ms(2);
    release(KV_LSFT);
    run_ms(5);

    int key_edges   = trace_key_edges_from(0, base);
    int chord_edges = trace_chord_edges_from(0, MOD_BIT_LSHIFT, base);
    uint8_t allowed[1] = {base};

    dump_trace(name);
    printf("  %s: pass=%d key_edges=%d chord_edges=%d nav=%d bad_key=%d bad_mods=%02x\n",
           name, pass, key_edges, chord_edges, trace_has_nav(),
           trace_bad_key_from(0, allowed, 1), trace_bad_mods_from(0, MOD_BIT_LSHIFT));

    CHECK(pass ? (chord_edges == 1) : (key_edges == 0));
    CHECK(trace_bad_key_from(0, allowed, 1) < 0);
    CHECK(trace_has_nav() == 0);
    CHECK(trace_bad_mods_from(0, MOD_BIT_LSHIFT) == 0);
    CHECK(kv_pending() == false);
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
}

static void test_unsupported_percent(void) {
    expect_unsupported_shift_digit("%", KV_5);
}

/* ==========================================================================
 * 3. * / # —— 搜索光标下词不提供（readme §11：需要读文本）。
 * 物理 * = Shift+8， # = Shift+3。
 * ========================================================================== */
static void test_unsupported_star_hash(void) {
    expect_unsupported_shift_digit("*", KV_8);
    expect_unsupported_shift_digit("#", KV_3);
}

/* ==========================================================================
 * 4. 命名寄存器 —— `"` 前缀不提供（readme §11：寄存器剔除）。
 *
 * `"`（Shift+'）必须当普通键：透传（宿主看到 "）或 KC_NO；绝不能进入
 * “等寄存器名”的前缀状态。关键可观察量：随后的 `a` 必须仍是独立的 append
 * 命令（引擎发 Right 进 Insert）；若 `"` 是寄存器前缀，`a` 会被当作寄存器名
 * 吞掉，不会有 Right。
 * ========================================================================== */
static void test_unsupported_named_register(void) {
    reset();
    enter_normal();
    CHECK(host_trace_len() == 0);

    press(KV_LSFT);
    run_ms(2);
    bool pass = press(KV_QUOT);
    run_ms(2);
    release(KV_QUOT);
    run_ms(2);
    release(KV_LSFT);
    run_ms(5);

    int key_edges   = trace_key_edges_from(0, KV_QUOT);
    int chord_edges = trace_chord_edges_from(0, MOD_BIT_LSHIFT, KV_QUOT);
    uint8_t allowed[1] = {KV_QUOT};

    dump_trace("\" prefix");
    printf("  \": pass=%d key_edges=%d chord_edges=%d bad_key=%d bad_mods=%02x pending=%d\n",
           pass, key_edges, chord_edges, trace_bad_key_from(0, allowed, 1),
           trace_bad_mods_from(0, MOD_BIT_LSHIFT), kv_pending());

    CHECK(pass ? (chord_edges == 1) : (key_edges == 0));
    CHECK(trace_bad_key_from(0, allowed, 1) < 0);
    CHECK(trace_bad_mods_from(0, MOD_BIT_LSHIFT) == 0);
    /* `"` 不是前缀：不得留下 pending。 */
    CHECK(kv_pending() == false);
    CHECK(kv_get_mode() == KV_MODE_NORMAL);

    /* 关键：`"` 之后 `a` 独立执行（插入定位 Right），而不是被寄存器名吞掉。 */
    int before = host_trace_len();
    tap(KV_A);
    run_ms(40);
    int right_edges = trace_key_edges_from(before, KV_RGHT);
    uint8_t allowed_a[1] = {KV_RGHT};
    dump_trace("\" then a");
    printf("  \" then a: right_edges=%d mode=%d bad_key=%d\n",
           right_edges, (int)kv_get_mode(),
           trace_bad_key_from(before, allowed_a, 1));
    CHECK(right_edges == 1);
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(trace_bad_key_from(before, allowed_a, 1) < 0);
}

/* ==========================================================================
 * 5. 宏录制 q —— 不提供（readme §11：@ 宏/寄存器剔除）。
 *
 * q 必须当普通键：透传或 KC_NO；不能开始录制。关键可观察量：
 * q 之后 `a` 仍独立执行（Right）；若 q 开始录制宏，a 会被录进去而不执行。
 * ========================================================================== */
static void test_unsupported_macro_record(void) {
    reset();
    enter_normal();
    CHECK(host_trace_len() == 0);

    bool p1 = press(KV_Q);
    run_ms(2);
    release(KV_Q);
    run_ms(2);

    int q_edges = trace_key_edges_from(0, KV_Q);
    uint8_t allowed[1] = {KV_Q};
    dump_trace("q");
    printf("  q: pass=%d q_edges=%d bad_key=%d bad_mods=%02x pending=%d mode=%d\n",
           p1, q_edges, trace_bad_key_from(0, allowed, 1),
           trace_bad_mods_from(0, 0), kv_pending(), (int)kv_get_mode());

    CHECK(p1 ? (q_edges == 1) : (q_edges == 0));
    CHECK(trace_bad_key_from(0, allowed, 1) < 0);
    CHECK(trace_bad_mods_from(0, 0) == 0);
    CHECK(kv_pending() == false);            /* q 不是宏录制前缀 */
    CHECK(kv_get_mode() == KV_MODE_NORMAL);

    /* q 之后 a 仍是独立命令：进入 Insert 并输出 Right。 */
    int before = host_trace_len();
    tap(KV_A);
    run_ms(40);
    uint8_t allowed_a[1] = {KV_RGHT};
    dump_trace("q then a");
    printf("  q then a: right_edges=%d mode=%d bad_key=%d\n",
           trace_key_edges_from(before, KV_RGHT), (int)kv_get_mode(),
           trace_bad_key_from(before, allowed_a, 1));
    CHECK(trace_key_edges_from(before, KV_RGHT) == 1);
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(trace_bad_key_from(before, allowed_a, 1) < 0);

    /* 回 Normal，再按一次 q：a 已经被插入期消费，q 依旧不得吞键/进入录制。 */
    tap(KV_ESC);
    run_ms(5);
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    int before2 = host_trace_len();
    bool p2 = press(KV_Q);
    run_ms(2);
    release(KV_Q);
    run_ms(2);
    printf("  q(2nd): pass=%d q_edges=%d pending=%d\n", p2,
           trace_key_edges_from(before2, KV_Q), kv_pending());
    CHECK(p2 ? (trace_key_edges_from(before2, KV_Q) == 1)
             : (trace_key_edges_from(before2, KV_Q) == 0));
    CHECK(kv_pending() == false);
}

/* ==========================================================================
 * 6. `.` 不重复插入内容 —— readme §3 已知限制：
 *    “插入（i a o …）键入的文本固件记录不到，故 `.` 不会重复插入内容”。
 *
 * 用例：i A B Esc . —— 宿主只能看到第一次插入的 A、B；`.` 不得再送 A/B。
 * ========================================================================== */
static void test_dot_does_not_repeat_insert(void) {
    reset();
    enter_normal();
    CHECK(host_trace_len() == 0);

    tap(KV_I);                 /* i：进入 Insert（无输出） */
    run_ms(5);
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    tap(KV_A);                 /* 键入 A */
    run_ms(5);
    tap(KV_B);                 /* 键入 B */
    run_ms(5);

    int a_first = trace_key_edges_from(0, KV_A);
    int b_first = trace_key_edges_from(0, KV_B);
    tap(KV_ESC);               /* 离开 Insert：回 Normal，Esc 被吞 */
    run_ms(5);
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    CHECK(trace_key_edges_from(0, KV_ESC) == 0);
    printf("  insert: A_edges=%d B_edges=%d\n", a_first, b_first);
    CHECK(a_first == 1);
    CHECK(b_first == 1);

    int before = host_trace_len();
    tap(KV_DOT);               /* .：readme 说不得重复插入内容 */
    run_ms(60);

    int a_again = trace_key_edges_from(before, KV_A);
    int b_again = trace_key_edges_from(before, KV_B);
    dump_trace("dot");
    printf("  .: A_again=%d B_again=%d bad_key=%d pending=%d\n",
           a_again, b_again, trace_bad_key_from(before, NULL, 0), kv_pending());
    if (a_again || b_again) {
        printf("  NOTE: readme §3 说 `.` 不重复插入内容；host_trace 却在 `.` 之后再次"
               "收到插入的 A/B（当前实现 D26/D28 已回放插入文本，与文档承诺冲突）。\n");
    }

    CHECK(a_again == 0);       /* 文档要求：`.` 不重复插入内容 */
    CHECK(b_again == 0);
}

/* ==========================================================================
 * 7. zz / zt / zb —— 滚动/居中不提供（readme §11：屏幕行命令）。
 *
 * 物理 z = KC_Z（无 Shift；Shift+Z 是 Z 前缀，属支持功能，不在本用例）。
 * z 必须当普通键：透传或 KC_NO；不能进入“等 zz/zt/zb 第二击”的前缀状态，
 * 也不能发出任何滚动键（Ctrl+Y/Ctrl+E、PgUp/PgDn、Home/End…）。
 * ========================================================================== */
static void test_unsupported_zz_zt_zb(void) {
    reset();
    enter_normal();
    CHECK(host_trace_len() == 0);

    bool p1 = press(KV_Z);
    run_ms(2);
    release(KV_Z);
    run_ms(2);
    bool p2 = press(KV_Z);
    run_ms(2);
    release(KV_Z);
    run_ms(2);

    int z_edges = trace_key_edges_from(0, KV_Z);
    uint8_t allowed[1] = {KV_Z};
    dump_trace("zz");
    printf("  zz: pass1=%d pass2=%d z_edges=%d bad_key=%d bad_mods=%02x nav=%d pending=%d\n",
           p1, p2, z_edges, trace_bad_key_from(0, allowed, 1),
           trace_bad_mods_from(0, 0), trace_has_nav(), kv_pending());

    /* 两次 z 要么都透传（宿主看到两次），要么都被 KC_NO 吞掉。
     * 边沿数必须与两次 press 的返回值逐项一致。 */
    CHECK(z_edges == (p1 ? 1 : 0) + (p2 ? 1 : 0));
    /* 硬性判据：不得有滚动动作键、不得带修饰。 */
    CHECK(trace_bad_key_from(0, allowed, 1) < 0);
    CHECK(trace_has_nav() == 0);
    CHECK(trace_bad_mods_from(0, 0) == 0);
    /* z 不是前缀：不得留下 pending。 */
    CHECK(kv_pending() == false);
    CHECK(kv_get_mode() == KV_MODE_NORMAL);

    /* 补充覆盖 zt / zb 的按键序列：z 不支持时，第二击必须按独立键解释。
     *   zt：t 不是 vim 键码 => 透传（宿主看到 T）。若 zt 被当作滚动命令，
     *       t 会被吞、且会发出滚动动作键。
     *   zb：b 是受支持的词移动 => 引擎发 Ctrl+Left。若 zb 被当作滚动命令，
     *       b 会被吞、改发滚动动作键。两者都证明 z 没有成为前缀。 */
    {
        /* zt */
        reset();
        enter_normal();
        press(KV_Z); run_ms(2); release(KV_Z); run_ms(2);
        bool pt = press(KV_T); run_ms(2); release(KV_T); run_ms(2);
        int t_edges = trace_key_edges_from(0, KV_T);
        uint8_t allowed_t[2] = {KV_Z, KV_T};
        dump_trace("zt");
        printf("  zt: pass_t=%d t_edges=%d bad_key=%d nav=%d pending=%d\n",
               pt, t_edges, trace_bad_key_from(0, allowed_t, 2),
               trace_has_nav(), kv_pending());
        CHECK(pt == true);              /* t 是普通键，必须透传 */
        CHECK(t_edges == 1);
        CHECK(trace_bad_key_from(0, allowed_t, 2) < 0);
        CHECK(trace_has_nav() == 0);
        CHECK(kv_pending() == false);
    }
    {
        /* zb：b 必须作为独立 motion 执行（Ctrl+Left），证明 z 无前缀语义。 */
        reset();
        enter_normal();
        press(KV_Z); run_ms(2); release(KV_Z); run_ms(2);
        int before_b = host_trace_len();
        bool pb = press(KV_B); run_ms(2); release(KV_B); run_ms(40);
        int ctrl_left = trace_chord_edges_from(before_b, MOD_BIT_LCTRL, KV_LEFT);
        uint8_t allowed_b[2] = {KV_Z, KV_LEFT};
        dump_trace("zb");
        printf("  zb: pass_b=%d ctrl_left_edges=%d bad_key=%d pending=%d\n",
               pb, ctrl_left, trace_bad_key_from(0, allowed_b, 2), kv_pending());
        CHECK(pb == false);             /* b 被引擎消费（motion） */
        CHECK(ctrl_left == 1);          /* 且真的是 b 的词移动，不是滚动动作 */
        CHECK(trace_bad_key_from(0, allowed_b, 2) < 0);
        CHECK(kv_pending() == false);
    }
}

/* ========================================================================== */
static int run_case(const char *name, void (*fn)(void)) {
    int p0 = g_pass, f0 = g_fail;
    printf("\n---- %s ----\n", name);
    fn();
    int checks = (g_pass - p0) + (g_fail - f0);
    int ok = (g_fail == f0);
    printf("---- %s: %s (%d checks)\n", name, ok ? "PASS" : "FAIL", checks);
    return ok ? 0 : 1;
}

int main(void) {
    int bad = 0;

    printf("== test_func_unsupported_b (readme §11; host_trace only) ==\n");

    bad |= run_case("1 H/M/L unsupported", test_unsupported_H_M_L);
    bad |= run_case("2 % unsupported", test_unsupported_percent);
    bad |= run_case("3 * and # unsupported", test_unsupported_star_hash);
    bad |= run_case("4 named register unsupported", test_unsupported_named_register);
    bad |= run_case("5 macro record q unsupported", test_unsupported_macro_record);
    bad |= run_case("6 dot does not repeat insert", test_dot_does_not_repeat_insert);
    bad |= run_case("7 zz/zt/zb unsupported", test_unsupported_zz_zt_zb);

    printf("\n== test_func_unsupported_b: pass=%d fail=%d ==\n", g_pass, g_fail);
    return bad ? 1 : 0;
}
