/* test_func_count_a.c — readme §5「计数」功能测试（host_trace 层）。
 *
 * 需求依据：vim/readme.md §5（计数）。任务书里有两处说法与 §5 **冲突**，本文件
 * 按 §5（功能要求）写断言，并把冲突与实测值一并打印出来，便于评审：
 *
 *   (1) 任务书第 2 条称 `2d3w` 是「后按覆盖 → 执行 3w」。readme §5 L144 明确
 *       「操作符前后可各带计数，**相乘**：2d3w = d6w（删除 6 个词）」，真实 Vim
 *       同样是 operator×motion = 6（引擎单测 test_main.c:1061「postfix count
 *       multiplies the prefix (2d3w = d6w)」也钉的是 6）。→ A2 断言 6，并同时
 *       打印「若按任务书 3w 会是多少」，让数据自己说话。
 *   (2) 任务书第 8 条称 `C D Y X x s p P J u .` **丢弃**计数。readme §5 L147-149
 *       恰好把这些键列为**接受**计数（3x / 3p / 3J / 3u / 3D …），引擎实现也如此
 *       （test_main.c:1174-1200）。→ A8 按 §5 断言「接受」，每条子用例都打印
 *       「任务书『丢弃』应为 1×」与本用例实测值。
 *
 * 断言只看 host_trace（宿主真正收到的报告），不看引擎内部队列 —— 验收标准是
 * 「键盘往 OS 发了什么」。
 *
 * 覆盖（任务书 8 条）：
 *   A1 `3j`   → 下移 3 行            = 3 × Down
 *   A2 `2d3w` → 6 个词（§5 相乘）    = 6 × Ctrl+Shift+Right + 1 × Ctrl+X   [冲突(1)]
 *   A3 `10j`  → 10 行                = 10 × Down
 *   A4 `99j`  → 99 行（上限）        = 99 × Down；123j ≡ 12j（第 3 位忽略）
 *   A5 `0` 在计数中 → 数字           = 10j 合法且 0 不是 Home；0j 才是 Home
 *   A6 `3dd`  → 删 3 行              = Shift+Down×2 + Shift+End + Shift+Right + 1×Ctrl+X
 *   A7 `G`/`gg` 丢弃计数             = 3G/3gg/2dG/2dgg 各只执行一次
 *   A8 `C D Y X x s p P J u .` 计数  = 逐键断言 §5 的「接受」语义            [冲突(2)]
 */
#include <stdio.h>
#include <string.h>

#include "qmk_stub.h"
#include "host_frame.h"
#include "emit.h" /* kv_emit_pending()：判断发射队列已排空 */
#include "qmk-vim-fn/engine/include/kv.h"
#include "qmk-vim-fn/qmk/vim_glue.h"
#include "qmk-vim-fn/qmk/vim_keymap_common.h"

/* qmk_stub.h 声明为 extern；每个可执行文件必须恰好一个 TU 定义它们。 */
layer_state_t layer_state         = 0;
layer_state_t default_layer_state = 0;

/* qmk_stub.h 没有 KC_U（只有部分字母别名）；U 的 HID usage 与 KV_U 相同（0x18）。 */
#ifndef KC_U
#    define KC_U KV_U
#endif

/* ==========================================================================
 * 结果统计 / 打印
 * ========================================================================== */
static int g_pass, g_fail;      /* 单条断言 */
static int g_case_failed;       /* 当前用例里失败的断言数 */
static int g_cases, g_cases_failed;
static const char *g_case_id    = "?";
static const char *g_case_title = "";

#define RESULT_MAX 24
typedef struct {
    const char *id;
    const char *title;
    int         ok;
} case_result_t;
static case_result_t g_results[RESULT_MAX];
static int           g_result_n;

static void case_begin(const char *id, const char *title) {
    g_case_id     = id;
    g_case_title  = title;
    g_case_failed = 0;
    printf("\n=== %s  %s ===\n", id, title);
}

static void case_end(void) {
    if (g_result_n < RESULT_MAX) {
        case_result_t *r = &g_results[g_result_n++];
        r->id            = g_case_id;
        r->title         = g_case_title;
        r->ok            = (g_case_failed == 0);
    }
    g_cases++;
    if (g_case_failed) {
        g_cases_failed++;
        printf("RESULT %s: FAIL (%d 条断言失败)\n", g_case_id, g_case_failed);
    } else {
        printf("RESULT %s: PASS\n", g_case_id);
    }
}

/* 子用例（A7 的 4 条命令 / A8 的 11 个键）：只在失败时把失败条数算进当前用例。 */
static int  g_sub_failed_at_begin;
static void sub_begin(const char *id) {
    g_sub_failed_at_begin = g_case_failed;
    printf("  -- %s\n", id);
}
static void sub_end(const char *id) {
    printf("  %s %s\n", (g_case_failed == g_sub_failed_at_begin) ? "SUB-PASS" : "SUB-FAIL", id);
}

static void expect_eq_(const char *file, int line, const char *what, long got, long want) {
    if (got == want) {
        g_pass++;
        printf("   PASS  %-52s got %ld\n", what, got);
    } else {
        g_fail++;
        g_case_failed++;
        printf("   FAIL  %s:%d  %-40s got %ld want %ld\n", file, line, what, got, want);
    }
}
#define EXPECT(what, got, want) expect_eq_(__FILE__, __LINE__, (what), (long)(got), (long)(want))

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (cond) {                                                          \
            g_pass++;                                                        \
        } else {                                                             \
            g_fail++;                                                        \
            g_case_failed++;                                                 \
            printf("   FAIL  %s:%d: %s\n", __FILE__, __LINE__, #cond);       \
        }                                                                    \
    } while (0)

/* ==========================================================================
 * 驱动（与 test_host_frames.c 相同的 host 模型）
 * ========================================================================== */
static const vim_cfg_t g_cfg = {
    .fn_layer            = 4,
    .normal_layer        = 0xFF, /* 0xFF = 不用键盘层，引擎自管模式（便于逐键观察） */
    .visual_layer        = 0xFF,
    .mouse_layer         = 0xFF,
    .shift_layer         = 0xFF,
    .ctrl_layer          = 0xFF,
    .trigger_kc          = TEST_TRIGGER_KC,
    .mod_win             = KC_RALT,
    .mod_mac             = KC_RGUI,
    .is_mac              = NULL,
    .link_ok             = NULL,
    .hold_ms             = 200,
    .shift_esc_enable    = true,
    .led_index           = 0,
    .insert_flash_color  = 0,
    .hook_pre            = NULL,
    .hook_post_myfn      = NULL,
    .myfn_declared       = NULL,
    .myfn                = NULL,
    .vim_set_enabled     = NULL,
    .shortcuts           = vim_default_shortcuts,
};

static bool press(uint16_t kc) {
    keyrecord_t r    = {0};
    r.event.pressed  = true;
    bool pass        = vim_pipeline_process(kc, &r, &g_cfg);
    if (pass) register_code(kc); /* 透传：QMK 自己会注册 */
    return pass;
}
static bool release(uint16_t kc) {
    keyrecord_t r    = {0};
    r.event.pressed  = false;
    bool pass        = vim_pipeline_process(kc, &r, &g_cfg);
    if (pass) unregister_code(kc);
    return pass;
}
static void tap(uint16_t kc) {
    press(kc);
    release(kc);
}

/* Shift+键（真实的 Shift+C / Shift+D / Shift+Y / Shift+X / Shift+J / Shift+P）。
 * 按住物理 Shift 让管线把 KV_MOD_LSFT 折进引擎键码，正是键盘上的走法。 */
static void tap_shifted(uint16_t kc) {
    press(KC_LSFT);
    tap(kc);
    release(KC_LSFT);
}

/* 逐毫秒推进虚拟时钟；emit 队列每键 1 次 km_task，按键间隔由 VIM_TAP_GAP_MS 决定。 */
static void run_ms(uint32_t ms) {
    for (uint32_t i = 0; i < ms; i++) {
        host_advance_1ms();
        vim_keymap_common_task(host_now_ms());
    }
}

static void reset(void) {
    layer_state         = 0;
    default_layer_state = 0;
    vim_keymap_common_init();
    host_reset(1, HOST_KEEP_LAST, HOST_WAIT_YIELD); /* poll=1ms：每次报告变化都能被采到 */
}

/* 从 Insert 进 Normal（开机无 Esc 宽限：Esc 被吞，宿主收不到）。 */
static void enter_normal(void) {
    tap(KC_ESC);
    run_ms(10);
}

/* 把发射队列排空，再等最后一个按键的 hold→release 落地。 */
static void drain(void) {
    uint32_t guard = 0;
    while (kv_emit_pending() > 0 && guard++ < 40000) run_ms(1);
    run_ms(VIM_TAP_GAP_MS + 4);
    if (kv_emit_pending() != 0) {
        g_fail++;
        g_case_failed++;
        printf("   FAIL  drain: 发射队列残留 %d 键\n", kv_emit_pending());
    }
}

/* ==========================================================================
 * host_trace 断言助手
 * ========================================================================== */
static int report_has_key(const kbd_report_t *r, uint8_t key) {
    for (int i = 0; i < 6; i++)
        if (r->keys[i] == key) return 1;
    return 0;
}

static int report_is_empty(const kbd_report_t *r) {
    if (r->mods) return 0;
    for (int i = 0; i < 6; i++)
        if (r->keys[i]) return 0;
    return 1;
}

/* 宿主收到的、含 key 的报告数（= 该键被 tap 了几次）。 */
static int count_key(uint8_t key) {
    int n = 0;
    for (int i = 0; i < host_trace_len(); i++)
        if (report_has_key(host_trace(i), key)) n++;
    return n;
}
/* 含 key 且 mods 里 **包含** mod（可多位或）。 */
static int count_key_with(uint8_t key, uint8_t mod) {
    int n = 0;
    for (int i = 0; i < host_trace_len(); i++) {
        const kbd_report_t *r = host_trace(i);
        if ((r->mods & mod) == mod && report_has_key(r, key)) n++;
    }
    return n;
}
/* 含 key 但 mods 里 **不含** mod。 */
static int count_key_without(uint8_t key, uint8_t mod) {
    int n = 0;
    for (int i = 0; i < host_trace_len(); i++) {
        const kbd_report_t *r = host_trace(i);
        if (!(r->mods & mod) && report_has_key(r, key)) n++;
    }
    return n;
}
/* 含 key 且 mods **恰好等于** mods。 */
static int count_key_exact(uint8_t key, uint8_t mods) {
    int n = 0;
    for (int i = 0; i < host_trace_len(); i++) {
        const kbd_report_t *r = host_trace(i);
        if (r->mods == mods && report_has_key(r, key)) n++;
    }
    return n;
}
/* 宿主收到的「带按键」报告总数（一次 tap = 1；mods-only 报告不计）。 */
static int count_key_reports(void) {
    int n = 0;
    for (int i = 0; i < host_trace_len(); i++) {
        const kbd_report_t *r = host_trace(i);
        for (int k = 0; k < 6; k++)
            if (r->keys[k]) {
                n++;
                break;
            }
    }
    return n;
}

static const char *kc_name(uint8_t kc) {
    static char ring[8][12];
    static int  ix;
    char       *buf = ring[ix++ & 7];
    switch (kc) {
        case KC_LEFT: return "Left";
        case KC_RGHT: return "Right";
        case KC_DOWN: return "Down";
        case KC_UP:   return "Up";
        case KC_HOME: return "Home";
        case KC_END:  return "End";
        case KC_X:    return "X";
        case KC_C:    return "C";
        case KC_V:    return "V";
        case KC_Z:    return "Z";
        case KC_BSPC: return "Bspc";
        case KC_DEL:  return "Del";
        case KC_SPC:  return "Space";
        case KC_ENT:  return "Enter";
        case KC_ESC:  return "Esc";
        case KC_TAB:  return "Tab";
        case KC_J:    return "J";
        case KC_LSFT: return "LShift";
        default: break;
    }
    snprintf(buf, sizeof(ring[0]), "0x%02X", kc);
    return buf;
}

static void mods_str(uint8_t m, char *out, size_t n) {
    out[0] = 0;
    if (m & MOD_BIT_LCTRL)  strncat(out, "C+", n - strlen(out) - 1);
    if (m & MOD_BIT_LSHIFT) strncat(out, "S+", n - strlen(out) - 1);
    if (m & MOD_BIT_LALT)   strncat(out, "A+", n - strlen(out) - 1);
    if (m & MOD_BIT_LGUI)   strncat(out, "G+", n - strlen(out) - 1);
    if (m & MOD_BIT_RCTRL)  strncat(out, "rC+", n - strlen(out) - 1);
    if (m & MOD_BIT_RSHIFT) strncat(out, "rS+", n - strlen(out) - 1);
}

/* 打印宿主真正收到的 (mods,key) 直方图 —— 每条用例的证据行。 */
static void hist_dump(void) {
    enum { PAIR_MAX = 24 };
    uint8_t pm[PAIR_MAX], pk[PAIR_MAX];
    int     pn = 0, truncated = 0;
    for (int i = 0; i < host_trace_len(); i++) {
        const kbd_report_t *r = host_trace(i);
        for (int k = 0; k < 6; k++) {
            uint8_t key = r->keys[k];
            if (!key) continue;
            int found = 0;
            for (int s = 0; s < pn; s++)
                if (pm[s] == r->mods && pk[s] == key) {
                    found = 1;
                    break;
                }
            if (found) continue;
            if (pn < PAIR_MAX) {
                pm[pn] = r->mods;
                pk[pn] = key;
                pn++;
            } else {
                truncated = 1;
            }
        }
    }
    printf("  trace: %d 报告 |", host_trace_len());
    for (int s = 0; s < pn; s++) {
        int n = 0;
        for (int j = 0; j < host_trace_len(); j++) {
            const kbd_report_t *q = host_trace(j);
            if (q->mods == pm[s] && report_has_key(q, pk[s])) n++;
        }
        char ms[20];
        mods_str(pm[s], ms, sizeof ms);
        printf(" %s%s×%d;", ms, kc_name(pk[s]), n);
    }
    if (truncated) printf(" …");
    printf("\n");
}

/* 收尾不变式：最后一份报告必须为空（不残留按键 / 修饰键）。 */
static void expect_clean_end(void) {
    int n = host_trace_len();
    EXPECT("host_trace 非空", n > 0, 1);
    if (n > 0) EXPECT("最后报告为空（无卡键/残留修饰）", report_is_empty(host_trace(n - 1)), 1);
}

/* ==========================================================================
 * A1: `3j` → 下移 3 行（3 次 Down）
 * ========================================================================== */
static void case_a1_3j(void) {
    case_begin("A1", "`3j` -> 下移 3 行");
    printf("  readme §5 L138/L143：计数作用于移动，3j = 3 次下移。\n");
    reset();
    enter_normal();

    tap(KC_3);
    tap(KC_J);
    drain();

    hist_dump();
    EXPECT("3j: Down 次数", count_key(KC_DOWN), 3);
    EXPECT("3j: 无其它方向键（Up）", count_key(KC_UP), 0);
    EXPECT("3j: 无 Home（3 不是行首命令）", count_key(KC_HOME), 0);
    EXPECT("3j: 带按键报告总数（3 次 tap）", count_key_reports(), 3);
    EXPECT("3j: 命令已结束（无残留 pending）", kv_pending(), false);
    expect_clean_end();
    case_end();
}

/* ==========================================================================
 * A2: `2d3w` → 相乘 = d6w（6 个词）
 *     任务书说「后按覆盖，执行 3w」—— 与 readme §5 L144 和真实 Vim 冲突；
 *     本次断言 readme / Vim 的 6，并把实测值和 3w 的期望值都打印出来。
 * ========================================================================== */
static void case_a2_2d3w(void) {
    case_begin("A2", "`2d3w` -> 6 个词（操作符计数 × 动作计数）");
    printf("  SPEC-CONFLICT：任务书称「后按覆盖 = 3w」；readme §5 L144 与真实 Vim 均为\n"
           "  「2d3w = d6w」= 6 个词。本用例按 readme 断言 6，并记录实测值。\n");
    reset();
    enter_normal();

    tap(KC_2);
    tap(KC_D);
    tap(KC_3);
    tap(KC_W);
    drain();

    hist_dump();
    int words = count_key_with(KC_RGHT, MOD_BIT_LCTRL | MOD_BIT_LSHIFT); /* 选词扩展 = Ctrl+Shift+Right */
    printf("  observed: %d 次词扩展；readme/真实 Vim 期望 6；任务书「3w」期望 3。\n", words);
    EXPECT("2d3w: Ctrl+Shift+Right 次数（6 词）", words, 6);
    EXPECT("2d3w: 无未按词扩展的 Right", count_key_without(KC_RGHT, MOD_BIT_LCTRL | MOD_BIT_LSHIFT), 0);
    EXPECT("2d3w: Ctrl+X 次数（一次宿主剪切）", count_key_with(KC_X, MOD_BIT_LCTRL), 1);
    EXPECT("2d3w: 带按键报告总数（6 扩展 + 1 剪切）", count_key_reports(), 7);
    EXPECT("2d3w: 命令已结束（无残留 op/count）", kv_pending(), false);
    expect_clean_end();
    case_end();
}

/* ==========================================================================
 * A3: `10j` → 10 行
 * ========================================================================== */
static void case_a3_10j(void) {
    case_begin("A3", "`10j` -> 10 行");
    reset();
    enter_normal();

    tap(KC_1);
    tap(KC_0);
    tap(KC_J);
    drain();

    hist_dump();
    EXPECT("10j: Down 次数", count_key(KC_DOWN), 10);
    EXPECT("10j: 无其它方向键（Up/Left/Right）",
           count_key(KC_UP) + count_key(KC_LEFT) + count_key(KC_RGHT), 0);
    EXPECT("10j: 命令已结束", kv_pending(), false);
    expect_clean_end();
    case_end();
}

/* ==========================================================================
 * A4: `99j` → 99 行（计数上限 ≤ 99，最多两位）
 *     §5 L150：第 3 位起忽略 → 123j ≡ 12j（不是钳到 99）。
 * ========================================================================== */
static void case_a4_99j(void) {
    case_begin("A4", "`99j` -> 99 行（上限）");
    printf("  readme §5 L150：计数最多 2 位（≤99），第 3 位起忽略（123w≡12w）。\n");

    reset();
    enter_normal();
    tap(KC_9);
    tap(KC_9);
    tap(KC_J);
    drain();
    hist_dump();
    EXPECT("99j: Down 次数（=99，不被截成更小）", count_key(KC_DOWN), 99);
    EXPECT("99j: 命令已结束", kv_pending(), false);
    expect_clean_end();

    /* 补充：第 3 位忽略 —— 123j 必须是 12j（12 次），不是 99、也不是 123 */
    reset();
    enter_normal();
    tap(KC_1);
    tap(KC_2);
    tap(KC_3);
    tap(KC_J);
    drain();
    hist_dump();
    EXPECT("123j: Down 次数（=12j，第 3 位忽略）", count_key(KC_DOWN), 12);
    expect_clean_end();
    case_end();
}

/* ==========================================================================
 * A5: `0` 在计数中 → 数字（`10j` 合法）；首位 0 才是「行首」
 * ========================================================================== */
static void case_a5_zero_in_count(void) {
    case_begin("A5", "`0` 在计数中 -> 数字（10j 合法）");
    printf("  readme §5 L151：首位不能是 0（0 是行首命令）；10w 合法。\n");

    reset();
    enter_normal();
    tap(KC_1);
    tap(KC_0);
    tap(KC_J);
    drain();
    hist_dump();
    EXPECT("10j: Down 次数（0 当数字 -> 10）", count_key(KC_DOWN), 10);
    EXPECT("10j: Home 次数（0 不是 Home 命令）", count_key(KC_HOME), 0);
    expect_clean_end();

    /* 反向对照：首位 0 = 行首命令，随后 j 只下移 1 行 */
    reset();
    enter_normal();
    tap(KC_0);
    tap(KC_J);
    drain();
    hist_dump();
    EXPECT("0j: Home 次数（首位 0 = 行首）", count_key(KC_HOME), 1);
    EXPECT("0j: Down 次数（j 不带计数）", count_key(KC_DOWN), 1);
    expect_clean_end();
    case_end();
}

/* ==========================================================================
 * A6: `3dd` → 删 3 行（行级一次宿主编辑）
 *     几何：Home,Home 锚到行首；Shift+Down×(n−1)=2 扩到第 3 行；
 *           Shift+End + Shift+Right 把行尾换行纳入半开选区；一次 Ctrl+X。
 * ========================================================================== */
static void case_a6_3dd(void) {
    case_begin("A6", "`3dd` -> 删 3 行");
    printf("  readme §5 L138/L147：计数作用于行操作（Ndd）；一次宿主编辑（单个 Ctrl+X）。\n");

    /* 基线 dd：n=1，不应有 Shift+Down */
    reset();
    enter_normal();
    tap(KC_D);
    tap(KC_D);
    drain();
    int dd_sdown = count_key_with(KC_DOWN, MOD_BIT_LSHIFT);
    int dd_cut   = count_key_with(KC_X, MOD_BIT_LCTRL);
    printf("  基线 dd: Shift+Down×%d, Ctrl+X×%d（1 行）\n", dd_sdown, dd_cut);
    EXPECT("dd: Shift+Down 次数（1 行）", dd_sdown, 0);
    EXPECT("dd: Ctrl+X 次数", dd_cut, 1);

    /* 3dd */
    reset();
    enter_normal();
    tap(KC_3);
    tap(KC_D);
    tap(KC_D);
    drain();
    hist_dump();
    int sdown = count_key_with(KC_DOWN, MOD_BIT_LSHIFT);
    printf("  3dd 几何: Shift+Down×%d = n−1 = 2 ⇒ 选区覆盖 3 行\n", sdown);
    EXPECT("3dd: Shift+Down 次数（n−1 = 2）", sdown, 2);
    EXPECT("3dd: Home 次数（从行首锚定）", count_key_exact(KC_HOME, 0), 2);
    EXPECT("3dd: Shift+End 次数（纳入行内容）", count_key_with(KC_END, MOD_BIT_LSHIFT), 1);
    EXPECT("3dd: Shift+Right 次数（纳入行尾换行）", count_key_with(KC_RGHT, MOD_BIT_LSHIFT), 1);
    EXPECT("3dd: Ctrl+X 次数（整条命令一次宿主编辑）", count_key_with(KC_X, MOD_BIT_LCTRL), 1);
    EXPECT("3dd: 带按键报告总数（2+2+1+1+1 = 7）", count_key_reports(), 7);
    EXPECT("3dd: 命令已结束", kv_pending(), false);
    expect_clean_end();
    case_end();
}

/* ==========================================================================
 * A7: `G`/`gg` 丢弃计数（§5 L145-146：移动的例外，任何上下文）
 * ========================================================================== */
static void case_a7_G_gg_discard(void) {
    case_begin("A7", "`G`/`gg` 丢弃计数（含 2dG / 2dgg 上下文）");
    printf("  readme §5 L145-146：3G≡G、2dG≡dG、2dgg≡dgg（计数被吸收但不生效）。\n");

    sub_begin("A7.1 3G -> 1 x Ctrl+End");
    reset();
    enter_normal();
    tap(KC_3);
    tap_shifted(KC_G);
    drain();
    hist_dump();
    EXPECT("3G: Ctrl+End 次数", count_key_with(KC_END, MOD_BIT_LCTRL), 1);
    EXPECT("3G: 带按键报告总数（只执行一次）", count_key_reports(), 1);
    EXPECT("3G: 无 Home（未变成 gg）", count_key(KC_HOME), 0);
    expect_clean_end();
    sub_end("3G");

    sub_begin("A7.2 3gg -> 1 x Ctrl+Home");
    reset();
    enter_normal();
    tap(KC_3);
    tap(KC_G);
    tap(KC_G);
    drain();
    hist_dump();
    EXPECT("3gg: Ctrl+Home 次数", count_key_with(KC_HOME, MOD_BIT_LCTRL), 1);
    EXPECT("3gg: 带按键报告总数（只执行一次）", count_key_reports(), 1);
    expect_clean_end();
    sub_end("3gg");

    sub_begin("A7.3 2dG -> dG（Home + Ctrl+Shift+End + Ctrl+X）");
    reset();
    enter_normal();
    tap(KC_2);
    tap(KC_D);
    tap_shifted(KC_G);
    drain();
    hist_dump();
    EXPECT("2dG: Home 次数", count_key_exact(KC_HOME, 0), 1);
    EXPECT("2dG: Ctrl+Shift+End 次数", count_key_with(KC_END, MOD_BIT_LCTRL | MOD_BIT_LSHIFT), 1);
    EXPECT("2dG: Ctrl+X 次数", count_key_with(KC_X, MOD_BIT_LCTRL), 1);
    EXPECT("2dG: 带按键报告总数（命令只执行一次）", count_key_reports(), 3);
    expect_clean_end();
    sub_end("2dG");

    sub_begin("A7.4 2dgg -> dgg（End + Right + Ctrl+Shift+Home + Ctrl+X）");
    reset();
    enter_normal();
    tap(KC_2);
    tap(KC_D);
    tap(KC_G);
    tap(KC_G);
    drain();
    hist_dump();
    EXPECT("2dgg: End 次数（裸 End）", count_key_exact(KC_END, 0), 1);
    EXPECT("2dgg: Right 次数（裸 Right）", count_key_exact(KC_RGHT, 0), 1);
    EXPECT("2dgg: Ctrl+Shift+Home 次数", count_key_with(KC_HOME, MOD_BIT_LCTRL | MOD_BIT_LSHIFT), 1);
    EXPECT("2dgg: Ctrl+X 次数", count_key_with(KC_X, MOD_BIT_LCTRL), 1);
    EXPECT("2dgg: 带按键报告总数（命令只执行一次）", count_key_reports(), 4);
    expect_clean_end();
    sub_end("2dgg");
    case_end();
}

/* ==========================================================================
 * A8: `C D Y X x s p P J u .` 的计数（readme §5 = 接受）
 *
 * 任务书第 8 条称这些键「丢弃计数」；readme §5 L147-149 把**同一批键**列为
 * 接受计数（3x 删 3 字符、3p 粘 3 次、3J 连 3 行、3u 撤 3 次、3D 删到第 2 行行尾…），
 * 引擎实现同样是接受（engine/test/test_main.c:1174-1200）。本用例按 readme 断言，
 * 每条子用例都打印「任务书『丢弃』应为 1×」的对照值。
 * ========================================================================== */
static void case_a8_single_key_counts(void) {
    case_begin("A8", "`C D Y X x s p P J u .` 的计数（readme §5：接受）");
    printf("  SPEC-CONFLICT：任务书称这批键「丢弃计数」；readme §5 L147-149 与实现均为\n"
           "  「接受计数」。每条子用例按 readme 断言，并打印「丢弃」假设下的期望值。\n");

    /* ---- A8.1 C：3C = 改到下面第 2 行行尾 ---- */
    sub_begin("A8.1 3C -> Shift+End, Shift+Down×2, Shift+End, Ctrl+X（readme: 3 行；任务书「丢弃」: 1 行）");
    reset();
    enter_normal();
    tap(KC_3);
    tap_shifted(KC_C);
    drain();
    hist_dump();
    EXPECT("3C: Shift+End 次数（首尾各一）", count_key_with(KC_END, MOD_BIT_LSHIFT), 2);
    EXPECT("3C: Shift+Down 次数（n−1 = 2）", count_key_with(KC_DOWN, MOD_BIT_LSHIFT), 2);
    EXPECT("3C: Ctrl+X 次数", count_key_with(KC_X, MOD_BIT_LCTRL), 1);
    EXPECT("3C: 进入 Insert", kv_get_mode() == KV_MODE_INSERT, 1);
    EXPECT("3C: 带按键报告总数（2+2+1 = 5；「丢弃」应为 2）", count_key_reports(), 5);
    expect_clean_end();
    sub_end("3C");

    /* ---- A8.2 D：3D = 删到下面第 2 行行尾 ---- */
    sub_begin("A8.2 3D -> Shift+End, Shift+Down×2, Shift+End, Ctrl+X（readme: 3 行；任务书「丢弃」: 1 行）");
    reset();
    enter_normal();
    tap(KC_3);
    tap_shifted(KC_D);
    drain();
    hist_dump();
    EXPECT("3D: Shift+End 次数", count_key_with(KC_END, MOD_BIT_LSHIFT), 2);
    EXPECT("3D: Shift+Down 次数", count_key_with(KC_DOWN, MOD_BIT_LSHIFT), 2);
    EXPECT("3D: Ctrl+X 次数", count_key_with(KC_X, MOD_BIT_LCTRL), 1);
    EXPECT("3D: 保持 Normal", kv_get_mode() == KV_MODE_NORMAL, 1);
    EXPECT("3D: 带按键报告总数（「丢弃」应为 2）", count_key_reports(), 5);
    expect_clean_end();
    sub_end("3D");

    /* ---- A8.3 Y：3Y ≡ 3yy（行级复制 3 行） ---- */
    sub_begin("A8.3 3Y -> 3yy（Home×2, Shift+Down×2, Shift+End, Shift+Right, Ctrl+C, Esc, Up×3）");
    reset();
    enter_normal();
    tap(KC_3);
    tap_shifted(KC_Y);
    drain();
    hist_dump();
    EXPECT("3Y: Home 次数（裸 Home）", count_key_exact(KC_HOME, 0), 2);
    EXPECT("3Y: Shift+Down 次数（n−1 = 2）", count_key_with(KC_DOWN, MOD_BIT_LSHIFT), 2);
    EXPECT("3Y: Shift+End 次数", count_key_with(KC_END, MOD_BIT_LSHIFT), 1);
    EXPECT("3Y: Shift+Right 次数（行级寄存器含换行）", count_key_with(KC_RGHT, MOD_BIT_LSHIFT), 1);
    EXPECT("3Y: Ctrl+C 次数（复制，不是剪切）", count_key_with(KC_C, MOD_BIT_LCTRL), 1);
    EXPECT("3Y: Esc 次数（取消宿主残留选区）", count_key_exact(KC_ESC, 0), 1);
    EXPECT("3Y: Up 回位次数（= n）", count_key_exact(KC_UP, 0), 3);
    EXPECT("3Y: 带按键报告总数（2+2+1+1+1+1+3 = 11；「丢弃」应为 7）", count_key_reports(), 11);
    expect_clean_end();
    sub_end("3Y");

    /* ---- A8.4 X：3X = 删光标前 3 字符 ---- */
    sub_begin("A8.4 3X -> Shift+Left×3, Ctrl+C, BSPC（readme: 3 字符；任务书「丢弃」: 1 字符）");
    reset();
    enter_normal();
    tap(KC_3);
    tap_shifted(KC_X);
    drain();
    hist_dump();
    EXPECT("3X: Shift+Left 次数", count_key_with(KC_LEFT, MOD_BIT_LSHIFT), 3);
    EXPECT("3X: 无裸 Left", count_key_without(KC_LEFT, MOD_BIT_LSHIFT), 0);
    EXPECT("3X: Ctrl+C 次数（先复制再删，避免空选区被当整行剪切）", count_key_with(KC_C, MOD_BIT_LCTRL), 1);
    EXPECT("3X: Backspace 次数", count_key(KC_BSPC), 1);
    EXPECT("3X: 带按键报告总数（「丢弃」应为 3）", count_key_reports(), 5);
    expect_clean_end();
    sub_end("3X");

    /* ---- A8.5 x：3x = 删 3 字符 ---- */
    sub_begin("A8.5 3x -> Shift+Right×3, Ctrl+X（readme: 3 字符；任务书「丢弃」: 1 字符）");
    reset();
    enter_normal();
    tap(KC_3);
    tap(KC_X);
    drain();
    hist_dump();
    EXPECT("3x: Shift+Right 次数", count_key_with(KC_RGHT, MOD_BIT_LSHIFT), 3);
    EXPECT("3x: Ctrl+X 次数（一次选中 3 字符再剪切）", count_key_with(KC_X, MOD_BIT_LCTRL), 1);
    EXPECT("3x: 带按键报告总数（4；「丢弃」应为 2）", count_key_reports(), 4);
    expect_clean_end();
    sub_end("3x");

    /* ---- A8.6 s：3s = 改 3 字符并进 Insert ---- */
    sub_begin("A8.6 3s -> Shift+Right×3, Ctrl+X, Insert（readme: 3 字符；任务书「丢弃」: 1 字符）");
    reset();
    enter_normal();
    tap(KC_3);
    tap(KC_S);
    drain();
    hist_dump();
    EXPECT("3s: Shift+Right 次数", count_key_with(KC_RGHT, MOD_BIT_LSHIFT), 3);
    EXPECT("3s: Ctrl+X 次数", count_key_with(KC_X, MOD_BIT_LCTRL), 1);
    EXPECT("3s: 进入 Insert", kv_get_mode() == KV_MODE_INSERT, 1);
    EXPECT("3s: 带按键报告总数（「丢弃」应为 2）", count_key_reports(), 4);
    expect_clean_end();
    sub_end("3s");

    /* ---- A8.7 p：3p = 粘 3 次，定位只做一次 ---- */
    sub_begin("A8.7 3p -> Right×1 + Ctrl+V×3（readme: 3 次；任务书「丢弃」: 1 次）");
    reset();
    enter_normal();
    tap(KC_X); /* 先写字符级寄存器（x 不计数） */
    drain();
    tap(KC_3);
    tap(KC_P);
    drain();
    hist_dump();
    EXPECT("3p: Ctrl+V 次数", count_key_with(KC_V, MOD_BIT_LCTRL), 3);
    EXPECT("3p: 字符级 p 的定位 Right 只做一次", count_key_exact(KC_RGHT, 0), 1);
    EXPECT("3p: 带按键报告总数（x 2 键 + 3p 4 键 = 6；「丢弃」应为 4）", count_key_reports(), 6);
    expect_clean_end();
    sub_end("3p");

    /* ---- A8.8 P：3P = 粘 3 次（无定位） ---- */
    sub_begin("A8.8 3P -> Ctrl+V×3（无定位；readme: 3 次；任务书「丢弃」: 1 次）");
    reset();
    enter_normal();
    tap(KC_X);
    drain();
    tap(KC_3);
    tap_shifted(KC_P);
    drain();
    hist_dump();
    EXPECT("3P: Ctrl+V 次数", count_key_with(KC_V, MOD_BIT_LCTRL), 3);
    EXPECT("3P: 无裸 Right 定位（P 直接粘）", count_key_exact(KC_RGHT, 0), 0);
    EXPECT("3P: 带按键报告总数（x 2 键 + 3P 3 键 = 5；「丢弃」应为 3）", count_key_reports(), 5);
    expect_clean_end();
    sub_end("3P");

    /* ---- A8.9 J：3J = 连 3 行 = 2 次连接 ---- */
    sub_begin("A8.9 3J -> 2 次连接（End, Space, Del, Left）×2（readme: 3 行；任务书「丢弃」: 2 行）");
    reset();
    enter_normal();
    tap(KC_3);
    tap_shifted(KC_J);
    drain();
    hist_dump();
    EXPECT("3J: Space 次数（每次连接一个空格）", count_key(KC_SPC), 2);
    EXPECT("3J: Del 次数", count_key(KC_DEL), 2);
    EXPECT("3J: End 次数", count_key(KC_END), 2);
    EXPECT("3J: 裸 Left 次数（光标留在空格上）", count_key_exact(KC_LEFT, 0), 2);
    EXPECT("3J: 带按键报告总数（8；「丢弃」应为 4）", count_key_reports(), 8);
    expect_clean_end();
    sub_end("3J");

    /* ---- A8.10 u：3u = 撤销 3 次 ---- */
    sub_begin("A8.10 3u -> Ctrl+Z×3（readme: 3 次；任务书「丢弃」: 1 次）");
    reset();
    enter_normal();
    tap(KC_3);
    tap(KC_U);
    drain();
    hist_dump();
    EXPECT("3u: Ctrl+Z 次数", count_key_with(KC_Z, MOD_BIT_LCTRL), 3);
    EXPECT("3u: 带按键报告总数（「丢弃」应为 1）", count_key_reports(), 3);
    expect_clean_end();
    sub_end("3u");

    /* ---- A8.11 .：x 后 3. = 再删 3 个字符（N. 把计数换成 N，重放一次 3x） ---- */
    sub_begin("A8.11 3. -> 重复上一次修改 3 次（x 后 => 3x：一次选中 3 字符再剪切）");
    reset();
    enter_normal();
    tap(KC_X); /* 上一次修改：删 1 字符 */
    drain();
    int x_sright = count_key_with(KC_RGHT, MOD_BIT_LSHIFT);
    int x_cut    = count_key_with(KC_X, MOD_BIT_LCTRL);
    printf("  x: Shift+Right×%d, Ctrl+X×%d\n", x_sright, x_cut);
    tap(KC_3);
    tap(KC_DOT);
    drain();
    hist_dump();
    EXPECT("x: Shift+Right 次数", x_sright, 1);
    EXPECT("x: Ctrl+X 次数", x_cut, 1);
    /* `3.` ≡ 3x（engine design §4.14 / P2-2 D27）：再选中 3 个字符、一次剪切。
     * 缓冲效果 = 再删 3 字符；寄存器是 3 字符（若按三次裸 x 重放，则 Ctrl+X 会是 4、
     * Shift+Right 只有 2 —— 那才是「丢弃计数」的样子）。 */
    EXPECT("3.: 总 Shift+Right 次数（1 + 3；「丢弃」应为 2）", count_key_with(KC_RGHT, MOD_BIT_LSHIFT), 4);
    EXPECT("3.: 总 Ctrl+X 次数（x 1 + 3x 1）", count_key_with(KC_X, MOD_BIT_LCTRL), 2);
    EXPECT("3.: 带按键报告总数（x 2 + 3x 4 = 6；「丢弃」应为 4）", count_key_reports(), 6);
    expect_clean_end();
    sub_end("3.");

    case_end();
}

/* ==========================================================================
 * main
 * ========================================================================== */
int main(void) {
    printf("== test_func_count_a — readme §5 计数（host_trace 层）==\n");
    printf("host poll=1ms, VIM_TAP_GAP_MS=%d, endpoint=HOST_KEEP_LAST\n", VIM_TAP_GAP_MS);

    case_a1_3j();
    case_a2_2d3w();
    case_a3_10j();
    case_a4_99j();
    case_a5_zero_in_count();
    case_a6_3dd();
    case_a7_G_gg_discard();
    case_a8_single_key_counts();

    printf("\n================ SUMMARY ================\n");
    for (int i = 0; i < g_result_n; i++)
        printf("  %-4s %-6s %s\n", g_results[i].id, g_results[i].ok ? "PASS" : "FAIL",
               g_results[i].title);
    printf("  cases: %d total, %d PASS, %d FAIL; checks: %d pass, %d fail\n", g_cases,
           g_cases - g_cases_failed, g_cases_failed, g_pass, g_fail);
    printf("  记录的两处规格冲突：\n"
           "   - A2  2d3w：readme §5 / 真实 Vim = 6 词（相乘），任务书称 3w（后按覆盖）-> 按 readme 断言 6\n"
           "   - A8  C D Y X x s p P J u .：readme §5 = 接受计数，任务书称丢弃 -> 按 readme 断言接受\n");
    printf("== %s ==\n", g_fail ? "FAIL" : "ALL PASS");
    return g_fail ? 1 : 0;
}
