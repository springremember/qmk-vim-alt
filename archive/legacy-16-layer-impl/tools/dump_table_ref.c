#include <stdio.h>
#include <stdint.h>
#include <string.h>
enum { VIM_LAYER_BASE=0, VIM_LAYER_NORMAL, VIM_LAYER_VISUAL, VIM_LAYER_VISUAL_LINE,
       VIM_LAYER_MOUSE, VIM_LAYER_FN, VIM_LAYER_NORMAL_SHIFT, VIM_LAYER_VISUAL_SHIFT,
       VIM_LAYER_NORMAL_CTRL, VIM_LAYER_CAPS_HOLD, VIM_LAYER_G, VIM_LAYER_DELETE_OP,
       VIM_LAYER_CHANGE_OP, VIM_LAYER_YANK_OP, VIM_LAYER_INDENT, VIM_LAYER_Z };
#include "keymap_source.c"
int main(void) {
    keymaps_build();
    keymaps[vim_cfg.visual_shift_layer][0][POS_G] = VIM_VIS_G;
    const int fl[] = {VIM_LAYER_VISUAL, VIM_LAYER_VISUAL_LINE, VIM_LAYER_FN,
                      VIM_LAYER_NORMAL_SHIFT, VIM_LAYER_VISUAL_SHIFT};
    for (unsigned i = 0; i < sizeof(fl)/sizeof(fl[0]); i++)
        keymaps[fl[i]][0][POS_FN] = MO(VIM_LAYER_FN);
    fwrite(keymaps, 1, sizeof(keymaps), stdout);
    return 0;
}
