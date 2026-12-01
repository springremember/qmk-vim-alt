/* visual.c — VISUAL / VISUAL-LINE state machine (restored). */
#include <stdint.h>
#include <stdbool.h>
#include "engine_internal.h"

#define KV_VLINE_MAX_OFF 100
#define KV_VCHAR_MAX_OFF 100

static int  s_vl_off;
static bool s_vl_up;
static bool s_vl_abs;
static int  s_v_lo;
static int  s_v_hi;
static bool s_v_end_r;
static bool s_v_abs;
static bool s_v_word_ok;
/* D22：宿主光标是否比 Vim 光标**右一列**。`v` 的预选把宿主光标放到 A+1；
 * 此后只把光标在垂直/词方向搬动、不重锚的动作（`j`/`k`/`w`/`e`/`$`）都保持这个 +1；
 * `0`/`^` 把宿主光标送到列 0（= Vim 光标）所以 +1 消失。Esc 只需要这一个比特
 * 就能补对落点，**不需要 lo/hi 偏移**（后者已被纵向动作作废为 s_v_abs）
 * —— 这正是 `vj<Esc>x` 此前删错字符的原因。 */
static bool s_v_rt1;

/* 字符级偏移上限（同 KV_VLINE_MAX_OFF 的理由）：单条命令的键码数受发送队列
 * EMIT_CAP=256 限制，溢出静默丢键。到上限后**拒绝继续扩展**（不发键），而不是
 * 发出错乱的重锚。计数 ≤99、|lo|/|hi| ≤100 ⇒ 单条命令 ≤~105 键。 */
#define KV_VCHAR_MAX_OFF 100


static void vchar_reset(void) {
    s_v_lo = 0; s_v_hi = 0; s_v_end_r = true; s_v_abs = true; s_v_word_ok = false;
    s_v_rt1 = false;
}

/* 进入字符级 VISUAL（`v` 已发 Shift+Right）：宿主选区 = 光标下 1 字符。 */
static void vchar_enter(void) {
    s_v_lo = 0; s_v_hi = 1; s_v_end_r = true; s_v_abs = false; s_v_word_ok = true;
    s_v_rt1 = true;
}

/* 重置两套可视状态。所有进入/离开可视、模式切换、kv_init、V/v 切换都经此
 * （design §4.9）：字符级偏移若不同步清掉，会把上一次的选区状态泄漏给下一次。 */
static void vline_reset(void) {
    s_vl_off = 0; s_vl_up = false; s_vl_abs = false;
    vchar_reset();
}

/* 行选移动：把 off 从 s_vl_off 变成 s_vl_off±n，并让宿主字符选区**始终覆盖整行**。
 * 重锚只在方向翻转时发生（键数受当前 |off| 限制），不做全量重建。 */
static void vline_move(bool up, int n) {
    if (n < 1) n = 1;
    if (n > 99) n = 99;
    /* 发送队列预算（design §4.4）：本函数随后至多发 n+3 键（重锚骨架 + 贴边键），
     * 按剩余预算截断 n —— 否则连续大计数行选动作会撑爆 256 格队列并静默丢键。 */
    n = kv_emit_clamp_n(n, 3, 1);
    if (s_vl_abs) {                       /* 行号未知：只做纵向扩展 + 按活动端所在边界收边 */
        kv_emit_vline_move(up, n);
        if (s_vl_up) kv_emit_vline_move_head();   /* gg 之后：活动端是上边界 → 贴行首 */
        else         kv_emit_vline_move_tail();   /* G  之后：活动端是下边界 → 贴行尾 */
        return;
    }
    int off = s_vl_off + (up ? -n : n);
    if (off >  KV_VLINE_MAX_OFF) off =  KV_VLINE_MAX_OFF;
    if (off < -KV_VLINE_MAX_OFF) off = -KV_VLINE_MAX_OFF;
    n = off - s_vl_off;                   /* 实际移动行数（受跨度上限约束） */
    if (n == 0) return;                   /* 已到跨度上限：不再扩展（不发键） */
    up = (n < 0); if (up) n = -n;
    if (!up && !s_vl_up) {                /* DOWN 态向下：直接扩展 */
        kv_emit_vline_move(false, n);
        kv_emit_vline_move_tail();
    } else if (!up) {                     /* UP 态向下：越过 A 后重锚回 DOWN */
        if (off > 0) { kv_emit_vline_reanchor(false, s_vl_off, off); s_vl_up = false; }
        else         { kv_emit_vline_move(false, n); }
    } else if (s_vl_up) {                 /* UP 态向上：直接扩展 */
        kv_emit_vline_move(true, n);
    } else {                              /* DOWN 态向上：越过 A 后重锚到 UP */
        if (off >= 0) { kv_emit_vline_move(true, n); kv_emit_vline_move_tail(); }
        else          { kv_emit_vline_reanchor(true, s_vl_off, off); s_vl_up = true; }
    }
    s_vl_off = off;
}

/* 行选内的移动键 → 纵向行数；h/l/0/^/$ 不改行范围（真实 Vim 亦然），无输出。 */
static void vline_motion(kv_keycode_t kc, int n) {
    switch (kc) {
        case KV_J: case KV_W: case KV_E: case KV_C_W: case KV_C_E: vline_move(false, n); break;
        case KV_K: case KV_B: case KV_C_B:                          vline_move(true,  n); break;
        default: break;
    }
}

/* ---- 字符级 VISUAL 移动（design §4.9，缺陷 D1）-------------------------------
 * 宿主半开选区 [lo,hi)（相对 A），光标在 hi（end_r）或 lo（!end_r）。
 * 向右/向左移动 n 时：
 *   同向（光标所在端继续外扩）→ 直接 Shift+方向 ×n，偏移同步 ±n。
 *   反向但**不越过锚点**   → 直接 Shift+方向 ×n（宿主会收缩选区）。
 *   反向**越过锚点**       → 必须重锚：`Esc` 把选区塌到活动端（= 光标），
 *      用不带 Shift 的方向键把光标移到"锚点外侧一格"，再 Shift+方向 扩到目标。
 *      否则宿主 Shift+方向 会把半开选区塌成空 → Ctrl+X 退化成剪切整行（数据损坏）。
 * 偏移超过 KV_VCHAR_MAX_OFF 时**拒绝扩展**（不发键、不改状态），与 vline_move 同。 */
static void vchar_move(bool right, int n) {
    /* h/l 之后光标落在**选区边界**上（右移=右端 ⇒ 仍是 Vim 光标+1；左移或向左重锚后
     * 落在最左端 = Vim 光标）。为稳妥统一按"不一定 +1"处理：右端情形由下面的
     * `!s_v_abs && s_v_end_r` 分支负责补 `←`，不依赖 s_v_rt1。 */
    s_v_rt1 = false;
    if (n < 1) n = 1;
    if (n > 99) n = 99;
    /* 发送队列预算（design §4.4）：本函数最多发 n+2 键（重锚路径的 Esc + Shift+方向），
     * 按剩余预算截断 n —— 否则连续大计数动作会把 256 格队列撑到顶并静默丢键。 */
    n = kv_emit_clamp_n(n, 2, 1);
    if (s_v_abs) {                        /* 偏移已失效：旧的"每步一个 Shift+方向" */
        for (int i = 0; i < n; i++) kv_emit_visual_motion(right ? KV_L : KV_H);
        return;
    }
    const int lo = s_v_lo, hi = s_v_hi, w = hi - lo;
    if (right) {
        if (s_v_end_r) {                  /* 光标在右端：直接向右扩 */
            if (hi + n > KV_VCHAR_MAX_OFF) return;   /* 到上限：拒绝扩展 */
            for (int i = 0; i < n; i++) kv_emit_visual_motion(KV_L);
            s_v_hi = hi + n;
        } else if (lo + n < hi) {         /* 光标在左端、尚未越过锚点：直接收缩 */
            for (int i = 0; i < n; i++) kv_emit_visual_motion(KV_L);
            s_v_lo = lo + n;
        } else {                          /* 越过锚点：重锚到"光标在右端" */
            const int nhi = hi + n - w + 1;
            if (nhi > KV_VCHAR_MAX_OFF) return;
            kv_emit_visual_reanchor_right(w, n);
            s_v_lo = hi - 1;
            s_v_hi = nhi;
            s_v_end_r = true;
        }
    } else {
        if (!s_v_end_r) {                 /* 光标在左端：直接向左扩 */
            if (lo - n < -KV_VCHAR_MAX_OFF) return;
            for (int i = 0; i < n; i++) kv_emit_visual_motion(KV_H);
            s_v_lo = lo - n;
        } else if (hi - n > lo) {         /* 光标在右端、尚未越过锚点：直接收缩 */
            for (int i = 0; i < n; i++) kv_emit_visual_motion(KV_H);
            s_v_hi = hi - n;
        } else {                          /* 越过锚点：重锚到"光标在左端" */
            const int nlo = hi - 1 - n;
            if (nlo < -KV_VCHAR_MAX_OFF) return;
            kv_emit_visual_reanchor_left(w, n);
            s_v_hi = lo + 1;
            s_v_lo = nlo;
            s_v_end_r = false;
        }
    }
    /* 只有"光标在右端"时宿主光标才恰在 Vim 光标右侧一格（D12 词动作的前提）。 */
    s_v_word_ok = s_v_end_r;
}

/* 字符级 VISUAL 移动分派。h/l 走偏移状态机；词/纵向/0/^/$/G 的目标列依赖文本，
 * 无法用相对偏移建模 —— 按 design §4.9 回退到旧的"每步一个 Shift+方向"，并把偏移
 * 标记为失效（绝不发错误的重锚）。词前向（w/e/W/E）与 0/^/$ 在状态仍可信时做一次
 * 重锚，修正 D12 / 左端包含锚字符的差一。 */
static void vchar_motion(kv_keycode_t kc, int n) {
    switch (kc) {
        case KV_H: vchar_move(false, n); return;
        case KV_L: vchar_move(true,  n); return;
        case KV_W: case KV_E: case KV_C_W: case KV_C_E:
            if (s_v_word_ok) {
                /* D12：先 Shift+Left 把宿主光标移到 Vim 光标列，再 Ctrl+Shift+Right
                 * 从**正确列**起算词动作，最后 Shift+Right 把目标字符纳入半开选区。
                 * 每次 3 键：`v99w` = 297 键 > EMIT_CAP(256)，故按剩余预算截断计数
                 * （design §4.4：确定性截断，绝不静默丢键）。 */
                n = kv_emit_clamp_n(n, 0, 3);
                for (int i = 0; i < n; i++) kv_emit_visual_word_fwd_anchor();
            } else {
                n = kv_emit_clamp_n(n, 0, 1);
                for (int i = 0; i < n; i++) kv_emit_visual_motion(kc);
            }
            s_v_abs = true;   /* 目标列未知：后续 h/l 回退 */
            return;
        case KV_B: case KV_C_B:
            /* D19：后向词动作。宿主光标在**右端**时（刚 `v` 或刚向右扩选），直接
             * Ctrl+Shift+Left 会从 c+1 回到 c（= 锚点）→ 选区塌成空 → Ctrl+X 剪切整行。
             * 此时先 `Esc, Shift+Left` 把锚点挪到右端、宿主光标落到 hi−1 = Vim 光标，
             * 再 Ctrl+Shift+Left×n，与真实 Vim 逐字一致（实测 vbd/v2bd/vlbd 各列一致）。
             * 宿主光标已在**左端**时（上一动作是向左/词动作已越锚），锚点本就在右端，
             * 直接 Ctrl+Shift+Left×n 才是正确且不塌的。 */
            if (!s_v_abs && s_v_end_r) {
                n = kv_emit_clamp_n(n, 2, 1);   /* Esc, Shift+Left + 1×n */
                kv_emit_visual_word_back_anchor(n);
                s_v_end_r = false;    /* 锚点现在在右端：活动端变成左端 */
            } else {
                n = kv_emit_clamp_n(n, 0, 1);
                for (int i = 0; i < n; i++) kv_emit_visual_motion(kc);
            }
            s_v_abs = true; s_v_word_ok = false;
            return;
        case KV_0: case KV_C_CARET:
            if (!s_v_abs && s_v_end_r) kv_emit_visual_zero_from_right(s_v_hi - s_v_lo);
            else                       kv_emit_visual_motion(kc);
            s_v_abs = true; s_v_word_ok = false;
            s_v_rt1 = false;   /* 宿主光标到列 0 = Vim 光标，+1 消失 */
            return;
        case KV_C_DLR:
            /* 光标在左端时锚点在右端，直接 Shift+End 会漏掉锚字符 → 先重锚。 */
            if (!s_v_abs && !s_v_end_r) kv_emit_visual_dollar_from_left(s_v_hi - s_v_lo);
            kv_emit_visual_motion(KV_C_DLR);
            s_v_abs = true; s_v_word_ok = false;
            s_v_rt1 = true;    /* Shift+End 落在末字符**之后** = Vim $ 位置 +1 */
            return;
        case KV_K:
            /* D24：向上移动会保持宿主的 +1 列，于是选区左端（光标端）比 Vim
"
             * 右一列 ⇒ `vky`/`vkd` 的内容不符（VBLOCK，缓冲区/寄存器可见）。
"
             * 先 `Esc, Shift+Left` 把锚点翻到右端、宿主光标落到 **Vim 所在列**，
"
             * 再 Shift+Up×n 就与 Vim 完全一致。`j` 不需要：光标落在右端，宿主的
"
             * "末字符之后"约定正好等于 Vim 的闭区间。 */
            if (!s_v_abs && s_v_end_r) {
                kv_emit_tap(KV_ESC);
                kv_emit_tap(KV_LSFT_KC(KV_LEFT));
                s_v_rt1 = false;   /* 光标已在 Vim 所在列，+1 消失 */
            }
            n = kv_emit_clamp_n(n, 2, 1);   /* 至多 2 键骨架 + Shift+Up×n */
            for (int i = 0; i < n; i++) kv_emit_visual_motion(kc);
            s_v_abs = true; s_v_word_ok = false;
            return;
        case KV_J:
            /* 向下时光标落在右端：只作废 lo/hi 偏移，**保持** s_v_rt1。 */
            n = kv_emit_clamp_n(n, 0, 1);
            for (int i = 0; i < n; i++) kv_emit_visual_motion(kc);
            s_v_abs = true; s_v_word_ok = false;
            return;
        case KV_C_G:
        default:
            n = kv_emit_clamp_n(n, 0, 1);
            for (int i = 0; i < n; i++) kv_emit_visual_motion(kc);
            s_v_abs = true; s_v_word_ok = false;
            s_v_rt1 = false;   /* 绝对位置：无法保证 +1 */
            return;
    }
}


kv_feed_t feed_visual(kv_keycode_t kc) {
    kv_token_t t = kv_classify(kc);
    const bool vline = (s_mode == KV_MODE_VISUAL_LINE);
    // Esc 永远退出可视（design §4.9），**必须先于 g 前缀分支**：否则 `v g Esc` 会被
    // 当作"g 后接非法键"吞掉、退不出可视（第 3 轮对抗审核 D）。
    if (KV_BASIC(kc) == KV_ESC) {
        /* 真实 Vim：Esc 取消选区。宿主在 Shift 扩展后保留高亮选区，不取消则
         * 下一个按键会替换它（第 3 轮审核 D8）。 */
        kv_emit_tap(KV_ESC);   /* 字符级也要取消宿主选区（D13）：否则下一个键会替换整个选区 */
        /* D20：真实 Vim 的可视 Esc 取消选区后把光标留在**活动端**（= 它原本所在
         * 的那个字符上）；而宿主的光标在最后一个选中字符**之后**，
         * 所以只差一格（cur_end=R 时补一个 `←`；cur_end=L 时两者已重合）。
         * 不补的话 `vll<Esc>x` 会删到下一个字符（缓冲区可见）。 */
        if (vline) {
            /* D23：Vim 的**行可视** Esc 把光标送到**选区起点的行首**（最上行、列 0）；
             * 宿主停在活动端行的**行尾**，紧接 `x`/`s` 会删掉换行并**并行**
             * （`V<Esc>x`@L1 模型 `L1L2\n…`、Vim `1\nL2…`，缓冲区可见）。
             * DOWN 态（锚在 A 行）需 `Up×off`；UP 态光标本就在最上行。 */
            if (!s_vl_abs) {
                /* 预算（design §4.4）：Up×off 至多 100 键；这里可以**少发到 0**（不是带计数
                 * 命令的"至少 1 次"），预算里预扣随后的 Home 与 Esc 两个固定键。 */
                if (!s_vl_up && s_vl_off > 0) {
                    int up = s_vl_off, room = kv_emit_room() - 2;   /* 预留 Home, Esc */
                    if (room < 0) room = 0;
                    if (up > room) up = room;
                    if (up > 0) kv_emit_taps(KV_UP, up);
                }
                kv_emit_tap(KV_HOME);
            }
        } else if (s_v_rt1 || (!s_v_abs && s_v_end_r)) kv_emit_tap(KV_LEFT);
        s_mode = KV_MODE_NORMAL;
        s_visual_digits = 0;
        s_visual_gp     = false;
        vline_reset();
        reset_pending();
        return R_CONSUMED;
    }
    // g 前缀已按下：第二击 g = gg（发 Ctrl+Shift+Home）；其它键按非法键吞掉。
    // 必须先于 T_g_LOWER 分支判定，否则第二个 g 只会再次设置前缀。
    if (s_visual_gp) {
        s_visual_gp     = false;
        s_visual_digits = 0;
        s_ctx.count     = 0;
        if (t == T_g_LOWER) { // gg：只认小写 g（Shift+G 不是 gg 的第二击）
            if (vline) {
                /* 行选：范围 = [文首, A]。abs 之后 off 未知，按 UP 分支尽力处理。 */
                kv_emit_vline_gg(s_vl_abs ? true : s_vl_up, s_vl_off);
                s_vl_up = true; s_vl_abs = true;
            } else {
                kv_emit_tap(KV_CS(KV_HOME));
                s_v_abs = true; s_v_word_ok = false;   /* gg 是绝对位置：偏移失效 */
            }
            reset_pending();
            return R_CONSUMED;
        }
        // design §4.9：`gg` 之外的第二击按非法键处理 —— 吞掉、不产生任何输出，
        // 并（按"非法键立即消费计数"）清掉计数与 g 前缀。
        reset_pending();
        return R_CONSUMED;
    }
    // 0 在计数中作数字（design §4.3/§4.9）：已有位数时把 0 当数字处理
    if (t == T_ZERO && s_visual_digits > 0) t = T_COUNT;
    /* design §4.8/§4.9: 可视模式同样支持"独立移动 ×n" —— 计数以 s_ctx.count 累积
     * （ST_CNT 在 feed_normal 里收集），这里按 n 重复对应基础序列。 */
    // design §4.9: 数字先在可视模式内累积（与 §4.8 一致，最多 2 位）；
    // 累积不算多键 pending（kv_pending() 在 Visual 下恒为 false）。
    if (t == T_COUNT) {
        if (s_visual_digits < 2) { // 上限 2 位（≤99）；第 3 位起忽略
            s_ctx.count = (s_ctx.count < 100 ? s_ctx.count : 99) * 10 + digit_of(kc);
            if (s_ctx.count > 99) s_ctx.count = 99;
            s_visual_digits++;
        }
        return R_CONSUMED;
    }
    if (t == T_g_LOWER) { // gg 前缀（design §4.9）：可视模式内自行处理
        s_visual_gp = true;
        return R_CONSUMED;
    }
    // 非数字键立即消费计数（design §4.9）：含非法键与透传键；
    // 计数位数清 0，使其不泄漏到更后面的 motion。
    s_visual_digits = 0;
    const int n = kv_ctx_n(&s_ctx);
    /* design §4.9: 动作后退出可视（Vim 语义）—— y/d/x/p 回 NORMAL，c/s 回 NORMAL 再进 INSERT。
     * 行选下动作前先把"整行"选中（Home+Shift+End），使 d/y/c/s 作用于整行。 */
    /* design §4.9：动作后退出可视（Vim 语义）。行选下动作与选区方向无关：
     * kv_emit_vline_action 统一按"整行 + 行尾换行"处理。 */
    if (kc == KV_D || kc == KV_X) {
        if (vline) kv_emit_vline_action(KV_D, s_vl_up); else kv_emit_visual_cut();
        s_mode = KV_MODE_NORMAL; vline_reset(); reset_pending(); return R_CONSUMED;
    }
    if (kc == KV_Y) {
        if (vline) kv_emit_vline_action(KV_Y, s_vl_up);
        else {
            kv_emit_visual_yank();
            /* D20：真实 Vim 的可视 `y` 把光标留在选区起点（最左端），
             * 否则 `vlyp` 会粘到错位置（缓冲区可见）。 */
            if (!s_v_abs && s_v_end_r) kv_emit_taps(KV_LEFT, s_v_hi - s_v_lo);
        }
        s_mode = KV_MODE_NORMAL; vline_reset(); reset_pending(); return R_CONSUMED;
    }
    if (kc == KV_C) {
        if (vline) kv_emit_vline_action(KV_C, s_vl_up); else kv_emit_visual_change();
        s_mode = KV_MODE_INSERT; vline_reset(); reset_pending(); return R_CONSUMED;
    }
    if (kc == KV_S) {
        /* 真实 Vim：V s ≡ V c（删整行 + 留一个空行 + Insert），不再只删 1 字符。 */
        if (vline) kv_emit_vline_action(KV_C, s_vl_up); else kv_emit_visual_change(); /* Vim: 字符级 s ≡ c */
        s_mode = KV_MODE_INSERT; vline_reset(); reset_pending(); return R_CONSUMED;
    }
    /* 真实 Vim 的可视模式里 `p` 与 `P` **同义**（都用寄存器覆盖选区）；旧实现只匹配小写
     * `p`，`P` 落到"非法键 → 吞掉"，`vllP`/`VjP` 什么都不做（独立审查 P1-6）。 */
    if (kc == KV_P || kc == KV_C_P) {
        if (vline) kv_emit_vline_action(KV_P, s_vl_up); else kv_emit_visual_paste();
        s_mode = KV_MODE_NORMAL; vline_reset(); reset_pending(); return R_CONSUMED;
    }
    if (t == T_VISUAL) {
        /* 真实 Vim：VISUAL 内按 V 切到行选；VISUAL_LINE 内按 v 切回字符选（不发键）。 */
        if (vline) {
            /* Vim 的 `Vv` 切回字符选并立刻选中光标下 1 字符 */
            if (kc == KV_V) { s_mode = KV_MODE_VISUAL; vline_reset(); kv_emit_visual_enter(); vchar_enter(); }
        } else if (kc == KV_C_V) {
            s_mode = KV_MODE_VISUAL_LINE;
            vline_reset();
            kv_emit_visual_line_enter();
        }
        s_visual_digits = 0;
        reset_pending();
        return R_CONSUMED;
    }
    switch (t) {
        case T_MOTION: case T_ZERO: case T_CARET: case T_DOLLAR:
            if (vline) {
                vline_motion(kc, n);  /* 行选：整行推进 n 行（h/l/0/^/$ 不改行范围） */
            } else {
                vchar_motion(kc, n);  /* 字符级：偏移状态机 + 重锚（D1/D12） */
            }
            s_visual_digits = 0; /* 计数已消费 */
            reset_pending();
            return R_CONSUMED;
        case T_G_BIG: /* G 丢计数（readme §5）：无论 n 都只发一次 */
            if (vline) {
                /* 行选：范围 = [A, 文末]。abs 之后 off 未知，按 DOWN 分支尽力处理。 */
                kv_emit_vline_G(s_vl_abs ? false : s_vl_up, s_vl_off);
                s_vl_up = false; s_vl_abs = true;
            } else {
                vchar_motion(KV_C_G, 1);  /* G 是绝对位置：偏移失效（design §4.9） */
            }
            s_visual_digits = 0;
            reset_pending();
            return R_CONSUMED;
        default:
            s_visual_digits = 0; /* 非法键立即消费计数（design §4.9） */
            reset_pending();
            return R_CONSUMED; /* illegal key: stay in Visual (swallow) */
    }
}
