/* test_func_rgb_a.c — 功能测试 A：`vim/readme.md` §10「状态指示（RGB）」。
 *
 * 规格权威：
 *   vim/readme.md §10     颜色表：
 *                           Insert       绿      #00FF00
 *                           Normal 空闲  蓝      #0000FF
 *                           Visual       紫      #800080
 *                           Visual-Line  洋红    #FF0080   （行选独立配色）
 *                           vim 关闭     红      #FF0000
 *                           鼠标模式     青      #00FFFF   （最先判定）
 *                           Normal pending 黄     #FFFF00（不覆盖 Visual / Visual-Line）
 *                         `Normal --Esc--> Insert` 后 3s 内提示色 橙 #FF8000（替换 Insert 绿）。
 *   vim/design.md §4.12   vim_rgb_state_color() 七色与优先级（高→低：mouse > off >
 *                         visual > visual-line > normal+pending > normal > insert）；
 *                         vim_insert_flash()（vim 开 + INSERT + 3s Esc 宽限未过期）与
 *                         vim_insert_flash_color()（判据 + cfg.insert_flash_color，0=不覆盖）。
 *
 * 只写测试，不改产品代码。所有颜色断言**直接调用** vim_rgb_state_color()；引擎真实状态
 * （pipeline 喂键 / kv_set_mode / kv_disable）只作为"状态 → 颜色"映射的旁证（ID 带 e 后缀）。
 * 宿主模型用 test/glue/host_frame.c（与任务给定的编译命令一致）：它提供 QMK 主机 API 与
 * 虚拟毫秒时钟（host_wait_ms / host_now_ms），因此本 TU 不重复定义任何 QMK 桩。
 *
 * 覆盖（对应任务条目）：
 *   1  vim_rgb_state_color 五态：Insert 绿 / Normal 蓝 / Visual 紫 / Visual-Line 洋红 / off 红
 *   2  pending 不覆盖 Visual / Visual-Line（含"pending 在 Normal 下确实变黄"的对照）
 *   3  Normal--Esc-->Insert 的 3s 宽限内橙 #FF8000（含 2999/3000ms 边界与其它入口不亮橙）
 *   4  MOUSE 青优先于 vim off 红（含"无 mouse 标志时同状态为红"的对照）
 *
 * 编译（任务指定）：
 *   cd engine && cc -std=c11 -O2 -Iinclude -Isrc -DKV_HOST_FRAME_MODEL -DVIM_TAP_GAP_MS=15 \
 *      -DQMK_KEYBOARD_H='"qmk_stub.h"' -Itest/glue -I<repo-parent> \
 *      -o /tmp/t_rgb_a src/*.c ../qmk/vim_glue.c ../qmk/vim_keymap_common.c \
 *      test/glue/host_frame.c test/glue/test_func_rgb_a.c
 */
#include "qmk_stub.h"
#include "host_frame.h"
#include "qmk-vim-fn/engine/include/kv.h"
#include "qmk-vim-fn/qmk/vim_glue.h"
#include "qmk-vim-fn/qmk/vim_keymap_common.h"

/* host_frame.c 提供 QMK 主机 API（get_mods/register_code/timer_*），
 * 但不拥有层状态；层状态由 keymap 定义，frame 模型只负责切换它。 */
layer_state_t layer_state         = 0;
layer_state_t default_layer_state = 0;

/* ---------------- 记账 + 证据输出 ---------------- */
static int g_pass, g_fail;

typedef struct { uint8_t r, g, b; } rgb_t;

/* 每条断言打印一行 PASS/FAIL，并带实测 RGB（证据）；失败时同时给出期望值。 */
static void ev_rgb(const char *id, const char *what, rgb_t got, uint32_t want) {
    const uint8_t wr = (uint8_t)((want >> 16) & 0xFF);
    const uint8_t wg = (uint8_t)((want >> 8) & 0xFF);
    const uint8_t wb = (uint8_t)(want & 0xFF);
    const bool ok = got.r == wr && got.g == wg && got.b == wb;
    printf("%s  %-6s %-42s got=#%02X%02X%02X want=#%02X%02X%02X\n",
           ok ? "PASS" : "FAIL", id, what, got.r, got.g, got.b, wr, wg, wb);
    if (ok) g_pass++; else g_fail++;
}

/* 非颜色判据（模式/窗口布尔量）同样逐条记录。 */
static void ev_bool(const char *id, const char *what, bool got, bool want) {
    const bool ok = (got == want);
    printf("%s  %-6s %-42s got=%-5s want=%s\n",
           ok ? "PASS" : "FAIL", id, what, got ? "true" : "false", want ? "true" : "false");
    if (ok) g_pass++; else g_fail++;
}

/* ---------------- RGB 取色 ---------------- */

/* 直接调用被测函数。初值用非零哨兵：若某分量未被写，会以 0xAA 暴露而不是碰巧匹配 0。 */
static rgb_t state_color(bool enabled, kv_mode_t m, bool pending, bool mouse) {
    rgb_t c = {0xAA, 0xAA, 0xAA};
    vim_rgb_state_color(enabled, m, pending, mouse, &c.r, &c.g, &c.b);
    return c;
}

/* 引擎真实状态 → 颜色：鼠标标志由模式推导（键盘层就是这么调的）。 */
static rgb_t engine_color(void) {
    return state_color(kv_vim_enabled(), kv_get_mode(), kv_pending(),
                       kv_get_mode() == KV_MODE_MOUSE);
}

/* 键盘层的最终模式色：先取模式色，命中 vim_insert_flash_color() 时用提示色覆盖
 * Insert 绿（design §4.12：橙色不在 vim_rgb_state_color() 里，而由该 helper 裁决）。 */
static rgb_t engine_effective_color(void) {
    rgb_t c = engine_color();
    rgb_t f = {0, 0, 0};
    if (vim_insert_flash_color(&f.r, &f.g, &f.b)) c = f;
    return c;
}

/* ---------------- 共享层 cfg / pipeline ---------------- */
static const vim_cfg_t g_cfg = {
    .fn_layer          = 4,
    /* 0xFF = 引擎自管模式层，与两键盘的 glue 测试配置一致。 */
    .normal_layer      = 0xFF,
    .visual_layer      = 0xFF,
    .mouse_layer       = 0xFF,
    .shift_layer       = 0xFF,
    .ctrl_layer        = 0xFF,
    .trigger_kc        = TEST_TRIGGER_KC,
    .mod_win           = KC_RALT,
    .mod_mac           = KC_RGUI,
    .is_mac            = NULL,
    .link_ok           = NULL,
    .hold_ms           = 200,
    .shift_esc_enable  = true,
    .led_index         = 0,
    .insert_flash_color = 0xFF8000,   /* 两键盘实配：橙 */
    .hook_pre          = NULL,
    .hook_post_myfn    = NULL,
    .myfn_declared     = NULL,
    .myfn              = NULL,
    .vim_set_enabled   = NULL,
    .shortcuts         = vim_default_shortcuts,
};

/* 真机语义：返回 true 表示放行给 QMK；QMK 会为修饰键注册/反注册（这里照做，
 * 使 Shift+`v` 这类真实组合能成立）。 */
static bool pipeline(uint16_t keycode, bool pressed) {
    keyrecord_t r = {0};
    r.event.pressed = pressed;
    const bool pass = vim_pipeline_process(keycode, &r, &g_cfg);
    if (pass) {
        if (pressed) register_code(keycode);
        else         unregister_code(keycode);
    }
    return pass;
}

/* 复位引擎与宿主时钟。基准推进 1000ms：vim_timer_start32() 对 0 读数有 +1 保护，
 * 从 t=0 开窗会让 3s 边界整体偏移 1ms，测 2999/3000 时不可接受。 */
static void reset_engine(void) {
    host_reset(1, HOST_KEEP_LAST, HOST_WAIT_YIELD);
    layer_state         = 0;
    default_layer_state = 0;
    vim_keymap_common_init();
    host_wait_ms(1000);
}

/* 真实输入路径进入 Normal：Insert 下 Esc 被吞，直接落 Normal（两条沿都配对）。 */
static void enter_normal(void) {
    (void)pipeline(KC_ESC, true);
    (void)pipeline(KC_ESC, false);
}

/* ======================================================================
 * 1. vim_rgb_state_color()：Insert 绿 / Normal 蓝 / Visual 紫 /
 *    Visual-Line 洋红 #FF0080 / vim off 红
 * ====================================================================== */
static void test_1_state_colors(void) {
    /* 1.0 直接调用的五态断言（任务要求的主证据）。 */
    ev_rgb("1.1", "Insert -> green",       state_color(true, KV_MODE_INSERT,      false, false), 0x00FF00);
    ev_rgb("1.2", "Normal idle -> blue",   state_color(true, KV_MODE_NORMAL,      false, false), 0x0000FF);
    ev_rgb("1.3", "Visual -> purple",      state_color(true, KV_MODE_VISUAL,      false, false), 0x800080);
    ev_rgb("1.4", "Visual-Line -> rose",   state_color(true, KV_MODE_VISUAL_LINE, false, false), 0xFF0080);
    ev_rgb("1.5", "vim off -> red",        state_color(false, KV_MODE_INSERT,     false, false), 0xFF0000);

    /* 1.x 引擎真实状态 → 颜色（旁证：状态映射是否与上表一致）。 */
    reset_engine();
    ev_bool("1.1e-m", "boot: vim on + INSERT", kv_vim_enabled() && kv_get_mode() == KV_MODE_INSERT, true);
    ev_rgb ("1.1e",   "engine Insert -> green", engine_color(), 0x00FF00);

    reset_engine();
    enter_normal();
    ev_bool("1.2e-m", "engine mode NORMAL", kv_get_mode() == KV_MODE_NORMAL, true);
    ev_rgb ("1.2e",   "engine Normal -> blue", engine_color(), 0x0000FF);

    reset_engine();
    enter_normal();
    (void)pipeline(KC_V, true);   /* v -> Visual */
    (void)pipeline(KC_V, false);
    ev_bool("1.3e-m", "engine mode VISUAL", kv_get_mode() == KV_MODE_VISUAL, true);
    ev_rgb ("1.3e",   "engine Visual -> purple", engine_color(), 0x800080);

    reset_engine();
    enter_normal();
    (void)pipeline(KC_LSFT, true);   /* 物理 Shift（放行即注册） */
    (void)pipeline(KC_V, true);      /* Shift+v -> Visual-Line */
    (void)pipeline(KC_V, false);
    (void)pipeline(KC_LSFT, false);
    ev_bool("1.4e-m", "engine mode VISUAL_LINE", kv_get_mode() == KV_MODE_VISUAL_LINE, true);
    ev_rgb ("1.4e",   "engine Visual-Line -> rose", engine_color(), 0xFF0080);

    reset_engine();
    kv_disable();                    /* vim off，模式仍为 INSERT */
    ev_bool("1.5e-m", "engine vim disabled", !kv_vim_enabled(), true);
    ev_rgb ("1.5e",   "engine vim off -> red", engine_color(), 0xFF0000);
}

/* ======================================================================
 * 2. pending 不覆盖 Visual / Visual-Line
 * ====================================================================== */
static void test_2_pending_precedence(void) {
    /* 2.0 对照：同样 pending=true，Normal 下必须变黄 —— 证明本组断言有判别力，
     *     而不是"pending 参数被忽略"的同义反复。 */
    ev_rgb("2.0", "control: Normal+pending -> yellow",  state_color(true, KV_MODE_NORMAL,      true, false), 0xFFFF00);

    /* 2.1 / 2.2 规格核心：两种可视模式都不显示黄。 */
    ev_rgb("2.1", "Visual+pending keeps purple",       state_color(true, KV_MODE_VISUAL,      true, false), 0x800080);
    ev_rgb("2.2", "Visual-Line+pending keeps rose",    state_color(true, KV_MODE_VISUAL_LINE, true, false), 0xFF0080);

    /* 2.3 / 2.4 更高优先级仍压过可视模式（off 红 / mouse 青）。 */
    ev_rgb("2.3", "off+pending beats Visual -> red",   state_color(false, KV_MODE_VISUAL,      true, false), 0xFF0000);
    ev_rgb("2.4", "mouse+pending beats Visual -> cyan", state_color(true, KV_MODE_VISUAL,      true, true),  0x00FFFF);

    /* 2.5 真实路径：Visual 内累积计数（引擎内部计数态）时仍是紫。 */
    reset_engine();
    enter_normal();
    (void)pipeline(KC_V, true);     /* v -> Visual */
    (void)pipeline(KC_V, false);
    (void)pipeline(KC_3, true);     /* 计数 3（Visual 内累积） */
    ev_bool("2.5e-m", "engine still VISUAL with count", kv_get_mode() == KV_MODE_VISUAL, true);
    ev_rgb ("2.5e",   "engine Visual+count -> purple", engine_color(), 0x800080);
    (void)pipeline(KC_3, false);

    /* 2.6 真实路径：Visual-Line 同样不被覆盖。 */
    reset_engine();
    enter_normal();
    (void)pipeline(KC_LSFT, true);
    (void)pipeline(KC_V, true);     /* Shift+v -> Visual-Line */
    (void)pipeline(KC_V, false);
    (void)pipeline(KC_LSFT, false);
    ev_bool("2.6e-m", "engine mode VISUAL_LINE", kv_get_mode() == KV_MODE_VISUAL_LINE, true);
    ev_rgb ("2.6e",   "engine Visual-Line -> rose", engine_color(), 0xFF0080);
}

/* ======================================================================
 * 3. Normal --Esc--> Insert 后 3s 宽限内：橙 #FF8000
 *    （vim_insert_flash() 判据 + vim_insert_flash_color() 色值裁决）
 * ====================================================================== */
static void test_3_insert_flash(void) {
    /* 3.1 开机 Insert：没有宽限窗口 -> 不亮橙，保持 Insert 绿。 */
    reset_engine();
    ev_bool("3.1a", "boot: vim on + INSERT", kv_vim_enabled() && kv_get_mode() == KV_MODE_INSERT, true);
    ev_bool("3.1b", "boot: vim_insert_flash() == false", vim_insert_flash(), false);
    ev_rgb ("3.1",  "boot Insert effective colour", engine_effective_color(), 0x00FF00);

    /* 3.2 Normal 空闲 Esc -> Insert：开窗，模式色被 #FF8000 覆盖。 */
    enter_normal();
    ev_bool("3.2a", "after Esc: mode NORMAL", kv_get_mode() == KV_MODE_NORMAL, true);
    const bool real_esc = pipeline(KC_ESC, true);   /* 空闲 Normal 的 Esc 必须透传 */
    ev_bool("3.2b", "Normal idle Esc passes to host", real_esc, true);
    (void)pipeline(KC_ESC, false);
    ev_bool("3.2c", "back to INSERT", kv_get_mode() == KV_MODE_INSERT, true);
    ev_bool("3.2d", "vim_insert_flash() == true", vim_insert_flash(), true);

    rgb_t flash = {0, 0, 0};
    const bool hit = vim_insert_flash_color(&flash.r, &flash.g, &flash.b);
    ev_bool("3.2e", "vim_insert_flash_color() == true", hit, true);
    ev_rgb ("3.2f", "flash colour", flash, 0xFF8000);
    ev_rgb ("3.2",  "effective colour in window", engine_effective_color(), 0xFF8000);

    /* 3.3 窗口内 2999ms：仍为橙。 */
    host_wait_ms(2999);
    ev_bool("3.3a", "2999ms: flash window still open", vim_insert_flash(), true);
    ev_rgb ("3.3",  "2999ms: still orange", engine_effective_color(), 0xFF8000);

    /* 3.4 恰好 3000ms：窗口关闭，回 Insert 绿。 */
    host_wait_ms(1);
    ev_bool("3.4a", "3000ms: flash window closed", vim_insert_flash(), false);
    ev_rgb ("3.4",  "3000ms: back to Insert green", engine_effective_color(), 0x00FF00);

    /* 3.5 其它 Insert 入口（引擎 'i'）不开窗：不得亮橙。 */
    (void)pipeline(KC_ESC, true);    /* Insert、无窗口：吞键落 Normal */
    (void)pipeline(KC_ESC, false);
    ev_bool("3.5a", "Insert Esc (no window) -> NORMAL", kv_get_mode() == KV_MODE_NORMAL, true);
    (void)pipeline(KC_I, true);      /* 引擎 i -> Insert */
    (void)pipeline(KC_I, false);
    ev_bool("3.5b", "engine 'i' -> INSERT", kv_get_mode() == KV_MODE_INSERT, true);
    ev_bool("3.5c", "engine 'i' does not flash", vim_insert_flash(), false);
    ev_rgb ("3.5",  "engine 'i': Insert green", engine_effective_color(), 0x00FF00);

    /* 3.6 窗口内关 vim：判据为假，模式色红（不亮橙）。 */
    enter_normal();
    (void)pipeline(KC_ESC, true);    /* Normal 空闲 Esc：重新开窗 */
    (void)pipeline(KC_ESC, false);
    ev_bool("3.6a", "window re-opened", vim_insert_flash(), true);
    kv_disable();
    ev_bool("3.6b", "vim off: vim_insert_flash() == false", vim_insert_flash(), false);
    ev_rgb ("3.6",  "vim off: red", engine_effective_color(), 0xFF0000);
}

/* ======================================================================
 * 4. MOUSE 青优先于 vim off 红
 * ====================================================================== */
static void test_4_mouse_over_off(void) {
    /* 4.1 直接调用：鼠标标志为真时即青。 */
    ev_rgb("4.1", "MOUSE -> cyan", state_color(true, KV_MODE_MOUSE, false, true), 0x00FFFF);

    /* 4.2 规格核心：vim 关闭 + 鼠标模式 = 青（不是红）。 */
    ev_rgb("4.2", "vim off + mouse -> cyan (beats red)", state_color(false, KV_MODE_INSERT, false, true), 0x00FFFF);

    /* 4.3 对照：同一状态去掉鼠标标志 -> 红（证明 4.2 的青色确实来自 mouse 优先级）。 */
    ev_rgb("4.3", "vim off, no mouse -> red", state_color(false, KV_MODE_INSERT, false, false), 0xFF0000);

    /* 4.4 更极端：off + pending + 鼠标模式 -> 仍青。 */
    ev_rgb("4.4", "vim off + pending + mouse -> cyan", state_color(false, KV_MODE_NORMAL, true, true), 0x00FFFF);

    /* 4.5 真实路径：进入鼠标模式 -> 青。 */
    reset_engine();
    (void)pipeline(TEST_TRIGGER_KC, true);
    (void)pipeline(TEST_TRIGGER_KC, false);
    ev_bool("4.5a", "engine mode MOUSE", kv_get_mode() == KV_MODE_MOUSE, true);
    ev_rgb ("4.5",  "engine MOUSE -> cyan", engine_color(), 0x00FFFF);

    /* 4.6 真实路径：仍在鼠标模式时关 vim（kv_disable 不改模式）-> 仍青。 */
    kv_disable();
    ev_bool("4.6a", "vim off while mode stays MOUSE",
            !kv_vim_enabled() && kv_get_mode() == KV_MODE_MOUSE, true);
    ev_rgb ("4.6",  "engine MOUSE + vim off -> cyan", engine_color(), 0x00FFFF);
}

int main(void) {
    printf("== readme.md §10 / design.md §4.12 — 状态指示 RGB：功能测试 A ==\n");
    test_1_state_colors();
    test_2_pending_precedence();
    test_3_insert_flash();
    test_4_mouse_over_off();
    printf("func_rgb_a: pass=%d fail=%d\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
