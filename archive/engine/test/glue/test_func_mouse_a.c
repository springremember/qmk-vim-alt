/* test_func_mouse_a.c — 功能验收：vim/readme.md §8（鼠标模式）+ §9（Caps 长按模式）
 *
 * 任务要求（每条一个测试函数；已实现=绿，缺失/行为不符=红并记录）：
 *   §8.1 trigger 单击：进/出 MOUSE，不输出任何键；退出回到进入前模式。
 *   §8.2 trigger 长按（>= hold_ms）：发 Win（mod_win）/ Mac（mod_mac）修饰键，
 *        且**不**切换 MOUSE。
 *   §8.3 h / j / k / l：指针 左 / 下 / 上 / 右。
 *   §8.4 Space：长按（>= hold_ms）按住左键（拖拽）；短按左键单击。
 *   §8.5 Enter：鼠标键单击。
 *        ★ 任务书写“Enter 左键单击”，但 readme §8 与 design §4.9 都规定
 *          “Space=左键、Enter=右键”，本测试按 readme 断言 MS_BTN2（右键），
 *          并在输出里记录任务书与规格书的这处冲突。
 *   §9.0 裸 Caps 单击：无任何效果（“长按才形成模式”的反面，长按期间没夹键即撤销）。
 *   §9.1 Caps 按下即进模式（不等 hold_ms）：1..0 / - / = -> F1..F12，且不带 Ctrl。
 *   §9.2 Caps 模式内其余键 -> Ctrl+该键（含 Esc；Esc 不触发 vim 的 Esc 切换）。
 *   §9.3 松开 Caps 退出：回到进入前 vim 模式，vim 开关不变，按键恢复正常透传。
 *   §9.4 模式内注册过的键在退出时全部释放（按住 A/B/F1 直接松 Caps -> 宿主清零）。
 *
 * 观察口径：host_trace（宿主**真实收到**的 HID 报告）。
 *   默认单槽端点 + 1ms 轮询 + HOST_KEEP_FIRST（端点忙时丢弃新报告，最严格；
 *   与 engine/test/glue/test_d30_a.c 的严格口径一致）：同一轮询窗口内连续两次
 *   register/unregister 只有第一份报告能到达宿主 —— 这正是“Ctrl 与键分两条
 *   报告”以及“退出时逐键反注册”会暴露缺陷的模型。
 *   如需对照“端点可覆盖”的宽松模型：编译时加 -DHOST_WRITE_POLICY=HOST_KEEP_LAST。
 *   每次按键后推进 >=1ms 再断言，避免把“按下后立刻抬起”误判成没有按下。
 *   全程只用 vim_keymap_common_task() 驱动，不用 kv_emit_flush_now()。
 *
 * ==== 当前代码（2026-12-01）在本测试下的预期结果（严格端点）====
 *   PASS §8.1 §8.2 §8.3 §8.4 §8.5 §9.0 §9.1 §9.3
 *   FAIL §9.2（Ctrl+base：第一份报告是 bare Ctrl，承载 key 的第二份报告被端点
 *              丢弃 -> 宿主只看到 Ctrl，键整个丢失）
 *   FAIL §9.4（退出防卡键：逐键 unregister_code 同帧写多份报告，只有第一份到达
 *              宿主 -> 宿主残留 B / F1 / Ctrl，属卡键）
 *   两条红与 D30 的“同帧多报告”缺陷同源；本测试只记录现状，不改产品代码。
 *   -DHOST_WRITE_POLICY=HOST_KEEP_LAST 对照编译时 10/10 全绿。
 *
 * 编译（engine/ 目录）：
 *   cc -std=c11 -O2 -Iinclude -Isrc -DKV_HOST_FRAME_MODEL -DVIM_TAP_GAP_MS=15 \
 *      -DQMK_KEYBOARD_H='"qmk_stub.h"' -Itest/glue -I/tmp/gluework \
 *      -o /tmp/t_mouse_a src/*.c ../qmk/vim_glue.c ../qmk/vim_keymap_common.c \
 *      test/glue/host_frame.c test/glue/test_func_mouse_a.c
 *
 * 产品代码未改动：本文件只新增测试。
 */
#include <stdio.h>
#include <string.h>

#include "qmk_stub.h"
#include "host_frame.h"
#include "qmk-vim-fn/engine/include/kv.h"
#include "qmk-vim-fn/qmk/vim_glue.h"
#include "qmk-vim-fn/qmk/vim_keymap_common.h"

/* qmk_stub.h declares these extern; exactly one TU must define them. */
layer_state_t layer_state         = 0;
layer_state_t default_layer_state = 0;

/* ======================================================================== */
/* 验证脚手架                                                                */
/* ======================================================================== */
static int         g_checks;
static int         g_check_fail;
static int         g_tests;
static int         g_test_fail;
static const char *g_cur = "?";
static int         g_cur_fail;

#define CHECK(cond)                                                            \
    do {                                                                       \
        g_checks++;                                                            \
        if (!(cond)) {                                                         \
            g_check_fail++;                                                    \
            g_cur_fail++;                                                      \
            printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);           \
        }                                                                      \
    } while (0)

static void t_begin(const char *name) {
    g_cur      = name;
    g_cur_fail = 0;
    printf("\n== %s ==\n", name);
}

static void t_end(void) {
    g_tests++;
    if (g_cur_fail) {
        g_test_fail++;
        printf("FAIL %s  (%d 项断言失败)\n", g_cur, g_cur_fail);
    } else {
        printf("PASS %s\n", g_cur);
    }
}

/* ======================================================================== */
/* 配置（共享层 cfg；normal/visual/mouse layer = 0xFF：本测试直接驱动引擎，
 * 不让 QMK 层映射参与，鼠标/Caps 都由键盘层状态机处理）                       */
/* ======================================================================== */
static bool is_mac_true(void) { return true; }

static const vim_cfg_t g_cfg = {
    .fn_layer           = 4,
    .normal_layer       = 0xFF,
    .visual_layer       = 0xFF,
    .mouse_layer        = 0xFF,
    .shift_layer        = 0xFF,
    .ctrl_layer         = 0xFF,
    .trigger_kc         = TEST_TRIGGER_KC,
    .mod_win            = KC_RALT, /* Win: 右 Alt */
    .mod_mac            = KC_RGUI, /* Mac: 右 Gui */
    .is_mac             = NULL,    /* false -> mod_win */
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

static const vim_cfg_t g_mac_cfg = {
    .fn_layer           = 4,
    .normal_layer       = 0xFF,
    .visual_layer       = 0xFF,
    .mouse_layer        = 0xFF,
    .shift_layer        = 0xFF,
    .ctrl_layer         = 0xFF,
    .trigger_kc         = TEST_TRIGGER_KC,
    .mod_win            = KC_RALT,
    .mod_mac            = KC_RGUI,
    .is_mac             = is_mac_true, /* true -> mod_mac */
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

/* ======================================================================== */
/* 事件驱动 + host_trace 工具                                                */
/* ======================================================================== */
static bool feed_cfg(uint16_t kc, bool pressed, const vim_cfg_t *cfg) {
    keyrecord_t r = {0};
    r.event.pressed = pressed;
    bool pass = vim_pipeline_process(kc, &r, cfg);
    /* 放行 = QMK 自己按下/抬起（与 test_d30_a.c 的宿主建模一致）。 */
    if (pass) {
        if (pressed) register_code(kc);
        else         unregister_code(kc);
    }
    return pass;
}

static bool press_cfg(uint16_t kc, const vim_cfg_t *cfg)   { return feed_cfg(kc, true, cfg); }
static bool release_cfg(uint16_t kc, const vim_cfg_t *cfg) { return feed_cfg(kc, false, cfg); }
static bool press(uint16_t kc)   { return press_cfg(kc, &g_cfg); }
static bool release(uint16_t kc) { return release_cfg(kc, &g_cfg); }

/* 1 虚拟毫秒一步：宿主采样，然后跑共享层 task（长按阈值、鼠标拖拽计时）。 */
static void run_ms(uint32_t ms) {
    for (uint32_t i = 0; i < ms; i++) {
        host_advance_1ms();
        vim_keymap_common_task(host_now_ms());
    }
}

/* 默认最严格：端点忙时丢弃新报告。用 -DHOST_WRITE_POLICY=HOST_KEEP_LAST 可切到
 * “同一窗口只保留最新状态”的宽松模型做对照。 */
#ifndef HOST_WRITE_POLICY
#define HOST_WRITE_POLICY HOST_KEEP_FIRST
#endif

static void reset(void) {
    layer_state         = 0;
    default_layer_state = 0;
    vim_keymap_common_init(); /* vim 开 + INSERT */
    host_reset(1, HOST_WRITE_POLICY, HOST_WAIT_YIELD);
}

static int report_has_key(const kbd_report_t *r, uint8_t kc) {
    for (int i = 0; i < 6; i++)
        if (r->keys[i] == kc) return 1;
    return 0;
}
static int report_has_mod(const kbd_report_t *r, uint8_t mod) { return (r->mods & mod) != 0; }

static int report_key_count(const kbd_report_t *r) {
    int n = 0;
    for (int i = 0; i < 6; i++)
        if (r->keys[i]) n++;
    return n;
}

static int report_empty(const kbd_report_t *r) {
    return r && r->mods == 0 && report_key_count(r) == 0;
}

static int find_key_since(int from, uint8_t kc) {
    for (int i = from; i < host_trace_len(); i++)
        if (report_has_key(host_trace(i), kc)) return i;
    return -1;
}

static int has_key_since(int from, uint8_t kc) { return find_key_since(from, kc) >= 0; }

static int find_mod_since(int from, uint8_t mod) {
    for (int i = from; i < host_trace_len(); i++)
        if (report_has_mod(host_trace(i), mod)) return i;
    return -1;
}

static int find_mod_key_since(int from, uint8_t mod, uint8_t kc) {
    for (int i = from; i < host_trace_len(); i++) {
        const kbd_report_t *r = host_trace(i);
        if (report_has_mod(r, mod) && report_has_key(r, kc)) return i;
    }
    return -1;
}

static int count_key_since(int from, uint8_t kc) {
    int n = 0;
    for (int i = from; i < host_trace_len(); i++)
        if (report_has_key(host_trace(i), kc)) n++;
    return n;
}

static int mod_seen_since(int from, uint8_t mod) { return find_mod_since(from, mod) >= 0; }

static void print_report_at(const char *tag, int idx) {
    const kbd_report_t *r = host_trace(idx);
    if (!r) {
        printf("  %s report[%d]: <无>\n", tag, idx);
        return;
    }
    printf("  %s report[%d]: mods=0x%02x keys=%02x %02x %02x %02x %02x %02x\n", tag, idx, r->mods,
           r->keys[0], r->keys[1], r->keys[2], r->keys[3], r->keys[4], r->keys[5]);
}

static int trace_last_empty(void) {
    int n = host_trace_len();
    return n > 0 && report_empty(host_trace(n - 1));
}

/* 把 [from, host_trace_len()) 的报告全部打印出来（失败时留证据）。 */
static void dump_trace_since(const char *tag, int from) {
    printf("  %s: trace[%d..%d)\n", tag, from, host_trace_len());
    for (int i = from; i < host_trace_len(); i++) print_report_at("   ", i);
}

/* 鼠标模式入口：trigger 单击（两沿都被消费，宿主无输出）。 */
static void enter_mouse(void) {
    int t0 = host_trace_len();
    CHECK(press(TEST_TRIGGER_KC) == false);
    CHECK(release(TEST_TRIGGER_KC) == false);
    run_ms(3);
    CHECK(kv_get_mode() == KV_MODE_MOUSE);
    CHECK(host_trace_len() == t0); /* 切换本身不输出键 */
}

/* ======================================================================== */
/* §8.1 trigger 单击：进/出 MOUSE                                            */
/* ======================================================================== */
static void test_8_1_trigger_tap(void) {
    t_begin("§8.1 trigger 单击 -> 进/出 MOUSE（不输出键，退出回进入前模式）");
    reset();
    CHECK(kv_get_mode() == KV_MODE_INSERT);

    int t0 = host_trace_len();
    CHECK(press(TEST_TRIGGER_KC) == false);   /* 消费 */
    CHECK(release(TEST_TRIGGER_KC) == false); /* 消费 */
    run_ms(3);
    printf("  进入: mode=%d trace=%d\n", kv_get_mode(), host_trace_len());
    CHECK(kv_get_mode() == KV_MODE_MOUSE);
    CHECK(host_trace_len() == t0); /* 单击不输出任何键 */

    CHECK(press(TEST_TRIGGER_KC) == false);
    CHECK(release(TEST_TRIGGER_KC) == false);
    run_ms(3);
    printf("  退出: mode=%d trace=%d\n", kv_get_mode(), host_trace_len());
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(host_trace_len() == t0);

    /* readme §8：Insert/Normal/Visual 均可进出，退出回进入前模式。 */
    kv_set_mode(KV_MODE_NORMAL);
    CHECK(press(TEST_TRIGGER_KC) == false);
    CHECK(release(TEST_TRIGGER_KC) == false);
    run_ms(3);
    CHECK(kv_get_mode() == KV_MODE_MOUSE);
    CHECK(press(TEST_TRIGGER_KC) == false);
    CHECK(release(TEST_TRIGGER_KC) == false);
    run_ms(3);
    printf("  NORMAL 往返: mode=%d\n", kv_get_mode());
    CHECK(kv_get_mode() == KV_MODE_NORMAL);

    t_end();
}

/* ======================================================================== */
/* §8.2 trigger 长按：Win/Mac 修饰键                                          */
/* ======================================================================== */
static void test_8_2_trigger_hold(void) {
    t_begin("§8.2 trigger 长按 -> Win/Mac 修饰键（不切换 MOUSE）");

    /* Win：is_mac == NULL -> cfg->mod_win = KC_RALT */
    reset();
    CHECK(press(TEST_TRIGGER_KC) == false);
    int t0 = host_trace_len();
    run_ms(200);
    CHECK(find_mod_since(t0, MOD_BIT_RALT) < 0); /* 阈值前不发 */
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    run_ms(5); /* 累计 > hold_ms */
    int i = find_mod_since(t0, MOD_BIT_RALT);
    printf("  Win: RALT 报告 index=%d mode=%d trace=%d\n", i, kv_get_mode(), host_trace_len());
    CHECK(i >= 0);
    if (i >= 0) {
        print_report_at("  win", i);
        CHECK(report_key_count(host_trace(i)) == 0); /* 只发修饰键，没有键码 */
    }
    CHECK(kv_get_mode() == KV_MODE_INSERT);          /* 长按不是单击：不切换 MOUSE */
    int tr = host_trace_len();
    CHECK(release(TEST_TRIGGER_KC) == false);
    run_ms(3);
    CHECK(find_mod_since(tr, MOD_BIT_RALT) < 0);     /* 抬起释放 */
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(trace_last_empty());

    /* Mac：is_mac() == true -> cfg->mod_mac = KC_RGUI */
    reset();
    CHECK(press_cfg(TEST_TRIGGER_KC, &g_mac_cfg) == false);
    t0 = host_trace_len();
    run_ms(205);
    i = find_mod_since(t0, MOD_BIT_RGUI);
    printf("  Mac: RGUI 报告 index=%d mode=%d trace=%d\n", i, kv_get_mode(), host_trace_len());
    CHECK(i >= 0);
    if (i >= 0) {
        print_report_at("  mac", i);
        CHECK(report_key_count(host_trace(i)) == 0);
    }
    CHECK(find_mod_since(t0, MOD_BIT_RALT) < 0); /* 不是 Win 修饰键 */
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    tr = host_trace_len();
    CHECK(release_cfg(TEST_TRIGGER_KC, &g_mac_cfg) == false);
    run_ms(3);
    CHECK(find_mod_since(tr, MOD_BIT_RGUI) < 0);
    CHECK(trace_last_empty());

    t_end();
}

/* ======================================================================== */
/* §8.3 h/j/k/l -> 指针                                                      */
/* ======================================================================== */
static void test_8_3_hjkl(void) {
    static const struct {
        uint16_t phys;
        uint8_t  axis;
        const char *name;
    } map[] = {
        {KC_H, MS_LEFT, "h/左"},
        {KC_J, MS_DOWN, "j/下"},
        {KC_K, MS_UP,   "k/上"},
        {KC_L, MS_RGHT, "l/右"},
    };

    t_begin("§8.3 鼠标模式内 h/j/k/l -> 指针 左/下/上/右");
    reset();
    enter_mouse();

    int seen = 0;
    for (unsigned m = 0; m < sizeof(map) / sizeof(map[0]); m++) {
        int t0 = host_trace_len();
        CHECK(press(map[m].phys) == false); /* 鼠标层消费 press */
        run_ms(2);
        int idx = find_key_since(t0, map[m].axis);
        printf("  %s: axis=0x%02x index=%d mode=%d\n", map[m].name, map[m].axis, idx,
               kv_get_mode());
        CHECK(idx >= 0);
        if (idx >= 0) {
            seen++;
            print_report_at("  move", idx);
            CHECK(report_key_count(host_trace(idx)) == 1); /* 只发指针键 */
            CHECK(!report_has_key(host_trace(idx), (uint8_t)map[m].phys)); /* 字母不漏 */
        }
        CHECK(!has_key_since(t0, (uint8_t)map[m].phys));
        CHECK(kv_get_mode() == KV_MODE_MOUSE);

        int tr = host_trace_len();
        CHECK(release(map[m].phys) == false);
        run_ms(2);
        CHECK(find_key_since(tr, map[m].axis) < 0); /* 抬起释放指针键 */
        CHECK(kv_get_mode() == KV_MODE_MOUSE);
    }
    CHECK(seen == 4);

    t_end();
}

/* ======================================================================== */
/* §8.4 Space：长按左键拖拽 / 短按左键单击                                    */
/* ======================================================================== */
static void test_8_4_space(void) {
    t_begin("§8.4 Space 长按左键拖拽 / 短按左键单击");
    reset();
    enter_mouse();

    /* 长按：阈值前不按，达到 hold_ms 后按住 MS_BTN1（拖拽）。 */
    int t0 = host_trace_len();
    CHECK(press(KC_SPC) == false);
    run_ms(100);
    CHECK(find_key_since(t0, MS_BTN1) < 0); /* < 200ms：还没按住 */
    run_ms(110);                            /* 累计 210ms */
    int idx = find_key_since(t0, MS_BTN1);
    printf("  Space 长按: BTN1 index=%d 报告数=%d mode=%d\n", idx,
           count_key_since(t0, MS_BTN1), kv_get_mode());
    CHECK(idx >= 0);
    CHECK(count_key_since(t0, MS_BTN1) == 1); /* 只注册一次，持续按住 */
    CHECK(count_key_since(t0, MS_BTN2) == 0);
    CHECK(kv_get_mode() == KV_MODE_MOUSE);
    int tr = host_trace_len();
    CHECK(release(KC_SPC) == false);
    run_ms(3);
    CHECK(find_key_since(tr, MS_BTN1) < 0); /* 拖拽结束释放 */
    CHECK(kv_get_mode() == KV_MODE_MOUSE);

    /* 短按：按下后 < hold_ms 抬起 = 左键单击（宿主看到按下报告 + 释放报告）。 */
    int ts = host_trace_len();
    CHECK(press(KC_SPC) == false);
    run_ms(30);
    CHECK(release(KC_SPC) == false);
    run_ms(3);
    int click = find_key_since(ts, MS_BTN1);
    printf("  Space 短按: BTN1 index=%d 报告数=%d waited=%u\n", click,
           count_key_since(ts, MS_BTN1), (unsigned)host_waited_ms());
    CHECK(click >= 0);                       /* 宿主确实看到按下 */
    CHECK(count_key_since(ts, MS_BTN1) == 1); /* 单击只有一次按下 */
    CHECK(trace_last_empty());               /* 且已释放，不卡键 */
    CHECK(kv_get_mode() == KV_MODE_MOUSE);

    t_end();
}

/* ======================================================================== */
/* §8.5 Enter：鼠标键单击                                                    */
/* ======================================================================== */
static void test_8_5_enter(void) {
    t_begin("§8.5 Enter -> 鼠标键单击（readme：右键 MS_BTN2）");
    /* ★ 任务书字面写“Enter 左键单击”，readme §8 / design §4.9 写“Enter=右键”。
     *   规格书是功能要求的权威，这里按 MS_BTN2 断言；差异记录在输出/报告里。 */
    reset();
    enter_mouse();

    int t0 = host_trace_len();
    CHECK(press(KC_ENT) == false);
    run_ms(2);
    int idx = find_key_since(t0, MS_BTN2);
    printf("  Enter: BTN2 index=%d BTN1=%d mode=%d\n", idx, find_key_since(t0, MS_BTN1),
           kv_get_mode());
    CHECK(idx >= 0);
    CHECK(count_key_since(t0, MS_BTN2) == 1); /* 单击：一次按下 */
    CHECK(find_key_since(t0, MS_BTN1) < 0);   /* 左键没有被误按（与任务书字面不符） */
    CHECK(kv_get_mode() == KV_MODE_MOUSE);

    int tr = host_trace_len();
    CHECK(release(KC_ENT) == false);
    run_ms(3);
    CHECK(find_key_since(tr, MS_BTN2) < 0); /* 抬起释放 */
    CHECK(trace_last_empty());

    t_end();
}

/* ======================================================================== */
/* §9.0 裸 Caps 单击：无效果（“长按才形成模式”的反面）                        */
/* ======================================================================== */
static void test_9_0_caps_bare_tap(void) {
    t_begin("§9.0 裸 Caps 单击 -> 无任何效果");
    reset();
    int t0 = host_trace_len();
    CHECK(press(KC_CAPS) == false);
    run_ms(5); /* 未夹其它键 */
    CHECK(host_trace_len() == t0); /* 进模式本身不输出键 */
    CHECK(release(KC_CAPS) == false);
    run_ms(3);
    printf("  Caps 单击: trace=%d mode=%d enabled=%d\n", host_trace_len(), kv_get_mode(),
           kv_vim_enabled());
    CHECK(host_trace_len() == t0); /* 撤销进入，不误发键 */
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(kv_vim_enabled());
    t_end();
}

/* ======================================================================== */
/* §9.1 Caps 按下即进模式：1..0/-/= -> F1..F12（不带 Ctrl）                  */
/* ======================================================================== */
static void test_9_1_caps_fkeys(void) {
    static const uint16_t digits[12] = {KC_1, KC_2, KC_3, KC_4, KC_5, KC_6,
                                        KC_7, KC_8, KC_9, KC_0, KC_MINS, KC_EQL};
    static const uint16_t fkeys[12]  = {KC_F1, KC_F2, KC_F3, KC_F4,  KC_F5,  KC_F6,
                                        KC_F7, KC_F8, KC_F9, KC_F10, KC_F11, KC_F12};

    t_begin("§9.1 Caps 按下即进模式：1..0/-/= -> F1..F12（不带 Ctrl）");
    reset();
    int t0 = host_trace_len();
    CHECK(press(KC_CAPS) == false);
    run_ms(2);
    CHECK(kv_get_mode() == KV_MODE_INSERT); /* Caps 模式不改 vim 模式 */
    CHECK(host_trace_len() == t0);

    int seen = 0;
    for (int i = 0; i < 12; i++) {
        int ti = host_trace_len();
        /* 不 task、不等待：按下 Caps 后“立即”按 1（证明进入不等 hold_ms）。 */
        CHECK(press(digits[i]) == false);
        run_ms(2);
        int idx = find_key_since(ti, (uint8_t)fkeys[i]);
        if (idx >= 0) seen++;
        if (i == 0 || i == 11) {
            printf("  %s -> F%d: index=%d\n", i == 0 ? "1" : "=", i + 1, idx);
            if (idx >= 0) print_report_at("  fkey", idx);
        }
        CHECK(idx >= 0);
        CHECK(!has_key_since(ti, (uint8_t)digits[i])); /* 物理数字不漏 */
        if (idx >= 0) CHECK(!report_has_mod(host_trace(idx), MOD_MASK_CTRL)); /* 不带 Ctrl */
        CHECK(kv_get_mode() == KV_MODE_INSERT);

        int tr = host_trace_len();
        CHECK(release(digits[i]) == false);
        run_ms(2);
        CHECK(find_key_since(tr, (uint8_t)fkeys[i]) < 0);
    }
    CHECK(seen == 12);
    CHECK(!mod_seen_since(t0, MOD_MASK_CTRL)); /* 整段 F 区没有 Ctrl 报告 */

    int tr = host_trace_len();
    CHECK(release(KC_CAPS) == false);
    run_ms(3);
    printf("  退出: mode=%d enabled=%d trace=%d last_empty=%d\n", kv_get_mode(),
           kv_vim_enabled(), host_trace_len(), trace_last_empty());
    CHECK(kv_get_mode() == KV_MODE_INSERT); /* vim 开关/模式完全不变 */
    CHECK(kv_vim_enabled());
    CHECK(trace_last_empty());
    CHECK(find_key_since(tr, (uint8_t)KC_F1) < 0); /* 无残留 F 键 */

    t_end();
}

/* ======================================================================== */
/* §9.2 其余键 -> Ctrl+base（含 Esc；不触发 Esc 切换）                       */
/* ======================================================================== */
static void test_9_2_caps_ctrl_base(void) {
    static const struct {
        uint16_t kc;
        uint8_t  base;
        const char *name;
    } cases[] = {
        {KC_A, KC_A, "A"},
        {KC_SPC, KC_SPC, "Space"},
        {KC_ENT, KC_ENT, "Enter"},
        {KC_BSPC, KC_BSPC, "Backspace"},
        {KC_ESC, KC_ESC, "Esc"},
    };

    t_begin("§9.2 Caps 模式内其余键 -> Ctrl+base（Esc 不切换 vim 模式）");
    reset();
    CHECK(press(KC_CAPS) == false);
    run_ms(2);

    int seen = 0;
    for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        int t0 = host_trace_len();
        CHECK(press(cases[i].kc) == false);
        run_ms(2);
        int idx = find_mod_key_since(t0, MOD_BIT_LCTRL, cases[i].base);
        if (idx >= 0) seen++;
        printf("  Ctrl+%s: index=%d mode=%d\n", cases[i].name, idx, kv_get_mode());
        if (idx >= 0) print_report_at("  caps", idx);
        if (idx < 0) dump_trace_since("  Ctrl+base 段（宿主实际收到）", t0);
        CHECK(idx >= 0); /* 宿主收到同一份报告里的 Ctrl + base */
        CHECK(kv_get_mode() == KV_MODE_INSERT); /* 模式内键不进引擎 */

        int tr = host_trace_len();
        CHECK(release(cases[i].kc) == false);
        run_ms(2);
        CHECK(find_key_since(tr, cases[i].base) < 0); /* base 已释放 */
        CHECK(!mod_seen_since(tr, MOD_MASK_CTRL));    /* 最后一个非 F 键释放后 Ctrl 也释放 */
    }
    CHECK(seen == (int)(sizeof(cases) / sizeof(cases[0])));
    CHECK(kv_get_mode() == KV_MODE_INSERT); /* Esc 没有把 vim 切进 Normal */

    CHECK(release(KC_CAPS) == false);
    run_ms(3);
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(trace_last_empty());

    t_end();
}

/* ======================================================================== */
/* §9.3 松开 Caps 退出并恢复                                                 */
/* ======================================================================== */
static void test_9_3_caps_exit_restore(void) {
    t_begin("§9.3 松开 Caps -> 退出并恢复进入前模式，vim 开关不变");

    /* A) 从 NORMAL 进入；模式内按 A（Ctrl+A）后按住 A 直接松 Caps。
     *    本用例只验收“模式恢复”；“键是否全部释放”是 §9.4 的职责。
     *    （当前实现的 Ctrl+base 同帧缺陷会让宿主残留 Ctrl，见 §9.2，故这里
     *      不对宿主清零下断言，避免把两个缺陷混成一条。） */
    reset();
    kv_set_mode(KV_MODE_NORMAL);
    CHECK(press(KC_CAPS) == false);
    run_ms(2);
    CHECK(kv_get_mode() == KV_MODE_NORMAL); /* Caps 模式不改 vim 模式 */
    printf("  NORMAL 进入 Caps: mode=%d enabled=%d\n", kv_get_mode(), kv_vim_enabled());
    CHECK(press(KC_A) == false);
    run_ms(2);
    CHECK(kv_get_mode() == KV_MODE_NORMAL); /* 模式内键不进引擎 */
    CHECK(release(KC_CAPS) == false);       /* 按住 A 直接松 Caps */
    run_ms(3);
    printf("  NORMAL 退出: mode=%d enabled=%d\n", kv_get_mode(), kv_vim_enabled());
    CHECK(kv_get_mode() == KV_MODE_NORMAL); /* 恢复进入前模式 */
    CHECK(kv_vim_enabled());                /* vim 开关不变 */
    CHECK(release(KC_A) == false);          /* 模式外迟到抬起：配对表吞掉 */
    run_ms(2);
    CHECK(kv_get_mode() == KV_MODE_NORMAL);

    /* B) 从 INSERT 进入：模式内正常按/放 F1（单报告，不涉及 Ctrl 合成），
     *    再松 Caps -> 恢复 INSERT，普通键 Z 正常透传。 */
    reset();
    CHECK(press(KC_CAPS) == false);
    run_ms(2);
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(press(KC_1) == false); /* -> F1 */
    run_ms(2);
    CHECK(release(KC_1) == false);
    run_ms(2);
    CHECK(release(KC_CAPS) == false);
    run_ms(3);
    printf("  INSERT 退出: mode=%d enabled=%d\n", kv_get_mode(), kv_vim_enabled());
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(kv_vim_enabled());

    int t0 = host_trace_len();
    CHECK(press(KC_Z) == true); /* 退出后普通键透传 */
    run_ms(2);
    CHECK(find_key_since(t0, KC_Z) >= 0);
    CHECK(release(KC_Z) == true);
    run_ms(2);
    CHECK(kv_get_mode() == KV_MODE_INSERT);

    t_end();
}

/* ======================================================================== */
/* §9.4 退出防卡键：模式内注册过的键全部释放                                  */
/* ======================================================================== */
static void test_9_4_caps_force_release(void) {
    t_begin("§9.4 模式内按住 A/B/F1 直接松 Caps -> 全部释放（防卡键）");
    reset();
    CHECK(press(KC_CAPS) == false);
    run_ms(2);

    /* 三个键都按住：A、B 共享 Ctrl，F1 不参与 Ctrl 引用计数。 */
    CHECK(press(KC_A) == false);
    run_ms(2);
    CHECK(press(KC_B) == false);
    run_ms(2);
    CHECK(press(KC_1) == false); /* F1 */
    run_ms(2);

    const kbd_report_t *held = host_trace(host_trace_len() - 1);
    printf("  退出前最后报告:\n");
    print_report_at("  held", host_trace_len() - 1);
    CHECK(held != NULL);
    if (held) {
        CHECK(report_has_mod(held, MOD_BIT_LCTRL)); /* 合成 Ctrl 在位 */
        CHECK(report_has_key(held, KC_A));
        CHECK(report_has_key(held, KC_B));
        CHECK(report_has_key(held, KC_F1));
        CHECK(report_key_count(held) == 3);
    }

    int tr = host_trace_len();
    CHECK(release(KC_CAPS) == false); /* 三键都没抬，直接退出 */
    run_ms(3);
    printf("  退出后: last_empty=%d trace=%d mode=%d\n", trace_last_empty(), host_trace_len(),
           kv_get_mode());
    dump_trace_since("  退出后宿主实际收到", tr);
    CHECK(trace_last_empty());                 /* 宿主报告清零：没有卡键 */
    CHECK(find_key_since(tr, KC_A) < 0);
    CHECK(find_key_since(tr, KC_B) < 0);
    CHECK(find_key_since(tr, (uint8_t)KC_F1) < 0);
    CHECK(!mod_seen_since(tr, MOD_MASK_CTRL)); /* 合成 Ctrl 也释放 */
    CHECK(kv_get_mode() == KV_MODE_INSERT);

    /* 物理键迟到抬起：配对表吞掉，不能再向宿主发一次 key-up。 */
    int t2 = host_trace_len();
    CHECK(release(KC_A) == false);
    CHECK(release(KC_B) == false);
    CHECK(release(KC_1) == false);
    run_ms(3);
    CHECK(host_trace_len() == t2);
    CHECK(trace_last_empty());

    t_end();
}

/* ======================================================================== */
int main(void) {
    printf("== test_func_mouse_a: readme §8 鼠标 + §9 Caps 功能验收 ==\n");
    printf("host model: poll=1ms %s YIELD (host_trace)\n",
           HOST_WRITE_POLICY == HOST_KEEP_LAST ? "KEEP_LAST" : "KEEP_FIRST");

    test_8_1_trigger_tap();
    test_8_2_trigger_hold();
    test_8_3_hjkl();
    test_8_4_space();
    test_8_5_enter();
    test_9_0_caps_bare_tap();
    test_9_1_caps_fkeys();
    test_9_2_caps_ctrl_base();
    test_9_3_caps_exit_restore();
    test_9_4_caps_force_release();

    printf("\n== test_func_mouse_a: pass=%d fail=%d  (checks=%d failed=%d) ==\n",
           g_tests - g_test_fail, g_test_fail, g_checks, g_check_fail);
    return g_test_fail ? 1 : 0;
}
