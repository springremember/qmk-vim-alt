/* test_func_rgb_b.c — readme.md §10「状态指示」功能验收测试（B 组）
 *
 * 组织方式：按**功能要求**分组，而不是按实现分支分组。
 *   REQ1  vim_rgb_state_color()：Insert 绿 / Normal 蓝 / Visual 紫 /
 *         Visual-Line 洋红 #FF0080 / vim off 红
 *   REQ2  pending 不覆盖 Visual / Visual-Line（并用 Normal+pending 黄作对照）
 *   REQ3  「回到打字提示色」：Normal 空闲 Esc 开窗后 3s 内橙 #FF8000，
 *         2999ms 仍橙、恰好 3000ms 回 Insert 绿；其它 Insert 入口不亮橙；
 *         离开 Insert / vim 关闭 / cfg 色值为 0 时不覆盖
 *   REQ4  MOUSE 青 #00FFFF 优先于 vim off 红、Visual 紫、Visual-Line 洋红、
 *         Normal pending 黄（含真实触发键进入 MOUSE 的引擎路径）
 *
 * 判定：每条“已实现 = PASS（绿）”，失败 = FAIL（红），并打印实际/期望值作为证据。
 * 只写测试，不改产品代码。
 *
 * 构建（宿主 QMK 桩；host_frame.c 同时提供虚拟时钟与 QMK 宿主 API）：
 *   cd engine && cc -std=c11 -O2 -Iinclude -Isrc -DKV_HOST_FRAME_MODEL \
 *     -DVIM_TAP_GAP_MS=15 -DQMK_KEYBOARD_H='"qmk_stub.h"' -Itest/glue -I/tmp/gluework \
 *     -o /tmp/t_rgb_b src/[all].c ../qmk/vim_glue.c ../qmk/vim_keymap_common.c \
 *     test/glue/host_frame.c test/glue/test_func_rgb_b.c
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "qmk_stub.h"
#include "host_frame.h"

#include "qmk-vim-fn/engine/include/kv.h"
#include "qmk-vim-fn/qmk/vim_glue.h"
#include "qmk-vim-fn/qmk/vim_keymap_common.h"

/* host_frame.c 提供 QMK 宿主 API 与虚拟时钟；共享层还需要这两个层状态符号。 */
layer_state_t layer_state;
layer_state_t default_layer_state;

typedef struct {
    uint8_t r, g, b;
} rgb_t;

/* ---------------- 需求分组与计分 ---------------- */
enum { REQ_RGB = 1, REQ_PENDING, REQ_FLASH, REQ_MOUSE, REQ_COUNT };

static const char *const REQ_NAME[REQ_COUNT] = {
    [REQ_RGB]     = "REQ1  vim_rgb_state_color 七种状态色",
    [REQ_PENDING] = "REQ2  pending 不覆盖 Visual / Visual-Line",
    [REQ_FLASH]   = "REQ3  3s 宽限内提示色橙 #FF8000",
    [REQ_MOUSE]   = "REQ4  MOUSE 青色优先",
};

static int g_pass[REQ_COUNT];
static int g_fail[REQ_COUNT];

/* ---------------- 检查器（每条 PASS/FAIL + 证据） ---------------- */
static void rgb_text(char out[8], rgb_t c) {
    snprintf(out, 8, "#%02X%02X%02X", c.r, c.g, c.b);
}

static void check_color(int req, const char *id, const char *desc, rgb_t got,
                        uint32_t want, int line) {
    const rgb_t w = {(uint8_t)(want >> 16), (uint8_t)(want >> 8), (uint8_t)want};
    const bool ok = got.r == w.r && got.g == w.g && got.b == w.b;
    char gs[8], ws[8];
    rgb_text(gs, got);
    rgb_text(ws, w);
    if (ok) {
        g_pass[req]++;
        printf("PASS [%s] %-46s 实际=%s 期望=%s\n", id, desc, gs, ws);
    } else {
        g_fail[req]++;
        printf("FAIL [%s] %-46s 实际=%s 期望=%s  (%s:%d)\n",
               id, desc, gs, ws, __FILE__, line);
    }
}

static void check_flag(int req, const char *id, const char *desc, bool got,
                       bool want, int line) {
    const bool ok = got == want;
    if (ok) {
        g_pass[req]++;
        printf("PASS [%s] %-46s 实际=%s 期望=%s\n",
               id, desc, got ? "true" : "false", want ? "true" : "false");
    } else {
        g_fail[req]++;
        printf("FAIL [%s] %-46s 实际=%s 期望=%s  (%s:%d)\n",
               id, desc, got ? "true" : "false", want ? "true" : "false",
               __FILE__, line);
    }
}

#define EXPECT_RGB(req, id, desc, got, want) \
    check_color((req), (id), (desc), (got), (want), __LINE__)
#define EXPECT_TRUE(req, id, desc, cond) \
    check_flag((req), (id), (desc), (cond), true, __LINE__)
#define EXPECT_FALSE(req, id, desc, cond) \
    check_flag((req), (id), (desc), (cond), false, __LINE__)

/* ---------------- 夹具 / 宿主时钟 ---------------- */
/* readme §10：两键盘的 insert_flash_color 都是橙 #FF8000。 */
static const vim_cfg_t g_cfg = {
    .fn_layer           = 4,
    .normal_layer       = 0xFF, /* 0xFF = 引擎状态机负责模式（不建 QMK 层） */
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
    .insert_flash_color = 0xFF8000,
    .shortcuts          = vim_default_shortcuts,
};

static void clock_set_ms(uint32_t ms) {
    host_reset(1, HOST_KEEP_LAST, HOST_WAIT_YIELD);
    for (uint32_t i = 0; i < ms; i++) host_advance_1ms();
}

static void clock_advance_ms(uint32_t ms) {
    for (uint32_t i = 0; i < ms; i++) host_advance_1ms();
}

/* 重置到已知起点：虚拟时钟 1000ms（宽限窗口戳用 0 表示“无窗口”）、
 * vim 开启、模式 INSERT、无 pending、无宽限窗口、s_cfg 为空。 */
static void reset_engine(void) {
    clock_set_ms(1000);
    layer_state         = 0;
    default_layer_state = 0;
    vim_keymap_common_init();
}

static bool pipeline_cfg(uint16_t keycode, bool pressed, const vim_cfg_t *cfg) {
    keyrecord_t record = {0};
    record.event.pressed = pressed;
    return vim_pipeline_process(keycode, &record, cfg);
}

static bool pipeline(uint16_t keycode, bool pressed) {
    return pipeline_cfg(keycode, pressed, &g_cfg);
}

/* Insert --Esc（被吞）--> Normal，把夹具摆到“Normal 空闲”。 */
static void enter_normal(void) {
    (void)pipeline(KC_ESC, true);
    (void)pipeline(KC_ESC, false);
}

/* Normal 空闲 Esc --> Insert：真实输入路径开启 3s 宽限窗口。 */
static void open_flash_window(const vim_cfg_t *cfg) {
    (void)pipeline_cfg(KC_ESC, true, cfg);
    (void)pipeline_cfg(KC_ESC, false, cfg);
}

/* 纯函数包装：直接调用被测的 vim_rgb_state_color()。 */
static rgb_t state_color(bool enabled, kv_mode_t m, bool pending, bool mouse) {
    rgb_t c = {0xEE, 0xEE, 0xEE};
    vim_rgb_state_color(enabled, m, pending, mouse, &c.r, &c.g, &c.b);
    return c;
}

/* 模拟键盘层的显示色：先取模式色，再由 vim_insert_flash_color() 决定是否替换
 * （design §4.12：命中时键盘用 cfg 的提示色替换 vim_rgb_state_color() 的绿）。 */
static rgb_t effective_color(void) {
    rgb_t c = state_color(kv_vim_enabled(), kv_get_mode(), kv_pending(),
                          kv_get_mode() == KV_MODE_MOUSE);
    uint8_t r = 0, g = 0, b = 0;
    if (vim_insert_flash_color(&r, &g, &b)) {
        c.r = r;
        c.g = g;
        c.b = b;
    }
    return c;
}

/* ======================================================================
 * REQ1 — vim_rgb_state_color() 基础状态色（readme §10 表）
 * ==================================================================== */
static void test_req1_state_colors(void) {
    EXPECT_RGB(REQ_RGB, "1.1", "Insert = 绿", state_color(true, KV_MODE_INSERT, false, false), 0x00FF00);
    EXPECT_RGB(REQ_RGB, "1.2", "Normal 空闲 = 蓝", state_color(true, KV_MODE_NORMAL, false, false), 0x0000FF);
    EXPECT_RGB(REQ_RGB, "1.3", "Visual = 紫", state_color(true, KV_MODE_VISUAL, false, false), 0x800080);
    EXPECT_RGB(REQ_RGB, "1.4", "Visual-Line = 洋红 rose #FF0080",
               state_color(true, KV_MODE_VISUAL_LINE, false, false), 0xFF0080);

    /* vim off：红优先于模式与 pending。 */
    EXPECT_RGB(REQ_RGB, "1.5a", "vim off (Insert) = 红",
               state_color(false, KV_MODE_INSERT, false, false), 0xFF0000);
    EXPECT_RGB(REQ_RGB, "1.5b", "vim off (Normal + pending) = 红",
               state_color(false, KV_MODE_NORMAL, true, false), 0xFF0000);
    EXPECT_RGB(REQ_RGB, "1.5c", "vim off (Visual-Line + pending) = 红",
               state_color(false, KV_MODE_VISUAL_LINE, true, false), 0xFF0000);

    /* 真实引擎路径：kv_disable() 后键盘看到的 enabled 为 false。 */
    reset_engine();
    EXPECT_TRUE(REQ_RGB, "1.6a", "夹具：vim 初始为开", kv_vim_enabled());
    kv_disable();
    EXPECT_FALSE(REQ_RGB, "1.6b", "kv_disable() 后 vim 关", kv_vim_enabled());
    EXPECT_RGB(REQ_RGB, "1.6c", "vim 关：引擎状态 = 红",
               state_color(kv_vim_enabled(), kv_get_mode(), kv_pending(), false), 0xFF0000);
}

/* ======================================================================
 * REQ2 — pending 不覆盖 Visual / Visual-Line
 * ==================================================================== */
static void test_req2_pending_not_override_visual(void) {
    EXPECT_RGB(REQ_PENDING, "2.1", "Visual + pending 仍为紫",
               state_color(true, KV_MODE_VISUAL, true, false), 0x800080);
    EXPECT_RGB(REQ_PENDING, "2.2", "Visual-Line + pending 仍为洋红 #FF0080",
               state_color(true, KV_MODE_VISUAL_LINE, true, false), 0xFF0080);

    /* 对照：pending 在 Normal 下确实生效（黄）。否则 2.1/2.2 可能只是
     * “pending 被整体忽略”的假绿。 */
    EXPECT_RGB(REQ_PENDING, "2.3", "对照：Normal + pending = 黄",
               state_color(true, KV_MODE_NORMAL, true, false), 0xFFFF00);
}

/* ======================================================================
 * REQ3 — 回到打字提示色：Normal 空闲 Esc 后 3s 内橙 #FF8000
 * ==================================================================== */
static void test_req3_insert_flash_orange(void) {
    uint8_t r, g, b;
    rgb_t   c;

    /* 3.1 开机/非 Esc 入口：无窗口，不亮橙。 */
    reset_engine();
    EXPECT_TRUE(REQ_FLASH, "3.1a", "开机即 Insert", kv_get_mode() == KV_MODE_INSERT);
    EXPECT_FALSE(REQ_FLASH, "3.1b", "开机无宽限窗口", vim_insert_flash());
    r = g = b = 0xEE;
    EXPECT_FALSE(REQ_FLASH, "3.1c", "无窗口时 vim_insert_flash_color() 不覆盖",
                 vim_insert_flash_color(&r, &g, &b));
    EXPECT_RGB(REQ_FLASH, "3.1d", "无窗口时 Insert 仍为绿", effective_color(), 0x00FF00);

    /* 3.2 Normal 空闲 Esc -> Insert：开窗，立即显示橙 #FF8000。 */
    reset_engine();
    enter_normal();
    EXPECT_TRUE(REQ_FLASH, "3.2a", "Esc 后处于 Normal 空闲", kv_get_mode() == KV_MODE_NORMAL);
    open_flash_window(&g_cfg);
    EXPECT_TRUE(REQ_FLASH, "3.2b", "Normal 空闲 Esc 回到 Insert", kv_get_mode() == KV_MODE_INSERT);
    EXPECT_FALSE(REQ_FLASH, "3.2c", "开窗时无 pending", kv_pending());
    EXPECT_TRUE(REQ_FLASH, "3.2d", "开窗后 vim_insert_flash() = true", vim_insert_flash());
    r = g = b = 0;
    EXPECT_TRUE(REQ_FLASH, "3.2e", "vim_insert_flash_color() = true",
                vim_insert_flash_color(&r, &g, &b));
    c.r = r;
    c.g = g;
    c.b = b;
    EXPECT_RGB(REQ_FLASH, "3.2f", "提示色 = 橙 #FF8000", c, 0xFF8000);
    EXPECT_RGB(REQ_FLASH, "3.2g", "模式底色仍是 Insert 绿",
               state_color(true, KV_MODE_INSERT, false, false), 0x00FF00);
    EXPECT_RGB(REQ_FLASH, "3.2h", "键盘层合成后显示橙", effective_color(), 0xFF8000);

    /* 3.3 3s 边界：2999ms 仍橙；恰好 3000ms 过期回绿。 */
    clock_advance_ms(2999);
    EXPECT_TRUE(REQ_FLASH, "3.3a", "开窗后 2999ms 仍在宽限内", vim_insert_flash());
    EXPECT_RGB(REQ_FLASH, "3.3b", "2999ms 仍显示橙", effective_color(), 0xFF8000);
    clock_advance_ms(1);
    EXPECT_FALSE(REQ_FLASH, "3.3c", "恰好 3000ms 窗口过期", vim_insert_flash());
    EXPECT_RGB(REQ_FLASH, "3.3d", "3000ms 回到 Insert 绿", effective_color(), 0x00FF00);

    /* 3.4 其它 Insert 入口不亮橙：引擎 'i'。 */
    reset_engine();
    enter_normal();
    EXPECT_TRUE(REQ_FLASH, "3.4a", "'i' 前处于 Normal", kv_get_mode() == KV_MODE_NORMAL);
    (void)pipeline(KC_I, true);
    (void)pipeline(KC_I, false);
    EXPECT_TRUE(REQ_FLASH, "3.4b", "'i' 进入 Insert", kv_get_mode() == KV_MODE_INSERT);
    EXPECT_FALSE(REQ_FLASH, "3.4c", "'i' 入口不开宽限窗口", vim_insert_flash());
    EXPECT_RGB(REQ_FLASH, "3.4d", "'i' 入口保持 Insert 绿", effective_color(), 0x00FF00);

    /* 3.5 窗口内再按 Esc 重置计时：橙续期，从新时刻再算 3s。 */
    reset_engine();
    enter_normal();
    open_flash_window(&g_cfg);
    clock_advance_ms(2999);
    EXPECT_TRUE(REQ_FLASH, "3.5a", "按时开窗后 2999ms 仍在窗口内", vim_insert_flash());
    (void)pipeline(KC_ESC, true);  /* 窗口内 Esc：按下被扣留 */
    (void)pipeline(KC_ESC, false); /* 短按：重建真实 Esc，并重置窗口 */
    EXPECT_TRUE(REQ_FLASH, "3.5b", "窗口内短按 Esc 后仍在 Insert", kv_get_mode() == KV_MODE_INSERT);
    EXPECT_TRUE(REQ_FLASH, "3.5c", "窗口内 Esc 重置计时", vim_insert_flash());
    clock_advance_ms(2999);
    EXPECT_TRUE(REQ_FLASH, "3.5d", "重置后 +2999ms 仍橙", vim_insert_flash());
    clock_advance_ms(1);
    EXPECT_FALSE(REQ_FLASH, "3.5e", "重置后 +3000ms 才过期", vim_insert_flash());

    /* 3.6 离开 Insert 立即失效（模式已不是 Insert 时任一键事件清窗口）。 */
    reset_engine();
    enter_normal();
    open_flash_window(&g_cfg);
    kv_set_mode(KV_MODE_NORMAL);
    (void)pipeline(KC_F5, true); /* 任意键事件：pipeline 入口清掉宽限窗口 */
    (void)pipeline(KC_F5, false);
    kv_set_mode(KV_MODE_INSERT);
    EXPECT_FALSE(REQ_FLASH, "3.6a", "离开 Insert 后窗口被清掉", vim_insert_flash());
    EXPECT_RGB(REQ_FLASH, "3.6b", "离开 Insert 后不显示橙", effective_color(), 0x00FF00);

    /* 3.7 vim 关闭：即使窗口戳仍在也不亮橙（显示红）。 */
    reset_engine();
    enter_normal();
    open_flash_window(&g_cfg);
    kv_disable();
    EXPECT_FALSE(REQ_FLASH, "3.7a", "vim 关：flash 判据为假", vim_insert_flash());
    EXPECT_RGB(REQ_FLASH, "3.7b", "vim 关：显示红而不是橙", effective_color(), 0xFF0000);

    /* 3.8 cfg.insert_flash_color = 0：判据仍真，但不覆盖（保持 Insert 绿）。 */
    reset_engine();
    enter_normal();
    static vim_cfg_t cfg_no_flash;
    cfg_no_flash                   = g_cfg;
    cfg_no_flash.insert_flash_color = 0;
    open_flash_window(&cfg_no_flash);
    EXPECT_TRUE(REQ_FLASH, "3.8a", "色值 0 时仍可开窗（判据为真）", vim_insert_flash());
    r = g = b = 0xEE;
    EXPECT_FALSE(REQ_FLASH, "3.8b", "色值 0 = 不覆盖", vim_insert_flash_color(&r, &g, &b));
    EXPECT_RGB(REQ_FLASH, "3.8c", "色值 0 时键盘保持 Insert 绿", effective_color(), 0x00FF00);
}

/* ======================================================================
 * REQ4 — MOUSE 青 #00FFFF 优先
 * ==================================================================== */
static void test_req4_mouse_cyan_priority(void) {
    EXPECT_RGB(REQ_MOUSE, "4.1", "MOUSE 模式 = 青 #00FFFF",
               state_color(true, KV_MODE_MOUSE, false, true), 0x00FFFF);
    EXPECT_RGB(REQ_MOUSE, "4.2", "青 优先于 vim off 红",
               state_color(false, KV_MODE_INSERT, false, true), 0x00FFFF);
    EXPECT_RGB(REQ_MOUSE, "4.3", "青 优先于 (vim off + pending)",
               state_color(false, KV_MODE_MOUSE, true, true), 0x00FFFF);
    EXPECT_RGB(REQ_MOUSE, "4.4", "青 优先于 Visual 紫",
               state_color(true, KV_MODE_VISUAL, true, true), 0x00FFFF);
    EXPECT_RGB(REQ_MOUSE, "4.5", "青 优先于 Visual-Line 洋红 #FF0080",
               state_color(true, KV_MODE_VISUAL_LINE, true, true), 0x00FFFF);
    EXPECT_RGB(REQ_MOUSE, "4.6", "青 优先于 Normal pending 黄",
               state_color(true, KV_MODE_NORMAL, true, true), 0x00FFFF);

    /* 真实引擎路径：触发键轻点进入 MOUSE；键盘层以 mouse=(mode==MOUSE) 调用。 */
    reset_engine();
    (void)pipeline(TEST_TRIGGER_KC, true);
    (void)pipeline(TEST_TRIGGER_KC, false);
    EXPECT_TRUE(REQ_MOUSE, "4.7a", "触发键轻点进入 MOUSE", kv_get_mode() == KV_MODE_MOUSE);
    EXPECT_RGB(REQ_MOUSE, "4.7b", "引擎 MOUSE 状态 = 青",
               state_color(kv_vim_enabled(), kv_get_mode(), kv_pending(),
                           kv_get_mode() == KV_MODE_MOUSE),
               0x00FFFF);

    kv_disable();
    EXPECT_RGB(REQ_MOUSE, "4.8", "vim 关但仍在 MOUSE = 青（优先红）",
               state_color(kv_vim_enabled(), kv_get_mode(), kv_pending(),
                           kv_get_mode() == KV_MODE_MOUSE),
               0x00FFFF);
    reset_engine();
}

/* ====================================================================== */
int main(void) {
    printf("============================================================\n");
    printf(" test_func_rgb_b — readme.md §10 状态指示 功能验收（B 组）\n");
    printf(" 直接断言 vim_rgb_state_color()；提示色走 vim_insert_flash[_color]()\n");
    printf(" 夹具 cfg.insert_flash_color=0xFF8000（橙），虚拟时钟基准 1000ms\n");
    printf("============================================================\n");

    test_req1_state_colors();
    test_req2_pending_not_override_visual();
    test_req3_insert_flash_orange();
    test_req4_mouse_cyan_priority();

    int total_pass = 0, total_fail = 0;
    printf("\n---------------- 汇总（每条：已实现=绿 / 缺失=红） ----------------\n");
    for (int r = 1; r < REQ_COUNT; r++) {
        total_pass += g_pass[r];
        total_fail += g_fail[r];
        printf("%-44s %s  (%d/%d)\n", REQ_NAME[r],
               g_fail[r] ? "FAIL" : "PASS", g_pass[r], g_pass[r] + g_fail[r]);
    }
    printf("TOTAL: %d PASS / %d FAIL\n", total_pass, total_fail);
    printf("结论: %s\n", total_fail ? "有功能缺失或回归（红）" : "全部通过（绿）");
    return total_fail ? 1 : 0;
}
