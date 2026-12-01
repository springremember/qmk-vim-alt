/* probe_mods.c — §4.1 修饰恢复探针（测试套件未覆盖的行为）。 */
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
    test_press(POS_FN);
    test_tap(POS_CAPS);          /* Fn+Caps = VIM_TOGGLE */
    test_release(POS_FN);
    host_clear_frames();
    test_tap(POS_ESC);           /* Insert 内 Esc → Normal，零帧 */
    host_clear_frames();
}

int main(void) {
    vim_on_normal();
    test_press(POS_LCTL);
    dump("Ctrl down");
    test_tap(POS_F);             /* VIM_CTRL_F → PGDN，发完应静默恢复 Ctrl */
    dump("Ctrl+F (PageDown)");
    test_tap(POS_C);             /* 仍按住 Ctrl：应为 Ctrl+C */
    dump("then C (expect LCTL:KC_C)");
    test_release(POS_C);
    test_release(POS_LCTL);
    dump("release");

    vim_on_normal();
    test_press(POS_LSFT);
    dump("Shift down");
    test_tap(POS_D);             /* VIM_D_UPPER → Shift+End, Ctrl+X */
    dump("Shift+D");
    test_tap(POS_F5);            /* 仍按住 Shift：应为 Shift+F5 */
    dump("then F5 (expect LSFT:KC_F5)");
    test_release(POS_F5);
    test_release(POS_LSFT);
    dump("release");
    return 0;
}
