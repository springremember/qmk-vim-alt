/* test_func_mouse_b.c — 功能测试：readme §8「鼠标模式」+ §9「Caps 长按模式」。
 *
 * 独立功能测试（不参考其它测试实现），全部宿主侧结论用 host_trace 断言：
 *   - §8：右 Alt / cfg->trigger_kc 单击进/出 MOUSE；长按发 Win/Mac 修饰；
 *         h/j/k/l 指针；Space 长按左键拖拽；Enter 按键单击（§8 = 右键）。
 *   - §9：Caps 按下即进 Caps 模式；1..0/-/= -> F1..F12（不带 Ctrl）；
 *         其余键 -> Ctrl+base（含 Esc -> Ctrl+Esc，不触发 vim Esc 切换）；
 *         松开 Caps 退出并恢复；退出时反注册模式内发出的全部键/Ctrl（防卡键）。
 *
 * 只写测试，不改产品代码。编译（由任务给定）：
 *   cd engine && cc -std=c11 -O2 -Iinclude -Isrc -DKV_HOST_FRAME_MODEL \
 *      -DVIM_TAP_GAP_MS=15 -DQMK_KEYBOARD_H='"qmk_stub.h"' -Itest/glue \
 *      -I/tmp/gluework -o /tmp/t_mouse_b src/ *.c ../qmk/vim_glue.c \
 *      ../qmk/vim_keymap_common.c test/glue/host_frame.c \
 *      test/glue/test_func_mouse_b.c
 *
 * 证据口径：host_trace 里真正到达宿主的报告（mods + 6KRO keys）。默认用
 * 最严格宿主模型：1ms 轮询 + 单槽端点 KEEP_FIRST（见 test/glue/host_frame.h，
 * 同一次 poll 窗口里第二份报告会被丢弃）。逐事件推进，因此能暴露「同一 key
 * event 里连发多份报告」的帧塌缩（D30 同类）。
 *
 * 宽松对照：编译时加 -DHOST_WRITE_POLICY=HOST_KEEP_LAST 可让同一次 poll
 * 窗口里最后的报告获胜，用来区分「映射逻辑缺失」与「报告帧构造问题」。
 */
#include <stdio.h>
#include <string.h>

#include "qmk_stub.h"
#include "host_frame.h"
#include "qmk-vim-fn/engine/include/kv.h"
#include "qmk-vim-fn/qmk/vim_glue.h"
#include "qmk-vim-fn/qmk/vim_keymap_common.h"

/* host_frame.c 只 extern 声明；本 TU 必须且只能定义一份。 */
layer_state_t layer_state         = 0;
layer_state_t default_layer_state = 0;

/* ==========================================================================
 * 结果记账
 * ========================================================================== */
static int g_pass, g_fail;
static int g_cases_pass, g_cases_fail;

static const char *g_case_id;
static const char *g_case_title;
static int         g_case_fail;

static const char *g_missing[32];
static int         g_missing_n;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (cond) {                                                          \
            g_pass++;                                                        \
        } else {                                                             \
            g_fail++;                                                        \
            g_case_fail++;                                                   \
            printf("       CHECK FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); \
        }                                                                    \
    } while (0)

#define EVID(...)                                                            \
    do {                                                                     \
        printf("       · ");                                                 \
        printf(__VA_ARGS__);                                                 \
        printf("\n");                                                        \
    } while (0)

static void case_begin(const char *id, const char *title) {
    g_case_id    = id;
    g_case_title = title;
    g_case_fail  = 0;
    printf("\n[ RUN ] %s  %s\n", id, title);
}

static void case_end(void) {
    if (g_case_fail == 0) {
        g_cases_pass++;
        printf("[PASS] %s  %s\n", g_case_id, g_case_title);
    } else {
        g_cases_fail++;
        printf("[FAIL] %s  %s  (%d check(s) failed)\n", g_case_id, g_case_title, g_case_fail);
        if (g_missing_n < (int)(sizeof(g_missing) / sizeof(g_missing[0])))
            g_missing[g_missing_n++] = g_case_title;
    }
    g_case_id = NULL;
}

/* ==========================================================================
 * 测试配置 / 宿主驱动
 * ========================================================================== */
/* §8 的触发键就是右 Alt；mod_win/mod_mac 按 design §4.9 取 KC_RALT/KC_RGUI。
 * 测试用 is_mac 回调切换平台，验证「长按发 Win/Mac 修饰」的平台选择。 */
#ifndef HOST_WRITE_POLICY
#define HOST_WRITE_POLICY HOST_KEEP_FIRST
#endif

#define TRIGGER_KC KC_RALT

static bool s_is_mac;
static bool cfg_is_mac(void) { return s_is_mac; }

static vim_cfg_t g_cfg;

static void cfg_reset(void) {
    g_cfg = (vim_cfg_t){
        .fn_layer           = 4,
        /* 0xFF = 不使用 QMK 模式层（保持引擎状态机路径，功能测试直接喂物理键）。 */
        .normal_layer       = 0xFF,
        .visual_layer       = 0xFF,
        .mouse_layer        = 0xFF,
        .shift_layer        = 0xFF,
        .ctrl_layer         = 0xFF,
        .trigger_kc         = TRIGGER_KC,
        .mod_win            = KC_RALT, /* design §4.9：长按 = RAlt */
        .mod_mac            = KC_RGUI, /* Mac 平台 = 右 Command */
        .is_mac             = cfg_is_mac,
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
}

/* 推进虚拟毫秒，并像 matrix_scan() 一样每个 ms 调一次共享层 task()。 */
static void host_tick(uint32_t ms) {
    for (uint32_t i = 0; i < ms; i++) {
        host_advance_1ms();
        vim_keymap_common_task(host_now_ms());
    }
}

/* 喂一个物理按下/抬起。pipeline 放行的键由「QMK」注册（与真实键盘一致），
 * 被共享层消费的键不再注册到宿主。 */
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

/* 一次物理点击：按下后留出采样时间，再抬起。 */
static void tap_key(uint16_t kc) {
    press(kc);
    host_tick(3);
    release(kc);
    host_tick(3);
}

/* 每个用例从干净状态开始：清引擎/共享层状态 + 清宿主报告状态与 trace。 */
static void env_reset(bool mac) {
    layer_state         = 0;
    default_layer_state = 0;
    s_is_mac            = mac;
    cfg_reset();
    vim_keymap_common_init(); /* kv_init + kv_enable + INSERT；清 mouse/Caps/配对表 */
    host_reset(1, HOST_WRITE_POLICY, HOST_WAIT_YIELD);
    host_tick(10); /* 让 16 位计时器避开 0 守卫 */
}

/* ==========================================================================
 * host_trace 查询
 * ========================================================================== */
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

static int trace_has_key_from(int from, uint16_t kc) {
    for (int i = from; i < host_trace_len(); i++)
        if (report_has_key(host_trace(i), (uint8_t)kc)) return 1;
    return 0;
}

static int trace_key_count_from(int from, uint16_t kc) {
    int n = 0;
    for (int i = from; i < host_trace_len(); i++)
        if (report_has_key(host_trace(i), (uint8_t)kc)) n++;
    return n;
}

/* 第一条含 kc 的报告下标；mods_out 返回该报告的修饰位。 */
static int trace_first_key_from(int from, uint16_t kc, uint8_t *mods_out) {
    for (int i = from; i < host_trace_len(); i++) {
        const kbd_report_t *r = host_trace(i);
        if (report_has_key(r, (uint8_t)kc)) {
            if (mods_out) *mods_out = r->mods;
            return i;
        }
    }
    return -1;
}

static int trace_has_mod_from(int from, uint8_t mod_bit) {
    for (int i = from; i < host_trace_len(); i++)
        if ((host_trace(i)->mods & mod_bit) != 0) return 1;
    return 0;
}

static int last_is_empty(void) {
    int n = host_trace_len();
    return n > 0 && report_is_empty(host_trace(n - 1));
}

/* 从 from 起是否存在一帧同时含 a、b（不看修饰位）。 */
static int trace_has_pair_from(int from, uint16_t a, uint16_t b) {
    for (int i = from; i < host_trace_len(); i++) {
        const kbd_report_t *r = host_trace(i);
        if (report_has_key(r, (uint8_t)a) && report_has_key(r, (uint8_t)b)) return 1;
    }
    return 0;
}

/* from 起的每一帧都不含 kc。 */
static int trace_no_key_from(int from, uint16_t kc) {
    return !trace_has_key_from(from, kc);
}

static void ev_trace(const char *label) {
    int n = host_trace_len();
    printf("       · %s: trace=%d", label, n);
    if (n > 0) {
        const kbd_report_t *r = host_trace(n - 1);
        printf("  last{mods=%02X keys=%02X,%02X,%02X,%02X,%02X,%02X}", r->mods,
               r->keys[0], r->keys[1], r->keys[2], r->keys[3], r->keys[4], r->keys[5]);
    }
    printf("\n");
}

/* ==========================================================================
 * §8 鼠标模式
 * ========================================================================== */

/* M1 — trigger 单击进/出 MOUSE；进出本身不输出键；模式外 h 不再是指针。 */
static void test_m1_trigger_tap_toggle(void) {
    case_begin("M1", "§8 trigger 单击进/出 MOUSE（进出不输出键）");
    env_reset(false);

    int mark = host_trace_len();
    tap_key(TRIGGER_KC);
    EVID("right-Alt tap: mode=%d, new host reports=%d", (int)kv_get_mode(),
         host_trace_len() - mark);
    CHECK(kv_get_mode() == KV_MODE_MOUSE);
    CHECK(host_trace_len() == mark); /* §8：短按不输出键 */
    CHECK(host_trace_len() == 0);

    /* MOUSE 内 h = 指针左移（MS_LEFT），而不是字母 H。 */
    mark = host_trace_len();
    press(KC_H);
    host_tick(5);
    uint8_t mods = 0xFF;
    int     idx  = trace_first_key_from(mark, MS_LEFT, &mods);
    EVID("in MOUSE: h -> MS_LEFT seen=%d mods=%02X, plain-H=%d", idx >= 0, mods,
         trace_has_key_from(mark, KC_H));
    CHECK(idx >= 0);
    CHECK(mods == 0);
    CHECK(trace_no_key_from(mark, KC_H));
    release(KC_H);
    host_tick(5);
    CHECK(kv_get_mode() == KV_MODE_MOUSE);
    CHECK(last_is_empty());

    /* 再单击 trigger：退出，回到 INSERT。 */
    mark = host_trace_len();
    tap_key(TRIGGER_KC);
    EVID("exit tap: mode=%d (expected INSERT=%d), new reports=%d", (int)kv_get_mode(),
         (int)KV_MODE_INSERT, host_trace_len() - mark);
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(host_trace_len() == mark); /* 退出同样不输出键 */

    /* 模式外 h = 普通字母 H（Insert 透传）。 */
    mark = host_trace_len();
    press(KC_H);
    host_tick(5);
    EVID("after exit in INSERT: h -> plain H=%d, MS_LEFT=%d", trace_has_key_from(mark, KC_H),
         trace_has_key_from(mark, MS_LEFT));
    CHECK(trace_has_key_from(mark, KC_H));
    CHECK(trace_no_key_from(mark, MS_LEFT));
    release(KC_H);
    host_tick(5);
    CHECK(last_is_empty());
    case_end();
}

/* M2 — 退出后回到「进入前模式」：从 NORMAL 进入，退出后 h 仍是 vim 左移命令。 */
static void test_m2_exit_restores_entry_mode(void) {
    case_begin("M2", "§8 退出 MOUSE 回到进入前模式（NORMAL 进入 -> NORMAL 退出）");
    env_reset(false);
    kv_set_mode(KV_MODE_NORMAL);

    tap_key(TRIGGER_KC);
    CHECK(kv_get_mode() == KV_MODE_MOUSE);
    tap_key(TRIGGER_KC);
    EVID("entry=NORMAL -> exit mode=%d (expected NORMAL=%d)", (int)kv_get_mode(),
         (int)KV_MODE_NORMAL);
    CHECK(kv_get_mode() == KV_MODE_NORMAL);

    int mark = host_trace_len();
    press(KC_H);
    host_tick(100); /* NORMAL h 由引擎 tap 成 LEFT（非阻塞发射队列） */
    release(KC_H);
    host_tick(50);
    EVID("NORMAL h after exit: KC_LEFT=%d plain-H=%d MS_LEFT=%d", trace_has_key_from(mark, KC_LEFT),
         trace_has_key_from(mark, KC_H), trace_has_key_from(mark, MS_LEFT));
    CHECK(trace_has_key_from(mark, KC_LEFT));
    CHECK(trace_no_key_from(mark, KC_H));
    CHECK(trace_no_key_from(mark, MS_LEFT));
    CHECK(last_is_empty());
    case_end();
}

/* M3/M4 — 长按 trigger：200ms 阈值后才发 Win/Mac 修饰；不进入 MOUSE、不发字母。 */
static void test_m3_trigger_longpress_win(void) {
    case_begin("M3", "§8 长按 trigger 发 Win 修饰（Win 平台，200ms 阈值）");
    env_reset(false);

    int mark = host_trace_len();
    press(TRIGGER_KC);
    host_tick(150); /* 阈值前 */
    EVID("hold 150ms: mode=%d, mods seen=%d, reports=%d", (int)kv_get_mode(),
         trace_has_mod_from(mark, MOD_BIT(KC_RALT)), host_trace_len() - mark);
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(trace_has_mod_from(mark, MOD_BIT(KC_RALT)) == 0);
    CHECK(host_trace_len() == mark);

    host_tick(100); /* 累计 250ms >= hold_ms(200) */
    int mod_seen = trace_has_mod_from(mark, MOD_BIT(KC_RALT));
    EVID("hold 250ms: Win/RAlt mod seen=%d, mode=%d", mod_seen, (int)kv_get_mode());
    CHECK(mod_seen == 1);
    CHECK(kv_get_mode() == KV_MODE_INSERT); /* 长按不是单击，不切换 MOUSE */

    /* 长按期间宿主只看到修饰，没有任何键码。 */
    int any_key = 0;
    for (int i = mark; i < host_trace_len(); i++)
        for (int k = 0; k < 6; k++)
            if (host_trace(i)->keys[k]) any_key = 1;
    CHECK(any_key == 0);

    release(TRIGGER_KC);
    host_tick(5);
    EVID("release: last empty=%d", last_is_empty());
    CHECK(last_is_empty());
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(trace_no_key_from(mark, 0x04)); /* 没有把字母 A 之类发出去 */
    case_end();
}

static void test_m4_trigger_longpress_mac(void) {
    case_begin("M4", "§8 长按 trigger 发 Mac 修饰（Mac 平台 -> RGUI/右 Command）");
    env_reset(true);

    int mark = host_trace_len();
    press(TRIGGER_KC);
    host_tick(250);
    uint8_t want = MOD_BIT(KC_RGUI);
    int     mac_mod = trace_has_mod_from(mark, want);
    int     win_mod = trace_has_mod_from(mark, MOD_BIT(KC_RALT));
    EVID("hold 250ms mac: RGUI=%d RALT=%d mode=%d", mac_mod, win_mod, (int)kv_get_mode());
    CHECK(mac_mod == 1);
    CHECK(win_mod == 0);
    CHECK(kv_get_mode() == KV_MODE_INSERT);

    release(TRIGGER_KC);
    host_tick(5);
    CHECK(last_is_empty());
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    case_end();
}

/* M5 — h/j/k/l 指针四向；同时不得把字母发给宿主。 */
static void test_m5_pointer_hjkl(void) {
    case_begin("M5", "§8 MOUSE 内 h/j/k/l -> 指针 左/下/上/右");
    env_reset(false);
    tap_key(TRIGGER_KC);
    CHECK(kv_get_mode() == KV_MODE_MOUSE);

    static const uint16_t move[] = {KC_H, KC_J, KC_K, KC_L};
    static const uint16_t axis[] = {MS_LEFT, MS_DOWN, MS_UP, MS_RGHT};
    for (int i = 0; i < 4; i++) {
        int     mark = host_trace_len();
        uint8_t mods = 0xFF;
        press(move[i]);
        host_tick(5);
        int idx = trace_first_key_from(mark, axis[i], &mods);
        EVID("%c -> MS_%s(0x%02X) seen=%d mods=%02X plain-letter=%d", "hjkl"[i],
             (const char *[]){"LEFT", "DOWN", "UP", "RGHT"}[i], axis[i], idx >= 0, mods,
             trace_has_key_from(mark, move[i]));
        CHECK(idx >= 0);
        CHECK(mods == 0);
        CHECK(trace_no_key_from(mark, move[i]));
        release(move[i]);
        host_tick(5);
        CHECK(kv_get_mode() == KV_MODE_MOUSE);
        CHECK(last_is_empty());
    }
    case_end();
}

/* M6（§8 附加覆盖）— Shift 不退出 MOUSE；Shift+J/K = 滚轮下/上。 */
static void test_m6_wheel_shift(void) {
    case_begin("M6", "§8 MOUSE 内 Shift 不退出 + Shift+J/K -> 滚轮下/上");
    env_reset(false);
    tap_key(TRIGGER_KC);
    CHECK(kv_get_mode() == KV_MODE_MOUSE);

    press(KC_LSFT);
    host_tick(3);
    CHECK(kv_get_mode() == KV_MODE_MOUSE); /* Shift 按下不退出 */

    int     mark = host_trace_len();
    uint8_t mods = 0xFF;
    press(KC_J);
    host_tick(5);
    int idx = trace_first_key_from(mark, MS_WHLD, &mods);
    EVID("Shift+J -> MS_WHLD seen=%d mods=%02X (pointer MS_DOWN=%d)", idx >= 0, mods,
         trace_has_key_from(mark, MS_DOWN));
    CHECK(idx >= 0);
    CHECK(mods == 0);
    CHECK(trace_no_key_from(mark, MS_DOWN));
    release(KC_J);
    host_tick(5);

    mark = host_trace_len();
    press(KC_K);
    host_tick(5);
    idx = trace_first_key_from(mark, MS_WHLU, &mods);
    EVID("Shift+K -> MS_WHLU seen=%d mods=%02X (pointer MS_UP=%d)", idx >= 0, mods,
         trace_has_key_from(mark, MS_UP));
    CHECK(idx >= 0);
    CHECK(mods == 0);
    CHECK(trace_no_key_from(mark, MS_UP));
    release(KC_K);
    host_tick(5);

    release(KC_LSFT);
    host_tick(5);
    CHECK(kv_get_mode() == KV_MODE_MOUSE);
    CHECK(last_is_empty());
    case_end();
}

/* M7 — Space：短按 = 左键单击；长按 >=200ms = 左键按住（可拖动指针）。 */
static void test_m7_space_click_and_drag(void) {
    case_begin("M7", "§8 MOUSE 内 Space 短按左键单击 / 长按左键拖拽");
    env_reset(false);
    tap_key(TRIGGER_KC);
    CHECK(kv_get_mode() == KV_MODE_MOUSE);

    /* 短按：按下 <200ms 抬起 -> 一次 MS_BTN1 单击（按下+抬起都被宿主看到）。 */
    int mark = host_trace_len();
    press(KC_SPC);
    host_tick(20);
    release(KC_SPC);
    host_tick(20);
    int click_down = trace_key_count_from(mark, MS_BTN1);
    EVID("short Space: BTN1 reports=%d, last empty=%d, mode=%d", click_down, last_is_empty(),
         (int)kv_get_mode());
    CHECK(click_down >= 1);
    CHECK(last_is_empty());
    CHECK(kv_get_mode() == KV_MODE_MOUSE);

    /* 长按：>=200ms 由 task() 按住 MS_BTN1；再按 h 应该是「拖动」。 */
    mark = host_trace_len();
    press(KC_SPC);
    host_tick(250);
    int held = 0;
    for (int i = mark; i < host_trace_len(); i++)
        if (report_has_key(host_trace(i), (uint8_t)MS_BTN1)) held = 1;
    EVID("long Space 250ms: BTN1 held=%d, mode=%d", held, (int)kv_get_mode());
    CHECK(held == 1);
    CHECK(kv_get_mode() == KV_MODE_MOUSE);

    int drag_mark = host_trace_len();
    press(KC_H);
    host_tick(5);
    int drag = trace_has_pair_from(drag_mark, MS_BTN1, MS_LEFT);
    EVID("drag frame: {BTN1,MS_LEFT} together=%d", drag);
    CHECK(drag == 1);

    release(KC_H);
    host_tick(5);
    CHECK(last_is_empty() == 0); /* 拖动期间左键仍按住 */
    CHECK(report_has_key(host_trace(host_trace_len() - 1), (uint8_t)MS_BTN1));
    CHECK(!report_has_key(host_trace(host_trace_len() - 1), (uint8_t)MS_LEFT));

    release(KC_SPC);
    host_tick(5);
    EVID("release Space: last empty=%d", last_is_empty());
    CHECK(last_is_empty());
    CHECK(kv_get_mode() == KV_MODE_MOUSE);
    case_end();
}

/* M8 — Enter：§8 表 = 右键（MS_BTN2），按住直到 release。
 * 任务描述里写的是「Enter 左键单击」，与权威规格 §8 / design §4.9 冲突；
 * 这里按 §8 判定（并显式断言不是 MS_BTN1），冲突在报告里单独记录。 */
static void test_m8_enter_button(void) {
    case_begin("M8", "§8 MOUSE 内 Enter -> 右键单击（MS_BTN2；任务文字写左键，与 §8 冲突）");
    env_reset(false);
    tap_key(TRIGGER_KC);
    CHECK(kv_get_mode() == KV_MODE_MOUSE);

    int mark = host_trace_len();
    press(KC_ENT);
    host_tick(5);
    uint8_t mods = 0xFF;
    int     idx  = trace_first_key_from(mark, MS_BTN2, &mods);
    EVID("Enter press: MS_BTN2 seen=%d mods=%02X, MS_BTN1 seen=%d", idx >= 0, mods,
         trace_has_key_from(mark, MS_BTN1));
    CHECK(idx >= 0);
    CHECK(mods == 0);
    CHECK(trace_no_key_from(mark, MS_BTN1)); /* 不是左键 */

    release(KC_ENT);
    host_tick(5);
    EVID("Enter release: last empty=%d, mode=%d", last_is_empty(), (int)kv_get_mode());
    CHECK(last_is_empty());
    CHECK(kv_get_mode() == KV_MODE_MOUSE);
    EVID("NOTE: readme §8/design §4.9 规定 Enter=右键(MS_BTN2)；任务文字「左键」与规格冲突，"
         "实现符合 §8。");
    case_end();
}

/* M9（§8 附加覆盖）— Ctrl/Alt/GUI 按下即退出 MOUSE，并强制释放按住的指针/鼠标键。 */
static void test_m9_ctrl_exit_forces_release(void) {
    case_begin("M9", "§8 Ctrl 按下退出 MOUSE 并强制释放按住的指针键（回原模式）");
    env_reset(false);
    tap_key(TRIGGER_KC);
    CHECK(kv_get_mode() == KV_MODE_MOUSE);

    /* 先按住指针，然后按 Ctrl：退出必须先反注册 MS_LEFT。 */
    press(KC_H);
    host_tick(5);
    int mark = host_trace_len();
    press(KC_LCTL);
    host_tick(5);
    const kbd_report_t *last = host_trace(host_trace_len() - 1);
    EVID("Ctrl press: mode=%d, last{mods=%02X MS_LEFT=%d}", (int)kv_get_mode(), last->mods,
         report_has_key(last, (uint8_t)MS_LEFT));
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK((last->mods & MOD_BIT(KC_LCTL)) != 0); /* Ctrl 被重新识别并透传 */
    CHECK(!report_has_key(last, (uint8_t)MS_LEFT)); /* 指针键已被强制释放 */

    release(KC_LCTL);
    host_tick(5);
    CHECK(last_is_empty());
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    (void)mark;
    case_end();
}

/* ==========================================================================
 * §9 Caps 长按模式
 * ========================================================================== */

/* C1 — Caps 按下即进入（不等 200ms）；1 -> F1 且不带 Ctrl；松开退出且 vim 状态不变。 */
static void test_c1_caps_immediate_enter(void) {
    case_begin("C1", "§9 Caps 按下立即进入（0ms，不等 200ms），1 -> F1 无 Ctrl");
    env_reset(false);
    CHECK(kv_vim_enabled() == true);
    CHECK(kv_get_mode() == KV_MODE_INSERT);

    int mark = host_trace_len();
    press(KC_CAPS); /* 不推进时间：模式必须在按下瞬间生效 */
    CHECK(kv_get_mode() == KV_MODE_INSERT); /* Caps 模式不是 vim 模式 */
    press(KC_1); /* 同一毫秒内按 1 */
    host_tick(3);
    uint8_t mods = 0xFF;
    int     idx  = trace_first_key_from(mark, KC_F1, &mods);
    EVID("Caps press + 1 at t=%ums (0ms after): F1 seen=%d mods=%02X, plain-1=%d, Ctrl=%d",
         (unsigned)host_now_ms(), idx >= 0, mods, trace_has_key_from(mark, KC_1),
         trace_has_mod_from(mark, MOD_BIT(KC_LCTL)));
    CHECK(idx >= 0);
    CHECK(mods == 0); /* F 键不带 Ctrl */
    CHECK(trace_no_key_from(mark, KC_1));
    CHECK(!trace_has_mod_from(mark, MOD_BIT(KC_LCTL)));

    release(KC_1);
    host_tick(3);
    release(KC_CAPS);
    host_tick(3);
    EVID("after release Caps: mode=%d enabled=%d last empty=%d", (int)kv_get_mode(),
         kv_vim_enabled(), last_is_empty());
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(kv_vim_enabled() == true);
    CHECK(last_is_empty());
    case_end();
}

/* C2 — 完整 F 区映射：1..0 - = -> F1..F12，逐键一次单击，均不带 Ctrl。 */
static void test_c2_full_fkey_mapping(void) {
    case_begin("C2", "§9 Caps 模式 1..0/-/= -> F1..F12（12 键全覆盖，不带 Ctrl）");
    env_reset(false);
    press(KC_CAPS); /* 整个用例保持在 Caps 模式内 */

    static const uint16_t src[] = {KC_1, KC_2, KC_3, KC_4, KC_5, KC_6,
                                   KC_7, KC_8, KC_9, KC_0, KC_MINS, KC_EQL};
    static const uint16_t dst[] = {KC_F1, KC_F2, KC_F3, KC_F4, KC_F5,  KC_F6,
                                   KC_F7, KC_F8, KC_F9, KC_F10, KC_F11, KC_F12};
    int ok = 0;
    for (int i = 0; i < 12; i++) {
        int     mark = host_trace_len();
        uint8_t mods = 0xFF;
        press(src[i]);
        host_tick(3);
        int idx = trace_first_key_from(mark, dst[i], &mods);
        if (idx >= 0 && mods == 0 && trace_no_key_from(mark, src[i]) &&
            !trace_has_mod_from(mark, MOD_BIT(KC_LCTL))) {
            ok++;
        } else {
            EVID("MAPPING FAIL %02X -> F%d: seen=%d mods=%02X plain-src=%d", src[i], i + 1,
                 idx >= 0, mods, trace_has_key_from(mark, src[i]));
        }
        release(src[i]);
        host_tick(3);
        CHECK(last_is_empty());
    }
    EVID("F-row mappings OK: %d/12", ok);
    CHECK(ok == 12);

    release(KC_CAPS);
    host_tick(3);
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(kv_vim_enabled() == true);
    CHECK(last_is_empty());
    case_end();
}

/* C3 — 其余键 = Ctrl+base：字母/符号/Tab/Backspace/Space/Enter 逐个验证。 */
static void test_c3_ctrl_base_mapping(void) {
    case_begin("C3", "§9 Caps 模式其余键 -> Ctrl+base");
    env_reset(false);
    press(KC_CAPS);

    static const uint16_t keys[] = {KC_A, KC_C, KC_SLSH, KC_TAB, KC_BSPC, KC_SPC, KC_ENT};
    static const char    *name[] = {"a", "c", "/", "Tab", "Bksp", "Space", "Enter"};
    int ok = 0;
    for (unsigned i = 0; i < sizeof(keys) / sizeof(keys[0]); i++) {
        int     mark = host_trace_len();
        uint8_t mods = 0xFF;
        press(keys[i]);
        host_tick(3);
        int idx      = trace_first_key_from(mark, keys[i], &mods);
        int ctrl_ok  = (idx >= 0) && ((mods & MOD_BIT(KC_LCTL)) != 0);
        int f1_leak  = trace_has_key_from(mark, KC_F1);
        int good     = (idx >= 0) && ctrl_ok && !f1_leak;
        if (good) ok++;
        if (idx >= 0)
            EVID("Ctrl+%s: key seen=1 mods=%02X (Ctrl=%d), F1 leaked=%d", name[i], mods,
                 ctrl_ok, f1_leak);
        else
            EVID("Ctrl+%s: key NOT seen (host trace)%s", name[i],
                 last_is_empty() ? "" : " / 仍有残留键或修饰");
        CHECK(idx >= 0);
        CHECK(ctrl_ok);
        release(keys[i]);
        host_tick(3);
        CHECK(last_is_empty()); /* 最后一个非 F 键松开 => 合成 Ctrl 也释放 */
    }
    EVID("Ctrl+base mappings OK: %d/%d", ok, (int)(sizeof(keys) / sizeof(keys[0])));
    CHECK(ok == (int)(sizeof(keys) / sizeof(keys[0])));

    release(KC_CAPS);
    host_tick(3);
    CHECK(last_is_empty());
    case_end();
}

/* C4 — 模式内 Esc = Ctrl+Esc，不触发 vim 的 Esc 切换（NORMAL 仍是 NORMAL）。 */
static void test_c4_caps_esc_is_ctrl_esc(void) {
    case_begin("C4", "§9 Caps 模式内 Esc -> Ctrl+Esc，不触发 vim Esc 切换");
    env_reset(false);
    kv_set_mode(KV_MODE_NORMAL);
    press(KC_CAPS);
    CHECK(kv_get_mode() == KV_MODE_NORMAL); /* Caps 模式不改 vim 模式 */

    int     mark = host_trace_len();
    uint8_t mods = 0xFF;
    press(KC_ESC);
    host_tick(3);
    int idx     = trace_first_key_from(mark, KC_ESC, &mods);
    int ctrl_ok = (idx >= 0) && ((mods & MOD_BIT(KC_LCTL)) != 0);
    EVID("Esc in Caps mode: Ctrl+Esc seen=%d (%s), vim mode=%d", idx >= 0,
         idx >= 0 ? "ctrl bit checked" : "key lost at host", (int)kv_get_mode());
    CHECK(idx >= 0);
    CHECK(ctrl_ok);
    CHECK(kv_get_mode() == KV_MODE_NORMAL); /* 没有被 esc_process 切到 INSERT */

    release(KC_ESC);
    host_tick(3);
    CHECK(last_is_empty());
    release(KC_CAPS);
    host_tick(3);
    EVID("after Caps release: mode=%d (expected NORMAL), enabled=%d", (int)kv_get_mode(),
         kv_vim_enabled());
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    CHECK(kv_vim_enabled() == true);
    CHECK(last_is_empty());
    case_end();
}

/* C5 — 合成 Ctrl 引用计数：重叠按多个非 F 键时 Ctrl 一直按住，最后一个释放才撤。 */
static void test_c5_ctrl_refcount_overlap(void) {
    case_begin("C5", "§9 模式内多个非 F 键重叠：Ctrl 保持到最后一个键松开");
    env_reset(false);
    press(KC_CAPS);

    press(KC_A);
    host_tick(3);
    press(KC_B);
    host_tick(3);
    {
        const kbd_report_t *r = host_trace(host_trace_len() - 1);
        EVID("A+B held: mods=%02X keys A=%d B=%d", r->mods, report_has_key(r, (uint8_t)KC_A),
             report_has_key(r, (uint8_t)KC_B));
        CHECK((r->mods & MOD_BIT(KC_LCTL)) != 0);
        CHECK(report_has_key(r, (uint8_t)KC_A));
        CHECK(report_has_key(r, (uint8_t)KC_B));
    }

    release(KC_A);
    host_tick(3);
    {
        const kbd_report_t *r = host_trace(host_trace_len() - 1);
        EVID("A released, B held: mods=%02X A=%d B=%d", r->mods,
             report_has_key(r, (uint8_t)KC_A), report_has_key(r, (uint8_t)KC_B));
        CHECK((r->mods & MOD_BIT(KC_LCTL)) != 0); /* B 还按着 => Ctrl 不能撤 */
        CHECK(!report_has_key(r, (uint8_t)KC_A));
        CHECK(report_has_key(r, (uint8_t)KC_B));
    }

    release(KC_B);
    host_tick(3);
    EVID("B released: last empty=%d", last_is_empty());
    CHECK(last_is_empty());
    release(KC_CAPS);
    host_tick(3);
    CHECK(last_is_empty());
    case_end();
}

/* C6 — 松开 Caps 退出并恢复：之后的 1 恢复为普通数字（无 Ctrl、无 F1）。 */
static void test_c6_exit_restores_typing(void) {
    case_begin("C6", "§9 松开 Caps 退出并恢复：后续 1 为普通 1（非 F1、无 Ctrl）");
    env_reset(false);

    press(KC_CAPS);
    press(KC_A);
    host_tick(3);
    release(KC_A);
    host_tick(3);
    release(KC_CAPS);
    host_tick(3);
    EVID("exit Caps: mode=%d enabled=%d", (int)kv_get_mode(), kv_vim_enabled());
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(kv_vim_enabled() == true);
    CHECK(last_is_empty());

    int     mark = host_trace_len();
    uint8_t mods = 0xFF;
    press(KC_1);
    host_tick(3);
    int idx = trace_first_key_from(mark, KC_1, &mods);
    EVID("after exit 1 -> plain 1: seen=%d mods=%02X, F1=%d", idx >= 0, mods,
         trace_has_key_from(mark, KC_F1));
    CHECK(idx >= 0);
    CHECK(mods == 0);
    CHECK(!trace_has_key_from(mark, KC_F1));
    release(KC_1);
    host_tick(3);
    CHECK(last_is_empty());
    case_end();
}

/* C7 — 裸 Caps 单击无任何效果（无宿主输出、vim 开关/模式不变）。 */
static void test_c7_bare_caps_tap_noop(void) {
    case_begin("C7", "§9 裸 Caps 单击无任何效果（不输出、不开关 vim、不切模式）");
    env_reset(false);
    int mark = host_trace_len();
    tap_key(KC_CAPS);
    EVID("bare Caps tap: new reports=%d mode=%d enabled=%d", host_trace_len() - mark,
         (int)kv_get_mode(), kv_vim_enabled());
    CHECK(host_trace_len() == mark);
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(kv_vim_enabled() == true);

    /* 之后按键照常工作（证明模式确实已退出）。 */
    mark = host_trace_len();
    press(KC_B);
    host_tick(3);
    CHECK(trace_has_key_from(mark, KC_B));
    CHECK(!trace_has_mod_from(mark, MOD_BIT(KC_LCTL)));
    release(KC_B);
    host_tick(3);
    CHECK(last_is_empty());
    case_end();
}

/* C8 — vim 关闭时 Caps 模式同样可用（1 -> F1，a -> Ctrl+A），退出后 vim 仍关闭。 */
static void test_c8_caps_with_vim_off(void) {
    case_begin("C8", "§9 vim 关闭时 Caps 模式同样可用，且不改 vim 开关/模式");
    env_reset(false);
    kv_disable();
    CHECK(kv_vim_enabled() == false);

    press(KC_CAPS);
    int     mark = host_trace_len();
    uint8_t mods = 0xFF;
    press(KC_1);
    host_tick(3);
    int f1 = trace_first_key_from(mark, KC_F1, &mods);
    EVID("vim off, Caps+1: F1 seen=%d mods=%02X", f1 >= 0, mods);
    CHECK(f1 >= 0);
    CHECK(mods == 0);
    release(KC_1);
    host_tick(3);

    mark = host_trace_len();
    press(KC_A);
    host_tick(3);
    int a = trace_first_key_from(mark, KC_A, &mods);
    EVID("vim off, Caps+a: Ctrl+A seen=%d mods=%02X", a >= 0, mods);
    CHECK(a >= 0);
    CHECK((mods & MOD_BIT(KC_LCTL)) != 0);
    release(KC_A);
    host_tick(3);

    release(KC_CAPS);
    host_tick(3);
    EVID("after exit: enabled=%d (expected 0), last empty=%d", kv_vim_enabled(), last_is_empty());
    CHECK(kv_vim_enabled() == false);
    CHECK(last_is_empty());
    case_end();
}

/* C9 — 退出恢复（防卡键）：模式内按住多键 + 合成 Ctrl 时松开 Caps，
 *      所有本模式发出的键与 Ctrl 必须全部反注册；随后物理抬起不再漏键。 */
static void test_c9_exit_releases_all_held(void) {
    case_begin("C9", "§9 退出 Caps：模式内按住的键与合成 Ctrl 全部释放（防卡键）");
    env_reset(false);
    press(KC_CAPS);

    press(KC_A);
    host_tick(3);
    press(KC_B);
    host_tick(3);
    press(KC_1); /* F1 */
    host_tick(3);
    press(KC_LSFT); /* Ctrl+Shift */
    host_tick(3);

    const kbd_report_t *before = host_trace(host_trace_len() - 1);
    EVID("before exit: mods=%02X keys A=%d B=%d F1=%d LSHIFT=%d", before->mods,
         report_has_key(before, (uint8_t)KC_A), report_has_key(before, (uint8_t)KC_B),
         report_has_key(before, (uint8_t)KC_F1), before->mods & MOD_BIT(KC_LSFT));
    CHECK((before->mods & MOD_BIT(KC_LCTL)) != 0);
    CHECK(report_has_key(before, (uint8_t)KC_A));
    CHECK(report_has_key(before, (uint8_t)KC_B));
    CHECK(report_has_key(before, (uint8_t)KC_F1));

    /* 仍然按着 A/B/1/Shift 就松开 Caps。 */
    release(KC_CAPS);
    host_tick(3);
    ev_trace("after Caps release");
    CHECK(last_is_empty()); /* 合成 Ctrl + 所有键已释放 */
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(kv_vim_enabled() == true);

    /* 随后物理抬起这些键：它们的 press 已被 Caps 层配对消费，release 不得再改宿主。 */
    int mark = host_trace_len();
    release(KC_A);
    host_tick(2);
    release(KC_B);
    host_tick(2);
    release(KC_1);
    host_tick(2);
    release(KC_LSFT);
    host_tick(2);
    EVID("physical releases after exit: new reports=%d, last empty=%d", host_trace_len() - mark,
         last_is_empty());
    CHECK(host_trace_len() == mark);
    CHECK(last_is_empty());
    case_end();
}

/* C10（§9 附加覆盖）— 退出只反注册本模式注册过的位：物理按住的 Ctrl 不被误释放。 */
static void test_c10_exit_keeps_physical_ctrl(void) {
    case_begin("C10", "§9 退出 Caps 不误释放物理按住的 Ctrl（只清理本模式注册位）");
    env_reset(false);
    press(KC_CAPS);
    press(KC_LCTL); /* 物理 Ctrl：Caps 层放行，由 QMK 注册 */
    host_tick(3);
    CHECK((host_trace(host_trace_len() - 1)->mods & MOD_BIT(KC_LCTL)) != 0);

    press(KC_A); /* Caps 层：物理 Ctrl 已在位，不再合成 */
    host_tick(3);
    const kbd_report_t *r = host_trace(host_trace_len() - 1);
    EVID("physical Ctrl + a: mods=%02X A=%d", r->mods, report_has_key(r, (uint8_t)KC_A));
    CHECK((r->mods & MOD_BIT(KC_LCTL)) != 0);
    CHECK(report_has_key(r, (uint8_t)KC_A));

    release(KC_CAPS);
    host_tick(3);
    r = host_trace(host_trace_len() - 1);
    EVID("after exit with physical Ctrl still held: mods=%02X A=%d", r->mods,
         report_has_key(r, (uint8_t)KC_A));
    CHECK((r->mods & MOD_BIT(KC_LCTL)) != 0); /* 物理 Ctrl 不能被 Caps 退出卸掉 */
    CHECK(!report_has_key(r, (uint8_t)KC_A)); /* 本模式的 A 已释放 */

    release(KC_A);
    host_tick(3);
    release(KC_LCTL);
    host_tick(3);
    CHECK(last_is_empty());
    case_end();
}

/* ==========================================================================
 * 额外对照（不计入功能 PASS/FAIL）
 *
 * 默认严格模型（KEEP_FIRST）会把同一 poll 窗口里的第二份报告丢掉，C3/C4/C5/
 * C6/C8/C9/M9 因此变红。这里在同一套源码上换成宽松模型（KEEP_LAST，窗口内
 * 最后一份报告获胜）重跑两条代表性路径：如果全部恢复，就说明「映射/清理逻辑
 * 是存在的，红的是报告帧构造」，而不是功能没写。
 * ========================================================================== */
static void diag_lenient_control(void) {
    printf("\n[ DIAG ] 宽松对照（KEEP_LAST）：区分「逻辑缺失」与「帧构造问题」\n");

    /* Caps 模式 Ctrl+base。 */
    env_reset(false);
    host_reset(1, HOST_KEEP_LAST, HOST_WAIT_YIELD);
    host_tick(10);
    press(KC_CAPS);
    int     mark = host_trace_len();
    press(KC_A);
    host_tick(3);
    int a_seen    = trace_has_key_from(mark, KC_A);
    int ctrl_seen = trace_has_mod_from(mark, MOD_BIT(KC_LCTL));
    release(KC_A);
    host_tick(3);
    release(KC_CAPS);
    host_tick(3);
    int stuck = !last_is_empty();
    printf("  [DIAG] Caps Ctrl+A @KEEP_LAST: A=%d Ctrl=%d 释放后仍非空=%d\n", a_seen, ctrl_seen,
           stuck);
    if (a_seen && ctrl_seen && !stuck)
        printf("  [DIAG]  -> Ctrl+base 映射逻辑存在；严格模型的红是同一事件两份报告被丢。\n");

    /* 鼠标退出 + Ctrl 重新识别。 */
    env_reset(false);
    host_reset(1, HOST_KEEP_LAST, HOST_WAIT_YIELD);
    host_tick(10);
    tap_key(TRIGGER_KC);
    press(KC_H);
    host_tick(5);
    mark = host_trace_len();
    press(KC_LCTL);
    host_tick(5);
    int ctrl_after_exit = trace_has_mod_from(mark, MOD_BIT(KC_LCTL));
    int left_stuck      = trace_has_key_from(mark, MS_LEFT);
    printf("  [DIAG] MOUSE 退出+Ctrl @KEEP_LAST: Ctrl 到达=%d, MS_LEFT 残留=%d\n",
           ctrl_after_exit, left_stuck);
    if (ctrl_after_exit && !left_stuck)
        printf("  [DIAG]  -> 退出+重识别逻辑存在；严格模型下同样是帧合并问题。\n");
}

/* ========================================================================== */
int main(void) {
    printf("== test_func_mouse_b: readme §8 鼠标模式 + §9 Caps 长按模式 ==\n");
    printf("-- 断言模型：host_trace（每 1ms 采样，HOST_WRITE_POLICY=%d），VIM_TAP_GAP_MS=%d --\n",
           HOST_WRITE_POLICY, VIM_TAP_GAP_MS);

    /* §8 */
    test_m1_trigger_tap_toggle();
    test_m2_exit_restores_entry_mode();
    test_m3_trigger_longpress_win();
    test_m4_trigger_longpress_mac();
    test_m5_pointer_hjkl();
    test_m6_wheel_shift();
    test_m7_space_click_and_drag();
    test_m8_enter_button();
    test_m9_ctrl_exit_forces_release();

    /* §9 */
    test_c1_caps_immediate_enter();
    test_c2_full_fkey_mapping();
    test_c3_ctrl_base_mapping();
    test_c4_caps_esc_is_ctrl_esc();
    test_c5_ctrl_refcount_overlap();
    test_c6_exit_restores_typing();
    test_c7_bare_caps_tap_noop();
    test_c8_caps_with_vim_off();
    test_c9_exit_releases_all_held();
    test_c10_exit_keeps_physical_ctrl();

    /* 额外对照：不改变功能验收结果。 */
    diag_lenient_control();

    printf("\n== test_func_mouse_b 汇总 ==\n");
    printf("cases: PASS=%d FAIL=%d   checks: pass=%d fail=%d\n", g_cases_pass, g_cases_fail,
           g_pass, g_fail);
    if (g_missing_n) {
        printf("MISSING/BROKEN features:\n");
        for (int i = 0; i < g_missing_n; i++) printf("  - %s\n", g_missing[i]);
    } else {
        printf("MISSING/BROKEN features: (none)\n");
    }
    printf("Note: 任务文字「Enter 左键单击」与权威规格 §8/design §4.9（Enter=右键 MS_BTN2）冲突；"
           "本测试按 §8 判定。\n");
    printf("Model: 默认 HOST_KEEP_FIRST（严格单槽端点）；-DHOST_WRITE_POLICY=HOST_KEEP_LAST "
           "为宽松对照，见 [DIAG]。\n");
    return g_fail ? 1 : 0;
}
