/* test_func_unsupported_a.c — 功能要求测试：readme §11「不提供的功能」
 *                              （+ §3 明确标注的 `.` 已知限制）
 *
 * 目的：把 readme 明确**不支持**（或明确列为已知限制）的命令钉成契约。
 * 每条只回答一个问题：引擎会不会“假装支持”它（发出替代键序列）？
 *
 *   1. H / M / L       屏幕视口跳转      不支持 ⇒ KC_NO 或原样透传
 *   2. %               括号匹配          不支持 ⇒ KC_NO 或原样透传
 *   3. * / #           搜索词            不支持 ⇒ KC_NO 或原样透传
 *   4. "a（命名寄存器） ★不支持           ⇒ `"` 不能成为寄存器前缀（`a` 必须照常执行）
 *   5. q（宏录制）      ★不支持           ⇒ `q` 不能成为录制前缀（`qa` 的 `a` 必须照常执行）
 *   6. . 重复插入内容   readme §3 已知限制：插入文本固件记录不到，`.` 不重复
 *   7. zz / zt / zb    屏幕滚动          不支持 ⇒ `z` 不能成为前缀
 *
 * 判定：只看 host_trace —— 宿主**真实收到的报告**（单槽端点，最严格）。
 *       “不支持”的合法实现只有两种：
 *         (a) 透传：按键以**原键码**到达宿主（trace 里只出现该键）；
 *         (b) KC_NO：引擎吞掉、宿主收不到任何键（trace 里不出现任何键）。
 *       任何“像 vim 一样”的替代键序列（Home/End/PgUp/PgDn、Ctrl+箭头、滚动键、
 *       录制/回放键……）都判 FAIL，并打印实际 trace 作为证据。
 *       对前缀类（"、q、z）额外要求：按键后不得留下引擎 pending 状态；
 *       并用“下一键必须按普通 vim 语义执行”反证前缀没有被吞掉。
 *
 * 驱动：1 ms 一步 host_advance_1ms() + vim_keymap_common_task()；全程不使用
 *       kv_emit_flush_now()，断言的是宿主实际采样到的报告。
 *       大写/符号键按真实路径驱动：先按住左 Shift（影子记录），再按基础键，
 *       由 glue 把 Shift 折进 keycode（与真机一致）。
 *
 * 构建/运行（在 engine/ 目录）：
 *   cc -std=c11 -O2 -Iinclude -Isrc -DKV_HOST_FRAME_MODEL -DVIM_TAP_GAP_MS=15 \
 *      -DQMK_KEYBOARD_H='"qmk_stub.h"' -Itest/glue -I/tmp/gluework \
 *      -o /tmp/t_unsup_a src/[a-z]*.c ../qmk/vim_glue.c ../qmk/vim_keymap_common.c \
 *      test/glue/host_frame.c test/glue/test_func_unsupported_a.c
 *   /tmp/t_unsup_a
 *
 * 输出：每个用例一行 PASS/FAIL + 证据（pass/吞键、trace 键码、pending、mode），
 *       末尾按功能项 1..7 汇总；任一失败时进程退出码为 1。
 */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "qmk_stub.h"
#include "host_frame.h"
#include "emit.h"
#include "qmk-vim-fn/engine/include/kv.h"
#include "qmk-vim-fn/qmk/vim_glue.h"
#include "qmk-vim-fn/qmk/vim_keymap_common.h"

/* qmk_stub.h declares these extern; exactly one TU must define them. */
layer_state_t layer_state         = 0;
layer_state_t default_layer_state = 0;

/* ------------------------------------------------------------------ cfg */
static const vim_cfg_t g_cfg = {
    .fn_layer           = 4,
    .normal_layer       = 0xFF, /* 0xFF = 引擎状态机负责 Normal（legacy） */
    .visual_layer       = 0xFF,
    .mouse_layer        = 0xFF,
    .shift_layer        = 0xFF,
    .ctrl_layer         = 0xFF,
    .trigger_kc         = TEST_TRIGGER_KC,
    .mod_win            = KC_RALT,
    .mod_mac            = KC_RGUI,
    .is_mac             = NULL,
    .link_ok            = NULL,
    .hold_ms            = 200,
    .shift_esc_enable   = true,
    .led_index          = 0,
    .insert_flash_color = 0,
    .hook_pre           = NULL,
    .hook_post_myfn     = NULL,
    .myfn_declared      = NULL,
    .myfn               = NULL,
    .vim_set_enabled    = NULL,
    .shortcuts          = vim_default_shortcuts,
};

/* --------------------------------------------------------------- driver */
static bool press(uint16_t kc) {
    keyrecord_t r = {0};
    r.event.pressed = true;
    bool pass = vim_pipeline_process(kc, &r, &g_cfg);
    if (pass) register_code(kc); /* passthrough: 宿主应收到这个原键 */
    return pass;
}

static bool release(uint16_t kc) {
    keyrecord_t r = {0};
    r.event.pressed = false;
    bool pass = vim_pipeline_process(kc, &r, &g_cfg);
    if (pass) unregister_code(kc);
    return pass;
}

static void run_ms(uint32_t ms);

/* 真实按键：按下→让宿主采样→抬起→再让宿主采样（避免单槽端点把两个报告合并）。 */
static bool tap_ms(uint16_t kc) {
    bool pass = press(kc);
    run_ms(20);
    release(kc);
    run_ms(20);
    return pass;
}

/* 1 virtual ms 一步；禁止 kv_emit_flush_now()。 */
static void run_ms(uint32_t ms) {
    for (uint32_t i = 0; i < ms; i++) {
        host_advance_1ms();
        vim_keymap_common_task(host_now_ms());
    }
}

static void reset_all(void) {
    layer_state         = 0;
    default_layer_state = 0;
    vim_keymap_common_init();
    host_reset(1, HOST_KEEP_LAST, HOST_WAIT_YIELD);
}

/* 开机 = INSERT（vim 已启用）。Esc 一次进入 Normal（吞键，不发给宿主）。 */
static void enter_normal(void) {
    reset_all();
    tap_ms(KC_ESC);
    run_ms(30);
}

static const char *mode_name(kv_mode_t m) {
    switch (m) {
        case KV_MODE_INSERT:      return "INSERT";
        case KV_MODE_NORMAL:      return "NORMAL";
        case KV_MODE_VISUAL:      return "VISUAL";
        case KV_MODE_VISUAL_LINE: return "VISUAL_LINE";
        case KV_MODE_MOUSE:       return "MOUSE";
        default:                  return "?";
    }
}

/* ---------------------------------------------------------------- trace */
#define DELTA_MAX_KEYS 12

typedef struct {
    int     reports;      /* 采样到的报告数 */
    int     key_reports;  /* 含至少一个键的报告数 */
    uint8_t keys[DELTA_MAX_KEYS];
    int     nkeys;        /* 去重后的键码集合 */
    uint8_t mods_or;      /* 所有报告 mods 的按位或 */
    int     ctrl_alt_gui; /* 是否出现过 Ctrl/Alt/GUI（替代 vim 键的典型标志） */
} delta_t;

static void delta_scan(int from, delta_t *d) {
    memset(d, 0, sizeof(*d));
    if (from < 0) from = 0;
    d->reports = host_trace_len() - from;
    for (int i = from; i < host_trace_len(); i++) {
        const kbd_report_t *r = host_trace(i);
        d->mods_or |= r->mods;
        if (r->mods & (MOD_BIT_LCTRL | MOD_BIT_RCTRL | MOD_BIT_LALT | MOD_BIT_RALT |
                       MOD_BIT_LGUI | MOD_BIT_RGUI))
            d->ctrl_alt_gui = 1;
        int any = 0;
        for (int k = 0; k < 6; k++) {
            uint8_t kc = r->keys[k];
            if (!kc) continue;
            any = 1;
            int seen = 0;
            for (int j = 0; j < d->nkeys; j++)
                if (d->keys[j] == kc) { seen = 1; break; }
            if (!seen && d->nkeys < DELTA_MAX_KEYS) d->keys[d->nkeys++] = kc;
        }
        if (any) d->key_reports++;
    }
}

static int delta_has(const delta_t *d, uint8_t kc) {
    for (int i = 0; i < d->nkeys; i++)
        if (d->keys[i] == kc) return 1;
    return 0;
}

static void delta_str(const delta_t *d, char *buf, size_t n) {
    size_t off = 0;
    off += (size_t)snprintf(buf + off, n - off, "trace=%d keys={", d->reports);
    for (int i = 0; i < d->nkeys && off < n; i++)
        off += (size_t)snprintf(buf + off, n - off, "%s%02x", i ? "," : "", d->keys[i]);
    if (off < n) off += (size_t)snprintf(buf + off, n - off, "} mods=%02x", d->mods_or);
}

/* 证据标签：根据**观察到的**结果命名，而不是根据期望。
 * 这样失败行不会把「吞掉却发了键」误标成 KC_NO。 */
static const char *send_kind(bool pass, const delta_t *d) {
    if (pass) return "passthrough";
    return d->nkeys == 0 ? "swallowed(KC_NO)" : "consumed+emitted";
}

static void dump_delta(const char *tag, int from) {
    printf("       [%s] host reports since %d (total %d):\n", tag, from, host_trace_len());
    for (int i = from; i < host_trace_len(); i++) {
        const kbd_report_t *r = host_trace(i);
        printf("        [%02d] mods=%02x keys=%02x %02x %02x %02x %02x %02x\n", i, r->mods,
               r->keys[0], r->keys[1], r->keys[2], r->keys[3], r->keys[4], r->keys[5]);
    }
}

/* ------------------------------------------------------------- verdicts */
static int s_pass7[8]; /* 按功能项 1..7 统计用例 */
static int s_fail7[8];
static int s_pass_all, s_fail_all;

static void verdict(int item, bool ok, const char *name, const char *fmt, ...) {
    va_list ap;
    if (ok) {
        s_pass7[item]++;
        s_pass_all++;
    } else {
        s_fail7[item]++;
        s_fail_all++;
    }
    printf("%s [%d] %-34s ", ok ? "PASS" : "FAIL", item, name);
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    printf("\n");
}

/* ==========================================================================
 * 通用用例：单个“不支持”的键 —— 只允许「原键透传」或「KC_NO 吞掉」。
 *
 * shifted=true 时，先按住左 Shift 并采样；快照从“按目标键之前”开始，
 * 因此 trace delta 只反映目标键本身（含其 release），Shift 的按下报告不计入。
 *   pass == true  ⇒ delta 必须恰好只含 expect_key（透传）；
 *   pass == false ⇒ delta 必须不含任何键（KC_NO / 静默）；
 *   两种情况都不允许 Ctrl/Alt/GUI 出现在 delta 里（那是替代 vim 序列的迹象），
 *   且按键后引擎必须仍在 NORMAL、无 pending。
 * ========================================================================== */
static void check_unsupported_simple(int item, const char *name, uint16_t kc,
                                     uint8_t expect_key, bool shifted) {
    reset_all();
    enter_normal();
    if (kv_get_mode() != KV_MODE_NORMAL) {
        verdict(item, false, name, "setup failed: mode=%s (expected NORMAL)", mode_name(kv_get_mode()));
        return;
    }

    if (shifted) {
        press(KC_LSFT); /* 物理 Shift 影子；glue 会把它折进 keycode */
        run_ms(20);
    }

    int from = host_trace_len();
    bool pass = press(kc);
    run_ms(40);
    bool pending = kv_pending();
    kv_mode_t mode = kv_get_mode();
    release(kc);
    run_ms(20);
    if (shifted) {
        release(KC_LSFT);
        run_ms(20);
    }

    delta_t d;
    delta_scan(from, &d);
    char ds[192];
    delta_str(&d, ds, sizeof ds);

    bool ok = pass ? (d.nkeys == 1 && d.keys[0] == expect_key) : (d.nkeys == 0);
    const char *kind = send_kind(pass, &d);
    ok = ok && !d.ctrl_alt_gui && mode == KV_MODE_NORMAL && !pending;

    verdict(item, ok, name,
            "%s pass=%d pending=%d mode=%s %s%s",
            kind, pass ? 1 : 0, pending ? 1 : 0, mode_name(mode), ds,
            ok ? "" : "  <-- unexpected vim-like behavior");
    if (!ok) dump_delta(name, from);
}

/* ==========================================================================
 * 1. H / M / L —— 屏幕视口跳转。readme §11：窗口命令不提供。
 * 真实 Vim：H=屏幕顶、M=屏幕中、L=屏幕底。纯键码实现无法知道视口，
 * 因此只允许 KC_NO 或把 H/M/L 原样透传给宿主；不允许发 Home/End/PgUp/…
 * ========================================================================== */
static void test_hml_viewport(void) {
    check_unsupported_simple(1, "H (Shift+h)", KV_H, KV_H, true);
    check_unsupported_simple(1, "M (Shift+m)", KV_M, KV_M, true);
    check_unsupported_simple(1, "L (Shift+l)", KV_L, KV_L, true);
}

/* ==========================================================================
 * 2. % —— 括号匹配。需要读文本，readme §11 明确不提供。
 * ========================================================================== */
static void test_percent_match(void) {
    check_unsupported_simple(2, "% (Shift+5)", KV_5, KV_5, true);
}

/* ==========================================================================
 * 3. * / # —— 搜索光标下单词。需要读文本，readme §11 明确不提供。
 * ========================================================================== */
static void test_star_hash_search(void) {
    check_unsupported_simple(3, "* (Shift+8)", KV_8, KV_8, true);
    check_unsupported_simple(3, "# (Shift+3)", KV_3, KV_3, true);
}

/* ==========================================================================
 * 4. "a —— 命名寄存器。readme §11：`"` 前缀 / 寄存器不提供。
 *
 * 两层断言：
 *   (a) `"` 本身：KC_NO 或原样透传，且不得留下任何引擎 pending；
 *   (b) 紧跟的 `a` 必须按**普通 Vim 命令**执行（append：消费 + 发 Right + INSERT）。
 *       如果 `"` 被当成寄存器前缀，`a` 会被吃成寄存器名、模式停在 NORMAL，
 *       (b) 立刻变红。
 * ========================================================================== */
static void test_named_register(void) {
    reset_all();
    enter_normal();
    if (kv_get_mode() != KV_MODE_NORMAL) {
        verdict(4, false, "\"a (named register)", "setup failed: mode=%s", mode_name(kv_get_mode()));
        return;
    }

    /* (a) 单独的 `"` */
    press(KC_LSFT);
    run_ms(20);
    int from = host_trace_len();
    bool pass = press(KV_QUOT);
    run_ms(40);
    bool pending = kv_pending();
    kv_mode_t mode = kv_get_mode();
    release(KV_QUOT);
    run_ms(20);
    release(KC_LSFT);
    run_ms(20);

    delta_t d;
    delta_scan(from, &d);
    char ds[192];
    delta_str(&d, ds, sizeof ds);
    bool ok = pass ? (d.nkeys == 1 && d.keys[0] == KV_QUOT) : (d.nkeys == 0);
    const char *kind = send_kind(pass, &d);
    ok = ok && !d.ctrl_alt_gui && mode == KV_MODE_NORMAL && !pending;
    verdict(4, ok, "\" (register prefix)",
            "%s pass=%d pending=%d mode=%s %s%s", kind, pass ? 1 : 0, pending ? 1 : 0,
            mode_name(mode), ds, ok ? "" : "  <-- unexpected vim-like behavior");
    if (!ok) dump_delta("\"", from);

    /* (b) `"a` 的 `a`：必须是 append（Right + INSERT），不能被当作寄存器名吞掉 */
    int from_a = host_trace_len();
    bool a_pass = press(KV_A);
    run_ms(50);
    kv_mode_t a_mode = kv_get_mode();
    bool a_pending   = kv_pending();
    release(KV_A);
    run_ms(20);

    delta_t da;
    delta_scan(from_a, &da);
    char das[192];
    delta_str(&da, das, sizeof das);
    bool a_ok = !a_pass && a_mode == KV_MODE_INSERT && !a_pending &&
                da.nkeys == 1 && da.keys[0] == KV_RGHT && !da.ctrl_alt_gui;
    verdict(4, a_ok, "\"a -> a still appends",
            "a_pass=%d pending=%d mode=%s expect=consumed+Right+INSERT %s%s",
            a_pass ? 1 : 0, a_pending ? 1 : 0, mode_name(a_mode), das,
            a_ok ? "" : "  <-- `a` was swallowed as a register name");
    if (!a_ok) dump_delta("\"a", from_a);
}

/* ==========================================================================
 * 5. q —— 宏录制。readme §11：@ 宏 / 寄存器不提供（录制同理）。
 *
 *   (a) `q` 本身：KC_NO 或原样透传，无 pending；
 *   (b) `qa` 的 `a` 必须照常执行（append：Right + INSERT）。若 `q` 是录制前缀，
 *       `a` 会被吃成“录制到寄存器 a”。
 * ========================================================================== */
static void test_macro_recording(void) {
    reset_all();
    enter_normal();
    if (kv_get_mode() != KV_MODE_NORMAL) {
        verdict(5, false, "q (macro recording)", "setup failed: mode=%s", mode_name(kv_get_mode()));
        return;
    }

    /* (a) 单独的 q */
    int from = host_trace_len();
    bool pass = press(KV_Q);
    run_ms(40);
    bool pending = kv_pending();
    kv_mode_t mode = kv_get_mode();
    release(KV_Q);
    run_ms(20);

    delta_t d;
    delta_scan(from, &d);
    char ds[192];
    delta_str(&d, ds, sizeof ds);
    bool ok = pass ? (d.nkeys == 1 && d.keys[0] == KV_Q) : (d.nkeys == 0);
    const char *kind = send_kind(pass, &d);
    ok = ok && !d.ctrl_alt_gui && mode == KV_MODE_NORMAL && !pending;
    verdict(5, ok, "q (recording prefix)",
            "%s pass=%d pending=%d mode=%s %s%s", kind, pass ? 1 : 0, pending ? 1 : 0,
            mode_name(mode), ds, ok ? "" : "  <-- unexpected vim-like behavior");
    if (!ok) dump_delta("q", from);

    /* (b) `qa` 的 a 必须照常 append */
    int from_a = host_trace_len();
    bool a_pass = press(KV_A);
    run_ms(50);
    kv_mode_t a_mode = kv_get_mode();
    bool a_pending   = kv_pending();
    release(KV_A);
    run_ms(20);

    delta_t da;
    delta_scan(from_a, &da);
    char das[192];
    delta_str(&da, das, sizeof das);
    bool a_ok = !a_pass && a_mode == KV_MODE_INSERT && !a_pending &&
                da.nkeys == 1 && da.keys[0] == KV_RGHT && !da.ctrl_alt_gui;
    verdict(5, a_ok, "qa -> a still appends",
            "a_pass=%d pending=%d mode=%s expect=consumed+Right+INSERT %s%s",
            a_pass ? 1 : 0, a_pending ? 1 : 0, mode_name(a_mode), das,
            a_ok ? "" : "  <-- `a` was captured as a macro register");
    if (!a_ok) dump_delta("qa", from_a);
}

/* ==========================================================================
 * 6. . 重复插入内容 —— readme §3 的**已知限制**：
 *      “插入（i a o …）键入的文本固件记录不到，故 `.` 不会重复插入内容”。
 *    本项按该功能要求断言：插入过文本后按 `.`，宿主不得收到那段文本。
 *
 *    (a) Vim 入口进入的插入：`i A B <Esc>` 后 `.`。这是 readme 明说的场景。
 *    (b) 非 Vim 入口（开机即 INSERT）直接打字的插入：`C D <Esc>` 后 `.`，
 *        同属“插入内容不重复”的已知限制。
 * ========================================================================== */
static void test_dot_insert_known_limitation(void) {
    /* ---------- (a) i 入口：键入 A、B，Esc 回 NORMAL，再按 . ---------- */
    reset_all();
    enter_normal();
    bool setup = (kv_get_mode() == KV_MODE_NORMAL);

    tap_ms(KV_I); /* i：进入 INSERT，不发给宿主 */
    run_ms(40);
    setup = setup && (kv_get_mode() == KV_MODE_INSERT);

    int typed_from = host_trace_len();
    tap_ms(KV_A);
    tap_ms(KV_B);
    delta_t dt;
    delta_scan(typed_from, &dt);
    bool typed_evidence = delta_has(&dt, KV_A) && delta_has(&dt, KV_B);
    char dts[192];
    delta_str(&dt, dts, sizeof dts);

    tap_ms(KC_ESC); /* Esc → NORMAL；D26 会补一个 Left（属于退插入，不属于 .） */
    run_ms(200);
    setup = setup && (kv_get_mode() == KV_MODE_NORMAL) && !kv_pending();

    int from_dot = host_trace_len();
    bool dot_pass = press(KC_DOT);
    run_ms(400);
    bool dot_pending = kv_pending();
    kv_mode_t dot_mode = kv_get_mode();
    release(KC_DOT);
    run_ms(20);

    delta_t dd;
    delta_scan(from_dot, &dd);
    char dds[192];
    delta_str(&dd, dds, sizeof dds);

    if (!setup || !typed_evidence) {
        verdict(6, false, ". after iAB<Esc> (insert replay)",
                "setup failed: setup=%d typed_evidence=%d typed_keys=%s", setup ? 1 : 0,
                typed_evidence ? 1 : 0, dts);
        dump_delta("typed", typed_from);
        return;
    }

    /* 已知限制：. 不得重复插入文本 A/B；整个 delta 不应有任何键。 */
    bool ok = !dot_pass && dd.nkeys == 0 && !dd.ctrl_alt_gui &&
              dot_mode == KV_MODE_NORMAL && !dot_pending;
    verdict(6, ok, ". after iAB<Esc> (no insert replay)",
            "dot_pass=%d pending=%d mode=%s typed_keys=%s dot_trace=%s%s",
            dot_pass ? 1 : 0, dot_pending ? 1 : 0, mode_name(dot_mode), dts, dds,
            ok ? "" : "  <-- readme §3: insert text must NOT be recorded/replayed");
    if (!ok) dump_delta(".", from_dot);

    /* ---------- (b) 开机即 INSERT 直接打字的插入 ---------- */
    reset_all(); /* 开机 = INSERT；无 Vim 插入入口，故该段文本不应成为 . 的目标 */
    bool boot_insert = (kv_get_mode() == KV_MODE_INSERT);
    tap_ms(KV_C);
    tap_ms(KV_D);

    tap_ms(KC_ESC); /* Esc → NORMAL（无宽限窗口；无 D26 Left） */
    run_ms(200);
    int from_dot2 = host_trace_len();
    bool dot2_pass = press(KC_DOT);
    run_ms(300);
    bool dot2_pending = kv_pending();
    kv_mode_t dot2_mode = kv_get_mode();
    release(KC_DOT);
    run_ms(20);

    delta_t d2;
    delta_scan(from_dot2, &d2);
    char d2s[192];
    delta_str(&d2, d2s, sizeof d2s);
    bool ok2 = boot_insert && !dot2_pass && d2.nkeys == 0 && !d2.ctrl_alt_gui &&
               dot2_mode == KV_MODE_NORMAL && !dot2_pending;
    verdict(6, ok2, ". after plain typing (no replay)",
            "dot_pass=%d pending=%d mode=%s dot_trace=%s%s", dot2_pass ? 1 : 0,
            dot2_pending ? 1 : 0, mode_name(dot2_mode), d2s,
            ok2 ? "" : "  <-- plain insertion text must NOT be replayed by .");
    if (!ok2) dump_delta(".", from_dot2);
}

/* ==========================================================================
 * 7. zz / zt / zb —— 屏幕滚动（readme §11：窗口命令不提供）。
 *
 * 真实 Vim：z 是前缀，zz=居中、zt=顶、zb=底。纯键码实现不支持窗口滚动，
 * 因此 `z` 只能是 KC_NO / 原样透传，绝不能进入“z 前缀”状态。
 *   (a) zz：两次 z 都必须无 pending、无替代键（两次都 PASS 才算）；
 *   (b) zt：z 后 t 是普通键（T_OTHER）→ 透传；
 *   (c) zb：z 后 b 必须按普通 Vim motion 执行（词后退 = Ctrl+Left）；
 *       若 z 是前缀，b 会被吃成滚动命令、绝不会发 Ctrl+Left。
 * ========================================================================== */
static bool check_one_z(int item, const char *name) {
    int from = host_trace_len();
    bool pass = press(KV_Z);
    run_ms(40);
    bool pending = kv_pending();
    kv_mode_t mode = kv_get_mode();
    release(KV_Z);
    run_ms(20);

    delta_t d;
    delta_scan(from, &d);
    char ds[192];
    delta_str(&d, ds, sizeof ds);
    bool ok = pass ? (d.nkeys == 1 && d.keys[0] == KV_Z) : (d.nkeys == 0);
    const char *kind = send_kind(pass, &d);
    ok = ok && !d.ctrl_alt_gui && mode == KV_MODE_NORMAL && !pending;
    verdict(item, ok, name,
            "%s pass=%d pending=%d mode=%s %s%s", kind, pass ? 1 : 0, pending ? 1 : 0,
            mode_name(mode), ds, ok ? "" : "  <-- `z` became a prefix / emitted a key");
    if (!ok) dump_delta(name, from);
    return ok;
}

static void test_z_prefix(void) {
    /* (a) zz：两个独立的 z（任何替代键都会让第二次 z 的 delta 变脏） */
    reset_all();
    enter_normal();
    check_one_z(7, "zz: first z");
    check_one_z(7, "zz: second z");

    /* (b) zt：z 之后 t 是普通键 → 原样透传或 KC_NO */
    reset_all();
    enter_normal();
    check_one_z(7, "zt: z");
    {
        int from = host_trace_len();
        bool pass = press(KV_T);
        run_ms(40);
        bool pending = kv_pending();
        kv_mode_t mode = kv_get_mode();
        release(KV_T);
        run_ms(20);
        delta_t d;
        delta_scan(from, &d);
        char ds[192];
        delta_str(&d, ds, sizeof ds);
        bool ok = pass ? (d.nkeys == 1 && d.keys[0] == KV_T) : (d.nkeys == 0);
        const char *kind = send_kind(pass, &d);
        ok = ok && !d.ctrl_alt_gui && mode == KV_MODE_NORMAL && !pending;
        verdict(7, ok, "zt: t stays plain",
                "%s pass=%d pending=%d mode=%s %s%s", kind, pass ? 1 : 0, pending ? 1 : 0,
                mode_name(mode), ds, ok ? "" : "  <-- t was captured by a z prefix");
        if (!ok) dump_delta("zt:t", from);
    }

    /* (c) zb：z 之后 b 必须仍是普通 motion（Ctrl+Left） */
    reset_all();
    enter_normal();
    check_one_z(7, "zb: z");
    {
        int from = host_trace_len();
        bool pass = press(KV_B);
        run_ms(400);
        bool pending = kv_pending();
        kv_mode_t mode = kv_get_mode();
        release(KV_B);
        run_ms(20);
        delta_t d;
        delta_scan(from, &d);
        char ds[192];
        delta_str(&d, ds, sizeof ds);
        bool ctrl = (d.mods_or & (MOD_BIT_LCTRL | MOD_BIT_RCTRL)) != 0;
        bool ok = !pass && mode == KV_MODE_NORMAL && !pending &&
                  d.nkeys == 1 && d.keys[0] == KV_LEFT && ctrl;
        verdict(7, ok, "zb: b still moves a word back",
                "b_pass=%d pending=%d mode=%s expect=consumed+Ctrl+Left %s%s",
                pass ? 1 : 0, pending ? 1 : 0, mode_name(mode), ds,
                ok ? "" : "  <-- b was captured by a z prefix (no word-back motion)");
        if (!ok) dump_delta("zb:b", from);
    }
}

/* ================================================================= main */
int main(void) {
    printf("== test_func_unsupported_a: readme §11 / §3 unsupported-feature contract ==\n");

    test_hml_viewport();
    test_percent_match();
    test_star_hash_search();
    test_named_register();
    test_macro_recording();
    test_dot_insert_known_limitation();
    test_z_prefix();

    printf("\n---- per-item summary (1..7) ----\n");
    for (int i = 1; i <= 7; i++) {
        int total = s_pass7[i] + s_fail7[i];
        printf("  [%d] %-38s %s (%d/%d cases)\n", i,
               i == 1 ? "H/M/L (viewport)" :
               i == 2 ? "% (match bracket)" :
               i == 3 ? "* / # (search word)" :
               i == 4 ? "\"a (named register)" :
               i == 5 ? "q (macro recording)" :
               i == 6 ? ". (insert repeat; readme §3 limitation)" :
                        "zz / zt / zb (scroll)",
               s_fail7[i] == 0 ? "PASS" : "FAIL", s_pass7[i], total);
    }

    printf("== test_func_unsupported_a: pass=%d fail=%d ==\n", s_pass_all, s_fail_all);
    return s_fail_all ? 1 : 0;
}
