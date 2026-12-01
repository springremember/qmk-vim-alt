/* rec.c — the `.` repeat recorder (last change only). */
#include <string.h>
#include "engine_internal.h"

void rec_push(kv_keycode_t kc, bool is_cnt) {
    if (s_replaying) return;
    if (s_rec_len < REC_MAX) {
        s_rec[s_rec_len] = kc;
        s_rec_iscnt[s_rec_len] = is_cnt;
        s_rec_len++;
    } else {
        s_rec_overflow = true; /* 静默丢弃会损坏数据（P0-2）：记下溢出，提交时拒绝 */
    }
}

/* Only "change-like" commands are worth replaying with '.'.  Insert/visual
 * entries, prefixes that never complete, and '.' itself are excluded. */
bool rec_should_record(kv_token_t t) {
    switch (t) {
        case T_COUNT: case T_OP: case T_INDENT: case T_g_LOWER: case T_Z_BIG:
        case T_MOTION: case T_ZERO: case T_CARET: case T_DOLLAR: case T_G_BIG:
        case T_S_BIG: case T_X: case T_XUP: case T_s: case T_C_BIG:
        case T_D_BIG: case T_Y_BIG: case T_P: case T_PUP: case T_JOIN:
        case T_INSERT: /* i I a A o O（design §4.14） */
            return true;
        default:
            return false;
    }
}

/* 只有「修改缓冲区」的命令才配得上 `.`（真实 Vim 的 `.` 重复上一次**修改**）：
 * 裸移动（w/j/gg/G/计数）与纯复制（y/Y）都不改变 `.` 的目标。 */
bool rec_is_change(kv_token_t t, kv_keycode_t kc) {
    switch (t) {
        case T_OP:     return kc == KV_D || kc == KV_C;   /* y 是复制，不是修改 */
        case T_INDENT: case T_X: case T_XUP: case T_s:
        case T_C_BIG: case T_D_BIG: case T_P: case T_PUP:
        case T_JOIN: case T_S_BIG: case T_INSERT:
            /* T_INSERT 也算修改：实测 `xi<Esc>.` 时 `.` **没有**重复 x，说明空插入
             * 确实会成为 `.` 的目标（一个空操作）。design §4.14 订正。 */
            return true;
        default:
            return false;
    }
}

void rec_commit(void) {
    if (s_replaying) return;
    if (s_rec_len > 0) {
        memcpy(s_last, s_rec, sizeof(kv_keycode_t) * (size_t)s_rec_len);
        memcpy(s_last_iscnt, s_rec_iscnt, sizeof(bool) * (size_t)s_rec_len);
        s_last_len = s_rec_len;
    }
    s_rec_len = 0;
    s_rec_change = false;
    s_rec_overflow = false;
    s_last_cost = 0;   /* 新目标 ⇒ 成本未知，下一次回放重新实测（P2-4） */
}

void rec_clear(void) {
    s_rec_len = 0;
    s_rec_change = false;
    s_rec_overflow = false;
    s_ins_typed = false;
    s_ins_count = 1;
}

/* P2-3/D28（design §4.16 #5）：光标移动键。Vim 在插入期发生**真实移动**时取消计数重复
 * （`2iA<Left>B<Esc>`=`BA`），而 no-op 移动不取消（列 0 的 `2i<Left>AB<Esc>`=`ABAB`）。
 * 引擎读不到列号/行号，无法区分二者，故采用保守判据：录制里出现任一移动键就不重复
 * （残余 `ARROWCNT`）。`<BS>`/`<CR>`/`Tab`/`Del` 是编辑键，随文本重复。 */
static bool kc_is_cursor_move(kv_keycode_t kc) {
    switch (KV_BASIC(kc)) {
        case KV_LEFT: case KV_RGHT: case KV_UP: case KV_DOWN:
        case KV_HOME: case KV_END: case KV_PGUP: case KV_PGDN:
            return true;
        default:
            return false;
    }
}

/* 取出本次插入的「入口 + 键入文本」：活插入在 s_rec（提交前），回放在 s_last
 * （回放期 rec_push 短路、s_rec 为空）。跳过前缀计数位后，第一个非计数位就是入口。
 * 成功返回入口下标（文本 = keys[entry+1 .. *len-1]），失败返回 -1；*move 收是否含移动键。 */
static int rec_insert_entry(const kv_keycode_t **keys, int *len, bool *move) {
    const bool *iscnt;
    if (s_rec_len > 0) { *keys = s_rec; iscnt = s_rec_iscnt; *len = s_rec_len; }
    else if (s_last_len > 0) { *keys = s_last; iscnt = s_last_iscnt; *len = s_last_len; }
    else return -1;
    int e = 0;
    while (e < *len && iscnt[e]) e++;      /* 跳过前缀计数位（`Ni` 的 N） */
    if (e >= *len) return -1;
    *move = false;
    for (int i = e + 1; i < *len; i++) {
        if (kc_is_cursor_move((*keys)[i])) { *move = true; break; }
    }
    return e;
}

/* P2-3/D28（design §4.16 #6）：在提交点补发 (N-1) 次额外重复。
 * 每次重复的成本 per = 文本键数（`i/a/I/A`，入口不重发）或 入口键数 + 文本键数
 * （`o`/`O`，入口每次重发 = 每行一次）；按剩余预算夹取并给末尾那个 D26 `Left` 预留 1 格。
 * 每次重复都是**完整**的（绝不半截文本）；`pending ≤ 250 < 256`。 */
static void rec_emit_extra_insert_reps(int n) {
    const kv_keycode_t *keys;
    int len, entry;
    bool move;
    entry = rec_insert_entry(&keys, &len, &move);
    if (entry < 0 || move) return;         /* ARROWCNT：保守不重复 */
    const kv_keycode_t ekc = keys[entry];
    const bool line_open = (KV_BASIC(ekc) == KV_O);   /* o / O：每次重复重开一行 */
    const int ekeys = kv_emit_enter_insert_cost(ekc);
    const int text_len = len - entry - 1;
    if (text_len < 1) return;              /* 空文本：no-op */
    const int per = ekeys + text_len;
    int extra = n - 1;
    int room = kv_emit_room() - 1;         /* 预留末尾的 D26 Left */
    if (room < 0) room = 0;
    int maxextra = room / per;
    if (extra > maxextra) extra = maxextra;
    for (int r = 0; r < extra; r++) {
        if (line_open) kv_emit_enter_insert(ekc);
        for (int i = entry + 1; i < len; i++) kv_emit_tap(keys[i]);
    }
}

/* 离开 INSERT 时提交：整段插入（入口 + 键入）成为 `.` 的目标。
 * glue 的顺序是 kv_cancel(); kv_set_mode(); 而 kv_cancel() 会 rec_clear()
 * ⇒ 提交必须也在 kv_cancel() 里发生，否则录制在提交前被抹掉（D25 真因 B）。
 *
 * D26（design §4.15）：宿主没有模态，插入期宿主光标停在**插入文本之后**，而真实 Vim 离开插入时
 * 停在**最后一个插入字符**上 ⇒ 这里补**恰好一个** `Left`，否则紧跟的命令（含 `.` 的回放）会从
 * 右一列开始、把缓冲区改坏。只在 `s_ins_typed`（本次真的键入了非 Esc 字符）时补：宿主 `Left`
 * 在列 0 会**回绕到上一行行尾**，而空插入无从知道列号。补偿与「能否回放」无关：录制溢出导致
 * 不提交时也要补。rec_commit()/rec_clear() 都会清掉 s_ins_typed ⇒ glue 的
 * `kv_cancel(); kv_set_mode();` 两个调用点**只补一次**。
 *
 * P2-3/D28（design §4.16）：计数 `N` 加在插入入口上 ⇒ 先补发 (N-1) 次键入文本，再补那**一个**
 * `Left`（重复之间不补）。`REC_MAX` 溢出时文本已被截断，重复它会插入错误内容 ⇒ 不重复
 * （残余 `RECMAXCNT`），但 `Left` 仍补。 */
void rec_commit_insert(void) {
    if (s_replaying) return;
    if (s_mode != KV_MODE_INSERT) return;
    if (s_ins_typed && s_ins_count > 1 && !s_rec_overflow)
        rec_emit_extra_insert_reps(s_ins_count);
    if (s_ins_typed) { kv_emit_tap(KV_LEFT); s_ins_typed = false; }
    if (s_rec_len > 0 && s_rec_change && !s_rec_overflow) rec_commit();
    else rec_clear();
    s_ins_count = 1;
}

/* Shared abort path for every mode/enable transition (design #4.7):
 * drop the in-progress state machine AND the in-progress repeat recording.
 * s_last is deliberately preserved so '.' can replay a completed command
 * across a mode round-trip. */
void abort_input(void) {
    reset_pending();
    rec_clear();
}

/* 回放录制的键。strip_counts=true 时跳过计数位（P2-2/D27 的计数类 `N.` 用）。 */
static void rec_replay_keys(bool strip_counts) {
    for (int i = 0; i < s_last_len; i++) {
        if (strip_counts && s_last_iscnt[i]) continue;
        /* 真因 A：插入期录下的键必须由引擎**直接发进发射队列**。正常路径靠 kv_kbd() 返回
         * KV_PASSTHROUGH 让 glue 转发，但回放是引擎内部循环、没有 glue 参与，返回值会被
         * 丢掉 ⇒ 插入文本永远到不了宿主。 */
        if (s_mode == KV_MODE_INSERT) {
            /* D26：回放里被 tap 的插入文本也是「键入了字符」⇒ 回放结束（下面的
             * kv_set_mode(NORMAL)）自己补一个 `Left`，与首次执行逐键等价。 */
            if (s_rec_change) s_ins_typed = true;
            kv_emit_tap(s_last[i]);
            continue;
        }
        kv_kbd(s_last[i]);
    }
}

/* 回放一次录制（P2-3/D28 起插入类与计数类共用这一条路径）。返回本次回放是否键入了字符。 */
static bool rec_replay_ex(void) {
    if (s_replaying || s_last_len == 0) return false; /* never re-enter '.' */
    /* 预算（design §4.4 不变式 b）：**整次回放**也要受剩余预算约束。只靠各发射器各自的夹取
     * 不够 —— 一条命令由多个发射器组成，夹取之和仍可能超过 room（实测 `99dw` + 连续 `.`
     * 把 256 格队列顶满并静默丢键）。判据是确定性截断：上次实测成本放不下就**不重放**。 */
    if (s_last_cost > 0 && kv_emit_room() < s_last_cost) return false;
    const int before = kv_emit_pending();
    rec_clear();  /* 丢弃残留录制（例如 `. ` 前的计数），否则会在回放结束时被提交（P0-1） */
    s_replaying = true;
    rec_replay_keys(false);
    s_replaying = false;
    bool typed = false;
    /* 回放完若仍在 INSERT 必须回 NORMAL（真实 Vim 的 `.` 结束后停在 Normal）。
     * P2-3：计数插入的额外重复由 rec_commit_insert() 在这里发射，末尾恰好一个 Left。 */
    if (s_mode == KV_MODE_INSERT) {
        typed = s_ins_typed;
        kv_set_mode(KV_MODE_NORMAL);
    }
    s_last_cost = kv_emit_pending() - before;  /* 实测本次成本，供下一次回放夹取（P2-4） */
    s_rec_len = 0;        /* 回放不产生新的录制（rec_push/rec_commit 在回放期已短路） */
    s_rec_change = false;
    return typed;
}

void rec_replay(void) { (void)rec_replay_ex(); }

/* `N.` 的精确语义（design §4.14 #3，P2-2/D27 + P2-3/D28）。插入类与计数类**统一**为：
 *   删掉录制里**所有计数位**，前缀 N，重放**一次** —— 等价于把原命令的计数换成 N 再执行一遍
 *   （`2x3.` ≡ `3x`，寄存器是 `cde`；`iAB<Esc>2.` ≡ `2iAB` = `AABABB`）。
 *   插入类的额外重复（N 次键入文本）由 `rec_commit_insert()` 在回放的提交点发射，末尾恰好一个
 *   D26 `Left`；`o`/`O` 每次重复重发入口。键码预算（design §4.4）：整条退化成一条 ≤99 的单命令，
 *   由提交点的夹取与各发射器共同保证 256 格队列不到顶。 */
/* P1-3：`N.` 执行后要把 `s_last` 的计数改成 N。真实 Vim 里 `.` 重复的是「上一次**修改**」，
 * 而 `3.` 本身已经是一次**带计数 3** 的修改 ⇒ 紧跟的裸 `.` 应重复 `3x`，不是原来的 `2x`。
 * 实测：`2x3..` = 8 删（2+3+3），修前引擎 7（2+3+2）；`x3..` = 7 vs 5；`iAB<Esc>2..` = 5 次插入。 */
static void rec_set_last_count(int n) {
    if (n < 1 || s_last_len <= 0) return;
    kv_keycode_t buf[REC_MAX];
    bool         cnt[REC_MAX];
    int len = 0;
    if (n >= 10) { buf[len] = digit_kc(n / 10); cnt[len++] = true; }
    if (n > 1)   { buf[len] = digit_kc(n % 10); cnt[len++] = true; }  /* n==1：裸命令，不写计数 */
    for (int i = 0; i < s_last_len && len < REC_MAX; i++) {
        if (s_last_iscnt[i]) continue;            /* 丢掉旧计数位 */
        buf[len] = s_last[i];
        cnt[len++] = false;
    }
    memcpy(s_last, buf, sizeof(kv_keycode_t) * (size_t)len);
    memcpy(s_last_iscnt, cnt, sizeof(bool) * (size_t)len);
    s_last_len  = len;
    /* 注意：**不要**在这里清 s_last_cost —— 清了就等于关掉 P2-4 的整次回放预算守卫
     * （实测会让 `99dw` 连按 `. ` 的 pending 重新越过 250）。成本由调用方按本次回放实测更新。 */
}

void rec_replay_n(int n) {
    if (s_last_len <= 0 || n < 1) return;
    /* 插入类与计数类共用：喂入 N 作为新的前缀计数，再回放**去掉计数位**的录制（重放一次）。
     * 预算（design §4.4 不变式 b，P1-1）：**整次回放**同样受剩余预算约束 —— 只靠各发射器
     * 各自的夹取不够（一条命令由多个发射器组成，夹取之和仍可超 room；实测从空队列
     * `x` 后连按 `99.` 可把 256 格队列顶满并丢键）。与裸 `. ` 同一判据：放不下就不重放。 */
    if (s_last_cost > 0 && kv_emit_room() < s_last_cost) return;
    const int before = kv_emit_pending();
    rec_clear();
    s_replaying = true;
    if (n >= 10) kv_kbd(digit_kc(n / 10));
    kv_kbd(digit_kc(n % 10));
    rec_replay_keys(true);
    s_replaying = false;
    if (s_mode == KV_MODE_INSERT) kv_set_mode(KV_MODE_NORMAL);
    if (kv_emit_pending() - before > s_last_cost) s_last_cost = kv_emit_pending() - before; /* 取最大，保守 */
    rec_set_last_count(n);   /* P1-3：`2x3..` ≡ `2x` + `3x` + `3x` = 8 删 */
    s_rec_len = 0;
    s_rec_change = false;
}

