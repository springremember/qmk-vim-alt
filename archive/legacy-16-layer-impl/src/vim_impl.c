/* impl.c — qmk-vim-fn 16 层方案实现（按 README + TESTING-v3 裁决层）
 *
 * 只依赖 stub/qmk.h 暴露的最小 QMK 接口。
 * 提供 weak 符号的强定义：vim_cfg / keymaps / process_record_user /
 * matrix_scan_user / keyboard_post_init_user。
 */
#include "stub/qmk.h"

#include <string.h>

/* 头文件未定义、仅本实现内部使用的键码（不会到达宿主） */
#define VIMK_UP_HOME 0x7F00u
#define VIMK_FIND    0x7F01u

/* ------------------------------------------------------------------ */
/* 配置                                                               */
/* ------------------------------------------------------------------ */
/* 16 层编号的唯一来源。
 *
 * C 的静态初始化器不能引用 `vim_cfg` 的成员（const struct 不是 ICE），所以
 * vim_cfg 和 keymaps 里的层键统一引用这组枚举，而不是散落的 0..15。
 * 改层号：改这里的值；keymaps 用 [VIM_LAYER_*] designator，行会自动归位。
 * 这里把 FN 放在最高层 15：QMK 按层号从高到低解析，Fn 必须高于
 * NORMAL_SHIFT(6)/VISUAL_SHIFT(7)，Fn 层按键才能优先且由键盘原生处理。
 */
enum {
    VIM_LAYER_BASE = 0,
    VIM_LAYER_NORMAL = 1,
    VIM_LAYER_VISUAL = 2,
    VIM_LAYER_VISUAL_LINE = 3,
    VIM_LAYER_MOUSE = 4,
    VIM_LAYER_Z = 5,
    VIM_LAYER_NORMAL_SHIFT = 6,
    VIM_LAYER_VISUAL_SHIFT = 7,
    VIM_LAYER_NORMAL_CTRL = 8,
    VIM_LAYER_CAPS_HOLD = 9,
    VIM_LAYER_G = 10,
    VIM_LAYER_DELETE_OP = 11,
    VIM_LAYER_CHANGE_OP = 12,
    VIM_LAYER_YANK_OP = 13,
    VIM_LAYER_INDENT = 14,
    VIM_LAYER_FN = 15,
};

const vim_cfg_t vim_cfg = {
    .base_layer = VIM_LAYER_BASE,
    .normal_layer = VIM_LAYER_NORMAL,
    .visual_layer = VIM_LAYER_VISUAL,
    .visual_line_layer = VIM_LAYER_VISUAL_LINE,
    .mouse_layer = VIM_LAYER_MOUSE,
    .fn_layer = VIM_LAYER_FN,
    .normal_shift_layer = VIM_LAYER_NORMAL_SHIFT,
    .visual_shift_layer = VIM_LAYER_VISUAL_SHIFT,
    .normal_ctrl_layer = VIM_LAYER_NORMAL_CTRL,
    .caps_hold_layer = VIM_LAYER_CAPS_HOLD,
    .g_layer = VIM_LAYER_G,
    .delete_op_layer = VIM_LAYER_DELETE_OP,
    .change_op_layer = VIM_LAYER_CHANGE_OP,
    .yank_op_layer = VIM_LAYER_YANK_OP,
    .indent_layer = VIM_LAYER_INDENT,
    .z_layer = VIM_LAYER_Z,
};

/* keymap 表：编译期常量，链接后位于 .rodata（不再有构造期 memset/memcpy）。
 *
 * 必须是**外部链接**的 const（不能加 static）：stub/qmk.h 以
 * `extern const uint16_t keymaps[16][1][96]` 声明该表，夹具的
 * keymap_key_to_keycode_at() 与按层解析都读这个符号。加 static 会让
 * 夹具里的 weak 空表生效（实测 0/360）。
 *
 * 由 tools/dump_keymaps.c 从原 keymaps_build() 的输出生成：普通键为数值，
 * 层键写成 TO/MO/LM(VIM_LAYER_*)，数组下标也用 [VIM_LAYER_*] 指定，
 * 改层号枚举时行会自动归位。改键位需改生成工具后重新 dump，不要手改。
 */
const uint16_t keymaps[16][MATRIX_ROWS][MATRIX_COLS] = {
    [VIM_LAYER_BASE] = { /* BASE (vim_cfg.base_layer) */
        {
            0x0004, 0x0005, 0x0006, 0x0007, 0x0008, 0x0009, 0x000A, 0x000B, 0x000C, 0x000D, 0x000E, 0x000F,
            0x0010, 0x0011, 0x0012, 0x0013, 0x0014, 0x0015, 0x0016, 0x0017, 0x0018, 0x0019, 0x001A, 0x001B,
            0x001C, 0x001D, 0x001E, 0x001F, 0x0020, 0x0021, 0x0022, 0x0023, 0x0024, 0x0025, 0x0026, 0x0027,
            0x0029, 0x0028, 0x002C, 0x002A, 0x002B, 0x002D, 0x002E, 0x002F, 0x0030, 0x0031, 0x0033, 0x0034,
            0x0035, 0x0036, 0x0037, 0x0038, 0x0039, 0x003A, 0x003B, 0x003C, 0x003D, 0x003E, 0x003F, 0x0040,
            0x0041, 0x0042, 0x0043, 0x0044, 0x0045, 0x004A, 0x004D, 0x004B, 0x004E, 0x004C, 0x0050, 0x004F,
            0x0052, 0x0051, 0x00E0, 0x00E1, 0x00E2, 0x00E3, 0x00E4, 0x00E5, 0x00E6, 0x00E7, MO(VIM_LAYER_FN), 0x0000,
            0x7D00, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        },
    },
    [VIM_LAYER_NORMAL] = { /* NORMAL (vim_cfg.normal_layer) */
        {
            0x7E01, 0x7E07, TO(VIM_LAYER_CHANGE_OP), TO(VIM_LAYER_DELETE_OP), 0x7E08, 0x0000, TO(VIM_LAYER_G), 0x0050, 0x7E00, 0x0051, 0x0052, 0x004F,
            0x0000, 0x0000, 0x7E02, 0x7E03, 0x0000, 0x0000, 0x7E05, 0x0000, 0x7E04, 0x7E4A, 0x7E06, 0x7E09,
            TO(VIM_LAYER_YANK_OP), 0x0000, 0x7E66, 0x7E67, 0x7E68, 0x7E69, 0x7E6A, 0x7E6B, 0x7E6C, 0x7E6D, 0x7E6E, 0x004A,
            0x0029, 0x0028, 0x004F, 0x0050, 0x002B, 0x7F00, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
            0x0000, 0x0000, 0x0000, 0x7F01, 0x0000, 0x003A, 0x003B, 0x003C, 0x003D, 0x003E, 0x003F, 0x0040,
            0x0041, 0x0042, 0x0043, 0x0044, 0x0045, 0x004A, 0x004D, 0x004B, 0x004E, 0x004C, 0x0050, 0x004F,
            0x0052, 0x0051, LM(VIM_LAYER_NORMAL_CTRL, MOD_BIT_LCTRL), LM(VIM_LAYER_NORMAL_SHIFT, MOD_BIT_LSFT), 0x00E2, 0x00E3, 0x00E4, 0x0000, 0x0000, 0x00E7, MO(VIM_LAYER_FN), 0x0000,
            0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        },
    },
    [VIM_LAYER_VISUAL] = { /* VISUAL (vim_cfg.visual_layer) */
        {
            0x0000, 0x7E57, 0x7E4F, 0x7E4C, 0x7E58, 0x0000, TO(VIM_LAYER_G), 0x7E52, 0x0000, 0x7E53, 0x7E54, 0x7E55,
            0x0000, 0x0000, 0x0000, 0x7E51, 0x0000, 0x0000, 0x7E50, 0x0000, 0x0000, 0x0000, 0x7E56, 0x7E4D,
            0x7E4E, 0x0000, 0x7E66, 0x7E67, 0x7E68, 0x7E69, 0x7E6A, 0x7E6B, 0x7E6C, 0x7E6D, 0x7E6E, 0x7E59,
            0x0029, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
            0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
            0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
            0x0000, 0x0000, 0x0000, LM(VIM_LAYER_VISUAL_SHIFT, MOD_BIT_LSFT), 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, MO(VIM_LAYER_FN), 0x0000,
            0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        },
    },
    [VIM_LAYER_VISUAL_LINE] = { /* VISUAL_LINE (vim_cfg.visual_line_layer) */
        {
            0x0000, 0x7E57, 0x7E4F, 0x7E4C, 0x7E58, 0x0000, TO(VIM_LAYER_G), 0x0000, 0x0000, 0x7E53, 0x7E54, 0x0000,
            0x0000, 0x0000, 0x0000, 0x7E51, 0x0000, 0x0000, 0x7E50, 0x0000, 0x0000, TO(VIM_LAYER_VISUAL), 0x7E56, 0x7E4D,
            0x7E4E, 0x0000, 0x7E66, 0x7E67, 0x7E68, 0x7E69, 0x7E6A, 0x7E6B, 0x7E6C, 0x7E6D, 0x7E6E, 0x0000,
            0x0029, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
            0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
            0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
            0x0000, 0x0000, 0x0000, LM(VIM_LAYER_VISUAL_SHIFT, MOD_BIT_LSFT), 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, MO(VIM_LAYER_FN), 0x0000,
            0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        },
    },
    [VIM_LAYER_MOUSE] = { /* MOUSE (vim_cfg.mouse_layer) */
        {
            0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x7C00, 0x0000, 0x7C02, 0x7C03, 0x7C01,
            0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
            0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
            0x0000, 0x7C05, 0x7C04, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
            0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
            0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
            0x7C06, 0x7C07, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
            0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        },
    },
    [VIM_LAYER_FN] = { /* FN (vim_cfg.fn_layer) */
        {
            0x0000, 0x0000, 0x0000, 0x0000, 0x7D03, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x7D05,
            0x0000, 0x0000, 0x0000, 0x0000, 0x7D01, 0x7D04, 0x0000, 0x7D07, 0x0000, 0x0000, 0x7D02, 0x0000,
            0x0000, 0x0000, 0x003A, 0x003B, 0x003C, 0x003D, 0x003E, 0x003F, 0x0040, 0x0041, 0x0042, 0x0043,
            0x0000, 0x0000, 0x7D00, 0x0000, 0x0000, 0x0044, 0x0045, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
            0x0000, 0x0000, 0x0000, 0x0000, 0x7E64, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
            0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x7C10, 0x7C11,
            0x7C12, 0x7C13, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, MO(VIM_LAYER_FN), 0x7D06,
            0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        },
    },
    [VIM_LAYER_NORMAL_SHIFT] = { /* NORMAL_SHIFT (vim_cfg.normal_shift_layer) */
        {
            0x7E15, 0x7E0E, 0x7E0B, 0x7E0A, 0x7E0F, 0x0000, 0x7E12, 0x0000, 0x7E14, 0x7E10, 0x0000, 0x0000,
            0x0000, 0x0000, 0x7E16, 0x7E13, 0x0000, 0x0000, 0x7E11, 0x0000, 0x0000, 0x7E4B, 0x7E0D, 0x7E17,
            0x7E0C, TO(VIM_LAYER_Z), 0x0000, 0x0000, 0x0000, 0x7E18, 0x0000, 0x7E19, 0x0000, 0x0000, 0x0000, 0x0000,
            0x0001, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x7E1A, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
            0x0000, TO(VIM_LAYER_INDENT), TO(VIM_LAYER_INDENT), 0x0000, 0x0000, 0x003A, 0x003B, 0x003C, 0x003D, 0x003E, 0x003F, 0x0040,
            0x0041, 0x0042, 0x0043, 0x0044, 0x0045, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
            0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, MO(VIM_LAYER_FN), 0x0000,
            0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        },
    },
    [VIM_LAYER_VISUAL_SHIFT] = { /* VISUAL_SHIFT (vim_cfg.visual_shift_layer) */
        {
            0x0000, 0x0000, 0x7E0B, 0x7E0A, 0x0000, 0x0000, 0x7E5C, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
            0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x7E4B, 0x0000, 0x0000,
            0x7E4E, 0x0000, 0x0000, 0x0000, 0x0000, 0x7E5B, 0x0000, 0x7E5A, 0x0000, 0x0000, 0x0000, 0x0000,
            0x0001, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
            0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
            0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
            0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, MO(VIM_LAYER_FN), 0x0000,
            0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        },
    },
    [VIM_LAYER_NORMAL_CTRL] = { /* NORMAL_CTRL (vim_cfg.normal_ctrl_layer) */
        {
            0x0004, 0x7E5F, 0x0006, 0x0007, 0x0008, 0x7E5E, 0x000A, 0x000B, 0x000C, 0x000D, 0x000E, 0x000F,
            0x0010, 0x0011, 0x0012, 0x0013, 0x0014, 0x0015, 0x0016, 0x0017, 0x0018, 0x0019, 0x001A, 0x001B,
            0x001C, 0x001D, 0x001E, 0x001F, 0x0020, 0x0021, 0x0022, 0x0023, 0x0024, 0x0025, 0x0026, 0x0027,
            0x0029, 0x0028, 0x002C, 0x002A, 0x002B, 0x002D, 0x002E, 0x002F, 0x0030, 0x0031, 0x0033, 0x0034,
            0x0035, 0x0036, 0x0037, 0x0038, 0x0039, 0x003A, 0x003B, 0x003C, 0x003D, 0x003E, 0x003F, 0x0040,
            0x0041, 0x0042, 0x0043, 0x0044, 0x0045, 0x004A, 0x004D, 0x004B, 0x004E, 0x004C, 0x0050, 0x004F,
            0x0052, 0x0051, 0x00E0, 0x00E1, 0x00E2, 0x00E3, 0x00E4, 0x00E5, 0x00E6, 0x00E7, MO(VIM_LAYER_FN), 0x0000,
            0x7D00, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        },
    },
    [VIM_LAYER_CAPS_HOLD] = { /* CAPS_HOLD (vim_cfg.caps_hold_layer) */
        {
            0x0004, 0x0005, 0x0006, 0x0007, 0x0008, 0x0009, 0x000A, 0x000B, 0x000C, 0x000D, 0x000E, 0x000F,
            0x0010, 0x0011, 0x0012, 0x0013, 0x0014, 0x0015, 0x0016, 0x0017, 0x0018, 0x0019, 0x001A, 0x001B,
            0x001C, 0x001D, 0x001E, 0x001F, 0x0020, 0x0021, 0x0022, 0x0023, 0x0024, 0x0025, 0x0026, 0x0027,
            0x0029, 0x0028, 0x002C, 0x002A, 0x002B, 0x002D, 0x002E, 0x002F, 0x0030, 0x0031, 0x0033, 0x0034,
            0x0035, 0x0036, 0x0037, 0x0038, 0x0039, 0x003A, 0x003B, 0x003C, 0x003D, 0x003E, 0x003F, 0x0040,
            0x0041, 0x0042, 0x0043, 0x0044, 0x0045, 0x004A, 0x004D, 0x004B, 0x004E, 0x004C, 0x0050, 0x004F,
            0x0052, 0x0051, 0x00E0, 0x00E1, 0x00E2, 0x00E3, 0x00E4, 0x00E5, 0x00E6, 0x00E7, MO(VIM_LAYER_FN), 0x0000,
            0x7D00, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        },
    },
    [VIM_LAYER_G] = { /* G (vim_cfg.g_layer) */
        {
            0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E1B, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65,
            0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65,
            0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65,
            0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65,
            0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65,
            0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65,
            0x7E65, 0x7E65, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x7E65, 0x7E65,
            0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65,
        },
    },
    [VIM_LAYER_DELETE_OP] = { /* D_OP (vim_cfg.delete_op_layer) */
        {
            0x7E65, 0x7E28, 0x7E65, 0x7E26, 0x7E29, 0x7E65, 0x7E31, 0x7E65, 0x7E65, 0x7E2A, 0x7E2B, 0x7E2C,
            0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E27, 0x7E65,
            0x7E65, 0x7E65, 0x0000, 0x0000, 0x0000, 0x7E2E, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x7E2D,
            0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65,
            0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65,
            0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E28, 0x7E2C,
            0x7E2B, 0x7E2A, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x7E65, 0x7E65,
            0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65,
        },
    },
    [VIM_LAYER_CHANGE_OP] = { /* C_OP (vim_cfg.change_op_layer) */
        {
            0x7E65, 0x7E34, 0x7E32, 0x7E65, 0x7E35, 0x7E65, 0x7E3D, 0x7E65, 0x7E65, 0x7E36, 0x7E37, 0x7E38,
            0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E33, 0x7E65,
            0x7E65, 0x7E65, 0x0000, 0x0000, 0x0000, 0x7E3A, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x7E39,
            0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65,
            0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65,
            0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E34, 0x7E38,
            0x7E37, 0x7E36, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x7E65, 0x7E65,
            0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65,
        },
    },
    [VIM_LAYER_YANK_OP] = { /* Y_OP (vim_cfg.yank_op_layer) */
        {
            0x7E65, 0x7E40, 0x7E65, 0x7E65, 0x7E41, 0x7E65, 0x7E49, 0x7E65, 0x7E65, 0x7E42, 0x7E43, 0x7E44,
            0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E3F, 0x7E65,
            0x7E3E, 0x7E65, 0x0000, 0x0000, 0x0000, 0x7E46, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x7E45,
            0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65,
            0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65,
            0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E40, 0x7E44,
            0x7E43, 0x7E42, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x7E65, 0x7E65,
            0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65,
        },
    },
    [VIM_LAYER_INDENT] = { /* INDENT (vim_cfg.indent_layer) */
        {
            0x7E65, 0x7E22, 0x7E65, 0x7E65, 0x7E23, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E24, 0x7E25, 0x7E65,
            0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E21, 0x7E65,
            0x7E65, 0x7E65, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
            0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65,
            0x7E65, 0x7E20, 0x7E1F, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65,
            0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65,
            0x7E65, 0x7E65, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x7E65, 0x7E65,
            0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65,
        },
    },
    [VIM_LAYER_Z] = { /* Z_OP (vim_cfg.z_layer) */
        {
            0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65,
            0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65,
            0x7E65, 0x7E1E, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
            0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65,
            0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65,
            0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65,
            0x7E65, 0x7E65, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x7E65, 0x7E65,
            0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65, 0x7E65,
        },
    },
};

/* ------------------------------------------------------------------ */
/* 模式                                                               */
/* ------------------------------------------------------------------ */
enum {
    M_BASE = 0,
    M_NORMAL,
    M_VISUAL,
    M_VLINE,
    M_MOUSE,
    M_FN,
    M_G,
    M_DOP,
    M_COP,
    M_YOP,
    M_INDENT,
    M_ZOP,
    M_NONE = 0xFF,
};

static int cur_mode(void) {
    if (layer_state & ((layer_state_t)1u << vim_cfg.fn_layer)) return M_FN;
    if (layer_state & ((layer_state_t)1u << vim_cfg.mouse_layer)) return M_MOUSE;
    if (layer_state & ((layer_state_t)1u << vim_cfg.visual_line_layer)) return M_VLINE;
    if (layer_state & ((layer_state_t)1u << vim_cfg.visual_layer)) return M_VISUAL;
    if (layer_state & ((layer_state_t)1u << vim_cfg.normal_layer)) return M_NORMAL;
    if (layer_state & ((layer_state_t)1u << vim_cfg.base_layer)) return M_BASE;
    if (layer_state & ((layer_state_t)1u << vim_cfg.g_layer)) return M_G;
    if (layer_state & ((layer_state_t)1u << vim_cfg.delete_op_layer)) return M_DOP;
    if (layer_state & ((layer_state_t)1u << vim_cfg.change_op_layer)) return M_COP;
    if (layer_state & ((layer_state_t)1u << vim_cfg.yank_op_layer)) return M_YOP;
    if (layer_state & ((layer_state_t)1u << vim_cfg.indent_layer)) return M_INDENT;
    if (layer_state & ((layer_state_t)1u << vim_cfg.z_layer)) return M_ZOP;
    return M_NONE;
}

static uint8_t mode_layer(int mode) {
    switch (mode) {
        case M_BASE: return vim_cfg.base_layer;
        case M_NORMAL: return vim_cfg.normal_layer;
        case M_VISUAL: return vim_cfg.visual_layer;
        case M_VLINE: return vim_cfg.visual_line_layer;
        case M_MOUSE: return vim_cfg.mouse_layer;
        case M_FN: return vim_cfg.fn_layer;
        case M_G: return vim_cfg.g_layer;
        case M_DOP: return vim_cfg.delete_op_layer;
        case M_COP: return vim_cfg.change_op_layer;
        case M_YOP: return vim_cfg.yank_op_layer;
        case M_INDENT: return vim_cfg.indent_layer;
        case M_ZOP: return vim_cfg.z_layer;
        default: return vim_cfg.base_layer;
    }
}

/* ------------------------------------------------------------------ */
/* 状态                                                               */
/* ------------------------------------------------------------------ */
static bool vim_on;

static uint8_t shadow_mods;      /* 物理修饰影子（MOD_BIT_*） */
static uint8_t count;            /* 单数字计数，0 = 无 */
static uint8_t last_yank_kind;   /* 0 = 字符级，1 = 行级 */

static bool esc_down;
static uint32_t esc_t;
static uint8_t esc_mode;
static uint8_t esc_shift;        /* bit0 左 Shift，bit1 右 Shift */

static bool caps_down;

static bool ralt_down;
static bool ralt_sent;
static uint32_t ralt_t;
static uint8_t mouse_ret_layer;

static bool rshift_held;
static bool lazy_shift_pos[MATRIX_COLS];

static uint8_t g_origin;         /* G 层来源模式 */
static bool op_g_wait;           /* 操作符层已按一次 g */

static bool replay_active[MATRIX_COLS];
static uint16_t replay_kc[MATRIX_COLS];

/* 消费栈：按下被吞时记物理位置（README §4.2） */
#define CONSUME_MAX 8
static uint8_t consume_pos[CONSUME_MAX];
static uint8_t consume_n;

/* 插入录制（3i / 3a 等） */
#define REC_MAX 64
typedef struct {
    uint16_t kc;
    uint8_t mods;
} rec_key_t;
static bool ins_active;
static uint8_t ins_kind;         /* 'i','a','o','I','A','O','s','c','S','e' */
static uint8_t ins_count;
static uint16_t ins_chars;
static bool rec_ovf;
static uint8_t rec_n;
static rec_key_t rec_buf[REC_MAX];

static bool vline_down;         /* 行选：最近一次扩展方向向下 */

static bool grace_active;
static uint32_t grace_start;

/* ------------------------------------------------------------------ */
/* 发键原语（§4.1：序列内清物理修饰，序列结束静默恢复，恢复不出帧）   */
/* ------------------------------------------------------------------ */
static uint8_t emit_saved_mods;
static uint8_t emit_depth;

static void emit_begin(void) {
    if (emit_depth++ == 0) {
        emit_saved_mods = get_mods();   /* 物理修饰快照 */
        clear_mods();
    }
}

static void emit_end(void) {
    if (emit_depth && --emit_depth == 0) {
        set_mods(emit_saved_mods);      /* 静默恢复：不 send，故不产生帧 */
    }
}

static void emit_tap(uint16_t kc) {
    emit_begin();
    tap_code16(kc);
    emit_end();
}

static void emit_tap_n(uint16_t kc, uint8_t n) {
    for (uint8_t i = 0; i < n; i++) emit_tap(kc);
}

static void emit_chord(uint8_t mods, uint16_t kc) {
    emit_begin();
    if (mods) add_mods(mods);
    add_key(kc);
    send_keyboard_report();
    del_key(kc);
    clear_mods();
    send_keyboard_report();
    emit_end();
}

static void emit_chord_n(uint8_t mods, uint16_t kc, uint8_t n) {
    for (uint8_t i = 0; i < n; i++) emit_chord(mods, kc);
}

static void hold_begin(uint8_t mods) {
    emit_begin();
    if (mods) add_mods(mods);
}

static void hold_emit(uint16_t kc) {
    add_key(kc);
    send_keyboard_report();
    del_key(kc);
    send_keyboard_report();
}

static void hold_end(void) {
    clear_mods();
    emit_end();
}

/* Alt/GUI + count 的方向键连发：使用当前物理修饰，不经过 emit_begin/end
 * 的清零路径，保证每一帧都带按住的修饰。 */
static void emit_tap_keep_mods_n(uint16_t kc, uint8_t n) {
    for (uint8_t i = 0; i < n; i++) {
        add_key(kc);
        send_keyboard_report();
        del_key(kc);
        send_keyboard_report();
    }
}

/* ------------------------------------------------------------------ */
/* 消费栈                                                             */
/* ------------------------------------------------------------------ */
static void consume_push(uint8_t pos, uint16_t kc) {
    (void)kc;   /* 消费栈只按物理位置匹配（README §4.2） */
    if (consume_n >= CONSUME_MAX) return;   /* 满则不压，宁可多放行一个松开 */
    consume_pos[consume_n++] = pos;
}

static int consume_find(uint8_t pos) {
    for (int i = consume_n - 1; i >= 0; i--)
        if (consume_pos[i] == pos) return i;
    return -1;
}

static void consume_remove(int idx) {
    for (int i = idx; i + 1 < consume_n; i++) consume_pos[i] = consume_pos[i + 1];
    consume_n--;
}

/* ------------------------------------------------------------------ */
/* 影子                                                               */
/* ------------------------------------------------------------------ */
static uint8_t phys_mod_bit(uint8_t pos) {
    switch (pos) {
        case POS_LCTL: return MOD_BIT_LCTRL;
        case POS_LSFT: return MOD_BIT_LSFT;
        case POS_LALT: return MOD_BIT_LALT;
        case POS_LGUI: return MOD_BIT_LGUI;
        case POS_RCTL: return MOD_BIT_RCTRL;
        case POS_RSFT: return MOD_BIT_RSFT;
        case POS_RALT: return MOD_BIT_RALT;
        case POS_RGUI: return MOD_BIT_RGUI;
        default: return 0;
    }
}

/* ------------------------------------------------------------------ */
/* 键表解析                                                           */
/* ------------------------------------------------------------------ */
static uint16_t base_at(uint8_t pos) { return keymaps[vim_cfg.base_layer][0][pos]; }

static uint16_t resolve_layer_at(uint8_t layer, uint8_t pos) {
    uint16_t kc = keymaps[layer][0][pos];
    if (kc == KC_TRNS) kc = base_at(pos);
    return kc;
}

/* ------------------------------------------------------------------ */
/* 默认动作（用于“回原模式重新识别”，替身 execute_keycode 的子集）     */
/* ------------------------------------------------------------------ */
static void dispatch_press(uint16_t kc);
static void dispatch_release(uint16_t kc);

static void dispatch_press(uint16_t kc) {
    if (kc == KC_NO || kc == KC_TRNS) return;

    if (kc == TO(vim_cfg.g_layer)) {
        g_origin = (uint8_t)cur_mode();
        layer_move((uint8_t)(kc & 0x1F));
        return;
    }
    if (IS_QK_TO(kc)) { layer_move((uint8_t)(kc & 0x1F)); return; }
    if (IS_QK_MOMENTARY(kc) || IS_QK_OSL(kc)) { layer_on((uint8_t)(kc & 0x1F)); return; }
    if (IS_QK_LAYER_MOD(kc)) {
        layer_on((uint8_t)((kc >> 5) & 0x0Fu));
        register_mods((uint8_t)(kc & 0x1Fu));
        return;
    }
    if (IS_QK_LAYER_TAP(kc)) { layer_on((uint8_t)((kc >> 8) & 0x0Fu)); return; }
    if (IS_QK_TOGGLE(kc)) {
        layer_state ^= ((layer_state_t)1u << (kc & 0x1F));
        return;
    }
    if (IS_MOD_KEYCODE(kc)) { register_code(kc); return; }
    if (kc >= 0x7D00) {
        if (kc == VIM_TOGGLE) {
            vim_on = !vim_on;
        } else if (IS_VIM_KEYCODE(kc)) {
            /* VIM 键的按下动作由 handle_vim_key 统一执行（见前向声明） */
            extern void impl_handle_vim_key(uint16_t kc);
            impl_handle_vim_key(kc);
        }
        return;
    }
    register_code(kc);
}

static void dispatch_release(uint16_t kc) {
    if (kc == KC_NO || kc == KC_TRNS) return;
    if (IS_QK_TO(kc)) return;
    if (IS_QK_MOMENTARY(kc) || IS_QK_OSL(kc)) { layer_off((uint8_t)(kc & 0x1F)); return; }
    if (IS_QK_LAYER_MOD(kc)) {
        layer_off((uint8_t)((kc >> 5) & 0x0Fu));
        unregister_mods((uint8_t)(kc & 0x1Fu));
        return;
    }
    if (IS_QK_LAYER_TAP(kc)) {
        layer_off((uint8_t)((kc >> 8) & 0x0Fu));
        return;
    }
    if (IS_QK_TOGGLE(kc)) return;
    if (IS_MOD_KEYCODE(kc)) { unregister_code(kc); return; }
    if (kc >= 0x7D00) return;
    unregister_code(kc);
}

static void redispatch_at(uint8_t layer, uint8_t pos) {
    uint16_t kc = resolve_layer_at(layer, pos);
    if (kc == VIM_PASSTHRU) {
        /* 从 G/操作符层退到鼠标后再退出：PASSTHRU 需要回 NORMAL 重新解析。
         * replay_kc 必须存最终键码，否则 release 无法配对。 */
        layer = vim_cfg.normal_layer;
        kc = resolve_layer_at(layer, pos);
        if (kc == VIM_PASSTHRU) kc = KC_NO;
    }
    layer_move(layer);
    replay_active[pos] = true;
    replay_kc[pos] = kc;
    dispatch_press(kc);
}

/* ------------------------------------------------------------------ */
/* 计数                                                               */
/* ------------------------------------------------------------------ */
static uint8_t take_count(void) {
    uint8_t n = count ? count : 1;
    count = 0;
    return n;
}

/* ------------------------------------------------------------------ */
/* 插入录制                                                           */
/* ------------------------------------------------------------------ */
/* README §3.3.6/§4.4：字符键 = 非修饰、非层键的键盘 HID 键。
 * 0x7C00 起是 QMK 的鼠标/媒体自定义码（0x7Cxx）与厂商/层专用码（0x7Dxx+），
 * 不属于键盘 HID 字符键，不计入 64 键录制和 D26 的“非空插入”判定。 */
static bool is_char_key(uint16_t kc) {
    if (kc == KC_NO || kc == KC_TRNS) return false;
    if (kc >= 0x7C00) return false;
    if (IS_MOD_KEYCODE(kc)) return false;
    if (IS_LAYER_KEY(kc)) return false;
    return true;
}

static void begin_insert(uint8_t kind, uint8_t n) {
    layer_move(vim_cfg.base_layer);
    ins_active = true;
    ins_kind = kind;
    ins_count = n ? n : 1;
    ins_chars = 0;
    rec_n = 0;
    rec_ovf = false;
    count = 0;
    op_g_wait = false;
    grace_active = false;
}

static void record_char(uint16_t kc) {
    ins_chars++;
    if (rec_n < REC_MAX) {
        rec_buf[rec_n].kc = kc;
        rec_buf[rec_n].mods = get_mods();   /* 保留 SFT/CTRL/ALT/GUI 全量修饰 */
        rec_n++;
    } else {
        rec_ovf = true;   /* 第 65 个字符键：不再重放 */
    }
}

static void replay_entry(uint8_t kind) {
    switch (kind) {
        case 'o':
            emit_tap(KC_END);
            emit_chord(MOD_BIT_LSFT, KC_ENT);
            break;
        case 'O':
            emit_tap(KC_HOME);
            emit_chord(MOD_BIT_LSFT, KC_ENT);
            emit_tap(KC_UP);
            break;
        default:
            break;
    }
}

static void insert_finish(void) {
    if (!ins_active) return;
    if (ins_count > 1 && !rec_ovf && rec_n > 0) {
        for (uint8_t r = 1; r < ins_count; r++) {
            if (ins_kind == 'o' || ins_kind == 'O') replay_entry(ins_kind);
            for (uint8_t i = 0; i < rec_n; i++)
                emit_chord(rec_buf[i].mods, rec_buf[i].kc);
        }
    }
    if (ins_chars > 0) {
        emit_tap(KC_LEFT);              /* 非空插入：补 1 个 Left */
    } else if (ins_kind == 'a' || ins_kind == 'A') {
        emit_tap(KC_LEFT);              /* a/A 空插入：补 1 个 Left */
    }
    ins_active = false;
}

/* ------------------------------------------------------------------ */
/* 模式切换辅助                                                       */
/* ------------------------------------------------------------------ */
static void clear_all_transient(void) {
    count = 0;
    op_g_wait = false;
    esc_down = false;
    caps_down = false;
    ralt_down = false;
    ralt_sent = false;
    rshift_held = false;
    memset(lazy_shift_pos, 0, sizeof(lazy_shift_pos));
    memset(replay_active, 0, sizeof(replay_active));
    consume_n = 0;
    ins_active = false;
    grace_active = false;
    shadow_mods = 0;
}

/* ------------------------------------------------------------------ */
/* 鼠标                                                               */
/* ------------------------------------------------------------------ */
static void mouse_enter_from(int mode) {
    mouse_ret_layer = mode_layer(mode);
    count = 0;                       /* §2.0.1：切到鼠标模式清零 count */
    layer_move(vim_cfg.mouse_layer);
}

static void mouse_exit_redispatch(uint8_t pos) {
    uint8_t layer = mouse_ret_layer;
    uint8_t pm = phys_mod_bit(pos);
    /* 操作符/G/缩进/Z 层的修饰格是 KC_NO；从鼠标退出时按非目标键规则
     * 回 NORMAL 重新识别。base/normal/visual 仍回进入前的层。 */
    if (pm && pm != MOD_BIT_LSFT && pm != MOD_BIT_RSFT &&
        (layer == vim_cfg.delete_op_layer || layer == vim_cfg.change_op_layer ||
         layer == vim_cfg.yank_op_layer || layer == vim_cfg.g_layer ||
         layer == vim_cfg.indent_layer || layer == vim_cfg.z_layer))
        layer = vim_cfg.normal_layer;
    redispatch_at(layer, pos);
}

/* ------------------------------------------------------------------ */
/* VIM 键执行                                                         */
/* ------------------------------------------------------------------ */
static void op_line_delete(uint8_t n) {
    emit_tap(KC_HOME);
    emit_tap(KC_HOME);
    hold_begin(MOD_BIT_LSFT);
    for (uint8_t i = 0; i + 1 < n; i++) hold_emit(KC_DOWN);
    hold_emit(KC_END);
    hold_emit(KC_RGHT);
    hold_end();
    emit_chord(MOD_BIT_LCTRL, KC_X);
}

static void op_line_yank(uint8_t n) {
    emit_tap(KC_HOME);
    emit_tap(KC_HOME);
    hold_begin(MOD_BIT_LSFT);
    for (uint8_t i = 0; i < n; i++) hold_emit(KC_DOWN);
    hold_end();
    emit_chord(MOD_BIT_LCTRL, KC_C);
    emit_tap(KC_ESC);
    emit_tap(KC_UP);
}

static void op_jl_select(uint16_t kc, uint8_t n) {
    emit_tap(KC_HOME);
    hold_begin(MOD_BIT_LSFT);
    for (uint8_t i = 0; i < n; i++) hold_emit(kc);
    hold_end();
}

static void do_d_upper(void) {
    uint8_t n = take_count();
    int m = cur_mode();
    if (m == M_VLINE) {
        emit_tap(KC_HOME);
        hold_begin(MOD_BIT_LSFT);
        hold_emit(KC_END);
        hold_emit(KC_RGHT);
        hold_end();
        emit_chord(MOD_BIT_LCTRL, KC_X);
        layer_move(vim_cfg.normal_layer);
        last_yank_kind = 1;
    } else if (m == M_VISUAL) {
        emit_chord(MOD_BIT_LSFT, KC_END);
        emit_chord(MOD_BIT_LCTRL, KC_X);
        layer_move(vim_cfg.normal_layer);
        last_yank_kind = 0;
    } else if (n > 1) {
        emit_tap(KC_HOME);
        hold_begin(MOD_BIT_LSFT);
        for (uint8_t i = 0; i + 1 < n; i++) hold_emit(KC_DOWN);
        hold_emit(KC_END);
        hold_emit(KC_RGHT);
        hold_end();
        emit_chord(MOD_BIT_LCTRL, KC_X);
        layer_move(vim_cfg.normal_layer);
        last_yank_kind = 1;
    } else {
        emit_chord(MOD_BIT_LSFT, KC_END);
        emit_chord(MOD_BIT_LCTRL, KC_X);
        layer_move(vim_cfg.normal_layer);
        last_yank_kind = 0;
    }
}

static void do_c_upper(void) {
    uint8_t n = take_count();
    int m = cur_mode();
    if (m == M_VLINE) {
        emit_tap(KC_HOME);
        hold_begin(MOD_BIT_LSFT);
        hold_emit(KC_END);
        hold_emit(KC_RGHT);
        hold_end();
        emit_chord(MOD_BIT_LCTRL, KC_X);
        emit_chord(MOD_BIT_LSFT, KC_ENT);
        emit_tap(KC_LEFT);
        begin_insert('c', 1);
        last_yank_kind = 1;
    } else if (m == M_VISUAL) {
        emit_chord(MOD_BIT_LSFT, KC_END);
        emit_chord(MOD_BIT_LCTRL, KC_X);
        begin_insert('c', 1);
        last_yank_kind = 0;
    } else if (n > 1) {
        emit_tap(KC_HOME);
        hold_begin(MOD_BIT_LSFT);
        for (uint8_t i = 0; i + 1 < n; i++) hold_emit(KC_DOWN);
        hold_emit(KC_END);
        hold_end();
        emit_chord(MOD_BIT_LCTRL, KC_X);
        begin_insert('c', 1);
        last_yank_kind = 1;
    } else {
        emit_chord(MOD_BIT_LSFT, KC_END);
        emit_chord(MOD_BIT_LCTRL, KC_X);
        begin_insert('c', 1);
        last_yank_kind = 0;
    }
}

static void do_y_upper(void) {
    uint8_t n = take_count();
    emit_tap(KC_HOME);
    emit_tap(KC_HOME);
    hold_begin(MOD_BIT_LSFT);
    for (uint8_t i = 0; i < n; i++) hold_emit(KC_DOWN);
    hold_end();
    emit_chord(MOD_BIT_LCTRL, KC_C);
    emit_tap(KC_ESC);
    emit_tap(KC_UP);
    layer_move(vim_cfg.normal_layer);
    last_yank_kind = 1;
}

static void do_s_upper(void) {
    uint8_t n = take_count();
    emit_tap(KC_HOME);
    emit_tap(KC_HOME);
    hold_begin(MOD_BIT_LSFT);
    if (n > 1) {
        for (uint8_t i = 0; i + 1 < n; i++) hold_emit(KC_DOWN);
    }
    hold_emit(KC_END);
    hold_emit(KC_RGHT);
    hold_end();
    emit_chord(MOD_BIT_LCTRL, KC_X);
    emit_chord(MOD_BIT_LSFT, KC_ENT);
    emit_tap(KC_LEFT);
    begin_insert('S', 1);
    last_yank_kind = 1;
}

/* 操作符（d/c/y）目标 */
static void op_d(int which, uint8_t n);
static void op_c(int which, uint8_t n);
static void op_y(int which, uint8_t n);

enum { W_DD, W_DW, W_DB, W_DE, W_DJ, W_DK, W_DL, W_D0, W_DDOL, W_DG, W_DGG,
       W_CC, W_CW, W_CB, W_CE, W_CJ, W_CK, W_CL, W_C0, W_CDOL, W_CG, W_CGG,
       W_YY, W_YW, W_YB, W_YE, W_YJ, W_YK, W_YL, W_Y0, W_YDOL, W_YG, W_YGG };

static void op_d(int which, uint8_t n) {
    switch (which) {
        case W_DD: op_line_delete(n); layer_move(vim_cfg.normal_layer); last_yank_kind = 1; break;
        case W_DW: emit_chord_n(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_RGHT, n); emit_chord(MOD_BIT_LCTRL, KC_X); layer_move(vim_cfg.normal_layer); last_yank_kind = 0; break;
        case W_DB: emit_chord_n(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_LEFT, n); emit_chord(MOD_BIT_LCTRL, KC_X); layer_move(vim_cfg.normal_layer); last_yank_kind = 0; break;
        case W_DE: emit_chord_n(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_RGHT, n); emit_chord(MOD_BIT_LCTRL, KC_X); layer_move(vim_cfg.normal_layer); last_yank_kind = 0; break;
        case W_DJ: op_jl_select(KC_DOWN, n); emit_chord(MOD_BIT_LCTRL, KC_X); layer_move(vim_cfg.normal_layer); last_yank_kind = 1; break;
        case W_DK: op_jl_select(KC_UP, n); emit_chord(MOD_BIT_LCTRL, KC_X); layer_move(vim_cfg.normal_layer); last_yank_kind = 1; break;
        case W_DL: hold_begin(MOD_BIT_LSFT); for (uint8_t i = 0; i < n; i++) hold_emit(KC_RGHT); hold_end(); emit_chord(MOD_BIT_LCTRL, KC_X); layer_move(vim_cfg.normal_layer); last_yank_kind = 0; break;
        case W_D0: emit_chord(MOD_BIT_LSFT, KC_HOME); emit_chord(MOD_BIT_LCTRL, KC_X); layer_move(vim_cfg.normal_layer); last_yank_kind = 0; break;
        case W_DDOL: emit_chord(MOD_BIT_LSFT, KC_END); emit_chord(MOD_BIT_LCTRL, KC_X); layer_move(vim_cfg.normal_layer); last_yank_kind = 0; break;
        case W_DG: emit_chord(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_END); emit_chord(MOD_BIT_LCTRL, KC_X); layer_move(vim_cfg.normal_layer); last_yank_kind = 1; break;
        case W_DGG: emit_chord(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_HOME); emit_chord(MOD_BIT_LCTRL, KC_X); layer_move(vim_cfg.normal_layer); last_yank_kind = 1; break;
        default: break;
    }
}

static void op_c(int which, uint8_t n) {
    switch (which) {
        case W_CC: op_line_delete(n); emit_chord(MOD_BIT_LSFT, KC_ENT); emit_tap(KC_LEFT); begin_insert('c', 1); last_yank_kind = 1; break;
        case W_CW: emit_chord_n(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_RGHT, n); emit_chord(MOD_BIT_LCTRL, KC_X); begin_insert('c', 1); last_yank_kind = 0; break;
        case W_CB: emit_chord_n(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_LEFT, n); emit_chord(MOD_BIT_LCTRL, KC_X); begin_insert('c', 1); last_yank_kind = 0; break;
        case W_CE: emit_chord_n(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_RGHT, n); emit_chord(MOD_BIT_LCTRL, KC_X); begin_insert('c', 1); last_yank_kind = 0; break;
        case W_CJ: op_jl_select(KC_DOWN, n); emit_chord(MOD_BIT_LCTRL, KC_X); begin_insert('c', 1); last_yank_kind = 1; break;
        case W_CK: op_jl_select(KC_UP, n); emit_chord(MOD_BIT_LCTRL, KC_X); begin_insert('c', 1); last_yank_kind = 1; break;
        case W_CL: hold_begin(MOD_BIT_LSFT); for (uint8_t i = 0; i < n; i++) hold_emit(KC_RGHT); hold_end(); emit_chord(MOD_BIT_LCTRL, KC_X); begin_insert('c', 1); last_yank_kind = 0; break;
        case W_C0: emit_chord(MOD_BIT_LSFT, KC_HOME); emit_chord(MOD_BIT_LCTRL, KC_X); begin_insert('c', 1); last_yank_kind = 0; break;
        case W_CDOL: emit_chord(MOD_BIT_LSFT, KC_END); emit_chord(MOD_BIT_LCTRL, KC_X); begin_insert('c', 1); last_yank_kind = 0; break;
        case W_CG: emit_chord(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_END); emit_chord(MOD_BIT_LCTRL, KC_X); begin_insert('c', 1); last_yank_kind = 1; break;
        case W_CGG: emit_chord(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_HOME); emit_chord(MOD_BIT_LCTRL, KC_X); begin_insert('c', 1); last_yank_kind = 1; break;
        default: break;
    }
}

static void op_y(int which, uint8_t n) {
    switch (which) {
        case W_YY: op_line_yank(n); layer_move(vim_cfg.normal_layer); last_yank_kind = 1; break;
        case W_YW: emit_chord_n(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_RGHT, n); emit_chord(MOD_BIT_LCTRL, KC_C); emit_tap(KC_ESC); layer_move(vim_cfg.normal_layer); last_yank_kind = 0; break;
        case W_YB: emit_chord_n(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_LEFT, n); emit_chord(MOD_BIT_LCTRL, KC_C); emit_tap(KC_ESC); layer_move(vim_cfg.normal_layer); last_yank_kind = 0; break;
        case W_YE: emit_chord_n(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_RGHT, n); emit_chord(MOD_BIT_LCTRL, KC_C); emit_tap(KC_ESC); layer_move(vim_cfg.normal_layer); last_yank_kind = 0; break;
        case W_YJ: op_jl_select(KC_DOWN, n); emit_chord(MOD_BIT_LCTRL, KC_C); emit_tap(KC_ESC); layer_move(vim_cfg.normal_layer); last_yank_kind = 1; break;
        case W_YK: op_jl_select(KC_UP, n); emit_chord(MOD_BIT_LCTRL, KC_C); emit_tap(KC_ESC); layer_move(vim_cfg.normal_layer); last_yank_kind = 1; break;
        case W_YL: hold_begin(MOD_BIT_LSFT); for (uint8_t i = 0; i < n; i++) hold_emit(KC_RGHT); hold_end(); emit_chord(MOD_BIT_LCTRL, KC_C); emit_tap(KC_ESC); layer_move(vim_cfg.normal_layer); last_yank_kind = 0; break;
        case W_Y0: emit_chord(MOD_BIT_LSFT, KC_HOME); emit_chord(MOD_BIT_LCTRL, KC_C); emit_tap(KC_ESC); layer_move(vim_cfg.normal_layer); last_yank_kind = 0; break;
        case W_YDOL: emit_chord(MOD_BIT_LSFT, KC_END); emit_chord(MOD_BIT_LCTRL, KC_C); emit_tap(KC_ESC); layer_move(vim_cfg.normal_layer); last_yank_kind = 0; break;
        case W_YG: emit_chord(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_END); emit_chord(MOD_BIT_LCTRL, KC_C); emit_tap(KC_ESC); layer_move(vim_cfg.normal_layer); last_yank_kind = 1; break;
        case W_YGG: emit_chord(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_HOME); emit_chord(MOD_BIT_LCTRL, KC_C); emit_tap(KC_ESC); layer_move(vim_cfg.normal_layer); last_yank_kind = 1; break;
        default: break;
    }
}

static void do_visual_move(uint16_t kc) {
    uint8_t n = take_count();
    int m = cur_mode();
    switch (kc) {
        case VIM_VIS_H:
            emit_chord_n(MOD_BIT_LSFT, KC_LEFT, n);
            if (m == M_VLINE) vline_down = false;
            break;
        case VIM_VIS_J:
            emit_chord_n(MOD_BIT_LSFT, KC_DOWN, n);
            if (m == M_VLINE) vline_down = true;
            break;
        case VIM_VIS_K:
            emit_chord_n(MOD_BIT_LSFT, KC_UP, n);
            if (m == M_VLINE) vline_down = false;
            break;
        case VIM_VIS_L:
            emit_chord_n(MOD_BIT_LSFT, KC_RGHT, n);
            if (m == M_VLINE) vline_down = true;
            break;
        case VIM_VIS_W:
            if (m == M_VLINE) { emit_chord_n(MOD_BIT_LSFT, KC_DOWN, n); vline_down = true; }
            else emit_chord_n(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_RGHT, n);
            break;
        case VIM_VIS_B:
            if (m == M_VLINE) { emit_chord_n(MOD_BIT_LSFT, KC_UP, n); vline_down = false; }
            else emit_chord_n(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_LEFT, n);
            break;
        case VIM_VIS_E:
            if (m == M_VLINE) { emit_chord_n(MOD_BIT_LSFT, KC_DOWN, n); vline_down = true; }
            else emit_chord_n(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_RGHT, n);
            break;
        case VIM_VIS_0:
            count = 0;
            emit_chord(MOD_BIT_LSFT, KC_HOME);
            break;
        case VIM_VIS_CARET:
            count = 0;
            if (m == M_VLINE) break;
            emit_chord(MOD_BIT_LSFT, KC_HOME);
            break;
        case VIM_VIS_DOL:
            count = 0;
            if (m == M_VLINE) break;
            emit_chord(MOD_BIT_LSFT, KC_END);
            break;
        case VIM_VIS_G:
            count = 0;
            emit_chord(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_END);
            break;
        case VIM_VIS_GG:
            count = 0;
            emit_chord(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_HOME);
            break;
        default:
            break;
    }
}

static void do_indent(uint16_t kc) {
    uint8_t n = take_count();
    switch (kc) {
        case VIM_OP_GT: emit_tap_n(KC_TAB, n); break;
        case VIM_OP_LT: emit_chord_n(MOD_BIT_LSFT, KC_TAB, n); break;
        case VIM_OP_GT_W: emit_chord_n(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_RGHT, n); emit_tap(KC_TAB); break;
        case VIM_OP_GT_B: emit_chord_n(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_LEFT, n); emit_tap(KC_TAB); break;
        case VIM_OP_GT_E: emit_chord_n(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_RGHT, n); emit_tap(KC_TAB); break;
        case VIM_OP_GT_J: op_jl_select(KC_DOWN, n); emit_tap_n(KC_TAB, n); break;
        case VIM_OP_GT_K: op_jl_select(KC_UP, n); emit_tap_n(KC_TAB, n); break;
        default: break;
    }
    layer_move(vim_cfg.normal_layer);
}

static void handle_vim_key(uint16_t kc) {
    int m = cur_mode();
    switch (kc) {
        /* --- 计数 --- */
        case VIM_1: case VIM_2: case VIM_3: case VIM_4: case VIM_5:
        case VIM_6: case VIM_7: case VIM_8: case VIM_9:
            count = (uint8_t)(kc - VIM_1 + 1);
            break;

        /* --- 移动（归一化码；正常由 KC_LEFT 等进入，这里兜底） --- */
        case VIM_H: { uint8_t n = take_count(); emit_tap_n(KC_LEFT, n); break; }
        case VIM_J: { uint8_t n = take_count(); emit_tap_n(KC_DOWN, n); break; }
        case VIM_K: { uint8_t n = take_count(); emit_tap_n(KC_UP, n); break; }
        case VIM_L: { uint8_t n = take_count(); emit_tap_n(KC_RGHT, n); break; }

        /* --- 单键命令 --- */
        case VIM_I: { uint8_t n = take_count(); begin_insert('i', n); break; }
        case VIM_A:
            { uint8_t n = take_count(); emit_tap(KC_RGHT); begin_insert('a', n); break; }
        case VIM_O:
            { uint8_t n = take_count(); emit_tap(KC_END); emit_chord(MOD_BIT_LSFT, KC_ENT); begin_insert('o', n); break; }
        case VIM_P: {
            count = 0;
            if (last_yank_kind == 1) {
                emit_tap(KC_END);
                emit_tap(KC_RGHT);
                emit_chord(MOD_BIT_LSFT, KC_ENT);
                emit_chord(MOD_BIT_LCTRL, KC_V);
            } else {
                emit_tap(KC_RGHT);
                emit_chord(MOD_BIT_LCTRL, KC_V);
            }
            break;
        }
        case VIM_P_UPPER: emit_chord(MOD_BIT_LCTRL, KC_V); count = 0; break;
        case VIM_U: { uint8_t n = take_count(); emit_chord_n(MOD_BIT_LCTRL, KC_Z, n); break; }
        case VIM_S: {
            uint8_t n = take_count();
            emit_chord_n(MOD_BIT_LSFT, KC_RGHT, n);
            emit_chord(MOD_BIT_LCTRL, KC_X);
            last_yank_kind = 0;
            begin_insert('s', 1);
            break;
        }
        case VIM_X: { uint8_t n = take_count(); emit_tap_n(KC_DEL, n); break; }
        case VIM_X_UPPER: { uint8_t n = take_count(); emit_tap_n(KC_BSPC, n); break; }
        case VIM_W: { uint8_t n = take_count(); emit_chord_n(MOD_BIT_LCTRL, KC_RGHT, n); break; }
        case VIM_B: { uint8_t n = take_count(); emit_chord_n(MOD_BIT_LCTRL, KC_LEFT, n); break; }
        case VIM_E: { uint8_t n = take_count(); emit_chord_n(MOD_BIT_LCTRL, KC_RGHT, n); break; }
        case VIM_DOLLAR: take_count(); emit_tap(KC_END); break;
        case VIM_CARET: take_count(); emit_tap(KC_HOME); break;
        case VIM_DOWN_HOME: take_count(); emit_tap(KC_DOWN); emit_tap(KC_HOME); break;

        /* --- 大写命令 --- */
        case VIM_D_UPPER: do_d_upper(); count = 0; break;
        case VIM_C_UPPER: do_c_upper(); count = 0; break;
        case VIM_Y_UPPER: do_y_upper(); count = 0; break;
        case VIM_S_UPPER: do_s_upper(); count = 0; break;
        case VIM_J_UPPER:
            count = 0;
            emit_tap(KC_END); emit_tap(KC_SPC); emit_tap(KC_DEL); emit_tap(KC_LEFT);
            break;
        case VIM_W_UPPER: { uint8_t n = take_count(); emit_chord_n(MOD_BIT_LCTRL, KC_RGHT, n); break; }
        case VIM_B_UPPER: { uint8_t n = take_count(); emit_chord_n(MOD_BIT_LCTRL, KC_LEFT, n); break; }
        case VIM_E_UPPER: { uint8_t n = take_count(); emit_chord_n(MOD_BIT_LCTRL, KC_RGHT, n); break; }
        case VIM_G_UPPER:
            /* 只用于 NORMAL_SHIFT：视觉 g 已改用 VIM_VIS_G（L40/X-0114）。 */
            count = 0;
            emit_chord(MOD_BIT_LCTRL, KC_END);
            break;
        case VIM_I_UPPER: { uint8_t n = take_count(); emit_tap(KC_HOME); begin_insert('I', n); break; }
        case VIM_A_UPPER: { uint8_t n = take_count(); emit_tap(KC_END); begin_insert('A', n); break; }
        case VIM_O_UPPER:
            { uint8_t n = take_count(); emit_tap(KC_HOME); emit_chord(MOD_BIT_LSFT, KC_ENT); emit_tap(KC_UP); begin_insert('O', n); break; }

        /* --- 前缀 --- */
        case VIM_GG:
            count = 0;
            if (m == M_VISUAL || m == M_VLINE) {
                emit_chord(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_HOME);
            } else {
                emit_chord(MOD_BIT_LCTRL, KC_HOME);
                layer_move(vim_cfg.normal_layer);
            }
            break;
        case VIM_GG_VIS: count = 0; emit_chord(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_HOME); break;
        case VIM_GG_VLINE: count = 0; emit_chord(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_HOME); break;
        case VIM_OP_ZZ: count = 0; emit_chord(MOD_BIT_LCTRL, KC_S); layer_move(vim_cfg.normal_layer); break;

        /* --- 操作符目标 --- */
        case VIM_OP_DD: op_d(W_DD, take_count()); break;
        case VIM_OP_DW: op_d(W_DW, take_count()); break;
        case VIM_OP_DB: op_d(W_DB, take_count()); break;
        case VIM_OP_DE: op_d(W_DE, take_count()); break;
        case VIM_OP_DJ: op_d(W_DJ, take_count()); break;
        case VIM_OP_DK: op_d(W_DK, take_count()); break;
        case VIM_OP_DL: op_d(W_DL, take_count()); break;
        case VIM_OP_D0: op_d(W_D0, take_count()); break;
        case VIM_OP_DDOL: op_d(W_DDOL, take_count()); break;
        case VIM_OP_DG: op_d(W_DG, take_count()); break;
        case VIM_OP_DGG: op_d(W_DGG, take_count()); break;
        case VIM_OP_CC: op_c(W_CC, take_count()); break;
        case VIM_OP_CW: op_c(W_CW, take_count()); break;
        case VIM_OP_CB: op_c(W_CB, take_count()); break;
        case VIM_OP_CE: op_c(W_CE, take_count()); break;
        case VIM_OP_CJ: op_c(W_CJ, take_count()); break;
        case VIM_OP_CK: op_c(W_CK, take_count()); break;
        case VIM_OP_CL: op_c(W_CL, take_count()); break;
        case VIM_OP_C0: op_c(W_C0, take_count()); break;
        case VIM_OP_CDOL: op_c(W_CDOL, take_count()); break;
        case VIM_OP_CG: op_c(W_CG, take_count()); break;
        case VIM_OP_CGG: op_c(W_CGG, take_count()); break;
        case VIM_OP_YY: op_y(W_YY, take_count()); break;
        case VIM_OP_YW: op_y(W_YW, take_count()); break;
        case VIM_OP_YB: op_y(W_YB, take_count()); break;
        case VIM_OP_YE: op_y(W_YE, take_count()); break;
        case VIM_OP_YJ: op_y(W_YJ, take_count()); break;
        case VIM_OP_YK: op_y(W_YK, take_count()); break;
        case VIM_OP_YL: op_y(W_YL, take_count()); break;
        case VIM_OP_Y0: op_y(W_Y0, take_count()); break;
        case VIM_OP_YDOL: op_y(W_YDOL, take_count()); break;
        case VIM_OP_YG: op_y(W_YG, take_count()); break;
        case VIM_OP_YGG: op_y(W_YGG, take_count()); break;

        /* --- 缩进 --- */
        case VIM_OP_GT: case VIM_OP_LT:
        case VIM_OP_GT_W: case VIM_OP_GT_B: case VIM_OP_GT_E:
        case VIM_OP_GT_J: case VIM_OP_GT_K:
            do_indent(kc);
            break;

        /* --- 可视入口 --- */
        case VIM_V:
            count = 0;
            emit_chord(MOD_BIT_LSFT, KC_RGHT);
            layer_move(vim_cfg.visual_layer);
            vline_down = true;
            break;
        case VIM_VLINE:
            count = 0;
            if (m == M_VLINE) {
                layer_move(vim_cfg.visual_layer);
            } else {
                emit_tap(KC_HOME);
                emit_chord(MOD_BIT_LSFT, KC_END);
                layer_move(vim_cfg.visual_line_layer);
                vline_down = true;
            }
            break;

        /* --- 可视移动 --- */
        case VIM_VIS_H: case VIM_VIS_J: case VIM_VIS_K: case VIM_VIS_L:
        case VIM_VIS_W: case VIM_VIS_B: case VIM_VIS_E:
        case VIM_VIS_0: case VIM_VIS_CARET: case VIM_VIS_DOL:
        case VIM_VIS_G: case VIM_VIS_GG:
            do_visual_move(kc);
            break;

        /* --- 可视动作 --- */
        case VIM_VIS_D:
        case VIM_VIS_X:
            count = 0;
            if (m == M_VLINE) {
                if (vline_down) emit_chord(MOD_BIT_LSFT, KC_RGHT);
                emit_chord(MOD_BIT_LCTRL, KC_X);
                last_yank_kind = 1;
            } else {
                emit_chord(MOD_BIT_LCTRL, KC_X);
                last_yank_kind = 0;
            }
            layer_move(vim_cfg.normal_layer);
            break;
        case VIM_VIS_Y:
            count = 0;
            if (m == M_VLINE) {
                /* 行选 y 必须先把换行纳入选区（X-0099）：不论方向态都先补一次 Shift+→。 */
                emit_chord(MOD_BIT_LSFT, KC_RGHT);
                emit_chord(MOD_BIT_LCTRL, KC_C);
                emit_tap(KC_ESC);
                last_yank_kind = 1;
            } else {
                emit_chord(MOD_BIT_LCTRL, KC_C);
                emit_tap(KC_ESC);
                last_yank_kind = 0;
            }
            layer_move(vim_cfg.normal_layer);
            break;
        case VIM_VIS_C:
        case VIM_VIS_S:
            count = 0;
            if (m == M_VLINE) {
                if (vline_down) emit_chord(MOD_BIT_LSFT, KC_RGHT);
                emit_chord(MOD_BIT_LCTRL, KC_X);
                emit_chord(MOD_BIT_LSFT, KC_ENT);
                emit_tap(KC_LEFT);
                last_yank_kind = 1;
            } else {
                emit_chord(MOD_BIT_LCTRL, KC_X);
                last_yank_kind = 0;
            }
            begin_insert('c', 1);
            break;
        case VIM_VIS_P:
            count = 0;
            emit_chord(MOD_BIT_LCTRL, KC_V);
            emit_tap(KC_ESC);
            layer_move(vim_cfg.normal_layer);
            break;

        /* --- Ctrl 层 --- */
        case VIM_CTRL_F: count = 0; emit_tap(KC_PGDN); break;
        case VIM_CTRL_B: count = 0; emit_tap(KC_PGUP); break;

        default:
            break;
    }
}

void impl_handle_vim_key(uint16_t kc) { handle_vim_key(kc); }

/* ------------------------------------------------------------------ */
/* Esc 状态机                                                         */
/* ------------------------------------------------------------------ */
static void esc_press(int mode) {
    esc_down = true;
    esc_t = timer_read32();
    esc_mode = (uint8_t)mode;
    esc_shift = 0;
    if (shadow_mods & MOD_BIT_LSFT) esc_shift |= 1;
    if (shadow_mods & MOD_BIT_RSFT) esc_shift |= 2;
}

static void finish_insert_to_normal(void) {
    insert_finish();
    layer_move(vim_cfg.normal_layer);
    count = 0;
    op_g_wait = false;
}

static void start_insert_by_esc(void) {
    layer_move(vim_cfg.base_layer);
    ins_active = true;
    ins_kind = 'e';
    ins_count = 1;
    ins_chars = 0;
    rec_n = 0;
    rec_ovf = false;
    count = 0;
    op_g_wait = false;
}

static void esc_release(void) {
    esc_down = false;
    if (!vim_on) return;                  /* press 与 release 之间 vim 被关闭：丢弃 */

    uint8_t m = esc_mode;
    uint32_t now = timer_read32();

    if (m == M_BASE) {
        if (esc_shift & 1) { emit_chord(MOD_BIT_LSFT, KC_GRV); return; }
        if (esc_shift & 2) { emit_tap(KC_GRV); return; }
        uint32_t dur = now - esc_t;
        if (grace_active && (uint32_t)(now - grace_start) < 3000u && dur < 200u) {
            emit_tap(KC_ESC);
            grace_start = now;            /* 重置窗口 */
            return;
        }
        finish_insert_to_normal();
        grace_active = false;
        return;
    }

    if (m == M_NORMAL) {
        emit_tap(KC_ESC);
        start_insert_by_esc();
        grace_active = true;
        grace_start = now;
        return;
    }

    if (m == M_VISUAL || m == M_VLINE) {
        emit_tap(KC_ESC);
        layer_move(vim_cfg.normal_layer);
        count = 0;
        return;
    }

    if (m == M_G) {
        uint8_t o = g_origin;
        if (o == M_VISUAL || o == M_VLINE) {
            emit_tap(KC_ESC);
            layer_move(vim_cfg.normal_layer);
            count = 0;
        } else {
            emit_tap(KC_ESC);
            start_insert_by_esc();
            grace_active = true;
            grace_start = now;
        }
        return;
    }

    if (m == M_MOUSE) {
        uint8_t layer = mouse_ret_layer;
        if (layer == vim_cfg.base_layer) {
            uint32_t dur = now - esc_t;
            if (grace_active && (uint32_t)(now - grace_start) < 3000u && dur < 200u) {
                emit_tap(KC_ESC);
                grace_start = now;
                return;
            }
            finish_insert_to_normal();
            grace_active = false;
        } else if (layer == vim_cfg.normal_layer) {
            emit_tap(KC_ESC);
            layer_move(vim_cfg.base_layer);
            start_insert_by_esc();
            grace_active = true;
            grace_start = now;
        } else {
            emit_tap(KC_ESC);
            layer_move(vim_cfg.normal_layer);
            count = 0;
        }
        return;
    }

    /* 操作符 / 前缀 / 缩进 / 保存：回原模式（NORMAL），Esc 原样发出 */
    if (m == M_DOP || m == M_COP || m == M_YOP || m == M_INDENT || m == M_ZOP) {
        emit_tap(KC_ESC);
        layer_move(vim_cfg.normal_layer);
        count = 0;
        op_g_wait = false;
        return;
    }
}

/* ------------------------------------------------------------------ */
/* Caps / 右 Alt / 右 Shift                                           */
/* ------------------------------------------------------------------ */
static void caps_press(void) {
    if (caps_down) return;
    caps_down = true;
    layer_on(vim_cfg.caps_hold_layer);
    register_mods(MOD_BIT_LCTRL);
}

static void caps_release(void) {
    caps_down = false;
    unregister_mods(MOD_BIT_LCTRL);
    layer_off(vim_cfg.caps_hold_layer);
}

static void ralt_press(int mode) {
    ralt_down = true;
    ralt_sent = false;
    ralt_t = timer_read32();
    if (mode != M_MOUSE) mouse_ret_layer = (uint8_t)mode_layer(mode);
}

static void ralt_release(void) {
    ralt_down = false;
    if (ralt_sent) {
        ralt_sent = false;
        unregister_mods(MOD_BIT_RALT);
        return;
    }
    if (cur_mode() == M_MOUSE) {
        layer_move(mouse_ret_layer);
    } else {
        mouse_enter_from(cur_mode());
    }
}

static void rshift_press(void) {
    rshift_held = true;
}

static void rshift_release(void) {
    rshift_held = false;
    /* 若还残留懒发送的左 Shift，一并撤下 */
    if (get_mods() & MOD_BIT_LSFT) del_mods(MOD_BIT_LSFT);
}

/* ------------------------------------------------------------------ */
/* 主处理                                                             */
/* ------------------------------------------------------------------ */
/* Fn+Caps = VIM_TOGGLE。Fn 层键在修饰层下被重识别时也走这里。 */
static void vim_toggle_at(uint8_t pos) {
    if (!vim_on) {
        vim_on = true;
        layer_move(vim_cfg.base_layer);
        count = 0;
        grace_active = false;
        ins_active = true;
        ins_kind = 'e';
        ins_count = 1;
        ins_chars = 0;
        rec_n = 0;
        rec_ovf = false;
    } else {
        vim_on = false;
        layer_move(vim_cfg.base_layer);
        clear_all_transient();
    }
    consume_push(pos, VIM_TOGGLE);
}

bool process_record_user(uint16_t keycode, keyrecord_t *record) {
    bool pressed = record->event.pressed;
    uint8_t pos = record->event.key.col;
    uint8_t pm = phys_mod_bit(pos);

    if (pm) {
        if (pressed) shadow_mods |= pm;
        else shadow_mods &= (uint8_t)~pm;
    }

    int mode = cur_mode();

    /* ---------------------------- 松开 ---------------------------- */
    if (!pressed) {
        if (pos == POS_ESC && esc_down) { esc_release(); return false; }
        if (pos == POS_CAPS && caps_down) { caps_release(); return false; }
        if (pos == POS_RALT && ralt_down) { ralt_release(); return false; }
        if (pos == POS_RSFT && rshift_held) { rshift_release(); return false; }
        if (lazy_shift_pos[pos]) {
            lazy_shift_pos[pos] = false;
            del_mods(MOD_BIT_LSFT);
            return true;
        }
        if (replay_active[pos]) {
            uint16_t k = replay_kc[pos];
            replay_active[pos] = false;
            dispatch_release(k);
            return false;
        }
        int ci = consume_find(pos);
        if (ci >= 0) { consume_remove(ci); return false; }
        if (keycode == VIM_TOGGLE) return false;
        if (keycode >= 0x7D00) return false;   /* 自定义键码：QMK 本就不会发宿主 */
        return true;
    }

    /* ---------------------------- 按下 ---------------------------- */
    if (keycode == VIM_TOGGLE) {
        vim_toggle_at(pos);
        return false;
    }

    if (!vim_on) return true;

    if (mode == M_FN) return true;    /* Fn 层按键全部由键盘自己处理 */

    /* Caps = Ctrl */
    if (pos == POS_CAPS) { caps_press(); return false; }

    /* 右 Alt：短按切鼠标，长按普通 RAlt */
    if (pos == POS_RALT) { ralt_press(mode); return false; }

    /* 右 Shift：懒发送 */
    if (pos == POS_RSFT) { rshift_press(); return false; }

    /* Esc */
    if (pos == POS_ESC) { esc_press(mode); return false; }

    /* ---------------------------- 鼠标模式 ---------------------------- */
    if (mode == M_MOUSE) {
        if (pm == MOD_BIT_LSFT || pm == MOD_BIT_RSFT) {
            return false;                       /* Shift 吞掉并记影子 */
        }
        if (pm == MOD_BIT_LCTRL || pm == MOD_BIT_RCTRL ||
            pm == MOD_BIT_LALT || pm == MOD_BIT_LGUI || pm == MOD_BIT_RGUI) {
            mouse_exit_redispatch(pos);          /* Ctrl/Alt/Gui：退出并重新识别 */
            return false;
        }
        if (pm) return false;

        if ((keycode == MS_DOWN || keycode == MS_UP) &&
            (shadow_mods & (MOD_BIT_LSFT | MOD_BIT_RSFT))) {
            emit_tap(keycode == MS_DOWN ? MS_WHLD : MS_WHLU);
            consume_push(pos, keycode);
            return false;
        }
        if (keycode == MS_LEFT || keycode == MS_RGHT || keycode == MS_DOWN ||
            keycode == MS_UP || keycode == MS_BTN1 || keycode == MS_BTN2 ||
            keycode == MS_WHLU || keycode == MS_WHLD) {
            return true;                         /* QMK 原生处理 */
        }
        mouse_exit_redispatch(pos);              /* 其它任意键：退出并重新识别 */
        return false;
    }

    /* ------------------ NORMAL 下 Alt / GUI 透传 ------------------ */
    if (mode == M_NORMAL && !pm && (shadow_mods & (MOD_BIT_LALT | MOD_BIT_LGUI)) &&
        !(pos == POS_H || pos == POS_J || pos == POS_K || pos == POS_L)) {
        uint16_t b = base_at(pos);
        if (b != KC_NO && b != KC_TRNS && !IS_LAYER_KEY(b) &&
            !IS_MOD_KEYCODE(b) && b < 0x7D00) {
            tap_code16(b);                       /* 保留按着的 Alt/GUI */
        }
        consume_push(pos, keycode);
        return false;
    }

    /* ---------------------------- G 层 ---------------------------- */
    if (mode == M_G) {
        if (keycode == VIM_GG) {
            if (g_origin == M_VISUAL || g_origin == M_VLINE)
                emit_chord(MOD_BIT_LCTRL | MOD_BIT_LSFT, KC_HOME);
            else
                emit_chord(MOD_BIT_LCTRL, KC_HOME);
            layer_move(mode_layer(g_origin));
            count = 0;
            consume_push(pos, keycode);
            return false;
        }
        if (keycode == VIM_PASSTHRU) {
            uint8_t o = g_origin;
            count = 0;               /* 取消 g 前缀并回原模式：切层清 count */
            layer_move(mode_layer(o));
            redispatch_at(mode_layer(o), pos);
            return false;
        }
        return false;                            /* 修饰键格 KC_NO：只吞 */
    }

    /* ------------------ 操作符层 g 前缀与 Shift 分支 ------------------ */
    if (mode == M_DOP || mode == M_COP || mode == M_YOP) {
        if (pm && pm != MOD_BIT_LSFT && pm != MOD_BIT_RSFT) {
            /* Ctrl/Alt/GUI 也是非目标键：回 NORMAL 重新识别（R-0871/2/3）。
             * Shift 例外：只记影子，供 d$/dG 等分支使用，不退出操作符。 */
            count = 0;
            op_g_wait = false;
            redispatch_at(vim_cfg.normal_layer, pos);
            return false;
        }
        if (op_g_wait) {
            op_g_wait = false;
            if (keycode == VIM_OP_DG_OR_GG || keycode == VIM_OP_CG_OR_GG ||
                keycode == VIM_OP_YG_OR_GG) {
                if (mode == M_DOP) { handle_vim_key(VIM_OP_DGG); }
                else if (mode == M_COP) { handle_vim_key(VIM_OP_CGG); }
                else { handle_vim_key(VIM_OP_YGG); }
                consume_push(pos, keycode);
                return false;
            }
            count = 0;               /* g 后非 g：取消前缀并回 Normal，清 count */
            layer_move(vim_cfg.normal_layer);
            redispatch_at(vim_cfg.normal_layer, pos);
            return false;
        }
        if (keycode == VIM_OP_DG_OR_GG || keycode == VIM_OP_CG_OR_GG ||
            keycode == VIM_OP_YG_OR_GG) {
            if (shadow_mods & (MOD_BIT_LSFT | MOD_BIT_RSFT)) {
                if (mode == M_DOP) { handle_vim_key(VIM_OP_DG); }
                else if (mode == M_COP) { handle_vim_key(VIM_OP_CG); }
                else { handle_vim_key(VIM_OP_YG); }
            } else {
                op_g_wait = true;                /* 等第二个 g */
            }
            consume_push(pos, keycode);
            return false;
        }
        if ((keycode == VIM_OP_DDOL || keycode == VIM_OP_CDOL ||
             keycode == VIM_OP_YDOL) &&
            !(shadow_mods & (MOD_BIT_LSFT | MOD_BIT_RSFT))) {
            consume_push(pos, keycode);          /* 无 Shift 的 4 位：吞掉 */
            return false;
        }
    }

    /* ------------------ 前缀/操作符层非目标格 ------------------ */
    if (keycode == VIM_PASSTHRU) {
        count = 0;                   /* 非目标键回 Normal：切层清 count */
        layer_move(vim_cfg.normal_layer);
        redispatch_at(vim_cfg.normal_layer, pos);
        return false;
    }

    /* ---------------------------- 切层键 ---------------------------- */
    if (keycode == TO(vim_cfg.g_layer)) {
        g_origin = (uint8_t)((mode == M_VISUAL || mode == M_VLINE) ? mode : M_NORMAL);
        return true;                             /* 交给 QMK 执行 TO */
    }
    if (IS_LAYER_KEY(keycode)) {
        if (IS_QK_TO(keycode)) {
            uint8_t l = (uint8_t)(keycode & 0x1F);
            if (l == vim_cfg.base_layer || l == vim_cfg.normal_layer ||
                l == vim_cfg.visual_layer || l == vim_cfg.visual_line_layer ||
                l == vim_cfg.mouse_layer)
                count = 0;           /* §2.0.1：切到这些模式层清零 */
            /* D_OP/C_OP/Y_OP/INDENT/Z 层保留 count（3dd/3>>/3ZZ） */
        }
        return true;                 /* MO / LM / TO / TT / OSL */
    }

    /* ---------------------------- VIM 键 ---------------------------- */
    if (IS_VIM_KEYCODE(keycode)) {
        handle_vim_key(keycode);
        consume_push(pos, keycode);
        return false;
    }

    /* ---------------------------- 内部键 ---------------------------- */
    if (keycode == VIMK_UP_HOME) {
        count = 0;
        emit_tap(KC_UP);
        emit_tap(KC_HOME);
        return false;
    }
    if (keycode == VIMK_FIND) {
        count = 0;
        emit_chord(MOD_BIT_LCTRL, KC_F);
        return false;
    }

    /* ---------------------------- Insert ---------------------------- */
    if (mode == M_BASE) {
        if (rshift_held) {
            uint16_t fk = 0;
            switch (pos) {
                case POS_1: fk = KC_F1; break;
                case POS_2: fk = KC_F2; break;
                case POS_3: fk = KC_F3; break;
                case POS_4: fk = KC_F4; break;
                case POS_5: fk = KC_F5; break;
                case POS_6: fk = KC_F6; break;
                case POS_7: fk = KC_F7; break;
                case POS_8: fk = KC_F8; break;
                case POS_9: fk = KC_F9; break;
                case POS_0: fk = KC_F10; break;
                case POS_MINS: fk = KC_F11; break;
                case POS_EQL: fk = KC_F12; break;
                default: break;
            }
            if (fk) {
                emit_tap(fk);
                consume_push(pos, keycode);
                return false;
            }
            if (keycode >= KC_A && keycode <= KC_Z) {
                add_mods(MOD_BIT_LSFT);          /* 懒发送：临时补左 Shift */
                lazy_shift_pos[pos] = true;
            }
        }
        if (ins_active && !caps_down && is_char_key(keycode)) {
            record_char(keycode);
        }
        return true;
    }

    /* ---------------------------- Normal ---------------------------- */
    if (mode == M_NORMAL) {
        if (keycode == KC_LEFT || keycode == KC_RGHT ||
            keycode == KC_UP || keycode == KC_DOWN) {
            if (count) {
                uint8_t n = count;
                count = 0;
                emit_tap_keep_mods_n(keycode, n);  /* 保留 Alt/GUI 物理修饰 */
                return false;
            }
            return true;                         /* 原生连发 */
        }
        if (keycode == KC_HOME) {
            if (count) {
                count = 0;
                emit_tap(KC_HOME);
                return false;
            }
            return true;
        }
        if (keycode == KC_NO) return false;
        /* §2.0.1：只有命令执行/Esc/切层/vim 关闭清 count；
         * F5/Enter/Tab/Alt 等透传键不是命令，保留 count。 */
        return true;
    }

    /* ------------------- 可视 / 操作符层兜底 ------------------- */
    if (keycode == KC_NO) return false;
    return true;
}

/* ------------------------------------------------------------------ */
/* 周期钩子：右 Alt 长按判定                                          */
/* ------------------------------------------------------------------ */
void matrix_scan_user(void) {
    if (ralt_down && !ralt_sent) {
        if ((uint32_t)(timer_read32() - ralt_t) >= 200u) {
            register_mods(MOD_BIT_RALT);
            ralt_sent = true;
        }
    }
}

/* ------------------------------------------------------------------ */
/* 初始化                                                             */
/* ------------------------------------------------------------------ */
void keyboard_post_init_user(void) {
    vim_on = false;
    count = 0;
    last_yank_kind = 0;
    shadow_mods = 0;
    consume_n = 0;
    memset(replay_active, 0, sizeof(replay_active));
    memset(lazy_shift_pos, 0, sizeof(lazy_shift_pos));
    esc_down = false;
    caps_down = false;
    ralt_down = false;
    ralt_sent = false;
    rshift_held = false;
    ins_active = false;
    ins_kind = 0;
    ins_count = 1;
    ins_chars = 0;
    rec_n = 0;
    rec_ovf = false;
    g_origin = M_NORMAL;
    op_g_wait = false;
    vline_down = false;
    grace_active = false;
    mouse_ret_layer = vim_cfg.base_layer;
    layer_move(vim_cfg.base_layer);
}
