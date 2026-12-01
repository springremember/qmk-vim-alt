/* qmk.h — 被测固件所面对的“最小 QMK”接口 + 本套件的宿主帧模型。
 *
 * 这套头文件是**测试夹具**，不是被测实现。被测实现（未来一轮）应提供：
 *   - const vim_cfg_t vim_cfg;                       // 16 层的层号配置
 *   - const uint16_t keymaps[16][1][96];             // 16 层键位表
 *   - bool process_record_user(uint16_t, keyrecord_t *);
 *   - void matrix_scan_user(void);
 *   - void keyboard_post_init_user(void);
 * 这四个符号在本夹具里有 weak 默认（空表 / 直接放行 / 空函数），
 * 因此**现在可以编译、可以运行，但所有行为用例都会红**。
 *
 * 主机模型：
 *   frame_t = 一份 HID 报告（mods 位 + 至多 6 个键）。
 *   register_code()/unregister_code()/register_mods()/unregister_mods()/
 *   send_keyboard_report() 各产生一次“发报告”；
 *   若报告与上一份完全相同则不重复记录（对应 TESTING 的“无相邻重复帧”）。
 *   add_mods()/del_mods()/add_key()/del_key() 只改待发报告，不出帧。
 *
 * 帧序列约定（全套件统一）：
 *   tap(kc)            -> 2 帧：{mods=0, kc} / {mods=0, 空}
 *   chord(mod, kc)     -> 2 帧：{mod, kc}    / {mods=0, 空}
 *   hold 组（EMIT_MOD_ON/OFF，不需要单独出帧）：
 *      组内 tap        -> 2 帧：{held, kc}  / {held, 空}
 *      组外后续 tap    -> 2 帧：{0, kc}     / {0, 空}
 *   物理修饰键（LM/普通修饰）按下/松开各 1 帧：{mod, 空} / {0, 空}
 *   一条命令内部不清修饰时，修饰通过 add_mods/del_mods 改，不单独出帧。
 */
#ifndef QMK_STUB_H
#define QMK_STUB_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/* ------------------------------------------------------------------ */
/* 矩阵：测试布局用单行 96 列；列号即物理位置。                       */
/* ------------------------------------------------------------------ */
#define MATRIX_ROWS 1
#define MATRIX_COLS 96

/* 物理位置（列号）。测试只用这些名字，不写魔数。 */
enum {
    POS_A = 0, POS_B, POS_C, POS_D, POS_E, POS_F, POS_G, POS_H, POS_I,
    POS_J, POS_K, POS_L, POS_M, POS_N, POS_O, POS_P, POS_Q, POS_R,
    POS_S, POS_T, POS_U, POS_V, POS_W, POS_X, POS_Y, POS_Z,
    POS_1, POS_2, POS_3, POS_4, POS_5, POS_6, POS_7, POS_8, POS_9, POS_0,
    POS_ESC, POS_ENT, POS_SPC, POS_BSPC, POS_TAB, POS_MINS, POS_EQL,
    POS_LBRC, POS_RBRC, POS_BSLS, POS_SCLN, POS_QUOT, POS_GRV,
    POS_COMM, POS_DOT, POS_SLSH, POS_CAPS,
    POS_F1, POS_F2, POS_F3, POS_F4, POS_F5, POS_F6,
    POS_F7, POS_F8, POS_F9, POS_F10, POS_F11, POS_F12,
    POS_HOME, POS_END, POS_PGUP, POS_PGDN, POS_DEL,
    POS_LEFT, POS_RGHT, POS_UP, POS_DOWN,
    POS_LCTL, POS_LSFT, POS_LALT, POS_LGUI,
    POS_RCTL, POS_RSFT, POS_RALT, POS_RGUI,
    POS_FN, POS_TRIGGER, POS_BATTERY,
    POS__COUNT
};

/* ------------------------------------------------------------------ */
/* 基础 HID 键码（USB HID Usage Page 0x07，与 QMK 一致）              */
/* ------------------------------------------------------------------ */
#define KC_NO   0x0000
#define KC_TRNS 0x0001

#define KC_A 0x04
#define KC_B 0x05
#define KC_C 0x06
#define KC_D 0x07
#define KC_E 0x08
#define KC_F 0x09
#define KC_G 0x0A
#define KC_H 0x0B
#define KC_I 0x0C
#define KC_J 0x0D
#define KC_K 0x0E
#define KC_L 0x0F
#define KC_M 0x10
#define KC_N 0x11
#define KC_O 0x12
#define KC_P 0x13
#define KC_Q 0x14
#define KC_R 0x15
#define KC_S 0x16
#define KC_T 0x17
#define KC_U 0x18
#define KC_V 0x19
#define KC_W 0x1A
#define KC_X 0x1B
#define KC_Y 0x1C
#define KC_Z 0x1D

#define KC_1 0x1E
#define KC_2 0x1F
#define KC_3 0x20
#define KC_4 0x21
#define KC_5 0x22
#define KC_6 0x23
#define KC_7 0x24
#define KC_8 0x25
#define KC_9 0x26
#define KC_0 0x27

#define KC_ENT  0x28
#define KC_ESC  0x29
#define KC_BSPC 0x2A
#define KC_TAB  0x2B
#define KC_SPC  0x2C
#define KC_MINS 0x2D
#define KC_EQL  0x2E
#define KC_LBRC 0x2F
#define KC_RBRC 0x30
#define KC_BSLS 0x31
#define KC_NUHS 0x32
#define KC_SCLN 0x33
#define KC_QUOT 0x34
#define KC_GRV  0x35
#define KC_COMM 0x36
#define KC_DOT  0x37
#define KC_SLSH 0x38

#define KC_CAPS 0x39
#define KC_F1  0x3A
#define KC_F2  0x3B
#define KC_F3  0x3C
#define KC_F4  0x3D
#define KC_F5  0x3E
#define KC_F6  0x3F
#define KC_F7  0x40
#define KC_F8  0x41
#define KC_F9  0x42
#define KC_F10 0x43
#define KC_F11 0x44
#define KC_F12 0x45

#define KC_PSCR 0x46
#define KC_SCRL 0x47
#define KC_PAUS 0x48
#define KC_INS  0x49
#define KC_HOME 0x4A
#define KC_PGUP 0x4B
#define KC_DEL  0x4C
#define KC_END  0x4D
#define KC_PGDN 0x4E
#define KC_RGHT 0x4F
#define KC_LEFT 0x50
#define KC_DOWN 0x51
#define KC_UP   0x52

#define KC_LCTL 0xE0
#define KC_LSFT 0xE1
#define KC_LALT 0xE2
#define KC_LGUI 0xE3
#define KC_RCTL 0xE4
#define KC_RSFT 0xE5
#define KC_RALT 0xE6
#define KC_RGUI 0xE7

/* 修饰位 */
#define MOD_BIT_LCTRL 0x01
#define MOD_BIT_LSFT  0x02
#define MOD_BIT_LALT  0x04
#define MOD_BIT_LGUI  0x08
#define MOD_BIT_RCTRL 0x10
#define MOD_BIT_RSFT  0x20
#define MOD_BIT_RALT  0x40
#define MOD_BIT_RGUI  0x80
#define MOD_MASK_CTRL (MOD_BIT_LCTRL | MOD_BIT_RCTRL)
#define MOD_MASK_SFT  (MOD_BIT_LSFT | MOD_BIT_RSFT)
#define MOD_MASK_ALT  (MOD_BIT_LALT | MOD_BIT_RALT)
#define MOD_MASK_GUI  (MOD_BIT_LGUI | MOD_BIT_RGUI)

#define IS_MOD_KEYCODE(kc) ((kc) >= KC_LCTL && (kc) <= KC_RGUI)
#define MOD_BIT_OF(kc) (uint8_t)(1u << ((kc) - KC_LCTL))

/* 媒体/鼠标键码（夹具值；只用于层内容与鼠标模式行为断言） */
#define MS_LEFT  0x7C00
#define MS_RGHT  0x7C01
#define MS_DOWN  0x7C02
#define MS_UP    0x7C03
#define MS_BTN1  0x7C04
#define MS_BTN2  0x7C05
#define MS_WHLU  0x7C06
#define MS_WHLD  0x7C07
#define KC_VOLD  0x7C10
#define KC_VOLU  0x7C11
#define KC_BRIU  0x7C12
#define KC_BRID  0x7C13

/* ------------------------------------------------------------------ */
/* QMK 层动作键码（取值贴近 QMK 5.x）                                 */
/* ------------------------------------------------------------------ */
#define QK_LAYER_TAP        0x4000
#define QK_LAYER_MOD        0x5000
#define QK_TO               0x5200
#define QK_MOMENTARY        0x5220
#define QK_DEF_LAYER        0x5240
#define QK_TOGGLE_LAYER     0x5260
#define QK_ONE_SHOT_LAYER   0x5280
#define QK_LAYER_TAP_TOGGLE 0x52C0

#define TO(layer)  (uint16_t)(QK_TO | ((layer) & 0x1F))
#define MO(layer)  (uint16_t)(QK_MOMENTARY | ((layer) & 0x1F))
#define LM(layer, mod) (uint16_t)(QK_LAYER_MOD | (((layer) & 0x0F) << 5) | ((mod) & 0x1F))
#define TT(layer)  (uint16_t)(QK_LAYER_TAP_TOGGLE | ((layer) & 0x1F))
#define OSL(layer) (uint16_t)(QK_ONE_SHOT_LAYER | ((layer) & 0x1F))

#define IS_QK_TO(kc)          (((kc) & 0xFFE0) == QK_TO)
#define IS_QK_MOMENTARY(kc)   (((kc) & 0xFFE0) == QK_MOMENTARY)
#define IS_QK_LAYER_MOD(kc)   (((kc) & 0xFE00) == QK_LAYER_MOD)
#define IS_QK_LAYER_TAP(kc)   (((kc) & 0xF000) == QK_LAYER_TAP)
#define IS_QK_TOGGLE(kc)      (((kc) & 0xFFE0) == QK_TOGGLE_LAYER)
#define IS_QK_OSL(kc)         (((kc) & 0xFFE0) == QK_ONE_SHOT_LAYER)
#define IS_LAYER_KEY(kc)      (IS_QK_TO(kc) || IS_QK_MOMENTARY(kc) || IS_QK_LAYER_MOD(kc) || IS_QK_LAYER_TAP(kc) || IS_QK_TOGGLE(kc) || IS_QK_OSL(kc))

/* ------------------------------------------------------------------ */
/* 被测实现使用的层号配置（README §4.5a）                             */
/* ------------------------------------------------------------------ */
typedef struct {
    uint8_t base_layer;
    uint8_t normal_layer;
    uint8_t visual_layer;
    uint8_t visual_line_layer;
    uint8_t mouse_layer;
    uint8_t fn_layer;
    uint8_t normal_shift_layer;
    uint8_t visual_shift_layer;
    uint8_t normal_ctrl_layer;
    uint8_t caps_hold_layer;
    uint8_t g_layer;
    uint8_t delete_op_layer;
    uint8_t change_op_layer;
    uint8_t yank_op_layer;
    uint8_t indent_layer;
    uint8_t z_layer;
} vim_cfg_t;

/* 套件固定测试配置；被测实现可以覆盖成任意 16 层内的合法配置。 */
extern const vim_cfg_t vim_cfg;

/* ------------------------------------------------------------------ */
/* VIM 专用键码（层映射的产物；不会发给宿主）                         */
/* ------------------------------------------------------------------ */
enum {
    VIM_I = 0x7E00, VIM_A, VIM_O, VIM_P, VIM_U, VIM_S, VIM_W, VIM_B, VIM_E, VIM_X,
    VIM_D_UPPER, VIM_C_UPPER, VIM_Y_UPPER, VIM_W_UPPER, VIM_B_UPPER, VIM_E_UPPER,
    VIM_J_UPPER, VIM_S_UPPER, VIM_G_UPPER, VIM_P_UPPER, VIM_I_UPPER,
    VIM_A_UPPER, VIM_O_UPPER, VIM_X_UPPER,
    VIM_DOLLAR, VIM_CARET, VIM_DOWN_HOME,
    VIM_GG, VIM_GG_VIS, VIM_GG_VLINE,
    VIM_OP_ZZ,
    VIM_OP_GT, VIM_OP_LT,
    VIM_OP_GT_W, VIM_OP_GT_B, VIM_OP_GT_E, VIM_OP_GT_J, VIM_OP_GT_K,
    VIM_OP_DD, VIM_OP_DW, VIM_OP_DB, VIM_OP_DE, VIM_OP_DJ, VIM_OP_DK,
    VIM_OP_DL, VIM_OP_D0, VIM_OP_DDOL, VIM_OP_DG, VIM_OP_DGG, VIM_OP_DG_OR_GG,
    VIM_OP_CC, VIM_OP_CW, VIM_OP_CB, VIM_OP_CE, VIM_OP_CJ, VIM_OP_CK,
    VIM_OP_CL, VIM_OP_C0, VIM_OP_CDOL, VIM_OP_CG, VIM_OP_CGG, VIM_OP_CG_OR_GG,
    VIM_OP_YY, VIM_OP_YW, VIM_OP_YB, VIM_OP_YE, VIM_OP_YJ, VIM_OP_YK,
    VIM_OP_YL, VIM_OP_Y0, VIM_OP_YDOL, VIM_OP_YG, VIM_OP_YGG, VIM_OP_YG_OR_GG,
    VIM_V, VIM_VLINE,
    VIM_VIS_D, VIM_VIS_X, VIM_VIS_Y, VIM_VIS_C, VIM_VIS_S, VIM_VIS_P,
    VIM_VIS_H, VIM_VIS_J, VIM_VIS_K, VIM_VIS_L,
    VIM_VIS_W, VIM_VIS_B, VIM_VIS_E,
    VIM_VIS_0, VIM_VIS_CARET, VIM_VIS_DOL,
    VIM_VIS_G, VIM_VIS_GG,
    VIM_CTRL_F, VIM_CTRL_B,
    VIM_H, VIM_J, VIM_K, VIM_L,          /* 归一化内部值（README §4.5） */
    VIM_TOGGLE, VIM_PASSTHRU,
    VIM_1, VIM_2, VIM_3, VIM_4, VIM_5, VIM_6, VIM_7, VIM_8, VIM_9,
    /* 键盘自身/测试夹具专用（不经过 vim 执行层） */
    KC_BATT = 0x7D00, KC_BLE1, KC_BLE2, KC_BLE3, KC_24G,
    KC_SLEEP, KC_WAKE, KC_USB, KC_EEPROM_RESET, KC_BOOTLOADER,
    TEST_TRIGGER
};

#define IS_VIM_KEYCODE(kc) ((kc) >= VIM_I && (kc) <= VIM_9)

/* ------------------------------------------------------------------ */
/* QMK 记录类型                                                       */
/* ------------------------------------------------------------------ */
typedef struct { uint8_t row, col; } keypos_t;
typedef struct { keypos_t key; bool pressed; uint16_t time; } keyevent_t;
typedef struct { keyevent_t event; } keyrecord_t;
typedef uint32_t layer_state_t;

extern layer_state_t layer_state;
extern uint8_t default_layer_state;

/* ------------------------------------------------------------------ */
/* 宿主帧                                                             */
/* ------------------------------------------------------------------ */
typedef struct {
    uint8_t  mods;
    uint16_t keys[6];
} frame_t;

void host_reset(void);              /* 清空帧记录、当前报告、时间 */
void host_clear_frames(void);       /* 只清帧记录 */
int  host_frame_count(void);
const frame_t *host_frame(int index);
uint8_t host_current_mods(void);
int  host_held_key_count(void);
bool host_key_held(uint16_t kc);
uint32_t host_now_ms(void);

/* ------------------------------------------------------------------ */
/* QMK 宿主动作（被测实现调用）                                       */
/* ------------------------------------------------------------------ */
uint8_t get_mods(void);
void clear_mods(void);              /* 只改状态，不出帧（见文件头约定） */
void set_mods(uint8_t mods);       /* 只改状态，不出帧 */
void register_mods(uint8_t mods);
void unregister_mods(uint8_t mods);
void add_mods(uint8_t mods);
void del_mods(uint8_t mods);

void add_key(uint16_t kc);
void del_key(uint16_t kc);
void send_keyboard_report(void);
void register_code(uint16_t kc);
void unregister_code(uint16_t kc);
void tap_code16(uint16_t kc);

uint32_t timer_read32(void);
uint32_t timer_elapsed32(uint32_t start);
uint16_t timer_read(void);
void wait_ms(uint32_t ms);
uint32_t test_wait_ms_count(void);

/* ------------------------------------------------------------------ */
/* 层 API（QMK 语义）                                                 */
/* ------------------------------------------------------------------ */
void layer_move(uint8_t layer);
void layer_on(uint8_t layer);
void layer_off(uint8_t layer);
void layer_clear(void);
uint16_t keymap_key_to_keycode(uint8_t layer, keypos_t pos);
uint16_t keymap_key_to_keycode_at(uint8_t layer, uint8_t row, uint8_t col);

/* ------------------------------------------------------------------ */
/* 测试注入/观察接口                                                  */
/* ------------------------------------------------------------------ */
void test_init(void);                 /* 复位夹具 + 调 keyboard_post_init_user */
void test_press(int pos);
void test_release(int pos);
void test_tap(int pos);
void test_press_keycode(uint16_t kc);
void test_release_keycode(uint16_t kc);
void test_tap_keycode(uint16_t kc);
void test_advance_ms(uint32_t ms);
void test_set_time(uint32_t ms);
uint32_t test_time_ms(void);
int  test_mode(void);                 /* 当前模式层号；无法判定时 -1 */
bool test_layer_active(uint8_t layer);
const char *kc_name(uint16_t kc);
const char *layer_name(int layer);

/* ------------------------------------------------------------------ */
/* 被测实现的可覆盖符号（weak 默认在 stub/qmk.c）                     */
/* ------------------------------------------------------------------ */
bool process_record_user(uint16_t keycode, keyrecord_t *record);
void matrix_scan_user(void);
void keyboard_post_init_user(void);

#endif /* QMK_STUB_H */
