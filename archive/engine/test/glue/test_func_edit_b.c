/* test_func_edit_b.c — vim/readme.md §3「编辑」的**功能**测试（B 组）。
 *
 * 只依据 vim/readme.md §3 / §3.1 / §3.2 / §3.3 的功能要求编写，不参考其它测试
 * 文件或另一子代理的结论。测试对象是共享层（engine + qmk/vim_glue.c +
 * qmk/vim_keymap_common.c）实际发给宿主的按键，全部断言落在 host_trace 上：
 * host_frame.c 的帧感知宿主模型在每次 1ms 采样时记录它**真正收到**的 HID 报告
 * （mods + 最多 6 个 key），而不是 qmk_stub.h 的调用日志。
 *
 * 驱动方式与 test_host_frames.c 相同：
 *   - vim_pipeline_process() 喂物理按键；返回 true（QMK 极性透传）时才
 *     register/unregister，与 keymap 的 process_record_user 一致；
 *   - 每个虚拟毫秒 host_advance_1ms() + vim_keymap_common_task()，绝不用
 *     kv_emit_flush_now()——否则整条命令塌进一帧，测不出真实宿主序列；
 *   - 端点用 HOST_KEEP_FIRST（单槽、端点忙时丢弃新报告）最严格模型：任何
 *     未留出 VIM_TAP_GAP_MS(15ms) 的相邻 tap 都会在 trace 里丢键。
 *
 * trace → 事件的解码：6KRO 报文一次最多 6 键，本测试的每条命令都是一次一个
 * 键地 tap，故把每个「含键」报告解码成一个事件 (mods, key)；只改修饰位、不含
 * 键的报告（物理 Shift 按下/抬起、tap 松开）不产生事件。
 *
 * 用法（由父任务给出）：
 *   cd /tmp/gluework/qmk-vim-fn/engine &&
 *   cc -std=c11 -O2 -Iinclude -Isrc -DKV_HOST_FRAME_MODEL -DVIM_TAP_GAP_MS=15 \
 *      -DQMK_KEYBOARD_H='"qmk_stub.h"' -Itest/glue -I/tmp/gluework \
 *      -o /tmp/t_edit_b src/*.c ../qmk/vim_glue.c ../qmk/vim_keymap_common.c \
 *      test/glue/host_frame.c test/glue/test_func_edit_b.c
 *
 * 每条编号对应 readme §3 的一项功能；实现存在则 PASS，缺失/行为不符则 FAIL
 * （FAIL 行给出具体断言），程序返回码 = FAIL 的条目数是否为 0。
 */
#include <stdio.h>
#include <string.h>

#include "qmk_stub.h"
#include "host_frame.h"
#include "qmk-vim-fn/engine/include/kv.h"
#include "qmk-vim-fn/qmk/vim_glue.h"
#include "qmk-vim-fn/qmk/vim_keymap_common.h"

/* qmk_stub.h 声明 extern；恰好一个 TU 定义。 */
layer_state_t layer_state         = 0;
layer_state_t default_layer_state = 0;

/* 共享层的键盘配置：本测试直接驱动引擎状态机（0xFF = legacy），不启用
 * NORMAL/VISUAL 层映射，因此 h/j/k/l 等以普通键码形式进入 pipeline。 */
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

/* ======================================================================
 * 按键驱动
 * ====================================================================== */

static bool press(uint16_t kc) {
    keyrecord_t r = {0};
    r.event.pressed = true;
    bool pass = vim_pipeline_process(kc, &r, &g_cfg);
    if (pass) register_code(kc); /* 透传：与 process_record_user 一样交给 QMK */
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

/* 打一个带物理 Shift 的键（S/C/D/X/Y/P/J 与 $）。Shift 按住时 pipeline 把
 * 键码折成 KV_C_*；先松 Shift，命令队列在随后的 drain 里才发往宿主。 */
static void tap_shifted(uint16_t kc) {
    press(KC_LSFT);
    tap(kc);
    release(KC_LSFT);
}

/* 每虚拟毫秒推进宿主时钟并跑一次 matrix_scan 级别的 task()。900ms 足够排空
 * 任何被测试命令（最长 11 键 × (15ms gap + 1ms) ≈ 176ms）。 */
static void drain(void) {
    for (int i = 0; i < 900; i++) {
        host_advance_1ms();
        vim_keymap_common_task(host_now_ms());
    }
}

static void reset(void) {
    layer_state         = 0;
    default_layer_state = 0;
    vim_keymap_common_init(); /* 重置 engine/glue/shared 静态状态，回到 INSERT */
    host_reset(1, HOST_KEEP_FIRST, HOST_WAIT_YIELD); /* 最严格的单槽端点 */
}

/* 开机在 INSERT；第一次无宽限的 Esc 进入 NORMAL（不发键）。 */
static void enter_normal(void) {
    tap(KC_ESC);
    for (int i = 0; i < 40; i++) {
        host_advance_1ms();
        vim_keymap_common_task(host_now_ms());
    }
}

/* ======================================================================
 * host_trace → (mods, key) 事件序列
 * ====================================================================== */

typedef struct {
    uint8_t mods;
    uint8_t key;
} ev_t;

#define EV(m, k) { (uint8_t)(m), (uint8_t)(k) }
#define EV_N(a)  ((int)(sizeof(a) / sizeof((a)[0])))

static int trace_mark(void) { return host_trace_len(); }

/* 从 from 开始收集含键报告，按采样顺序展开成事件。 */
static int collect(int from, ev_t *out, int cap) {
    int n = 0;
    for (int i = from; i < host_trace_len(); i++) {
        const kbd_report_t *r = host_trace(i);
        for (int k = 0; k < 6; k++) {
            if (r->keys[k] == 0) continue;
            if (n < cap) {
                out[n].mods = r->mods;
                out[n].key  = r->keys[k];
            }
            n++;
        }
    }
    return (n > cap) ? cap : n;
}

static bool ev_same(ev_t a, ev_t b) { return a.mods == b.mods && a.key == b.key; }

static bool seq_equal(const ev_t *a, int na, const ev_t *b, int nb) {
    if (na != nb) return false;
    for (int i = 0; i < na; i++) {
        if (!ev_same(a[i], b[i])) return false;
    }
    return true;
}

/* 连续子序列匹配（功能要求给的是相邻按键的固定序列）。 */
static bool has_seq(const ev_t *ev, int n, const ev_t *s, int sn) {
    if (sn <= 0) return true;
    for (int i = 0; i + sn <= n; i++) {
        int ok = 1;
        for (int j = 0; j < sn; j++) {
            if (!ev_same(ev[i + j], s[j])) { ok = 0; break; }
        }
        if (ok) return true;
    }
    return false;
}

static int count_ev(const ev_t *ev, int n, uint8_t mods, uint8_t key) {
    int c = 0;
    for (int i = 0; i < n; i++) {
        if (ev[i].mods == mods && ev[i].key == key) c++;
    }
    return c;
}

static int find_ev_from(const ev_t *ev, int n, uint8_t mods, uint8_t key, int from) {
    for (int i = (from > 0) ? from : 0; i < n; i++) {
        if (ev[i].mods == mods && ev[i].key == key) return i;
    }
    return -1;
}

/* ---- 打印辅助：把事件序列变成 "S+RIGHT, C+X" 这种证据 ---- */
static size_t app(char *buf, size_t cap, size_t off, const char *s) {
    while (*s && off + 1 < cap) buf[off++] = *s++;
    buf[off] = 0;
    return off;
}

static void key_label(uint8_t k, char *buf, size_t cap) {
    switch (k) {
        case KV_LEFT:  snprintf(buf, cap, "LEFT");  return;
        case KV_RGHT:  snprintf(buf, cap, "RIGHT"); return;
        case KV_UP:    snprintf(buf, cap, "UP");    return;
        case KV_DOWN:  snprintf(buf, cap, "DOWN");  return;
        case KV_HOME:  snprintf(buf, cap, "HOME");  return;
        case KV_END:   snprintf(buf, cap, "END");   return;
        case KV_DEL:   snprintf(buf, cap, "DEL");   return;
        case KV_BSPC:  snprintf(buf, cap, "BSPC");  return;
        case KV_TAB:   snprintf(buf, cap, "TAB");   return;
        case KV_SPC:   snprintf(buf, cap, "SPC");   return;
        case KV_ENT:   snprintf(buf, cap, "ENTER"); return;
        case KV_ESC:   snprintf(buf, cap, "ESC");   return;
        default: break;
    }
    if (k >= KV_A && k <= KV_Z) {
        snprintf(buf, cap, "%c", (char)('A' + (k - KV_A)));
    } else if (k >= KV_1 && k <= KV_9) {
        snprintf(buf, cap, "%c", (char)('1' + (k - KV_1)));
    } else if (k == KV_0) {
        snprintf(buf, cap, "0");
    } else {
        snprintf(buf, cap, "0x%02X", (unsigned)k);
    }
}

static void ev_label(ev_t ev, char *buf, size_t cap) {
    size_t o = 0;
    char   k[16];
    buf[0] = 0;
    if (ev.mods & (MOD_BIT_LCTRL | MOD_BIT_RCTRL)) o = app(buf, cap, o, "C+");
    if (ev.mods & (MOD_BIT_LSHIFT | MOD_BIT_RSHIFT)) o = app(buf, cap, o, "S+");
    if (ev.mods & (MOD_BIT_LALT | MOD_BIT_RALT)) o = app(buf, cap, o, "A+");
    if (ev.mods & (MOD_BIT_LGUI | MOD_BIT_RGUI)) o = app(buf, cap, o, "G+");
    key_label(ev.key, k, sizeof(k));
    app(buf, cap, o, k);
}

static void print_ev(const ev_t *ev, int n) {
    if (n == 0) {
        printf("(none)");
        return;
    }
    for (int i = 0; i < n; i++) {
        char b[48];
        ev_label(ev[i], b, sizeof(b));
        printf("%s%s", (i == 0) ? "" : ", ", b);
    }
}

static const char *mode_name(kv_mode_t m) {
    switch (m) {
        case KV_MODE_INSERT:      return "INSERT";
        case KV_MODE_NORMAL:      return "NORMAL";
        case KV_MODE_VISUAL:      return "VISUAL";
        case KV_MODE_VISUAL_LINE: return "VISUAL-LINE";
        default:                  return "OTHER";
    }
}

/* ======================================================================
 * 断言计数
 * ====================================================================== */

static int g_pass, g_fail;      /* 断言级 */
static int g_item_pass, g_item_fail; /* 条目级 */

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (cond) {                                                          \
            g_pass++;                                                        \
        } else {                                                             \
            g_fail++;                                                        \
            printf("       FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);    \
        }                                                                    \
    } while (0)

static void item_result(int no, const char *name, int fail_before) {
    if (g_fail == fail_before) {
        g_item_pass++;
        printf("[PASS] %2d. %s\n", no, name);
    } else {
        g_item_fail++;
        printf("[FAIL] %2d. %s  (%d 个断言失败)\n", no, name, g_fail - fail_before);
    }
}

/* ======================================================================
 * 期望序列（来自 readme §3 的宿主按键要求）
 * ====================================================================== */

#define CS (MOD_BIT_LCTRL | MOD_BIT_LSHIFT)

/* x：选中光标下 1 字符（Shift+→）后 Ctrl+X（写无名寄存器）。 */
static const ev_t S_X[] = {
    EV(MOD_BIT_LSHIFT, KV_RGHT),
    EV(MOD_BIT_LCTRL,  KV_X),
};

/* X：Shift+← + Ctrl+C + Backspace（不用剪切，避免列 0 空选区被当剪切整行）。 */
static const ev_t S_XUP[] = {
    EV(MOD_BIT_LSHIFT, KV_LEFT),
    EV(MOD_BIT_LCTRL,  KV_C),
    EV(0,              KV_BSPC),
};

/* C / D：选中到行尾后 Ctrl+X。 */
static const ev_t S_C_OR_D[] = {
    EV(MOD_BIT_LSHIFT, KV_END),
    EV(MOD_BIT_LCTRL,  KV_X),
};

/* S ≡ cc：Home,Home,Shift+End,Shift+→ 选中整行（含换行），Ctrl+X，
 * 再 Shift+Enter,← 造出 Vim 的空行；随后进入 Insert（入口 i 不发键）。 */
static const ev_t S_CC[] = {
    EV(0,              KV_HOME),
    EV(0,              KV_HOME),
    EV(MOD_BIT_LSHIFT, KV_END),
    EV(MOD_BIT_LSHIFT, KV_RGHT),
    EV(MOD_BIT_LCTRL,  KV_X),
    EV(MOD_BIT_LSHIFT, KV_ENT),
    EV(0,              KV_LEFT),
};

/* Y ≡ yy：行级复制（含换行），Ctrl+C 后补 Esc 取消宿主残留选区。 */
static const ev_t S_Y[] = {
    EV(0,              KV_HOME),
    EV(0,              KV_HOME),
    EV(MOD_BIT_LSHIFT, KV_END),
    EV(MOD_BIT_LSHIFT, KV_RGHT),
    EV(MOD_BIT_LCTRL,  KV_C),
    EV(0,              KV_ESC),
    EV(0,              KV_UP),
};

/* p：字符级 = 先 →；行级 = 先 End,→；随后 Ctrl+V。 */
static const ev_t S_P_CHAR[] = {
    EV(0,              KV_RGHT),
    EV(MOD_BIT_LCTRL,  KV_V),
};
static const ev_t S_P_LINE[] = {
    EV(0,              KV_END),
    EV(0,              KV_RGHT),
    EV(MOD_BIT_LCTRL,  KV_V),
};

/* P：直接 Ctrl+V（字符级/行级相同）。 */
static const ev_t S_PUP[] = {
    EV(MOD_BIT_LCTRL, KV_V),
};

/* J：End + Space + Delete + ←（光标留在插入的空格上）。 */
static const ev_t S_JOIN[] = {
    EV(0, KV_END),
    EV(0, KV_SPC),
    EV(0, KV_DEL),
    EV(0, KV_LEFT),
};

/* u：Ctrl+Z 单次。 */
static const ev_t S_UNDO[] = {
    EV(MOD_BIT_LCTRL, KV_Z),
};

/* 操作符 + 动作的宿主骨架。 */
static const ev_t S_DW[] = { /* cw 共用：Ctrl+Shift+→ 选到下一词首，再 Ctrl+X */
    EV(CS,             KV_RGHT),
    EV(MOD_BIT_LCTRL,  KV_X),
};
static const ev_t S_D0[] = {
    EV(MOD_BIT_LSHIFT, KV_HOME),
    EV(MOD_BIT_LCTRL,  KV_X),
};
static const ev_t S_DG_CORE[] = { /* dG：Ctrl+Shift+End 选到文档末，再 Ctrl+X */
    EV(CS,             KV_END),
    EV(MOD_BIT_LCTRL,  KV_X),
};
static const ev_t S_YE_CORE[] = { /* ye：Ctrl+Shift+→ 选到词尾，再 Ctrl+C */
    EV(CS,             KV_RGHT),
    EV(MOD_BIT_LCTRL,  KV_C),
};

/* 行操作骨架。 */
static const ev_t S_LINE_DEL_CORE[] = { /* dd：选区含行尾换行后一次 Ctrl+X */
    EV(MOD_BIT_LSHIFT, KV_END),
    EV(MOD_BIT_LSHIFT, KV_RGHT),
    EV(MOD_BIT_LCTRL,  KV_X),
};
static const ev_t S_LINE_YANK_CORE[] = { /* yy：Ctrl+C 后补 Esc 取消宿主选区 */
    EV(MOD_BIT_LSHIFT, KV_END),
    EV(MOD_BIT_LSHIFT, KV_RGHT),
    EV(MOD_BIT_LCTRL,  KV_C),
};
static const ev_t S_CC_CORE[] = { /* cc/Ncc：删整行后留一个空行 */
    EV(MOD_BIT_LSHIFT, KV_END),
    EV(MOD_BIT_LSHIFT, KV_RGHT),
    EV(MOD_BIT_LCTRL,  KV_X),
    EV(MOD_BIT_LSHIFT, KV_ENT),
    EV(0,              KV_LEFT),
};

/* 缩进。 */
static const ev_t S_GT_GT[] = { /* >>：行首插 Tab */
    EV(0, KV_HOME),
    EV(0, KV_TAB),
};
static const ev_t S_LT_LT[] = { /* <<：行首插 Shift+Tab */
    EV(0,              KV_HOME),
    EV(MOD_BIT_LSHIFT, KV_TAB),
};
static const ev_t S_GT_MOTION_CORE[] = { /* >j：整行范围上 Tab */
    EV(MOD_BIT_LSHIFT, KV_END),
    EV(MOD_BIT_LSHIFT, KV_RGHT),
    EV(0,              KV_TAB),
};
static const ev_t S_LT_MOTION_CORE[] = { /* <j：整行范围上 Shift+Tab */
    EV(MOD_BIT_LSHIFT, KV_END),
    EV(MOD_BIT_LSHIFT, KV_RGHT),
    EV(MOD_BIT_LSHIFT, KV_TAB),
};

/* ======================================================================
 * 场景（只发物理按键；drain 由 capture 负责）
 * ====================================================================== */

static void s_x(void)        { tap(KC_X); }
static void s_s(void)        { tap(KC_S); }
static void s_X(void)        { tap_shifted(KC_X); }
static void s_S(void)        { tap_shifted(KC_S); }
static void s_C(void)        { tap_shifted(KC_C); }
static void s_D(void)        { tap_shifted(KC_D); }
static void s_Y(void)        { tap_shifted(KC_Y); }
static void s_yy(void)       { tap(KC_Y); tap(KC_Y); }
static void s_p(void)        { tap(KC_P); }
static void s_P(void)        { tap_shifted(KC_P); }
static void s_J(void)        { tap_shifted(KC_J); }
static void s_u(void)        { tap(KV_U); } /* qmk_stub.h 未定义 KC_U，KV_U 同值 0x18 */
static void s_dot(void)      { tap(KC_DOT); }
static void s_w(void)        { tap(KC_W); }
static void s_dw(void)       { tap(KC_D); tap(KC_W); }
static void s_d_dollar(void) { tap(KC_D); tap_shifted(KC_4); }
static void s_d0(void)       { tap(KC_D); tap(KC_0); }
static void s_dG(void)       { tap(KC_D); tap_shifted(KC_G); }
static void s_ye(void)       { tap(KC_Y); tap(KC_E); }
static void s_cw(void)       { tap(KC_C); tap(KC_W); }
static void s_dd(void)       { tap(KC_D); tap(KC_D); }
static void s_3dd(void)      { tap(KC_3); tap(KC_D); tap(KC_D); }
static void s_2yy(void)      { tap(KC_2); tap(KC_Y); tap(KC_Y); }
static void s_cc(void)       { tap(KC_C); tap(KC_C); }
static void s_2cc(void)      { tap(KC_2); tap(KC_C); tap(KC_C); }
static void s_gtgt(void)     { tap_shifted(KC_DOT); tap_shifted(KC_DOT); }
static void s_ltlt(void)     { tap_shifted(KC_COMM); tap_shifted(KC_COMM); }
static void s_gt_motion(void) { tap_shifted(KC_DOT); tap(KC_J); }
static void s_lt_motion(void) { tap_shifted(KC_COMM); tap(KC_J); }

/* 从 INSERT 起跑一条命令，返回该命令的宿主事件序列。 */
static int capture(void (*cmd)(void), ev_t *ev, int cap) {
    reset();
    enter_normal();
    int m = trace_mark();
    cmd();
    drain();
    return collect(m, ev, cap);
}

/* 先跑 pre（排空），再跑 cmd，只返回 cmd 的事件。 */
static int capture_after(void (*pre)(void), void (*cmd)(void), ev_t *ev, int cap) {
    reset();
    enter_normal();
    pre();
    drain();
    int m = trace_mark();
    cmd();
    drain();
    return collect(m, ev, cap);
}

/* ======================================================================
 * 1. x
 * ====================================================================== */
static void test_01_x(void) {
    int f0 = g_fail;
    ev_t ev[64];
    reset();
    enter_normal();
    int m = trace_mark();
    tap(KC_X);
    drain();
    int n = collect(m, ev, 64);

    printf("       x trace: ");
    print_ev(ev, n);
    printf(" | mode=%s\n", mode_name(kv_get_mode()));

    CHECK(seq_equal(ev, n, S_X, EV_N(S_X)));
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    item_result(1, "x -> Shift+Right + Ctrl+X（写无名寄存器，字符级）", f0);
}

/* ======================================================================
 * 2. s
 * ====================================================================== */
static void test_02_s(void) {
    int f0 = g_fail;
    ev_t ev[64];
    reset();
    enter_normal();
    int m = trace_mark();
    tap(KC_S);
    drain();
    int n = collect(m, ev, 64);

    printf("       s trace: ");
    print_ev(ev, n);
    printf(" | mode=%s\n", mode_name(kv_get_mode()));

    CHECK(seq_equal(ev, n, S_X, EV_N(S_X)));
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    item_result(2, "s -> Shift+Right + Ctrl+X + 进 Insert", f0);
}

/* ======================================================================
 * 3. X
 * ====================================================================== */
static void test_03_X(void) {
    int f0 = g_fail;
    ev_t ev[64];
    reset();
    enter_normal();
    int m = trace_mark();
    tap_shifted(KC_X);
    drain();
    int n = collect(m, ev, 64);

    printf("       X trace: ");
    print_ev(ev, n);
    printf(" | mode=%s\n", mode_name(kv_get_mode()));

    CHECK(seq_equal(ev, n, S_XUP, EV_N(S_XUP)));
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    item_result(3, "X -> Shift+Left + Ctrl+C + Backspace（不用剪切）", f0);
}

/* ======================================================================
 * 4. S ≡ cc
 * ====================================================================== */
static void test_04_S_equiv_cc(void) {
    int f0 = g_fail;
    ev_t evS[64], evcc[64];
    int nS, ncc;
    kv_mode_t modeS, modecc;

    reset();
    enter_normal();
    int m = trace_mark();
    tap_shifted(KC_S);
    drain();
    nS    = collect(m, evS, 64);
    modeS = kv_get_mode();

    reset();
    enter_normal();
    m = trace_mark();
    tap(KC_C);
    tap(KC_C);
    drain();
    ncc    = collect(m, evcc, 64);
    modecc = kv_get_mode();

    printf("       S : ");
    print_ev(evS, nS);
    printf(" | mode=%s\n", mode_name(modeS));
    printf("       cc: ");
    print_ev(evcc, ncc);
    printf(" | mode=%s | identical=%s\n", mode_name(modecc),
           seq_equal(evS, nS, evcc, ncc) ? "yes" : "no");

    CHECK(modeS == KV_MODE_INSERT);
    CHECK(modecc == KV_MODE_INSERT);
    CHECK(seq_equal(evS, nS, evcc, ncc));               /* S ≡ cc */
    CHECK(seq_equal(evS, nS, S_CC, EV_N(S_CC)));        /* 留空行 + 行级寄存器 */
    item_result(4, "S ≡ cc（留一个空行、行级寄存器、进 Insert）", f0);
}

/* ======================================================================
 * 5. C
 * ====================================================================== */
static void test_05_C(void) {
    int f0 = g_fail;
    ev_t ev[64];
    reset();
    enter_normal();
    int m = trace_mark();
    tap_shifted(KC_C);
    drain();
    int n = collect(m, ev, 64);

    printf("       C trace: ");
    print_ev(ev, n);
    printf(" | mode=%s\n", mode_name(kv_get_mode()));

    CHECK(seq_equal(ev, n, S_C_OR_D, EV_N(S_C_OR_D)));
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    item_result(5, "C -> Shift+End + Ctrl+X + 进 Insert", f0);
}

/* ======================================================================
 * 6. D
 * ====================================================================== */
static void test_06_D(void) {
    int f0 = g_fail;
    ev_t ev[64];
    reset();
    enter_normal();
    int m = trace_mark();
    tap_shifted(KC_D);
    drain();
    int n = collect(m, ev, 64);

    printf("       D trace: ");
    print_ev(ev, n);
    printf(" | mode=%s\n", mode_name(kv_get_mode()));

    CHECK(seq_equal(ev, n, S_C_OR_D, EV_N(S_C_OR_D)));
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    item_result(6, "D -> Shift+End + Ctrl+X", f0);
}

/* ======================================================================
 * 7. Y ≡ yy
 * ====================================================================== */
static void test_07_Y_equiv_yy(void) {
    int f0 = g_fail;
    ev_t evY[64], evyy[64];
    int nY, nyy;

    reset();
    enter_normal();
    int m = trace_mark();
    tap_shifted(KC_Y);
    drain();
    nY = collect(m, evY, 64);

    reset();
    enter_normal();
    m = trace_mark();
    tap(KC_Y);
    tap(KC_Y);
    drain();
    nyy = collect(m, evyy, 64);

    printf("       Y : ");
    print_ev(evY, nY);
    printf("\n       yy: ");
    print_ev(evyy, nyy);
    printf("\n       identical=%s | mode=%s\n",
           seq_equal(evY, nY, evyy, nyy) ? "yes" : "no", mode_name(kv_get_mode()));

    CHECK(seq_equal(evY, nY, evyy, nyy));          /* Y ≡ yy，不是 y$ */
    CHECK(seq_equal(evY, nY, S_Y, EV_N(S_Y)));     /* 行级复制 + Esc 取消选区 */
    item_result(7, "Y ≡ yy（行级复制；Ctrl+C 后补 Esc）", f0);
}

/* ======================================================================
 * 8. p
 * ====================================================================== */
static void test_08_p(void) {
    int f0 = g_fail;
    ev_t ev[64];
    int n;

    n = capture_after(s_x, s_p, ev, 64);
    printf("       p(char, after x): ");
    print_ev(ev, n);
    printf("\n");
    CHECK(seq_equal(ev, n, S_P_CHAR, EV_N(S_P_CHAR)));
    CHECK(count_ev(ev, n, MOD_BIT_LCTRL, KV_V) == 1);

    n = capture_after(s_yy, s_p, ev, 64);
    printf("       p(line, after yy): ");
    print_ev(ev, n);
    printf("\n");
    CHECK(seq_equal(ev, n, S_P_LINE, EV_N(S_P_LINE)));

    n = capture_after(s_Y, s_p, ev, 64);
    printf("       p(line, after Y): ");
    print_ev(ev, n);
    printf("\n");
    CHECK(seq_equal(ev, n, S_P_LINE, EV_N(S_P_LINE)));

    n = capture_after(s_dw, s_p, ev, 64);
    printf("       p(char, after dw): ");
    print_ev(ev, n);
    printf("\n");
    CHECK(seq_equal(ev, n, S_P_CHAR, EV_N(S_P_CHAR)));

    n = capture_after(s_dd, s_p, ev, 64);
    printf("       p(line, after dd): ");
    print_ev(ev, n);
    printf("\n");
    CHECK(seq_equal(ev, n, S_P_LINE, EV_N(S_P_LINE)));

    item_result(8, "p -> Ctrl+V（字符级先 →；行级先 End,→；按最近写剪贴板命令定位）", f0);
}

/* ======================================================================
 * 9. P
 * ====================================================================== */
static void test_09_P(void) {
    int f0 = g_fail;
    ev_t ev[64];
    int n;

    n = capture_after(s_x, s_P, ev, 64);
    printf("       P(char, after x): ");
    print_ev(ev, n);
    printf("\n");
    CHECK(seq_equal(ev, n, S_PUP, EV_N(S_PUP)));

    n = capture_after(s_yy, s_P, ev, 64);
    printf("       P(line, after yy): ");
    print_ev(ev, n);
    printf("\n");
    CHECK(seq_equal(ev, n, S_PUP, EV_N(S_PUP)));

    item_result(9, "P -> Ctrl+V（不定位；字符级/行级一致）", f0);
}

/* ======================================================================
 * 10. J
 * ====================================================================== */
static void test_10_J(void) {
    int f0 = g_fail;
    ev_t ev[64];
    reset();
    enter_normal();
    int m = trace_mark();
    tap_shifted(KC_J);
    drain();
    int n = collect(m, ev, 64);

    printf("       J trace: ");
    print_ev(ev, n);
    printf(" | mode=%s\n", mode_name(kv_get_mode()));

    CHECK(seq_equal(ev, n, S_JOIN, EV_N(S_JOIN)));
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    item_result(10, "J -> End + Space + Delete + ←（光标留在空格上）", f0);
}

/* ======================================================================
 * 11. u
 * ====================================================================== */
static void test_11_u(void) {
    int f0 = g_fail;
    ev_t ev[64];
    reset();
    enter_normal();
    int m = trace_mark();
    tap(KV_U);
    drain();
    int n = collect(m, ev, 64);

    printf("       u trace: ");
    print_ev(ev, n);
    printf(" | mode=%s\n", mode_name(kv_get_mode()));

    CHECK(seq_equal(ev, n, S_UNDO, EV_N(S_UNDO)));
    CHECK(count_ev(ev, n, MOD_BIT_LCTRL, KV_Z) == 1); /* 单次 Ctrl+Z */
    item_result(11, "u -> Ctrl+Z（单次）", f0);
}

/* ======================================================================
 * 12. .
 * ====================================================================== */
static void test_12_dot(void) {
    int f0 = g_fail;
    ev_t ev1[64], ev2[64];
    int n1, n2;

    /* A: x 后 . 重放同样的宿主序列。 */
    reset();
    enter_normal();
    int m = trace_mark();
    tap(KC_X);
    drain();
    n1 = collect(m, ev1, 64);
    m  = trace_mark();
    tap(KC_DOT);
    drain();
    n2 = collect(m, ev2, 64);
    printf("       x  then . : ");
    print_ev(ev2, n2);
    printf(" | same_as_x=%s\n", seq_equal(ev2, n2, ev1, n1) ? "yes" : "no");
    CHECK(seq_equal(ev1, n1, S_X, EV_N(S_X)));
    CHECK(seq_equal(ev2, n2, ev1, n1));

    /* B: 裸移动不改变 . 的目标；w 后 . 无动作。 */
    reset();
    enter_normal();
    m  = trace_mark();
    tap(KC_W);
    drain();
    n1 = collect(m, ev1, 64);
    m  = trace_mark();
    tap(KC_DOT);
    drain();
    n2 = collect(m, ev2, 64);
    printf("       w  then . : w=");
    print_ev(ev1, n1);
    printf(" | dot emitted=");
    print_ev(ev2, n2);
    printf("\n");
    CHECK(n1 > 0);
    CHECK(n2 == 0);

    /* C: dw -> w -> . 仍重复 dw（移动不改变目标）。 */
    reset();
    enter_normal();
    m = trace_mark();
    tap(KC_D);
    tap(KC_W);
    drain();
    n1 = collect(m, ev1, 64);
    tap(KC_W);
    drain();
    m = trace_mark();
    tap(KC_DOT);
    drain();
    n2 = collect(m, ev2, 64);
    printf("       dw, w, .  : ");
    print_ev(ev2, n2);
    printf(" | same_as_dw=%s\n", seq_equal(ev2, n2, ev1, n1) ? "yes" : "no");
    CHECK(seq_equal(ev1, n1, S_DW, EV_N(S_DW)));
    CHECK(seq_equal(ev2, n2, ev1, n1));

    /* D: 纯复制 yy 不改变 . 的目标；x -> yy -> . 重复 x。 */
    reset();
    enter_normal();
    m = trace_mark();
    tap(KC_X);
    drain();
    n1 = collect(m, ev1, 64);
    tap(KC_Y);
    tap(KC_Y);
    drain();
    m = trace_mark();
    tap(KC_DOT);
    drain();
    n2 = collect(m, ev2, 64);
    printf("       x, yy, .  : ");
    print_ev(ev2, n2);
    printf(" | same_as_x=%s\n", seq_equal(ev2, n2, S_X, EV_N(S_X)) ? "yes" : "no");
    CHECK(seq_equal(ev1, n1, S_X, EV_N(S_X)));
    CHECK(seq_equal(ev2, n2, S_X, EV_N(S_X)));

    item_result(12, ". -> 重复上一次修改（移动/纯复制不改变目标）", f0);
}

/* ======================================================================
 * 13. dw / d$ / d0 / dG / ye / cw
 * ====================================================================== */
static void test_13_op_motion(void) {
    int f0 = g_fail;
    ev_t ev[64];
    int n;

    n = capture(s_dw, ev, 64);
    printf("       dw : ");
    print_ev(ev, n);
    printf("\n");
    CHECK(seq_equal(ev, n, S_DW, EV_N(S_DW)));
    CHECK(kv_get_mode() == KV_MODE_NORMAL);

    n = capture(s_d_dollar, ev, 64);
    printf("       d$ : ");
    print_ev(ev, n);
    printf("\n");
    CHECK(seq_equal(ev, n, S_C_OR_D, EV_N(S_C_OR_D)));
    CHECK(kv_get_mode() == KV_MODE_NORMAL);

    n = capture(s_d0, ev, 64);
    printf("       d0 : ");
    print_ev(ev, n);
    printf("\n");
    CHECK(seq_equal(ev, n, S_D0, EV_N(S_D0)));
    CHECK(kv_get_mode() == KV_MODE_NORMAL);

    n = capture(s_dG, ev, 64);
    printf("       dG : ");
    print_ev(ev, n);
    printf("\n");
    CHECK(has_seq(ev, n, S_DG_CORE, EV_N(S_DG_CORE)));
    CHECK(count_ev(ev, n, MOD_BIT_LCTRL, KV_X) == 1);
    CHECK(count_ev(ev, n, CS, KV_END) == 1);
    CHECK(kv_get_mode() == KV_MODE_NORMAL);

    n = capture(s_ye, ev, 64);
    printf("       ye : ");
    print_ev(ev, n);
    printf("\n");
    CHECK(has_seq(ev, n, S_YE_CORE, EV_N(S_YE_CORE)));
    CHECK(count_ev(ev, n, MOD_BIT_LCTRL, KV_C) == 1);
    CHECK(count_ev(ev, n, MOD_BIT_LCTRL, KV_X) == 0);
    CHECK(kv_get_mode() == KV_MODE_NORMAL);

    n = capture(s_cw, ev, 64);
    printf("       cw : ");
    print_ev(ev, n);
    printf("\n");
    CHECK(seq_equal(ev, n, S_DW, EV_N(S_DW)));
    CHECK(kv_get_mode() == KV_MODE_INSERT);

    item_result(13, "dw / d$ / d0 / dG / ye / cw", f0);
}

/* ======================================================================
 * 14. dd / Ndd / yy / Nyy / cc / Ncc
 * ====================================================================== */
static void test_14_line_ops(void) {
    int f0 = g_fail;
    ev_t ev[64];
    int n, ix, ie;

    /* dd：一次 Ctrl+X，选区含行尾换行。 */
    n = capture(s_dd, ev, 64);
    printf("       dd  : ");
    print_ev(ev, n);
    printf(" | mode=%s\n", mode_name(kv_get_mode()));
    CHECK(has_seq(ev, n, S_LINE_DEL_CORE, EV_N(S_LINE_DEL_CORE)));
    CHECK(count_ev(ev, n, MOD_BIT_LCTRL, KV_X) == 1);
    CHECK(count_ev(ev, n, 0, KV_HOME) >= 1);
    CHECK(kv_get_mode() == KV_MODE_NORMAL);

    /* 3dd：2 次 Shift+Down（3 行），再 Shift+End/→/Ctrl+X。 */
    n = capture(s_3dd, ev, 64);
    printf("       3dd : ");
    print_ev(ev, n);
    printf(" | mode=%s\n", mode_name(kv_get_mode()));
    CHECK(count_ev(ev, n, MOD_BIT_LSHIFT, KV_DOWN) == 2);
    CHECK(has_seq(ev, n, S_LINE_DEL_CORE, EV_N(S_LINE_DEL_CORE)));
    CHECK(count_ev(ev, n, MOD_BIT_LCTRL, KV_X) == 1);
    CHECK(kv_get_mode() == KV_MODE_NORMAL);

    /* yy：Ctrl+C 后补 Esc 取消宿主残留选区。 */
    n = capture(s_yy, ev, 64);
    printf("       yy  : ");
    print_ev(ev, n);
    printf("\n");
    CHECK(has_seq(ev, n, S_LINE_YANK_CORE, EV_N(S_LINE_YANK_CORE)));
    CHECK(count_ev(ev, n, MOD_BIT_LCTRL, KV_C) == 1);
    ix = find_ev_from(ev, n, MOD_BIT_LCTRL, KV_C, 0);
    ie = find_ev_from(ev, n, 0, KV_ESC, (ix >= 0) ? ix + 1 : 0);
    CHECK(ix >= 0 && ie > ix); /* Esc 在 Ctrl+C 之后 */
    CHECK(kv_get_mode() == KV_MODE_NORMAL);

    /* 2yy：1 次 Shift+Down（2 行）。 */
    n = capture(s_2yy, ev, 64);
    printf("       2yy : ");
    print_ev(ev, n);
    printf("\n");
    CHECK(count_ev(ev, n, MOD_BIT_LSHIFT, KV_DOWN) == 1);
    CHECK(has_seq(ev, n, S_LINE_YANK_CORE, EV_N(S_LINE_YANK_CORE)));
    CHECK(find_ev_from(ev, n, MOD_BIT_LCTRL, KV_C, 0) >= 0);
    CHECK(kv_get_mode() == KV_MODE_NORMAL);

    /* cc：删整行后留一个空行（Shift+Enter,←）并进 Insert。 */
    n = capture(s_cc, ev, 64);
    printf("       cc  : ");
    print_ev(ev, n);
    printf(" | mode=%s\n", mode_name(kv_get_mode()));
    CHECK(has_seq(ev, n, S_CC_CORE, EV_N(S_CC_CORE)));
    CHECK(count_ev(ev, n, MOD_BIT_LCTRL, KV_X) == 1);
    CHECK(count_ev(ev, n, MOD_BIT_LSHIFT, KV_ENT) == 1);
    CHECK(kv_get_mode() == KV_MODE_INSERT);

    /* 2cc：1 次 Shift+Down（2 行），同样留一个空行 + Insert。 */
    n = capture(s_2cc, ev, 64);
    printf("       2cc : ");
    print_ev(ev, n);
    printf(" | mode=%s\n", mode_name(kv_get_mode()));
    CHECK(count_ev(ev, n, MOD_BIT_LSHIFT, KV_DOWN) == 1);
    CHECK(has_seq(ev, n, S_CC_CORE, EV_N(S_CC_CORE)));
    CHECK(count_ev(ev, n, MOD_BIT_LSHIFT, KV_ENT) == 1);
    CHECK(kv_get_mode() == KV_MODE_INSERT);

    item_result(14, "dd / Ndd / yy / Nyy / cc / Ncc", f0);
}

/* ======================================================================
 * 15. > / < / >> / <<
 * ====================================================================== */
static void test_15_indent(void) {
    int f0 = g_fail;
    ev_t ev[64];
    int n;

    n = capture(s_gtgt, ev, 64);
    printf("       >> : ");
    print_ev(ev, n);
    printf(" | mode=%s\n", mode_name(kv_get_mode()));
    CHECK(seq_equal(ev, n, S_GT_GT, EV_N(S_GT_GT)));
    CHECK(kv_get_mode() == KV_MODE_NORMAL);

    n = capture(s_ltlt, ev, 64);
    printf("       << : ");
    print_ev(ev, n);
    printf(" | mode=%s\n", mode_name(kv_get_mode()));
    CHECK(seq_equal(ev, n, S_LT_LT, EV_N(S_LT_LT)));
    CHECK(kv_get_mode() == KV_MODE_NORMAL);

    n = capture(s_gt_motion, ev, 64);
    printf("       >j : ");
    print_ev(ev, n);
    printf("\n");
    CHECK(has_seq(ev, n, S_GT_MOTION_CORE, EV_N(S_GT_MOTION_CORE)));
    CHECK(count_ev(ev, n, 0, KV_TAB) == 1);
    CHECK(count_ev(ev, n, MOD_BIT_LCTRL, KV_X) == 0); /* 缩进不是剪切 */
    CHECK(kv_get_mode() == KV_MODE_NORMAL);

    n = capture(s_lt_motion, ev, 64);
    printf("       <j : ");
    print_ev(ev, n);
    printf("\n");
    CHECK(has_seq(ev, n, S_LT_MOTION_CORE, EV_N(S_LT_MOTION_CORE)));
    CHECK(count_ev(ev, n, MOD_BIT_LSHIFT, KV_TAB) == 1);
    CHECK(count_ev(ev, n, MOD_BIT_LCTRL, KV_X) == 0);
    CHECK(kv_get_mode() == KV_MODE_NORMAL);

    item_result(15, "> / < / >> / <<", f0);
}

/* ======================================================================
 * main
 * ====================================================================== */
int main(void) {
    printf("=== qmk-vim-fn vim/readme.md §3「编辑」功能测试（B 组，host_trace） ===\n");

    test_01_x();
    test_02_s();
    test_03_X();
    test_04_S_equiv_cc();
    test_05_C();
    test_06_D();
    test_07_Y_equiv_yy();
    test_08_p();
    test_09_P();
    test_10_J();
    test_11_u();
    test_12_dot();
    test_13_op_motion();
    test_14_line_ops();
    test_15_indent();

    printf("\n==== 汇总: 条目 PASS %d / FAIL %d；断言 PASS %d / FAIL %d ====\n",
           g_item_pass, g_item_fail, g_pass, g_fail);
    if (g_item_fail == 0) {
        printf("缺失功能清单: （无）readme §3 的 15 组编辑功能均已在宿主报告层实现。\n");
    } else {
        printf("缺失/失败功能清单: 见上方 [FAIL] 条目。\n");
    }
    return (g_item_fail == 0) ? 0 : 1;
}
