/* qmk.c — 最小 QMK 夹具实现（宿主帧、层、矩阵、定时器）。
 *
 * 这里**没有 vim 实现**：keymaps 是空表、process_record_user 直接放行。
 * 因此本文件可以独立编译运行，而所有依赖 vim 行为的用例都会失败（预期红灯）。
 */
#include "qmk.h"

#include <stdio.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* weak 默认：被测实现在下一轮覆盖这些符号                            */
/* ------------------------------------------------------------------ */
__attribute__((weak)) const vim_cfg_t vim_cfg = {
    .base_layer = 0,
    .normal_layer = 1,
    .visual_layer = 2,
    .visual_line_layer = 3,
    .mouse_layer = 4,
    .fn_layer = 5,
    .normal_shift_layer = 6,
    .visual_shift_layer = 7,
    .normal_ctrl_layer = 8,
    .caps_hold_layer = 9,
    .g_layer = 10,
    .delete_op_layer = 11,
    .change_op_layer = 12,
    .yank_op_layer = 13,
    .indent_layer = 14,
    .z_layer = 15,
};

__attribute__((weak)) const uint16_t keymaps[16][MATRIX_ROWS][MATRIX_COLS] = {0};

__attribute__((weak)) bool process_record_user(uint16_t keycode, keyrecord_t *record) {
    (void)keycode;
    (void)record;
    return true; /* 未实现：全部交给 QMK 默认处理 */
}

__attribute__((weak)) void matrix_scan_user(void) {}
__attribute__((weak)) void keyboard_post_init_user(void) {}

/* ------------------------------------------------------------------ */
/* 状态                                                               */
/* ------------------------------------------------------------------ */
layer_state_t layer_state;
uint8_t default_layer_state;

#define TRACE_CAP 8192

static frame_t  s_trace[TRACE_CAP];
static int      s_trace_n;

static frame_t  s_report;       /* 当前待发报告 */
static frame_t  s_last_report;  /* 上一份真正发出的报告（与 trace 是否被清无关） */
static bool     s_sent_any;
static uint32_t s_clock;

static uint32_t s_wait_count;

static uint16_t s_press_cache[MATRIX_COLS];
static uint16_t s_synth_kc;

/* ------------------------------------------------------------------ */
/* 宿主帧                                                             */
/* ------------------------------------------------------------------ */
static bool frame_eq(const frame_t *a, const frame_t *b) {
    if (a->mods != b->mods) return false;
    for (int i = 0; i < 6; i++)
        if (a->keys[i] != b->keys[i]) return false;
    return true;
}

static bool frame_empty(const frame_t *f) {
    if (f->mods != 0) return false;
    for (int i = 0; i < 6; i++)
        if (f->keys[i] != 0) return false;
    return true;
}

void host_reset(void) {
    memset(s_trace, 0, sizeof(s_trace));
    s_trace_n = 0;
    memset(&s_report, 0, sizeof(s_report));
    memset(&s_last_report, 0, sizeof(s_last_report));
    s_sent_any = false;
    s_clock = 0;
    s_wait_count = 0;
    memset(s_press_cache, 0, sizeof(s_press_cache));
    s_synth_kc = 0;
}

void host_clear_frames(void) { s_trace_n = 0; }

int host_frame_count(void) { return s_trace_n; }

const frame_t *host_frame(int index) {
    if (index < 0 || index >= s_trace_n) return NULL;
    return &s_trace[index];
}

uint8_t host_current_mods(void) { return s_report.mods; }

int host_held_key_count(void) {
    int n = 0;
    for (int i = 0; i < 6; i++)
        if (s_report.keys[i]) n++;
    return n;
}

bool host_key_held(uint16_t kc) {
    for (int i = 0; i < 6; i++)
        if (s_report.keys[i] == kc) return true;
    return false;
}

uint32_t host_now_ms(void) { return s_clock; }

/* ------------------------------------------------------------------ */
/* 报告发送                                                           */
/* ------------------------------------------------------------------ */
void send_keyboard_report(void) {
    if (!s_sent_any) {
        /* 启动前的全空报告不算帧；之后即使清空 trace 也要照常判重 */
        if (frame_empty(&s_report)) return;
    } else if (frame_eq(&s_last_report, &s_report)) {
        return;
    }
    if (s_trace_n < TRACE_CAP) s_trace[s_trace_n++] = s_report;
    s_last_report = s_report;
    s_sent_any = true;
}

/* ------------------------------------------------------------------ */
/* 修饰与键                                                           */
/* ------------------------------------------------------------------ */
uint8_t get_mods(void) { return s_report.mods; }

void clear_mods(void) { s_report.mods = 0; }
void set_mods(uint8_t mods) { s_report.mods = mods; }

void add_mods(uint8_t mods) { s_report.mods |= mods; }
void del_mods(uint8_t mods) { s_report.mods &= (uint8_t)~mods; }

void register_mods(uint8_t mods) {
    if (mods) {
        add_mods(mods);
        send_keyboard_report();
    }
}

void unregister_mods(uint8_t mods) {
    if (mods) {
        del_mods(mods);
        send_keyboard_report();
    }
}

static int key_slot(uint16_t kc) {
    for (int i = 0; i < 6; i++)
        if (s_report.keys[i] == kc) return i;
    return -1;
}

void add_key(uint16_t kc) {
    if (kc == 0) return;
    if (key_slot(kc) >= 0) return;
    for (int i = 0; i < 6; i++) {
        if (s_report.keys[i] == 0) {
            s_report.keys[i] = kc;
            return;
        }
    }
    /* 6KRO 满：丢弃（与 QMK 一致） */
}

void del_key(uint16_t kc) {
    int idx = key_slot(kc);
    if (idx < 0) return;
    for (int i = idx; i < 5; i++) s_report.keys[i] = s_report.keys[i + 1];
    s_report.keys[5] = 0;
}

void register_code(uint16_t kc) {
    if (IS_MOD_KEYCODE(kc)) {
        add_mods(MOD_BIT_OF(kc));
        send_keyboard_report();
        return;
    }
    if (kc == 0) return;
    add_key(kc);
    send_keyboard_report();
}

void unregister_code(uint16_t kc) {
    if (IS_MOD_KEYCODE(kc)) {
        del_mods(MOD_BIT_OF(kc));
        send_keyboard_report();
        return;
    }
    if (kc == 0) return;
    del_key(kc);
    send_keyboard_report();
}

void tap_code16(uint16_t kc) {
    register_code(kc);
    unregister_code(kc);
}

/* ------------------------------------------------------------------ */
/* 时间                                                               */
/* ------------------------------------------------------------------ */
uint32_t timer_read32(void) { return s_clock; }
uint32_t timer_elapsed32(uint32_t start) { return s_clock - start; }
uint16_t timer_read(void) { return (uint16_t)(s_clock & 0xFFFFu); }

void wait_ms(uint32_t ms) {
    s_wait_count++;
    s_clock += ms;
}

uint32_t test_wait_ms_count(void) { return s_wait_count; }

/* ------------------------------------------------------------------ */
/* 层                                                                 */
/* ------------------------------------------------------------------ */
void layer_move(uint8_t layer) {
    layer = (uint8_t)(layer & 0x1F);
    layer_state = (layer_state_t)1u << layer;
}

void layer_on(uint8_t layer) {
    layer = (uint8_t)(layer & 0x1F);
    layer_state |= (layer_state_t)1u << layer;
}

void layer_off(uint8_t layer) {
    layer = (uint8_t)(layer & 0x1F);
    layer_state &= ~((layer_state_t)1u << layer);
}

void layer_clear(void) { layer_state = 0; }

uint16_t keymap_key_to_keycode_at(uint8_t layer, uint8_t row, uint8_t col) {
    if (layer >= 16 || row >= MATRIX_ROWS || col >= MATRIX_COLS) return KC_NO;
    return keymaps[layer][row][col];
}

uint16_t keymap_key_to_keycode(uint8_t layer, keypos_t pos) {
    return keymap_key_to_keycode_at(layer, pos.row, pos.col);
}

/* 从最高活动层向下解析；KC_TRNS 穿透，KC_NO 拦截。 */
static uint16_t resolve_keycode(int pos) {
    if (pos < 0 || pos >= MATRIX_COLS) return KC_NO;
    for (int layer = 15; layer >= 0; layer--) {
        if (!(layer_state & ((layer_state_t)1u << layer))) continue;
        uint16_t kc = keymaps[layer][0][pos];
        if (kc == KC_TRNS) continue;
        return kc;
    }
    return KC_NO;
}

static int mode_of_layer(uint8_t layer) {
    if (layer == 0xFF) return -1;
    if (layer >= 16) return -1;
    if (!(layer_state & ((layer_state_t)1u << layer))) return -1;
    return (int)layer;
}

int test_mode(void) {
    /* 模式/前缀/操作符层：按优先级取第一个激活的。
     * 修饰层（SHIFT/CTRL/CAPS_HOLD）不参与模式判定。 */
    static const uint8_t order[] = {
        0 /* 占位，避免零长数组 */,
    };
    (void)order;
    int m;
    if ((m = mode_of_layer(vim_cfg.fn_layer)) >= 0) return m;
    if ((m = mode_of_layer(vim_cfg.mouse_layer)) >= 0) return m;
    if ((m = mode_of_layer(vim_cfg.visual_line_layer)) >= 0) return m;
    if ((m = mode_of_layer(vim_cfg.visual_layer)) >= 0) return m;
    if ((m = mode_of_layer(vim_cfg.normal_layer)) >= 0) return m;
    if ((m = mode_of_layer(vim_cfg.base_layer)) >= 0) return m;
    if ((m = mode_of_layer(vim_cfg.g_layer)) >= 0) return m;
    if ((m = mode_of_layer(vim_cfg.delete_op_layer)) >= 0) return m;
    if ((m = mode_of_layer(vim_cfg.change_op_layer)) >= 0) return m;
    if ((m = mode_of_layer(vim_cfg.yank_op_layer)) >= 0) return m;
    if ((m = mode_of_layer(vim_cfg.indent_layer)) >= 0) return m;
    if ((m = mode_of_layer(vim_cfg.z_layer)) >= 0) return m;
    return -1;
}

bool test_layer_active(uint8_t layer) {
    if (layer >= 16) return false;
    return (layer_state & ((layer_state_t)1u << layer)) != 0;
}

/* ------------------------------------------------------------------ */
/* 内置键码执行（QMK 默认处理）                                       */
/* ------------------------------------------------------------------ */
static void execute_keycode(uint16_t kc, bool pressed) {
    if (kc == KC_NO || kc == KC_TRNS) return;

    if (IS_MOD_KEYCODE(kc)) {
        if (pressed) register_code(kc);
        else unregister_code(kc);
        return;
    }

    if (IS_QK_TO(kc)) {
        if (pressed) layer_move((uint8_t)(kc & 0x1F));
        return;
    }
    if (IS_QK_MOMENTARY(kc)) {
        if (pressed) layer_on((uint8_t)(kc & 0x1F));
        else layer_off((uint8_t)(kc & 0x1F));
        return;
    }
    if (IS_QK_LAYER_MOD(kc)) {
        uint8_t layer = (uint8_t)((kc >> 5) & 0x0F);
        uint8_t mod = (uint8_t)(kc & 0x1F);
        if (pressed) {
            layer_on(layer);
            register_mods(mod);
        } else {
            layer_off(layer);
            unregister_mods(mod);
        }
        return;
    }
    if (IS_QK_LAYER_TAP(kc)) {
        uint8_t layer = (uint8_t)((kc >> 8) & 0x0F);
        uint16_t tap = (uint16_t)(kc & 0xFF);
        if (pressed) layer_on(layer);
        else {
            layer_off(layer);
            if (tap) tap_code16(tap);
        }
        return;
    }
    if (IS_QK_TOGGLE(kc)) {
        if (pressed) {
            uint8_t layer = (uint8_t)(kc & 0x1F);
            layer_state ^= ((layer_state_t)1u << layer);
        }
        return;
    }
    if (IS_QK_OSL(kc)) {
        if (pressed) layer_on((uint8_t)(kc & 0x1F));
        else layer_off((uint8_t)(kc & 0x1F));
        return;
    }

    /* 自定义键码：QMK 不会把它发给宿主 */
    if (kc >= 0x7D00) return;

    /* 基础 HID 键码 */
    if (pressed) register_code(kc);
    else unregister_code(kc);
}

/* ------------------------------------------------------------------ */
/* 测试注入                                                           */
/* ------------------------------------------------------------------ */
void test_init(void) {
    host_reset();
    memset(s_press_cache, 0, sizeof(s_press_cache));
    default_layer_state = (uint8_t)(1u << (vim_cfg.base_layer & 0x1F));
    layer_state = (layer_state_t)1u << (vim_cfg.base_layer & 0x1F);
    keyboard_post_init_user();
}

static void record_time(keyrecord_t *r) {
    r->event.time = (uint16_t)(s_clock & 0xFFFFu);
}

void test_press(int pos) {
    if (pos < 0 || pos >= MATRIX_COLS) return;
    uint16_t kc = resolve_keycode(pos);
    s_press_cache[pos] = kc;
    keyrecord_t r;
    memset(&r, 0, sizeof(r));
    r.event.key.row = 0;
    r.event.key.col = (uint8_t)pos;
    r.event.pressed = true;
    record_time(&r);
    if (process_record_user(kc, &r)) execute_keycode(kc, true);
}

void test_release(int pos) {
    if (pos < 0 || pos >= MATRIX_COLS) return;
    uint16_t kc = s_press_cache[pos];
    s_press_cache[pos] = 0;
    keyrecord_t r;
    memset(&r, 0, sizeof(r));
    r.event.key.row = 0;
    r.event.key.col = (uint8_t)pos;
    r.event.pressed = false;
    record_time(&r);
    if (process_record_user(kc, &r)) execute_keycode(kc, false);
}

void test_tap(int pos) {
    test_press(pos);
    test_release(pos);
}

void test_press_keycode(uint16_t kc) {
    s_synth_kc = kc;
    keyrecord_t r;
    memset(&r, 0, sizeof(r));
    r.event.key.row = 0;
    r.event.key.col = (uint8_t)(MATRIX_COLS - 1);
    r.event.pressed = true;
    record_time(&r);
    if (process_record_user(kc, &r)) execute_keycode(kc, true);
}

void test_release_keycode(uint16_t kc) {
    keyrecord_t r;
    memset(&r, 0, sizeof(r));
    r.event.key.row = 0;
    r.event.key.col = (uint8_t)(MATRIX_COLS - 1);
    r.event.pressed = false;
    record_time(&r);
    if (process_record_user(kc, &r)) execute_keycode(kc, false);
    s_synth_kc = 0;
}

void test_tap_keycode(uint16_t kc) {
    test_press_keycode(kc);
    test_release_keycode(kc);
}

void test_advance_ms(uint32_t ms) {
    while (ms--) {
        s_clock++;
        matrix_scan_user();
    }
}

void test_set_time(uint32_t ms) { s_clock = ms; }
uint32_t test_time_ms(void) { return s_clock; }

/* ------------------------------------------------------------------ */
/* 名称（失败信息用）                                                 */
/* ------------------------------------------------------------------ */
const char *layer_name(int layer) {
    if (layer == (int)vim_cfg.base_layer) return "BASE";
    if (layer == (int)vim_cfg.normal_layer) return "NORMAL";
    if (layer == (int)vim_cfg.visual_layer) return "VISUAL";
    if (layer == (int)vim_cfg.visual_line_layer) return "VISUAL_LINE";
    if (layer == (int)vim_cfg.mouse_layer) return "MOUSE";
    if (layer == (int)vim_cfg.fn_layer) return "FN";
    if (layer == (int)vim_cfg.normal_shift_layer) return "NORMAL_SHIFT";
    if (layer == (int)vim_cfg.visual_shift_layer) return "VISUAL_SHIFT";
    if (layer == (int)vim_cfg.normal_ctrl_layer) return "NORMAL_CTRL";
    if (layer == (int)vim_cfg.caps_hold_layer) return "CAPS_HOLD";
    if (layer == (int)vim_cfg.g_layer) return "G";
    if (layer == (int)vim_cfg.delete_op_layer) return "D_OP";
    if (layer == (int)vim_cfg.change_op_layer) return "C_OP";
    if (layer == (int)vim_cfg.yank_op_layer) return "Y_OP";
    if (layer == (int)vim_cfg.indent_layer) return "INDENT";
    if (layer == (int)vim_cfg.z_layer) return "Z_OP";
    return "?";
}

#define KCASE(kc) case kc: return #kc

const char *kc_name(uint16_t kc) {
    /* 轮转缓冲：同一条 printf 里可以安全调用多次 */
    static char bufs[4][48];
    static unsigned idx;
    char *buf = bufs[idx++ & 3u];

    if (IS_QK_LAYER_MOD(kc)) {
        snprintf(buf, 48, "LM(%u,0x%02X)", (kc >> 5) & 0x0F, kc & 0x1F);
        return buf;
    }
    if (IS_QK_TO(kc)) {
        snprintf(buf, 48, "TO(%u)", kc & 0x1F);
        return buf;
    }
    if (IS_QK_MOMENTARY(kc)) {
        snprintf(buf, 48, "MO(%u)", kc & 0x1F);
        return buf;
    }
    if (IS_QK_LAYER_TAP(kc)) {
        snprintf(buf, 48, "LT(%u,0x%02X)", (kc >> 8) & 0x0F, kc & 0xFF);
        return buf;
    }
    if (IS_QK_TOGGLE(kc)) {
        snprintf(buf, 48, "TG(%u)", kc & 0x1F);
        return buf;
    }
    if (IS_QK_OSL(kc)) {
        snprintf(buf, 48, "OSL(%u)", kc & 0x1F);
        return buf;
    }

    switch (kc) {
    KCASE(KC_NO);
    KCASE(KC_TRNS);
    KCASE(KC_A); KCASE(KC_B); KCASE(KC_C); KCASE(KC_D); KCASE(KC_E);
    KCASE(KC_F); KCASE(KC_G); KCASE(KC_H); KCASE(KC_I); KCASE(KC_J);
    KCASE(KC_K); KCASE(KC_L); KCASE(KC_M); KCASE(KC_N); KCASE(KC_O);
    KCASE(KC_P); KCASE(KC_Q); KCASE(KC_R); KCASE(KC_S); KCASE(KC_T);
    KCASE(KC_U); KCASE(KC_V); KCASE(KC_W); KCASE(KC_X); KCASE(KC_Y); KCASE(KC_Z);
    KCASE(KC_1); KCASE(KC_2); KCASE(KC_3); KCASE(KC_4); KCASE(KC_5);
    KCASE(KC_6); KCASE(KC_7); KCASE(KC_8); KCASE(KC_9); KCASE(KC_0);
    KCASE(KC_ENT); KCASE(KC_ESC); KCASE(KC_BSPC); KCASE(KC_TAB); KCASE(KC_SPC);
    KCASE(KC_MINS); KCASE(KC_EQL); KCASE(KC_LBRC); KCASE(KC_RBRC);
    KCASE(KC_BSLS); KCASE(KC_SCLN); KCASE(KC_QUOT); KCASE(KC_GRV);
    KCASE(KC_COMM); KCASE(KC_DOT); KCASE(KC_SLSH);
    KCASE(KC_CAPS); KCASE(KC_F1); KCASE(KC_F2); KCASE(KC_F3); KCASE(KC_F4);
    KCASE(KC_F5); KCASE(KC_F6); KCASE(KC_F7); KCASE(KC_F8); KCASE(KC_F9);
    KCASE(KC_F10); KCASE(KC_F11); KCASE(KC_F12);
    KCASE(KC_HOME); KCASE(KC_END); KCASE(KC_PGUP); KCASE(KC_PGDN);
    KCASE(KC_DEL); KCASE(KC_LEFT); KCASE(KC_RGHT); KCASE(KC_UP); KCASE(KC_DOWN);
    KCASE(KC_LCTL); KCASE(KC_LSFT); KCASE(KC_LALT); KCASE(KC_LGUI);
    KCASE(KC_RCTL); KCASE(KC_RSFT); KCASE(KC_RALT); KCASE(KC_RGUI);
    KCASE(VIM_I); KCASE(VIM_A); KCASE(VIM_O); KCASE(VIM_P); KCASE(VIM_U);
    KCASE(VIM_S); KCASE(VIM_W); KCASE(VIM_B); KCASE(VIM_E); KCASE(VIM_X);
    KCASE(VIM_D_UPPER); KCASE(VIM_C_UPPER); KCASE(VIM_Y_UPPER);
    KCASE(VIM_W_UPPER); KCASE(VIM_B_UPPER); KCASE(VIM_E_UPPER);
    KCASE(VIM_J_UPPER); KCASE(VIM_S_UPPER); KCASE(VIM_G_UPPER);
    KCASE(VIM_P_UPPER); KCASE(VIM_I_UPPER); KCASE(VIM_A_UPPER);
    KCASE(VIM_O_UPPER); KCASE(VIM_X_UPPER);
    KCASE(VIM_DOLLAR); KCASE(VIM_CARET); KCASE(VIM_DOWN_HOME);
    KCASE(VIM_GG); KCASE(VIM_GG_VIS); KCASE(VIM_GG_VLINE); KCASE(VIM_OP_ZZ);
    KCASE(VIM_OP_GT); KCASE(VIM_OP_LT);
    KCASE(VIM_OP_GT_W); KCASE(VIM_OP_GT_B); KCASE(VIM_OP_GT_E);
    KCASE(VIM_OP_GT_J); KCASE(VIM_OP_GT_K);
    KCASE(VIM_OP_DD); KCASE(VIM_OP_DW); KCASE(VIM_OP_DB); KCASE(VIM_OP_DE);
    KCASE(VIM_OP_DJ); KCASE(VIM_OP_DK); KCASE(VIM_OP_DL); KCASE(VIM_OP_D0);
    KCASE(VIM_OP_DDOL); KCASE(VIM_OP_DG); KCASE(VIM_OP_DGG);
    KCASE(VIM_OP_DG_OR_GG);
    KCASE(VIM_OP_CC); KCASE(VIM_OP_CW); KCASE(VIM_OP_CB); KCASE(VIM_OP_CE);
    KCASE(VIM_OP_CJ); KCASE(VIM_OP_CK); KCASE(VIM_OP_CL); KCASE(VIM_OP_C0);
    KCASE(VIM_OP_CDOL); KCASE(VIM_OP_CG); KCASE(VIM_OP_CGG);
    KCASE(VIM_OP_CG_OR_GG);
    KCASE(VIM_OP_YY); KCASE(VIM_OP_YW); KCASE(VIM_OP_YB); KCASE(VIM_OP_YE);
    KCASE(VIM_OP_YJ); KCASE(VIM_OP_YK); KCASE(VIM_OP_YL); KCASE(VIM_OP_Y0);
    KCASE(VIM_OP_YDOL); KCASE(VIM_OP_YG); KCASE(VIM_OP_YGG);
    KCASE(VIM_OP_YG_OR_GG);
    KCASE(VIM_V); KCASE(VIM_VLINE);
    KCASE(VIM_VIS_D); KCASE(VIM_VIS_X); KCASE(VIM_VIS_Y); KCASE(VIM_VIS_C);
    KCASE(VIM_VIS_S); KCASE(VIM_VIS_P);
    KCASE(VIM_VIS_H); KCASE(VIM_VIS_J); KCASE(VIM_VIS_K); KCASE(VIM_VIS_L);
    KCASE(VIM_VIS_W); KCASE(VIM_VIS_B); KCASE(VIM_VIS_E);
    KCASE(VIM_VIS_0); KCASE(VIM_VIS_CARET); KCASE(VIM_VIS_DOL);
    KCASE(VIM_VIS_G); KCASE(VIM_VIS_GG);
    KCASE(VIM_CTRL_F); KCASE(VIM_CTRL_B);
    KCASE(VIM_H); KCASE(VIM_J); KCASE(VIM_K); KCASE(VIM_L);
    KCASE(VIM_TOGGLE); KCASE(VIM_PASSTHRU);
    KCASE(VIM_1); KCASE(VIM_2); KCASE(VIM_3); KCASE(VIM_4); KCASE(VIM_5);
    KCASE(VIM_6); KCASE(VIM_7); KCASE(VIM_8); KCASE(VIM_9);
    KCASE(KC_BATT); KCASE(KC_BLE1); KCASE(KC_BLE2); KCASE(KC_BLE3);
    KCASE(KC_24G); KCASE(KC_SLEEP); KCASE(KC_WAKE); KCASE(KC_USB);
    KCASE(KC_EEPROM_RESET); KCASE(KC_BOOTLOADER); KCASE(TEST_TRIGGER);
    KCASE(MS_LEFT); KCASE(MS_RGHT); KCASE(MS_DOWN); KCASE(MS_UP);
    KCASE(MS_BTN1); KCASE(MS_BTN2); KCASE(MS_WHLU); KCASE(MS_WHLD);
    KCASE(KC_VOLD); KCASE(KC_VOLU); KCASE(KC_BRIU); KCASE(KC_BRID);
    default: break;
    }

    snprintf(buf, 48, "0x%04X", kc);
    return buf;
}
