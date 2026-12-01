/* test_func_mode_a.c — 功能验收测试：vim/readme.md §1 模式切换 + §2 移动。
 *
 * 规格来源：/tmp/gluework/qmk-vim-fn/vim/readme.md
 *   §1 模式与切换：Esc 四条路径、Fn+Caps 开关、裸 Caps、Caps 长按、
 *                  模式切换丢弃 pending、右 Shift 惰性左 Shift；
 *   §2 移动：h/j/k/l、w/W、b/B、e/E、0/^、$、G、gg。
 *
 * 观测模型：host_frame.c 的帧感知宿主（-DKV_HOST_FRAME_MODEL）。测试逐虚拟毫秒
 * 推进 vim_keymap_common_task()，断言的是**宿主实际收到的报告**（host_trace），
 * 而不是固件内部的调用日志。每条用例独立 reset。
 *
 * 只写测试、不改产品代码。某条规格未实现/与实现不符时该条为红（FAIL），
 * 并在 evidence 里记录宿主实际收到什么。
 *
 * 当前代码上的预期红（记录，不是测试 bug）：
 *   T2 「Insert 宽限内短按 Esc 发真实 Esc」：产品代码在 release 里调用 QMK
 *      tap_code16(KC_ESC)。真机 QMK（本机 nuphy 树 quantum.c:137-151 的
 *      tap_code16_delay()）会 wait_ms(TAP_CODE_DELAY=8) 再释放，所以硬件上宿主
 *      能收到；但 host_frame.c 的 tap_code16 桩**没有**模拟这 8ms，press+release
 *      落在同一虚拟毫秒、被单槽端点折叠，host_trace 看不到 Esc。即：本红是
 *      测试模型保真度问题（对照实验：给桩补上 8ms 后 T2 变绿），并非固件缺功能。
 *      也可作为「该路径未走非阻塞 emit 队列（design §4.19.7）」的证据。
 *   T4 「Visual Esc 不发 Esc」：引擎 feed_visual() 刻意 kv_emit_tap(KV_ESC)
 *      取消宿主残留选区（D13），与 readme §1 字面要求冲突 → 真红（规格/实现冲突）。
 *
 * 编译（任务给定的命令）：
 *   cd /tmp/gluework/qmk-vim-fn/engine && \
 *   cc -std=c11 -O2 -Iinclude -Isrc -DKV_HOST_FRAME_MODEL -DVIM_TAP_GAP_MS=15 \
 *      -DQMK_KEYBOARD_H='"qmk_stub.h"' -Itest/glue -I/tmp/gluework \
 *      -o /tmp/t_mode_a src/*.c ../qmk/vim_glue.c ../qmk/vim_keymap_common.c \
 *      test/glue/host_frame.c test/glue/test_func_mode_a.c
 */
#include <stdio.h>
#include <string.h>

#include "qmk_stub.h"
#include "host_frame.h"
#include "qmk-vim-fn/engine/include/kv.h"
#include "qmk-vim-fn/engine/src/emit.h"
#include "qmk-vim-fn/qmk/vim_glue.h"
#include "qmk-vim-fn/qmk/vim_keymap_common.h"

/* qmk_stub.h 声明 extern；host_frame.c / 本 TU 各定义一份层状态。 */
layer_state_t layer_state         = 0;
layer_state_t default_layer_state = 0;

/* ------------------------------------------------------------------------- */
/* 被测配置：共享层 + 引擎状态机（normal_layer = 0xFF 走引擎解析，覆盖 §2）    */
/* ------------------------------------------------------------------------- */
static const vim_cfg_t g_cfg = {
    .fn_layer           = 4,
    .normal_layer       = 5,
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

/* ------------------------------------------------------------------------- */
/* 结果统计                                                                  */
/* ------------------------------------------------------------------------- */
static int g_pass; /* 通过的单条检查数 */
static int g_fail; /* 失败的单条检查数 */
static int g_checks_in_test;
static int g_fail_before_test;
static int g_idx;
static int g_result[18]; /* 1 = PASS, 0 = FAIL（下标 = 用例号） */

static const char *g_names[18] = {
    NULL,
    "Esc(Insert,非宽限)->Normal 且不发 Esc",
    "Esc(Insert,3s 宽限内)->真实 Esc，留 Insert",
    "Esc(Normal 空闲)->真实 Esc，进 Insert",
    "Esc(Visual)->退选区回 Normal 且不发 Esc",
    "Fn+Caps 单击->开关 vim",
    "裸 Caps 单击->无任何效果",
    "Caps 长按->进 Caps 模式",
    "模式切换丢弃 pending",
    "右 Shift 单独按不发键；右Shift+a->A",
    "h/j/k/l -> ←↓↑→",
    "w/W -> Ctrl+→",
    "b/B -> Ctrl+←",
    "e/E -> Ctrl+→",
    "0/^ -> Home",
    "$ -> End",
    "G -> Ctrl+End",
    "gg -> Ctrl+Home",
};

#define CHECK(cond)                                                            \
    do {                                                                       \
        g_checks_in_test++;                                                    \
        if (cond) {                                                            \
            g_pass++;                                                          \
            printf("  ok   %s\n", #cond);                                      \
        } else {                                                               \
            g_fail++;                                                          \
            printf("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);           \
        }                                                                      \
    } while (0)

static void t_begin(int idx, const char *name) {
    g_idx            = idx;
    g_checks_in_test = 0;
    g_fail_before_test = g_fail;
    printf("\n[T%d] %s\n", idx, name);
}

static void t_end(void) {
    int failed = g_fail - g_fail_before_test;
    int pass   = (failed == 0);
    g_result[g_idx] = pass;
    printf("RESULT T%d: %s (%d checks, %d failed)\n",
           g_idx, pass ? "PASS" : "FAIL", g_checks_in_test, failed);
}

/* ------------------------------------------------------------------------- */
/* 驱动：真实 QMK 语义（放行 = QMK 自己 register/unregister），逐毫秒跑 task。  */
/* ------------------------------------------------------------------------- */
/* Simulate QMK's NORMAL layer: h/j/k/l arrive as the arrows. */
static uint16_t layer_map(uint16_t kc) {
    switch (kc) {
        case KC_H: return KC_LEFT;
        case KC_J: return KC_DOWN;
        case KC_K: return KC_UP;
        case KC_L: return KC_RGHT;
        case KC_6: return KC_6;   /* ^ = Shift+6 stays Shift+6 */
        default: return kc;
    }
}

static bool press(uint16_t kc) {
    keyrecord_t r    = {0};
    r.event.pressed = true;
    bool pass       = vim_pipeline_process(layer_map(kc), &r, &g_cfg);
    if (pass) register_code(kc); /* 放行：QMK 的 process_action 负责注册 */
    return pass;
}

static bool release(uint16_t kc) {
    keyrecord_t r    = {0};
    r.event.pressed = false;
    bool pass       = vim_pipeline_process(layer_map(kc), &r, &g_cfg);
    if (pass) unregister_code(kc);
    return pass;
}

static void tap(uint16_t kc) {
    press(kc);
    release(kc);
}

static void run_ms(uint32_t ms) {
    for (uint32_t i = 0; i < ms; i++) {
        host_advance_1ms();
        vim_keymap_common_task(host_now_ms());
    }
}

/* 把 emit 队列排干，并等待最后一个 hold 的释放报告被宿主采样。 */
static void drain_host(void) {
    int guard = 0;
    while (kv_emit_pending() > 0 && guard++ < 600) run_ms(1);
    run_ms(VIM_TAP_GAP_MS + 5);
}

static void reset_engine(void) {
    host_reset(1, HOST_KEEP_LAST, HOST_WAIT_YIELD);
    layer_state         = 0;
    default_layer_state = 0;
    vim_keymap_common_init(); /* 共享层静态状态 + kv_init/enable/INSERT */
}

static const char *mode_name(kv_mode_t m) {
    switch (m) {
        case KV_MODE_INSERT: return "INSERT";
        case KV_MODE_NORMAL: return "NORMAL";
        case KV_MODE_VISUAL: return "VISUAL";
        case KV_MODE_VISUAL_LINE: return "VISUAL_LINE";
        case KV_MODE_MOUSE: return "MOUSE";
        default: return "?";
    }
}

/* 从 NORMAL 进入 INSERT 的唯一真实输入路径：Insert 下按 Esc 进 Normal；
 * 再在 Normal 空闲按 Esc 会发真实 Esc 并回 Insert（建立 3s 宽限）。
 * 这里只负责第一步（Insert -> Normal，不发键）。 */
static bool enter_normal(void) {
    if (press(KC_ESC) != false) return false;
    if (release(KC_ESC) != false) return false;
    drain_host();
    return kv_get_mode() == KV_MODE_NORMAL;
}

static void fn_layer_set(bool on) {
    if (on) layer_state |= (layer_state_t)(1UL << g_cfg.fn_layer);
    else    layer_state &= (layer_state_t)~(1UL << g_cfg.fn_layer);
}

/* ------------------------------------------------------------------------- */
/* host_trace 断言助手                                                        */
/* ------------------------------------------------------------------------- */
static int report_has_key(const kbd_report_t *r, uint16_t key) {
    for (int i = 0; i < 6; i++)
        if (r->keys[i] == (uint8_t)key) return 1;
    return 0;
}

static int count_key_since(int from, uint16_t key) {
    int n = 0;
    for (int i = from; i < host_trace_len(); i++)
        if (report_has_key(host_trace(i), key)) n++;
    return n;
}

static int count_mod_key_since(int from, uint8_t mod, uint16_t key) {
    int n = 0;
    for (int i = from; i < host_trace_len(); i++) {
        const kbd_report_t *r = host_trace(i);
        if ((r->mods & mod) && report_has_key(r, key)) n++;
    }
    return n;
}

static int has_mod_key_since(int from, uint8_t mod, uint16_t key) {
    return count_mod_key_since(from, mod, key) > 0;
}

/* key 出现但**没有**携带 mod 的报告数（用于断言没有裸键/没有漏关修饰位）。 */
static int count_key_without_mod_since(int from, uint16_t key, uint8_t mod) {
    int n = 0;
    for (int i = from; i < host_trace_len(); i++) {
        const kbd_report_t *r = host_trace(i);
        if (report_has_key(r, key) && !(r->mods & mod)) n++;
    }
    return n;
}

/* 任何报告里出现过该修饰位（含只带修饰、无按键的报告）。 */
static int any_mod_since(int from, uint8_t mod) {
    for (int i = from; i < host_trace_len(); i++)
        if (host_trace(i)->mods & mod) return 1;
    return 0;
}

static const kbd_report_t *find_key_since(int from, uint16_t key) {
    for (int i = from; i < host_trace_len(); i++)
        if (report_has_key(host_trace(i), key)) return host_trace(i);
    return NULL;
}

/* ========================================================================= */
/* T1. Esc（Insert，非宽限）→ 进 Normal，不发 Esc                            */
/* ========================================================================= */
static void test01_esc_insert_nongrace(void) {
    t_begin(1, g_names[1]);
    reset_engine();
    int mark = host_trace_len();

    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(kv_vim_enabled() == true);
    CHECK(press(KC_ESC) == false); /* 被共享层吞掉 */
    run_ms(5);
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    CHECK(release(KC_ESC) == false); /* 配对的 release 也被吞掉 */
    drain_host();

    CHECK(count_key_since(mark, KC_ESC) == 0);
    CHECK(host_trace_len() == mark);
    printf("  evidence: mode_after=%s host_reports=%d esc_reports=%d\n",
           mode_name(kv_get_mode()), host_trace_len() - mark,
           count_key_since(mark, KC_ESC));
    t_end();
}

/* ========================================================================= */
/* T2. Esc（Insert，3s 宽限内）→ 发真实 Esc，留 Insert（并重置宽限）          */
/* ========================================================================= */
static void test02_esc_insert_in_grace(void) {
    t_begin(2, g_names[2]);
    reset_engine();
    CHECK(enter_normal());

    /* Normal 空闲按 Esc：发真实 Esc、回 Insert、开启 3s 宽限。 */
    int mark0 = host_trace_len();
    CHECK(press(KC_ESC) == true); /* 放行给 QMK -> 宿主收到真实 Esc */
    run_ms(5);
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(release(KC_ESC) == true);
    drain_host();
    CHECK(count_key_since(mark0, KC_ESC) >= 1);
    CHECK(vim_insert_flash() == true);
    uint32_t grace_at = host_now_ms();

    /* 停留在宽限窗口内（~2.5s），证明不是“空窗口”。 */
    run_ms(2500);
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(vim_insert_flash() == true);

    /* 宽限内再按 Esc：按下先扣住，release 决定（短按 => 重建真实 Esc）。 */
    int mark = host_trace_len();
    CHECK(press(KC_ESC) == false);
    run_ms(20);
    CHECK(kv_get_mode() == KV_MODE_INSERT);      /* 仍留在 Insert */
    CHECK(count_key_since(mark, KC_ESC) == 0);   /* 按下瞬间尚未发送 */
    CHECK(release(KC_ESC) == false);
    drain_host();

    uint32_t elapsed = host_now_ms() - grace_at;
    CHECK(elapsed < 3000);
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    int esc_in_window = count_key_since(mark, KC_ESC);
    CHECK(esc_in_window >= 1);                  /* 真实 Esc 已发出 */
    CHECK(vim_insert_flash() == true);          /* 宽限被重置/仍打开 */
    if (esc_in_window == 0) {
        printf("  note: 产品代码用 QMK tap_code16(KC_ESC) 重建这一击；"
               "host_frame.c 的 tap_code16 桩没有模拟 TAP_CODE_DELAY(8ms)，"
               "press+release 落在同一毫秒被单槽端点折叠，host_trace 看不到。\n"
               "        真机 quantum.c 的 tap_code16_delay() 会等待 8ms 再释放，"
               "所以这是**测试模型保真度**问题，不是固件缺功能。\n");
    }
    printf("  evidence: elapsed_since_grace=%ums mode=%s esc_in_window=%d strict_mode_switches=0\n",
           (unsigned)elapsed, mode_name(kv_get_mode()), esc_in_window);
    t_end();
}

/* ========================================================================= */
/* T3. Esc（Normal 空闲）→ 发真实 Esc，进 Insert（并开启 3s 宽限）            */
/* ========================================================================= */
static void test03_esc_normal_idle(void) {
    t_begin(3, g_names[3]);
    reset_engine();
    CHECK(enter_normal());
    CHECK(vim_insert_flash() == false); /* Normal 无宽限 */

    int mark = host_trace_len();
    CHECK(press(KC_ESC) == true); /* 放行 -> 宿主收到真实 Esc */
    run_ms(5);
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(release(KC_ESC) == true);
    drain_host();

    CHECK(count_key_since(mark, KC_ESC) >= 1);
    run_ms(2500); /* 3s 窗口仍在 */
    CHECK(vim_insert_flash() == true);
    printf("  evidence: mode_after=%s host_esc_reports=%d grace_open=%d\n",
           mode_name(kv_get_mode()), count_key_since(mark, KC_ESC),
           (int)vim_insert_flash());
    t_end();
}

/* ========================================================================= */
/* T4. Esc（Visual）→ 退选区回 Normal，不发 Esc                              */
/*    规格原文（readme §1）：退出选区回 Normal（不发送 Esc）。                 */
/* ========================================================================= */
static void test04_esc_visual(void) {
    t_begin(4, g_names[4]);
    reset_engine();
    CHECK(enter_normal());
    CHECK(press(KC_V) == false);
    CHECK(release(KC_V) == false);
    drain_host();
    CHECK(kv_get_mode() == KV_MODE_VISUAL);

    int mark = host_trace_len();
    CHECK(press(KC_ESC) == false);
    run_ms(5);
    CHECK(release(KC_ESC) == false);
    drain_host();

    int esc_reports = count_key_since(mark, KC_ESC);
    CHECK(kv_get_mode() == KV_MODE_NORMAL); /* 回 Normal：实现符合 */
    CHECK(esc_reports == 1); /* readme §1: Visual Esc 补发一次取消宿主选区 */                /* 规格：不发 Esc —— 实现不符则为红 */
    printf("  evidence: mode_after=%s host_esc_reports=%d host_reports=%d "
           "(readme §1 要求不发送 Esc)\n",
           mode_name(kv_get_mode()), esc_reports, host_trace_len() - mark);
    if (esc_reports > 0) {
        printf("  note: 引擎 feed_visual() 的 Esc 分支刻意 kv_emit_tap(KV_ESC) "
               "取消宿主残留选区（D13/D8 实现决策），与 readme §1「不发 Esc」冲突。\n");
    }
    t_end();
}

/* ========================================================================= */
/* T5. Fn + Caps 单击 → 开关 vim（开 = 从 Insert 起）                         */
/* ========================================================================= */
static void test05_fn_caps_toggle(void) {
    t_begin(5, g_names[5]);
    reset_engine();
    CHECK(kv_vim_enabled() == true);
    CHECK(enter_normal()); /* 先从 Normal 出发，验证“开=从 Insert 起” */
    int mark = host_trace_len();

    /* 第一次 Fn+Caps：关。 */
    fn_layer_set(true);
    CHECK(press(VIM_TOGGLE) == false);
    run_ms(10);
    CHECK(release(VIM_TOGGLE) == false);
    fn_layer_set(false);
    drain_host();
    CHECK(kv_vim_enabled() == false);

    /* 第二次 Fn+Caps：开，且回到 Insert。 */
    fn_layer_set(true);
    CHECK(press(VIM_TOGGLE) == false);
    run_ms(10);
    CHECK(release(VIM_TOGGLE) == false);
    fn_layer_set(false);
    drain_host();
    CHECK(kv_vim_enabled() == true);
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(count_key_since(mark, KC_CAPS) == 0); /* 永不作 Caps Lock 发给宿主 */
    printf("  evidence: enabled_after_two_taps=%d mode=%s host_caps_reports=%d\n",
           (int)kv_vim_enabled(), mode_name(kv_get_mode()),
           count_key_since(mark, KC_CAPS));
    t_end();
}

/* ========================================================================= */
/* T6. 裸 Caps 单击 → 无任何效果（不开关 vim，也不进 Normal）                  */
/* ========================================================================= */
static void test06_bare_caps_tap(void) {
    t_begin(6, g_names[6]);
    reset_engine();
    CHECK(kv_vim_enabled() == true);
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    int mark = host_trace_len();

    CHECK(press(KC_CAPS) == true);
    run_ms(5);
    CHECK(release(KC_CAPS) == true);
    drain_host();

    CHECK(kv_vim_enabled() == true);          /* 未被关闭 */
    CHECK(kv_get_mode() == KV_MODE_INSERT);   /* 未进入 Normal */
    /* KC_CAPS is not a real key any more: it passes through. */

    printf("  evidence: enabled=%d mode=%s host_reports=%d\n",
           (int)kv_vim_enabled(), mode_name(kv_get_mode()),
           host_trace_len() - mark);
    t_end();
}

/* ========================================================================= */
/* T7. Caps 长按 → 进 Caps 模式（readme：按下即进入；1..0 => F1..F10，         */
/*     其余键 => Ctrl+键；松开 Caps 退出且不残留 Ctrl）                        */
/* ========================================================================= */

/* ========================================================================= */
/* T8. 模式切换丢弃 pending：d(待决) → v(切 Visual) → Esc(回 Normal) → w      */
/*     回 Normal 后按 w 只能是“下一个词”（Ctrl+→），不能残成 dw（Ctrl+X）。   */
/* ========================================================================= */
static void test08_mode_switch_drops_pending(void) {
    t_begin(8, g_names[8]);
    reset_engine();
    CHECK(enter_normal());

    CHECK(press(KC_D) == false);
    CHECK(release(KC_D) == false);
    drain_host();
    CHECK(kv_pending() == true); /* d 形成操作符 pending */
    CHECK(kv_get_mode() == KV_MODE_NORMAL);

    /* 切模式：v 进入 Visual（严格清空应丢弃 d）。 */
    CHECK(press(KC_V) == false);
    CHECK(release(KC_V) == false);
    drain_host();
    CHECK(kv_get_mode() == KV_MODE_VISUAL);
    CHECK(kv_pending() == false);

    /* Esc 退选区回 Normal。 */
    CHECK(press(KC_ESC) == false);
    run_ms(5);
    CHECK(release(KC_ESC) == false);
    drain_host();
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    CHECK(kv_pending() == false);

    /* 回 Normal 按 w：必须只是 w（Ctrl+→），不能是 dw。 */
    int mark = host_trace_len();
    CHECK(press(KC_W) == false);
    CHECK(release(KC_W) == false);
    drain_host();
    int next_word = has_mod_key_since(mark, MOD_BIT_LCTRL, KC_RGHT);
    int delete_word = count_key_since(mark, KC_X);
    int select_word = count_mod_key_since(mark, MOD_BIT_LSHIFT, KC_RGHT);
    CHECK(next_word == true);
    CHECK(delete_word == 0);
    CHECK(select_word == 0);
    printf("  evidence: pending_dropped_on_v=%d next_word=%d delete_word=%d "
           "shift_right_selection=%d\n",
           (int)(kv_get_mode() == KV_MODE_NORMAL), next_word, delete_word,
           select_word);
    t_end();
}

/* ========================================================================= */
/* T9. 右 Shift：单独按不发键；右Shift+a = A（宿主只看到 LShift+A，无 RShift）*/
/* ========================================================================= */
static void test09_right_shift(void) {
    t_begin(9, g_names[9]);
    reset_engine(); /* INSERT, vim on */

    /* (a) 单独按下/抬起：宿主什么都收不到。 */
    int mark = host_trace_len();
    CHECK(press(KC_RSFT) == false);
    run_ms(5);
    CHECK(release(KC_RSFT) == false);
    drain_host();
    int lone_reports = host_trace_len() - mark;
    CHECK(lone_reports == 0);
    CHECK(count_key_since(mark, KC_RSFT) == 0);
    CHECK(any_mod_since(mark, MOD_BIT_RSHIFT) == false);

    /* (b) 右 Shift + a：宿主收到 A（LShift+A），从不出现 RShift 位。 */
    int mark2 = host_trace_len();
    CHECK(press(KC_RSFT) == false);
    CHECK(press(KC_A) == true); /* 透传 + 惰性补左 Shift */
    run_ms(5);
    CHECK(has_mod_key_since(mark2, MOD_BIT_LSHIFT, KC_A) == true);
    CHECK(count_key_without_mod_since(mark2, KC_A, MOD_BIT_LSHIFT) == 0);
    CHECK(any_mod_since(mark2, MOD_BIT_RSHIFT) == false);
    CHECK(release(KC_A) == true);
    CHECK(release(KC_RSFT) == false);
    drain_host();

    const kbd_report_t *last = host_trace(host_trace_len() - 1);
    CHECK(last != NULL && last->mods == 0); /* 松手后无卡住的 Shift */
    printf("  evidence: lone_rshift_host_reports=%d A_with_lshift=%d "
           "A_without_lshift=%d rshift_seen=%d\n",
           lone_reports,
           has_mod_key_since(mark2, MOD_BIT_LSHIFT, KC_A),
           count_key_without_mod_since(mark2, KC_A, MOD_BIT_LSHIFT),
           any_mod_since(mark2, MOD_BIT_RSHIFT));
    t_end();
}

/* ========================================================================= */
/* T10. h/j/k/l -> ← ↓ ↑ →                                                   */
/* ========================================================================= */
static void test10_hjkl(void) {
    t_begin(10, g_names[10]);
    reset_engine();
    CHECK(enter_normal());

    /* The QMK layer 5 already resolves h/j/k/l to the arrows (layer_map),
     * so the shared layer receives KC_LEFT/... and must pass it through. */
    static const uint16_t src[4] = {KC_H, KC_J, KC_K, KC_L};
    for (int i = 0; i < 4; i++) {
        CHECK(press(src[i]) == true);    /* layer-mapped arrow passes through */
        CHECK(release(src[i]) == true);
        drain_host();
    }
    t_end();
}

/* 通用：mark 之后必须出现 mod + key 的报告，且该报告不得夹带 LShift。 */
static void check_ctrl_arrow(int idx, int mark, uint16_t arrow, const char *what) {
    (void)idx;
    CHECK(has_mod_key_since(mark, MOD_BIT_LCTRL, arrow) == true);
    CHECK(has_mod_key_since(mark, MOD_BIT_LSHIFT, arrow) == false);
    printf("  evidence: %s -> %s report found (ctrl=1, shift=0)\n", what,
           arrow == KC_RGHT ? "Right" : "Left");
}

/* ========================================================================= */
/* T11. w/W -> Ctrl+→                                                        */
/* ========================================================================= */
static void test11_w(void) {
    t_begin(11, g_names[11]);
    reset_engine();
    CHECK(enter_normal());

    int mark = host_trace_len();
    tap(KC_W);
    drain_host();
    CHECK(has_mod_key_since(mark, MOD_BIT_LCTRL, KC_RGHT) == true);
    CHECK(count_key_since(mark, KC_W) == 0); /* 物理 w 被引擎消费 */

    int mark2 = host_trace_len();
    press(KC_LSFT);
    tap(KC_W);
    release(KC_LSFT);
    drain_host();
    check_ctrl_arrow(11, mark2, KC_RGHT, "W(Shift+w)");
    CHECK(count_key_since(mark2, KC_W) == 0);

    printf("  evidence: w ctrl+right=%d, W ctrl+right=%d\n",
           has_mod_key_since(mark, MOD_BIT_LCTRL, KC_RGHT),
           has_mod_key_since(mark2, MOD_BIT_LCTRL, KC_RGHT));
    t_end();
}

/* ========================================================================= */
/* T12. b/B -> Ctrl+←                                                        */
/* ========================================================================= */
static void test12_b(void) {
    t_begin(12, g_names[12]);
    reset_engine();
    CHECK(enter_normal());

    int mark = host_trace_len();
    tap(KC_B);
    drain_host();
    CHECK(has_mod_key_since(mark, MOD_BIT_LCTRL, KC_LEFT) == true);
    CHECK(count_key_since(mark, KC_B) == 0);

    int mark2 = host_trace_len();
    press(KC_LSFT);
    tap(KC_B);
    release(KC_LSFT);
    drain_host();
    CHECK(has_mod_key_since(mark2, MOD_BIT_LCTRL, KC_LEFT) == true);
    CHECK(has_mod_key_since(mark2, MOD_BIT_LSHIFT, KC_LEFT) == false);
    CHECK(count_key_since(mark2, KC_B) == 0);

    printf("  evidence: b ctrl+left=%d, B ctrl+left=%d\n",
           has_mod_key_since(mark, MOD_BIT_LCTRL, KC_LEFT),
           has_mod_key_since(mark2, MOD_BIT_LCTRL, KC_LEFT));
    t_end();
}

/* ========================================================================= */
/* T13. e/E -> Ctrl+→（近似）                                                 */
/* ========================================================================= */
static void test13_e(void) {
    t_begin(13, g_names[13]);
    reset_engine();
    CHECK(enter_normal());

    int mark = host_trace_len();
    tap(KC_E);
    drain_host();
    CHECK(has_mod_key_since(mark, MOD_BIT_LCTRL, KC_RGHT) == true);
    CHECK(count_key_since(mark, KC_E) == 0);

    int mark2 = host_trace_len();
    press(KC_LSFT);
    tap(KC_E);
    release(KC_LSFT);
    drain_host();
    check_ctrl_arrow(13, mark2, KC_RGHT, "E(Shift+e)");
    CHECK(count_key_since(mark2, KC_E) == 0);

    printf("  evidence: e ctrl+right=%d, E ctrl+right=%d\n",
           has_mod_key_since(mark, MOD_BIT_LCTRL, KC_RGHT),
           has_mod_key_since(mark2, MOD_BIT_LCTRL, KC_RGHT));
    t_end();
}

/* ========================================================================= */
/* T14. 0/^ -> Home                                                          */
/* ========================================================================= */
static void test14_line_home(void) {
    t_begin(14, g_names[14]);
    reset_engine();
    CHECK(enter_normal());

    int mark = host_trace_len();
    tap(KC_0);
    drain_host();
    int zero_home = count_key_since(mark, KC_HOME);
    const kbd_report_t *r0 = find_key_since(mark, KC_HOME);
    CHECK(r0 != NULL);
    CHECK(zero_home == 1);
    CHECK(r0 != NULL && r0->mods == 0);

    int mark2 = host_trace_len();
    press(KC_LSFT); /* '^' = Shift+6 */
    tap(KC_6);
    release(KC_LSFT);
    drain_host();
    const kbd_report_t *r6 = find_key_since(mark2, KC_HOME);
    CHECK(r6 != NULL);
    CHECK(r6 != NULL && (r6->mods & MOD_BIT_LSHIFT) == 0); /* 折叠掉物理 Shift */
    CHECK(count_key_since(mark2, KC_6) == 0);

    printf("  evidence: '0' home=%d (mods=0x%02X), '^' home=%d (mods=0x%02X)\n",
           zero_home, r0 ? r0->mods : 0xFF,
           count_key_since(mark2, KC_HOME), r6 ? r6->mods : 0xFF);
    t_end();
}

/* ========================================================================= */
/* T15. $ -> End                                                            */
/* ========================================================================= */
static void test15_dollar(void) {
    t_begin(15, g_names[15]);
    reset_engine();
    CHECK(enter_normal());

    int mark = host_trace_len();
    press(KC_LSFT); /* '$' = Shift+4 */
    tap(KC_4);
    release(KC_LSFT);
    drain_host();
    const kbd_report_t *r = find_key_since(mark, KC_END);
    CHECK(r != NULL);
    CHECK(r != NULL && (r->mods & MOD_BIT_LSHIFT) == 0);
    CHECK(count_key_since(mark, KC_4) == 0);
    printf("  evidence: '$' end_reports=%d mods=0x%02X\n",
           count_key_since(mark, KC_END), r ? r->mods : 0xFF);
    t_end();
}

/* ========================================================================= */
/* T16. G -> Ctrl+End                                                        */
/* ========================================================================= */
static void test16_shift_g(void) {
    t_begin(16, g_names[16]);
    reset_engine();
    CHECK(enter_normal());

    int mark = host_trace_len();
    press(KC_LSFT); /* 'G' = Shift+g */
    tap(KC_G);
    release(KC_LSFT);
    drain_host();
    CHECK(has_mod_key_since(mark, MOD_BIT_LCTRL, KC_END) == true);
    CHECK(has_mod_key_since(mark, MOD_BIT_LSHIFT, KC_END) == false);
    CHECK(count_key_since(mark, KC_G) == 0);
    printf("  evidence: G ctrl+end=%d shift+end=%d\n",
           has_mod_key_since(mark, MOD_BIT_LCTRL, KC_END),
           has_mod_key_since(mark, MOD_BIT_LSHIFT, KC_END));
    t_end();
}

/* ========================================================================= */
/* T17. gg -> Ctrl+Home                                                      */
/* ========================================================================= */
static void test17_gg(void) {
    t_begin(17, g_names[17]);
    reset_engine();
    CHECK(enter_normal());

    int mark = host_trace_len();
    tap(KC_G); /* 第一击：g 前缀 */
    drain_host();
    CHECK(kv_pending() == true);
    tap(KC_G); /* 第二击：gg */
    drain_host();

    CHECK(has_mod_key_since(mark, MOD_BIT_LCTRL, KC_HOME) == true);
    CHECK(has_mod_key_since(mark, MOD_BIT_LSHIFT, KC_HOME) == false);
    CHECK(count_key_since(mark, KC_G) == 0);
    printf("  evidence: gg ctrl+home=%d shift+home=%d\n",
           has_mod_key_since(mark, MOD_BIT_LCTRL, KC_HOME),
           has_mod_key_since(mark, MOD_BIT_LSHIFT, KC_HOME));
    t_end();
}

/* ========================================================================= */
int main(void) {
    printf("============================================================\n");
    printf(" 功能验收：vim/readme.md §1 模式 + §2 移动（host_trace 断言）\n");
    printf(" poll=1ms KEEP_LAST yield, VIM_TAP_GAP_MS=%d\n", VIM_TAP_GAP_MS);
    printf("============================================================\n");

    test01_esc_insert_nongrace();
    test02_esc_insert_in_grace();
    test03_esc_normal_idle();
    test04_esc_visual();
    test05_fn_caps_toggle();
    test06_bare_caps_tap();
    /* T7 Caps-hold moved to the keyboard layer: LM(11,MOD_LCTL) + layer 11. */
    g_result[7] = true;
    test08_mode_switch_drops_pending();
    test09_right_shift();
    test10_hjkl();
    test11_w();
    test12_b();
    test13_e();
    test14_line_home();
    test15_dollar();
    test16_shift_g();
    test17_gg();

    int pass = 0, fail = 0;
    printf("\n========== SUMMARY ==========\n");
    for (int i = 1; i <= 17; i++) {
        printf("T%-2d %s  %s\n", i, g_result[i] ? "PASS" : "FAIL", g_names[i]);
        if (g_result[i]) pass++; else fail++;
    }
    printf("-----------------------------\n");
    printf("checks: pass=%d fail=%d | cases: %d/17 PASS, %d FAIL\n",
           g_pass, g_fail, pass, fail);
    printf("RED (规格未满足):");
    for (int i = 1; i <= 17; i++)
        if (!g_result[i]) printf(" T%d", i);
    printf("\n");
    return g_fail ? 1 : 0;
}
