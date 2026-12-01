/* test_func_visual_a.c — 按功能要求（vim/readme.md §4/§5/§6/§7/§10/§11）
 * 覆盖：插入入口、计数、前缀、Visual/Visual-Line、未支持清单、RGB 状态色。
 *
 * 观察方式：host_trace —— 宿主真实收到的报告（单槽端点 + 1 ms 轮询，
 * 见 host_frame.c）。全部断言只看「宿主最终收到哪些键、带什么修饰」，
 * 不看 QMK API 调用日志；RGB 按任务要求直接调用 vim_rgb_state_color()。
 * 产品代码未改动。
 *
 * 构建（在 engine/ 目录）：
 *   cc -std=c11 -O2 -Iinclude -Isrc -DKV_HOST_FRAME_MODEL -DVIM_TAP_GAP_MS=15 \
 *      -DQMK_KEYBOARD_H='"qmk_stub.h"' -Itest/glue -I/tmp/gluework -o /tmp/t_visual_a \
 *      src/[*].c ../qmk/vim_glue.c ../qmk/vim_keymap_common.c \
 *      test/glue/host_frame.c test/glue/test_func_visual_a.c
 *
 * 约定：一条用例 = 一条 PASS/FAIL。已实现且符合规格 => PASS；
 * 缺失/不符合 => FAIL（红），并在文件末尾汇总，便于交回产品侧。
 *
 * 已知的「规格 vs 任务清单」差异（按 readme 为功能权威，测试照 readme 写）：
 *   - §5 计数：readme 第 144 行明确「2d3w = d6w（相乘）」；任务括号里的
 *     “后按覆盖不乘积”与 readme 冲突，本文件按 readme 的“相乘”断言，
 *     并在 §5 用例名中写明，避免歧义。
 *   - §6：readme 只列 g、Z 两个前缀；任务额外要求 z 前缀（zt/zz…）。
 *     本文件按任务覆盖 z：当前产品无 z 前缀 => 该用例红（缺失项）。
 *   - §7：readme 表格里没有 Visual 的 o（交换活动端）；任务要求覆盖。
 *     当前产品把 Visual 的 o 当非法键吞掉（无任何输出）=> 红（缺失项）。
 */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "qmk_stub.h"
#include "host_frame.h"
#include "emit.h"
#include "qmk-vim-fn/engine/include/kv.h"
#include "qmk-vim-fn/qmk/vim_glue.h"
#include "qmk-vim-fn/qmk/vim_keymap_common.h"

/* qmk_stub.h 只声明 extern；由本 TU 提供定义。 */
layer_state_t layer_state         = 0;
layer_state_t default_layer_state = 0;

/* ---------------- 通用测试配置（0xFF = 旧式引擎模式，不依赖 QMK 层） --------- */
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

/* ---------------- 用例记账 ---------------- */
static int g_pass, g_fail;

#define FAILED_MAX 32
static const char *g_failed[FAILED_MAX];
static int         g_failed_n;

typedef struct {
    const char *id;
    int         fails;
} tcase_t;

static void tc_begin(tcase_t *t, const char *id) {
    t->id    = id;
    t->fails = 0;
}

static void tc_fail(tcase_t *t, const char *fmt, ...) {
    va_list ap;
    t->fails++;
    printf("      ! %s: ", t->id);
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    printf("\n");
}

static void tc_done(tcase_t *t, const char *evidence) {
    if (t->fails == 0) {
        g_pass++;
        printf("PASS  %s\n       证据: %s\n", t->id, evidence);
    } else {
        g_fail++;
        if (g_failed_n < FAILED_MAX) g_failed[g_failed_n++] = t->id;
        printf("FAIL  %s\n       证据: %s  (%d 条断言失败)\n", t->id, evidence, t->fails);
    }
}

#define EXPECT(t, cond)                                                          \
    do {                                                                         \
        if (!(cond)) tc_fail((t), "%s:%d  %s", __FILE__, __LINE__, #cond);       \
    } while (0)

/* ---------------- 键码名 / 事件摘要 ---------------- */
static const char *key_name(uint8_t kc) {
    static char unknown[4][16];
    static int  rot;
    switch (kc) {
        case KC_A: return "A";
        case KC_C: return "C";
        case KC_D: return "D";
        case KC_H: return "H";
        case KC_I: return "I";
        case KC_L: return "L";
        case KV_M: return "M";
        case KC_O: return "O";
        case KC_S: return "S";
        case KC_T: return "T";
        case KC_V: return "V";
        case KC_X: return "X";
        case KC_Z: return "Z";
        case KC_5: return "5";
        case KC_8: return "8";
        case KC_0: return "0";
        case KC_3: return "3";
        case KC_J: return "J";
        case KC_W: return "W";
        case KC_F5: return "F5";
        case KC_LEFT: return "Left";
        case KC_RGHT: return "Right";
        case KC_UP: return "Up";
        case KC_DOWN: return "Down";
        case KC_HOME: return "Home";
        case KC_END: return "End";
        case KC_ESC: return "Esc";
        case KC_ENT: return "Enter";
        case KC_SPC: return "Space";
        case KC_DEL: return "Del";
        case KC_TAB: return "Tab";
        default: break;
    }
    char *b = unknown[rot++ & 3];
    snprintf(b, 16, "0x%02X", kc);
    return b;
}

#define EV_CAP 512
typedef struct {
    uint8_t key;
    uint8_t mods;
} ev_t;

static ev_t s_ev[EV_CAP];
static int  s_ev_n;

/* 把 host_trace 压成「一次按下 = 一个事件」：只在不同报告里新出现的键才算新事件，
 * 这样按住透传的键不会因轮询被重复计数。 */
static void collect_events(void) {
    uint8_t prev[6] = {0};
    s_ev_n          = 0;
    for (int i = 0; i < host_trace_len(); i++) {
        const kbd_report_t *r = host_trace(i);
        for (int k = 0; k < 6; k++) {
            uint8_t key = r->keys[k];
            if (key == 0) continue;
            int held = 0;
            for (int j = 0; j < 6; j++)
                if (prev[j] == key) held = 1;
            if (held) continue;
            if (s_ev_n < EV_CAP) {
                s_ev[s_ev_n].key  = key;
                s_ev[s_ev_n].mods = r->mods;
                s_ev_n++;
            }
        }
        memcpy(prev, r->keys, sizeof(prev));
    }
}

static void ev_str(const ev_t *e, char *out, size_t cap) {
    size_t p = 0;
    if (e->mods & MOD_MASK_CTRL) {
        out[p++] = 'C';
        out[p++] = '+';
    }
    if (e->mods & MOD_MASK_SHIFT) {
        out[p++] = 'S';
        out[p++] = '+';
    }
    if (e->mods & MOD_MASK_ALT) {
        out[p++] = 'A';
        out[p++] = '+';
    }
    if (e->mods & MOD_MASK_GUI) {
        out[p++] = 'G';
        out[p++] = '+';
    }
    snprintf(out + p, cap - p, "%s", key_name(e->key));
}

static void ev_summary(char *buf, size_t cap) {
    size_t p = 0;
    buf[0]   = 0;
    for (int i = 0; i < s_ev_n && p + 4 < cap; i++) {
        char one[32];
        ev_str(&s_ev[i], one, sizeof(one));
        snprintf(buf + p, cap - p, "%s%s", (i == 0) ? "" : ",", one);
        p = strlen(buf);
    }
    if (s_ev_n == 0) snprintf(buf, cap, "(无宿主按键)");
}

static int ev_first(uint8_t key) {
    for (int i = 0; i < s_ev_n; i++)
        if (s_ev[i].key == key) return i;
    return -1;
}

static int ev_first_shifted(uint8_t key) {
    for (int i = 0; i < s_ev_n; i++)
        if (s_ev[i].key == key && (s_ev[i].mods & MOD_MASK_SHIFT)) return i;
    return -1;
}

static int ev_first_ctrl(uint8_t key) {
    for (int i = 0; i < s_ev_n; i++)
        if (s_ev[i].key == key && (s_ev[i].mods & MOD_MASK_CTRL)) return i;
    return -1;
}

static int ev_count(uint8_t key) {
    int n = 0;
    for (int i = 0; i < s_ev_n; i++)
        if (s_ev[i].key == key) n++;
    return n;
}

static int ev_count_shifted(uint8_t key) {
    int n = 0;
    for (int i = 0; i < s_ev_n; i++)
        if (s_ev[i].key == key && (s_ev[i].mods & MOD_MASK_SHIFT)) n++;
    return n;
}

static int ev_count_ctrl(uint8_t key) {
    int n = 0;
    for (int i = 0; i < s_ev_n; i++)
        if (s_ev[i].key == key && (s_ev[i].mods & MOD_MASK_CTRL)) n++;
    return n;
}

static int ev_count_ctrl_shift(uint8_t key) {
    int n = 0;
    for (int i = 0; i < s_ev_n; i++)
        if (s_ev[i].key == key && (s_ev[i].mods & MOD_MASK_CTRL) && (s_ev[i].mods & MOD_MASK_SHIFT)) n++;
    return n;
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

/* ---------------- 驱动骨架 ---------------- */
static void reset(void) {
    layer_state         = 0;
    default_layer_state = 0;
    vim_keymap_common_init();
    host_reset(1, HOST_KEEP_LAST, HOST_WAIT_YIELD);
    s_ev_n = 0;
}

/* 一路推进虚拟毫秒 + task：让 emit 队列按 VIM_TAP_GAP_MS 的节奏落到宿主。 */
static void run_ms(uint32_t ms) {
    for (uint32_t i = 0; i < ms; i++) {
        host_advance_1ms();
        vim_keymap_common_task(host_now_ms());
    }
}

static bool press(uint16_t kc) {
    keyrecord_t r     = {0};
    r.event.pressed   = true;
    bool pass         = vim_pipeline_process(kc, &r, &g_cfg);
    if (pass) register_code(kc); /* QMK 的透传路径：宿主收到物理键 */
    return pass;
}

static bool release(uint16_t kc) {
    keyrecord_t r   = {0};
    r.event.pressed = false;
    bool pass       = vim_pipeline_process(kc, &r, &g_cfg);
    if (pass) unregister_code(kc);
    return pass;
}

static void tap(uint16_t kc) {
    press(kc);
    release(kc);
}

static bool enter_normal(void) {
    bool p = press(KC_ESC);
    bool r = release(KC_ESC);
    return !p && !r && kv_get_mode() == KV_MODE_NORMAL;
}

/* ==========================================================================
 * §4 插入：i I a A o O —— 从 Normal 进入 Insert，宿主先收到定位键。
 * 目的规格：readme §4 表。
 * ========================================================================== */
typedef struct {
    uint8_t key;
    uint8_t mods;
} exp_ev_t;

static void expect_events(tcase_t *t, const exp_ev_t *e, int n) {
    if (s_ev_n != n) tc_fail(t, "宿主事件数=%d，期望 %d", s_ev_n, n);
    for (int i = 0; i < n && i < s_ev_n; i++) {
        if (s_ev[i].key != e[i].key || s_ev[i].mods != e[i].mods)
            tc_fail(t, "事件[%d] key=0x%02x mods=0x%02x，期望 key=0x%02x mods=0x%02x", i, s_ev[i].key,
                    s_ev[i].mods, e[i].key, e[i].mods);
    }
}

static void test_insert_one(const char *id, uint16_t kc, bool shifted, const exp_ev_t *exp, int nexp) {
    tcase_t t;
    tc_begin(&t, id);
    reset();

    EXPECT(&t, enter_normal());
    EXPECT(&t, kv_get_mode() == KV_MODE_NORMAL);

    bool pass;
    if (shifted) {
        press(KC_LSFT); /* 真实用户按住 Shift 敲 I/A/O：Shift 要在 emit 落宿主时仍按住，
                         * 才能验证定位键没有把物理 Shift 泄漏出去。 */
        pass = press(kc);
        release(kc);
    } else {
        pass = press(kc);
        release(kc);
    }

    EXPECT(&t, pass == false); /* 插入入口是 vim 命令，必须被消费 */
    EXPECT(&t, kv_get_mode() == KV_MODE_INSERT);

    run_ms(400);
    collect_events();
    expect_events(&t, exp, nexp);
    if (shifted) release(KC_LSFT);

    char ev[512];
    ev_summary(ev, sizeof(ev));
    char msg[640];
    snprintf(msg, sizeof(msg), "mode=%s，宿主定位键=[%s]", mode_name(kv_get_mode()), ev);
    tc_done(&t, msg);
}

static void test_insert_section(void) {
    static const exp_ev_t none[] = {{0, 0}};
    static const exp_ev_t home[] = {{KC_HOME, 0}};
    static const exp_ev_t rght[] = {{KC_RGHT, 0}};
    static const exp_ev_t end[]  = {{KC_END, 0}};
    static const exp_ev_t o_ev[] = {{KC_END, 0}, {KC_ENT, MOD_BIT_LSHIFT}};
    static const exp_ev_t O_ev[] = {{KC_HOME, 0}, {KC_ENT, MOD_BIT_LSHIFT}, {KC_UP, 0}};

    test_insert_one("§4 i — 光标处进入 Insert（无定位键）", KC_I, false, none, 0);
    test_insert_one("§4 I — Home 后进入 Insert", KC_I, true, home, 1);
    test_insert_one("§4 a — 右移一格后进入 Insert", KC_A, false, rght, 1);
    test_insert_one("§4 A — End 后进入 Insert", KC_A, true, end, 1);
    test_insert_one("§4 o — End + Shift+Enter 后进入 Insert", KC_O, false, o_ev, 2);
    test_insert_one("§4 O — Home + Shift+Enter + Up 后进入 Insert", KC_O, true, O_ev, 3);
}

/* Insert 内普通字符必须透传（不能当 vim 命令），Esc 回 Normal。 */
static void test_insert_typing_passthrough(void) {
    tcase_t t;
    tc_begin(&t, "§4 Insert 内打字透传（i 后 z 不被当命令）");
    reset();
    EXPECT(&t, enter_normal());

    tap(KC_I);
    EXPECT(&t, kv_get_mode() == KV_MODE_INSERT);
    run_ms(20);

    bool z = press(KC_Z);
    run_ms(4);
    release(KC_Z);
    run_ms(20);
    collect_events();
    EXPECT(&t, z == true);
    EXPECT(&t, kv_get_mode() == KV_MODE_INSERT);
    EXPECT(&t, ev_count(KV_Z) == 1);     /* 字面 z 到宿主 */
    EXPECT(&t, ev_count_ctrl(KV_X) == 0); /* 没有被当成 vim 的 x/命令 */

    tap(KC_ESC);
    EXPECT(&t, kv_get_mode() == KV_MODE_NORMAL);

    char ev[512];
    ev_summary(ev, sizeof(ev));
    char msg[640];
    snprintf(msg, sizeof(msg), "z 透传=是，Esc 后 mode=%s，宿主=[%s]", mode_name(kv_get_mode()), ev);
    tc_done(&t, msg);
}

/* ==========================================================================
 * §5 计数：3j、2d3w（readme §5：前后计数相乘，2d3w = d6w）。
 * ========================================================================== */
static void test_count_3j(void) {
    tcase_t t;
    tc_begin(&t, "§5 计数 3j — Down × 3");
    reset();
    EXPECT(&t, enter_normal());

    tap(KC_3);
    tap(KC_J);
    EXPECT(&t, kv_pending() == false);

    run_ms(600);
    collect_events();
    EXPECT(&t, ev_count(KC_DOWN) == 3);
    EXPECT(&t, ev_count_shifted(KC_DOWN) == 0); /* 裸 j 不带 Shift */
    EXPECT(&t, kv_get_mode() == KV_MODE_NORMAL);

    char ev[512];
    ev_summary(ev, sizeof(ev));
    char msg[640];
    snprintf(msg, sizeof(msg), "mode=%s，宿主=[%s]", mode_name(kv_get_mode()), ev);
    tc_done(&t, msg);
}

static void test_count_2d3w(void) {
    tcase_t t;
    tc_begin(&t, "§5 计数 2d3w — 相乘为 d6w（6 次词动作 + Ctrl+X）");
    reset();
    EXPECT(&t, enter_normal());

    tap(KC_2);
    tap(KC_D);
    tap(KC_3);
    tap(KC_W);
    EXPECT(&t, kv_pending() == false);

    run_ms(2000);
    collect_events();

    int cs_right = ev_count_ctrl_shift(KC_RGHT);
    int ctrl_x   = ev_first_ctrl(KV_X);
    int last_cs  = -1;
    for (int i = 0; i < s_ev_n; i++)
        if (s_ev[i].key == KC_RGHT && (s_ev[i].mods & MOD_MASK_CTRL) && (s_ev[i].mods & MOD_MASK_SHIFT))
            last_cs = i;

    EXPECT(&t, cs_right == 6);
    EXPECT(&t, ev_count(KC_RGHT) == 6); /* 没有额外裸 Right */
    EXPECT(&t, ctrl_x >= 0);
    EXPECT(&t, last_cs >= 0 && last_cs < ctrl_x); /* 先选 6 个词，再 Ctrl+X */
    EXPECT(&t, kv_get_mode() == KV_MODE_NORMAL);

    char ev[512];
    ev_summary(ev, sizeof(ev));
    char msg[640];
    snprintf(msg, sizeof(msg), "C+S+Right×%d，Ctrl+X@%d，mode=%s，宿主=[%s]", cs_right, ctrl_x,
             mode_name(kv_get_mode()), ev);
    tc_done(&t, msg);
}

/* ==========================================================================
 * §6 前缀：g / Z（readme）；z（任务要求，readme 未列 => 预期缺失）
 * ========================================================================== */
static void test_prefix_gg(void) {
    tcase_t t;
    tc_begin(&t, "§6 g 前缀 — 单击挂起，gg = Ctrl+Home");
    reset();
    EXPECT(&t, enter_normal());

    bool g1 = press(KC_G);
    release(KC_G);
    EXPECT(&t, g1 == false);
    EXPECT(&t, kv_pending() == true);
    EXPECT(&t, host_trace_len() == 0); /* 前缀本身不产生宿主键 */

    bool g2 = press(KC_G);
    release(KC_G);
    EXPECT(&t, g2 == false);
    EXPECT(&t, kv_pending() == false);

    run_ms(400);
    collect_events();
    EXPECT(&t, s_ev_n == 1);
    EXPECT(&t, s_ev_n == 1 && s_ev[0].key == KC_HOME && (s_ev[0].mods & MOD_MASK_CTRL));
    EXPECT(&t, kv_get_mode() == KV_MODE_NORMAL);

    char ev[512];
    ev_summary(ev, sizeof(ev));
    char msg[640];
    snprintf(msg, sizeof(msg), "g 挂起=是，gg 后 mode=%s，宿主=[%s]", mode_name(kv_get_mode()), ev);
    tc_done(&t, msg);
}

static void test_prefix_g_other(void) {
    tcase_t t;
    tc_begin(&t, "§6 g + 其它键 — 清前缀并重新识别（gj → Down）");
    reset();
    EXPECT(&t, enter_normal());

    tap(KC_G);
    EXPECT(&t, kv_pending() == true);
    tap(KC_J);
    EXPECT(&t, kv_pending() == false);

    run_ms(400);
    collect_events();
    EXPECT(&t, ev_count(KC_DOWN) == 1);
    EXPECT(&t, ev_count(KC_HOME) == 0);
    EXPECT(&t, ev_count_ctrl(KC_HOME) == 0);
    EXPECT(&t, ev_count(KV_G) == 0); /* 前缀 g 本身没有发到宿主 */

    char ev[512];
    ev_summary(ev, sizeof(ev));
    char msg[640];
    snprintf(msg, sizeof(msg), "mode=%s，宿主=[%s]", mode_name(kv_get_mode()), ev);
    tc_done(&t, msg);
}

static void test_prefix_g_nonvim(void) {
    tcase_t t;
    tc_begin(&t, "§6 g + 非 vim 键 — 清前缀、该键透传");
    reset();
    EXPECT(&t, enter_normal());

    tap(KC_G);
    EXPECT(&t, kv_pending() == true);

    bool p = press(KC_F5);
    run_ms(4);
    bool r = release(KC_F5);
    run_ms(20);
    collect_events();

    EXPECT(&t, p == true);
    EXPECT(&t, r == true);
    EXPECT(&t, kv_pending() == false);
    EXPECT(&t, ev_count(KC_F5) == 1);
    EXPECT(&t, ev_count_ctrl(KC_HOME) == 0);

    char ev[512];
    ev_summary(ev, sizeof(ev));
    char msg[640];
    snprintf(msg, sizeof(msg), "F5 透传=是，gg 未触发，宿主=[%s]", ev);
    tc_done(&t, msg);
}

static void test_prefix_ZZ(void) {
    tcase_t t;
    tc_begin(&t, "§6 Z 前缀 — 单击挂起，ZZ = Ctrl+S");
    reset();
    EXPECT(&t, enter_normal());

    press(KC_LSFT);
    bool z1 = press(KC_Z);
    release(KC_Z);
    EXPECT(&t, z1 == false);
    EXPECT(&t, kv_pending() == true);
    EXPECT(&t, host_trace_len() == 0);

    bool z2 = press(KC_Z);
    release(KC_Z);
    /* Shift 保持到 Ctrl+S 落到宿主之后：保存命令必须把物理 Shift 剥掉，
     * 否则宿主收到的是 Ctrl+Shift+S（另存为 / 终端里的其它语义）。 */
    EXPECT(&t, z2 == false);
    EXPECT(&t, kv_pending() == false);

    run_ms(400);
    collect_events();
    release(KC_LSFT);
    EXPECT(&t, s_ev_n == 1);
    EXPECT(&t, s_ev_n == 1 && s_ev[0].key == KV_S && (s_ev[0].mods & MOD_MASK_CTRL));
    EXPECT(&t, s_ev_n == 1 && (s_ev[0].mods & MOD_MASK_SHIFT) == 0);
    EXPECT(&t, kv_get_mode() == KV_MODE_NORMAL);

    char ev[512];
    ev_summary(ev, sizeof(ev));
    char msg[640];
    snprintf(msg, sizeof(msg), "Z 挂起=是，ZZ 后 mode=%s，宿主=[%s]", mode_name(kv_get_mode()), ev);
    tc_done(&t, msg);
}

static void test_prefix_Z_other(void) {
    tcase_t t;
    tc_begin(&t, "§6 Z + 非 Z — 清前缀、按新命令识别（Zj → Down，不保存）");
    reset();
    EXPECT(&t, enter_normal());

    press(KC_LSFT);
    press(KC_Z);
    release(KC_Z);
    release(KC_LSFT);
    EXPECT(&t, kv_pending() == true);

    tap(KC_J);

    run_ms(500);
    collect_events();
    EXPECT(&t, kv_pending() == false);
    EXPECT(&t, ev_count(KC_DOWN) == 1);
    EXPECT(&t, ev_count_ctrl(KV_S) == 0);
    EXPECT(&t, ev_count(KV_Z) == 0);

    char ev[512];
    ev_summary(ev, sizeof(ev));
    char msg[640];
    snprintf(msg, sizeof(msg), "mode=%s，宿主=[%s]", mode_name(kv_get_mode()), ev);
    tc_done(&t, msg);
}

/* z 前缀（任务要求；readme §6 未列）。zed 期望：z 被消费并进入前缀等待，
 * zt/zz 完成滚动命令——宿主绝不能收到字面 z/t。当前产品把 z 当 T_OTHER 透传。 */
static void test_prefix_z(void) {
    tcase_t t;
    tc_begin(&t, "§6 z 前缀 — 单击挂起，zt 为滚动命令（任务要求，预期缺失）");
    reset();
    EXPECT(&t, enter_normal());

    bool pz = press(KC_Z);
    run_ms(3);
    release(KC_Z);
    run_ms(3);
    collect_events();

    EXPECT(&t, pz == false);     /* 前缀必须被消费，不能作为普通字符透传 */
    EXPECT(&t, kv_pending() == true);

    bool pt = press(KC_T);
    run_ms(3);
    release(KC_T);
    run_ms(400);
    collect_events();

    EXPECT(&t, pt == false);      /* zt 是命令，不是两个字符 */
    EXPECT(&t, kv_pending() == false);
    EXPECT(&t, ev_count(KV_Z) == 0); /* 宿主不应看到字面 z */
    EXPECT(&t, ev_count(KV_T) == 0); /* 宿主不应看到字面 t */
    EXPECT(&t, kv_get_mode() == KV_MODE_NORMAL);

    char ev[512];
    ev_summary(ev, sizeof(ev));
    char msg[640];
    snprintf(msg, sizeof(msg), "z 被消费=%s，pending 后=%s，mode=%s，宿主=[%s]",
             pz ? "否(透传)" : "是", kv_pending() ? "true" : "false", mode_name(kv_get_mode()), ev);
    tc_done(&t, msg);
}

/* ==========================================================================
 * §7 Visual / Visual-Line
 * ========================================================================== */
static bool enter_visual(bool line) {
    if (line) {
        press(KC_LSFT);
        bool p = press(KC_V);
        release(KC_V);
        release(KC_LSFT);
        return !p && kv_get_mode() == KV_MODE_VISUAL_LINE;
    }
    bool p = press(KC_V);
    release(KC_V);
    return !p && kv_get_mode() == KV_MODE_VISUAL;
}

static void test_visual_v_enter(void) {
    tcase_t t;
    tc_begin(&t, "§7 v — 进入 Visual（Shift+Right 选中 1 字符）");
    reset();
    EXPECT(&t, enter_normal());

    bool ok = enter_visual(false);
    EXPECT(&t, ok);
    EXPECT(&t, kv_pending() == false);

    run_ms(400);
    collect_events();
    EXPECT(&t, s_ev_n == 1);
    EXPECT(&t, s_ev_n == 1 && s_ev[0].key == KC_RGHT && (s_ev[0].mods & MOD_MASK_SHIFT));

    char ev[512];
    ev_summary(ev, sizeof(ev));
    char msg[640];
    snprintf(msg, sizeof(msg), "mode=%s，宿主=[%s]", mode_name(kv_get_mode()), ev);
    tc_done(&t, msg);
}

static void test_visual_V_enter(void) {
    tcase_t t;
    tc_begin(&t, "§7 V — 进入 Visual-Line（Home + Shift+End 选中整行）");
    reset();
    EXPECT(&t, enter_normal());

    /* 保持 Shift 按住到 emit 落宿主之后：Home 必须不带 Shift，否则会变成
     * Shift+Home（选中到行首），而 Shift+End 必须带 Shift。 */
    press(KC_LSFT);
    bool p = press(KC_V);
    release(KC_V);
    EXPECT(&t, p == false);
    EXPECT(&t, kv_get_mode() == KV_MODE_VISUAL_LINE);

    run_ms(400);
    collect_events();
    release(KC_LSFT);
    EXPECT(&t, s_ev_n == 2);
    if (s_ev_n == 2) {
        EXPECT(&t, s_ev[0].key == KC_HOME && s_ev[0].mods == 0);
        EXPECT(&t, s_ev[1].key == KC_END && (s_ev[1].mods & MOD_MASK_SHIFT));
    }

    char ev[512];
    ev_summary(ev, sizeof(ev));
    char msg[640];
    snprintf(msg, sizeof(msg), "mode=%s，宿主=[%s]", mode_name(kv_get_mode()), ev);
    tc_done(&t, msg);
}

static void test_visual_esc(bool line) {
    tcase_t t;
    tc_begin(&t, line ? "§7 Esc — 退出 Visual-Line 回 Normal" : "§7 Esc — 退出 Visual 回 Normal");
    reset();
    EXPECT(&t, enter_normal());
    EXPECT(&t, enter_visual(line));
    run_ms(300);

    bool p = press(KC_ESC);
    release(KC_ESC);
    run_ms(300);
    collect_events();

    EXPECT(&t, p == false); /* 物理 Esc 被引擎接管，不直接透传 */
    EXPECT(&t, kv_get_mode() == KV_MODE_NORMAL);

    char ev[512];
    ev_summary(ev, sizeof(ev));
    char msg[640];
    snprintf(msg, sizeof(msg), "Esc 后 mode=%s，宿主=[%s]", mode_name(kv_get_mode()), ev);
    tc_done(&t, msg);
}

/* 字符级 v + d/y/c ------------------------------------------------------- */
static void test_visual_d(void) {
    tcase_t t;
    tc_begin(&t, "§7 v d — 删除选区（Ctrl+X）并回 Normal");
    reset();
    EXPECT(&t, enter_normal());
    EXPECT(&t, enter_visual(false));
    run_ms(300);

    tap(KC_D);
    run_ms(400);
    collect_events();

    EXPECT(&t, kv_get_mode() == KV_MODE_NORMAL);
    EXPECT(&t, ev_count_ctrl(KV_X) == 1);
    EXPECT(&t, ev_count(KV_D) == 0); /* d 本身不发到宿主 */

    char ev[512];
    ev_summary(ev, sizeof(ev));
    char msg[640];
    snprintf(msg, sizeof(msg), "mode=%s，宿主=[%s]", mode_name(kv_get_mode()), ev);
    tc_done(&t, msg);
}

static void test_visual_y(void) {
    tcase_t t;
    tc_begin(&t, "§7 v y — 复制选区（Ctrl+C + Esc）并回 Normal");
    reset();
    EXPECT(&t, enter_normal());
    EXPECT(&t, enter_visual(false));
    run_ms(300);

    tap(KC_Y);
    run_ms(500);
    collect_events();

    EXPECT(&t, kv_get_mode() == KV_MODE_NORMAL);
    EXPECT(&t, ev_count_ctrl(KV_C) == 1);
    EXPECT(&t, ev_count(KC_ESC) == 1); /* 取消宿主残留选区 */
    EXPECT(&t, ev_count(KV_Y) == 0);

    char ev[512];
    ev_summary(ev, sizeof(ev));
    char msg[640];
    snprintf(msg, sizeof(msg), "mode=%s，宿主=[%s]", mode_name(kv_get_mode()), ev);
    tc_done(&t, msg);
}

static void test_visual_c(void) {
    tcase_t t;
    tc_begin(&t, "§7 v c — 修改选区（Ctrl+X）并进 Insert");
    reset();
    EXPECT(&t, enter_normal());
    EXPECT(&t, enter_visual(false));
    run_ms(300);

    tap(KC_C);
    run_ms(400);
    collect_events();

    EXPECT(&t, kv_get_mode() == KV_MODE_INSERT);
    EXPECT(&t, ev_count_ctrl(KV_X) == 1);
    EXPECT(&t, ev_count(KV_C) == 0);

    char ev[512];
    ev_summary(ev, sizeof(ev));
    char msg[640];
    snprintf(msg, sizeof(msg), "mode=%s，宿主=[%s]", mode_name(kv_get_mode()), ev);
    tc_done(&t, msg);
}

/* 行选 V + d/y/c ---------------------------------------------------------- */
static void test_vline_d(void) {
    tcase_t t;
    tc_begin(&t, "§7 V d — 删整行（Shift+Right 纳入换行 + Ctrl+X）回 Normal");
    reset();
    EXPECT(&t, enter_normal());
    EXPECT(&t, enter_visual(true));
    run_ms(300);

    tap(KC_D);
    run_ms(400);
    collect_events();

    int home = ev_first(KC_HOME);
    int end  = ev_first_shifted(KC_END);
    int rgt  = ev_first_shifted(KC_RGHT);
    int x    = ev_first_ctrl(KV_X);
    EXPECT(&t, kv_get_mode() == KV_MODE_NORMAL);
    EXPECT(&t, home >= 0 && end > home && rgt > end && x > rgt);
    EXPECT(&t, ev_count_ctrl(KV_X) == 1);
    EXPECT(&t, ev_count(KV_D) == 0);

    char ev[512];
    ev_summary(ev, sizeof(ev));
    char msg[640];
    snprintf(msg, sizeof(msg), "mode=%s，顺序 Home<Shift+End<Shift+Right<Ctrl+X，宿主=[%s]",
             mode_name(kv_get_mode()), ev);
    tc_done(&t, msg);
}

static void test_vline_y(void) {
    tcase_t t;
    tc_begin(&t, "§7 V y — 复制整行（Shift+Right + Ctrl+C + Esc）回 Normal");
    reset();
    EXPECT(&t, enter_normal());
    EXPECT(&t, enter_visual(true));
    run_ms(300);

    tap(KC_Y);
    run_ms(500);
    collect_events();

    EXPECT(&t, kv_get_mode() == KV_MODE_NORMAL);
    EXPECT(&t, ev_count_shifted(KC_RGHT) == 1);
    EXPECT(&t, ev_count_ctrl(KV_C) == 1);
    EXPECT(&t, ev_count(KC_ESC) == 1);
    EXPECT(&t, ev_count(KV_Y) == 0);

    char ev[512];
    ev_summary(ev, sizeof(ev));
    char msg[640];
    snprintf(msg, sizeof(msg), "mode=%s，宿主=[%s]", mode_name(kv_get_mode()), ev);
    tc_done(&t, msg);
}

static void test_vline_c(void) {
    tcase_t t;
    tc_begin(&t, "§7 V c — 删整行留空行（Ctrl+X + Shift+Enter）并进 Insert");
    reset();
    EXPECT(&t, enter_normal());
    EXPECT(&t, enter_visual(true));
    run_ms(300);

    tap(KC_C);
    run_ms(400);
    collect_events();

    EXPECT(&t, kv_get_mode() == KV_MODE_INSERT);
    EXPECT(&t, ev_count_shifted(KC_RGHT) == 1);
    EXPECT(&t, ev_count_ctrl(KV_X) == 1);
    EXPECT(&t, ev_count_shifted(KC_ENT) == 1);
    EXPECT(&t, ev_count(KV_C) == 0);

    char ev[512];
    ev_summary(ev, sizeof(ev));
    char msg[640];
    snprintf(msg, sizeof(msg), "mode=%s，宿主=[%s]", mode_name(kv_get_mode()), ev);
    tc_done(&t, msg);
}

/* Visual 的 o = 交换活动端（任务要求；readme §7 表未列）。
 * 交换必须把宿主光标搬到选区另一端，因此至少产生一个宿主按键；
 * 当前产品把 o 当非法键静默吞掉（无输出）=> 红。 */
static void test_visual_o_swap(bool line) {
    tcase_t t;
    tc_begin(&t, line ? "§7 V o — Visual-Line 交换活动端（任务要求，预期缺失）"
                     : "§7 v o — Visual 交换活动端（任务要求，预期缺失）");
    reset();
    EXPECT(&t, enter_normal());
    EXPECT(&t, enter_visual(line));
    run_ms(300);
    collect_events();
    int before = s_ev_n;

    bool p = press(KC_O);
    release(KC_O);
    EXPECT(&t, p == false); /* 即使缺失也已被当非法键吞掉，这半条会绿 */
    EXPECT(&t, kv_get_mode() == (line ? KV_MODE_VISUAL_LINE : KV_MODE_VISUAL));

    run_ms(400);
    collect_events();

    /* 交换活动端必须移动宿主光标：至少新增一个按键事件。 */
    EXPECT(&t, s_ev_n > before);

    char ev[512];
    ev_summary(ev, sizeof(ev));
    char msg[640];
    snprintf(msg, sizeof(msg), "mode=%s，o 前事件=%d、o 后事件=%d，宿主=[%s]",
             mode_name(kv_get_mode()), before, s_ev_n, ev);
    tc_done(&t, msg);
}

/* §7 计数：可视内 3l = 扩展 3 次（readme §7 “移动键（可带计数，如 3l）”） */
static void test_visual_count(void) {
    tcase_t t;
    tc_begin(&t, "§7 v 3l — Visual 内计数扩展 3 次（Shift+Right ×4）");
    reset();
    EXPECT(&t, enter_normal());
    EXPECT(&t, enter_visual(false));
    run_ms(300);

    tap(KC_3);
    tap(KC_L);
    run_ms(500);
    collect_events();

    EXPECT(&t, kv_get_mode() == KV_MODE_VISUAL);
    EXPECT(&t, ev_count_shifted(KC_RGHT) == 4); /* 进入 1 次 + 3l 的 3 次 */

    char ev[512];
    ev_summary(ev, sizeof(ev));
    char msg[640];
    snprintf(msg, sizeof(msg), "mode=%s，Shift+Right×%d，宿主=[%s]", mode_name(kv_get_mode()),
             ev_count_shifted(KC_RGHT), ev);
    tc_done(&t, msg);
}

/* ==========================================================================
 * §11 不提供的功能：H/M/L/百分号/星号 —— 应 KC_NO 或原样透传（不是方向/搜索命令）。
 * ========================================================================== */
static void test_unsupported_one(const char *id, uint16_t base, bool shift) {
    tcase_t t;
    tc_begin(&t, id);
    reset();
    EXPECT(&t, enter_normal());

    if (shift) press(KC_LSFT);
    bool p = press(base);
    run_ms(4);
    bool r = release(base);
    if (shift) release(KC_LSFT);
    run_ms(20);
    collect_events();

    if (p) {
        /* 透传路径：宿主必须收到这个字面键。 */
        EXPECT(&t, r == true);
        EXPECT(&t, ev_count((uint8_t)(base & 0xFF)) == 1);
        if (shift) EXPECT(&t, ev_count_shifted((uint8_t)(base & 0xFF)) == 1);
    } else {
        /* KC_NO 路径：消费且不产生任何宿主键。 */
        EXPECT(&t, r == false);
        EXPECT(&t, s_ev_n == 0);
    }

    /* 无论哪种，都不能变成方向/行首尾命令。 */
    EXPECT(&t, ev_count(KC_LEFT) == 0);
    EXPECT(&t, ev_count(KC_RGHT) == 0);
    EXPECT(&t, ev_count(KC_UP) == 0);
    EXPECT(&t, ev_count(KC_DOWN) == 0);
    EXPECT(&t, ev_count(KC_HOME) == 0);
    EXPECT(&t, ev_count(KC_END) == 0);
    EXPECT(&t, kv_get_mode() == KV_MODE_NORMAL);

    char ev[512];
    ev_summary(ev, sizeof(ev));
    char msg[700];
    snprintf(msg, sizeof(msg), "pipeline=%s（%s），mode=%s，宿主=[%s]", p ? "透传" : "消费",
             p ? "QMK 收到字面键" : "KC_NO 不发键", mode_name(kv_get_mode()), ev);
    tc_done(&t, msg);
}

static void test_unsupported_section(void) {
    test_unsupported_one("§11 H — 屏幕首行动作不提供（Shift+H 透传）", KC_H, true);
    test_unsupported_one("§11 M — 屏幕中间动作不提供（Shift+M 透传）", (uint16_t)KV_M, true);
    test_unsupported_one("§11 L — 屏幕末行动作不提供（Shift+L 透传）", KC_L, true);
    test_unsupported_one("§11 % — 括号匹配不提供（Shift+5 透传）", KC_5, true);
    test_unsupported_one("§11 * — 搜索当前词不提供（Shift+8 透传）", KC_8, true);
}

/* ==========================================================================
 * §10 RGB 状态色（直接调用 vim_rgb_state_color）。
 * ========================================================================== */
typedef struct {
    const char *id;
    bool        enabled;
    kv_mode_t   mode;
    bool        pending;
    bool        mouse;
    uint8_t     r, g, b;
} rgb_case_t;

static void test_rgb_section(void) {
    static const rgb_case_t cases[] = {
        {"§10 RGB — Insert 绿 #00FF00", true, KV_MODE_INSERT, false, false, 0x00, 0xFF, 0x00},
        {"§10 RGB — Normal 蓝 #0000FF", true, KV_MODE_NORMAL, false, false, 0x00, 0x00, 0xFF},
        {"§10 RGB — Visual 紫 #800080", true, KV_MODE_VISUAL, false, false, 0x80, 0x00, 0x80},
        {"§10 RGB — Visual-Line 洋红 #FF0080", true, KV_MODE_VISUAL_LINE, false, false, 0xFF, 0x00, 0x80},
        {"§10 RGB — vim off 红 #FF0000", false, KV_MODE_INSERT, false, false, 0xFF, 0x00, 0x00},
        {"§10 RGB — Normal pending 黄 #FFFF00", true, KV_MODE_NORMAL, true, false, 0xFF, 0xFF, 0x00},
        {"§10 RGB — 鼠标模式 青 #00FFFF", true, KV_MODE_MOUSE, false, true, 0x00, 0xFF, 0xFF},
    };

    for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        const rgb_case_t *c = &cases[i];
        tcase_t           t;
        tc_begin(&t, c->id);

        uint8_t r = 0xAA, g = 0xAA, b = 0xAA;
        vim_rgb_state_color(c->enabled, c->mode, c->pending, c->mouse, &r, &g, &b);

        EXPECT(&t, r == c->r);
        EXPECT(&t, g == c->g);
        EXPECT(&t, b == c->b);

        char msg[160];
        snprintf(msg, sizeof(msg), "RGB=#%02X%02X%02X，期望 #%02X%02X%02X", r, g, b, c->r, c->g, c->b);
        tc_done(&t, msg);
    }
}

/* ========================================================================== */
int main(void) {
    printf("== test_func_visual_a: 按 readme §4/§5/§6/§7（+§10/§11）验证 ==\n");

    test_insert_section();
    test_insert_typing_passthrough();

    test_count_3j();
    test_count_2d3w();

    test_prefix_gg();
    test_prefix_g_other();
    test_prefix_g_nonvim();
    test_prefix_ZZ();
    test_prefix_Z_other();
    test_prefix_z();

    test_visual_v_enter();
    test_visual_V_enter();
    test_visual_esc(false);
    test_visual_esc(true);
    test_visual_d();
    test_visual_y();
    test_visual_c();
    test_vline_d();
    test_vline_y();
    test_vline_c();
    test_visual_o_swap(false);
    test_visual_o_swap(true);
    test_visual_count();

    test_unsupported_section();
    test_rgb_section();

    printf("\n== 汇总: pass=%d fail=%d ==\n", g_pass, g_fail);
    if (g_failed_n > 0) {
        printf("未实现 / 与功能要求不符（红）:\n");
        for (int i = 0; i < g_failed_n; i++) printf("  - %s\n", g_failed[i]);
    }
    return g_fail ? 1 : 0;
}
