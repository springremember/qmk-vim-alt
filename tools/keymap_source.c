/* keymap_source.c — 自包含的“原 impl-a 键表构造”快照。
 *
 * 只保留生成常量表所需的最小内容：vim_cfg（原层号）、keymaps 数组、
 * base_map、keymaps_build()。不包含任何 vim 运行时逻辑，也不依赖
 * /tmp/impl-a。tools/dump_keymaps.c 直接 include 本文件。
 */
#include "stub/qmk.h"

#include <string.h>

/* 原实现内部使用的两个键码（键表里会用到） */
#define VIMK_UP_HOME 0x7F00u
#define VIMK_FIND    0x7F01u

/* ------------------------------------------------------------------ */
/* 配置                                                               */
/* ------------------------------------------------------------------ */
const vim_cfg_t vim_cfg = {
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

uint16_t keymaps[16][MATRIX_ROWS][MATRIX_COLS];

/* ------------------------------------------------------------------ */
/* 键位表构造                                                         */
/* ------------------------------------------------------------------ */
static const uint16_t base_map[MATRIX_COLS] = {
    [POS_A] = KC_A, [POS_B] = KC_B, [POS_C] = KC_C, [POS_D] = KC_D,
    [POS_E] = KC_E, [POS_F] = KC_F, [POS_G] = KC_G, [POS_H] = KC_H,
    [POS_I] = KC_I, [POS_J] = KC_J, [POS_K] = KC_K, [POS_L] = KC_L,
    [POS_M] = KC_M, [POS_N] = KC_N, [POS_O] = KC_O, [POS_P] = KC_P,
    [POS_Q] = KC_Q, [POS_R] = KC_R, [POS_S] = KC_S, [POS_T] = KC_T,
    [POS_U] = KC_U, [POS_V] = KC_V, [POS_W] = KC_W, [POS_X] = KC_X,
    [POS_Y] = KC_Y, [POS_Z] = KC_Z,
    [POS_1] = KC_1, [POS_2] = KC_2, [POS_3] = KC_3, [POS_4] = KC_4,
    [POS_5] = KC_5, [POS_6] = KC_6, [POS_7] = KC_7, [POS_8] = KC_8,
    [POS_9] = KC_9, [POS_0] = KC_0,
    [POS_ESC] = KC_ESC, [POS_ENT] = KC_ENT, [POS_SPC] = KC_SPC,
    [POS_BSPC] = KC_BSPC, [POS_TAB] = KC_TAB, [POS_MINS] = KC_MINS,
    [POS_EQL] = KC_EQL, [POS_LBRC] = KC_LBRC, [POS_RBRC] = KC_RBRC,
    [POS_BSLS] = KC_BSLS, [POS_SCLN] = KC_SCLN, [POS_QUOT] = KC_QUOT,
    [POS_GRV] = KC_GRV, [POS_COMM] = KC_COMM, [POS_DOT] = KC_DOT,
    [POS_SLSH] = KC_SLSH, [POS_CAPS] = KC_CAPS,
    [POS_F1] = KC_F1, [POS_F2] = KC_F2, [POS_F3] = KC_F3, [POS_F4] = KC_F4,
    [POS_F5] = KC_F5, [POS_F6] = KC_F6, [POS_F7] = KC_F7, [POS_F8] = KC_F8,
    [POS_F9] = KC_F9, [POS_F10] = KC_F10, [POS_F11] = KC_F11, [POS_F12] = KC_F12,
    [POS_HOME] = KC_HOME, [POS_END] = KC_END, [POS_PGUP] = KC_PGUP,
    [POS_PGDN] = KC_PGDN, [POS_DEL] = KC_DEL,
    [POS_LEFT] = KC_LEFT, [POS_RGHT] = KC_RGHT, [POS_UP] = KC_UP,
    [POS_DOWN] = KC_DOWN,
    [POS_LCTL] = KC_LCTL, [POS_LSFT] = KC_LSFT, [POS_LALT] = KC_LALT,
    [POS_LGUI] = KC_LGUI, [POS_RCTL] = KC_RCTL, [POS_RSFT] = KC_RSFT,
    [POS_RALT] = KC_RALT, [POS_RGUI] = KC_RGUI,
    [POS_FN] = MO(5),
    [POS_TRIGGER] = KC_NO,
    [POS_BATTERY] = KC_BATT,
};

static void keymaps_build(void) {
    memset(keymaps, 0, sizeof(keymaps));

    /* BASE */
    memcpy(keymaps[vim_cfg.base_layer][0], base_map, sizeof(base_map));

    /* NORMAL */
    uint16_t *n = keymaps[vim_cfg.normal_layer][0];
    n[POS_H] = KC_LEFT;
    n[POS_J] = KC_DOWN;
    n[POS_K] = KC_UP;
    n[POS_L] = KC_RGHT;
    n[POS_0] = KC_HOME;
    n[POS_I] = VIM_I;
    n[POS_A] = VIM_A;
    n[POS_O] = VIM_O;
    n[POS_P] = VIM_P;
    n[POS_U] = VIM_U;
    n[POS_S] = VIM_S;
    n[POS_W] = VIM_W;
    n[POS_B] = VIM_B;
    n[POS_E] = VIM_E;
    n[POS_X] = VIM_X;
    n[POS_V] = VIM_V;
    n[POS_D] = TO(11);
    n[POS_C] = TO(12);
    n[POS_Y] = TO(13);
    n[POS_G] = TO(10);
    n[POS_1] = VIM_1;
    n[POS_2] = VIM_2;
    n[POS_3] = VIM_3;
    n[POS_4] = VIM_4;
    n[POS_5] = VIM_5;
    n[POS_6] = VIM_6;
    n[POS_7] = VIM_7;
    n[POS_8] = VIM_8;
    n[POS_9] = VIM_9;
    n[POS_ENT] = KC_ENT;
    n[POS_TAB] = KC_TAB;
    n[POS_ESC] = KC_ESC;
    n[POS_BSPC] = KC_LEFT;
    n[POS_SPC] = KC_RGHT;
    n[POS_MINS] = VIMK_UP_HOME;
    n[POS_SLSH] = VIMK_FIND;
    n[POS_LSFT] = LM(6, MOD_BIT_LSFT);
    n[POS_LCTL] = LM(8, MOD_BIT_LCTRL);
    n[POS_LALT] = KC_LALT;
    n[POS_LGUI] = KC_LGUI;
    n[POS_RCTL] = KC_RCTL;
    n[POS_RSFT] = KC_NO;
    n[POS_RALT] = KC_NO;
    n[POS_RGUI] = KC_RGUI;
    n[POS_FN] = MO(5);
    for (int p = POS_F1; p <= POS_F12; p++) n[p] = base_map[p];
    n[POS_HOME] = KC_HOME;
    n[POS_END] = KC_END;
    n[POS_PGUP] = KC_PGUP;
    n[POS_PGDN] = KC_PGDN;
    n[POS_DEL] = KC_DEL;
    n[POS_LEFT] = KC_LEFT;
    n[POS_RGHT] = KC_RGHT;
    n[POS_UP] = KC_UP;
    n[POS_DOWN] = KC_DOWN;

    /* VISUAL */
    uint16_t *v = keymaps[vim_cfg.visual_layer][0];
    v[POS_H] = VIM_VIS_H;
    v[POS_J] = VIM_VIS_J;
    v[POS_K] = VIM_VIS_K;
    v[POS_L] = VIM_VIS_L;
    v[POS_W] = VIM_VIS_W;
    v[POS_B] = VIM_VIS_B;
    v[POS_E] = VIM_VIS_E;
    v[POS_0] = VIM_VIS_0;
    v[POS_D] = VIM_VIS_D;
    v[POS_X] = VIM_VIS_X;
    v[POS_Y] = VIM_VIS_Y;
    v[POS_C] = VIM_VIS_C;
    v[POS_S] = VIM_VIS_S;
    v[POS_P] = VIM_VIS_P;
    v[POS_G] = TO(10);
    v[POS_1] = VIM_1;
    v[POS_2] = VIM_2;
    v[POS_3] = VIM_3;
    v[POS_4] = VIM_4;
    v[POS_5] = VIM_5;
    v[POS_6] = VIM_6;
    v[POS_7] = VIM_7;
    v[POS_8] = VIM_8;
    v[POS_9] = VIM_9;
    v[POS_ESC] = KC_ESC;
    v[POS_LSFT] = LM(7, MOD_BIT_LSFT);

    /* VISUAL_LINE */
    uint16_t *vl = keymaps[vim_cfg.visual_line_layer][0];
    vl[POS_J] = VIM_VIS_J;
    vl[POS_K] = VIM_VIS_K;
    vl[POS_W] = VIM_VIS_W;
    vl[POS_B] = VIM_VIS_B;
    vl[POS_E] = VIM_VIS_E;
    vl[POS_D] = VIM_VIS_D;
    vl[POS_X] = VIM_VIS_X;
    vl[POS_Y] = VIM_VIS_Y;
    vl[POS_C] = VIM_VIS_C;
    vl[POS_S] = VIM_VIS_S;
    vl[POS_P] = VIM_VIS_P;
    vl[POS_G] = TO(10);
    vl[POS_V] = TO(2);
    vl[POS_1] = VIM_1;
    vl[POS_2] = VIM_2;
    vl[POS_3] = VIM_3;
    vl[POS_4] = VIM_4;
    vl[POS_5] = VIM_5;
    vl[POS_6] = VIM_6;
    vl[POS_7] = VIM_7;
    vl[POS_8] = VIM_8;
    vl[POS_9] = VIM_9;
    vl[POS_ESC] = KC_ESC;
    vl[POS_LSFT] = LM(7, MOD_BIT_LSFT);

    /* MOUSE */
    uint16_t *m = keymaps[vim_cfg.mouse_layer][0];
    m[POS_H] = MS_LEFT;
    m[POS_J] = MS_DOWN;
    m[POS_K] = MS_UP;
    m[POS_L] = MS_RGHT;
    m[POS_UP] = MS_WHLU;
    m[POS_DOWN] = MS_WHLD;
    m[POS_SPC] = MS_BTN1;
    m[POS_ENT] = MS_BTN2;

    /* FN */
    uint16_t *fn = keymaps[vim_cfg.fn_layer][0];
    fn[POS_1] = KC_F1;
    fn[POS_2] = KC_F2;
    fn[POS_3] = KC_F3;
    fn[POS_4] = KC_F4;
    fn[POS_5] = KC_F5;
    fn[POS_6] = KC_F6;
    fn[POS_7] = KC_F7;
    fn[POS_8] = KC_F8;
    fn[POS_9] = KC_F9;
    fn[POS_0] = KC_F10;
    fn[POS_MINS] = KC_F11;
    fn[POS_EQL] = KC_F12;
    fn[POS_LEFT] = KC_VOLD;
    fn[POS_RGHT] = KC_VOLU;
    fn[POS_UP] = KC_BRIU;
    fn[POS_DOWN] = KC_BRID;
    fn[POS_SPC] = KC_BATT;
    fn[POS_Q] = KC_BLE1;
    fn[POS_W] = KC_BLE2;
    fn[POS_E] = KC_BLE3;
    fn[POS_R] = KC_24G;
    fn[POS_L] = KC_SLEEP;
    fn[POS_T] = KC_USB;
    fn[POS_CAPS] = VIM_TOGGLE;
    fn[POS_TRIGGER] = KC_WAKE;

    /* NORMAL_SHIFT */
    uint16_t *ns = keymaps[vim_cfg.normal_shift_layer][0];
    ns[POS_D] = VIM_D_UPPER;
    ns[POS_C] = VIM_C_UPPER;
    ns[POS_Y] = VIM_Y_UPPER;
    ns[POS_S] = VIM_S_UPPER;
    ns[POS_W] = VIM_W_UPPER;
    ns[POS_B] = VIM_B_UPPER;
    ns[POS_E] = VIM_E_UPPER;
    ns[POS_J] = VIM_J_UPPER;
    ns[POS_G] = VIM_G_UPPER;
    ns[POS_P] = VIM_P_UPPER;
    ns[POS_I] = VIM_I_UPPER;
    ns[POS_A] = VIM_A_UPPER;
    ns[POS_O] = VIM_O_UPPER;
    ns[POS_X] = VIM_X_UPPER;
    ns[POS_4] = VIM_DOLLAR;
    ns[POS_6] = VIM_CARET;
    ns[POS_EQL] = VIM_DOWN_HOME;
    ns[POS_V] = VIM_VLINE;
    ns[POS_Z] = TO(15);
    ns[POS_DOT] = TO(14);
    ns[POS_COMM] = TO(14);
    ns[POS_ESC] = KC_TRNS;
    for (int p = POS_F1; p <= POS_F12; p++) ns[p] = base_map[p];

    /* VISUAL_SHIFT */
    uint16_t *vs = keymaps[vim_cfg.visual_shift_layer][0];
    vs[POS_D] = VIM_D_UPPER;
    vs[POS_C] = VIM_C_UPPER;
    vs[POS_Y] = VIM_VIS_Y;
    vs[POS_G] = VIM_VIS_G;
    vs[POS_4] = VIM_VIS_DOL;
    vs[POS_6] = VIM_VIS_CARET;
    vs[POS_V] = VIM_VLINE;
    vs[POS_ESC] = KC_TRNS;

    /* NORMAL_CTRL：其余显式写 BASE 值 */
    memcpy(keymaps[vim_cfg.normal_ctrl_layer][0], base_map, sizeof(base_map));
    keymaps[vim_cfg.normal_ctrl_layer][0][POS_F] = VIM_CTRL_F;
    keymaps[vim_cfg.normal_ctrl_layer][0][POS_B] = VIM_CTRL_B;

    /* CAPS_HOLD：字母/数字位填 BASE 值 */
    memcpy(keymaps[vim_cfg.caps_hold_layer][0], base_map, sizeof(base_map));

    /* G */
    uint16_t *g = keymaps[vim_cfg.g_layer][0];
    for (int p = 0; p < MATRIX_COLS; p++) g[p] = VIM_PASSTHRU;
    g[POS_G] = VIM_GG;
    g[POS_LSFT] = KC_NO;
    g[POS_LCTL] = KC_NO;
    g[POS_LALT] = KC_NO;
    g[POS_LGUI] = KC_NO;
    g[POS_RCTL] = KC_NO;
    g[POS_RSFT] = KC_NO;
    g[POS_RALT] = KC_NO;
    g[POS_RGUI] = KC_NO;

    /* D_OP */
    uint16_t *d = keymaps[vim_cfg.delete_op_layer][0];
    for (int p = 0; p < MATRIX_COLS; p++) d[p] = VIM_PASSTHRU;
    d[POS_D] = VIM_OP_DD;
    d[POS_W] = VIM_OP_DW;
    d[POS_B] = VIM_OP_DB;
    d[POS_E] = VIM_OP_DE;
    d[POS_J] = VIM_OP_DJ;
    d[POS_K] = VIM_OP_DK;
    d[POS_L] = VIM_OP_DL;
    d[POS_0] = VIM_OP_D0;
    d[POS_4] = VIM_OP_DDOL;
    d[POS_G] = VIM_OP_DG_OR_GG;
    d[POS_LEFT] = VIM_OP_DB;
    d[POS_RGHT] = VIM_OP_DL;
    d[POS_UP] = VIM_OP_DK;
    d[POS_DOWN] = VIM_OP_DJ;
    for (int p = POS_1; p <= POS_9; p++) if (p != POS_4) d[p] = KC_NO;
    d[POS_6] = KC_NO;
    d[POS_LSFT] = KC_NO; d[POS_LCTL] = KC_NO; d[POS_LALT] = KC_NO; d[POS_LGUI] = KC_NO;
    d[POS_RCTL] = KC_NO; d[POS_RSFT] = KC_NO; d[POS_RALT] = KC_NO; d[POS_RGUI] = KC_NO;

    /* C_OP */
    uint16_t *c = keymaps[vim_cfg.change_op_layer][0];
    for (int p = 0; p < MATRIX_COLS; p++) c[p] = VIM_PASSTHRU;
    c[POS_C] = VIM_OP_CC;
    c[POS_W] = VIM_OP_CW;
    c[POS_B] = VIM_OP_CB;
    c[POS_E] = VIM_OP_CE;
    c[POS_J] = VIM_OP_CJ;
    c[POS_K] = VIM_OP_CK;
    c[POS_L] = VIM_OP_CL;
    c[POS_0] = VIM_OP_C0;
    c[POS_4] = VIM_OP_CDOL;
    c[POS_G] = VIM_OP_CG_OR_GG;
    c[POS_LEFT] = VIM_OP_CB;
    c[POS_RGHT] = VIM_OP_CL;
    c[POS_UP] = VIM_OP_CK;
    c[POS_DOWN] = VIM_OP_CJ;
    for (int p = POS_1; p <= POS_9; p++) if (p != POS_4) c[p] = KC_NO;
    c[POS_6] = KC_NO;
    c[POS_LSFT] = KC_NO; c[POS_LCTL] = KC_NO; c[POS_LALT] = KC_NO; c[POS_LGUI] = KC_NO;
    c[POS_RCTL] = KC_NO; c[POS_RSFT] = KC_NO; c[POS_RALT] = KC_NO; c[POS_RGUI] = KC_NO;

    /* Y_OP */
    uint16_t *y = keymaps[vim_cfg.yank_op_layer][0];
    for (int p = 0; p < MATRIX_COLS; p++) y[p] = VIM_PASSTHRU;
    y[POS_Y] = VIM_OP_YY;
    y[POS_W] = VIM_OP_YW;
    y[POS_B] = VIM_OP_YB;
    y[POS_E] = VIM_OP_YE;
    y[POS_J] = VIM_OP_YJ;
    y[POS_K] = VIM_OP_YK;
    y[POS_L] = VIM_OP_YL;
    y[POS_0] = VIM_OP_Y0;
    y[POS_4] = VIM_OP_YDOL;
    y[POS_G] = VIM_OP_YG_OR_GG;
    y[POS_LEFT] = VIM_OP_YB;
    y[POS_RGHT] = VIM_OP_YL;
    y[POS_UP] = VIM_OP_YK;
    y[POS_DOWN] = VIM_OP_YJ;
    for (int p = POS_1; p <= POS_9; p++) if (p != POS_4) y[p] = KC_NO;
    y[POS_6] = KC_NO;
    y[POS_LSFT] = KC_NO; y[POS_LCTL] = KC_NO; y[POS_LALT] = KC_NO; y[POS_LGUI] = KC_NO;
    y[POS_RCTL] = KC_NO; y[POS_RSFT] = KC_NO; y[POS_RALT] = KC_NO; y[POS_RGUI] = KC_NO;

    /* INDENT */
    uint16_t *in = keymaps[vim_cfg.indent_layer][0];
    for (int p = 0; p < MATRIX_COLS; p++) in[p] = VIM_PASSTHRU;
    in[POS_DOT] = VIM_OP_GT;
    in[POS_COMM] = VIM_OP_LT;
    in[POS_W] = VIM_OP_GT_W;
    in[POS_B] = VIM_OP_GT_B;
    in[POS_E] = VIM_OP_GT_E;
    in[POS_J] = VIM_OP_GT_J;
    in[POS_K] = VIM_OP_GT_K;
    for (int p = POS_1; p <= POS_9; p++) in[p] = KC_NO;
    in[POS_0] = KC_NO;
    in[POS_LSFT] = KC_NO; in[POS_LCTL] = KC_NO; in[POS_LALT] = KC_NO; in[POS_LGUI] = KC_NO;
    in[POS_RCTL] = KC_NO; in[POS_RSFT] = KC_NO; in[POS_RALT] = KC_NO; in[POS_RGUI] = KC_NO;

    /* Z_OP */
    uint16_t *z = keymaps[vim_cfg.z_layer][0];
    for (int p = 0; p < MATRIX_COLS; p++) z[p] = VIM_PASSTHRU;
    z[POS_Z] = VIM_OP_ZZ;
    for (int p = POS_1; p <= POS_9; p++) z[p] = KC_NO;
    z[POS_0] = KC_NO;
    z[POS_LSFT] = KC_NO; z[POS_LCTL] = KC_NO; z[POS_LALT] = KC_NO; z[POS_LGUI] = KC_NO;
    z[POS_RCTL] = KC_NO; z[POS_RSFT] = KC_NO; z[POS_RALT] = KC_NO; z[POS_RGUI] = KC_NO;
}
