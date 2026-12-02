/* probe_fn_layers.c — 验证 Fn 在 VISUAL / VISUAL_LINE / NORMAL_SHIFT / VISUAL_SHIFT 可用。 */
#include "stub/qmk.h"
#include <stdio.h>

static void dump(const char *tag) {
    printf("--- %s: %d frames, held F1=%d, mode-layer-state=0x%04X\n",
           tag, host_frame_count(), host_key_held(KC_F1), (unsigned)layer_state);
    for (int i = 0; i < host_frame_count(); i++) {
        const frame_t *f = host_frame(i);
        printf("  [%02X:", f->mods);
        for (int k = 0; k < 6; k++) if (f->keys[k]) printf(" %04X", f->keys[k]);
        printf(" ]\n");
    }
    host_clear_frames();
}

static void vim_on(void) {
    test_init();
    test_press(POS_FN); test_tap(POS_CAPS); test_release(POS_FN);
    host_clear_frames();
}

int main(void) {
    /* VISUAL：直接 layer_move 进 VISUAL（不经 V） */
    vim_on(); layer_move(vim_cfg.visual_layer);
    test_press(POS_FN); dump("visual: Fn down");
    test_press(POS_1); dump("visual: Fn+1 (expect F1)");
    test_release(POS_1); test_release(POS_FN); dump("visual: release");

    /* VISUAL_LINE */
    vim_on(); layer_move(vim_cfg.visual_line_layer);
    test_press(POS_FN); test_press(POS_1); dump("vline: Fn+1 (expect F1)");
    test_release(POS_1); test_release(POS_FN);

    /* NORMAL_SHIFT：Shift 按住进 LM 层 */
    vim_on(); test_tap(POS_ESC); host_clear_frames();
    test_press(POS_LSFT); host_clear_frames();
    test_press(POS_FN); dump("normal_shift: Fn down");
    test_press(POS_1); dump("normal_shift: Fn+1 (expect F1)");
    test_release(POS_1); test_release(POS_FN); test_release(POS_LSFT);

    /* VISUAL_SHIFT：先 V 进 VISUAL，再 Shift，再 Fn+1 */
    vim_on(); test_tap(POS_ESC); test_tap(POS_V); host_clear_frames();
    test_press(POS_LSFT); host_clear_frames();
    test_press(POS_FN); test_press(POS_1); dump("visual_shift: Fn+1 (expect F1)");
    test_release(POS_1); test_release(POS_FN); test_release(POS_LSFT);
    return 0;
}
