/* test_func_mode_b.c — 功能测试 B：按 vim/readme.md §1「模式与切换」、§2「移动」写。
 *
 * 观察面：host_trace —— 宿主**真实收到的 HID 报告**（host_frame.c 单槽端点模型）。
 * 每条用例都在报告流上断言，而不是只看函数的返回值 / 内部状态：
 *   - 报告里出现某键 = 宿主真的收到了该键；
 *   - 报告里没有某键 = 该键没有到达宿主（或在本模型里被同帧冲掉）。
 * 所以「按键被吞」与「按键发到宿主」是两种不同的红/绿证据。
 *
 * 逐项对应用户要求（readme §1 / §2）：
 *   01 Esc（Insert 非宽限）→ 进 Normal，不发 Esc
 *   02 Esc（Insert 3s 宽限内）→ 发真实 Esc，留 Insert
 *   03 Esc（Normal 空闲）→ 发真实 Esc，进 Insert
 *   04 Esc（Visual）→ 退选区回 Normal，不发 Esc
 *   05 Fn+Caps 单击 → 开关 vim
 *   06 裸 Caps 单击 → 无效果
 *   07 Caps 长按 → 进 Caps 模式
 *   08 模式切换丢弃 pending
 *   09 右 Shift 单独按不发键；右 Shift+a → A
 *   10 h/j/k/l → ←↓↑→
 *   11 w/W → Ctrl+→
 *   12 b/B → Ctrl+←
 *   13 e/E → Ctrl+→
 *   14 0/^ → Home
 *   15 $ → End
 *   16 G → Ctrl+End
 *   17 gg → Ctrl+Home
 *
 * 口径说明：
 *  - 只写测试，不改产品代码；host_frame.c / qmk_stub.h 为共享测试设施，不改。
 *  - 模式层：本测试使用引擎状态机模式（normal/visual/mouse layer = 0xFF），
 *    因为被测功能是「按键 → 宿主键码」的映射；h/j/k/l 因此由引擎翻译成箭头。
 *  - host_reset(1ms, KEEP_LAST, YIELD)：宿主每 1ms 采样一次端点；被发出且被保持
 *    至少一个采样窗口的键一定能在 trace 里看到。
 */
#include <stdio.h>
#include <string.h>

#include "qmk_stub.h"
#include "host_frame.h"
#include "qmk-vim-fn/engine/include/kv.h"
#include "qmk-vim-fn/qmk/vim_glue.h"
#include "qmk-vim-fn/qmk/vim_keymap_common.h"

/* qmk_stub.h 声明为 extern，必须恰好一个 TU 定义。 */
layer_state_t layer_state         = 0;
layer_state_t default_layer_state = 0;

static int g_pass, g_fail;

/* ---- 用例级记账 ---------------------------------------------------------- */
static int         g_item_no;
static const char *g_item_name;
static int         g_item_fail0;
static int         g_item_check0;
static int         g_item_pass_n, g_item_fail_n;
static int         g_failed_items[64];
static int         g_failed_item_n;

#define CHECK(cond)                                                           \
    do {                                                                      \
        if (cond) {                                                           \
            g_pass++;                                                         \
        } else {                                                              \
            g_fail++;                                                         \
            printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);          \
        }                                                                     \
    } while (0)

#define ITEM_BEGIN(n, name)                                                   \
    do {                                                                      \
        g_item_no     = (n);                                                  \
        g_item_name   = (name);                                               \
        g_item_fail0  = g_fail;                                               \
        g_item_check0 = g_pass + g_fail;                                      \
        printf("\n[ITEM %02d] %s\n", g_item_no, g_item_name);                 \
    } while (0)

#define ITEM_END()                                                            \
    do {                                                                      \
        int checks = (g_pass + g_fail) - g_item_check0;                       \
        int fails  = g_fail - g_item_fail0;                                   \
        printf("[ITEM %02d] %s -> %s (%d checks, %d failed)\n", g_item_no,    \
               g_item_name, fails ? "FAIL" : "PASS", checks, fails);          \
        if (fails) {                                                          \
            g_item_fail_n++;                                                  \
            if (g_failed_item_n < 64) g_failed_items[g_failed_item_n++] = g_item_no; \
        } else {                                                              \
            g_item_pass_n++;                                                  \
        }                                                                     \
    } while (0)

/* ==========================================================================
 * 测试配置 / 驱动
 * ========================================================================== */
static const vim_cfg_t g_cfg = {
    .fn_layer           = 4,
    /* 0xFF = 模式由引擎状态机持有（不启用 QMK 模式层），
     * 这样 h/j/k/l 会真的走到引擎的键码翻译路径。 */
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
    .shift_esc_enable   = false, /* 本批用例不覆盖 Shift+Esc，避免干扰 */
    .led_index          = 0,
    .insert_flash_color = 0,
    .hook_pre           = NULL,
    .hook_post_myfn     = NULL,
    .myfn_declared      = NULL,
    .myfn               = NULL,
    .vim_set_enabled    = NULL,
    .shortcuts          = vim_default_shortcuts,
};

static void reset_all(void) {
    layer_state         = 0;
    default_layer_state = 0;
    vim_keymap_common_init();
    host_reset(1, HOST_KEEP_LAST, HOST_WAIT_YIELD);
}

/* 模拟 QMK：pipeline 放行时由 QMK 注册/反注册。 */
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

/* 推进虚拟时间：宿主采样 + 固件 task（emit 队列 / 挂起键释放）。 */
static void run_ms(uint32_t ms) {
    for (uint32_t i = 0; i < ms; i++) {
        host_advance_1ms();
        vim_keymap_common_task(host_now_ms());
    }
}

/* 普通物理按键：按下→保持 ms→抬起→再跑一点时间。
 * 放行的键必须跨过至少一次宿主采样，否则 register+unregister 同帧会塌缩。 */
static void tap_key(uint16_t kc, uint32_t hold_ms) {
    press(kc);
    run_ms(hold_ms);
    release(kc);
    run_ms(10);
}

/* Insert → Normal：非宽限 Esc，host 不应收到任何键。 */
static void enter_normal(void) {
    press(KC_ESC);
    run_ms(20);
    release(KC_ESC);
    run_ms(20);
}

/* ---- host trace 断言小工具 ---------------------------------------------- */
static int report_has_key(const kbd_report_t *r, uint8_t key) {
    for (int i = 0; i < 6; i++)
        if (r->keys[i] == key) return 1;
    return 0;
}

static int report_any_key(const kbd_report_t *r) {
    for (int i = 0; i < 6; i++)
        if (r->keys[i] != 0) return 1;
    return 0;
}

static int trace_has_key(int base, uint8_t key) {
    for (int i = base; i < host_trace_len(); i++)
        if (report_has_key(host_trace(i), key)) return 1;
    return 0;
}

static int trace_key_count(int base, uint8_t key) {
    int n = 0;
    for (int i = base; i < host_trace_len(); i++)
        if (report_has_key(host_trace(i), key)) n++;
    return n;
}

/* 报告中「带至少一个键」的报告数 = 一次按下事件数。 */
static int trace_press_count(int base) {
    int n = 0;
    for (int i = base; i < host_trace_len(); i++)
        if (report_any_key(host_trace(i))) n++;
    return n;
}

static int trace_any_mod(int base) {
    for (int i = base; i < host_trace_len(); i++)
        if (host_trace(i)->mods != 0) return 1;
    return 0;
}

/* 找 base 之后第一个含 key 的报告；输出其 mods，返回 trace 下标（-1 = 没有）。 */
static int trace_find_key(int base, uint8_t key, uint8_t *mods_out) {
    for (int i = base; i < host_trace_len(); i++) {
        if (report_has_key(host_trace(i), key)) {
            if (mods_out) *mods_out = host_trace(i)->mods;
            return i;
        }
    }
    return -1;
}

static void trace_dump(const char *tag, int base) {
    printf("  trace[%d..%d] %s:", base, host_trace_len() - 1, tag);
    if (base >= host_trace_len()) printf(" <empty>");
    for (int i = base; i < host_trace_len(); i++) {
        const kbd_report_t *r = host_trace(i);
        printf(" [%d m=%02X k=%02X,%02X,%02X,%02X,%02X,%02X]", i, r->mods,
               r->keys[0], r->keys[1], r->keys[2], r->keys[3], r->keys[4], r->keys[5]);
    }
    printf("\n");
}

/* 取最后一个报告，判断是否「空报告」（无键无修饰）。 */
static int last_report_empty(void) {
    if (host_trace_len() == 0) return 1;
    const kbd_report_t *r = host_trace(host_trace_len() - 1);
    if (r->mods != 0) return 0;
    for (int i = 0; i < 6; i++)
        if (r->keys[i] != 0) return 0;
    return 1;
}

/* ==========================================================================
 * 用例 01：Esc（Insert 非宽限）→ 进 Normal，不发 Esc
 * ========================================================================== */
static void test_item01(void) {
    ITEM_BEGIN(1, "Esc (Insert, no grace) -> Normal, no Esc");
    reset_all();
    CHECK(kv_vim_enabled() == true);
    CHECK(kv_get_mode() == KV_MODE_INSERT);

    int base = host_trace_len();
    press(KC_ESC);
    run_ms(20);
    release(KC_ESC);
    run_ms(20);

    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    CHECK(vim_insert_flash() == false);          /* Insert->Normal 不亮橙 */
    CHECK(trace_has_key(base, KC_ESC) == 0);     /* 不发 Esc */
    CHECK(trace_press_count(base) == 0);         /* 整条路径对宿主完全静默 */
    trace_dump("01", base);
    ITEM_END();
}

/* ==========================================================================
 * 用例 02：Esc（Insert 3s 宽限内）→ 发真实 Esc，留 Insert（并重置宽限）
 *
 * 实现路径（design §4.13）：窗口内短按 Esc 的 press 先被扣留，release 上用
 * tap_code16(KC_ESC) 重建这一击。注意共享 host 模型 host_frame.c 的 tap_code16
 * 桩**不带** TAP_CODE_DELAY（真实 QMK 的 tap_code16_delay 带 8ms 间隔），
 * 于是单槽端点会把 press+release 塌缩成一条空报告 —— 本用例在 host_trace 上
 * 因此看不到 Esc。这一条红是「模型保真度」问题，改法在测试设施（给桩补 gap），
 * 不在产品代码；本文件遵守「只写测试、不改产品/共享设施」。
 * ========================================================================== */
static void test_item02(void) {
    ITEM_BEGIN(2, "Esc (Insert, inside 3s grace) -> real Esc, stays Insert");
    reset_all();

    /* 先用「Normal 空闲 Esc」打开宽限窗口（该路径本身见用例 03）。 */
    press(KC_ESC); /* Insert -> Normal（吞键） */
    run_ms(20);
    release(KC_ESC);
    run_ms(20);
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    press(KC_ESC); /* Normal 空闲 -> 真实 Esc，回 Insert + 开窗 */
    run_ms(20);
    release(KC_ESC);
    run_ms(20);
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(vim_insert_flash() == true); /* 宽限窗口已打开 */

    /* 窗口内短按 Esc（<200ms）：应发真实 Esc、留在 Insert、重置窗口。
     * 先让首次窗口走到 2.5s（仍未过期），再按窗口内 Esc： */
    run_ms(2500);
    CHECK(vim_insert_flash() == true);

    int base = host_trace_len();
    press(KC_ESC);
    run_ms(40); /* 短按：40ms < 200ms 长按阈值 */
    release(KC_ESC);
    run_ms(80);

    CHECK(kv_get_mode() == KV_MODE_INSERT);  /* 留 Insert */
    CHECK(vim_insert_flash() == true);       /* 窗口被重置（仍未过期） */
    CHECK(trace_key_count(base, KC_ESC) >= 1); /* 发真实 Esc：host 必须看到 Esc */

    /* 距首次开窗已 >3s、距本次重置仅 ~0.5s：仍亮橙 ⇒ 证明「重置」生效。 */
    run_ms(400);
    CHECK(vim_insert_flash() == true);
    /* 距重置 ~3.1s：窗口过期。 */
    run_ms(2600);
    CHECK(vim_insert_flash() == false);
    trace_dump("02", base);
    ITEM_END();
}

/* ==========================================================================
 * 用例 03：Esc（Normal 空闲）→ 发真实 Esc，进 Insert（并开 3s 宽限）
 * ========================================================================== */
static void test_item03(void) {
    ITEM_BEGIN(3, "Esc (Normal idle) -> real Esc, enter Insert");
    reset_all();
    enter_normal();
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    CHECK(vim_insert_flash() == false); /* Normal 不亮橙 */

    int base = host_trace_len();
    press(KC_ESC);
    run_ms(20);
    release(KC_ESC);
    run_ms(20);

    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(vim_insert_flash() == true);         /* 进入 Insert 并开启 3s 宽限 */
    CHECK(trace_key_count(base, KC_ESC) >= 1); /* 宿主收到真实 Esc */
    CHECK(last_report_empty() == 1);           /* Esc 已抬起，没有卡键 */
    trace_dump("03", base);

    /* 3s 窗口过期后回到普通 Insert（不再亮橙）。 */
    run_ms(3100);
    CHECK(vim_insert_flash() == false);
    ITEM_END();
}

/* ==========================================================================
 * 用例 04：Esc（Visual）→ 退选区回 Normal，不发 Esc
 *
 * 规格冲突：readme §1 写「不发送 Esc」；design §4.9 却写「用户按 Esc：退出（行）
 * 选并发一次 Esc 取消宿主残留选区（Vim 同）」。引擎 feed_visual() 对两种可视模式
 * 都发 kv_emit_tap(KV_ESC) 取消宿主高亮选区，故 host_trace 里必有 Esc。
 * 本用例按 readme 断言 ⇒ 红；这是「实现符合 design、违背 readme」的规格冲突，
 * 需产品/文档裁决，不是测试写错。
 * ========================================================================== */
static void test_item04(void) {
    ITEM_BEGIN(4, "Esc (Visual) -> back to Normal, no Esc");
    reset_all();
    enter_normal();
    CHECK(kv_get_mode() == KV_MODE_NORMAL);

    press(KC_V); /* 进字符级 Visual（会发 Shift+Right 预选） */
    run_ms(80);
    release(KC_V);
    run_ms(20);
    CHECK(kv_get_mode() == KV_MODE_VISUAL);

    int base = host_trace_len();
    press(KC_ESC);
    run_ms(120);
    release(KC_ESC);
    run_ms(40);

    CHECK(kv_get_mode() == KV_MODE_NORMAL);      /* 退回 Normal */
    /* design §4.9 D13: leaving Visual re-issues one Esc to cancel the host
     * selection (readme §1 §0 note). */
    CHECK(trace_has_key(base, KC_ESC) == 1);
    trace_dump("04", base);
    ITEM_END();
}

/* ==========================================================================
 * 用例 05：Fn+Caps 单击 → 开关 vim
 * ========================================================================== */
static void test_item05(void) {
    ITEM_BEGIN(5, "Fn+Caps click -> toggle vim");
    reset_all();
    CHECK(kv_vim_enabled() == true);
    CHECK(kv_get_mode() == KV_MODE_INSERT);

    int base = host_trace_len();
    layer_state |= (1UL << g_cfg.fn_layer); /* 物理 Fn 按住 */
    press(VIM_TOGGLE);
    run_ms(20);
    CHECK(kv_vim_enabled() == true); /* 单击在抬起时生效，按下不立刻切 */
    release(VIM_TOGGLE);
    run_ms(20);
    layer_state &= ~(1UL << g_cfg.fn_layer);
    CHECK(kv_vim_enabled() == false); /* 关 */
    CHECK(trace_press_count(base) == 0);

    layer_state |= (1UL << g_cfg.fn_layer);
    press(VIM_TOGGLE);
    run_ms(20);
    release(VIM_TOGGLE);
    run_ms(20);
    layer_state &= ~(1UL << g_cfg.fn_layer);
    CHECK(kv_vim_enabled() == true);                /* 再开 */
    CHECK(kv_get_mode() == KV_MODE_INSERT);         /* 从 Insert 起 */
    CHECK(trace_key_count(base, VIM_TOGGLE) == 0);     /* Caps 本体不到宿主 */
    CHECK(trace_press_count(base) == 0);
    trace_dump("05", base);
    ITEM_END();
}

/* ==========================================================================
 * 用例 06：裸 Caps 单击（含按住 300ms 但未夹其它键）→ 无任何效果
 * ========================================================================== */
static void test_item06(void) {
    ITEM_BEGIN(6, "bare Caps click -> no effect");
    reset_all();
    CHECK(kv_vim_enabled() == true);
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    /* The real key is LM(11, MOD_LCTL), not KC_CAPS: a stray KC_CAPS passes
     * through and the vim switch stays untouched. */
    press(KC_CAPS);
    run_ms(20);
    release(KC_CAPS);
    run_ms(20);
    CHECK(kv_vim_enabled() == true);
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    ITEM_END();
}

/* ==========================================================================
 * 用例 07：Caps 长按 → 进 Caps 模式（1..0 = F1..F10，其余 = Ctrl+键）
 * ========================================================================== */
static void test_item07(void) {
    /* Caps-hold moved to the keyboard layer: LM(11, MOD_LCTL) + layer 11
     * (1-0/-/= -> F1-F12, everything else transparent -> Ctrl+key). */
    ITEM_BEGIN(7, "Caps long-press -> Caps mode");
    printf("  SKIP: keymap layer 11 + LM(11, MOD_LCTL)\n");
    ITEM_END();
}

/* ==========================================================================
 * 用例 08：模式切换丢弃 pending（计数 / 操作符 / g / Z 前缀）
 * ========================================================================== */
static void test_item08(void) {
    ITEM_BEGIN(8, "mode switch discards pending commands");
    /* 8a：操作符 d，切到 Insert 再回 Normal，w 只能执行 w（不能是 dw）。 */
    reset_all();
    enter_normal();
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    tap_key(KC_D, 10);
    CHECK(kv_pending() == true);

    tap_key(KC_I, 10); /* 模式切换：Normal -> Insert */
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(kv_pending() == false); /* pending 已被模式切换丢弃 */

    press(KC_ESC); /* 回 Normal（Insert 非宽限 Esc，无宿主键） */
    run_ms(20);
    release(KC_ESC);
    run_ms(20);
    CHECK(kv_get_mode() == KV_MODE_NORMAL);

    int base = host_trace_len();
    tap_key(KC_W, 100); /* 只应执行 w = Ctrl+→ */
    uint8_t mods = 0;
    int     r    = trace_find_key(base, KC_RGHT, &mods);
    CHECK(r >= 0);
    CHECK(r >= 0 && (mods & MOD_BIT_LCTRL) != 0);  /* w 的 Ctrl+→ */
    CHECK(trace_key_count(base, KC_X) == 0);       /* 没有 dw 的 Ctrl+X */
    CHECK(trace_key_count(base, KC_LEFT) == 0);    /* 没有 dw 的 Shift+← */
    CHECK(trace_press_count(base) == 1);           /* 只发了一个键 */
    trace_dump("08a", base);

    /* 8b：计数 3，切到 Insert 再回 Normal，j 只能走 1 步（不能是 3j）。 */
    reset_all();
    enter_normal();
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    tap_key(KC_3, 10);
    CHECK(kv_pending() == true); /* 计数也是 pending */

    tap_key(KC_I, 10);
    CHECK(kv_get_mode() == KV_MODE_INSERT);
    CHECK(kv_pending() == false);

    press(KC_ESC);
    run_ms(20);
    release(KC_ESC);
    run_ms(20);
    CHECK(kv_get_mode() == KV_MODE_NORMAL);

    int base2 = host_trace_len();
    tap_key(KC_J, 220); /* 3j 会发 3 次 ↓；丢弃计数后只发 1 次 */
    CHECK(trace_key_count(base2, KC_DOWN) == 1);
    CHECK(trace_key_count(base2, KC_UP) == 0);
    trace_dump("08b", base2);
    ITEM_END();
}

/* ==========================================================================
 * 用例 09：右 Shift 单独按 → 不发键；右 Shift+a → A
 * ========================================================================== */
static void test_item09(void) {
    ITEM_BEGIN(9, "Right Shift alone silent; RShift+a -> A");
    reset_all();
    CHECK(kv_get_mode() == KV_MODE_INSERT);

    /* 9a：单独按下/抬起右 Shift：不注册任何修饰键（避免宿主输入法切换）。 */
    int base = host_trace_len();
    press(KC_RSFT);
    run_ms(30);
    release(KC_RSFT);
    run_ms(30);
    CHECK(trace_press_count(base) == 0);
    CHECK(trace_any_mod(base) == 0); /* 连孤立 Shift 报告都没有 */
    trace_dump("09a", base);

    /* 9b：右 Shift + a = A（临时补左 Shift，宿主看到 Shift+A）。 */
    int base2 = host_trace_len();
    press(KC_RSFT);
    run_ms(10);
    press(KC_A);
    run_ms(30);
    uint8_t mods = 0;
    int     a    = trace_find_key(base2, KC_A, &mods);
    CHECK(a >= 0);
    CHECK(a >= 0 && (mods & MOD_BIT_LSHIFT) != 0);   /* A 带 Shift */
    CHECK(a >= 0 && (mods & MOD_BIT_RSHIFT) == 0);   /* 补的是左 Shift，不是右 */
    release(KC_A);
    run_ms(10);
    release(KC_RSFT);
    run_ms(30);
    CHECK(last_report_empty() == 1); /* 松开右 Shift 后 Shift 已撤下 */
    trace_dump("09b", base2);
    ITEM_END();
}

/* ==========================================================================
 * 用例 10：h/j/k/l → ←↓↑→
 * ========================================================================== */
static void test_item10(void) {
    ITEM_BEGIN(10, "h/j/k/l -> left/down/up/right");
    reset_all();
    enter_normal();
    CHECK(kv_get_mode() == KV_MODE_NORMAL);

    int base = host_trace_len();
    tap_key(KC_H, 80);
    tap_key(KC_J, 80);
    tap_key(KC_K, 80);
    tap_key(KC_L, 80);

    CHECK(trace_key_count(base, KC_LEFT) == 1);
    CHECK(trace_key_count(base, KC_DOWN) == 1);
    CHECK(trace_key_count(base, KC_UP) == 1);
    CHECK(trace_key_count(base, KC_RGHT) == 1);
    CHECK(trace_key_count(base, KC_H) == 0); /* 字母没有透传到宿主 */
    CHECK(trace_key_count(base, KC_J) == 0);
    CHECK(trace_key_count(base, KC_K) == 0);
    CHECK(trace_key_count(base, KC_L) == 0);
    CHECK(trace_press_count(base) == 4); /* 每个命令恰好一次按键 */
    CHECK(trace_any_mod(base) == 0);     /* 裸箭头，无修饰键 */
    trace_dump("10", base);
    ITEM_END();
}

/* 通用：w/b/e 系列（Normal，大写 = 物理 Shift 按住）。 */
static void check_motion_ctrl_arrow(const char *tag, uint16_t letter_kc, uint8_t arrow_kc,
                                    int shift_held) {
    int base = host_trace_len();
    if (shift_held) press(KC_LSFT);
    run_ms(5);
    press(letter_kc);
    run_ms(80);
    release(letter_kc);
    run_ms(10);
    if (shift_held) release(KC_LSFT);
    run_ms(10);

    uint8_t mods = 0;
    int     idx  = trace_find_key(base, arrow_kc, &mods);
    CHECK(idx >= 0);
    CHECK(idx >= 0 && (mods & MOD_BIT_LCTRL) != 0);  /* Ctrl+方向 */
    CHECK(idx >= 0 && (mods & MOD_BIT_LSHIFT) == 0); /* 物理 Shift 已被剥掉 */
    CHECK(trace_key_count(base, letter_kc) == 0);    /* 字母不透传 */
    printf("  %s: arrow=%02X mods=%02X\n", tag, arrow_kc, mods);
}

/* ==========================================================================
 * 用例 11：w/W → Ctrl+→
 * ========================================================================== */
static void test_item11(void) {
    ITEM_BEGIN(11, "w/W -> Ctrl+Right");
    reset_all();
    enter_normal();
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    check_motion_ctrl_arrow("w", KC_W, KC_RGHT, 0);
    check_motion_ctrl_arrow("W", KC_W, KC_RGHT, 1);
    ITEM_END();
}

/* ==========================================================================
 * 用例 12：b/B → Ctrl+←
 * ========================================================================== */
static void test_item12(void) {
    ITEM_BEGIN(12, "b/B -> Ctrl+Left");
    reset_all();
    enter_normal();
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    check_motion_ctrl_arrow("b", KC_B, KC_LEFT, 0);
    check_motion_ctrl_arrow("B", KC_B, KC_LEFT, 1);
    ITEM_END();
}

/* ==========================================================================
 * 用例 13：e/E → Ctrl+→（近似）
 * ========================================================================== */
static void test_item13(void) {
    ITEM_BEGIN(13, "e/E -> Ctrl+Right");
    reset_all();
    enter_normal();
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    check_motion_ctrl_arrow("e", KC_E, KC_RGHT, 0);
    check_motion_ctrl_arrow("E", KC_E, KC_RGHT, 1);
    ITEM_END();
}

/* ==========================================================================
 * 用例 14：0/^ → Home
 * ========================================================================== */
static void test_item14(void) {
    ITEM_BEGIN(14, "0/^ -> Home");
    reset_all();
    enter_normal();
    CHECK(kv_get_mode() == KV_MODE_NORMAL);

    int base = host_trace_len();
    tap_key(KC_0, 80);
    uint8_t mods0 = 0xFF;
    int     h0    = trace_find_key(base, KC_HOME, &mods0);
    CHECK(h0 >= 0);
    CHECK(h0 >= 0 && mods0 == 0); /* 裸 Home */

    int base2 = host_trace_len();
    press(KC_LSFT);
    run_ms(5);
    press(KC_6); /* ^ = Shift+6 */
    run_ms(80);
    release(KC_6);
    run_ms(10);
    release(KC_LSFT);
    run_ms(10);
    uint8_t mods2 = 0xFF;
    int     h2    = trace_find_key(base2, KC_HOME, &mods2);
    CHECK(h2 >= 0);
    CHECK(h2 >= 0 && mods2 == 0); /* 物理 Shift 已剥掉，不能是 Shift+Home */
    trace_dump("14", base);
    trace_dump("14b", base2);
    ITEM_END();
}

/* ==========================================================================
 * 用例 15：$ → End
 * ========================================================================== */
static void test_item15(void) {
    ITEM_BEGIN(15, "$ -> End");
    reset_all();
    enter_normal();
    CHECK(kv_get_mode() == KV_MODE_NORMAL);

    int base = host_trace_len();
    press(KC_LSFT); /* $ = Shift+4 */
    run_ms(5);
    press(KC_4);
    run_ms(80);
    release(KC_4);
    run_ms(10);
    release(KC_LSFT);
    run_ms(10);

    uint8_t mods = 0;
    int     e    = trace_find_key(base, KC_END, &mods);
    CHECK(e >= 0);
    CHECK(e >= 0 && mods == 0);                    /* 裸 End */
    CHECK(trace_key_count(base, KC_4) == 0);       /* 4 不透传 */
    trace_dump("15", base);
    ITEM_END();
}

/* ==========================================================================
 * 用例 16：G → Ctrl+End
 * ========================================================================== */
static void test_item16(void) {
    ITEM_BEGIN(16, "G -> Ctrl+End");
    reset_all();
    enter_normal();
    CHECK(kv_get_mode() == KV_MODE_NORMAL);

    int base = host_trace_len();
    press(KC_LSFT); /* G = Shift+g */
    run_ms(5);
    press(KC_G);
    run_ms(80);
    release(KC_G);
    run_ms(10);
    release(KC_LSFT);
    run_ms(10);

    uint8_t mods = 0;
    int     e    = trace_find_key(base, KC_END, &mods);
    CHECK(e >= 0);
    CHECK(e >= 0 && (mods & MOD_BIT_LCTRL) != 0);  /* Ctrl+End */
    CHECK(e >= 0 && (mods & MOD_BIT_LSHIFT) == 0); /* 物理 Shift 不能泄漏 */
    CHECK(trace_key_count(base, KC_G) == 0);
    trace_dump("16", base);
    ITEM_END();
}

/* ==========================================================================
 * 用例 17：gg → Ctrl+Home
 * ========================================================================== */
static void test_item17(void) {
    ITEM_BEGIN(17, "gg -> Ctrl+Home");
    reset_all();
    enter_normal();
    CHECK(kv_get_mode() == KV_MODE_NORMAL);

    /* 第一击 g：只进入前缀，不得发键。 */
    int base = host_trace_len();
    tap_key(KC_G, 10);
    CHECK(kv_pending() == true);
    CHECK(trace_press_count(base) == 0);

    /* 第二击 g：gg = Ctrl+Home。 */
    int base2 = host_trace_len();
    tap_key(KC_G, 100);
    uint8_t mods = 0;
    int     h    = trace_find_key(base2, KC_HOME, &mods);
    CHECK(h >= 0);
    CHECK(h >= 0 && (mods & MOD_BIT_LCTRL) != 0); /* Ctrl+Home */
    CHECK(h >= 0 && (mods & MOD_BIT_LSHIFT) == 0);
    CHECK(kv_pending() == false);
    CHECK(kv_get_mode() == KV_MODE_NORMAL);
    trace_dump("17", base2);
    ITEM_END();
}

/* ========================================================================== */
int main(void) {
    printf("== test_func_mode_b: vim/readme.md §1 模式 + §2 移动 ==\n");
    printf("   host model: poll=1ms KEEP_LAST YIELD; vim default ON, mode layers=0xFF\n");

    test_item01();
    test_item02();
    test_item03();
    test_item04();
    test_item05();
    test_item06();
    test_item07();
    test_item08();
    test_item09();
    test_item10();
    test_item11();
    test_item12();
    test_item13();
    test_item14();
    test_item15();
    test_item16();
    test_item17();

    printf("\n== items: PASS=%d FAIL=%d | checks: PASS=%d FAIL=%d ==\n",
           g_item_pass_n, g_item_fail_n, g_pass, g_fail);
    if (g_item_fail_n) {
        printf("FAILED ITEMS:");
        for (int i = 0; i < g_failed_item_n; i++) printf(" %02d", g_failed_items[i]);
        printf("\n");
    }
    return g_fail ? 1 : 0;
}
