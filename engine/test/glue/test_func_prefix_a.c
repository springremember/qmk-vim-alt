/* test_func_prefix_a.c — 功能测试 A：readme §6「前缀键」（g / Z / z / 非法前缀）。
 *
 * 功能依据（权威 = 仓库文档，**不是**实现）：
 *   - vim/readme.md §6 前缀键：`g`+`g` = gg（文档首）；`Z`+`Z` = ZZ（保存）；
 *     "g/Z 只有唯一后续键；按到其它键则清空前缀并把该键当新命令重新识别
 *      （非 vim 键则原样透传）"。
 *   - vim/testcase.md §5：gg → Ctrl+Home；ZZ → Ctrl+S；
 *     `g x` → 清空 g、执行 x（删字符）；`g F5` → 清空 g、原样发 F5；`Z x` → 清空 Z、执行 x。
 *   - vim/design.md §4.8 emit 表：`G`/`gg` = Ctrl+End / Ctrl+Home；`ZZ` = Ctrl+S。
 *
 * 键码约定（kv_kc.h）：`g` 是小写 KV_G；vim 的 `Z` 是 **Shift+z**，keymap 按
 * KV_C_Z = LSFT(KC_Z) 喂给引擎（"shifted command keycodes (what the keymap
 * feeds the engine)"）。同理本文件 T2/T2b/T4b/T4d/T4e/T4f 的前缀用 Z_PFX，
 * 小写 z（KV_Z）只在 T3 出现 —— 它不是前缀（§6 只列 g/Z）。
 *
 * 规格差异（**已记录，不隐藏**）：任务书把 ZZ 写成「保存退出（Esc, :wq）」，
 * 但仓库三处规格（readme §6 "ZZ（保存）"、testcase §5 "ZZ → Ctrl+S"、
 * design §4.8 "`ZZ` | Ctrl+S"）一致为 **Ctrl+S**，且本文件还要断言它**不会**
 * 发 Esc/`:`/w/q/Enter。若要用任务书字面期望跑红，编译时加
 * `-DTEST_BRIEF_ESC_WQ`（该变体应 RED —— 那是任务书与产品规格冲突的证据，
 * 不是产品缺陷）。默认构建按仓库规格断言，应全绿。
 *
 * 模型：host_frame.c 的单槽端点 + 虚拟毫秒时钟；断言 host_trace（宿主实际收到的
 * 报告序列），从不使用 kv_emit_flush_now()，也不做阻塞等待。
 *
 * 覆盖：
 *   T1  g 前缀：g → pending 且不发键；gg → 恰好一次 Ctrl+Home
 *   T1b 3gg ≡ gg（§5：gg 丢弃计数）
 *   T2  Z 前缀：Z → pending 且不发键；ZZ → 恰好一次 Ctrl+S（= 保存）
 *   T2b 3ZZ ≡ ZZ（§5）
 *   T3  z 前缀：§6 只列 g/Z ⇒ z 不是前缀。zt/zz 逐键透传；
 *       zb 的 b 是 Normal 独立 motion（Ctrl+Left）—— 记录"zb 不是整体透传"
 *   T4  非法前缀组合 → 清 pending + 回退：
 *       g F6 / Z F6（非 vim 键原样透传，且随后 gg 仍正常）
 *       g x / Z x（vim 键当新命令重新识别，testcase §5）
 *       g Z Z / Z g g（链式前缀重新识别）
 *       g Esc（只取消 pending，不发任何键，模式不变）
 *
 * 只写测试，不改产品代码。
 *
 * 本次实测（2026-12-01，按任务书给定命令编译）：
 *   默认构建               pass=110 fail=0
 *   -DTEST_BRIEF_ESC_WQ    pass=105 fail=5  （仅 T2 的 5 条 Esc/:wq 断言；
 *                           即"任务书字面 ≠ 仓库规格"，不是产品缺陷）
 *   变异体负向对照（/tmp 临时副本，改 kv_emit_save 去掉 Ctrl+S、
 *   改 M_GG 发 Ctrl+End）：pass=92 fail=18 —— 断言确实能变红。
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

/* Same keyboard cfg as test_host_frames.c.  The mode layers are 0xFF (engine
 * state machine; no QMK layer mapping), so the code under test is the engine
 * parser + the glue emitter, nothing else. */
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

/* ---- driving ---- */
static bool press(uint16_t kc) {
    keyrecord_t r;
    memset(&r, 0, sizeof(r));
    r.event.pressed = true;
    bool through = vim_pipeline_process(kc, &r, &g_cfg);
    if (through) register_code(kc); /* QMK processes the passthrough key */
    return through;
}
static bool release(uint16_t kc) {
    keyrecord_t r;
    memset(&r, 0, sizeof(r));
    r.event.pressed = false;
    bool through = vim_pipeline_process(kc, &r, &g_cfg);
    if (through) unregister_code(kc);
    return through;
}

/* One virtual millisecond: host samples (possibly), then the firmware task. */
static void host_tick(uint32_t ms) {
    for (uint32_t i = 0; i < ms; i++) {
        host_advance_1ms();
        vim_keymap_common_task(host_now_ms());
    }
}

/* One physical key tap with >= 1 host poll between the edges, so a
 * pass-through key shows up as a separate down report and up report. */
static void key_tap(uint16_t kc) {
    press(kc);
    host_tick(2);
    release(kc);
    host_tick(2);
}

/* vim 的 `Z` 是 Shift+z：keymap 按 KV_C_Z = LSFT(KC_Z) 喂给引擎
 * （kv_kc.h "shifted command keycodes (what the keymap feeds the engine)"）。
 * 小写 `z`（KV_Z）不是前缀，按普通键透传 —— T3 专门验证这一点。 */
#define Z_PFX LSFT(KC_Z)

static void reset_host(void) {
    layer_state         = 0;
    default_layer_state = 0;
    vim_keymap_common_init();
    host_reset(1, HOST_KEEP_LAST, HOST_WAIT_YIELD); /* 1 ms poll = strictest */
}

/* 开机 INSERT、无 Esc 宽限：Esc 被吞并切到 NORMAL（宿主收不到任何键）。 */
static void enter_normal(void) {
    key_tap(KC_ESC);
    host_tick(20);
}

/* ---- host_trace assertions ---- */
static int report_has_key(const kbd_report_t *r, uint16_t kc) {
    uint8_t k = (uint8_t)(kc & 0xFF);
    for (int i = 0; i < 6; i++)
        if (r->keys[i] == k) return 1;
    return 0;
}

static int report_is_empty(const kbd_report_t *r) {
    if (r->mods) return 0;
    for (int i = 0; i < 6; i++)
        if (r->keys[i]) return 0;
    return 1;
}

/* Number of key-down transitions for `kc` in the trace window [from, len). */
static int key_downs(int from, uint16_t kc) {
    int n = 0, prev = 0;
    for (int i = from; i < host_trace_len(); i++) {
        int now = report_has_key(host_trace(i), kc);
        if (now && !prev) n++;
        prev = now;
    }
    return n;
}

/* Key-down transitions whose report also carries `mod`. */
static int key_downs_with_mod(int from, uint16_t kc, uint8_t mod) {
    int n = 0, prev = 0;
    for (int i = from; i < host_trace_len(); i++) {
        const kbd_report_t *r = host_trace(i);
        int now = report_has_key(r, kc);
        if (now && !prev && (r->mods & mod)) n++;
        prev = now;
    }
    return n;
}

/* Any report in the window carrying one of `mask` modifier bits? */
static int window_has_mod(int from, uint8_t mask) {
    for (int i = from; i < host_trace_len(); i++)
        if (host_trace(i)->mods & mask) return 1;
    return 0;
}

static int window_ends_empty(int from) {
    if (host_trace_len() <= from) return 0;
    return report_is_empty(host_trace(host_trace_len() - 1));
}

/* 证据：把一段窗口内宿主实际收到的报告打出来（m=修饰位，k=键码）。 */
static void dump_window(const char *tag, int from) {
    printf("    %s: new_reports=%d", tag, host_trace_len() - from);
    for (int i = from; i < host_trace_len() && i < from + 16; i++) {
        const kbd_report_t *r = host_trace(i);
        int any = 0;
        printf(" | m=%02X k=[", r->mods);
        for (int j = 0; j < 6; j++) {
            if (r->keys[j]) {
                printf("%02X ", r->keys[j]);
                any = 1;
            }
        }
        if (!any) printf("-");
        printf("]");
    }
    printf("\n");
}

/* ==========================================================================
 * T1 — `g` 前缀：g → 待续；gg → Ctrl+Home（readme §6 / testcase §5）。
 * ========================================================================== */
static void test_g_prefix_gg(void) {
    reset_host();
    enter_normal();
    CHECK(host_trace_len() == 0); /* Esc 只切换模式，不发给宿主 */

    int base = host_trace_len();

    /* 第 1 击 g：被引擎消费，只把前缀挂起，不产生宿主键。 */
    bool through = press(KC_G);
    host_tick(3);
    release(KC_G);
    host_tick(3);
    CHECK(through == false);         /* 引擎消费，不交 QMK 处理 */
    CHECK(kv_pending() == true);     /* g 前缀待续 */
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    CHECK(host_trace_len() == base); /* 前缀本身不发键 */
    printf("  T1 g alone: pending=%d, new_reports=%d\n",
           (int)kv_pending(), host_trace_len() - base);

    /* 第 2 击 g：gg → Ctrl+Home。 */
    press(KC_G);
    host_tick(3);
    release(KC_G);
    host_tick(80);

    dump_window("T1 gg", base);
    CHECK(key_downs(base, KC_HOME) == 1);                          /* Home 恰好一次 */
    CHECK(key_downs_with_mod(base, KC_HOME, MOD_BIT_LCTRL) == 1);  /* 且带 Ctrl */
    CHECK(key_downs(base, KC_G) == 0);                             /* 两个 g 都不泄漏 */
    CHECK(key_downs(base, KC_END) == 0);                           /* 没有 G 的动作 */
    CHECK(kv_pending() == false);                                  /* 前缀已消费 */
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    CHECK(window_ends_empty(base));                                /* 没有卡键/卡修饰 */
    CHECK(host_waited_ms() == 0);                                  /* 非阻塞（D29） */
}

/* ==========================================================================
 * T1b — `3gg` ≡ `gg`：gg 丢弃计数（readme §5），只发一次 Ctrl+Home。
 * ========================================================================== */
static void test_g_prefix_count_dropped(void) {
    reset_host();
    enter_normal();
    int base = host_trace_len();

    press(KC_3);
    host_tick(3);
    release(KC_3);
    host_tick(3);
    CHECK(kv_pending() == true);     /* 计数待续 */
    CHECK(host_trace_len() == base); /* 计数不发键 */

    key_tap(KC_G);
    key_tap(KC_G);
    host_tick(80);

    dump_window("T1b 3gg", base);
    CHECK(key_downs(base, KC_HOME) == 1);                         /* 计数被丢弃：不是 3 次 */
    CHECK(key_downs_with_mod(base, KC_HOME, MOD_BIT_LCTRL) == 1);
    CHECK(kv_pending() == false);
    CHECK(window_ends_empty(base));
}

/* ==========================================================================
 * T2 — `Z` 前缀：Z → 待续；ZZ → 保存（readme §6）。
 * 仓库规格：Ctrl+S（testcase §5 / design §4.8）。任务书字面 Esc,:wq 见下。
 * ========================================================================== */
static void test_Z_prefix_save(void) {
    reset_host();
    enter_normal();
    int base = host_trace_len();

    bool through = press(Z_PFX);
    host_tick(3);
    release(Z_PFX);
    host_tick(3);
    CHECK(through == false);         /* 引擎消费 */
    CHECK(kv_pending() == true);     /* Z 前缀待续 */
    CHECK(host_trace_len() == base); /* 前缀本身不发键 */
    printf("  T2 Z alone: pending=%d, new_reports=%d\n",
           (int)kv_pending(), host_trace_len() - base);

    press(Z_PFX);
    host_tick(3);
    release(Z_PFX);
    host_tick(80);

    dump_window("T2 ZZ", base);
    CHECK(key_downs(base, KC_S) == 1);                            /* 保存键恰好一次 */
    CHECK(key_downs_with_mod(base, KC_S, MOD_BIT_LCTRL) == 1);     /* 是 Ctrl+S */
    CHECK(key_downs(base, KC_Z) == 0);                             /* Z 不泄漏 */
    CHECK(kv_pending() == false);
    CHECK(window_ends_empty(base));

    /* 记录任务书与仓库规格的差异：实测不会发 Esc / : / w / q / Enter。 */
    int esc   = key_downs(base, KC_ESC);
    int colon = key_downs(base, KC_SCLN);
    int w     = key_downs(base, KC_W);
    int q     = key_downs(base, KV_Q);
    int ent   = key_downs(base, KC_ENT);
    printf("  T2 spec-vs-brief: Esc=%d ':'(SCLN)=%d w=%d q=%d Enter=%d "
           "(任务书期望 Esc,:wq；仓库 readme §6/testcase §5/design §4.8 = Ctrl+S)\n",
           esc, colon, w, q, ent);
#ifdef TEST_BRIEF_ESC_WQ
    /* 任务书字面期望：ZZ = 保存退出（Esc, :wq）。当前实现只发 Ctrl+S
     * ⇒ 本变体必然 RED，作为"任务书 ≠ 产品规格"的证据。 */
    CHECK(esc == 1);
    CHECK(colon == 1);
    CHECK(w == 1);
    CHECK(q == 1);
    CHECK(ent == 1);
#else
    /* 仓库规格：只发 Ctrl+S，不得混入 Esc/:wq 的任何键。 */
    CHECK(esc == 0);
    CHECK(colon == 0);
    CHECK(w == 0);
    CHECK(q == 0);
    CHECK(ent == 0);
#endif
}

/* ==========================================================================
 * T2b — `3ZZ` ≡ `ZZ`：ZZ 丢弃计数（readme §5），只发一次 Ctrl+S。
 * ========================================================================== */
static void test_Z_prefix_count_dropped(void) {
    reset_host();
    enter_normal();
    int base = host_trace_len();

    press(KC_3);
    host_tick(3);
    release(KC_3);
    host_tick(3);
    CHECK(kv_pending() == true);

    key_tap(Z_PFX);
    key_tap(Z_PFX);
    host_tick(80);

    dump_window("T2b 3ZZ", base);
    CHECK(key_downs(base, KC_S) == 1);
    CHECK(key_downs_with_mod(base, KC_S, MOD_BIT_LCTRL) == 1);
    CHECK(kv_pending() == false);
    CHECK(window_ends_empty(base));
}

/* ==========================================================================
 * T3 — `z` 前缀：§6 只列 g / Z ⇒ z 未实现为前缀，按普通键处理。
 *   zt：z、t 都透传（t 不是 vim 键）
 *   zz：两个 z 都透传
 *   zb：z 透传，但 b 是 Normal 的独立 motion ⇒ Ctrl+Left。
 *       （若要求"zb 整体透传"，此条不满足；按 §6 "z 未列为前缀" 记录。）
 * ========================================================================== */
static void test_z_prefix_unsupported(void) {
    /* --- zt --- */
    reset_host();
    enter_normal();
    int base = host_trace_len();

    bool z_through = press(KC_Z);
    host_tick(3);
    CHECK(z_through == true);        /* 不是前缀：交 QMK 原样处理 */
    CHECK(kv_pending() == false);    /* 没有挂起任何东西 */
    release(KC_Z);
    host_tick(3);

    bool t_through = press(KC_T);
    host_tick(3);
    release(KC_T);
    host_tick(10);
    CHECK(t_through == true);

    dump_window("T3 zt", base);
    CHECK(key_downs(base, KC_Z) == 1);
    CHECK(key_downs(base, KC_T) == 1);
    CHECK(key_downs(base, KC_HOME) == 0);   /* 没有 zt 的滚动/文首动作 */
    CHECK(window_has_mod(base, MOD_MASK_CTRL | MOD_MASK_SHIFT) == 0);
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    CHECK(window_ends_empty(base));

    /* --- zz --- */
    reset_host();
    enter_normal();
    base = host_trace_len();
    key_tap(KC_Z);
    key_tap(KC_Z);
    host_tick(10);
    dump_window("T3 zz", base);
    CHECK(key_downs(base, KC_Z) == 2);      /* 两击都透传 */
    CHECK(key_downs(base, KC_HOME) == 0);
    CHECK(window_has_mod(base, MOD_MASK_CTRL | MOD_MASK_SHIFT) == 0);
    CHECK(kv_pending() == false);

    /* --- zb --- */
    reset_host();
    enter_normal();
    base = host_trace_len();
    key_tap(KC_Z);
    CHECK(kv_pending() == false);           /* 第一击 z 不挂前缀 */
    CHECK(key_downs(base, KC_Z) == 1);      /* z 已透传 */
    key_tap(KC_B);                          /* b 是 Normal motion → Ctrl+Left */
    host_tick(80);
    dump_window("T3 zb", base);
    CHECK(key_downs(base, KC_LEFT) == 1);
    CHECK(key_downs_with_mod(base, KC_LEFT, MOD_BIT_LCTRL) == 1);
    CHECK(key_downs(base, KC_B) == 0);      /* b 被引擎消费，不透传 */
    CHECK(kv_pending() == false);
    CHECK(window_ends_empty(base));
    printf("  T3 NOTE: z 未列为前缀（§6）；故 `zb` 不是整体透传 ——\n"
           "           z 透传、b 按 Normal motion 发 Ctrl+Left（b 是 vim 键）。\n");
}

/* ==========================================================================
 * T4a — 非法前缀（非 vim 键）：`g F6` → 清 g、F6 原样透传；随后 gg 仍正常。
 *       testcase §5："g 后非 g（非 vim 键）→ 清空 g，原样发 F5"。
 * ========================================================================== */
static void test_invalid_g_f6(void) {
    reset_host();
    enter_normal();
    int base = host_trace_len();

    press(KC_G);
    host_tick(3);
    release(KC_G);
    host_tick(3);
    CHECK(kv_pending() == true);

    bool f6_through = press(KC_F6);
    host_tick(3);
    release(KC_F6);
    host_tick(10);
    CHECK(f6_through == true);       /* F6 交给 QMK，不被吞 */
    CHECK(kv_pending() == false);    /* g 前缀被清空 */

    dump_window("T4a g F6", base);
    CHECK(key_downs(base, KC_F6) == 1);  /* F6 恰好发一次 */
    CHECK(key_downs(base, KC_G) == 0);   /* g 不泄漏 */
    CHECK(key_downs(base, KC_HOME) == 0);/* 没有误触发 gg */
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    CHECK(window_ends_empty(base));

    /* 清空后状态机未受损：紧接着的 gg 仍然正确。 */
    int base2 = host_trace_len();
    key_tap(KC_G);
    key_tap(KC_G);
    host_tick(80);
    dump_window("T4a then gg", base2);
    CHECK(key_downs(base2, KC_HOME) == 1);
    CHECK(key_downs_with_mod(base2, KC_HOME, MOD_BIT_LCTRL) == 1);
    CHECK(kv_pending() == false);
}

/* ==========================================================================
 * T4b — 非法前缀（非 vim 键）：`Z F6` → 清 Z、F6 原样透传（不保存）。
 * ========================================================================== */
static void test_invalid_Z_f6(void) {
    reset_host();
    enter_normal();
    int base = host_trace_len();

    press(Z_PFX);
    host_tick(3);
    release(Z_PFX);
    host_tick(3);
    CHECK(kv_pending() == true);

    key_tap(KC_F6);
    CHECK(kv_pending() == false);

    dump_window("T4b Z F6", base);
    CHECK(key_downs(base, KC_F6) == 1);
    CHECK(key_downs(base, KC_Z) == 0);
    CHECK(key_downs(base, KC_S) == 0);   /* 没有误保存 */
    CHECK(window_ends_empty(base));
}

/* ==========================================================================
 * T4c — 非法前缀（vim 键）：`g x` → 清 g、把 x 当新命令识别（删字符）。
 *       testcase §5："g 后非 g（vim 键）→ 清空 g，执行 x（删字符）"。
 *       x 的宿主序列：Shift+Right, Ctrl+X（design §4.8）。
 * ========================================================================== */
static void test_invalid_g_x(void) {
    reset_host();
    enter_normal();
    int base = host_trace_len();

    press(KC_G);
    host_tick(3);
    release(KC_G);
    host_tick(3);
    CHECK(kv_pending() == true);

    key_tap(KC_X);
    host_tick(80);

    dump_window("T4c g x", base);
    CHECK(key_downs_with_mod(base, KC_RGHT, MOD_BIT_LSHIFT) == 1); /* x 选中 1 字符 */
    CHECK(key_downs_with_mod(base, KC_X, MOD_BIT_LCTRL) == 1);     /* 再 Ctrl+X 剪切 */
    CHECK(key_downs(base, KC_HOME) == 0);                          /* g 没有参与 */
    CHECK(key_downs(base, KC_G) == 0);
    CHECK(kv_pending() == false);
    CHECK(window_ends_empty(base));
}

/* ==========================================================================
 * T4d — 非法前缀（vim 键）：`Z x` → 清 Z、把 x 当新命令识别（testcase §5）。
 * ========================================================================== */
static void test_invalid_Z_x(void) {
    reset_host();
    enter_normal();
    int base = host_trace_len();

    press(Z_PFX);
    host_tick(3);
    release(Z_PFX);
    host_tick(3);
    CHECK(kv_pending() == true);

    key_tap(KC_X);
    host_tick(80);

    dump_window("T4d Z x", base);
    CHECK(key_downs_with_mod(base, KC_RGHT, MOD_BIT_LSHIFT) == 1);
    CHECK(key_downs_with_mod(base, KC_X, MOD_BIT_LCTRL) == 1);
    CHECK(key_downs(base, KC_S) == 0);   /* 没有误保存 */
    CHECK(key_downs(base, KC_Z) == 0);
    CHECK(kv_pending() == false);
    CHECK(window_ends_empty(base));
}

/* ==========================================================================
 * T4e — 链式重新识别：`g Z Z` → g 被 Z 清空，Z 成为新前缀，第二击 Z = 保存。
 *       证明"把该键当新命令重新识别"，而不是吞键/直接失败。
 * ========================================================================== */
static void test_invalid_g_then_ZZ(void) {
    reset_host();
    enter_normal();
    int base = host_trace_len();

    press(KC_G);
    host_tick(3);
    release(KC_G);
    host_tick(3);
    CHECK(kv_pending() == true);

    key_tap(Z_PFX);
    /* Z 是 vim 键：清 g 后重新识别为新的 Z 前缀。 */
    CHECK(kv_pending() == true);
    CHECK(host_trace_len() == base); /* 重新识别本身不发键 */

    key_tap(Z_PFX);
    host_tick(80);

    dump_window("T4e g Z Z", base);
    CHECK(key_downs(base, KC_S) == 1);
    CHECK(key_downs_with_mod(base, KC_S, MOD_BIT_LCTRL) == 1);
    CHECK(key_downs(base, KC_HOME) == 0); /* g 的 gg 从未执行 */
    CHECK(key_downs(base, KC_G) == 0);
    CHECK(kv_pending() == false);
    CHECK(window_ends_empty(base));
}

/* ==========================================================================
 * T4f — 链式重新识别：`Z g g` → Z 被 g 清空，g 成为新前缀，第二击 g = gg。
 * ========================================================================== */
static void test_invalid_Z_then_gg(void) {
    reset_host();
    enter_normal();
    int base = host_trace_len();

    press(Z_PFX);
    host_tick(3);
    release(Z_PFX);
    host_tick(3);
    CHECK(kv_pending() == true);

    key_tap(KC_G);
    CHECK(kv_pending() == true);     /* g 重新成为前缀 */
    CHECK(host_trace_len() == base);

    key_tap(KC_G);
    host_tick(80);

    dump_window("T4f Z g g", base);
    CHECK(key_downs(base, KC_HOME) == 1);
    CHECK(key_downs_with_mod(base, KC_HOME, MOD_BIT_LCTRL) == 1);
    CHECK(key_downs(base, KC_S) == 0);   /* Z 的保存从未执行 */
    CHECK(key_downs(base, KC_Z) == 0);
    CHECK(kv_pending() == false);
    CHECK(window_ends_empty(base));
}

/* ==========================================================================
 * T4g — `g Esc`：多键 pending 时 Esc 只取消 pending，不发任何键，模式不变
 *       （readme §1："多键 pending 时按 Esc：仅取消 pending，不发送任何键"）。
 * ========================================================================== */
static void test_invalid_g_esc(void) {
    reset_host();
    enter_normal();
    int base = host_trace_len();

    press(KC_G);
    host_tick(3);
    release(KC_G);
    host_tick(3);
    CHECK(kv_pending() == true);

    key_tap(KC_ESC);
    host_tick(20);

    dump_window("T4g g Esc", base);
    CHECK(host_trace_len() == base);        /* 一个键都不发 */
    CHECK(kv_pending() == false);           /* pending 被清 */
    CHECK(kv_get_mode() == KV_MODE_NORMAL); /* 模式不变（不是 Normal→Insert） */
}

int main(void) {
    printf("== test_func_prefix_a: readme §6 前缀键（g / Z / z / 非法）==\n");
    printf("   spec: gg=Ctrl+Home, ZZ=Ctrl+S（仓库 readme §6/testcase §5/design §4.8）\n");
    printf("   env : gap=%dms, poll=1ms, KEEP_LAST, 非阻塞（wait_ms 不用）\n",
           VIM_TAP_GAP_MS);

    test_g_prefix_gg();
    test_g_prefix_count_dropped();
    test_Z_prefix_save();
    test_Z_prefix_count_dropped();
    test_z_prefix_unsupported();
    test_invalid_g_f6();
    test_invalid_Z_f6();
    test_invalid_g_x();
    test_invalid_Z_x();
    test_invalid_g_then_ZZ();
    test_invalid_Z_then_gg();
    test_invalid_g_esc();

    printf("== test_func_prefix_a: pass=%d fail=%d ==\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
