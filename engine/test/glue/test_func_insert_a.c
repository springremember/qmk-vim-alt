/* test_func_insert_a.c — 功能验收：vim/readme.md §4「插入（Normal → Insert）」。
 *
 * 被测：qmk/vim_glue.c + qmk/vim_keymap_common.c + engine（当前实现）。
 * 观察：host_trace —— 宿主**真实收到的报告**（frame-aware 单槽端点，最严格），
 *       1 ms 一步驱动 vim_keymap_common_task()，全程不使用 kv_emit_flush_now()。
 * 断言：只对报告流 + kv_get_mode() 断言，不对 QMK API 调用日志断言。
 * 产品代码未改动（本文件只新增测试）。
 *
 * 覆盖（readme §4 的 6 个插入入口 + 模式回退 + `.` 回放）：
 *   1. i  → Insert（原地，不发宿主键）
 *   2. I  → Home 后 Insert
 *   3. a  → Right 后 Insert（光标右侧）
 *   4. A  → End 后 Insert
 *   5. o  → End + Shift+Enter（下方新起一行）
 *   6. O  → Home + Shift+Enter + Up（上方新起一行）
 *   7. Insert 下 Esc（非宽限）→ 回 Normal，且**不发送** Esc
 *   8. 插入键入的文本被记录：`. ` 回放（A、B 再各出现一次，顺序 A 前 B 后）
 *
 * 构建（在 engine/ 目录）：
 *   cc -std=c11 -O2 -Iinclude -Isrc -DKV_HOST_FRAME_MODEL -DVIM_TAP_GAP_MS=15 \
 *      -DQMK_KEYBOARD_H='"qmk_stub.h"' -Itest/glue -I/tmp/gluework -o /tmp/t_ins_a \
 *      src/*.c ../qmk/vim_glue.c ../qmk/vim_keymap_common.c \
 *      test/glue/host_frame.c test/glue/test_func_insert_a.c
 *   /tmp/t_ins_a
 *
 * 说明：每条行为在**当前实现**上应为绿；若实现缺失/回归则红并打印观测证据。
 *       本测试不做 xfail —— 失败就是功能不满足 readme §4。
 */
#include <stdio.h>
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

static const vim_cfg_t g_cfg = {
    .fn_layer         = 4,
    /* 本测试直接驱动引擎，不走 QMK 模式层：0xFF = 保持引擎状态机语义。 */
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

/* ---- pipeline + host emulation（mirrors test_d30_a.c） ---- */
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

/* Drive the firmware one virtual millisecond at a time (never flush_now). */
static void run_ms(uint32_t ms) {
    for (uint32_t i = 0; i < ms; i++) {
        host_advance_1ms();
        vim_keymap_common_task(host_now_ms());
    }
}

/* 一个**真实**的字符键入：按下、让宿主采样、抬起、再让宿主采样。
 * （tap() 把两个边沿放在同一毫秒里，单槽端点只会留下 release，宿主看不到字符。） */
static void type_key(uint16_t kc) {
    press(kc);
    run_ms(2);
    release(kc);
    run_ms(2);
}

static void reset(void) {
    layer_state         = 0;
    default_layer_state = 0;
    vim_keymap_common_init();
    /* KEEP_FIRST = 端点忙则丢新报告：任何“同一帧塞两条报告”的实现缺陷都会暴露。 */
    host_reset(1, HOST_KEEP_FIRST, HOST_WAIT_YIELD);
}

/* 初始 INSERT（开机默认）→ NORMAL：非宽限 Esc，静默（不发 Esc）。 */
static void enter_normal(void) {
    tap(KC_ESC);
    run_ms(20);
}

/* ---- trace helpers（所有断言都建立在这些之上） ---- */
static int report_has_key(const kbd_report_t *r, uint8_t key) {
    for (int i = 0; i < 6; i++)
        if (r->keys[i] == key) return 1;
    return 0;
}
static int report_has_mod(const kbd_report_t *r, uint8_t mod) { return (r->mods & mod) != 0; }
static int report_key_count(const kbd_report_t *r) {
    int n = 0;
    for (int i = 0; i < 6; i++)
        if (r->keys[i]) n++;
    return n;
}

/* 按宿主实际收到报告的先后，收集「本次按键」的键码序列（每个 tap 的 press 报告
 * 恰含 1 个键；release 报告为空，不计）。 */
#define MAX_SEQ 64
static int collect_seq(uint8_t *out, int cap) {
    int n = 0;
    for (int i = 0; i < host_trace_len() && n < cap; i++) {
        const kbd_report_t *r = host_trace(i);
        for (int k = 0; k < 6; k++) {
            if (r->keys[k]) {
                out[n++] = r->keys[k];
                break;
            }
        }
    }
    return n;
}

static int trace_count_key(uint8_t key) {
    int n = 0;
    for (int i = 0; i < host_trace_len(); i++)
        if (report_has_key(host_trace(i), key)) n++;
    return n;
}

/* 第 n 次（1-based）含 key 的报告下标；没有返回 -1。 */
static int nth_key_index(uint8_t key, int n) {
    for (int i = 0; i < host_trace_len(); i++) {
        if (report_has_key(host_trace(i), key)) {
            if (--n == 0) return i;
        }
    }
    return -1;
}

static const kbd_report_t *first_report_with_key(uint8_t key) {
    int i = nth_key_index(key, 1);
    return (i >= 0) ? host_trace(i) : NULL;
}

static const char *kc_name(uint8_t kc) {
    switch (kc) {
        case (uint8_t)KC_HOME: return "Home";
        case (uint8_t)KC_END:  return "End";
        case (uint8_t)KC_RGHT: return "Right";
        case (uint8_t)KC_LEFT: return "Left";
        case (uint8_t)KC_UP:   return "Up";
        case (uint8_t)KC_ENT:  return "Enter";
        case (uint8_t)KC_ESC:  return "Esc";
        case (uint8_t)KC_A:    return "a";
        case (uint8_t)KC_B:    return "b";
        case (uint8_t)KC_Z:    return "z";
        case (uint8_t)KC_H:    return "h";
        default:               return "?";
    }
}

static void print_seq(const char *tag, const uint8_t *s, int n) {
    printf("  %s seq[%d]=", tag, n);
    for (int i = 0; i < n; i++) printf("%s%s", i ? "," : "", kc_name(s[i]));
    if (n == 0) printf("(none)");
    printf("\n");
}

static void verdict(const char *name, int fail_before) {
    printf("%s %-10s (trace=%d)\n", g_fail == fail_before ? "PASS" : "FAIL", name,
           host_trace_len());
}

/* 所有入口测试共用的“确实进入 Insert 了”证明：字符透传到宿主。 */
static void check_insert_passthrough(const char *tag) {
    uint8_t s[MAX_SEQ];
    int before = collect_seq(s, MAX_SEQ);
    type_key(KC_Z);
    int after = collect_seq(s, MAX_SEQ);
    printf("  %s insert-passthrough: z -> %s\n", tag,
           (after == before + 1 && s[before] == (uint8_t)KC_Z) ? "yes" : "no");
    CHECK(after == before + 1);
    CHECK(after > 0 && s[after - 1] == (uint8_t)KC_Z);
}

/* ==========================================================================
 * 1. `i` — 在光标处进入 Insert（原地：不发任何宿主键）。
 * ========================================================================== */
static void test_i(void) {
    int f0 = g_fail;
    uint8_t s[MAX_SEQ];

    reset();
    enter_normal();
    printf("  [i] enter-normal: mode=%d trace=%d\n", (int)kv_get_mode(), host_trace_len());
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    CHECK(host_trace_len() == 0);

    tap(KC_I);
    run_ms(100);
    int n = collect_seq(s, MAX_SEQ);
    print_seq("[i]", s, n);
    CHECK(kv_get_mode() == KV_MODE_INSERT); /* 进入 Insert */
    CHECK(n == 0);                          /* 原地：光标不动，不发宿主键 */
    check_insert_passthrough("[i]");
    verdict("i", f0);
}

/* ==========================================================================
 * 2. `I` — 行首（Home）后进入 Insert。
 * ========================================================================== */
static void test_shift_i(void) {
    int f0 = g_fail;
    uint8_t s[MAX_SEQ];

    reset();
    enter_normal();
    CHECK(kv_get_mode() == KV_MODE_NORMAL);

    tap(LSFT(KC_I)); /* 真实键盘的 Shift+I = 引擎 KV_C_I */
    run_ms(100);
    int n = collect_seq(s, MAX_SEQ);
    print_seq("[I]", s, n);
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(n == 1);
    CHECK(s[0] == (uint8_t)KC_HOME); /* 行首 */
    check_insert_passthrough("[I]");
    verdict("I", f0);
}

/* ==========================================================================
 * 3. `a` — 光标右侧（Right）后进入 Insert。
 * ========================================================================== */
static void test_a(void) {
    int f0 = g_fail;
    uint8_t s[MAX_SEQ];

    reset();
    enter_normal();
    CHECK(kv_get_mode() == KV_MODE_NORMAL);

    tap(KC_A);
    run_ms(100);
    int n = collect_seq(s, MAX_SEQ);
    print_seq("[a]", s, n);
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(n == 1);
    CHECK(s[0] == (uint8_t)KC_RGHT); /* 光标右侧 */
    check_insert_passthrough("[a]");
    verdict("a", f0);
}

/* ==========================================================================
 * 4. `A` — 行尾（End）后进入 Insert。
 * ========================================================================== */
static void test_shift_a(void) {
    int f0 = g_fail;
    uint8_t s[MAX_SEQ];

    reset();
    enter_normal();
    CHECK(kv_get_mode() == KV_MODE_NORMAL);

    tap(LSFT(KC_A));
    run_ms(100);
    int n = collect_seq(s, MAX_SEQ);
    print_seq("[A]", s, n);
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(n == 1);
    CHECK(s[0] == (uint8_t)KC_END); /* 行尾 */
    check_insert_passthrough("[A]");
    verdict("A", f0);
}

/* ==========================================================================
 * 5. `o` — 下方新起一行：End + Shift+Enter，再进入 Insert。
 * ========================================================================== */
static void test_o(void) {
    int f0 = g_fail;
    uint8_t s[MAX_SEQ];

    reset();
    enter_normal();
    CHECK(kv_get_mode() == KV_MODE_NORMAL);

    tap(KC_O);
    run_ms(150);
    int n = collect_seq(s, MAX_SEQ);
    print_seq("[o]", s, n);
    const kbd_report_t *ent = first_report_with_key((uint8_t)KC_ENT);
    printf("  [o] Enter report: mods=%02x keys=%s\n", ent ? ent->mods : 0,
           (ent && report_has_mod(ent, MOD_BIT_LSHIFT)) ? "Shift+Enter" : "bare/none");
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(n == 2);
    CHECK(s[0] == (uint8_t)KC_END);    /* 先到行尾 */
    CHECK(s[1] == (uint8_t)KC_ENT);    /* 再换行 */
    CHECK(ent != NULL);
    CHECK(ent && report_has_mod(ent, MOD_BIT_LSHIFT)); /* 换行统一 Shift+Enter */
    CHECK(ent && report_key_count(ent) == 1);          /* 且只有 Enter 一个键 */
    check_insert_passthrough("[o]");
    verdict("o", f0);
}

/* ==========================================================================
 * 6. `O` — 上方新起一行：Home + Shift+Enter + Up，再进入 Insert。
 * ========================================================================== */
static void test_shift_o(void) {
    int f0 = g_fail;
    uint8_t s[MAX_SEQ];

    reset();
    enter_normal();
    CHECK(kv_get_mode() == KV_MODE_NORMAL);

    tap(LSFT(KC_O));
    run_ms(200);
    int n = collect_seq(s, MAX_SEQ);
    print_seq("[O]", s, n);
    const kbd_report_t *ent = first_report_with_key((uint8_t)KC_ENT);
    printf("  [O] Enter report: mods=%02x keys=%s\n", ent ? ent->mods : 0,
           (ent && report_has_mod(ent, MOD_BIT_LSHIFT)) ? "Shift+Enter" : "bare/none");
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(n == 3);
    CHECK(s[0] == (uint8_t)KC_HOME); /* 先到行首 */
    CHECK(s[1] == (uint8_t)KC_ENT);  /* 上面开一行 */
    CHECK(s[2] == (uint8_t)KC_UP);   /* 回到新行 */
    CHECK(ent != NULL);
    CHECK(ent && report_has_mod(ent, MOD_BIT_LSHIFT)); /* 换行统一 Shift+Enter */
    CHECK(ent && report_key_count(ent) == 1);
    check_insert_passthrough("[O]");
    verdict("O", f0);
}

/* ==========================================================================
 * 7. Insert 下 Esc（非宽限）→ 立刻回 Normal，**不发送** Esc。
 *
 * 判据三重：
 *   a) kv_get_mode() == NORMAL（立即，不等 release）；
 *   b) 宿主报告里**没有** Esc（区别于 Normal 空闲 Esc 的真实 Esc / 宽限内 Esc）；
 *   c) 随后的 `h` 被当作 Normal 命令（宿主收到 Left），而不是 Insert 的字符 h。
 * ========================================================================== */
static void test_insert_esc_back_to_normal(void) {
    int f0 = g_fail;
    uint8_t s[MAX_SEQ];

    reset();
    enter_normal();
    CHECK(kv_get_mode() == KV_MODE_NORMAL);

    tap(KC_I); /* 由 i 进入 Insert：该路径不带宽限 */
    run_ms(100);
    CHECK(kv_get_mode() == KV_MODE_INSERT);

    type_key(KC_A); /* 插入一个真实字符 'a' */
    int a_after_type = trace_count_key((uint8_t)KC_A);
    printf("  [Esc] after typing 'a': a_presses=%d trace=%d\n", a_after_type,
           host_trace_len());
    CHECK(a_after_type == 1);

    /* 按 Esc：按下即应回 Normal，宿主不应收到 Esc。 */
    tap(KC_ESC);
    int esc_after_press = trace_count_key((uint8_t)KC_ESC);
    int mode_after_press = (int)kv_get_mode();
    run_ms(100);
    printf("  [Esc] press: mode=%d esc_reports=%d\n", mode_after_press, esc_after_press);
    CHECK(mode_after_press == KV_MODE_NORMAL);
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    CHECK(trace_count_key((uint8_t)KC_ESC) == 0); /* 不发送 Esc */
    CHECK(trace_count_key((uint8_t)KC_A) == 1);   /* 也不重发已键入字符 */

    /* c) 证明真的回到了 Normal：h 是移动（Left），不是 Insert 的字符 h。 */
    int left_before = trace_count_key((uint8_t)KC_LEFT);
    tap(KC_H);
    run_ms(100);
    int left_after = trace_count_key((uint8_t)KC_LEFT);
    printf("  [Esc] normal-h: Left %d->%d, h_reports=%d\n", left_before, left_after,
           trace_count_key((uint8_t)KC_H));
    CHECK(left_after == left_before + 1); /* Normal 的 h = Left */
    CHECK(trace_count_key((uint8_t)KC_H) == 0); /* 不是 Insert 的键入 h */

    int n = collect_seq(s, MAX_SEQ);
    print_seq("[Esc]", s, n);
    verdict("Esc", f0);
}

/* ==========================================================================
 * 8. 插入的文本被记录：`. ` 回放整段插入（readme §3/§4 的 `.` 语义）。
 *
 * `iAB<Esc>` 之后按 `.`：宿主应再收到一次 A、一次 B（顺序 A 前 B 后），
 * 且回放结束仍停在 Normal（readme §3：`.` 在 Visual 内非法；正常结束回 Normal）。
 * ========================================================================== */
static void test_insert_text_is_recorded_for_dot(void) {
    int f0 = g_fail;
    uint8_t s[MAX_SEQ];

    reset();
    enter_normal();
    CHECK(kv_get_mode() == KV_MODE_NORMAL);

    tap(KC_I);
    run_ms(100);
    CHECK(kv_get_mode() == KV_MODE_INSERT);

    type_key(KC_A); /* 插入文本 "AB" */
    type_key(KC_B);
    int a1 = trace_count_key((uint8_t)KC_A);
    int b1 = trace_count_key((uint8_t)KC_B);
    printf("  [.] after insert: a=%d b=%d mode=%d\n", a1, b1, (int)kv_get_mode());
    CHECK(a1 == 1);
    CHECK(b1 == 1);

    tap(KC_ESC); /* 离开插入：提交录制 */
    run_ms(200);
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    CHECK(trace_count_key((uint8_t)KC_ESC) == 0);

    int mark = host_trace_len(); /* `. ` 之前的位置（新报告必须全部在 mark 之后） */
    int a_before = trace_count_key((uint8_t)KC_A);
    int b_before = trace_count_key((uint8_t)KC_B);

    tap(KC_DOT); /* `.` 重复上一次修改 = 整段插入 */
    run_ms(400);

    int a_after = trace_count_key((uint8_t)KC_A);
    int b_after = trace_count_key((uint8_t)KC_B);
    int a2 = nth_key_index((uint8_t)KC_A, a_before + 1);
    int b2 = nth_key_index((uint8_t)KC_B, b_before + 1);
    printf("  [.] after dot: a=%d b=%d a_idx=%d b_idx=%d mark=%d mode=%d\n", a_after,
           b_after, a2, b2, mark, (int)kv_get_mode());

    CHECK(a_after == a_before + 1); /* 插入的 A 被回放一次 */
    CHECK(b_after == b_before + 1); /* 插入的 B 被回放一次 */
    CHECK(a2 >= mark);              /* 回放的 A 确实发生在 `.` 之后（mark 是下一条下标） */
    CHECK(b2 >= mark);
    CHECK(a2 >= 0 && b2 >= 0);
    CHECK(a2 < b2);                 /* 顺序保持 A → B */
    CHECK(kv_get_mode() == KV_MODE_NORMAL); /* `.` 结束回 Normal */

    int n = collect_seq(s, MAX_SEQ);
    print_seq("[.]", s, n);
    verdict("dot", f0);
}

int main(void) {
    printf("== test_func_insert_a (readme §4 插入) ==\n");
    test_i();
    test_shift_i();
    test_a();
    test_shift_a();
    test_o();
    test_shift_o();
    test_insert_esc_back_to_normal();
    test_insert_text_is_recorded_for_dot();

    printf("== test_func_insert_a: pass=%d fail=%d ==\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
