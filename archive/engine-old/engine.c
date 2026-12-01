/* engine.c — public API entry points (kv_init / kv_kbd / kv_task / queries). */
#include "engine_internal.h"

void kv_init(void) {
    s_enabled = false;
    s_mode = KV_MODE_INSERT;
    reset_pending();
    rec_clear();
    s_last_len = 0;
    s_replaying = false;
    kv_emit_clear();
    kv_emit_reset_reg();   /* 无名寄存器类型复位（design §4.4 p/P 定位） */
}

void kv_set_emit(kv_emit_fn fn) {
    kv_emit_set_fn(fn);
}

kv_result_t kv_kbd(kv_keycode_t kc) {
    if (!s_enabled) return KV_PASSTHROUGH;

    /* loop instead of recursion for strict-clear re-identification */
    for (;;) {
        /* INSERT: every key passes through to the host, including Esc.  The
         * Esc <-> NORMAL toggle is a keyboard-layer concern (the shared keymap
         * layer owns it), so the engine leaves INSERT only via kv_set_mode().
         * MOUSE and any keyboard-layer mode (kv_mode_t >= KV_MODE_MOUSE) is
         * wholly delegated to the keyboard layer. */
        if (s_mode == KV_MODE_INSERT) {
            /* 插入期键入的每个键都是这次「修改」的一部分（`. ` 重放整段插入）。 */
            /* D26：只有**引擎发起**的插入（`s_rec_change` = 录制里有插入入口，即 `i/a/o/s/C/cc…`）
             * 才需要补偿 `Left`；经 Esc/开机路径进入的透传插入不是 Vim 插入，补 `Left` 会把一个
             * 光标键发给宿主（shell/编辑器），故不置位。Esc 本身也不算键入字符。 */
            if (KV_BASIC(kc) != KV_ESC && s_rec_change) s_ins_typed = true;
            rec_push(kc, false);   /* 插入期键入的字符不是计数位 */
            /* 这里**不置** s_rec_change：「是不是修改」由插入入口（T_INSERT）决定。
             * 若在此置位，经 Esc/开机路径进入的插入（录制里没有入口标记）会被提交，
             * 回放时那些字符会被当成**普通模式命令**执行（例如 `X` 变成删字符）——
             * 那是数据损坏，比"不回放"更糟。故该类插入不成为 `.` 目标（已知限制）。 */
            return KV_PASSTHROUGH;
        }
        if (s_mode >= KV_MODE_MOUSE) return KV_PASSTHROUGH;

        if (s_mode == KV_MODE_VISUAL || s_mode == KV_MODE_VISUAL_LINE) {
            /* Pass non-command keys through: the QMK VISUAL layer maps
             * h/j/k/l to Shift+arrow, so motion must reach QMK. */
            return feed_visual(kc) == R_CONSUMED ? KV_CONSUMED : KV_PASSTHROUGH;
        }

        const kv_state_t st_before = s_state;   /* 判定本键是不是计数位（P2-2/D27） */
        kv_feed_t r = feed_normal(kc);
        if (r == R_REIDENTIFY) {
            rec_clear(); /* the discarded prefix must not pollute repeat */
            continue;    /* re-feed in IDLE */
        }

        if (r == R_CONSUMED) {
            if (KV_BASIC(kc) == KV_ESC) {
                rec_clear();
            } else if (kv_is_vim_key(kc) && rec_should_record(kv_classify(kc))) {
                if (rec_is_change(kv_classify(kc), kc)) s_rec_change = true;
                rec_push(kc, kc_is_count_digit(kc, st_before));
            }
            /* 命令结束（回到 Idle）才提交：只有含「修改」的录制才成为 `.` 的目标，
             * 否则**丢弃本次录制**（s_last 保留）—— 裸移动/复制不得夺走 `.` 的目标。 */
            if (s_state == ST_IDLE && s_rec_len > 0 && s_mode != KV_MODE_INSERT) {
                if (s_rec_change) rec_commit(); else rec_clear();
            }
            /* 进入 INSERT 时**不**清录制：留到退出插入时提交（design §4.14）。 */
            return KV_CONSUMED;
        }
        if (s_rec_len > 0) rec_clear(); /* pass-through abandons a partial prefix */
        return KV_PASSTHROUGH;
    }
}

void kv_task(uint32_t now_ms) {
    kv_emit_service(now_ms);
}

kv_mode_t kv_get_mode(void) { return s_mode; }
bool      kv_vim_enabled(void) { return s_enabled; }
bool      kv_pending(void) { return s_state != ST_IDLE; }
bool      kv_visual_count_pending(void) { return s_visual_digits > 0 || s_visual_gp; }
void      kv_visual_cancel(void) {
    // 与 kv_cancel() 等价：作废未完成输入（计数/操作符/g 前缀）+ 丢弃 repeat 记录。
    // s_visual_digits / s_visual_gp 由 reset_pending() 一并清零。
    kv_cancel();
}

void kv_set_mode(kv_mode_t m) {
    /* 只在**明确回到 NORMAL** 时提交：切到 MOUSE（鼠标层）不得把插入从中间劈开并
     * 吞掉后半段（P1-2）。design §4.14：提交点是 INSERT→NORMAL 转换。 */
    if (m == KV_MODE_NORMAL) rec_commit_insert();
    s_mode = m;
    abort_input();
}
void kv_enable(void) { s_enabled = true; abort_input(); s_mode = KV_MODE_INSERT; }
void kv_disable(void) { s_enabled = false; abort_input(); kv_emit_clear(); }

void kv_cancel(void) {
    rec_commit_insert(); /* glue 先调 kv_cancel() 再 kv_set_mode()：提交必须在这里发生 */
    abort_input();
}

