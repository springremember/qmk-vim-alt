/* probe_char_key.c — 验证 is_char_key 的 HID 上界（0x7C00）。 */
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

static void vim_on_insert(void) {
    test_init();
    test_press(POS_FN); test_tap(POS_CAPS); test_release(POS_FN);
    host_clear_frames();
}

int main(void) {
    /* 鼠标/媒体自定义码 0x7C10 不算字符键：i<Esc> 空插入不补 Left。 */
    vim_on_insert();
    test_tap_keycode(KC_VOLD);
    dump("insert: VOLD (consumer key)");
    test_tap(POS_ESC);
    dump("Esc after VOLD (expect no Left)");

    /* F5 是键盘 HID 键（<0x7C00），按 §2.0.1 的“非修饰/非层 HID 键”口径算字符键。 */
    vim_on_insert();
    test_tap(POS_F5);
    dump("insert: F5 (keyboard HID)");
    test_tap(POS_ESC);
    dump("Esc after F5 (expect Left, broad HID 口径)");
    return 0;
}
