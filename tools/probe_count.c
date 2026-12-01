/* probe_count.c — §2.0.1 count 生命周期探针（套件未覆盖的组合）。 */
#include "stub/qmk.h"
#include <stdio.h>

static void dump(const char *tag) {
    printf("--- %s: %d frames\n", tag, host_frame_count());
    for (int i = 0; i < host_frame_count(); i++) {
        const frame_t *f = host_frame(i);
        printf("  [%02X:", f->mods);
        for (int k = 0; k < 6; k++) if (f->keys[k]) printf(" %04X", f->keys[k]);
        printf(" ]\n");
    }
    host_clear_frames();
}

static void vim_on_normal(void) {
    test_init();
    test_press(POS_FN); test_tap(POS_CAPS); test_release(POS_FN);
    host_clear_frames();
    test_tap(POS_ESC);
    host_clear_frames();
}

int main(void) {
    /* 透传键不清 count（§2.0.1） */
    vim_on_normal();
    test_tap_keycode(VIM_3);
    test_tap(POS_F5);
    dump("3 then F5 (F5 pass-through)");
    test_tap(POS_J);
    dump("then j (expect DOWN x3)");

    /* Ctrl+F 是命令：执行后清 count */
    vim_on_normal();
    test_tap_keycode(VIM_3);
    test_press(POS_LCTL);
    test_tap(POS_F);
    test_release(POS_LCTL);
    dump("3 then Ctrl+F (PageDown)");
    test_tap(POS_J);
    dump("then j (expect DOWN x1)");

    /* 进鼠标层清 count */
    vim_on_normal();
    test_tap_keycode(VIM_3);
    test_tap(POS_RALT);           /* 短按进 MOUSE */
    dump("3 then RAlt short (enter mouse)");
    test_tap(POS_RALT);           /* 短按回 NORMAL */
    dump("RAlt short again (back normal)");
    test_tap(POS_J);
    dump("then j (expect DOWN x1)");

    /* G 层非 g 回退：切回 Normal 清 count */
    vim_on_normal();
    test_tap_keycode(VIM_3);
    test_tap(POS_G);
    dump("3 then g (enter G)");
    test_tap(POS_Q);              /* G 层非 g：回 Normal 重识别 q */
    dump("then q (fallback, swallowed)");
    test_tap(POS_J);
    dump("then j (expect DOWN x1)");
    return 0;
}
