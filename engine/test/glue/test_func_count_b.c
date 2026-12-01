/* test_func_count_b.c — readme §5「计数」功能级测试（B 份）。
 *
 * 规则：只写测试，不改产品代码。
 * 功能权威：qmk-vim-fn/vim/readme.md §5（计数）。本文件按该节的**用户可见行为**
 * 断言，不按实现细节断言。
 *
 * 观察面
 * ------
 * 全部断言都落在 host_trace：宿主真正收到的键盘报告序列（host_frame.c 的单槽端点，
 * 1 ms 轮询，KEEP_LAST）。测试逐 ms 推进 vim_keymap_common_task()，绝不
 * kv_emit_flush_now()，因此一次「按键」如果被同帧吞掉就会少了报告，测试能看见。
 * 这样每条 count 命令都要求宿主确实收到 N 次按键报告，而不是只在引擎内部计数。
 *
 * 覆盖（任务 1-8；ID 与任务编号对应）
 * ------------------------------------
 *   1. `3j`        → 3 次 Down
 *   2. `2d3w`      → 前后计数相乘 = `d6w`（6 次 Ctrl+Shift+Right + 1 次 Ctrl+X）；
 *                    另测 `d3w`（后置计数本身生效，3 次）
 *   3. `10j`       → 10 次 Down（0 不是 Home）
 *   4. `99j`       → 99 次 Down（2 位上限内的最大计数，且无丢键）
 *   5. 计数中的 `0`：`20j` = 20 行；`0` 首位 = 行首命令；`105j` ≡ `10j`
 *   6. `3dd`       → 单次选区覆盖 3 行（Home×2 + Shift+Down×2 + Shift+End
 *                    + Shift+Right + Ctrl+X）；`dd` 为 n=1 的基线
 *   7. `G`/`gg` 丢计数：`3G` = 1 次 Ctrl+End，`3gg` = 1 次 Ctrl+Home；
 *                     `2dG`/`2dgg` 的选区也只做一次
 *   8. `C D Y X x s p P J u .` 的计数语义（见下方「文档冲突」）+ 命令执行后
 *                    计数被消费、不泄漏到下一条命令（后续 `j` 只走 1 行）
 *
 * 文档冲突声明（重要）
 * --------------------
 * ① 任务第 2 条写作「2d3w → 后按覆盖（执行 3w）」，但 readme §5 第 144 行与
 *    testcase.md §2 都明确写「操作符前后可各带计数，相乘：2d3w = d6w」。本文件
 *    以 readme 为准：断言 6 次，并额外断言单独的 `d3w` 为 3 次，覆盖「后置计数
 *    被使用」这一面。若实现只执行 3w，2.1 会红并打印实测次数。
 * ② 任务第 8 条写作 `C D Y X x s p P J u .`「丢弃计数」，但 readme §5 第 147-149
 *    行（2026-09 起的口径，design.md §4.2 2b 同）明确说这些单键编辑**接受计数**：
 *    `3x` 删 3 字符、`3p` 粘 3 次、`3J` 连 3 行、`3u` 撤销 3 次、`3D` 删到下面
 *    第 2 行行尾……只有 `G`/`gg`/`ZZ`/插入键/`v`/`V` 丢弃计数（第 145-146 行）。
 *    旧文档 vim/changes.md 的 1.1.0 条目与 docs/键盘迁移计划.md 第 111 行仍写这批
 *    键「丢弃」，属已被取代的旧口径。本文件按 readme 断言「接受计数」；同时把
 *    「丢弃」解释为**计数被命令消费后清零、不残留给下一条命令**（任务第 8 条唯一
 *    与 readme 兼容的读法），逐键验证命令后的 `j` 只走 1 行。
 *    8.1-8.11 若全绿 = 接受计数已实现；8.12 若绿 = 计数不泄漏。
 *
 * 编译（在 /tmp/gluework/qmk-vim-fn/engine）：
 *   cc -std=c11 -O2 -Iinclude -Isrc -DKV_HOST_FRAME_MODEL -DVIM_TAP_GAP_MS=15 \
 *      -DQMK_KEYBOARD_H='"qmk_stub.h"' -Itest/glue -I/tmp/gluework -o /tmp/t_cnt_b \
 *      src/*.c ../qmk/vim_glue.c ../qmk/vim_keymap_common.c test/glue/host_frame.c \
 *      test/glue/test_func_count_b.c
 */
#include <stdarg.h>
#include <stdbool.h>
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

/* ==========================================================================
 * 结果记录
 * ========================================================================== */
static int g_pass, g_fail;

#define REQ_MAX 8
static int g_req_pass[REQ_MAX + 1];
static int g_req_fail[REQ_MAX + 1];
static const char *const g_req_title[REQ_MAX + 1] = {
    "",
    "3j => 3 lines down",
    "2d3w => d6w (counts multiply)",
    "10j => 10 lines",
    "99j => 99 lines",
    "0 digit inside a count",
    "3dd => delete 3 lines",
    "G/gg discard the count",
    "C D Y X x s p P J u . (readme §5)",
};

static void verdict(int req, const char *id, bool ok, const char *fmt, ...) {
    char    ev[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(ev, sizeof ev, fmt, ap);
    va_end(ap);

    if (ok) {
        g_pass++;
        g_req_pass[req]++;
        printf("PASS %-4s %s\n", id, ev);
    } else {
        g_fail++;
        g_req_fail[req]++;
        printf("FAIL %-4s %s\n", id, ev);
    }
}

/* ==========================================================================
 * 驱动（与 test_host_frames.c 同一套：逐 ms 推进，宿主按自己的周期采样）
 * ========================================================================== */
static const vim_cfg_t g_cfg = {
    /* 0xFF = 旧式引擎状态机（不走层映射），与 test_glue.c 的取法一致。 */
    .normal_layer     = 0xFF,
    .visual_layer     = 0xFF,
    .mouse_layer      = 0xFF,
    .shift_layer      = 0xFF,
    .ctrl_layer       = 0xFF,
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

/* 推进虚拟时间：每 ms 先让宿主采样一次，再让固件跑一次 task。 */
static void run_ms(uint32_t ms) {
    for (uint32_t i = 0; i < ms; i++) {
        host_advance_1ms();
        vim_keymap_common_task(host_now_ms());
    }
}

/* 干净环境：引擎复位、宿主清空、进入 NORMAL。
 * 开 boot 是 INSERT；INSERT 的 Esc 被吞并进入 NORMAL（不会发给宿主）。 */
static void reset_normal(void) {
    layer_state         = 0;
    default_layer_state = 0;
    vim_keymap_common_init();
    host_reset(1, HOST_KEEP_LAST, HOST_WAIT_YIELD);
    tap(KC_ESC);
    run_ms(5);
}

/* 大写命令（C/D/Y/X/P/J）用键盘层折叠后的键码 S(KC_x) 驱动；物理 Shift 的折叠
 * 路径由 test_modifiers 覆盖，这里只关心命令本身的计数语义。 */
static void tap_shifted(uint16_t base) {
    uint16_t kc = (uint16_t)(base | KV_MOD_LSFT);
    press(kc);
    release(kc);
}

/* ==========================================================================
 * host_trace 查询
 * ========================================================================== */
static int report_has_key(const kbd_report_t *r, uint8_t key) {
    for (int i = 0; i < 6; i++)
        if (r->keys[i] == key) return 1;
    return 0;
}

/* 含 key 的报告数（按下沿那一条；松开报告不含 key）。 */
static int key_count(int from, uint8_t key) {
    int n = 0;
    for (int i = from; i < host_trace_len(); i++)
        if (report_has_key(host_trace(i), key)) n++;
    return n;
}

/* 含 key 且报告 mods 至少含 mask 的报告数。 */
static int key_mod_count(int from, uint8_t key, uint8_t mask) {
    int n = 0;
    for (int i = from; i < host_trace_len(); i++) {
        const kbd_report_t *r = host_trace(i);
        if (report_has_key(r, key) && (r->mods & mask) == mask) n++;
    }
    return n;
}

/* 含 key 且 mods 恰为 0（无修饰键）的报告数。 */
static int key_bare_count(int from, uint8_t key) {
    int n = 0;
    for (int i = from; i < host_trace_len(); i++) {
        const kbd_report_t *r = host_trace(i);
        if (report_has_key(r, key) && r->mods == 0) n++;
    }
    return n;
}

/* 「按下」报告数：任意 key slot 非空的报告（一次 tap 的主报告；松开报告不计数）。 */
static int press_report_count(int from) {
    int n = 0;
    for (int i = from; i < host_trace_len(); i++) {
        const kbd_report_t *r = host_trace(i);
        for (int j = 0; j < 6; j++) {
            if (r->keys[j]) {
                n++;
                break;
            }
        }
    }
    return n;
}

static const char *key_name(uint8_t key) {
    switch (key) {
        case KC_LEFT: return "Left";
        case KC_RGHT: return "Right";
        case KC_UP:   return "Up";
        case KC_DOWN: return "Down";
        case KC_HOME: return "Home";
        case KC_END:  return "End";
        case KC_ESC:  return "Esc";
        case KC_BSPC: return "Bspc";
        case KC_DEL:  return "Del";
        case KC_SPC:  return "Space";
        case KC_X:    return "X";
        case KC_C:    return "C";
        case KC_V:    return "V";
        case KC_Z:    return "Z";
        case KC_J:    return "J";
        case KV_U:    return "U";
        default:      return "?";
    }
}

/* ==========================================================================
 * 1. `3j` → 下移 3 行
 * ========================================================================== */
static void test_req1_3j(void) {
    reset_normal();
    int from = host_trace_len();

    tap(KC_3);
    tap(KC_J);
    run_ms(200);

    int down  = key_count(from, KC_DOWN);
    int bare  = key_bare_count(from, KC_DOWN);
    int up    = key_count(from, KC_UP);
    int left  = key_count(from, KC_LEFT);
    int right = key_count(from, KC_RGHT);
    int home  = key_count(from, KC_HOME);
    int end   = key_count(from, KC_END);

    verdict(1, "1.1", down == 3 && bare == 3 && up == 0 && left == 0 &&
                           right == 0 && home == 0 && end == 0,
            "3j => host Down reports=%d (bare=%d, want 3/3), noise Up/Left/Right/Home/End=%d/%d/%d/%d/%d",
            down, bare, up, left, right, home, end);
}

/* ==========================================================================
 * 2. `2d3w` → 计数相乘，执行 d6w（readme §5 第 144 行）
 *    2.2 单独验证后置计数：`d3w` → 3 个词
 * ========================================================================== */
static void test_req2_2d3w(void) {
    reset_normal();
    int from = host_trace_len();

    tap(KC_2);
    tap(KC_D);
    tap(KC_3);
    tap(KC_W);
    run_ms(400);

    int sel      = key_mod_count(from, KC_RGHT, MOD_BIT_LCTRL | MOD_BIT_LSHIFT);
    int sel_bare = key_bare_count(from, KC_RGHT);
    int cut      = key_mod_count(from, KC_X, MOD_BIT_LCTRL);
    int all_cut  = key_count(from, KC_X);

    /* 宿主按键序列必须恰好是 6 次 Ctrl+Shift+Right + 1 次 Ctrl+X。
     * 若实现把 2d3w 当成 3w（任务清单里的「后按覆盖」读法），sel 会是 3；
     * 若当成 23w，sel 会是 23。证据都会打印出来。 */
    verdict(2, "2.1", sel == 6 && sel_bare == 0 && cut == 1 && all_cut == 1,
            "2d3w => Ctrl+Shift+Right=%d (readme §5 multiply: 6; 'execute 3w' would be 3), bare Right=%d, Ctrl+X=%d/%d",
            sel, sel_bare, cut, all_cut);

    reset_normal();
    from = host_trace_len();
    tap(KC_D);
    tap(KC_3);
    tap(KC_W);
    run_ms(300);

    int sel3     = key_mod_count(from, KC_RGHT, MOD_BIT_LCTRL | MOD_BIT_LSHIFT);
    int cut3     = key_mod_count(from, KC_X, MOD_BIT_LCTRL);

    verdict(2, "2.2", sel3 == 3 && cut3 == 1,
            "d3w (postfix count alone) => Ctrl+Shift+Right=%d (want 3), Ctrl+X=%d (want 1)",
            sel3, cut3);
}

/* ==========================================================================
 * 3. `10j` → 10 行
 * ========================================================================== */
static void test_req3_10j(void) {
    reset_normal();
    int from = host_trace_len();

    tap(KC_1);
    tap(KC_0);
    tap(KC_J);
    run_ms(400);

    int down = key_count(from, KC_DOWN);
    int bare = key_bare_count(from, KC_DOWN);
    int home = key_count(from, KC_HOME);
    int end  = key_count(from, KC_END);

    verdict(3, "3.1", down == 10 && bare == 10 && home == 0 && end == 0,
            "10j => Down reports=%d (bare=%d, want 10/10), Home/End=%d/%d (0 must be a count digit, not line-head)",
            down, bare, home, end);
}

/* ==========================================================================
 * 4. `99j` → 99 行（2 位上限内的最大计数，且不能因队列溢出丢键）
 * ========================================================================== */
static void test_req4_99j(void) {
    reset_normal();
    int from = host_trace_len();

    tap(KC_9);
    tap(KC_9);
    tap(KC_J);
    run_ms(4000); /* 99 taps × ~17 ms */

    int down   = key_count(from, KC_DOWN);
    int bare   = key_bare_count(from, KC_DOWN);
    int presses = press_report_count(from);
    int span   = host_trace_len() - from;

    /* 每拍 = 1 条按下报告 + 1 条松开报告；span==198 同时证明没有按键被同帧吞掉。 */
    verdict(4, "4.1", down == 99 && bare == 99 && presses == 99 && span == 198,
            "99j => Down reports=%d (bare=%d, want 99/99), press reports=%d, trace span=%d (want 198 = no dropped tap), waited=%ums",
            down, bare, presses, span, (unsigned)host_waited_ms());
}

/* ==========================================================================
 * 5. `0` 在计数中作数字
 *    5.1 `20j`：第 2 位 0 续接计数 => 20 行
 *    5.2 `0` 单独按：是「行首」命令（Home），不是计数 0
 *    5.3 `105j`：0 续接 + 第 3 位起忽略 => 10 行（readme §5）
 * ========================================================================== */
static void test_req5_zero_in_count(void) {
    reset_normal();
    int from = host_trace_len();
    tap(KC_2);
    tap(KC_0);
    tap(KC_J);
    run_ms(400);

    int down20 = key_count(from, KC_DOWN);
    int home20 = key_count(from, KC_HOME);
    verdict(5, "5.1", down20 == 20 && home20 == 0,
            "20j => Down=%d (want 20), Home=%d (want 0: 0 continues the count)",
            down20, home20);

    reset_normal();
    from = host_trace_len();
    tap(KC_0);
    run_ms(100);

    int home0 = key_count(from, KC_HOME);
    int bare0 = key_bare_count(from, KC_HOME);
    int down0 = key_count(from, KC_DOWN);
    verdict(5, "5.2", home0 == 1 && bare0 == 1 && down0 == 0,
            "bare 0 => Home reports=%d (bare=%d, want 1/1), Down=%d (0 is line-head, not a count)",
            home0, bare0, down0);

    reset_normal();
    from = host_trace_len();
    tap(KC_1);
    tap(KC_0);
    tap(KC_5);
    tap(KC_J);
    /* 2500 ms：即使实现错误地把 105 当成有效计数，也要让 105 个 Down 全部
     * 走完，红证据才是「计数没有被截成 10」而不是「测试没等完」。 */
    run_ms(2500);

    int down105 = key_count(from, KC_DOWN);
    int home105 = key_count(from, KC_HOME);
    verdict(5, "5.3", down105 == 10 && home105 == 0,
            "105j => Down=%d (want 10: '0' continues, 3rd digit ignored), Home=%d",
            down105, home105);
}

/* ==========================================================================
 * 6. `3dd` = 删 3 行
 *    宿主半开选区：Home,Home → Shift+Down×(n−1) → Shift+End → Shift+Right
 *    （把行尾换行纳入）→ Ctrl+X。n=1 时没有 Shift+Down（基线）。
 * ========================================================================== */
static void test_req6_3dd(void) {
    reset_normal();
    int from = host_trace_len();

    tap(KC_3);
    tap(KC_D);
    tap(KC_D);
    run_ms(300);

    int home = key_count(from, KC_HOME);
    int down = key_mod_count(from, KC_DOWN, MOD_BIT_LSHIFT);
    int end  = key_mod_count(from, KC_END, MOD_BIT_LSHIFT);
    int rght = key_mod_count(from, KC_RGHT, MOD_BIT_LSHIFT);
    int cut  = key_mod_count(from, KC_X, MOD_BIT_LCTRL);
    int presses = press_report_count(from);

    verdict(6, "6.1", home == 2 && down == 2 && end == 1 && rght == 1 &&
                           cut == 1 && presses == 7,
            "3dd => Home=%d (2), Shift+Down=%d (n-1=2), Shift+End=%d (1), Shift+Right=%d (1), Ctrl+X=%d (1), press=%d (7)",
            home, down, end, rght, cut, presses);

    reset_normal();
    from = host_trace_len();
    tap(KC_D);
    tap(KC_D);
    run_ms(200);

    int home1 = key_count(from, KC_HOME);
    int down1 = key_mod_count(from, KC_DOWN, MOD_BIT_LSHIFT);
    int cut1  = key_mod_count(from, KC_X, MOD_BIT_LCTRL);
    verdict(6, "6.2", home1 == 2 && down1 == 0 && cut1 == 1,
            "dd (baseline n=1) => Home=%d, Shift+Down=%d (want 0), Ctrl+X=%d",
            home1, down1, cut1);
}

/* ==========================================================================
 * 7. `G`/`gg` 丢弃计数（readme §5：移动的例外，任何上下文）
 *    3G 只能有 1 条 Ctrl+End；3gg 只能有 1 条 Ctrl+Home。
 *    7.3/7.4 顺带固定 dG/dgg 的选区（这两个的计数在几何上不可观测，但输出必须
 *    与无计数一致：只有一次 Ctrl+Shift+End / Ctrl+Shift+Home）。
 * ========================================================================== */
static void test_req7_G_gg(void) {
    reset_normal();
    int from = host_trace_len();
    tap(KC_3);
    tap_shifted(KC_G);
    run_ms(300);

    int end   = key_count(from, KC_END);
    int cend  = key_mod_count(from, KC_END, MOD_BIT_LCTRL);
    int other = key_count(from, KC_DOWN) + key_count(from, KC_UP) +
                key_count(from, KC_HOME);
    verdict(7, "7.1", end == 1 && cend == 1 && other == 0 && press_report_count(from) == 1,
            "3G => Ctrl+End reports=%d (End=%d, want 1), other motions=%d, press=%d",
            cend, end, other, press_report_count(from));

    reset_normal();
    from = host_trace_len();
    tap(KC_3);
    tap(KC_G);
    tap(KC_G);
    run_ms(300);

    int home  = key_count(from, KC_HOME);
    int chome = key_mod_count(from, KC_HOME, MOD_BIT_LCTRL);
    verdict(7, "7.2", home == 1 && chome == 1 && press_report_count(from) == 1,
            "3gg => Ctrl+Home reports=%d (Home=%d, want 1), press=%d",
            chome, home, press_report_count(from));

    reset_normal();
    from = host_trace_len();
    tap(KC_2);
    tap(KC_D);
    tap_shifted(KC_G);
    run_ms(300);

    int h = key_count(from, KC_HOME);
    int e = key_mod_count(from, KC_END, MOD_BIT_LCTRL | MOD_BIT_LSHIFT);
    int x = key_mod_count(from, KC_X, MOD_BIT_LCTRL);
    verdict(7, "7.3", h == 1 && e == 1 && x == 1 && press_report_count(from) == 3,
            "2dG => Home=%d, Ctrl+Shift+End=%d (want 1), Ctrl+X=%d (count absorbed; selection done once)",
            h, e, x);

    reset_normal();
    from = host_trace_len();
    tap(KC_2);
    tap(KC_D);
    tap(KC_G);
    tap(KC_G);
    run_ms(300);

    int e2 = key_count(from, KC_END);
    int r2 = key_count(from, KC_RGHT);
    int h2 = key_mod_count(from, KC_HOME, MOD_BIT_LCTRL | MOD_BIT_LSHIFT);
    int x2 = key_mod_count(from, KC_X, MOD_BIT_LCTRL);
    verdict(7, "7.4", e2 == 1 && r2 == 1 && h2 == 1 && x2 == 1 &&
                           press_report_count(from) == 4,
            "2dgg => End=%d, Right=%d, Ctrl+Shift+Home=%d (want 1 each), Ctrl+X=%d",
            e2, r2, h2, x2);
}

/* ==========================================================================
 * 8. `C D Y X x s p P J u .`
 *    readme §5 第 147-149 行：这些单键编辑**接受计数**。每个 case 以 `3<key>` 驱动，
 *    断言宿主收到的几何序列恰好重复 3 次（C/D/Y 的语义是「作用到下面第 2 行行尾 /
 *    3 行」，故按 readme/testcase 的签名断言）。若某个键把计数丢掉，press 数或
 *    关键键数会退回 n=1 的值，verdict 会红并打印实测。
 * ========================================================================== */
typedef struct {
    uint8_t key;       /* 被计数的宿主键 */
    uint8_t mods_mask; /* 必须同时按住的修饰键；0 = 要求 mods 恰为 0 */
    int     want;      /* 期望报告数 */
} sig_t;

typedef struct {
    const char *id;
    const char *label;
    uint16_t    kc;      /* 命令键（大写用 S(KC_x) 键码） */
    bool        setup_x; /* `.` 前先做一次 x，才有可重复的修改 */
    int         want_press;
    sig_t       sig[7];
    int         nsig;
} single_case_t;

static const single_case_t k_single_cases[] = {
    /* C：3C = 选到下面第 2 行行尾（Shift+End, Shift+Down×2, Shift+End）+ Ctrl+X */
    { "8.1", "3C", KV_C_C, false, 5,
      { { KC_END, MOD_BIT_LSHIFT, 2 }, { KC_DOWN, MOD_BIT_LSHIFT, 2 },
        { KC_X, MOD_BIT_LCTRL, 1 } }, 3 },
    /* D：同 C，但不进 Insert */
    { "8.2", "3D", KV_C_D, false, 5,
      { { KC_END, MOD_BIT_LSHIFT, 2 }, { KC_DOWN, MOD_BIT_LSHIFT, 2 },
        { KC_X, MOD_BIT_LCTRL, 1 } }, 3 },
    /* Y ≡ 3yy：Home×2 + Shift+Down×(3-1) + Shift+End + Shift+Right +
     * Ctrl+C + Esc + Up×3 */
    { "8.3", "3Y", KV_C_Y, false, 11,
      { { KC_HOME, 0, 2 }, { KC_DOWN, MOD_BIT_LSHIFT, 2 },
        { KC_END, MOD_BIT_LSHIFT, 1 }, { KC_RGHT, MOD_BIT_LSHIFT, 1 },
        { KC_C, MOD_BIT_LCTRL, 1 }, { KC_ESC, 0, 1 },
        { KC_UP, 0, 3 } }, 7 },
    /* X：一次选中 3 个字符，Ctrl+C 写寄存器后 BSPC 删 */
    { "8.4", "3X", KV_C_X, false, 5,
      { { KC_LEFT, MOD_BIT_LSHIFT, 3 }, { KC_C, MOD_BIT_LCTRL, 1 },
        { KC_BSPC, 0, 1 } }, 3 },
    /* x：一次选中 3 个字符再 Ctrl+X（寄存器拿到全部 3 个） */
    { "8.5", "3x", KV_X, false, 4,
      { { KC_RGHT, MOD_BIT_LSHIFT, 3 }, { KC_X, MOD_BIT_LCTRL, 1 } }, 2 },
    /* s：同 3x，但进入 Insert */
    { "8.6", "3s", KV_S, false, 4,
      { { KC_RGHT, MOD_BIT_LSHIFT, 3 }, { KC_X, MOD_BIT_LCTRL, 1 } }, 2 },
    /* p：字符级寄存器，只定位一次 → 1 次 Right + Ctrl+V×3 */
    { "8.7", "3p", KV_P, false, 4,
      { { KC_RGHT, 0, 1 }, { KC_V, MOD_BIT_LCTRL, 3 } }, 2 },
    /* P：字符级无定位 → Ctrl+V×3 */
    { "8.8", "3P", KV_C_P, false, 3,
      { { KC_V, MOD_BIT_LCTRL, 3 } }, 1 },
    /* J：3J 连 3 行 = 连接 (N−1)=2 次，每次 End,Space,Delete,Left */
    { "8.9", "3J", KV_C_J, false, 8,
      { { KC_END, 0, 2 }, { KC_SPC, 0, 2 }, { KC_DEL, 0, 2 },
        { KC_LEFT, 0, 2 } }, 4 },
    /* u：3u = Ctrl+Z ×3 */
    { "8.10", "3u", KV_U, false, 3,
      { { KC_Z, MOD_BIT_LCTRL, 3 } }, 1 },
    /* .：先 x 建立「上一次修改」，3. = 重复 3 次 x（Shift+Right×3 + Ctrl+X） */
    { "8.11", "3.", KV_DOT, true, 4,
      { { KC_RGHT, MOD_BIT_LSHIFT, 3 }, { KC_X, MOD_BIT_LCTRL, 1 } }, 2 },
};

static void test_req8_single_key_counts(void) {
    printf("INFO 8.*  readme §5 lines 147-149: C D Y X x s p P J u . ACCEPT the count.\n");
    printf("INFO 8.*  The task list's 'discard' wording matches superseded docs; 8.12 tests\n");
    printf("INFO 8.*  the only compatible reading: the count is consumed and never leaks.\n");

    for (size_t i = 0; i < sizeof k_single_cases / sizeof k_single_cases[0]; i++) {
        const single_case_t *c = &k_single_cases[i];

        reset_normal();
        if (c->setup_x) { /* 建立 `.` 的目标：一次完整的 x（含排空发射队列） */
            tap(KV_X);
            run_ms(120);
        }
        int from = host_trace_len();

        tap(KC_3);
        tap(c->kc);
        run_ms(500);

        int  press = press_report_count(from);
        bool ok    = (press == c->want_press);
        char det[400];
        int  off = snprintf(det, sizeof det, "press=%d/%d", press, c->want_press);

        for (int j = 0; j < c->nsig; j++) {
            const sig_t *s = &c->sig[j];
            int got = s->mods_mask ? key_mod_count(from, s->key, s->mods_mask)
                                   : key_bare_count(from, s->key);
            if (got != s->want) ok = false;
            off += snprintf(det + off, sizeof det - (size_t)off, " %s%s=%d/%d",
                            s->mods_mask ? "+" : "", key_name(s->key), got, s->want);
        }

        verdict(8, c->id, ok, "%s => %s", c->label, det);
    }
}

/* 8.12 计数在命令执行后被消费：命令结束下一键 `j` 必须只走 1 行。这是任务清单
 * 「丢弃计数」在 readme 口径下唯一成立的读法（清零，不残留）。覆盖全部 11 键；
 * C/s 先 Esc 回 Normal 再探测。 */
typedef struct {
    const char *label;
    uint16_t    kc;
    bool        setup_x;
    bool        enters_insert;
} clear_case_t;

static void test_req8_count_consumed(void) {
    static const clear_case_t cases[] = {
        { "C", KV_C_C, false, true  },
        { "D", KV_C_D, false, false },
        { "Y", KV_C_Y, false, false },
        { "X", KV_C_X, false, false },
        { "x", KV_X,   false, false },
        { "s", KV_S,   false, true  },
        { "p", KV_P,   false, false },
        { "P", KV_C_P, false, false },
        { "J", KV_C_J, false, false },
        { "u", KV_U,   false, false },
        { ".", KV_DOT, true,  false },
    };

    char det[400];
    int  off = 0, bad = 0;

    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        const clear_case_t *c = &cases[i];

        reset_normal();
        if (c->setup_x) {
            tap(KV_X);
            run_ms(120);
        }
        tap(KC_3);
        tap(c->kc);
        run_ms(500);

        if (c->enters_insert) { /* 3C/3s 进入 Insert：Esc 回 Normal 再探测 */
            tap(KC_ESC);
            run_ms(20);
        }

        int from = host_trace_len();
        tap(KC_J);
        run_ms(150);

        int bare  = key_bare_count(from, KC_DOWN);
        int shift = key_mod_count(from, KC_DOWN, MOD_BIT_LSHIFT);
        if (bare != 1 || shift != 0) bad++;

        off += snprintf(det + off, sizeof det - (size_t)off, " %s=%d%s",
                        c->label, bare, (bare == 1 && shift == 0) ? "" : "(BAD)");
        if (off > (int)sizeof det - 16) break;
    }

    verdict(8, "8.12", bad == 0,
            "count consumed after command; probe j => bare Down per key:%s (want 1 each, no Shift+Down; bad=%d)",
            det, bad);
}

/* ==========================================================================
 * main
 * ========================================================================== */
int main(void) {
    printf("== functional count tests B (host_trace) ==\n");
    printf("-- req 1: 3j --\n");
    test_req1_3j();
    printf("-- req 2: 2d3w --\n");
    test_req2_2d3w();
    printf("-- req 3: 10j --\n");
    test_req3_10j();
    printf("-- req 4: 99j --\n");
    test_req4_99j();
    printf("-- req 5: 0 in count --\n");
    test_req5_zero_in_count();
    printf("-- req 6: 3dd --\n");
    test_req6_3dd();
    printf("-- req 7: G/gg discard count --\n");
    test_req7_G_gg();
    printf("-- req 8: C D Y X x s p P J u . --\n");
    test_req8_single_key_counts();
    test_req8_count_consumed();

    printf("\n== requirement rollup ==\n");
    for (int r = 1; r <= REQ_MAX; r++) {
        int total = g_req_pass[r] + g_req_fail[r];
        printf("REQ %d %-42s %s  (%d/%d assertions)\n", r, g_req_title[r],
               g_req_fail[r] == 0 ? "PASS" : "FAIL", g_req_pass[r], total);
    }
    printf("\nSUMMARY pass=%d fail=%d\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
