/* dump_keymaps.c — 一次性工具：把原 impl.c 的 keymaps_build() 结果 dump 成
 * C 数组字面量（层键写成 VIM_LAYER_* 符号表达式）。不参与最终固件实现。
 *
 * 输入是自包含的 tools/keymap_source.c（原 impl-a 键表构造的最小快照），
 * 不再依赖 /tmp/impl-a。
 *
 * 编译（在 /tmp/testsuite-b 下）：
 *   cc -std=c11 -O2 -I/tmp/testsuite-b -o /tmp/impl-final/tools/dump_keymaps \
 *      /tmp/impl-final/tools/dump_keymaps.c
 *
 * 注意：下面的 VIM_LAYER_* 必须与 /tmp/impl-final/impl.c 的配置枚举一致。
 * 这里生成的是原始 impl-a 表 + 本次覆盖（VISUAL_SHIFT/g、Fn 格、Fn 层自反）。
 */
#include <stdio.h>

/* 这里用的是**原始 impl-a** 的层号（fn=5、z=15），只用于按原表取值；
 * 输出时转成 VIM_LAYER_* 符号名，最终 impl.c 可以改这些名字对应的数值。 */
enum {
    VIM_LAYER_BASE = 0,
    VIM_LAYER_NORMAL,
    VIM_LAYER_VISUAL,
    VIM_LAYER_VISUAL_LINE,
    VIM_LAYER_MOUSE,
    VIM_LAYER_FN,
    VIM_LAYER_NORMAL_SHIFT,
    VIM_LAYER_VISUAL_SHIFT,
    VIM_LAYER_NORMAL_CTRL,
    VIM_LAYER_CAPS_HOLD,
    VIM_LAYER_G,
    VIM_LAYER_DELETE_OP,
    VIM_LAYER_CHANGE_OP,
    VIM_LAYER_YANK_OP,
    VIM_LAYER_INDENT,
    VIM_LAYER_Z,
};

#include "keymap_source.c"

static const char *const layer_names[16] = {
    [VIM_LAYER_BASE]         = "VIM_LAYER_BASE",
    [VIM_LAYER_NORMAL]       = "VIM_LAYER_NORMAL",
    [VIM_LAYER_VISUAL]       = "VIM_LAYER_VISUAL",
    [VIM_LAYER_VISUAL_LINE]  = "VIM_LAYER_VISUAL_LINE",
    [VIM_LAYER_MOUSE]        = "VIM_LAYER_MOUSE",
    [VIM_LAYER_FN]           = "VIM_LAYER_FN",
    [VIM_LAYER_NORMAL_SHIFT] = "VIM_LAYER_NORMAL_SHIFT",
    [VIM_LAYER_VISUAL_SHIFT] = "VIM_LAYER_VISUAL_SHIFT",
    [VIM_LAYER_NORMAL_CTRL]  = "VIM_LAYER_NORMAL_CTRL",
    [VIM_LAYER_CAPS_HOLD]    = "VIM_LAYER_CAPS_HOLD",
    [VIM_LAYER_G]            = "VIM_LAYER_G",
    [VIM_LAYER_DELETE_OP]    = "VIM_LAYER_DELETE_OP",
    [VIM_LAYER_CHANGE_OP]    = "VIM_LAYER_CHANGE_OP",
    [VIM_LAYER_YANK_OP]      = "VIM_LAYER_YANK_OP",
    [VIM_LAYER_INDENT]       = "VIM_LAYER_INDENT",
    [VIM_LAYER_Z]            = "VIM_LAYER_Z",
};

static const char *cfg_layer_name(uint8_t layer) {
    return layer < 16 ? layer_names[layer] : NULL;
}

static const char *mod_name(uint8_t mod) {
    switch (mod) {
        case MOD_BIT_LCTRL: return "MOD_BIT_LCTRL";
        case MOD_BIT_LSFT:  return "MOD_BIT_LSFT";
        case MOD_BIT_LALT:  return "MOD_BIT_LALT";
        case MOD_BIT_LGUI:  return "MOD_BIT_LGUI";
        case MOD_BIT_RCTRL: return "MOD_BIT_RCTRL";
        case MOD_BIT_RSFT:  return "MOD_BIT_RSFT";
        case MOD_BIT_RALT:  return "MOD_BIT_RALT";
        case MOD_BIT_RGUI:  return "MOD_BIT_RGUI";
        default:            return NULL;
    }
}

static const char *label_for(int layer, const char **field) {
#define LBL(f, n) do { if (layer == (int)vim_cfg.f) { *field = #f; return n; } } while (0)
    LBL(base_layer,          "BASE");
    LBL(normal_layer,        "NORMAL");
    LBL(visual_layer,        "VISUAL");
    LBL(visual_line_layer,   "VISUAL_LINE");
    LBL(mouse_layer,         "MOUSE");
    LBL(fn_layer,            "FN");
    LBL(normal_shift_layer,  "NORMAL_SHIFT");
    LBL(visual_shift_layer,  "VISUAL_SHIFT");
    LBL(normal_ctrl_layer,   "NORMAL_CTRL");
    LBL(caps_hold_layer,     "CAPS_HOLD");
    LBL(g_layer,             "G");
    LBL(delete_op_layer,     "D_OP");
    LBL(change_op_layer,     "C_OP");
    LBL(yank_op_layer,       "Y_OP");
    LBL(indent_layer,        "INDENT");
    LBL(z_layer,             "Z_OP");
#undef LBL
    *field = "?";
    return "?";
}

/* 层键输出成 cfg 枚举表达式，普通键输出数值。 */
static void print_value(uint16_t kc) {
    const char *ln = NULL;
    if (IS_QK_TO(kc)) {
        ln = cfg_layer_name((uint8_t)(kc & 0x1F));
        if (ln) { printf("TO(%s)", ln); return; }
    } else if (IS_QK_MOMENTARY(kc)) {
        ln = cfg_layer_name((uint8_t)(kc & 0x1F));
        if (ln) { printf("MO(%s)", ln); return; }
    } else if (IS_QK_LAYER_MOD(kc)) {
        uint8_t layer = (uint8_t)((kc >> 5) & 0x0F);
        uint8_t mod = (uint8_t)(kc & 0x1F);
        const char *mn = mod_name(mod);
        ln = cfg_layer_name(layer);
        if (ln && mn) { printf("LM(%s, %s)", ln, mn); return; }
    }
    printf("0x%04X", kc);
}

int main(void) {
    keymaps_build();   /* 幂等；构造函数已跑过一次，这里再跑确保表就绪 */

    /* 新套件修正（L40 / X-0114）：VISUAL_SHIFT 的 g 是 VIM_VIS_G。 */
    keymaps[vim_cfg.visual_shift_layer][0][POS_G] = VIM_VIS_G;

    /* Fn 优先：VISUAL / VISUAL_LINE 是 TO 独占层，必须显式放行 Fn；
     * NORMAL_SHIFT / VISUAL_SHIFT 高于 fn_layer，也要显式放行（否则 KC_NO 挡住）；
     * FN 层自身也放行 Fn（真机上释放事件仍在 Fn 层解析，否则层关不掉）。 */
    keymaps[VIM_LAYER_VISUAL][0][POS_FN]       = MO(VIM_LAYER_FN);
    keymaps[VIM_LAYER_VISUAL_LINE][0][POS_FN]  = MO(VIM_LAYER_FN);
    keymaps[VIM_LAYER_FN][0][POS_FN]           = MO(VIM_LAYER_FN);
    keymaps[VIM_LAYER_NORMAL_SHIFT][0][POS_FN] = MO(VIM_LAYER_FN);
    keymaps[VIM_LAYER_VISUAL_SHIFT][0][POS_FN] = MO(VIM_LAYER_FN);

    printf("/* keymap 表：编译期常量，链接后位于 .rodata。\n");
    printf(" *\n");
    printf(" * 由 tools/dump_keymaps.c 从原 keymaps_build() 的输出生成；普通键为数值，\n");
    printf(" * 层键写成 TO/MO/LM(VIM_LAYER_*)，层号来源是 impl.c 顶部的配置枚举。\n");
    printf(" * 数组下标用 [VIM_LAYER_*] 指定，改层号枚举后行会自动归位。\n");
    printf(" * 需要改键位时改生成工具后重新 dump，不要手改这一大段。\n");
    printf(" */\n");
    printf("const uint16_t keymaps[16][MATRIX_ROWS][MATRIX_COLS] = {\n");

    /* 用 designator 绑定语义层：改 VIM_LAYER_* 的值时行会自动跟到新下标，
     * 不再依赖“第 N 行就是第 N 层”的隐式约定。 */
    static const uint8_t semantic_layers[16] = {
        VIM_LAYER_BASE, VIM_LAYER_NORMAL, VIM_LAYER_VISUAL, VIM_LAYER_VISUAL_LINE,
        VIM_LAYER_MOUSE, VIM_LAYER_FN, VIM_LAYER_NORMAL_SHIFT, VIM_LAYER_VISUAL_SHIFT,
        VIM_LAYER_NORMAL_CTRL, VIM_LAYER_CAPS_HOLD, VIM_LAYER_G, VIM_LAYER_DELETE_OP,
        VIM_LAYER_CHANGE_OP, VIM_LAYER_YANK_OP, VIM_LAYER_INDENT, VIM_LAYER_Z,
    };
    for (int i = 0; i < 16; i++) {
        uint8_t layer = semantic_layers[i];
        const char *field = "?";
        const char *name = label_for(layer, &field);
        printf("    [%s] = { /* %s (vim_cfg.%s) */\n", cfg_layer_name(layer), name, field);
        printf("        {\n");
        for (int pos = 0; pos < MATRIX_COLS; pos++) {
            if (pos % 12 == 0) printf("            ");
            print_value(keymaps[layer][0][pos]);
            printf(",");
            if (pos % 12 == 11) printf("\n");
            else printf(" ");
        }
        printf("        },\n    },\n");
    }

    printf("};\n");
    return 0;
}
