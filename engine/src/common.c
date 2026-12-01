/* state.c — engine state definitions and small helpers. */
#include "engine_internal.h"

bool       s_enabled;
kv_mode_t  s_mode;
kv_state_t s_state;
kv_ctx_t   s_ctx;

/* repeat recording */
#define REC_MAX 64
kv_keycode_t s_rec[REC_MAX];
bool         s_rec_iscnt[REC_MAX]; /* 该位是不是**计数位**（P2-2/D27，见 kc_is_count_digit） */
int          s_rec_len;
bool         s_rec_change; /* 本次录制里是否含「修改缓冲区」的命令 */
bool         s_rec_overflow; /* 录制超 REC_MAX ⇒ 本次修改不得提交（§4.14 #6） */
bool         s_ins_typed;    /* 本次插入里是否真的键入了字符（D26 补偿 Left 的判据） */
int          s_ins_count;    /* 插入入口的计数（P2-3/D28，design §4.16；默认 1） */
kv_keycode_t s_last[REC_MAX];
bool         s_last_iscnt[REC_MAX];
int          s_last_len;
bool         s_replaying;
int          s_last_cost;   /* 上一次回放实测发出的键数（P2-4：整次回放的预算判据） */


/* VISUAL_LINE / VISUAL state kept only for reset bookkeeping. */
uint8_t s_visual_digits;
bool    s_visual_gp;

void reset_pending(void) {
    kv_ctx_reset(&s_ctx);
    s_state = ST_IDLE;
}

int digit_of(kv_keycode_t kc) {
    return (kc == KV_0) ? 0 : (int)(kc - KV_1 + 1);
}

/* 该键是不是**计数位**（P2-2/D27）：由按下它时解析器的状态决定。
 * 计数态（ST_CNT/ST_OPCNT/ST_ANGCnt）里的数字（含 `0`）都是计数；
 * ST_IDLE/ST_OP/ST_ANG 里的 `1..9` 是计数起始，而 `0` 是 `0` 动作（T_ZERO）——
 * **必须保留**：`d0` 的 `0` 若被当成计数删掉，`d03.` 会退化成待决的 `3d`（数据损坏）。 */
bool kc_is_count_digit(kv_keycode_t kc, kv_state_t st_before) {
    switch (st_before) {
        case ST_CNT: case ST_OPCNT: case ST_ANGCnt:
            return kv_classify_digit(kc) == T_DIGIT;
        case ST_IDLE: case ST_OP: case ST_ANG:
            return kv_classify(kc) == T_COUNT;
        default:
            return false;
    }
}

/* 数字键码：1..9 → KV_1..KV_9，0 → KV_0（`N.` 的 N ≤ 99，最多两位）。 */
kv_keycode_t digit_kc(int d) {
    return (d == 0) ? KV_0 : (kv_keycode_t)(KV_1 + d - 1);
}

/* Fold two counts by multiplication, clamped so the emitted key sequence can
 * never overflow the non-blocking queue (design #2; 2d3w = d6w). */
int fold_counts(int n, int n2) {
    int r = n * n2;
    if (r > 99) r = 99;
    return r;
}

kv_motion_t motion_of(kv_keycode_t kc) {
    switch (kc) {
        case KV_H:       return M_H;
        case KV_J:       return M_J;
        case KV_K:       return M_K;
        case KV_L:       return M_L;
        case KV_W:       return M_W;
        case KV_C_W:     return M_WBIG;
        case KV_B:       return M_B;
        case KV_C_B:     return M_BBIG;
        case KV_E:       return M_E;
        case KV_C_E:     return M_EBIG;
        case KV_0:       return M_ZERO;
        case KV_C_CARET: return M_CARET;
        case KV_C_DLR:   return M_DOLLAR;
        case KV_C_G:     return M_G_BIG;
        default:         return M_NONE;
    }
}

