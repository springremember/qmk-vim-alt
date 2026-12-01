/* test_host.c — qmk-vim-fn 16 层方案（裁决层）宿主帧测试。
 *
 * 只按 TESTING-v3 的裁决层写：
 *   一、冲突裁决 C-01..C-16
 *   二~十、X-0001..X-0109 及各节修正（D-01..D-15、E-01..E-06、10.x）
 * A/B/C 三稿中与裁决相反的条目已作废，本文件不复述。
 * 附：X01..X08 是 352 条之后补的 README 行为缺口
 *     （§2.1 透传 / §2.2 NORMAL_SHIFT / §3.4.2 键盘层 / §4.5 原生连发）。
 *
 * 测试只通过注入物理按键/直接键码、观察宿主帧序列与 layer_state 来断言；
 * 不引用被测实现的内部函数或静态变量。
 *
 * 帧序列约定见 stub/qmk.h 文件头。简记：
 *   T(kc)        = tap(kc)                    -> {0,kc} {0,空}
 *   C(mod,kc)    = chord                      -> {mod,kc} {0,空}
 *   HOLD(mod) + TH(kc) = 保持修饰的扩选        -> {mod,kc} {mod,空}
 *   P(mod)       = 物理修饰键按下/松开          -> {mod,空} / {0,空}
 */
#include "stub/qmk.h"

#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <stdlib.h>

/* ================================================================== */
/* 期望帧构造                                                         */
/* ================================================================== */
#define MAX_EXP 1024

static frame_t  g_exp[MAX_EXP];
static int      g_exp_n;
static uint8_t  g_exp_held;    /* HOLD 组内保持的修饰 */
static uint8_t  g_exp_umods;   /* 物理按住的修饰（用于 P()） */

static bool exp_frame_eq(const frame_t *a, const frame_t *b) {
    if (a->mods != b->mods) return false;
    for (int i = 0; i < 6; i++)
        if (a->keys[i] != b->keys[i]) return false;
    return true;
}

static void exp_push(uint8_t mods, uint16_t kc) {
    frame_t f;
    memset(&f, 0, sizeof(f));
    f.mods = mods;
    if (kc) f.keys[0] = kc;

    if (g_exp_n > 0 && exp_frame_eq(&g_exp[g_exp_n - 1], &f)) return;
    if (g_exp_n < MAX_EXP) g_exp[g_exp_n++] = f;
}

static void exp_reset(void) {
    g_exp_n = 0;
    g_exp_held = 0;
    g_exp_umods = 0;
}

static void exp_tap(uint16_t kc) {
    exp_push(0, kc);
    exp_push(0, 0);
}

static void exp_tap_n(uint16_t kc, int n) {
    for (int i = 0; i < n; i++) exp_tap(kc);
}

static void exp_chord(uint8_t mods, uint16_t kc) {
    exp_push(mods, kc);
    exp_push(0, 0);
}

static void exp_chord_n(uint8_t mods, uint16_t kc, int n) {
    for (int i = 0; i < n; i++) exp_chord(mods, kc);
}

/* 多行扩选：Shift 保持按住（README §4.7） */
static void exp_hold_on(uint8_t mods) { g_exp_held |= mods; }
static void exp_hold_off(void) { g_exp_held = 0; }

static void exp_tap_held(uint16_t kc) {
    exp_push(g_exp_held, kc);
    exp_push(g_exp_held, 0);
}

static void exp_tap_held_n(uint16_t kc, int n) {
    for (int i = 0; i < n; i++) exp_tap_held(kc);
}

/* 物理修饰键 */
static void exp_mod_press(uint8_t mod) {
    g_exp_umods |= mod;
    exp_push(g_exp_umods, 0);
}

static void exp_mod_release(uint8_t mod) {
    g_exp_umods &= (uint8_t)~mod;
    exp_push(g_exp_umods, 0);
}

/* ================================================================== */
/* 帧/状态格式化                                                      */
/* ================================================================== */
static const char *mods_str(uint8_t mods, char *buf, size_t cap) {
    if (!mods) {
        snprintf(buf, cap, "0");
        return buf;
    }
    buf[0] = 0;
    if (mods & MOD_BIT_LCTRL) strncat(buf, "LCTL+", cap - strlen(buf) - 1);
    if (mods & MOD_BIT_LSFT)  strncat(buf, "LSFT+", cap - strlen(buf) - 1);
    if (mods & MOD_BIT_LALT)  strncat(buf, "LALT+", cap - strlen(buf) - 1);
    if (mods & MOD_BIT_LGUI)  strncat(buf, "LGUI+", cap - strlen(buf) - 1);
    if (mods & MOD_BIT_RCTRL) strncat(buf, "RCTL+", cap - strlen(buf) - 1);
    if (mods & MOD_BIT_RSFT)  strncat(buf, "RSFT+", cap - strlen(buf) - 1);
    if (mods & MOD_BIT_RALT)  strncat(buf, "RALT+", cap - strlen(buf) - 1);
    if (mods & MOD_BIT_RGUI)  strncat(buf, "RGUI+", cap - strlen(buf) - 1);
    size_t n = strlen(buf);
    if (n) buf[n - 1] = 0; /* 去掉末尾 '+' */
    return buf;
}

static int frame_append(char *dst, size_t cap, const frame_t *f) {
    char mbuf[64];
    int off = (int)strlen(dst);
    if (off >= (int)cap - 1) return off;
    int w = snprintf(dst + off, cap - (size_t)off, "[%s:", mods_str(f->mods, mbuf, sizeof(mbuf)));
    if (w < 0) return off;
    off += w;
    bool first = true;
    for (int i = 0; i < 6; i++) {
        if (!f->keys[i]) continue;
        w = snprintf(dst + off, cap - (size_t)off, "%s%s", first ? "" : " ", kc_name(f->keys[i]));
        if (w < 0) return off;
        off += w;
        first = false;
    }
    w = snprintf(dst + off, cap - (size_t)off, "]");
    if (w < 0) return off;
    return off + w;
}

static void frames_str(const frame_t *fr, int n, char *dst, size_t cap) {
    dst[0] = 0;
    for (int i = 0; i < n; i++) frame_append(dst, cap, &fr[i]);
}

static void actual_frames(frame_t *out, int *n) {
    int len = host_frame_count();
    if (len > MAX_EXP) len = MAX_EXP;
    for (int i = 0; i < len; i++) {
        const frame_t *f = host_frame(i);
        if (f) out[i] = *f;
    }
    *n = len;
}

/* ================================================================== */
/* 断言                                                               */
/* ================================================================== */
static const char *g_case = "?";
static int g_case_failed;
static int g_pass, g_fail, g_total;

static void failf(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    printf("FAIL %s: ", g_case);
    vprintf(fmt, ap);
    printf("\n");
    va_end(ap);
    g_case_failed = 1;
}

static void expect_frames(void) {
    static frame_t act[MAX_EXP];
    int an = 0;
    actual_frames(act, &an);

    bool ok = (an == g_exp_n);
    if (ok) {
        for (int i = 0; i < an; i++) {
            if (!exp_frame_eq(&act[i], &g_exp[i])) { ok = false; break; }
        }
    }
    if (!ok) {
        static char es[65536], as[65536];
        frames_str(g_exp, g_exp_n, es, sizeof(es));
        frames_str(act, an, as, sizeof(as));
        printf("FAIL %s: 帧序列不符\n  expected (%d): %s\n  actual   (%d): %s\n",
               g_case, g_exp_n, es, an, as);
        g_case_failed = 1;
    }
    if (host_held_key_count() != 0) {
        failf("命令结束时仍有 %d 个非修饰键处于按下状态", host_held_key_count());
    }
    exp_reset();
    host_clear_frames();      /* 每次断言消费当前帧记录，便于分段断言 */
}

static void expect_no_frames(void) {
    if (host_frame_count() != 0) {
        static frame_t act[MAX_EXP];
        int an = 0;
        actual_frames(act, &an);
        static char as[65536];
        frames_str(act, an, as, sizeof(as));
        printf("FAIL %s: 期望零帧，实际 %d 帧: %s\n", g_case, an, as);
        g_case_failed = 1;
    }
    if (host_held_key_count() != 0) {
        failf("零帧用例结束时仍有按键按下");
    }
    exp_reset();
    host_clear_frames();
}

static void expect_mode(int want) {
    int got = test_mode();
    if (got != want) {
        failf("模式期望 %s(%d)，实际 %s(%d)（layer_state=0x%04X）",
              layer_name(want), want, layer_name(got), got,
              (unsigned)layer_state);
    }
}

static void expect_layer_active(int layer) {
    if (!test_layer_active((uint8_t)layer))
        failf("期望层 %s(%d) 激活，layer_state=0x%04X",
              layer_name(layer), layer, (unsigned)layer_state);
}

static void expect_layer_inactive(int layer) {
    if (test_layer_active((uint8_t)layer))
        failf("期望层 %s(%d) 不激活，layer_state=0x%04X",
              layer_name(layer), layer, (unsigned)layer_state);
}

static void expect_keymap(int layer, int pos, uint16_t want) {
    uint16_t got = keymap_key_to_keycode_at((uint8_t)layer, 0, (uint8_t)pos);
    if (got != want) {
        failf("keymap[%s(%d)][pos %d] 期望 %s，实际 %s",
              layer_name(layer), layer, pos, kc_name(want), kc_name(got));
    }
}

static void expect_keymap_not(int layer, int pos, uint16_t bad) {
    uint16_t got = keymap_key_to_keycode_at((uint8_t)layer, 0, (uint8_t)pos);
    if (got == bad) {
        failf("keymap[%s(%d)][pos %d] 不应为 %s",
              layer_name(layer), layer, pos, kc_name(bad));
    }
}

static void expect_wait_zero(void) {
    if (test_wait_ms_count() != 0)
        failf("执行层调用了阻塞 wait_ms %u 次（规格禁止）",
              (unsigned)test_wait_ms_count());
}

static void expect_time(uint32_t want) {
    if (test_time_ms() != want)
        failf("时间期望 %u，实际 %u", (unsigned)want, (unsigned)test_time_ms());
}

/* ================================================================== */
/* 夹具操作                                                           */
/* ================================================================== */
static void clear_frames(void) {
    host_clear_frames();
    exp_reset();
}

static void boot(void) {
    test_init();
}

/* Fn + Caps = VIM_TOGGLE */
static void vim_toggle_key(void) {
    test_press(POS_FN);
    test_tap(POS_CAPS);
    test_release(POS_FN);
}

static void enter_insert(void) {
    boot();
    vim_toggle_key();
    expect_mode(vim_cfg.base_layer);
    clear_frames();
}

/* 进入 Normal，并用开局那次 Esc 的零帧证明 vim 确实已开启。 */
static void enter_normal(void) {
    boot();
    vim_toggle_key();
    clear_frames();
    test_tap(POS_ESC);
    expect_mode(vim_cfg.normal_layer);
    expect_frames();          /* Insert 内 Esc：回 Normal，宿主零帧 */
    clear_frames();
}

static void enter_visual(void) {
    enter_normal();
    test_tap(POS_V);          /* VIM_V：Shift+→ 预选 1 字符 + TO(VISUAL) */
    expect_mode(vim_cfg.visual_layer);
    clear_frames();
}

static void enter_visual_line(void) {
    enter_normal();
    test_press(POS_LSFT);
    test_tap(POS_V);          /* NORMAL_SHIFT 的 V → VIM_VLINE */
    test_release(POS_LSFT);
    expect_mode(vim_cfg.visual_line_layer);
    clear_frames();
}

static void enter_d_op(void) {
    enter_normal();
    test_tap(POS_D);
    expect_mode(vim_cfg.delete_op_layer);
    clear_frames();
}

static void enter_c_op(void) {
    enter_normal();
    test_tap(POS_C);
    expect_mode(vim_cfg.change_op_layer);
    clear_frames();
}

static void enter_y_op(void) {
    enter_normal();
    test_tap(POS_Y);
    expect_mode(vim_cfg.yank_op_layer);
    clear_frames();
}

static void enter_z_op(void) {
    enter_normal();
    test_press(POS_LSFT);
    test_tap(POS_Z);
    test_release(POS_LSFT);
    expect_mode(vim_cfg.z_layer);
    clear_frames();
}

static void enter_indent_gt(void) {
    enter_normal();
    test_press(POS_LSFT);
    test_tap(POS_DOT);        /* > = Shift+. */
    test_release(POS_LSFT);
    expect_mode(vim_cfg.indent_layer);
    clear_frames();
}

static void enter_indent_lt(void) {
    enter_normal();
    test_press(POS_LSFT);
    test_tap(POS_COMM);       /* < = Shift+, */
    test_release(POS_LSFT);
    expect_mode(vim_cfg.indent_layer);
    clear_frames();
}

static void enter_mouse_from_normal(void) {
    enter_normal();
    test_press(POS_RALT);
    test_advance_ms(100);
    test_release(POS_RALT);   /* 短按 < 200ms：进 MOUSE，零帧 */
    expect_mode(vim_cfg.mouse_layer);
    clear_frames();
}

/* ================================================================== */
/* 组 H：夹具自检（这些用例应当立即通过）                             */
/* ================================================================== */
static void harness_tap_two_frames(void) {
    boot();
    exp_tap(KC_A);
    tap_code16(KC_A);
    expect_frames();
}

static void harness_chord_one_report(void) {
    boot();
    exp_chord(MOD_BIT_LCTRL, KC_C);
    add_mods(MOD_BIT_LCTRL);
    add_key(KC_C);
    send_keyboard_report();
    del_key(KC_C);
    del_mods(MOD_BIT_LCTRL);
    send_keyboard_report();
    expect_frames();
}

static void harness_no_duplicate_frames(void) {
    boot();
    exp_tap(KC_B);
    add_key(KC_B);
    send_keyboard_report();
    send_keyboard_report();   /* 相同报告不重复记录 */
    del_key(KC_B);
    send_keyboard_report();
    expect_frames();
}

static void harness_timer_advance(void) {
    boot();
    expect_time(0);
    test_advance_ms(250);
    expect_time(250);
    uint32_t start = timer_read32();
    test_advance_ms(1000);
    if (timer_elapsed32(start) != 1000)
        failf("timer_elapsed32 期望 1000，实际 %u", (unsigned)timer_elapsed32(start));
}

static void harness_layer_move(void) {
    boot();
    layer_move(vim_cfg.visual_line_layer);
    expect_layer_active(vim_cfg.visual_line_layer);
    expect_mode(vim_cfg.visual_line_layer);
    layer_move(vim_cfg.base_layer);
    expect_mode(vim_cfg.base_layer);
}

static void harness_reset_clears_trace(void) {
    boot();
    tap_code16(KC_X);
    if (host_frame_count() != 2) failf("expected 2 frames, got %d", host_frame_count());
    host_reset();
    if (host_frame_count() != 0) failf("host_reset 未清空帧");
    if (host_current_mods() != 0) failf("host_reset 未清修饰");
}

/* ================================================================== */
/* 组 L01~L09：开机、开关、Caps、触发                                  */
/* ================================================================== */
static void L01_boot_base_typing(void) {
    boot();
    expect_mode(vim_cfg.base_layer);
    exp_tap(KC_A);
    test_tap(POS_A);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void L02_boot_vim_off_esc_passthrough(void) {
    boot();
    exp_tap(KC_ESC);
    test_tap(POS_ESC);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void L03_vim_toggle_on(void) {
    boot();
    vim_toggle_key();
    clear_frames();
    expect_mode(vim_cfg.base_layer);
    /* Insert 第一次 Esc：回 Normal、零帧 */
    test_tap(POS_ESC);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void L04_vim_toggle_off_restores_keyboard(void) {
    enter_normal();
    vim_toggle_key();
    expect_mode(vim_cfg.base_layer);
    clear_frames();
    exp_tap(KC_A);
    test_tap(POS_A);
    expect_frames();
}

static void L05_caps_vim_off_sends_capslock(void) {
    boot();
    exp_tap(KC_CAPS);
    test_tap(POS_CAPS);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void L06_caps_vim_on_is_left_ctrl(void) {
    enter_insert();
    exp_mod_press(MOD_BIT_LCTRL);
    test_press(POS_CAPS);
    expect_layer_active(vim_cfg.caps_hold_layer);
    expect_frames();

    exp_mod_release(MOD_BIT_LCTRL);
    test_release(POS_CAPS);
    expect_frames();
    expect_layer_inactive(vim_cfg.caps_hold_layer);
    expect_mode(vim_cfg.base_layer);
}

static void L07_caps_c_is_ctrl_c(void) {
    enter_insert();
    exp_mod_press(MOD_BIT_LCTRL);
    test_press(POS_CAPS);
    exp_push(MOD_BIT_LCTRL, KC_C);
    test_press(POS_C);
    exp_push(MOD_BIT_LCTRL, 0);
    test_release(POS_C);
    exp_mod_release(MOD_BIT_LCTRL);
    test_release(POS_CAPS);
    expect_frames();
}

static void L08_trigger_normal_from_insert(void) {
    boot();
    vim_toggle_key();
    clear_frames();
    test_tap(POS_ESC);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void L09_trigger_visual_preselect(void) {
    enter_normal();
    exp_chord(MOD_BIT_LSFT, KC_RGHT);
    test_tap(POS_V);
    expect_frames();
    expect_mode(vim_cfg.visual_layer);
    expect_layer_inactive(vim_cfg.normal_layer);
}

static void L10_trigger_visual_line(void) {
    enter_normal();
    exp_mod_press(MOD_BIT_LSFT);
    test_press(POS_LSFT);
    exp_tap(KC_HOME);
    exp_chord(MOD_BIT_LSFT, KC_END);
    test_tap(POS_V);
    exp_mod_release(MOD_BIT_LSFT);
    test_release(POS_LSFT);
    expect_frames();
    expect_mode(vim_cfg.visual_line_layer);
}

static void L11_trigger_mouse_short_ralt(void) {
    enter_insert();               /* 鼠标模式属于 vim；先开启 vim */
    test_press(POS_RALT);
    test_advance_ms(199);
    test_release(POS_RALT);
    expect_no_frames();
    expect_mode(vim_cfg.mouse_layer);
}

static void L12_ralt_200ms_is_plain_ralt(void) {
    boot();
    exp_mod_press(MOD_BIT_RALT);
    test_press(POS_RALT);
    test_advance_ms(200);
    exp_mod_release(MOD_BIT_RALT);
    test_release(POS_RALT);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void L13_trigger_d_op(void) {
    enter_normal();
    test_tap(POS_D);
    expect_no_frames();
    expect_mode(vim_cfg.delete_op_layer);
}

static void L14_trigger_c_op(void) {
    enter_normal();
    test_tap(POS_C);
    expect_no_frames();
    expect_mode(vim_cfg.change_op_layer);
}

static void L15_trigger_y_op(void) {
    enter_normal();
    test_tap(POS_Y);
    expect_no_frames();
    expect_mode(vim_cfg.yank_op_layer);
}

static void L16_trigger_z_op(void) {
    enter_z_op();
    expect_mode(vim_cfg.z_layer);
}

static void L17_trigger_indent_gt(void) {
    enter_indent_gt();
    expect_mode(vim_cfg.indent_layer);
}

static void L18_trigger_indent_lt(void) {
    enter_indent_lt();
    expect_mode(vim_cfg.indent_layer);
}

static void L19_to_clears_previous_mode(void) {
    enter_visual();
    expect_layer_inactive(vim_cfg.normal_layer);
    expect_layer_inactive(vim_cfg.base_layer);
    expect_layer_inactive(vim_cfg.visual_line_layer);
}

static void L20_fn_priority_over_vim(void) {
    enter_normal();
    test_press(POS_FN);
    expect_mode(vim_cfg.fn_layer);
    test_tap(POS_A);          /* FN 层 A 未定义：吞掉 */
    expect_no_frames();
    test_release(POS_FN);
    expect_mode(vim_cfg.normal_layer);
}

static void L21_fn_release_restores_vim(void) {
    enter_normal();
    test_press(POS_FN);
    test_tap(POS_2);          /* Fn+2 = F2 */
    test_release(POS_FN);
    clear_frames();
    exp_tap(KC_LEFT);
    test_tap(POS_H);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

/* ================================================================== */
/* 组 L22~L30：BASE / NORMAL 层内容                                    */
/* ================================================================== */
static void L22_layer_base_typing(void) {
    boot();
    expect_keymap(vim_cfg.base_layer, POS_A, KC_A);
    expect_keymap(vim_cfg.base_layer, POS_Z, KC_Z);
    expect_keymap(vim_cfg.base_layer, POS_1, KC_1);
    expect_keymap(vim_cfg.base_layer, POS_0, KC_0);
    expect_keymap(vim_cfg.base_layer, POS_SPC, KC_SPC);
    expect_keymap(vim_cfg.base_layer, POS_ENT, KC_ENT);
    expect_keymap(vim_cfg.base_layer, POS_TAB, KC_TAB);
    expect_keymap(vim_cfg.base_layer, POS_ESC, KC_ESC);
}

static void L23_layer_base_shift_and_fn(void) {
    boot();
    expect_keymap(vim_cfg.base_layer, POS_LSFT, KC_LSFT);
    expect_keymap(vim_cfg.base_layer, POS_RSFT, KC_RSFT);
    expect_keymap(vim_cfg.base_layer, POS_FN, MO(vim_cfg.fn_layer));
}

static void L24_layer_normal_arrows(void) {
    expect_keymap(vim_cfg.normal_layer, POS_H, KC_LEFT);
    expect_keymap(vim_cfg.normal_layer, POS_J, KC_DOWN);
    expect_keymap(vim_cfg.normal_layer, POS_K, KC_UP);
    expect_keymap(vim_cfg.normal_layer, POS_L, KC_RGHT);
}

static void L25_layer_normal_zero_home(void) {
    expect_keymap(vim_cfg.normal_layer, POS_0, KC_HOME);
}

static void L26_layer_normal_single_commands(void) {
    expect_keymap(vim_cfg.normal_layer, POS_I, VIM_I);
    expect_keymap(vim_cfg.normal_layer, POS_A, VIM_A);
    expect_keymap(vim_cfg.normal_layer, POS_O, VIM_O);
    expect_keymap(vim_cfg.normal_layer, POS_P, VIM_P);
    expect_keymap(vim_cfg.normal_layer, POS_U, VIM_U);
    expect_keymap(vim_cfg.normal_layer, POS_S, VIM_S);
    expect_keymap(vim_cfg.normal_layer, POS_W, VIM_W);
    expect_keymap(vim_cfg.normal_layer, POS_B, VIM_B);
    expect_keymap(vim_cfg.normal_layer, POS_E, VIM_E);
}

static void L27_layer_normal_x_and_counts(void) {
    expect_keymap(vim_cfg.normal_layer, POS_X, VIM_X);
    expect_keymap(vim_cfg.normal_layer, POS_1, VIM_1);
    expect_keymap(vim_cfg.normal_layer, POS_2, VIM_2);
    expect_keymap(vim_cfg.normal_layer, POS_3, VIM_3);
    expect_keymap(vim_cfg.normal_layer, POS_4, VIM_4);
    expect_keymap(vim_cfg.normal_layer, POS_5, VIM_5);
    expect_keymap(vim_cfg.normal_layer, POS_6, VIM_6);
    expect_keymap(vim_cfg.normal_layer, POS_7, VIM_7);
    expect_keymap(vim_cfg.normal_layer, POS_8, VIM_8);
    expect_keymap(vim_cfg.normal_layer, POS_9, VIM_9);
}

static void L28_layer_normal_layer_switches(void) {
    expect_keymap(vim_cfg.normal_layer, POS_V, VIM_V);
    expect_keymap(vim_cfg.normal_layer, POS_G, TO(vim_cfg.g_layer));
    expect_keymap(vim_cfg.normal_layer, POS_D, TO(vim_cfg.delete_op_layer));
    expect_keymap(vim_cfg.normal_layer, POS_C, TO(vim_cfg.change_op_layer));
    expect_keymap(vim_cfg.normal_layer, POS_Y, TO(vim_cfg.yank_op_layer));
}

static void L29_layer_normal_swallows_others(void) {
    expect_keymap(vim_cfg.normal_layer, POS_H, KC_LEFT);
    expect_keymap(vim_cfg.normal_layer, POS_Q, KC_NO);
    expect_keymap(vim_cfg.normal_layer, POS_Z, KC_NO);
    expect_keymap(vim_cfg.normal_layer, POS_T, KC_NO);
    expect_keymap(vim_cfg.normal_layer, POS_R, KC_NO);
    expect_keymap(vim_cfg.normal_layer, POS_F, KC_NO);
    expect_keymap(vim_cfg.normal_layer, POS_N, KC_NO);
    expect_keymap(vim_cfg.normal_layer, POS_M, KC_NO);
}

static void L30_layer_normal_enter_tab_passthrough(void) {
    expect_keymap(vim_cfg.normal_layer, POS_ENT, KC_ENT);
    expect_keymap(vim_cfg.normal_layer, POS_TAB, KC_TAB);
}

/* ================================================================== */
/* 组 L31~L40：NORMAL_SHIFT / NORMAL_CTRL 层内容                       */
/* ================================================================== */
static void L31_layer_shift_upper_commands(void) {
    expect_keymap(vim_cfg.normal_shift_layer, POS_D, VIM_D_UPPER);
    expect_keymap(vim_cfg.normal_shift_layer, POS_C, VIM_C_UPPER);
    expect_keymap(vim_cfg.normal_shift_layer, POS_Y, VIM_Y_UPPER);
    expect_keymap(vim_cfg.normal_shift_layer, POS_S, VIM_S_UPPER);
    expect_keymap(vim_cfg.normal_shift_layer, POS_W, VIM_W_UPPER);
    expect_keymap(vim_cfg.normal_shift_layer, POS_B, VIM_B_UPPER);
    expect_keymap(vim_cfg.normal_shift_layer, POS_E, VIM_E_UPPER);
    expect_keymap(vim_cfg.normal_shift_layer, POS_J, VIM_J_UPPER);
    expect_keymap(vim_cfg.normal_shift_layer, POS_G, VIM_G_UPPER);
    expect_keymap(vim_cfg.normal_shift_layer, POS_P, VIM_P_UPPER);
    expect_keymap(vim_cfg.normal_shift_layer, POS_I, VIM_I_UPPER);
    expect_keymap(vim_cfg.normal_shift_layer, POS_A, VIM_A_UPPER);
    expect_keymap(vim_cfg.normal_shift_layer, POS_O, VIM_O_UPPER);
    expect_keymap(vim_cfg.normal_shift_layer, POS_X, VIM_X_UPPER);
}

static void L32_layer_shift_symbols(void) {
    expect_keymap(vim_cfg.normal_shift_layer, POS_4, VIM_DOLLAR);
    expect_keymap(vim_cfg.normal_shift_layer, POS_6, VIM_CARET);
    expect_keymap(vim_cfg.normal_shift_layer, POS_EQL, VIM_DOWN_HOME);
}

static void L33_layer_shift_layer_switches(void) {
    expect_keymap(vim_cfg.normal_shift_layer, POS_V, VIM_VLINE);
    expect_keymap(vim_cfg.normal_shift_layer, POS_Z, TO(vim_cfg.z_layer));
    expect_keymap(vim_cfg.normal_shift_layer, POS_DOT, TO(vim_cfg.indent_layer));
    expect_keymap(vim_cfg.normal_shift_layer, POS_COMM, TO(vim_cfg.indent_layer));
}

static void L34_layer_shift_esc_is_transparent(void) {
    expect_keymap(vim_cfg.normal_shift_layer, POS_ESC, KC_TRNS);
}

static void L35_layer_shift_swallows_symbols(void) {
    expect_keymap(vim_cfg.normal_shift_layer, POS_D, VIM_D_UPPER);
    expect_keymap(vim_cfg.normal_shift_layer, POS_1, KC_NO);
    expect_keymap(vim_cfg.normal_shift_layer, POS_2, KC_NO);
    expect_keymap(vim_cfg.normal_shift_layer, POS_3, KC_NO);
    expect_keymap(vim_cfg.normal_shift_layer, POS_5, KC_NO);
    expect_keymap(vim_cfg.normal_shift_layer, POS_7, KC_NO);
    expect_keymap(vim_cfg.normal_shift_layer, POS_8, KC_NO);
    expect_keymap(vim_cfg.normal_shift_layer, POS_9, KC_NO);
    expect_keymap(vim_cfg.normal_shift_layer, POS_0, KC_NO);
    expect_keymap(vim_cfg.normal_shift_layer, POS_MINS, KC_NO);
    expect_keymap(vim_cfg.normal_shift_layer, POS_SCLN, KC_NO);
    expect_keymap(vim_cfg.normal_shift_layer, POS_QUOT, KC_NO);
    expect_keymap(vim_cfg.normal_shift_layer, POS_GRV, KC_NO);
    expect_keymap(vim_cfg.normal_shift_layer, POS_LBRC, KC_NO);
    expect_keymap(vim_cfg.normal_shift_layer, POS_RBRC, KC_NO);
    expect_keymap(vim_cfg.normal_shift_layer, POS_BSLS, KC_NO);
    expect_keymap(vim_cfg.normal_shift_layer, POS_SLSH, KC_NO);
}

static void L36_layer_ctrl_special(void) {
    expect_keymap(vim_cfg.normal_ctrl_layer, POS_F, VIM_CTRL_F);
    expect_keymap(vim_cfg.normal_ctrl_layer, POS_B, VIM_CTRL_B);
}

static void L37_layer_ctrl_passthrough_base_values(void) {
    expect_keymap(vim_cfg.normal_ctrl_layer, POS_C, KC_C);
    expect_keymap(vim_cfg.normal_ctrl_layer, POS_H, KC_H);
    expect_keymap(vim_cfg.normal_ctrl_layer, POS_1, KC_1);
    expect_keymap(vim_cfg.normal_ctrl_layer, POS_COMM, KC_COMM);
    expect_keymap_not(vim_cfg.normal_ctrl_layer, POS_C, KC_TRNS);
    expect_keymap_not(vim_cfg.normal_ctrl_layer, POS_H, KC_TRNS);
}

/* ================================================================== */
/* 组 L41~L50：VISUAL / VISUAL_LINE / G / MOUSE 层内容                 */
/* ================================================================== */
static void L38_layer_visual_moves(void) {
    expect_keymap(vim_cfg.visual_layer, POS_H, VIM_VIS_H);
    expect_keymap(vim_cfg.visual_layer, POS_J, VIM_VIS_J);
    expect_keymap(vim_cfg.visual_layer, POS_K, VIM_VIS_K);
    expect_keymap(vim_cfg.visual_layer, POS_L, VIM_VIS_L);
    expect_keymap(vim_cfg.visual_layer, POS_W, VIM_VIS_W);
    expect_keymap(vim_cfg.visual_layer, POS_B, VIM_VIS_B);
    expect_keymap(vim_cfg.visual_layer, POS_E, VIM_VIS_E);
    expect_keymap(vim_cfg.visual_layer, POS_0, VIM_VIS_0);
}

static void L39_layer_visual_actions(void) {
    expect_keymap(vim_cfg.visual_layer, POS_D, VIM_VIS_D);
    expect_keymap(vim_cfg.visual_layer, POS_X, VIM_VIS_X);
    expect_keymap(vim_cfg.visual_layer, POS_Y, VIM_VIS_Y);
    expect_keymap(vim_cfg.visual_layer, POS_C, VIM_VIS_C);
    expect_keymap(vim_cfg.visual_layer, POS_S, VIM_VIS_S);
    expect_keymap(vim_cfg.visual_layer, POS_P, VIM_VIS_P);
    expect_keymap(vim_cfg.visual_layer, POS_G, TO(vim_cfg.g_layer));
}

static void L40_layer_visual_shift_cells(void) {
    expect_keymap(vim_cfg.visual_shift_layer, POS_D, VIM_D_UPPER);
    expect_keymap(vim_cfg.visual_shift_layer, POS_C, VIM_C_UPPER);
    expect_keymap(vim_cfg.visual_shift_layer, POS_Y, VIM_VIS_Y);
    expect_keymap(vim_cfg.visual_shift_layer, POS_G, VIM_VIS_G);   /* X-0114：可视 g 用 VIM_VIS_G */
    expect_keymap(vim_cfg.visual_shift_layer, POS_4, VIM_VIS_DOL);
    expect_keymap(vim_cfg.visual_shift_layer, POS_6, VIM_VIS_CARET);
    expect_keymap(vim_cfg.visual_shift_layer, POS_A, KC_NO);
    expect_keymap(vim_cfg.visual_shift_layer, POS_Q, KC_NO);
}

static void L41_layer_visual_line_swallows_h_l_zero(void) {
    expect_keymap(vim_cfg.visual_line_layer, POS_J, VIM_VIS_J);
    expect_keymap(vim_cfg.visual_line_layer, POS_H, KC_NO);
    expect_keymap(vim_cfg.visual_line_layer, POS_L, KC_NO);
    expect_keymap(vim_cfg.visual_line_layer, POS_0, KC_NO);
}

static void L42_layer_visual_line_moves_and_actions(void) {
    expect_keymap(vim_cfg.visual_line_layer, POS_J, VIM_VIS_J);
    expect_keymap(vim_cfg.visual_line_layer, POS_K, VIM_VIS_K);
    expect_keymap(vim_cfg.visual_line_layer, POS_W, VIM_VIS_W);
    expect_keymap(vim_cfg.visual_line_layer, POS_E, VIM_VIS_E);
    expect_keymap(vim_cfg.visual_line_layer, POS_B, VIM_VIS_B);
    expect_keymap(vim_cfg.visual_line_layer, POS_D, VIM_VIS_D);
    expect_keymap(vim_cfg.visual_line_layer, POS_X, VIM_VIS_X);
    expect_keymap(vim_cfg.visual_line_layer, POS_Y, VIM_VIS_Y);
    expect_keymap(vim_cfg.visual_line_layer, POS_C, VIM_VIS_C);
    expect_keymap(vim_cfg.visual_line_layer, POS_S, VIM_VIS_S);
    expect_keymap(vim_cfg.visual_line_layer, POS_P, VIM_VIS_P);
    expect_keymap(vim_cfg.visual_line_layer, POS_G, TO(vim_cfg.g_layer));
    expect_keymap(vim_cfg.visual_line_layer, POS_V, TO(vim_cfg.visual_layer));
}

static void L43_layer_g_content(void) {
    expect_keymap(vim_cfg.g_layer, POS_G, VIM_GG);
    expect_keymap(vim_cfg.g_layer, POS_Q, VIM_PASSTHRU);
    expect_keymap(vim_cfg.g_layer, POS_A, VIM_PASSTHRU);
    expect_keymap(vim_cfg.g_layer, POS_LSFT, KC_NO);
    expect_keymap(vim_cfg.g_layer, POS_LCTL, KC_NO);
    expect_keymap(vim_cfg.g_layer, POS_LALT, KC_NO);
    expect_keymap(vim_cfg.g_layer, POS_LGUI, KC_NO);
    expect_keymap_not(vim_cfg.g_layer, POS_LSFT, VIM_PASSTHRU);
}

static void L44_layer_mouse_keys(void) {
    expect_keymap(vim_cfg.mouse_layer, POS_H, MS_LEFT);
    expect_keymap(vim_cfg.mouse_layer, POS_J, MS_DOWN);
    expect_keymap(vim_cfg.mouse_layer, POS_K, MS_UP);
    expect_keymap(vim_cfg.mouse_layer, POS_L, MS_RGHT);
    expect_keymap(vim_cfg.mouse_layer, POS_UP, MS_WHLU);
    expect_keymap(vim_cfg.mouse_layer, POS_DOWN, MS_WHLD);
    expect_keymap(vim_cfg.mouse_layer, POS_SPC, MS_BTN1);
    expect_keymap(vim_cfg.mouse_layer, POS_ENT, MS_BTN2);
}

/* ================================================================== */
/* 组 L45~L48：FN 层内容                                               */
/* ================================================================== */
static void L45_layer_fn_fkeys(void) {
    expect_keymap(vim_cfg.fn_layer, POS_1, KC_F1);
    expect_keymap(vim_cfg.fn_layer, POS_2, KC_F2);
    expect_keymap(vim_cfg.fn_layer, POS_3, KC_F3);
    expect_keymap(vim_cfg.fn_layer, POS_4, KC_F4);
    expect_keymap(vim_cfg.fn_layer, POS_5, KC_F5);
    expect_keymap(vim_cfg.fn_layer, POS_6, KC_F6);
    expect_keymap(vim_cfg.fn_layer, POS_7, KC_F7);
    expect_keymap(vim_cfg.fn_layer, POS_8, KC_F8);
    expect_keymap(vim_cfg.fn_layer, POS_9, KC_F9);
    expect_keymap(vim_cfg.fn_layer, POS_0, KC_F10);
    expect_keymap(vim_cfg.fn_layer, POS_MINS, KC_F11);
    expect_keymap(vim_cfg.fn_layer, POS_EQL, KC_F12);
}

static void L46_layer_fn_media(void) {
    expect_keymap(vim_cfg.fn_layer, POS_LEFT, KC_VOLD);
    expect_keymap(vim_cfg.fn_layer, POS_RGHT, KC_VOLU);
    expect_keymap(vim_cfg.fn_layer, POS_UP, KC_BRIU);
    expect_keymap(vim_cfg.fn_layer, POS_DOWN, KC_BRID);
    expect_keymap(vim_cfg.fn_layer, POS_SPC, KC_BATT);
}

static void L47_layer_fn_wireless_and_misc(void) {
    expect_keymap(vim_cfg.fn_layer, POS_Q, KC_BLE1);
    expect_keymap(vim_cfg.fn_layer, POS_W, KC_BLE2);
    expect_keymap(vim_cfg.fn_layer, POS_E, KC_BLE3);
    expect_keymap(vim_cfg.fn_layer, POS_R, KC_24G);
    expect_keymap(vim_cfg.fn_layer, POS_L, KC_SLEEP);
    expect_keymap(vim_cfg.fn_layer, POS_T, KC_USB);
}

static void L48_layer_fn_swallows_undefined(void) {
    expect_keymap(vim_cfg.fn_layer, POS_A, KC_NO);
    expect_keymap(vim_cfg.fn_layer, POS_LSFT, KC_NO);
    expect_keymap(vim_cfg.fn_layer, POS_LCTL, KC_NO);
    expect_keymap(vim_cfg.fn_layer, POS_DOT, KC_NO);
    expect_keymap(vim_cfg.fn_layer, POS_CAPS, VIM_TOGGLE);
}

/* ================================================================== */
/* 组 L49~L56：CAPS_HOLD / D_OP / C_OP / Y_OP / INDENT / Z_OP 内容     */
/* ================================================================== */
static void L49_layer_caps_hold_base_values(void) {
    expect_keymap(vim_cfg.caps_hold_layer, POS_A, KC_A);
    expect_keymap(vim_cfg.caps_hold_layer, POS_1, KC_1);
    expect_keymap(vim_cfg.caps_hold_layer, POS_C, KC_C);
    expect_keymap_not(vim_cfg.caps_hold_layer, POS_A, KC_TRNS);
}

static void L50_layer_d_op_targets(void) {
    expect_keymap(vim_cfg.delete_op_layer, POS_D, VIM_OP_DD);
    expect_keymap(vim_cfg.delete_op_layer, POS_W, VIM_OP_DW);
    expect_keymap(vim_cfg.delete_op_layer, POS_B, VIM_OP_DB);
    expect_keymap(vim_cfg.delete_op_layer, POS_E, VIM_OP_DE);
    expect_keymap(vim_cfg.delete_op_layer, POS_J, VIM_OP_DJ);
    expect_keymap(vim_cfg.delete_op_layer, POS_K, VIM_OP_DK);
    expect_keymap(vim_cfg.delete_op_layer, POS_L, VIM_OP_DL);
    expect_keymap(vim_cfg.delete_op_layer, POS_0, VIM_OP_D0);
    expect_keymap(vim_cfg.delete_op_layer, POS_4, VIM_OP_DDOL);
    expect_keymap(vim_cfg.delete_op_layer, POS_G, VIM_OP_DG_OR_GG);
}

static void L51_layer_d_op_digits_and_nontargets(void) {
    expect_keymap(vim_cfg.delete_op_layer, POS_1, KC_NO);
    expect_keymap(vim_cfg.delete_op_layer, POS_2, KC_NO);
    expect_keymap(vim_cfg.delete_op_layer, POS_3, KC_NO);
    expect_keymap(vim_cfg.delete_op_layer, POS_5, KC_NO);
    expect_keymap(vim_cfg.delete_op_layer, POS_6, KC_NO);
    expect_keymap(vim_cfg.delete_op_layer, POS_7, KC_NO);
    expect_keymap(vim_cfg.delete_op_layer, POS_8, KC_NO);
    expect_keymap(vim_cfg.delete_op_layer, POS_9, KC_NO);
    expect_keymap(vim_cfg.delete_op_layer, POS_Q, VIM_PASSTHRU);
    expect_keymap(vim_cfg.delete_op_layer, POS_A, VIM_PASSTHRU);
}

static void L52_layer_c_op_targets(void) {
    expect_keymap(vim_cfg.change_op_layer, POS_C, VIM_OP_CC);
    expect_keymap(vim_cfg.change_op_layer, POS_W, VIM_OP_CW);
    expect_keymap(vim_cfg.change_op_layer, POS_B, VIM_OP_CB);
    expect_keymap(vim_cfg.change_op_layer, POS_E, VIM_OP_CE);
    expect_keymap(vim_cfg.change_op_layer, POS_J, VIM_OP_CJ);
    expect_keymap(vim_cfg.change_op_layer, POS_K, VIM_OP_CK);
    expect_keymap(vim_cfg.change_op_layer, POS_L, VIM_OP_CL);
    expect_keymap(vim_cfg.change_op_layer, POS_0, VIM_OP_C0);
    expect_keymap(vim_cfg.change_op_layer, POS_4, VIM_OP_CDOL);
    expect_keymap(vim_cfg.change_op_layer, POS_G, VIM_OP_CG_OR_GG);
    expect_keymap(vim_cfg.change_op_layer, POS_3, KC_NO);
    expect_keymap(vim_cfg.change_op_layer, POS_Q, VIM_PASSTHRU);
}

static void L53_layer_y_op_targets(void) {
    expect_keymap(vim_cfg.yank_op_layer, POS_Y, VIM_OP_YY);
    expect_keymap(vim_cfg.yank_op_layer, POS_W, VIM_OP_YW);
    expect_keymap(vim_cfg.yank_op_layer, POS_B, VIM_OP_YB);
    expect_keymap(vim_cfg.yank_op_layer, POS_E, VIM_OP_YE);
    expect_keymap(vim_cfg.yank_op_layer, POS_J, VIM_OP_YJ);
    expect_keymap(vim_cfg.yank_op_layer, POS_K, VIM_OP_YK);
    expect_keymap(vim_cfg.yank_op_layer, POS_L, VIM_OP_YL);
    expect_keymap(vim_cfg.yank_op_layer, POS_0, VIM_OP_Y0);
    expect_keymap(vim_cfg.yank_op_layer, POS_4, VIM_OP_YDOL);
    expect_keymap(vim_cfg.yank_op_layer, POS_G, VIM_OP_YG_OR_GG);
    expect_keymap(vim_cfg.yank_op_layer, POS_3, KC_NO);
    expect_keymap(vim_cfg.yank_op_layer, POS_Q, VIM_PASSTHRU);
}

static void L54_layer_indent_targets(void) {
    expect_keymap(vim_cfg.indent_layer, POS_DOT, VIM_OP_GT);
    expect_keymap(vim_cfg.indent_layer, POS_COMM, VIM_OP_LT);
    expect_keymap(vim_cfg.indent_layer, POS_W, VIM_OP_GT_W);
    expect_keymap(vim_cfg.indent_layer, POS_B, VIM_OP_GT_B);
    expect_keymap(vim_cfg.indent_layer, POS_E, VIM_OP_GT_E);
    expect_keymap(vim_cfg.indent_layer, POS_J, VIM_OP_GT_J);
    expect_keymap(vim_cfg.indent_layer, POS_K, VIM_OP_GT_K);
}

static void L55_layer_indent_digits_and_nontargets(void) {
    expect_keymap(vim_cfg.indent_layer, POS_1, KC_NO);
    expect_keymap(vim_cfg.indent_layer, POS_3, KC_NO);
    expect_keymap(vim_cfg.indent_layer, POS_0, KC_NO);
    expect_keymap(vim_cfg.indent_layer, POS_Q, VIM_PASSTHRU);
    expect_keymap(vim_cfg.indent_layer, POS_LSFT, KC_NO);
}

static void L56_layer_z_op_content(void) {
    expect_keymap(vim_cfg.z_layer, POS_Z, VIM_OP_ZZ);
    expect_keymap(vim_cfg.z_layer, POS_1, KC_NO);
    expect_keymap(vim_cfg.z_layer, POS_3, KC_NO);
    expect_keymap(vim_cfg.z_layer, POS_Q, VIM_PASSTHRU);
    expect_keymap(vim_cfg.z_layer, POS_LSFT, KC_NO);
}


/* ================================================================== */
/* 组 E：执行表——单键命令                                             */
/* ================================================================== */
static void E01_vim_i_enters_insert(void) {
    enter_normal();
    test_tap_keycode(VIM_I);
    expect_no_frames();
    expect_mode(vim_cfg.base_layer);
}

static void E02_vim_a_right_then_insert(void) {
    enter_normal();
    exp_tap(KC_RGHT);
    test_tap_keycode(VIM_A);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void E03_vim_o_end_shift_enter_insert(void) {
    enter_normal();
    exp_tap(KC_END);
    exp_chord(MOD_BIT_LSFT, KC_ENT);
    test_tap_keycode(VIM_O);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void E04_vim_p_char_right_ctrl_v(void) {
    enter_normal();
    exp_tap(KC_RGHT);
    exp_chord(MOD_BIT_LCTRL, KC_V);
    test_tap_keycode(VIM_P);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void E05_vim_p_line_end_right_shift_enter_ctrl_v(void) {
    enter_normal();
    test_tap_keycode(VIM_OP_YY);      /* 置 last_yank_kind = 行级 */
    clear_frames();
    exp_tap(KC_END);
    exp_tap(KC_RGHT);
    exp_chord(MOD_BIT_LSFT, KC_ENT);
    exp_chord(MOD_BIT_LCTRL, KC_V);
    test_tap_keycode(VIM_P);
    expect_frames();
}

static void E06_vim_p_upper_ctrl_v(void) {
    enter_normal();
    exp_chord(MOD_BIT_LCTRL, KC_V);
    test_tap_keycode(VIM_P_UPPER);
    expect_frames();
}

static void E07_vim_u_ctrl_z(void) {
    enter_normal();
    exp_chord(MOD_BIT_LCTRL, KC_Z);
    test_tap_keycode(VIM_U);
    expect_frames();
}

static void E08_vim_u_count3_ctrl_z(void) {
    enter_normal();
    test_tap_keycode(VIM_3);
    expect_no_frames();
    exp_chord_n(MOD_BIT_LCTRL, KC_Z, 3);
    test_tap_keycode(VIM_U);
    expect_frames();
}

static void E09_vim_s_select_change_insert(void) {
    enter_normal();
    exp_chord(MOD_BIT_LSFT, KC_RGHT);
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap_keycode(VIM_S);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void E10_vim_x_delete(void) {
    enter_normal();
    exp_tap(KC_DEL);
    test_tap_keycode(VIM_X);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void E11_vim_x_count3_delete(void) {
    enter_normal();
    test_tap_keycode(VIM_3);
    exp_tap_n(KC_DEL, 3);
    test_tap_keycode(VIM_X);
    expect_frames();
}

static void E12_vim_x_upper_backspace(void) {
    enter_normal();
    exp_tap(KC_BSPC);
    test_tap_keycode(VIM_X_UPPER);
    expect_frames();
}

static void E13_vim_w_ctrl_right(void) {
    enter_normal();
    exp_chord(MOD_BIT_LCTRL, KC_RGHT);
    test_tap_keycode(VIM_W);
    expect_frames();
}

static void E14_vim_w_count3(void) {
    enter_normal();
    test_tap_keycode(VIM_3);
    exp_chord_n(MOD_BIT_LCTRL, KC_RGHT, 3);
    test_tap_keycode(VIM_W);
    expect_frames();
}

static void E15_vim_b_ctrl_left(void) {
    enter_normal();
    exp_chord(MOD_BIT_LCTRL, KC_LEFT);
    test_tap_keycode(VIM_B);
    expect_frames();
}

static void E16_vim_e_ctrl_right(void) {
    enter_normal();
    exp_chord(MOD_BIT_LCTRL, KC_RGHT);
    test_tap_keycode(VIM_E);
    expect_frames();
}

static void E17_vim_0_home(void) {
    enter_normal();
    exp_tap(KC_HOME);
    test_tap(POS_0);                  /* NORMAL 的 0 → Home（不是计数） */
    expect_frames();
}

static void E18_vim_dollar_end(void) {
    enter_normal();
    exp_tap(KC_END);
    test_tap_keycode(VIM_DOLLAR);
    expect_frames();
}

static void E19_vim_caret_home(void) {
    enter_normal();
    exp_tap(KC_HOME);
    test_tap_keycode(VIM_CARET);
    expect_frames();
}

static void E20_vim_d_upper_char(void) {
    enter_normal();
    layer_move(vim_cfg.visual_layer);
    exp_chord(MOD_BIT_LSFT, KC_END);
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap_keycode(VIM_D_UPPER);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void E21_vim_d_upper_line(void) {
    enter_normal();
    layer_move(vim_cfg.visual_line_layer);
    exp_tap(KC_HOME);
    exp_hold_on(MOD_BIT_LSFT);
    exp_tap_held(KC_END);
    exp_tap_held(KC_RGHT);
    exp_hold_off();
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap_keycode(VIM_D_UPPER);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void E22_vim_c_upper_char_insert(void) {
    enter_normal();
    layer_move(vim_cfg.visual_layer);
    exp_chord(MOD_BIT_LSFT, KC_END);
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap_keycode(VIM_C_UPPER);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void E23_vim_y_upper_linewise(void) {
    enter_normal();
    exp_tap(KC_HOME);
    exp_tap(KC_HOME);
    exp_hold_on(MOD_BIT_LSFT);
    exp_tap_held(KC_DOWN);
    exp_hold_off();
    exp_chord(MOD_BIT_LCTRL, KC_C);
    exp_tap(KC_ESC);
    exp_tap(KC_UP);
    test_tap_keycode(VIM_Y_UPPER);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void E24_vim_s_upper_cc(void) {
    enter_normal();
    exp_tap(KC_HOME);
    exp_tap(KC_HOME);
    exp_hold_on(MOD_BIT_LSFT);
    exp_tap_held(KC_END);
    exp_tap_held(KC_RGHT);
    exp_hold_off();
    exp_chord(MOD_BIT_LCTRL, KC_X);
    exp_chord(MOD_BIT_LSFT, KC_ENT);
    exp_tap(KC_LEFT);
    test_tap_keycode(VIM_S_UPPER);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void E25_vim_j_upper_join(void) {
    enter_normal();
    exp_tap(KC_END);
    exp_tap(KC_SPC);
    exp_tap(KC_DEL);
    exp_tap(KC_LEFT);
    test_tap_keycode(VIM_J_UPPER);
    expect_frames();
}

static void E26_vim_i_upper_home_insert(void) {
    enter_normal();
    exp_tap(KC_HOME);
    test_tap_keycode(VIM_I_UPPER);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void E27_vim_a_upper_end_insert(void) {
    enter_normal();
    exp_tap(KC_END);
    test_tap_keycode(VIM_A_UPPER);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void E28_vim_o_upper_above(void) {
    enter_normal();
    exp_tap(KC_HOME);
    exp_chord(MOD_BIT_LSFT, KC_ENT);
    exp_tap(KC_UP);
    test_tap_keycode(VIM_O_UPPER);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void E29_vim_w_upper(void) {
    enter_normal();
    exp_chord(MOD_BIT_LCTRL, KC_RGHT);
    test_tap_keycode(VIM_W_UPPER);
    expect_frames();
}

static void E30_vim_b_upper(void) {
    enter_normal();
    exp_chord(MOD_BIT_LCTRL, KC_LEFT);
    test_tap_keycode(VIM_B_UPPER);
    expect_frames();
}

static void E31_vim_e_upper(void) {
    enter_normal();
    exp_chord(MOD_BIT_LCTRL, KC_RGHT);
    test_tap_keycode(VIM_E_UPPER);
    expect_frames();
}

static void E32_vim_g_upper_ctrl_end(void) {
    enter_normal();
    exp_chord(MOD_BIT_LCTRL, KC_END);
    test_tap_keycode(VIM_G_UPPER);
    expect_frames();
}

static void E33_vim_gg_ctrl_home(void) {
    enter_normal();
    exp_chord(MOD_BIT_LCTRL, KC_HOME);
    test_tap_keycode(VIM_GG);
    expect_frames();
}

static void E34_vim_gg_vis_ctrl_shift_home(void) {
    enter_normal();
    exp_chord(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_HOME);
    test_tap_keycode(VIM_GG_VIS);
    expect_frames();
}

static void E35_vim_gg_vline_ctrl_shift_home(void) {
    enter_normal();
    exp_chord(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_HOME);
    test_tap_keycode(VIM_GG_VLINE);
    expect_frames();
}

static void E36_vim_zz_ctrl_s(void) {
    enter_normal();
    exp_chord(MOD_BIT_LCTRL, KC_S);
    test_tap_keycode(VIM_OP_ZZ);
    expect_frames();
}

static void E37_vim_ctrl_f_pagedown(void) {
    enter_normal();
    exp_tap(KC_PGDN);
    test_tap_keycode(VIM_CTRL_F);
    expect_frames();
}

static void E38_vim_ctrl_b_pageup(void) {
    enter_normal();
    exp_tap(KC_PGUP);
    test_tap_keycode(VIM_CTRL_B);
    expect_frames();
}

static void E39_ctrl_f_clears_physical_ctrl(void) {
    enter_normal();
    exp_mod_press(MOD_BIT_LCTRL);
    test_press(POS_LCTL);
    exp_tap(KC_PGDN);
    test_tap(POS_F);
    exp_mod_release(MOD_BIT_LCTRL);
    test_release(POS_LCTL);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void E40_ctrl_b_clears_physical_ctrl(void) {
    enter_normal();
    exp_mod_press(MOD_BIT_LCTRL);
    test_press(POS_LCTL);
    exp_tap(KC_PGUP);
    test_tap(POS_B);
    exp_mod_release(MOD_BIT_LCTRL);
    test_release(POS_LCTL);
    expect_frames();
}

/* ================================================================== */
/* 组 O：操作符（D / C / Y / INDENT / Z）                             */
/* ================================================================== */
static void exp_op_dd(int n) {
    exp_tap(KC_HOME);
    exp_tap(KC_HOME);
    exp_hold_on(MOD_BIT_LSFT);
    exp_tap_held_n(KC_DOWN, n - 1);
    exp_tap_held(KC_END);
    exp_tap_held(KC_RGHT);
    exp_hold_off();
    exp_chord(MOD_BIT_LCTRL, KC_X);
}

static void exp_op_cc(int n) {
    exp_op_dd(n);
    exp_chord(MOD_BIT_LSFT, KC_ENT);
    exp_tap(KC_LEFT);
}

static void exp_op_yy(int n) {
    exp_tap(KC_HOME);
    exp_tap(KC_HOME);
    exp_hold_on(MOD_BIT_LSFT);
    exp_tap_held_n(KC_DOWN, n);
    exp_hold_off();
    exp_chord(MOD_BIT_LCTRL, KC_C);
    exp_tap(KC_ESC);
    exp_tap(KC_UP);
}

static void exp_op_yj(int n) {
    exp_tap(KC_HOME);
    exp_hold_on(MOD_BIT_LSFT);
    exp_tap_held_n(KC_DOWN, n);
    exp_hold_off();
    exp_chord(MOD_BIT_LCTRL, KC_C);
    exp_tap(KC_ESC);
}

static void exp_op_dj(int n) {
    exp_tap(KC_HOME);
    exp_hold_on(MOD_BIT_LSFT);
    exp_tap_held_n(KC_DOWN, n);
    exp_hold_off();
    exp_chord(MOD_BIT_LCTRL, KC_X);
}

static void exp_op_dl(int n) {
    exp_hold_on(MOD_BIT_LSFT);
    exp_tap_held_n(KC_RGHT, n);
    exp_hold_off();
    exp_chord(MOD_BIT_LCTRL, KC_X);
}

static void O01_op_dd_1(void) {
    enter_normal(); exp_op_dd(1); test_tap_keycode(VIM_OP_DD);
    expect_frames(); expect_mode(vim_cfg.normal_layer);
}

static void O02_op_dd_3(void) {
    enter_normal(); test_tap_keycode(VIM_3); exp_op_dd(3); test_tap_keycode(VIM_OP_DD);
    expect_frames(); expect_mode(vim_cfg.normal_layer);
}

static void O03_op_dd_9(void) {
    enter_normal(); test_tap_keycode(VIM_9); exp_op_dd(9); test_tap_keycode(VIM_OP_DD);
    expect_frames();
}

static void O04_op_cc_1(void) {
    enter_normal(); exp_op_cc(1); test_tap_keycode(VIM_OP_CC);
    expect_frames(); expect_mode(vim_cfg.base_layer);
}

static void O05_op_cc_3(void) {
    enter_normal(); test_tap_keycode(VIM_3); exp_op_cc(3); test_tap_keycode(VIM_OP_CC);
    expect_frames(); expect_mode(vim_cfg.base_layer);
}

static void O06_op_yy_1(void) {
    enter_normal(); exp_op_yy(1); test_tap_keycode(VIM_OP_YY);
    expect_frames(); expect_mode(vim_cfg.normal_layer);
}

static void O07_op_yy_3(void) {
    enter_normal(); test_tap_keycode(VIM_3); exp_op_yy(3); test_tap_keycode(VIM_OP_YY);
    expect_frames();
}

static void O08_op_dw_1(void) {
    enter_normal();
    exp_chord(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_RGHT);
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap_keycode(VIM_OP_DW);
    expect_frames();
}

static void O09_op_dw_3(void) {
    enter_normal(); test_tap_keycode(VIM_3);
    exp_chord_n(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_RGHT, 3);
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap_keycode(VIM_OP_DW);
    expect_frames();
}

static void O10_op_db_1(void) {
    enter_normal();
    exp_chord(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_LEFT);
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap_keycode(VIM_OP_DB);
    expect_frames();
}

static void O11_op_de_1(void) {
    enter_normal();
    exp_chord(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_RGHT);
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap_keycode(VIM_OP_DE);
    expect_frames();
}

static void O12_op_dj_1(void) {
    enter_normal(); exp_op_dj(1); test_tap_keycode(VIM_OP_DJ);
    expect_frames();
}

static void O13_op_dj_3(void) {
    enter_normal(); test_tap_keycode(VIM_3); exp_op_dj(3); test_tap_keycode(VIM_OP_DJ);
    expect_frames();
}

static void O14_op_dk_1(void) {
    enter_normal();
    exp_tap(KC_HOME);
    exp_hold_on(MOD_BIT_LSFT);
    exp_tap_held(KC_UP);
    exp_hold_off();
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap_keycode(VIM_OP_DK);
    expect_frames();
}

static void O15_op_dl_1(void) {
    enter_normal(); exp_op_dl(1); test_tap_keycode(VIM_OP_DL);
    expect_frames();
}

static void O16_op_dl_3(void) {
    enter_normal(); test_tap_keycode(VIM_3); exp_op_dl(3); test_tap_keycode(VIM_OP_DL);
    expect_frames();
}

static void O17_op_d0(void) {
    enter_normal();
    exp_chord(MOD_BIT_LSFT, KC_HOME);
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap_keycode(VIM_OP_D0);
    expect_frames();
}

static void O18_op_ddol(void) {
    enter_normal();
    exp_chord(MOD_BIT_LSFT, KC_END);
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap_keycode(VIM_OP_DDOL);
    expect_frames();
}

static void O19_op_dg(void) {
    enter_normal();
    exp_chord(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_END);
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap_keycode(VIM_OP_DG);
    expect_frames();
}

static void O20_op_dgg(void) {
    enter_normal();
    exp_chord(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_HOME);
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap_keycode(VIM_OP_DGG);
    expect_frames();
}

static void O21_op_cw(void) {
    enter_normal();
    exp_chord(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_RGHT);
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap_keycode(VIM_OP_CW);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void O22_op_cdol(void) {
    enter_normal();
    exp_chord(MOD_BIT_LSFT, KC_END);
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap_keycode(VIM_OP_CDOL);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void O23_op_c0(void) {
    enter_normal();
    exp_chord(MOD_BIT_LSFT, KC_HOME);
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap_keycode(VIM_OP_C0);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void O24_op_cg(void) {
    enter_normal();
    exp_chord(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_END);
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap_keycode(VIM_OP_CG);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void O25_op_cj(void) {
    enter_normal();
    exp_tap(KC_HOME);
    exp_hold_on(MOD_BIT_LSFT);
    exp_tap_held(KC_DOWN);
    exp_hold_off();
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap_keycode(VIM_OP_CJ);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void O26_op_yw(void) {
    enter_normal();
    exp_chord(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_RGHT);
    exp_chord(MOD_BIT_LCTRL, KC_C);
    exp_tap(KC_ESC);
    test_tap_keycode(VIM_OP_YW);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void O27_op_ydol(void) {
    enter_normal();
    exp_chord(MOD_BIT_LSFT, KC_END);
    exp_chord(MOD_BIT_LCTRL, KC_C);
    exp_tap(KC_ESC);
    test_tap_keycode(VIM_OP_YDOL);
    expect_frames();
}

static void O28_op_y0(void) {
    enter_normal();
    exp_chord(MOD_BIT_LSFT, KC_HOME);
    exp_chord(MOD_BIT_LCTRL, KC_C);
    exp_tap(KC_ESC);
    test_tap_keycode(VIM_OP_Y0);
    expect_frames();
}

static void O29_op_yg(void) {
    enter_normal();
    exp_chord(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_END);
    exp_chord(MOD_BIT_LCTRL, KC_C);
    exp_tap(KC_ESC);
    test_tap_keycode(VIM_OP_YG);
    expect_frames();
}

static void O30_op_yj(void) {
    enter_normal();
    exp_op_yj(1);
    test_tap_keycode(VIM_OP_YJ);
    expect_frames();
}

static void O31_op_d_shift_4_is_ddol(void) {
    enter_d_op();
    exp_chord(MOD_BIT_LSFT, KC_END);
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_press(POS_LSFT);
    test_tap(POS_4);
    test_release(POS_LSFT);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void O32_op_d_shift_g_is_dG(void) {
    enter_d_op();
    exp_chord(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_END);
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_press(POS_LSFT);
    test_tap(POS_G);
    expect_frames();
    test_release(POS_LSFT);
    expect_mode(vim_cfg.normal_layer);
}

static void O33_op_dgg_keys(void) {
    enter_d_op();
    test_tap(POS_G);
    expect_no_frames();
    expect_mode(vim_cfg.delete_op_layer);
    exp_chord(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_HOME);
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap(POS_G);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void O34_op_d_g_j_falls_back(void) {
    enter_d_op();
    test_tap(POS_G);
    exp_tap(KC_DOWN);
    test_tap(POS_J);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void O35_op_esc_cancels(void) {
    enter_d_op();
    exp_tap(KC_ESC);
    test_tap(POS_ESC);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void O36_op_nontarget_q(void) {
    enter_d_op();
    test_tap(POS_Q);
    expect_no_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void O37_op_nontarget_f5_passthrough(void) {
    enter_d_op();
    exp_tap(KC_F5);
    test_tap(POS_F5);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void O38_op_d3w_swallows_digit(void) {
    enter_d_op();
    test_tap(POS_3);
    expect_no_frames();
    expect_mode(vim_cfg.delete_op_layer);
    exp_chord(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_RGHT);
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap(POS_W);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void O39_op_c_esc(void) {
    enter_c_op();
    exp_tap(KC_ESC);
    test_tap(POS_ESC);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void O40_op_y_esc(void) {
    enter_y_op();
    exp_tap(KC_ESC);
    test_tap(POS_ESC);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void O41_op_indent_gt2(void) {
    enter_indent_gt();
    exp_tap(KC_TAB);
    test_tap(POS_DOT);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void O42_op_indent_gt3_count(void) {
    enter_normal();
    test_tap(POS_3);
    exp_mod_press(MOD_BIT_LSFT);
    test_press(POS_LSFT);
    test_tap(POS_DOT);           /* 第一次 >：进 INDENT */
    exp_tap_n(KC_TAB, 3);
    test_tap(POS_DOT);           /* 第二次 >：按 count 缩进 3 行 */
    exp_mod_release(MOD_BIT_LSFT);
    test_release(POS_LSFT);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void O43_op_indent_lt2(void) {
    enter_indent_lt();
    exp_chord(MOD_BIT_LSFT, KC_TAB);
    test_tap(POS_COMM);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void O44_op_indent_lt3_count(void) {
    enter_normal();
    test_tap(POS_3);
    exp_mod_press(MOD_BIT_LSFT);
    test_press(POS_LSFT);
    test_tap(POS_COMM);          /* 第一次 <：进 INDENT */
    exp_chord_n(MOD_BIT_LSFT, KC_TAB, 3);
    test_tap(POS_COMM);          /* 第二次 <：按 count 反缩进 3 行 */
    exp_mod_release(MOD_BIT_LSFT);
    test_release(POS_LSFT);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void O45_op_indent_lt_inside(void) {
    enter_indent_gt();
    exp_chord(MOD_BIT_LSFT, KC_TAB);
    test_tap(POS_COMM);        /* INDENT 内 < = 反缩进 */
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void O46_op_indent_digit_swallowed(void) {
    enter_indent_gt();
    test_tap(POS_3);
    expect_no_frames();
    expect_mode(vim_cfg.indent_layer);
}

static void O47_op_z_digit_swallowed(void) {
    enter_z_op();
    test_tap(POS_3);
    expect_no_frames();
    expect_mode(vim_cfg.z_layer);
}

static void O48_op_zz_keys(void) {
    enter_z_op();
    exp_chord(MOD_BIT_LCTRL, KC_S);
    test_tap(POS_Z);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void O49_op_z_nontarget_q(void) {
    enter_z_op();
    test_tap(POS_Q);
    expect_no_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void O50_op_dd_via_keys(void) {
    enter_normal();
    test_tap(POS_D);
    exp_op_dd(1);
    test_tap(POS_D);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void O51_op_3dd_via_keys(void) {
    enter_normal();
    test_tap(POS_3);
    test_tap(POS_D);
    exp_op_dd(3);
    test_tap(POS_D);
    expect_frames();
}

static void O52_op_3dw_via_keys(void) {
    enter_normal();
    test_tap(POS_3);
    test_tap(POS_D);
    exp_chord_n(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_RGHT, 3);
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap(POS_W);
    expect_frames();
}

static void O53_op_d_arrow_target(void) {
    enter_d_op();
    exp_hold_on(MOD_BIT_LSFT);
    exp_tap_held(KC_RGHT);
    exp_hold_off();
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap(POS_RGHT);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void O54_op_d3w_preserves_count1(void) {
    enter_normal();
    test_tap(POS_D);
    test_tap(POS_3);
    expect_no_frames();
    exp_chord(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_RGHT);
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap(POS_W);
    expect_frames();
}

static void O55_op_d3dollar_swallowed_digit(void) {
    enter_d_op();
    test_tap(POS_3);
    test_press(POS_LSFT);        /* D_OP 内 Shift：吞掉、只记影子 */
    exp_chord(MOD_BIT_LSFT, KC_END);
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap(POS_4);
    test_release(POS_LSFT);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void O56_op_layer_shift_swallowed(void) {
    enter_d_op();
    test_press(POS_LSFT);
    expect_no_frames();
    expect_mode(vim_cfg.delete_op_layer);
    test_release(POS_LSFT);
    expect_no_frames();
    expect_mode(vim_cfg.delete_op_layer);
}

static void O57_op_d_g_esc(void) {
    enter_d_op();
    test_tap(POS_G);
    exp_tap(KC_ESC);
    test_tap(POS_ESC);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}



/* ================================================================== */
/* 组 C：计数                                                         */
/* ================================================================== */
static void C01_count_3j(void) {
    enter_normal();
    test_tap_keycode(VIM_3);
    exp_tap_n(KC_DOWN, 3);
    test_tap(POS_J);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void C02_count_9j(void) {
    enter_normal();
    test_tap_keycode(VIM_9);
    exp_tap_n(KC_DOWN, 9);
    test_tap(POS_J);
    expect_frames();
}

static void C03_count_3l(void) {
    enter_normal();
    test_tap_keycode(VIM_3);
    exp_tap_n(KC_RGHT, 3);
    test_tap(POS_L);
    expect_frames();
}

static void C04_count_3x(void) {
    enter_normal();
    test_tap_keycode(VIM_3);
    exp_tap_n(KC_DEL, 3);
    test_tap_keycode(VIM_X);
    expect_frames();
}

static void C05_count_3X_shift_x(void) {
    enter_normal();
    test_tap_keycode(VIM_3);
    exp_mod_press(MOD_BIT_LSFT);
    test_press(POS_LSFT);
    exp_tap_n(KC_BSPC, 3);
    test_tap(POS_X);
    exp_mod_release(MOD_BIT_LSFT);
    test_release(POS_LSFT);
    expect_frames();
}

static void C06_count_3u(void) {
    enter_normal();
    test_tap_keycode(VIM_3);
    exp_chord_n(MOD_BIT_LCTRL, KC_Z, 3);
    test_tap_keycode(VIM_U);
    expect_frames();
}

static void C07_count_3w(void) {
    enter_normal();
    test_tap_keycode(VIM_3);
    exp_chord_n(MOD_BIT_LCTRL, KC_RGHT, 3);
    test_tap_keycode(VIM_W);
    expect_frames();
}

static void C08_count_3b(void) {
    enter_normal();
    test_tap_keycode(VIM_3);
    exp_chord_n(MOD_BIT_LCTRL, KC_LEFT, 3);
    test_tap_keycode(VIM_B);
    expect_frames();
}

static void C09_count_3e(void) {
    enter_normal();
    test_tap_keycode(VIM_3);
    exp_chord_n(MOD_BIT_LCTRL, KC_RGHT, 3);
    test_tap_keycode(VIM_E);
    expect_frames();
}

static void C10_count_overwrite_35j(void) {
    enter_normal();
    test_tap_keycode(VIM_3);
    test_tap_keycode(VIM_5);
    exp_tap_n(KC_DOWN, 5);
    test_tap(POS_J);
    expect_frames();
}

static void C11_count_cleared_after_command(void) {
    enter_normal();
    test_tap_keycode(VIM_3);
    exp_tap_n(KC_DOWN, 3);
    test_tap(POS_J);
    expect_frames();
    clear_frames();
    exp_tap(KC_DOWN);
    test_tap(POS_J);
    expect_frames();
}

static void C12_count_cleared_by_visual(void) {
    enter_normal();
    test_tap_keycode(VIM_3);
    test_tap(POS_V);
    expect_mode(vim_cfg.visual_layer);
    clear_frames();
    exp_chord(MOD_BIT_LSFT, KC_DOWN);
    test_tap(POS_J);
    expect_frames();
}

static void C13_count_zero_command_clears(void) {
    enter_normal();
    test_tap_keycode(VIM_3);
    exp_tap(KC_HOME);
    test_tap(POS_0);
    expect_frames();
    clear_frames();
    exp_tap(KC_DOWN);
    test_tap(POS_J);
    expect_frames();
}

static void C14_count_G_dropped(void) {
    enter_normal();
    test_tap_keycode(VIM_3);
    exp_mod_press(MOD_BIT_LSFT);
    test_press(POS_LSFT);
    exp_chord(MOD_BIT_LCTRL, KC_END);
    test_tap(POS_G);
    exp_mod_release(MOD_BIT_LSFT);
    test_release(POS_LSFT);
    expect_frames();
}

static void C15_count_gg_dropped(void) {
    enter_normal();
    test_tap_keycode(VIM_3);
    test_tap(POS_G);
    exp_chord(MOD_BIT_LCTRL, KC_HOME);
    test_tap(POS_G);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void C16_count_v_dropped(void) {
    enter_normal();
    test_tap_keycode(VIM_3);
    test_tap(POS_V);
    expect_mode(vim_cfg.visual_layer);
    clear_frames();
    exp_chord(MOD_BIT_LSFT, KC_DOWN);
    test_tap(POS_J);
    expect_frames();
}

static void C17_count_vline_dropped(void) {
    enter_normal();
    test_tap_keycode(VIM_3);
    test_press(POS_LSFT);
    test_tap(POS_V);
    test_release(POS_LSFT);
    expect_mode(vim_cfg.visual_line_layer);
    clear_frames();
    exp_chord(MOD_BIT_LSFT, KC_DOWN);
    test_tap(POS_J);
    expect_frames();
}

static void C18_count_ZZ_dropped(void) {
    enter_normal();
    test_tap_keycode(VIM_3);
    test_press(POS_LSFT);
    test_tap(POS_Z);
    test_release(POS_LSFT);
    expect_mode(vim_cfg.z_layer);
    clear_frames();
    exp_chord(MOD_BIT_LCTRL, KC_S);
    test_tap(POS_Z);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void C19_count_p_once(void) {
    enter_normal();
    test_tap_keycode(VIM_3);
    exp_tap(KC_RGHT);
    exp_chord(MOD_BIT_LCTRL, KC_V);
    test_tap_keycode(VIM_P);
    expect_frames();
}

static void C20_count_dollar_once(void) {
    enter_normal();
    test_tap_keycode(VIM_3);
    exp_mod_press(MOD_BIT_LSFT);
    test_press(POS_LSFT);
    exp_tap(KC_END);
    test_tap(POS_4);
    exp_mod_release(MOD_BIT_LSFT);
    test_release(POS_LSFT);
    expect_frames();
}

static void C21_count_physical_right(void) {
    enter_normal();
    test_tap_keycode(VIM_3);
    exp_tap_n(KC_RGHT, 3);
    test_tap(POS_RGHT);
    expect_frames();
}

static void C22_visual_3l(void) {
    enter_visual();
    test_tap_keycode(VIM_3);
    exp_chord_n(MOD_BIT_LSFT, KC_RGHT, 3);
    test_tap(POS_L);
    expect_frames();
    expect_mode(vim_cfg.visual_layer);
}

static void C23_visual_3b(void) {
    enter_visual();
    test_tap_keycode(VIM_3);
    exp_chord_n(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_LEFT, 3);
    test_tap(POS_B);
    expect_frames();
}

static void C24_visual_3e(void) {
    enter_visual();
    test_tap_keycode(VIM_3);
    exp_chord_n(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_RGHT, 3);
    test_tap(POS_E);
    expect_frames();
}

static void C25_vline_3w(void) {
    enter_visual_line();
    test_tap_keycode(VIM_3);
    exp_chord_n(MOD_BIT_LSFT, KC_DOWN, 3);
    test_tap(POS_W);
    expect_frames();
    expect_mode(vim_cfg.visual_line_layer);
}

static void C26_vline_3b(void) {
    enter_visual_line();
    test_tap_keycode(VIM_3);
    exp_chord_n(MOD_BIT_LSFT, KC_UP, 3);
    test_tap(POS_B);
    expect_frames();
}

static void C27_vline_3e(void) {
    enter_visual_line();
    test_tap_keycode(VIM_3);
    exp_chord_n(MOD_BIT_LSFT, KC_DOWN, 3);
    test_tap(POS_E);
    expect_frames();
}

static void C28_visual_zero_clears_count(void) {
    enter_visual();
    test_tap_keycode(VIM_3);
    exp_chord(MOD_BIT_LSFT, KC_HOME);
    test_tap(POS_0);
    exp_chord(MOD_BIT_LSFT, KC_DOWN);
    test_tap(POS_J);
    expect_frames();
}

static void C29_visual_esc_clears_count(void) {
    enter_visual();
    test_tap_keycode(VIM_3);
    exp_tap(KC_ESC);
    test_tap(POS_ESC);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
    clear_frames();
    exp_tap(KC_DOWN);
    test_tap(POS_J);
    expect_frames();
}

static void C30_insert_digit_is_text(void) {
    enter_insert();
    exp_tap(KC_3);
    test_tap(POS_3);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void C31_count_3D(void) {
    enter_normal();
    test_tap_keycode(VIM_3);
    exp_mod_press(MOD_BIT_LSFT);
    test_press(POS_LSFT);
    exp_tap(KC_HOME);
    exp_hold_on(MOD_BIT_LSFT);
    exp_tap_held_n(KC_DOWN, 2);
    exp_tap_held(KC_END);
    exp_tap_held(KC_RGHT);
    exp_hold_off();
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap(POS_D);
    exp_mod_release(MOD_BIT_LSFT);
    test_release(POS_LSFT);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void C32_count_3C(void) {
    enter_normal();
    test_tap_keycode(VIM_3);
    exp_mod_press(MOD_BIT_LSFT);
    test_press(POS_LSFT);
    exp_tap(KC_HOME);
    exp_hold_on(MOD_BIT_LSFT);
    exp_tap_held_n(KC_DOWN, 2);
    exp_tap_held(KC_END);
    exp_hold_off();
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap(POS_C);
    exp_mod_release(MOD_BIT_LSFT);
    test_release(POS_LSFT);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void C33_count_3Y(void) {
    enter_normal();
    test_tap_keycode(VIM_3);
    exp_mod_press(MOD_BIT_LSFT);
    test_press(POS_LSFT);
    exp_tap(KC_HOME);
    exp_tap(KC_HOME);
    exp_hold_on(MOD_BIT_LSFT);
    exp_tap_held_n(KC_DOWN, 3);
    exp_hold_off();
    exp_chord(MOD_BIT_LCTRL, KC_C);
    exp_tap(KC_ESC);
    exp_tap(KC_UP);
    test_tap(POS_Y);
    exp_mod_release(MOD_BIT_LSFT);
    test_release(POS_LSFT);
    expect_frames();
}

/* ================================================================== */
/* 组 I：计数插入（3i / 3a，录制与重放，64 键上限）                    */
/* ================================================================== */
static void I01_3i_abc_replay(void) {
    enter_normal();
    test_tap_keycode(VIM_3);
    test_tap_keycode(VIM_I);
    expect_no_frames();
    expect_mode(vim_cfg.base_layer);

    test_tap(POS_A);
    test_tap(POS_B);
    test_tap(POS_C);
    test_tap(POS_ESC);

    exp_tap(KC_A); exp_tap(KC_B); exp_tap(KC_C);
    exp_tap(KC_A); exp_tap(KC_B); exp_tap(KC_C);
    exp_tap(KC_A); exp_tap(KC_B); exp_tap(KC_C);
    exp_tap(KC_LEFT);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void I02_3i_64_keys_replay(void) {
    enter_normal();
    test_tap_keycode(VIM_3);
    test_tap_keycode(VIM_I);
    expect_no_frames();

    for (int i = 0; i < 64; i++) test_tap(POS_A);
    test_tap(POS_ESC);

    for (int i = 0; i < 64 * 3; i++) exp_tap(KC_A);
    exp_tap(KC_LEFT);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void I03_3i_65_keys_single_pass(void) {
    enter_normal();
    test_tap_keycode(VIM_3);
    test_tap_keycode(VIM_I);
    expect_no_frames();

    for (int i = 0; i < 65; i++) test_tap(POS_A);
    test_tap(POS_ESC);

    for (int i = 0; i < 65; i++) exp_tap(KC_A);
    exp_tap(KC_LEFT);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void I04_3i_empty_no_replay(void) {
    enter_normal();
    test_tap_keycode(VIM_3);
    test_tap_keycode(VIM_I);
    test_tap(POS_ESC);
    expect_no_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void I05_3a_replays_text_only(void) {
    enter_normal();
    test_tap_keycode(VIM_3);
    test_tap_keycode(VIM_A);     /* → 后进 Insert */
    expect_mode(vim_cfg.base_layer);

    test_tap(POS_X);
    test_tap(POS_ESC);

    exp_tap(KC_RGHT);
    exp_tap(KC_X);
    exp_tap(KC_X);
    exp_tap(KC_X);
    exp_tap(KC_LEFT);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

/* ================================================================== */
/* 组 S：Esc 四情况 / 宽限期边界 / 各层 Esc                            */
/* ================================================================== */
static void open_grace_window(void) {
    enter_normal();
    exp_tap(KC_ESC);
    test_tap(POS_ESC);           /* Normal 空闲 Esc：真 Esc + 进 Insert + 开窗 */
    expect_frames();
    expect_mode(vim_cfg.base_layer);
    clear_frames();
}

static void S01_esc_insert_short_to_normal(void) {
    enter_insert();
    test_press(POS_ESC);
    test_advance_ms(50);
    test_release(POS_ESC);
    expect_no_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void S02_esc_insert_250ms_to_normal(void) {
    enter_insert();
    test_press(POS_ESC);
    test_advance_ms(250);
    test_release(POS_ESC);
    expect_no_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void S03_esc_normal_idle_real_esc(void) {
    enter_normal();
    exp_tap(KC_ESC);
    test_tap(POS_ESC);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void S04_esc_normal_hold_3s(void) {
    enter_normal();
    test_press(POS_ESC);
    test_advance_ms(3000);
    exp_tap(KC_ESC);
    test_release(POS_ESC);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void S05_grace_1000_short_real_esc(void) {
    open_grace_window();
    test_advance_ms(1000);
    exp_tap(KC_ESC);
    test_tap(POS_ESC);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void S06_grace_2999_short_real_esc(void) {
    open_grace_window();
    test_advance_ms(2999);
    exp_tap(KC_ESC);
    test_tap(POS_ESC);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void S07_grace_3000_expired(void) {
    open_grace_window();
    test_advance_ms(3000);
    test_tap(POS_ESC);
    expect_no_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void S08_grace_3001_expired(void) {
    open_grace_window();
    test_advance_ms(3001);
    test_tap(POS_ESC);
    expect_no_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void S09_grace_press_250ms_to_normal(void) {
    open_grace_window();
    test_advance_ms(1000);
    test_press(POS_ESC);
    test_advance_ms(250);
    test_release(POS_ESC);
    expect_no_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void S10_grace_press_199ms_real_esc(void) {
    open_grace_window();
    test_advance_ms(1000);
    test_press(POS_ESC);
    test_advance_ms(199);
    exp_tap(KC_ESC);
    test_release(POS_ESC);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void S11_grace_press_200ms_to_normal(void) {
    open_grace_window();
    test_advance_ms(1000);
    test_press(POS_ESC);
    test_advance_ms(200);
    test_release(POS_ESC);
    expect_no_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void S12_grace_resets_on_real_esc(void) {
    open_grace_window();
    test_advance_ms(1000);
    exp_tap(KC_ESC);
    test_tap(POS_ESC);           /* 窗口内：真 Esc，重置窗口 */
    expect_frames();
    clear_frames();
    test_advance_ms(2000);       /* 距重置 2000ms，仍在窗口内 */
    exp_tap(KC_ESC);
    test_tap(POS_ESC);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void S13_grace_expired_then_normal_rule(void) {
    open_grace_window();
    test_advance_ms(3001);
    test_tap(POS_ESC);           /* 过期：回 Normal，零帧 */
    expect_no_frames();
    expect_mode(vim_cfg.normal_layer);
    clear_frames();
    exp_tap(KC_ESC);             /* Normal 空闲：真 Esc + 回 Insert */
    test_tap(POS_ESC);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void S14_esc_visual(void) {
    enter_visual();
    exp_tap(KC_ESC);
    test_tap(POS_ESC);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void S15_esc_visual_line(void) {
    enter_visual_line();
    exp_tap(KC_ESC);
    test_tap(POS_ESC);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void S16_esc_visual_shift(void) {
    enter_visual();
    exp_mod_press(MOD_BIT_LSFT);
    test_press(POS_LSFT);
    exp_tap(KC_ESC);
    test_tap(POS_ESC);
    exp_mod_release(MOD_BIT_LSFT);
    test_release(POS_LSFT);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void S17_esc_visual_line_shift(void) {
    enter_visual_line();
    exp_mod_press(MOD_BIT_LSFT);
    test_press(POS_LSFT);
    exp_tap(KC_ESC);
    test_tap(POS_ESC);
    exp_mod_release(MOD_BIT_LSFT);
    test_release(POS_LSFT);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void S18_esc_d_op(void) {
    enter_d_op();
    exp_tap(KC_ESC);
    test_tap(POS_ESC);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void S19_esc_z_op(void) {
    enter_z_op();
    exp_tap(KC_ESC);
    test_tap(POS_ESC);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void S20_esc_indent(void) {
    enter_indent_gt();
    exp_tap(KC_ESC);
    test_tap(POS_ESC);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void S21_esc_g_layer_from_normal(void) {
    enter_normal();
    test_tap(POS_G);
    expect_mode(vim_cfg.g_layer);
    clear_frames();
    exp_tap(KC_ESC);
    test_tap(POS_ESC);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void S22_esc_g_layer_from_visual(void) {
    enter_visual();
    test_tap(POS_G);
    expect_mode(vim_cfg.g_layer);
    clear_frames();
    exp_tap(KC_ESC);
    test_tap(POS_ESC);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void S23_esc_g_layer_from_vline(void) {
    enter_visual_line();
    test_tap(POS_G);
    expect_mode(vim_cfg.g_layer);
    clear_frames();
    exp_tap(KC_ESC);
    test_tap(POS_ESC);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void S24_esc_mouse_from_normal(void) {
    enter_mouse_from_normal();
    exp_tap(KC_ESC);
    test_tap(POS_ESC);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void S25_esc_mouse_from_insert(void) {
    enter_insert();
    test_press(POS_RALT);
    test_advance_ms(100);
    test_release(POS_RALT);
    expect_mode(vim_cfg.mouse_layer);
    clear_frames();
    test_tap(POS_ESC);
    expect_no_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void S26_esc_mouse_from_visual(void) {
    enter_visual();
    test_press(POS_RALT);
    test_advance_ms(100);
    test_release(POS_RALT);
    expect_mode(vim_cfg.mouse_layer);
    clear_frames();
    exp_tap(KC_ESC);
    test_tap(POS_ESC);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void S27_esc_mouse_from_vline(void) {
    enter_visual_line();
    test_press(POS_RALT);
    test_advance_ms(100);
    test_release(POS_RALT);
    expect_mode(vim_cfg.mouse_layer);
    clear_frames();
    exp_tap(KC_ESC);
    test_tap(POS_ESC);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void S28_shift_esc_insert_tilde(void) {
    enter_insert();
    exp_mod_press(MOD_BIT_LSFT);
    test_press(POS_LSFT);
    exp_chord(MOD_BIT_LSFT, KC_GRV);
    test_tap(POS_ESC);
    exp_mod_release(MOD_BIT_LSFT);
    test_release(POS_LSFT);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void S29_rshift_esc_insert_backtick(void) {
    enter_insert();
    test_press(POS_RSFT);
    exp_tap(KC_GRV);
    test_tap(POS_ESC);
    test_release(POS_RSFT);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void S30_shift_esc_uses_press_snapshot(void) {
    enter_insert();
    exp_mod_press(MOD_BIT_LSFT);
    test_press(POS_LSFT);
    test_press(POS_ESC);
    exp_mod_release(MOD_BIT_LSFT);
    test_release(POS_LSFT);
    exp_chord(MOD_BIT_LSFT, KC_GRV);
    test_release(POS_ESC);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void S31_rshift_esc_uses_press_snapshot(void) {
    enter_insert();
    test_press(POS_RSFT);
    test_press(POS_ESC);
    test_release(POS_RSFT);
    exp_tap(KC_GRV);
    test_release(POS_ESC);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void S32_shift_esc_normal_is_normal_rule(void) {
    enter_normal();
    exp_mod_press(MOD_BIT_LSFT);
    test_press(POS_LSFT);
    exp_tap(KC_ESC);
    test_tap(POS_ESC);
    exp_mod_release(MOD_BIT_LSFT);
    test_release(POS_LSFT);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void S33_esc_discarded_if_vim_off_between(void) {
    enter_insert();
    test_press(POS_ESC);
    vim_toggle_key();            /* press 与 release 之间关闭 vim */
    test_release(POS_ESC);
    expect_no_frames();
    expect_mode(vim_cfg.base_layer);
    /* 正向控制：vim 已关闭，普通字母应直达宿主 */
    exp_tap(KC_A);
    test_tap(POS_A);
    expect_frames();
}

static void S34_fn_esc_is_not_vim_esc(void) {
    enter_normal();
    test_press(POS_FN);
    test_tap(POS_ESC);
    expect_no_frames();
    expect_mode(vim_cfg.fn_layer);
    test_release(POS_FN);
    expect_mode(vim_cfg.normal_layer);
}

/* ================================================================== */
/* 组 R：运行时影子（Alt/GUI 透传、鼠标 Shift+J/K、dgg、d$/dG）        */
/* ================================================================== */
static void exp_tap_with_umods(uint16_t kc) {
    exp_push(g_exp_umods, kc);
    exp_push(g_exp_umods, 0);
}

static void R01_alt_passthru_letter(void) {
    enter_normal();
    exp_mod_press(MOD_BIT_LALT);
    test_press(POS_LALT);
    exp_tap_with_umods(KC_A);
    test_tap(POS_A);
    exp_mod_release(MOD_BIT_LALT);
    test_release(POS_LALT);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void R02_gui_passthru_letter(void) {
    enter_normal();
    exp_mod_press(MOD_BIT_LGUI);
    test_press(POS_LGUI);
    exp_tap_with_umods(KC_A);
    test_tap(POS_A);
    exp_mod_release(MOD_BIT_LGUI);
    test_release(POS_LGUI);
    expect_frames();
}

static void R03_alt_h_still_arrow(void) {
    enter_normal();
    exp_mod_press(MOD_BIT_LALT);
    test_press(POS_LALT);
    exp_tap_with_umods(KC_LEFT);
    test_tap(POS_H);
    exp_mod_release(MOD_BIT_LALT);
    test_release(POS_LALT);
    expect_frames();
}

static void R04_gui_h_still_arrow(void) {
    enter_normal();
    exp_mod_press(MOD_BIT_LGUI);
    test_press(POS_LGUI);
    exp_tap_with_umods(KC_LEFT);
    test_tap(POS_H);
    exp_mod_release(MOD_BIT_LGUI);
    test_release(POS_LGUI);
    expect_frames();
}

static void R05_gui_j_still_arrow(void) {
    enter_normal();
    exp_mod_press(MOD_BIT_LGUI);
    test_press(POS_LGUI);
    exp_tap_with_umods(KC_DOWN);
    test_tap(POS_J);
    exp_mod_release(MOD_BIT_LGUI);
    test_release(POS_LGUI);
    expect_frames();
}

static void R06_alt_q_passthru(void) {
    enter_normal();
    exp_mod_press(MOD_BIT_LALT);
    test_press(POS_LALT);
    exp_tap_with_umods(KC_Q);
    test_tap(POS_Q);
    exp_mod_release(MOD_BIT_LALT);
    test_release(POS_LALT);
    expect_frames();
}

static void R07_ctrl_c_passthru(void) {
    enter_normal();
    exp_mod_press(MOD_BIT_LCTRL);
    test_press(POS_LCTL);
    exp_push(MOD_BIT_LCTRL, KC_C);
    test_press(POS_C);
    exp_push(MOD_BIT_LCTRL, 0);
    test_release(POS_C);
    exp_mod_release(MOD_BIT_LCTRL);
    test_release(POS_LCTL);
    expect_frames();
}

static void R08_ctrl_h_passthru(void) {
    enter_normal();
    exp_mod_press(MOD_BIT_LCTRL);
    test_press(POS_LCTL);
    exp_push(MOD_BIT_LCTRL, KC_H);
    test_press(POS_H);
    exp_push(MOD_BIT_LCTRL, 0);
    test_release(POS_H);
    exp_mod_release(MOD_BIT_LCTRL);
    test_release(POS_LCTL);
    expect_frames();
}

static void R09_ctrl_f_pagedown(void) {
    enter_normal();
    exp_mod_press(MOD_BIT_LCTRL);
    test_press(POS_LCTL);
    exp_tap(KC_PGDN);
    test_tap(POS_F);
    exp_mod_release(MOD_BIT_LCTRL);
    test_release(POS_LCTL);
    expect_frames();
}

static void R10_ctrl_b_pageup(void) {
    enter_normal();
    exp_mod_press(MOD_BIT_LCTRL);
    test_press(POS_LCTL);
    exp_tap(KC_PGUP);
    test_tap(POS_B);
    exp_mod_release(MOD_BIT_LCTRL);
    test_release(POS_LCTL);
    expect_frames();
}

static void R11_mouse_shift_swallowed(void) {
    enter_mouse_from_normal();
    test_press(POS_RSFT);
    expect_no_frames();
    expect_mode(vim_cfg.mouse_layer);
    test_release(POS_RSFT);
    expect_no_frames();
    expect_mode(vim_cfg.mouse_layer);
}

static void R12_mouse_shift_j_wheel_down(void) {
    enter_mouse_from_normal();
    test_press(POS_LSFT);
    exp_tap(MS_WHLD);
    test_tap(POS_J);
    test_release(POS_LSFT);
    expect_frames();
    expect_mode(vim_cfg.mouse_layer);
}

static void R13_mouse_shift_k_wheel_up(void) {
    enter_mouse_from_normal();
    test_press(POS_LSFT);
    exp_tap(MS_WHLU);
    test_tap(POS_K);
    test_release(POS_LSFT);
    expect_frames();
    expect_mode(vim_cfg.mouse_layer);
}

static void R14_mouse_j_pointer_down(void) {
    enter_mouse_from_normal();
    exp_tap(MS_DOWN);
    test_tap(POS_J);
    expect_frames();
    expect_mode(vim_cfg.mouse_layer);
}

static void R15_mouse_h_pointer_left(void) {
    enter_mouse_from_normal();
    exp_tap(MS_LEFT);
    test_tap(POS_H);
    expect_frames();
}

static void R16_mouse_space_left_click(void) {
    enter_mouse_from_normal();
    exp_tap(MS_BTN1);
    test_tap(POS_SPC);
    expect_frames();
}

static void R17_mouse_enter_right_click(void) {
    enter_mouse_from_normal();
    exp_tap(MS_BTN2);
    test_tap(POS_ENT);
    expect_frames();
}

static void R18_mouse_ctrl_exits(void) {
    enter_mouse_from_normal();
    exp_mod_press(MOD_BIT_LCTRL);
    test_press(POS_LCTL);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
    exp_mod_release(MOD_BIT_LCTRL);
    test_release(POS_LCTL);
    expect_frames();
}

static void R19_mouse_q_exits_and_swallow(void) {
    enter_mouse_from_normal();
    test_tap(POS_Q);
    expect_no_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void R20_mouse_q_exits_to_insert(void) {
    enter_insert();
    test_press(POS_RALT);
    test_advance_ms(100);
    test_release(POS_RALT);
    expect_mode(vim_cfg.mouse_layer);
    clear_frames();
    exp_tap(KC_Q);
    test_tap(POS_Q);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void R21_alt_p_does_not_paste(void) {
    enter_normal();
    exp_mod_press(MOD_BIT_LALT);
    test_press(POS_LALT);
    exp_tap_with_umods(KC_P);
    test_tap(POS_P);             /* Alt+p 应为 BASE 的 p，不是 VIM_P */
    exp_mod_release(MOD_BIT_LALT);
    test_release(POS_LALT);
    expect_frames();
}

static void R22_d_op_4_without_shift_swallowed(void) {
    enter_d_op();
    test_tap(POS_4);
    expect_no_frames();
    expect_mode(vim_cfg.delete_op_layer);
}

static void R23_vline_shift_6_no_frames(void) {
    enter_visual_line();
    exp_mod_press(MOD_BIT_LSFT);
    test_press(POS_LSFT);
    test_tap(POS_6);
    exp_mod_release(MOD_BIT_LSFT);
    test_release(POS_LSFT);
    expect_frames();
    expect_mode(vim_cfg.visual_line_layer);
}

static void R24_visual_shift_y(void) {
    enter_visual();
    exp_mod_press(MOD_BIT_LSFT);
    test_press(POS_LSFT);
    exp_chord(MOD_BIT_LCTRL, KC_C);
    exp_tap(KC_ESC);
    test_tap(POS_Y);
    exp_mod_release(MOD_BIT_LSFT);
    test_release(POS_LSFT);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void R25_vline_shift_d(void) {
    enter_visual_line();
    exp_mod_press(MOD_BIT_LSFT);
    test_press(POS_LSFT);
    exp_tap(KC_HOME);
    exp_hold_on(MOD_BIT_LSFT);
    exp_tap_held(KC_END);
    exp_tap_held(KC_RGHT);
    exp_hold_off();
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap(POS_D);
    exp_mod_release(MOD_BIT_LSFT);
    test_release(POS_LSFT);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void R26_visual_shift_4(void) {
    enter_visual();
    exp_mod_press(MOD_BIT_LSFT);
    test_press(POS_LSFT);
    exp_chord(MOD_BIT_LSFT, KC_END);
    test_tap(POS_4);
    exp_mod_release(MOD_BIT_LSFT);
    test_release(POS_LSFT);
    expect_frames();
    expect_mode(vim_cfg.visual_layer);
}

static void R27_visual_shift_6(void) {
    enter_visual();
    exp_mod_press(MOD_BIT_LSFT);
    test_press(POS_LSFT);
    exp_chord(MOD_BIT_LSFT, KC_HOME);
    test_tap(POS_6);
    exp_mod_release(MOD_BIT_LSFT);
    test_release(POS_LSFT);
    expect_frames();
    expect_mode(vim_cfg.visual_layer);
}

static void R28_vline_shift_4_no_frames(void) {
    enter_visual_line();
    exp_mod_press(MOD_BIT_LSFT);
    test_press(POS_LSFT);
    test_tap(POS_4);
    exp_mod_release(MOD_BIT_LSFT);
    test_release(POS_LSFT);
    expect_frames();
    expect_mode(vim_cfg.visual_line_layer);
}

static void R29_vline_shift_v_toggles_to_visual(void) {
    enter_visual_line();
    exp_mod_press(MOD_BIT_LSFT);
    test_press(POS_LSFT);
    test_tap(POS_V);
    exp_mod_release(MOD_BIT_LSFT);
    test_release(POS_LSFT);
    expect_frames();
    expect_mode(vim_cfg.visual_layer);
}

/* ================================================================== */
/* 组 RS：右 Shift 懒发送（仅 Insert 补左 Shift）                      */
/* ================================================================== */
static void RS01_rshift_alone_no_frame(void) {
    enter_insert();
    test_press(POS_RSFT);
    expect_no_frames();
    test_release(POS_RSFT);
    expect_no_frames();
    expect_mode(vim_cfg.base_layer);
    /* 正向控制：Insert 普通字母仍应可打 */
    exp_tap(KC_A);
    test_tap(POS_A);
    expect_frames();
}

static void RS02_rshift_a_uppercase(void) {
    enter_insert();
    test_press(POS_RSFT);
    exp_chord(MOD_BIT_LSFT, KC_A);
    test_tap(POS_A);
    test_release(POS_RSFT);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void RS03_rshift_2_f2(void) {
    enter_insert();
    test_press(POS_RSFT);
    exp_tap(KC_F2);
    test_tap(POS_2);
    test_release(POS_RSFT);
    expect_frames();
}

static void RS04_rshift_3_f3(void) {
    enter_insert();
    test_press(POS_RSFT);
    exp_tap(KC_F3);
    test_tap(POS_3);
    test_release(POS_RSFT);
    expect_frames();
}

static void RS05_rshift_4_f4(void) {
    enter_insert();
    test_press(POS_RSFT);
    exp_tap(KC_F4);
    test_tap(POS_4);
    test_release(POS_RSFT);
    expect_frames();
}

static void RS06_rshift_5_f5(void) {
    enter_insert();
    test_press(POS_RSFT);
    exp_tap(KC_F5);
    test_tap(POS_5);
    test_release(POS_RSFT);
    expect_frames();
}

static void RS07_rshift_6_f6(void) {
    enter_insert();
    test_press(POS_RSFT);
    exp_tap(KC_F6);
    test_tap(POS_6);
    test_release(POS_RSFT);
    expect_frames();
}

static void RS08_rshift_7_f7(void) {
    enter_insert();
    test_press(POS_RSFT);
    exp_tap(KC_F7);
    test_tap(POS_7);
    test_release(POS_RSFT);
    expect_frames();
}

static void RS09_rshift_8_f8(void) {
    enter_insert();
    test_press(POS_RSFT);
    exp_tap(KC_F8);
    test_tap(POS_8);
    test_release(POS_RSFT);
    expect_frames();
}

static void RS10_rshift_1_f1(void) {
    enter_insert();
    test_press(POS_RSFT);
    exp_tap(KC_F1);
    test_tap(POS_1);
    test_release(POS_RSFT);
    expect_frames();
}

static void RS11_rshift_9_f9(void) {
    enter_insert();
    test_press(POS_RSFT);
    exp_tap(KC_F9);
    test_tap(POS_9);
    test_release(POS_RSFT);
    expect_frames();
}

static void RS12_rshift_0_f10(void) {
    enter_insert();
    test_press(POS_RSFT);
    exp_tap(KC_F10);
    test_tap(POS_0);
    test_release(POS_RSFT);
    expect_frames();
}

static void RS13_rshift_minus_f11(void) {
    enter_insert();
    test_press(POS_RSFT);
    exp_tap(KC_F11);
    test_tap(POS_MINS);
    test_release(POS_RSFT);
    expect_frames();
}

static void RS14_rshift_equal_f12(void) {
    enter_insert();
    test_press(POS_RSFT);
    exp_tap(KC_F12);
    test_tap(POS_EQL);
    test_release(POS_RSFT);
    expect_frames();
}

static void RS15_rshift_ctrl_c_insert(void) {
    enter_insert();
    test_press(POS_RSFT);              /* 吞，不补 Shift */
    exp_push(MOD_BIT_LCTRL, 0);
    test_press(POS_LCTL);
    exp_push(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_C);
    test_press(POS_C);
    exp_push(MOD_BIT_LCTRL, 0);
    test_release(POS_C);
    exp_push(0, 0);
    test_release(POS_LCTL);
    test_release(POS_RSFT);
    expect_frames();
}

static void RS16_rshift_normal_a_vim(void) {
    enter_normal();
    test_press(POS_RSFT);
    exp_tap(KC_RGHT);
    test_tap(POS_A);
    test_release(POS_RSFT);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void RS17_rshift_normal_h_no_shift(void) {
    enter_normal();
    test_press(POS_RSFT);
    exp_tap(KC_LEFT);
    test_tap(POS_H);
    test_release(POS_RSFT);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void RS18_rshift_visual_h_no_lazy_shift(void) {
    enter_visual();
    test_press(POS_RSFT);
    exp_chord(MOD_BIT_LSFT, KC_LEFT);
    test_tap(POS_H);
    test_release(POS_RSFT);
    expect_frames();
    expect_mode(vim_cfg.visual_layer);
}

static void RS19_rshift_vline_j_no_lazy_shift(void) {
    enter_visual_line();
    test_press(POS_RSFT);
    exp_chord(MOD_BIT_LSFT, KC_DOWN);
    test_tap(POS_J);
    test_release(POS_RSFT);
    expect_frames();
    expect_mode(vim_cfg.visual_line_layer);
}

static void RS20_rshift_vim_off_is_modifier(void) {
    boot();
    exp_mod_press(MOD_BIT_RSFT);
    test_press(POS_RSFT);
    exp_push(MOD_BIT_RSFT, KC_A);
    test_press(POS_A);
    exp_push(MOD_BIT_RSFT, 0);
    test_release(POS_A);
    exp_mod_release(MOD_BIT_RSFT);
    test_release(POS_RSFT);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void RS21_rshift_esc_insert_backtick(void) {
    enter_insert();
    test_press(POS_RSFT);
    exp_tap(KC_GRV);
    test_tap(POS_ESC);
    test_release(POS_RSFT);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void RS22_rshift_esc_normal_real_esc(void) {
    enter_normal();
    test_press(POS_RSFT);
    exp_tap(KC_ESC);
    test_tap(POS_ESC);
    test_release(POS_RSFT);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

/* ================================================================== */
/* 组 B：边界                                                         */
/* ================================================================== */
static void B01_empty_document_dd_fixed(void) {
    enter_normal();
    exp_tap(KC_HOME);
    exp_tap(KC_HOME);
    exp_hold_on(MOD_BIT_LSFT);
    exp_tap_held(KC_END);
    exp_tap_held(KC_RGHT);
    exp_hold_off();
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap_keycode(VIM_OP_DD);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void B02_empty_document_V_d(void) {
    enter_normal();
    exp_mod_press(MOD_BIT_LSFT);
    test_press(POS_LSFT);
    exp_tap(KC_HOME);
    exp_chord(MOD_BIT_LSFT, KC_END);
    test_tap(POS_V);
    exp_mod_release(MOD_BIT_LSFT);
    test_release(POS_LSFT);
    exp_chord(MOD_BIT_LSFT, KC_RGHT);
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap(POS_D);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void B03_empty_document_gg(void) {
    enter_normal();
    exp_chord(MOD_BIT_LCTRL, KC_HOME);
    test_tap(POS_G);
    test_tap(POS_G);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void B04_empty_document_G(void) {
    enter_normal();
    exp_mod_press(MOD_BIT_LSFT);
    test_press(POS_LSFT);
    exp_chord(MOD_BIT_LCTRL, KC_END);
    test_tap(POS_G);
    exp_mod_release(MOD_BIT_LSFT);
    test_release(POS_LSFT);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void B05_last_line_no_newline_dd_fixed(void) {
    /* 键盘读不到屏幕：末行无换行也发同一固定序列（已知偏差） */
    enter_normal();
    exp_tap(KC_HOME);
    exp_tap(KC_HOME);
    exp_hold_on(MOD_BIT_LSFT);
    exp_tap_held(KC_END);
    exp_tap_held(KC_RGHT);
    exp_hold_off();
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap(POS_D);             /* d：进 D_OP */
    test_tap(POS_D);             /* d：执行 dd */
    expect_frames();
}

static void B06_consume_stack_full(void) {
    enter_normal();
    const int swallowed[8] = {POS_Q, POS_Z, POS_T, POS_R, POS_F, POS_N, POS_M, POS_SCLN};
    for (int i = 0; i < 8; i++) test_press(swallowed[i]);
    expect_no_frames();
    expect_mode(vim_cfg.normal_layer);

    /* 栈满时第 9 个按下不能挤掉已有 8 项：x 仍执行一次删除 */
    exp_tap(KC_DEL);
    test_tap(POS_X);
    expect_frames();
    clear_frames();

    /* 前 8 个的松开必须仍被吞掉（若第 9 个把它们挤掉，这里会出帧） */
    for (int i = 0; i < 8; i++) test_release(swallowed[i]);
    expect_no_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void B07_swallowed_release_not_sent(void) {
    enter_normal();
    test_press(POS_Q);
    test_release(POS_Q);
    expect_no_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void B08_swallowed_release_after_mode_change(void) {
    enter_normal();
    test_press(POS_Q);
    exp_tap(KC_ESC);
    test_tap(POS_ESC);           /* Normal 空闲：回 Insert */
    test_release(POS_Q);
    expect_frames();
    expect_mode(vim_cfg.base_layer);
}

static void B09_swallowed_releases_any_order(void) {
    enter_normal();
    test_press(POS_Q);
    test_press(POS_Z);
    test_press(POS_T);
    test_press(POS_R);
    test_release(POS_T);         /* 乱序松开 */
    test_release(POS_Q);
    test_release(POS_R);
    test_release(POS_Z);
    expect_no_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void B10_no_blocking_wait(void) {
    enter_normal();
    test_tap_keycode(VIM_9);
    exp_op_dd(9);
    test_tap_keycode(VIM_OP_DD);
    expect_frames();
    expect_wait_zero();
}

static void B11_zero_frame_digit(void) {
    enter_normal();
    test_tap_keycode(VIM_3);
    expect_no_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void B12_shift_semicolon_swallowed(void) {
    enter_normal();
    exp_mod_press(MOD_BIT_LSFT);
    test_press(POS_LSFT);
    test_tap(POS_SCLN);
    exp_mod_release(MOD_BIT_LSFT);
    test_release(POS_LSFT);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void B13_gJ_layer_only(void) {
    enter_normal();
    test_tap(POS_G);
    expect_mode(vim_cfg.g_layer);
    test_press(POS_LSFT);
    /* 行为不作保证（§3.4.4）：只验证层序列 */
    test_tap(POS_J);
    expect_mode(vim_cfg.normal_layer);
    test_release(POS_LSFT);
}

static void B14_shift_rbracket_swallowed(void) {
    enter_normal();
    exp_mod_press(MOD_BIT_LSFT);
    test_press(POS_LSFT);
    test_tap(POS_RBRC);
    exp_mod_release(MOD_BIT_LSFT);
    test_release(POS_LSFT);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void B15_g_fallback_swallow(void) {
    enter_normal();
    test_tap(POS_G);
    test_tap(POS_Q);
    expect_no_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void B16_g_fallback_reexecute(void) {
    enter_normal();
    test_tap(POS_G);
    exp_tap(KC_LEFT);
    test_tap(POS_H);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void B17_z_nontarget_f5_passthrough(void) {
    enter_z_op();
    exp_tap(KC_F5);
    test_tap(POS_F5);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void B18_x_does_not_set_line_yank(void) {
    enter_normal();
    test_tap_keycode(VIM_X);
    for (int i = 0; i < host_frame_count(); i++) {
        const frame_t *f = host_frame(i);
        for (int k = 0; k < 6; k++)
            if (f->keys[k] == KC_C && (f->mods & MOD_BIT_LCTRL))
                failf("x 不应写寄存器（不发 Ctrl+C）");
    }
    clear_frames();
    exp_tap(KC_RGHT);
    exp_chord(MOD_BIT_LCTRL, KC_V);
    test_tap_keycode(VIM_P);
    expect_frames();
}

static void B19_s_sets_char_yank_kind(void) {
    enter_normal();
    test_tap_keycode(VIM_OP_YY);     /* 先置行级 */
    clear_frames();
    test_tap_keycode(VIM_S);         /* 字符级修改，进 Insert */
    clear_frames();
    exp_tap(KC_RGHT);
    exp_chord(MOD_BIT_LCTRL, KC_V);
    test_tap_keycode(VIM_P);
    expect_frames();
}



/* ================================================================== */
/* 组 E（续）：可视专用键码、非法键、Fn 优先级、操作符补充             */
/* ================================================================== */
static void E41_vim_vis_h(void) {
    enter_normal(); layer_move(vim_cfg.visual_layer);
    exp_chord(MOD_BIT_LSFT, KC_LEFT);
    test_tap_keycode(VIM_VIS_H);
    expect_frames(); expect_mode(vim_cfg.visual_layer);
}

static void E42_vim_vis_j(void) {
    enter_normal(); layer_move(vim_cfg.visual_layer);
    exp_chord(MOD_BIT_LSFT, KC_DOWN);
    test_tap_keycode(VIM_VIS_J);
    expect_frames();
}

static void E43_vim_vis_k(void) {
    enter_normal(); layer_move(vim_cfg.visual_layer);
    exp_chord(MOD_BIT_LSFT, KC_UP);
    test_tap_keycode(VIM_VIS_K);
    expect_frames();
}

static void E44_vim_vis_l(void) {
    enter_normal(); layer_move(vim_cfg.visual_layer);
    exp_chord(MOD_BIT_LSFT, KC_RGHT);
    test_tap_keycode(VIM_VIS_L);
    expect_frames();
}

static void E45_vim_vis_w(void) {
    enter_normal(); layer_move(vim_cfg.visual_layer);
    exp_chord(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_RGHT);
    test_tap_keycode(VIM_VIS_W);
    expect_frames();
}

static void E46_vim_vis_b(void) {
    enter_normal(); layer_move(vim_cfg.visual_layer);
    exp_chord(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_LEFT);
    test_tap_keycode(VIM_VIS_B);
    expect_frames();
}

static void E47_vim_vis_e(void) {
    enter_normal(); layer_move(vim_cfg.visual_layer);
    exp_chord(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_RGHT);
    test_tap_keycode(VIM_VIS_E);
    expect_frames();
}

static void E48_vim_vis_0(void) {
    enter_normal(); layer_move(vim_cfg.visual_layer);
    exp_chord(MOD_BIT_LSFT, KC_HOME);
    test_tap_keycode(VIM_VIS_0);
    expect_frames();
}

static void E49_vim_vis_caret(void) {
    enter_normal(); layer_move(vim_cfg.visual_layer);
    exp_chord(MOD_BIT_LSFT, KC_HOME);
    test_tap_keycode(VIM_VIS_CARET);
    expect_frames();
}

static void E50_vim_vis_dol(void) {
    enter_normal(); layer_move(vim_cfg.visual_layer);
    exp_chord(MOD_BIT_LSFT, KC_END);
    test_tap_keycode(VIM_VIS_DOL);
    expect_frames();
    expect_mode(vim_cfg.visual_layer);
}

static void E51_vim_vis_g(void) {
    enter_normal(); layer_move(vim_cfg.visual_layer);
    exp_chord(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_END);
    test_tap_keycode(VIM_VIS_G);
    expect_frames();
}

static void E52_vim_vis_gg(void) {
    enter_normal(); layer_move(vim_cfg.visual_layer);
    exp_chord(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_HOME);
    test_tap_keycode(VIM_VIS_GG);
    expect_frames();
}

static void E53_vim_vis_d(void) {
    enter_normal(); layer_move(vim_cfg.visual_layer);
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap_keycode(VIM_VIS_D);
    expect_frames(); expect_mode(vim_cfg.normal_layer);
}

static void E54_vim_vis_x(void) {
    enter_normal(); layer_move(vim_cfg.visual_layer);
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap_keycode(VIM_VIS_X);
    expect_frames(); expect_mode(vim_cfg.normal_layer);
}

static void E55_vim_vis_y(void) {
    enter_normal(); layer_move(vim_cfg.visual_layer);
    exp_chord(MOD_BIT_LCTRL, KC_C);
    exp_tap(KC_ESC);
    test_tap_keycode(VIM_VIS_Y);
    expect_frames(); expect_mode(vim_cfg.normal_layer);
}

static void E56_vim_vis_c(void) {
    enter_normal(); layer_move(vim_cfg.visual_layer);
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap_keycode(VIM_VIS_C);
    expect_frames(); expect_mode(vim_cfg.base_layer);
}

static void E57_vim_vis_s(void) {
    enter_normal(); layer_move(vim_cfg.visual_layer);
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap_keycode(VIM_VIS_S);
    expect_frames(); expect_mode(vim_cfg.base_layer);
}

static void E58_vim_vis_p(void) {
    enter_normal(); layer_move(vim_cfg.visual_layer);
    exp_chord(MOD_BIT_LCTRL, KC_V);
    exp_tap(KC_ESC);
    test_tap_keycode(VIM_VIS_P);
    expect_frames(); expect_mode(vim_cfg.normal_layer);
}

static void E59_visual_tab_illegal(void) {
    enter_visual();
    test_tap(POS_TAB);
    expect_no_frames(); expect_mode(vim_cfg.visual_layer);
}

static void E60_vline_enter_illegal(void) {
    enter_visual_line();
    test_tap(POS_ENT);
    expect_no_frames(); expect_mode(vim_cfg.visual_line_layer);
}

static void E61_vline_space_illegal(void) {
    enter_visual_line();
    test_tap(POS_SPC);
    expect_no_frames(); expect_mode(vim_cfg.visual_line_layer);
}

static void E62_fn_alt_no_vim(void) {
    enter_normal();
    test_press(POS_FN);
    test_press(POS_LALT);
    expect_no_frames(); expect_mode(vim_cfg.fn_layer);
    test_release(POS_LALT);
    test_release(POS_FN);
    expect_mode(vim_cfg.normal_layer);
}

static void E63_fn_gui_no_vim(void) {
    enter_normal();
    test_press(POS_FN);
    test_press(POS_LGUI);
    expect_no_frames(); expect_mode(vim_cfg.fn_layer);
    test_release(POS_LGUI);
    test_release(POS_FN);
    expect_mode(vim_cfg.normal_layer);
}

static void E64_fn_t_wired_mode(void) {
    enter_normal();
    test_press(POS_FN);
    test_tap(POS_T);              /* Fn+T 由键盘固件处理，宿主零帧 */
    expect_no_frames(); expect_mode(vim_cfg.fn_layer);
    test_release(POS_FN);
}

static void E65_fn_has_no_mouse_keys(void) {
    enter_normal();
    test_press(POS_FN);
    test_tap(POS_H);
    test_tap(POS_J);
    test_tap(POS_K);
    test_tap(POS_L);
    expect_no_frames(); expect_mode(vim_cfg.fn_layer);
    test_release(POS_FN);
}

static void E66_fn_shift_esc_no_vim(void) {
    enter_normal();
    test_press(POS_FN);
    test_press(POS_LSFT);
    test_tap(POS_ESC);
    test_release(POS_LSFT);
    expect_no_frames(); expect_mode(vim_cfg.fn_layer);
    test_release(POS_FN);
}

static void E67_c_op_digit_swallowed(void) {
    enter_c_op();
    test_tap(POS_3);
    expect_no_frames(); expect_mode(vim_cfg.change_op_layer);
}

static void E68_y_op_digit_swallowed(void) {
    enter_y_op();
    test_tap(POS_3);
    expect_no_frames(); expect_mode(vim_cfg.yank_op_layer);
}

static void E69_d_op_3_then_0_is_d0(void) {
    enter_d_op();
    test_tap(POS_3);
    exp_chord(MOD_BIT_LSFT, KC_HOME);
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap(POS_0);
    expect_frames(); expect_mode(vim_cfg.normal_layer);
}

static void E70_d_op_shift_6_swallowed(void) {
    enter_d_op();
    test_press(POS_LSFT);
    test_tap(POS_6);
    test_release(POS_LSFT);
    expect_no_frames(); expect_mode(vim_cfg.delete_op_layer);
}

static void E71_c_op_shift_4_cdol(void) {
    enter_c_op();
    test_press(POS_LSFT);
    exp_chord(MOD_BIT_LSFT, KC_END);
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap(POS_4);
    test_release(POS_LSFT);
    expect_frames(); expect_mode(vim_cfg.base_layer);
}

static void E72_c_op_shift_g_cG(void) {
    enter_c_op();
    test_press(POS_LSFT);
    exp_chord(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_END);
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap(POS_G);
    test_release(POS_LSFT);
    expect_frames(); expect_mode(vim_cfg.base_layer);
}

static void E73_y_op_shift_4_ydol(void) {
    enter_y_op();
    test_press(POS_LSFT);
    exp_chord(MOD_BIT_LSFT, KC_END);
    exp_chord(MOD_BIT_LCTRL, KC_C);
    exp_tap(KC_ESC);
    test_tap(POS_4);
    test_release(POS_LSFT);
    expect_frames(); expect_mode(vim_cfg.normal_layer);
}

static void E74_y_op_shift_g_yG(void) {
    enter_y_op();
    test_press(POS_LSFT);
    exp_chord(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_END);
    exp_chord(MOD_BIT_LCTRL, KC_C);
    exp_tap(KC_ESC);
    test_tap(POS_G);
    test_release(POS_LSFT);
    expect_frames(); expect_mode(vim_cfg.normal_layer);
}

static void E75_y_op_g_then_j_falls_back(void) {
    enter_y_op();
    test_tap(POS_G);
    exp_tap(KC_DOWN);
    test_tap(POS_J);
    expect_frames(); expect_mode(vim_cfg.normal_layer);
}

static void E76_d_op_g_then_d_reenters(void) {
    enter_d_op();
    test_tap(POS_G);             /* 第一次 g：等待 */
    test_tap(POS_D);             /* g 后非 g：回 NORMAL 重识别 d → 再进 D_OP */
    expect_no_frames(); expect_mode(vim_cfg.delete_op_layer);
    exp_op_dd(1);
    test_tap(POS_D);
    expect_frames(); expect_mode(vim_cfg.normal_layer);
}

static void E77_d_op_count3_shift_g_dG_once(void) {
    enter_normal();
    test_tap_keycode(VIM_3);
    test_tap(POS_D);
    test_press(POS_LSFT);
    exp_chord(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_END);
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap(POS_G);
    test_release(POS_LSFT);
    expect_frames(); expect_mode(vim_cfg.normal_layer);
}

static void E78_d_op_count3_gg_once(void) {
    enter_normal();
    test_tap_keycode(VIM_3);
    test_tap(POS_D);
    test_tap(POS_G);
    exp_chord(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_HOME);
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap(POS_G);
    expect_frames(); expect_mode(vim_cfg.normal_layer);
}

static void E79_shift_layer_enter_tab_bspc_spc_arrows_swallowed(void) {
    enter_normal();
    exp_mod_press(MOD_BIT_LSFT);
    test_press(POS_LSFT);
    test_tap(POS_ENT);
    test_tap(POS_TAB);
    test_tap(POS_BSPC);
    test_tap(POS_SPC);
    test_tap(POS_LEFT);
    test_tap(POS_RGHT);
    test_tap(POS_UP);
    test_tap(POS_DOWN);
    exp_mod_release(MOD_BIT_LSFT);
    test_release(POS_LSFT);
    expect_frames(); expect_mode(vim_cfg.normal_layer);
}

static void E80_visual_y_then_p_linewise(void) {
    enter_normal();
    layer_move(vim_cfg.visual_line_layer);
    test_tap_keycode(VIM_VIS_Y);       /* 行选 y：先补 Shift+→ 纳入换行，再 Ctrl+C + Esc */
    exp_chord(MOD_BIT_LSFT, KC_RGHT);
    exp_chord(MOD_BIT_LCTRL, KC_C);
    exp_tap(KC_ESC);
    expect_frames(); expect_mode(vim_cfg.normal_layer);
    clear_frames();
    exp_tap(KC_END);
    exp_tap(KC_RGHT);
    exp_chord(MOD_BIT_LSFT, KC_ENT);
    exp_chord(MOD_BIT_LCTRL, KC_V);
    test_tap_keycode(VIM_P);
    expect_frames(); expect_mode(vim_cfg.normal_layer);
}

static void E81_visual_x_does_not_copy(void) {
    enter_normal(); layer_move(vim_cfg.visual_layer);
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap_keycode(VIM_VIS_X);
    expect_frames();
    /* 帧里不得出现 Ctrl+C */
    for (int i = 0; i < host_frame_count(); i++) {
        const frame_t *f = host_frame(i);
        for (int k = 0; k < 6; k++)
            if (f->keys[k] == KC_C && (f->mods & MOD_BIT_LCTRL))
                failf("可视 x 不应发 Ctrl+C");
    }
}



/* ================================================================== */
/* 组 Fn：Fn+1..0/-/= 的 F 区（X-0001..X-0007 的完整覆盖）            */
/* ================================================================== */
static void Fn01_fn_1_f1(void) {
    enter_normal(); test_press(POS_FN); exp_tap(KC_F1); test_tap(POS_1);
    test_release(POS_FN); expect_frames(); expect_mode(vim_cfg.normal_layer);
}
static void Fn02_fn_2_f2(void) {
    enter_normal(); test_press(POS_FN); exp_tap(KC_F2); test_tap(POS_2);
    test_release(POS_FN); expect_frames();
}
static void Fn03_fn_3_f3(void) {
    enter_normal(); test_press(POS_FN); exp_tap(KC_F3); test_tap(POS_3);
    test_release(POS_FN); expect_frames();
}
static void Fn04_fn_4_f4(void) {
    enter_normal(); test_press(POS_FN); exp_tap(KC_F4); test_tap(POS_4);
    test_release(POS_FN); expect_frames();
}
static void Fn05_fn_5_f5(void) {
    enter_normal(); test_press(POS_FN); exp_tap(KC_F5); test_tap(POS_5);
    test_release(POS_FN); expect_frames();
}
static void Fn06_fn_6_f6(void) {
    enter_normal(); test_press(POS_FN); exp_tap(KC_F6); test_tap(POS_6);
    test_release(POS_FN); expect_frames();
}
static void Fn07_fn_7_f7(void) {
    enter_normal(); test_press(POS_FN); exp_tap(KC_F7); test_tap(POS_7);
    test_release(POS_FN); expect_frames();
}
static void Fn08_fn_8_f8(void) {
    enter_normal(); test_press(POS_FN); exp_tap(KC_F8); test_tap(POS_8);
    test_release(POS_FN); expect_frames();
}
static void Fn09_fn_9_f9(void) {
    enter_normal(); test_press(POS_FN); exp_tap(KC_F9); test_tap(POS_9);
    test_release(POS_FN); expect_frames();
}
static void Fn10_fn_0_f10(void) {
    enter_normal(); test_press(POS_FN); exp_tap(KC_F10); test_tap(POS_0);
    test_release(POS_FN); expect_frames();
}
static void Fn11_fn_minus_f11(void) {
    enter_normal(); test_press(POS_FN); exp_tap(KC_F11); test_tap(POS_MINS);
    test_release(POS_FN); expect_frames();
}
static void Fn12_fn_equal_f12(void) {
    enter_normal(); test_press(POS_FN); exp_tap(KC_F12); test_tap(POS_EQL);
    test_release(POS_FN); expect_frames();
}

/* ================================================================== */
/* 补：数字 1-9 全部零帧、6dd、空插入 D26                              */
/* ================================================================== */
static void B20_all_digits_zero_frames(void) {
    enter_normal();
    const int digits[9] = {POS_1, POS_2, POS_3, POS_4, POS_5, POS_6, POS_7, POS_8, POS_9};
    for (int i = 0; i < 9; i++) {
        test_tap(digits[i]);
        expect_no_frames();
        expect_mode(vim_cfg.normal_layer);
    }
}

static void O58_op_6dd_shift_down_5(void) {
    enter_normal();
    test_tap_keycode(VIM_6);
    exp_tap(KC_HOME);
    exp_tap(KC_HOME);
    exp_hold_on(MOD_BIT_LSFT);
    exp_tap_held_n(KC_DOWN, 5);
    exp_tap_held(KC_END);
    exp_tap_held(KC_RGHT);
    exp_hold_off();
    exp_chord(MOD_BIT_LCTRL, KC_X);
    test_tap_keycode(VIM_OP_DD);
    expect_frames();
}

static void I06_empty_a_insert_adds_left(void) {
    enter_normal();
    test_tap_keycode(VIM_A);      /* → */
    test_tap(POS_ESC);            /* a<Esc> 空插入：补 1 个 Left */
    exp_tap(KC_RGHT);
    exp_tap(KC_LEFT);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

static void I07_empty_o_insert_no_left(void) {
    enter_normal();
    test_tap_keycode(VIM_O);      /* End, Shift+Enter */
    test_tap(POS_ESC);            /* o<Esc> 空插入：不补 Left */
    exp_tap(KC_END);
    exp_chord(MOD_BIT_LSFT, KC_ENT);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}


/* ================================================================== */
/* 组 X：README 行为缺口（352 条用例未覆盖的 8 类）                   */
/* ================================================================== */

/* X01 README §4.5：NORMAL 的 h/j/k/l 映射成原生方向键，目的就是「按住连续移动」。
 * 要求：按下只发一次按下帧并保持按住（宿主据此连发），松开才发抬起帧；
 * 固件不得把长按合并成一次 tap。 */
static void X01_normal_hold_h_native_repeat(void) {
    enter_normal();
    test_press(POS_H);
    if (host_frame_count() != 1)
        failf("按住 h：按下后应恰有 1 帧（保持按下供宿主连发），实际 %d 帧",
              host_frame_count());
    if (!host_key_held(KC_LEFT))
        failf("按住 h：LEFT 未保持按下（长按被合成 tap，宿主无法连发）");
    test_advance_ms(500);              /* 连发由宿主完成；固件不得自己补帧 */
    if (host_frame_count() != 1)
        failf("按住 h 500ms：固件不得合成重复帧，实际 %d 帧", host_frame_count());
    if (!host_key_held(KC_LEFT))
        failf("按住 h 500ms：LEFT 应仍保持按下");
    exp_push(0, KC_LEFT);
    exp_push(0, 0);
    test_release(POS_H);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

/* X02 README §3.4.2：NORMAL 的 - = 上一行行首（Up 后接 Home，两个 tap）。 */
static void X02_normal_minus_up_home(void) {
    enter_normal();
    exp_tap(KC_UP);
    exp_tap(KC_HOME);
    test_tap(POS_MINS);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

/* X03 README §3.4.2：NORMAL 的 / = 调用宿主查找（一个 Ctrl+F 和弦）。 */
static void X03_normal_slash_ctrl_f(void) {
    enter_normal();
    exp_chord(MOD_BIT_LCTRL, KC_F);
    test_tap(POS_SLSH);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

/* X04 README §2.1 第 4 类：NORMAL 的非 vim 功能键原样透传
 * （Home/End/PgUp/PgDn/Del 不属于 vim 命令，不得吞掉）。 */
static void X04_normal_nav_keys_passthrough(void) {
    enter_normal();
    exp_tap(KC_HOME);
    exp_tap(KC_END);
    exp_tap(KC_PGUP);
    exp_tap(KC_PGDN);
    exp_tap(KC_DEL);
    test_tap(POS_HOME);
    test_tap(POS_END);
    test_tap(POS_PGUP);
    test_tap(POS_PGDN);
    test_tap(POS_DEL);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

/* X05 README §2.1/§3.4.2：NORMAL 下按住 Alt 时普通键一律发 BASE 值；
 * c 是 C_OP 触发键，但 Alt+c 必须仍是 Alt+c（不得进 C_OP）。
 * h/j/k/l 的方向键例外不适用于 c。 */
static void X05_normal_alt_c_passthrough(void) {
    enter_normal();
    exp_mod_press(MOD_BIT_LALT);
    test_press(POS_LALT);
    exp_tap_with_umods(KC_C);
    test_tap(POS_C);
    exp_mod_release(MOD_BIT_LALT);
    test_release(POS_LALT);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
    expect_layer_inactive(vim_cfg.change_op_layer);
}

/* X06 README §2.1/§3.4.2：Alt+Space 必须发 Alt+Space；
 * 不得因为 NORMAL 层把 Space 映射成 → 而发成 Alt+→。 */
static void X06_normal_alt_space_passthrough(void) {
    enter_normal();
    exp_mod_press(MOD_BIT_LALT);
    test_press(POS_LALT);
    exp_tap_with_umods(KC_SPC);
    test_tap(POS_SPC);
    exp_mod_release(MOD_BIT_LALT);
    test_release(POS_LALT);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

/* X07 README §2.2 + 裁决层 R-0550（D-01 明确保留）：NORMAL_SHIFT 只吞白名单内
 * 之外的字母/数字/符号；F 区属于「非 vim 键」，按住 Shift 后仍原样透传为 Shift+F1..F12。
 * （README §2.2 第 5 条只写「其他字母」；TESTING-v3 D-01 的「不误伤」明确保留
 *   R-0550/R-0551 的 Shift+F5/媒体键透传。） */
static void X07_normal_shift_fkeys_passthrough(void) {
    enter_normal();
    exp_mod_press(MOD_BIT_LSFT);
    test_press(POS_LSFT);
    for (int p = POS_F1; p <= POS_F12; p++) {
        exp_tap_with_umods((uint16_t)(KC_F1 + (p - POS_F1)));
        test_tap(p);
    }
    exp_mod_release(MOD_BIT_LSFT);
    test_release(POS_LSFT);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}

/* X08 README §2.2：NORMAL_SHIFT 的 Shift+= → VIM_DOWN_HOME
 * （Down 后接 Home，两个 tap），且命令帧必须清掉物理 Shift。 */
static void X08_normal_shift_equal_down_home(void) {
    enter_normal();
    exp_mod_press(MOD_BIT_LSFT);
    test_press(POS_LSFT);
    exp_tap(KC_DOWN);
    exp_tap(KC_HOME);
    test_tap(POS_EQL);
    exp_mod_release(MOD_BIT_LSFT);
    test_release(POS_LSFT);
    expect_frames();
    expect_mode(vim_cfg.normal_layer);
}


/* ================================================================== */
/* 用例表                                                             */
/* ================================================================== */
typedef struct {
    const char *name;
    void (*fn)(void);
} test_case_t;

#define T(fn) { #fn, fn }

static test_case_t g_tests[] = {
    /* 夹具自检 */
    T(harness_tap_two_frames),
    T(harness_chord_one_report),
    T(harness_no_duplicate_frames),
    T(harness_timer_advance),
    T(harness_layer_move),
    T(harness_reset_clears_trace),

    /* 开机 / 开关 / Caps / 触发 */
    T(L01_boot_base_typing),
    T(L02_boot_vim_off_esc_passthrough),
    T(L03_vim_toggle_on),
    T(L04_vim_toggle_off_restores_keyboard),
    T(L05_caps_vim_off_sends_capslock),
    T(L06_caps_vim_on_is_left_ctrl),
    T(L07_caps_c_is_ctrl_c),
    T(L08_trigger_normal_from_insert),
    T(L09_trigger_visual_preselect),
    T(L10_trigger_visual_line),
    T(L11_trigger_mouse_short_ralt),
    T(L12_ralt_200ms_is_plain_ralt),
    T(L13_trigger_d_op),
    T(L14_trigger_c_op),
    T(L15_trigger_y_op),
    T(L16_trigger_z_op),
    T(L17_trigger_indent_gt),
    T(L18_trigger_indent_lt),
    T(L19_to_clears_previous_mode),
    T(L20_fn_priority_over_vim),
    T(L21_fn_release_restores_vim),

    /* 层内容 */
    T(L22_layer_base_typing),
    T(L23_layer_base_shift_and_fn),
    T(L24_layer_normal_arrows),
    T(L25_layer_normal_zero_home),
    T(L26_layer_normal_single_commands),
    T(L27_layer_normal_x_and_counts),
    T(L28_layer_normal_layer_switches),
    T(L29_layer_normal_swallows_others),
    T(L30_layer_normal_enter_tab_passthrough),
    T(L31_layer_shift_upper_commands),
    T(L32_layer_shift_symbols),
    T(L33_layer_shift_layer_switches),
    T(L34_layer_shift_esc_is_transparent),
    T(L35_layer_shift_swallows_symbols),
    T(L36_layer_ctrl_special),
    T(L37_layer_ctrl_passthrough_base_values),
    T(L38_layer_visual_moves),
    T(L39_layer_visual_actions),
    T(L40_layer_visual_shift_cells),
    T(L41_layer_visual_line_swallows_h_l_zero),
    T(L42_layer_visual_line_moves_and_actions),
    T(L43_layer_g_content),
    T(L44_layer_mouse_keys),
    T(L45_layer_fn_fkeys),
    T(L46_layer_fn_media),
    T(L47_layer_fn_wireless_and_misc),
    T(L48_layer_fn_swallows_undefined),
    T(L49_layer_caps_hold_base_values),
    T(L50_layer_d_op_targets),
    T(L51_layer_d_op_digits_and_nontargets),
    T(L52_layer_c_op_targets),
    T(L53_layer_y_op_targets),
    T(L54_layer_indent_targets),
    T(L55_layer_indent_digits_and_nontargets),
    T(L56_layer_z_op_content),

    /* Fn 区 / 补充分支 */
    T(Fn01_fn_1_f1),
    T(Fn02_fn_2_f2),
    T(Fn03_fn_3_f3),
    T(Fn04_fn_4_f4),
    T(Fn05_fn_5_f5),
    T(Fn06_fn_6_f6),
    T(Fn07_fn_7_f7),
    T(Fn08_fn_8_f8),
    T(Fn09_fn_9_f9),
    T(Fn10_fn_0_f10),
    T(Fn11_fn_minus_f11),
    T(Fn12_fn_equal_f12),
    T(B20_all_digits_zero_frames),
    T(O58_op_6dd_shift_down_5),
    T(I06_empty_a_insert_adds_left),
    T(I07_empty_o_insert_no_left),

    /* 可视键码 / 非法键 / Fn / 操作符补充 */
    T(E41_vim_vis_h),
    T(E42_vim_vis_j),
    T(E43_vim_vis_k),
    T(E44_vim_vis_l),
    T(E45_vim_vis_w),
    T(E46_vim_vis_b),
    T(E47_vim_vis_e),
    T(E48_vim_vis_0),
    T(E49_vim_vis_caret),
    T(E50_vim_vis_dol),
    T(E51_vim_vis_g),
    T(E52_vim_vis_gg),
    T(E53_vim_vis_d),
    T(E54_vim_vis_x),
    T(E55_vim_vis_y),
    T(E56_vim_vis_c),
    T(E57_vim_vis_s),
    T(E58_vim_vis_p),
    T(E59_visual_tab_illegal),
    T(E60_vline_enter_illegal),
    T(E61_vline_space_illegal),
    T(E62_fn_alt_no_vim),
    T(E63_fn_gui_no_vim),
    T(E64_fn_t_wired_mode),
    T(E65_fn_has_no_mouse_keys),
    T(E66_fn_shift_esc_no_vim),
    T(E67_c_op_digit_swallowed),
    T(E68_y_op_digit_swallowed),
    T(E69_d_op_3_then_0_is_d0),
    T(E70_d_op_shift_6_swallowed),
    T(E71_c_op_shift_4_cdol),
    T(E72_c_op_shift_g_cG),
    T(E73_y_op_shift_4_ydol),
    T(E74_y_op_shift_g_yG),
    T(E75_y_op_g_then_j_falls_back),
    T(E76_d_op_g_then_d_reenters),
    T(E77_d_op_count3_shift_g_dG_once),
    T(E78_d_op_count3_gg_once),
    T(E79_shift_layer_enter_tab_bspc_spc_arrows_swallowed),
    T(E80_visual_y_then_p_linewise),
    T(E81_visual_x_does_not_copy),

    /* 计数 / 插入重放 / Esc / 影子 / 右 Shift / 边界 */
    T(C01_count_3j),
    T(C02_count_9j),
    T(C03_count_3l),
    T(C04_count_3x),
    T(C05_count_3X_shift_x),
    T(C06_count_3u),
    T(C07_count_3w),
    T(C08_count_3b),
    T(C09_count_3e),
    T(C10_count_overwrite_35j),
    T(C11_count_cleared_after_command),
    T(C12_count_cleared_by_visual),
    T(C13_count_zero_command_clears),
    T(C14_count_G_dropped),
    T(C15_count_gg_dropped),
    T(C16_count_v_dropped),
    T(C17_count_vline_dropped),
    T(C18_count_ZZ_dropped),
    T(C19_count_p_once),
    T(C20_count_dollar_once),
    T(C21_count_physical_right),
    T(C22_visual_3l),
    T(C23_visual_3b),
    T(C24_visual_3e),
    T(C25_vline_3w),
    T(C26_vline_3b),
    T(C27_vline_3e),
    T(C28_visual_zero_clears_count),
    T(C29_visual_esc_clears_count),
    T(C30_insert_digit_is_text),
    T(C31_count_3D),
    T(C32_count_3C),
    T(C33_count_3Y),
    T(I01_3i_abc_replay),
    T(I02_3i_64_keys_replay),
    T(I03_3i_65_keys_single_pass),
    T(I04_3i_empty_no_replay),
    T(I05_3a_replays_text_only),
    T(S01_esc_insert_short_to_normal),
    T(S02_esc_insert_250ms_to_normal),
    T(S03_esc_normal_idle_real_esc),
    T(S04_esc_normal_hold_3s),
    T(S05_grace_1000_short_real_esc),
    T(S06_grace_2999_short_real_esc),
    T(S07_grace_3000_expired),
    T(S08_grace_3001_expired),
    T(S09_grace_press_250ms_to_normal),
    T(S10_grace_press_199ms_real_esc),
    T(S11_grace_press_200ms_to_normal),
    T(S12_grace_resets_on_real_esc),
    T(S13_grace_expired_then_normal_rule),
    T(S14_esc_visual),
    T(S15_esc_visual_line),
    T(S16_esc_visual_shift),
    T(S17_esc_visual_line_shift),
    T(S18_esc_d_op),
    T(S19_esc_z_op),
    T(S20_esc_indent),
    T(S21_esc_g_layer_from_normal),
    T(S22_esc_g_layer_from_visual),
    T(S23_esc_g_layer_from_vline),
    T(S24_esc_mouse_from_normal),
    T(S25_esc_mouse_from_insert),
    T(S26_esc_mouse_from_visual),
    T(S27_esc_mouse_from_vline),
    T(S28_shift_esc_insert_tilde),
    T(S29_rshift_esc_insert_backtick),
    T(S30_shift_esc_uses_press_snapshot),
    T(S31_rshift_esc_uses_press_snapshot),
    T(S32_shift_esc_normal_is_normal_rule),
    T(S33_esc_discarded_if_vim_off_between),
    T(S34_fn_esc_is_not_vim_esc),
    T(R01_alt_passthru_letter),
    T(R02_gui_passthru_letter),
    T(R03_alt_h_still_arrow),
    T(R04_gui_h_still_arrow),
    T(R05_gui_j_still_arrow),
    T(R06_alt_q_passthru),
    T(R07_ctrl_c_passthru),
    T(R08_ctrl_h_passthru),
    T(R09_ctrl_f_pagedown),
    T(R10_ctrl_b_pageup),
    T(R11_mouse_shift_swallowed),
    T(R12_mouse_shift_j_wheel_down),
    T(R13_mouse_shift_k_wheel_up),
    T(R14_mouse_j_pointer_down),
    T(R15_mouse_h_pointer_left),
    T(R16_mouse_space_left_click),
    T(R17_mouse_enter_right_click),
    T(R18_mouse_ctrl_exits),
    T(R19_mouse_q_exits_and_swallow),
    T(R20_mouse_q_exits_to_insert),
    T(R21_alt_p_does_not_paste),
    T(R22_d_op_4_without_shift_swallowed),
    T(R23_vline_shift_6_no_frames),
    T(R24_visual_shift_y),
    T(R25_vline_shift_d),
    T(R26_visual_shift_4),
    T(R27_visual_shift_6),
    T(R28_vline_shift_4_no_frames),
    T(R29_vline_shift_v_toggles_to_visual),
    T(RS01_rshift_alone_no_frame),
    T(RS02_rshift_a_uppercase),
    T(RS03_rshift_2_f2),
    T(RS04_rshift_3_f3),
    T(RS05_rshift_4_f4),
    T(RS06_rshift_5_f5),
    T(RS07_rshift_6_f6),
    T(RS08_rshift_7_f7),
    T(RS09_rshift_8_f8),
    T(RS10_rshift_1_f1),
    T(RS11_rshift_9_f9),
    T(RS12_rshift_0_f10),
    T(RS13_rshift_minus_f11),
    T(RS14_rshift_equal_f12),
    T(RS15_rshift_ctrl_c_insert),
    T(RS16_rshift_normal_a_vim),
    T(RS17_rshift_normal_h_no_shift),
    T(RS18_rshift_visual_h_no_lazy_shift),
    T(RS19_rshift_vline_j_no_lazy_shift),
    T(RS20_rshift_vim_off_is_modifier),
    T(RS21_rshift_esc_insert_backtick),
    T(RS22_rshift_esc_normal_real_esc),
    T(B01_empty_document_dd_fixed),
    T(B02_empty_document_V_d),
    T(B03_empty_document_gg),
    T(B04_empty_document_G),
    T(B05_last_line_no_newline_dd_fixed),
    T(B06_consume_stack_full),
    T(B07_swallowed_release_not_sent),
    T(B08_swallowed_release_after_mode_change),
    T(B09_swallowed_releases_any_order),
    T(B10_no_blocking_wait),
    T(B11_zero_frame_digit),
    T(B12_shift_semicolon_swallowed),
    T(B13_gJ_layer_only),
    T(B14_shift_rbracket_swallowed),
    T(B15_g_fallback_swallow),
    T(B16_g_fallback_reexecute),
    T(B17_z_nontarget_f5_passthrough),
    T(B18_x_does_not_set_line_yank),
    T(B19_s_sets_char_yank_kind),

    /* 执行表 */
    T(E01_vim_i_enters_insert),
    T(E02_vim_a_right_then_insert),
    T(E03_vim_o_end_shift_enter_insert),
    T(E04_vim_p_char_right_ctrl_v),
    T(E05_vim_p_line_end_right_shift_enter_ctrl_v),
    T(E06_vim_p_upper_ctrl_v),
    T(E07_vim_u_ctrl_z),
    T(E08_vim_u_count3_ctrl_z),
    T(E09_vim_s_select_change_insert),
    T(E10_vim_x_delete),
    T(E11_vim_x_count3_delete),
    T(E12_vim_x_upper_backspace),
    T(E13_vim_w_ctrl_right),
    T(E14_vim_w_count3),
    T(E15_vim_b_ctrl_left),
    T(E16_vim_e_ctrl_right),
    T(E17_vim_0_home),
    T(E18_vim_dollar_end),
    T(E19_vim_caret_home),
    T(E20_vim_d_upper_char),
    T(E21_vim_d_upper_line),
    T(E22_vim_c_upper_char_insert),
    T(E23_vim_y_upper_linewise),
    T(E24_vim_s_upper_cc),
    T(E25_vim_j_upper_join),
    T(E26_vim_i_upper_home_insert),
    T(E27_vim_a_upper_end_insert),
    T(E28_vim_o_upper_above),
    T(E29_vim_w_upper),
    T(E30_vim_b_upper),
    T(E31_vim_e_upper),
    T(E32_vim_g_upper_ctrl_end),
    T(E33_vim_gg_ctrl_home),
    T(E34_vim_gg_vis_ctrl_shift_home),
    T(E35_vim_gg_vline_ctrl_shift_home),
    T(E36_vim_zz_ctrl_s),
    T(E37_vim_ctrl_f_pagedown),
    T(E38_vim_ctrl_b_pageup),
    T(E39_ctrl_f_clears_physical_ctrl),
    T(E40_ctrl_b_clears_physical_ctrl),
    T(O01_op_dd_1),
    T(O02_op_dd_3),
    T(O03_op_dd_9),
    T(O04_op_cc_1),
    T(O05_op_cc_3),
    T(O06_op_yy_1),
    T(O07_op_yy_3),
    T(O08_op_dw_1),
    T(O09_op_dw_3),
    T(O10_op_db_1),
    T(O11_op_de_1),
    T(O12_op_dj_1),
    T(O13_op_dj_3),
    T(O14_op_dk_1),
    T(O15_op_dl_1),
    T(O16_op_dl_3),
    T(O17_op_d0),
    T(O18_op_ddol),
    T(O19_op_dg),
    T(O20_op_dgg),
    T(O21_op_cw),
    T(O22_op_cdol),
    T(O23_op_c0),
    T(O24_op_cg),
    T(O25_op_cj),
    T(O26_op_yw),
    T(O27_op_ydol),
    T(O28_op_y0),
    T(O29_op_yg),
    T(O30_op_yj),
    T(O31_op_d_shift_4_is_ddol),
    T(O32_op_d_shift_g_is_dG),
    T(O33_op_dgg_keys),
    T(O34_op_d_g_j_falls_back),
    T(O35_op_esc_cancels),
    T(O36_op_nontarget_q),
    T(O37_op_nontarget_f5_passthrough),
    T(O38_op_d3w_swallows_digit),
    T(O39_op_c_esc),
    T(O40_op_y_esc),
    T(O41_op_indent_gt2),
    T(O42_op_indent_gt3_count),
    T(O43_op_indent_lt2),
    T(O44_op_indent_lt3_count),
    T(O45_op_indent_lt_inside),
    T(O46_op_indent_digit_swallowed),
    T(O47_op_z_digit_swallowed),
    T(O48_op_zz_keys),
    T(O49_op_z_nontarget_q),
    T(O50_op_dd_via_keys),
    T(O51_op_3dd_via_keys),
    T(O52_op_3dw_via_keys),
    T(O53_op_d_arrow_target),
    T(O54_op_d3w_preserves_count1),
    T(O55_op_d3dollar_swallowed_digit),
    T(O56_op_layer_shift_swallowed),
    T(O57_op_d_g_esc),

    /* README 行为缺口（352 条用例未覆盖的 8 类） */
    T(X01_normal_hold_h_native_repeat),
    T(X02_normal_minus_up_home),
    T(X03_normal_slash_ctrl_f),
    T(X04_normal_nav_keys_passthrough),
    T(X05_normal_alt_c_passthrough),
    T(X06_normal_alt_space_passthrough),
    T(X07_normal_shift_fkeys_passthrough),
    T(X08_normal_shift_equal_down_home),
};


/* ================================================================== */
/* main                                                               */
/* ================================================================== */
int main(int argc, char **argv) {
    const char *filter = NULL;
    bool list = false;
    bool harness = false;   /* 默认只跑行为用例：实现前必须 pass=0（X-0035） */
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--list")) list = true;
        else if (!strcmp(argv[i], "--harness")) harness = true;
        else if (!strncmp(argv[i], "--filter=", 9)) filter = argv[i] + 9;
    }

    int n = (int)(sizeof(g_tests) / sizeof(g_tests[0]));
    for (int i = 0; i < n; i++) {
        bool is_harness = !strncmp(g_tests[i].name, "harness_", 8);
        if (!list && is_harness != harness) continue;
        if (filter && !strstr(g_tests[i].name, filter)) continue;
        if (list) {
            printf("%s\n", g_tests[i].name);
            continue;
        }
        g_case = g_tests[i].name;
        g_case_failed = 0;
        g_total++;
        exp_reset();
        host_reset();
        g_tests[i].fn();
        if (g_case_failed) {
            g_fail++;
            printf("FAIL %s\n", g_case);
        } else {
            g_pass++;
            printf("ok   %s\n", g_case);
        }
    }

    if (list) return 0;

    printf("\n========================================\n");
    printf("%s cases: %d  pass: %d  fail: %d  skip: 0\n",
           harness ? "harness" : "behavior", g_total, g_pass, g_fail);
    return g_fail ? 1 : 0;
}
