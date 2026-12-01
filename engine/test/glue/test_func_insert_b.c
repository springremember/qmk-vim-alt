/* test_func_insert_b.c — 功能测试（B 份）：vim/readme.md §4「插入（Normal → Insert）」
 *
 * 规则：本文件只写测试，不改产品代码；断言面是 host_trace（宿主**真正收到**的报告
 * 序列），驱动使用 host_frame.c 的单槽端点模型 + 逐 ms 推进 vim_keymap_common_task()，
 * 绝不使用 kv_emit_flush_now()（那会把整条命令塌进一帧，看不见真实时序）。
 *
 * 被测规格（readme.md §4 表格，按表格语义逐条落地）：
 *   i  在光标处进入 Insert                    宿主键：无
 *   I  行首（Home）后进入 Insert              宿主键：Home
 *   a  光标右侧进入 Insert                    宿主键：Right
 *   A  行尾（End）后进入 Insert               宿主键：End
 *   o  下方新起一行并进入 Insert              宿主键：End + Shift+Enter
 *   O  上方新起一行并进入 Insert              宿主键：Home + Shift+Enter + Up
 *   > 换行统一用 Shift+Enter
 * 另加任务清单第 7、8 条：
 *   7) 插入模式 Esc → 回 Normal（且**不发送 Esc**，readme §1）
 *   8) 插入的文本被记录 ⇒ `.` 回放同一段插入（readme §3 `.` = 重复上一个编辑命令）
 *
 * 断言的「已实现 / 缺失」口径：一条要求对应一个测试函数，函数内所有断言通过才 PASS；
 * 任一断言失败即 FAIL（打印期望 / 实测的宿主事件序列作为证据）。测试不描述 bug，
 * 只描述规格；产品代码缺功能时本文件应当变红。
 *
 * 编译（在 /tmp/gluework/qmk-vim-fn/engine）：
 *   cc -std=c11 -O2 -Iinclude -Isrc -DKV_HOST_FRAME_MODEL -DVIM_TAP_GAP_MS=15 \
 *      -DQMK_KEYBOARD_H='"qmk_stub.h"' -Itest/glue -I/tmp/gluework \
 *      -o /tmp/t_ins_b  engine 的 src 下全部 .c  ../qmk/vim_glue.c \
 *      test/glue/host_frame.c test/glue/test_func_insert_b.c
 *
 * 观察方法的三个建模约定（否则会把测试夹具的误差当成固件缺陷）：
 *   1. 物理按键要跨 ms：宿主按 1 ms 轮询。press()+release() 若在同一虚拟毫秒内
 *      背靠背发生，单槽端点只剩释放报告（KEEP_FIRST/KEEP_LAST 都一样），宿主
 *      看不到这次「打字」。故 type_key()/control 里的物理 Esc 都在两沿之间推进时钟。
 *   2. 每次 vim_keymap_common_task() 最多写一条报告：固件发射器一拍一键，
 *      所以 run_ms() 逐 ms 驱动即可让每条报告都被采样一次。
 *   3. 宿主事件 = 「某键从上一份报告里不存在 → 本份报告里存在」的那一次跃迁；
 *      只带 modifier 的报告（vim_emit 的 drop/restore、物理 Shift 自身）不算键事件。
 */
#include <stdio.h>
#include <string.h>

#include "qmk_stub.h"
#include "host_frame.h"
#include "emit.h" /* 仅为了与其它 glue 测试保持同一套 include 面 */
#include "qmk-vim-fn/engine/include/kv.h"
#include "qmk-vim-fn/qmk/vim_glue.h"
#include "qmk-vim-fn/qmk/vim_keymap_common.h"

/* qmk_stub.h 声明为 extern；恰好一个 TU 定义它们（同 host_frame.c 的约定）。 */
layer_state_t layer_state         = 0;
layer_state_t default_layer_state = 0;

/* ------------------------------------------------------------------ 计数 / 报告 */
static int         g_pass, g_fail;
static const char *g_test_name;
static int         g_test_pass0, g_test_fail0;

typedef struct {
    const char *name;
    int         pass;
    int         fail;
} result_t;
static result_t g_results[16];
static int      g_result_n;

static void t_begin(const char *name) {
    g_test_name = name;
    g_test_pass0 = g_pass;
    g_test_fail0 = g_fail;
    printf("\n--- %s\n", name);
}

static void t_end(void) {
    int pass = g_pass - g_test_pass0;
    int fail = g_fail - g_test_fail0;
    g_results[g_result_n].name = g_test_name;
    g_results[g_result_n].pass = pass;
    g_results[g_result_n].fail = fail;
    g_result_n++;
    printf("--- %s: %s (%d ok, %d failed)\n", g_test_name, fail == 0 ? "PASS" : "FAIL", pass, fail);
}

/* ------------------------------------------------------------------ 被测配置 */
/* 与 test_host_frames.c 相同的「无键盘专属行为」夹具；模式层全部 0xFF
 * （= 引擎状态机，legacy），避免 readme §4 的键码被模式层直接映射旁路。 */
static const vim_cfg_t g_cfg = {
    .fn_layer            = 4,
    .normal_layer        = 0xFF,
    .visual_layer        = 0xFF,
    .mouse_layer         = 0xFF,
    .shift_layer         = 0xFF,
    .ctrl_layer          = 0xFF,
    .trigger_kc          = TEST_TRIGGER_KC,
    .mod_win             = KC_RALT,
    .mod_mac             = KC_RGUI,
    .is_mac              = NULL,
    .link_ok             = NULL,
    .hold_ms             = 200,
    .shift_esc_enable    = true,
    .led_index           = 0,
    .insert_flash_color  = 0,
    .hook_pre            = NULL,
    .hook_post_myfn      = NULL,
    .myfn_declared       = NULL,
    .myfn                = NULL,
    .vim_set_enabled     = NULL,
    .shortcuts           = vim_default_shortcuts,
};

/* ------------------------------------------------------------------ 驱动 */
/* 喂一键；返回 true = 流水线放行（QMK 自己会发），此时由夹具模拟 QMK 发键。 */
static bool press(uint16_t kc) {
    keyrecord_t r = {0};
    r.event.pressed = true;
    bool pass = vim_pipeline_process(kc, &r, &g_cfg);
    if (pass) register_code(kc);
    return pass;
}
static bool release(uint16_t kc) {
    keyrecord_t r = {0};
    r.event.pressed = false;
    bool pass = vim_pipeline_process(kc, &r, &g_cfg);
    if (pass) unregister_code(kc);
    return pass;
}
static void tap(uint16_t kc) {
    press(kc);
    release(kc);
}

/* 逐 ms 推进：宿主先采样，固件再做家务（与真实 matrix_scan 的相对顺序一致）。 */
static void run_ms(uint32_t ms) {
    for (uint32_t i = 0; i < ms; i++) {
        host_advance_1ms();
        vim_keymap_common_task(host_now_ms());
    }
}

/* 物理打字：两沿之间必须跨 ms，否则单槽端点里只剩释放报告（见文件头约定 1）。 */
static void type_key(uint16_t kc) {
    press(kc);
    run_ms(20);
    release(kc);
    run_ms(20);
}

static void reset(void) {
    layer_state         = 0;
    default_layer_state = 0;
    vim_keymap_common_init();
    host_reset(1, HOST_KEEP_FIRST, HOST_WAIT_YIELD);
}

/* 开机即 INSERT（readme §1「键盘开机默认进入 Insert」）。先按一次 Esc 落回 NORMAL：
 * 开机没有 3 s 宽限窗，这一击必须被吞掉、不发宿主 Esc。 */
static void boot_to_normal(void) {
    tap(KC_ESC);
    run_ms(30);
}

/* ------------------------------------------------------------------ 宿主事件抽取 */
#define EV_CAP 32
typedef struct {
    uint8_t key;
    uint8_t mods;
} host_ev_t;

static host_ev_t g_ev[EV_CAP];
static int       g_ev_n;

/* 从 trace 下标 from 开始，抽出「宿主键按下」事件（约定 3）。 */
static void scan_events(int from) {
    uint8_t prev[6] = {0, 0, 0, 0, 0, 0};
    g_ev_n = 0;
    if (from > 0) {
        const kbd_report_t *p = host_trace(from - 1);
        if (p) memcpy(prev, p->keys, sizeof prev);
    }
    if (from < 0) from = 0;
    for (int i = from; i < host_trace_len(); i++) {
        const kbd_report_t *r = host_trace(i);
        if (!r) break;
        for (int j = 0; j < 6; j++) {
            uint8_t k = r->keys[j];
            if (k == 0) continue;
            int was_down = 0;
            for (int m = 0; m < 6; m++)
                if (prev[m] == k) was_down = 1;
            if (!was_down && g_ev_n < EV_CAP) {
                g_ev[g_ev_n].key  = k;
                g_ev[g_ev_n].mods = r->mods;
                g_ev_n++;
            }
        }
        memcpy(prev, r->keys, sizeof prev);
    }
}

static const char *kc_name(uint8_t k) {
    switch (k) {
        case KC_HOME: return "Home";
        case KC_END:  return "End";
        case KC_RGHT: return "Right";
        case KC_LEFT: return "Left";
        case KC_UP:   return "Up";
        case KC_DOWN: return "Down";
        case KC_ENT:  return "Enter";
        case KC_ESC:  return "Esc";
        case KC_X:    return "x";
        case KC_Y:    return "y";
        case KC_I:    return "i";
        case KC_A:    return "a";
        case KC_O:    return "o";
        case KC_DOT:  return ".";
        default:      return "?";
    }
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

static void print_events(const char *what) {
    printf("    trace=%d, %s: %d host key-down event(s):", host_trace_len(), what, g_ev_n);
    for (int i = 0; i < g_ev_n; i++)
        printf(" %s(mods=0x%02X)", kc_name(g_ev[i].key), g_ev[i].mods);
    if (g_ev_n == 0) printf(" (none)");
    printf("\n");
}

static void print_report_list(void) {
    printf("    raw trace reports:");
    for (int i = 0; i < host_trace_len(); i++) {
        const kbd_report_t *r = host_trace(i);
        if (!r) break;
        if (r->mods == 0 && r->keys[0] == 0 && r->keys[1] == 0 && r->keys[2] == 0 &&
            r->keys[3] == 0 && r->keys[4] == 0 && r->keys[5] == 0) {
            printf(" [empty]");
        } else {
            printf(" [m=%02X k=%02X,%02X]", r->mods, r->keys[0], r->keys[1]);
        }
    }
    printf("\n");
}

/* ------------------------------------------------------------------ 断言 */
static int check_true(const char *what, int cond, const char *detail) {
    g_pass += cond ? 1 : 0;
    g_fail += cond ? 0 : 1;
    printf("  %s %-52s %s\n", cond ? "ok  " : "FAIL", what, detail ? detail : "");
    return cond ? 1 : 0;
}

static int check_mode(const char *when, kv_mode_t want) {
    kv_mode_t got = kv_get_mode();
    char      buf[96];
    snprintf(buf, sizeof buf, "(kv_get_mode()=%s)", mode_name(got));
    char what[80];
    snprintf(what, sizeof what, "mode after %s == %s", when, mode_name(want));
    return check_true(what, got == want, buf);
}

/* 严格比对：事件条数 + 每条的键码 + 该报告携带的 modifier。 */
static int expect_events(const char *what, const host_ev_t *want, int n) {
    int ok = (g_ev_n == n);
    for (int i = 0; ok && i < n; i++)
        if (g_ev[i].key != want[i].key || g_ev[i].mods != want[i].mods) ok = 0;

    g_pass += ok ? 1 : 0;
    g_fail += ok ? 0 : 1;
    if (ok) {
        printf("  ok   %-52s =", what);
        for (int i = 0; i < n; i++) printf(" %s(mods=0x%02X)", kc_name(want[i].key), want[i].mods);
        if (n == 0) printf(" (no host key)");
        printf("\n");
    } else {
        printf("  FAIL %-52s expected:", what);
        for (int i = 0; i < n; i++) printf(" %s(mods=0x%02X)", kc_name(want[i].key), want[i].mods);
        if (n == 0) printf(" (no host key)");
        printf(" | got (%d):", g_ev_n);
        for (int i = 0; i < g_ev_n; i++) printf(" %s(mods=0x%02X)", kc_name(g_ev[i].key), g_ev[i].mods);
        printf("\n");
        print_report_list();
    }
    return ok;
}

/* 序列前缀/相等比较（T8 用）：A 是否与 B 完全一致。 */
static int events_equal(const host_ev_t *a, int an, const host_ev_t *b, int bn) {
    if (an != bn) return 0;
    for (int i = 0; i < an; i++)
        if (a[i].key != b[i].key || a[i].mods != b[i].mods) return 0;
    return 1;
}

#define EV(k, m) ((host_ev_t){(uint8_t)(k), (uint8_t)(m)})

/* 进入 NORMAL 后按一个「Shift+字母」命令（I / A / O 的真实物理路径：
 * NORMAL 层把大写字母原样送进流水线，glue 用物理 Shift → 折叠成 KV_MOD_LSFT）。 */
static void press_shifted(uint16_t letter) {
    press(KC_LSFT);
    run_ms(20); /* 让物理 Shift 自己的报告先被宿主采样（单槽端点约定 1） */
    press(letter);
}
static void release_shifted(uint16_t letter) {
    release(letter);
    release(KC_LSFT);
}

/* ==========================================================================
 * 1. `i` → 进入 Insert（光标处）
 *    宿主键：无（readme §4：i = 在光标处进入 Insert，不移动光标）
 * ========================================================================== */
static void test_i_enter_insert(void) {
    t_begin("1. i -> INSERT (in place)");
    reset();
    boot_to_normal();
    check_mode("开机 Esc（Insert→Normal）", KV_MODE_NORMAL);
    int mark = host_trace_len();

    press(KC_I);
    run_ms(60);
    check_mode("i", KV_MODE_INSERT);
    release(KC_I);
    run_ms(20);

    scan_events(mark);
    print_events("i");
    expect_events("i emits no host key (in-place)", NULL, 0);
    t_end();
}

/* ==========================================================================
 * 2. `I` → 行首（Home）后进入 Insert
 *    readme §4：I 的宿主键 = Home；且必须是**不带 Shift** 的 Home（否则宿主
 *    会变成 Shift+Home = 选中到行首，后续键入会替换整行）。
 * ========================================================================== */
static void test_I_line_start(void) {
    t_begin("2. I -> Home + INSERT");
    reset();
    boot_to_normal();
    check_mode("开机 Esc（Insert→Normal）", KV_MODE_NORMAL);
    int mark = host_trace_len();

    press_shifted(KC_I); /* Shift+i = I -> KV_C_I */
    run_ms(400);
    check_mode("I", KV_MODE_INSERT);
    release_shifted(KC_I);
    run_ms(30);

    scan_events(mark);
    print_events("I");
    host_ev_t want[] = {EV(KC_HOME, 0)};
    expect_events("I emits exactly Home, carrying no Shift", want, 1);
    t_end();
}

/* ==========================================================================
 * 3. `a` → 光标右侧进入 Insert
 *    readme §4：宿主键 = Right（进入 Insert 前把光标右移一格）
 * ========================================================================== */
static void test_a_after_cursor(void) {
    t_begin("3. a -> Right + INSERT");
    reset();
    boot_to_normal();
    check_mode("开机 Esc（Insert→Normal）", KV_MODE_NORMAL);
    int mark = host_trace_len();

    press(KC_A);
    run_ms(100);
    check_mode("a", KV_MODE_INSERT);
    release(KC_A);
    run_ms(20);

    scan_events(mark);
    print_events("a");
    host_ev_t want[] = {EV(KC_RGHT, 0)};
    expect_events("a emits exactly Right", want, 1);
    t_end();
}

/* ==========================================================================
 * 4. `A` → 行尾（End）后进入 Insert
 *    readme §4：宿主键 = End；同样必须不带 Shift（Shift+End = 选中到行尾）。
 * ========================================================================== */
static void test_A_line_end(void) {
    t_begin("4. A -> End + INSERT");
    reset();
    boot_to_normal();
    check_mode("开机 Esc（Insert→Normal）", KV_MODE_NORMAL);
    int mark = host_trace_len();

    press_shifted(KC_A); /* Shift+a = A -> KV_C_A */
    run_ms(400);
    check_mode("A", KV_MODE_INSERT);
    release_shifted(KC_A);
    run_ms(30);

    scan_events(mark);
    print_events("A");
    host_ev_t want[] = {EV(KC_END, 0)};
    expect_events("A emits exactly End, carrying no Shift", want, 1);
    t_end();
}

/* ==========================================================================
 * 5. `o` → 下方新起一行并进入 Insert
 *    readme §4：宿主键 = End + Shift+Enter（换行统一用 Shift+Enter）
 *    顺序不可交换（End 先把光标送到行尾，再 Shift+Enter 才会在下面开新行）。
 * ========================================================================== */
static void test_o_open_below(void) {
    t_begin("5. o -> End + Shift+Enter + INSERT");
    reset();
    boot_to_normal();
    check_mode("开机 Esc（Insert→Normal）", KV_MODE_NORMAL);
    int mark = host_trace_len();

    press(KC_O);
    run_ms(400);
    check_mode("o", KV_MODE_INSERT);
    release(KC_O);
    run_ms(20);

    scan_events(mark);
    print_events("o");
    host_ev_t want[] = {
        EV(KC_END, 0),
        EV(KC_ENT, MOD_BIT_LSHIFT), /* Shift+Enter：换行必须是带 Shift 的 Enter */
    };
    expect_events("o emits End then Shift+Enter", want, 2);
    t_end();
}

/* ==========================================================================
 * 6. `O` → 上方新起一行并进入 Insert
 *    readme §4：宿主键 = Home + Shift+Enter + Up
 *    （Home 到行首 → Shift+Enter 把本行劈开、上面出现空行 → Up 回到那个空行）
 * ========================================================================== */
static void test_O_open_above(void) {
    t_begin("6. O -> Home + Shift+Enter + Up + INSERT");
    reset();
    boot_to_normal();
    check_mode("开机 Esc（Insert→Normal）", KV_MODE_NORMAL);
    int mark = host_trace_len();

    press_shifted(KC_O); /* Shift+o = O -> KV_C_O */
    run_ms(500);
    check_mode("O", KV_MODE_INSERT);
    release_shifted(KC_O);
    run_ms(30);

    scan_events(mark);
    print_events("O");
    host_ev_t want[] = {
        EV(KC_HOME, 0),
        EV(KC_ENT, MOD_BIT_LSHIFT),
        EV(KC_UP, 0),
    };
    expect_events("O emits Home, Shift+Enter, Up (in order, no Shift leak)", want, 3);
    t_end();
}

/* ==========================================================================
 * 7. 插入模式 `Esc` → 回 Normal（readme §1：进入 Normal 不发送 Esc）
 *    夹具自证：同一台「宿主」在 Normal 空闲按 Esc 确实能收到真实 Esc，
 *    所以「插入 Esc 后 trace 里没有 Esc」不是观察面失灵。
 * ========================================================================== */
static void test_insert_esc_to_normal(void) {
    t_begin("7. INSERT Esc -> NORMAL (no host Esc)");
    reset();

    /* 开机状态就是 INSERT（readme §1），这里的第一击 Esc 本身就是一条
     * 「插入模式 Esc」路径：必须被吞掉、回到 Normal，宿主一个键都收不到。 */
    int mark_boot = host_trace_len();
    tap(KC_ESC);
    run_ms(30);
    check_mode("boot Insert Esc", KV_MODE_NORMAL);
    scan_events(mark_boot);
    print_events("boot Insert Esc");
    expect_events("boot Insert Esc emits no host key", NULL, 0);

    /* NORMAL -> INSERT（i：本测试的前置，`i` 自身的宿主键由 T1 负责；
     * 标记取在进入 Insert **之后**，使本段的断言与 T1 解耦）。 */
    press(KC_I);
    run_ms(40);
    check_mode("i（前置：进入 Insert）", KV_MODE_INSERT);
    release(KC_I);
    run_ms(20);
    int mark = host_trace_len();

    /* 插入模式 Esc：必须被吞掉并回到 Normal，宿主一个键都收不到 */
    press(KC_ESC);
    run_ms(30);
    release(KC_ESC);
    run_ms(30);

    check_mode("Insert Esc", KV_MODE_NORMAL);
    check_true("vim stays enabled after Insert Esc", kv_vim_enabled() ? 1 : 0,
               kv_vim_enabled() ? "(kv_vim_enabled()=true)" : "(kv_vim_enabled()=false)");

    scan_events(mark);
    print_events("Insert Esc after i");
    expect_events("Insert Esc emits no host key at all", NULL, 0);

    /* 阳性对照：Normal 空闲按 Esc = 真实 Esc（readme §1），证明本条 trace 能看见 Esc。
     * 放在本测试末尾：它会打开 3 s 宽限窗并回到 Insert，不影响上面的断言。 */
    int mark2 = host_trace_len();
    press(KC_ESC);
    run_ms(30);
    release(KC_ESC);
    run_ms(30);
    scan_events(mark2);
    print_events("control: idle-Normal Esc");
    host_ev_t ctrl[] = {EV(KC_ESC, 0)};
    expect_events("control: idle-Normal Esc is a real host Esc", ctrl, 1);
    check_mode("control: idle-Normal Esc", KV_MODE_INSERT);
    t_end();
}

/* ==========================================================================
 * 8. 插入的文本被记录 ⇒ `.` 回放同一段插入
 *
 *    流程：Normal 下 `i` → 键入 `x`、`y` → `Esc`（退出插入，D26 会补恰好一个 Left
 *    把宿主光标退回最后一个插入字符）→ `.`。
 *
 *    绿条件（两条，缺一即红）：
 *      a) `.` 之后宿主**再次**收到字面量 x、y（无 Ctrl/Shift 装饰）——
 *         说明插入期键入的文本被记录并回放；
 *      b) `.` 产生的整段宿主事件与首次进入插入后产生的整段**完全一致**
 *         （=. 回放与首次执行逐键等价），且 `.` 结束后停在 Normal。
 *    红的样子：`. ` 什么都不发（固件没记录）；或把 x 当普通模式命令执行
 *    （宿主会看到 Shift+Right / Ctrl+X 之类，而不是字面量 x）。
 * ========================================================================== */
static void test_insert_text_recorded_for_dot(void) {
    t_begin("8. inserted text recorded -> . replays it");
    reset();
    boot_to_normal();
    check_mode("开机 Esc（Insert→Normal）", KV_MODE_NORMAL);

    /* ---- 首次插入：i, x, y, Esc ----
     * 两个录像起点，各管一件事，使本测试与 T1（`i` 原地进插入、不发宿主键）
     * 互不牵连：
     *   mark_entry —— 整段「入口 + 键入 + 退出补偿」，用于和 `.` 的回放做等价比较
     *                 （回放本身会把入口键一起重放，两边必须同起点才可比）；
     *   mark_body  —— 只含键入文本 + 退出补偿，用于断言「x、y 真的到了宿主」。 */
    int mark_entry = host_trace_len();
    press(KC_I);
    run_ms(40);
    check_mode("i（前置：进入 Insert）", KV_MODE_INSERT);
    release(KC_I);
    run_ms(20);
    int mark_body = host_trace_len();

    type_key(KC_X); /* 插入期键入的字符（KV_X 是 vim 键码，引擎必经此处记录） */
    type_key(KC_Y);

    /* 首次插入的宿主侧证据：字面量 x、y 都到了宿主 */
    int mark_typed = host_trace_len();
    scan_events(mark_body);
    print_events("first insert: typed text");
    host_ev_t typed_prefix[] = {EV(KC_X, 0), EV(KC_Y, 0)};
    expect_events("first insert types literal x then y", typed_prefix, 2);

    /* Esc 退出插入：宿主不接收 Esc；D26 补的 Left 归入本段（用于下面的等价比较） */
    press(KC_ESC);
    run_ms(300);
    release(KC_ESC);
    run_ms(60);
    check_mode("Insert Esc", KV_MODE_NORMAL);
    scan_events(mark_typed);
    print_events("first insert: Esc compensation");

    /* 首次插入的完整宿主事件 = 键入文本 + 退出插入的补偿键（整段从 `i` 之前开始） */
    int mark_dot = host_trace_len();
    scan_events(mark_entry);
    print_events("first insert: full stream (entry + text + compensation)");
    host_ev_t first[EV_CAP];
    int       first_n = g_ev_n;
    memcpy(first, g_ev, sizeof(host_ev_t) * (size_t)g_ev_n);

    /* ---- `.` 回放 ---- */
    press(KC_DOT);
    run_ms(500);
    check_mode(".", KV_MODE_NORMAL); /* 真实 Vim：`.` 结束后停在 Normal */
    release(KC_DOT);
    run_ms(40);

    scan_events(mark_dot);
    print_events(". replay");

    /* a) 回放里必须有**连续**的字面量 x、y（不是 Shift+Right / Ctrl+X 之类的命令键）。
     *    不假设入口 `i` 是否发键（那是 T1 的要求）：只要求 x、y 相邻且无 modifier，
     *    这样本断言只对「插入文本被记录并回放」负责。 */
    int xy_at = -1;
    for (int i = 0; i + 1 < g_ev_n; i++) {
        if (g_ev[i].key == KC_X && g_ev[i].mods == 0 && g_ev[i + 1].key == KC_Y &&
            g_ev[i + 1].mods == 0) {
            xy_at = i;
            break;
        }
    }
    check_true("'.' replays literal x then y (no command keys)", xy_at >= 0,
               xy_at >= 0 ? "(consecutive x,y with mods=0)" : "(see event list above)");

    /* b) 回放与首次执行等价（逐键一致，含 D26 的 Left 补偿） */
    int same = events_equal(g_ev, g_ev_n, first, first_n);
    {
        char detail[160];
        snprintf(detail, sizeof detail, "(replay %d events vs first %d)", g_ev_n, first_n);
        check_true("'.' reproduces the first insertion's host stream", same, detail);
    }
    if (!same) {
        printf("    first  :");
        for (int i = 0; i < first_n; i++)
            printf(" %s(mods=0x%02X)", kc_name(first[i].key), first[i].mods);
        printf("\n    replay :");
        for (int i = 0; i < g_ev_n; i++)
            printf(" %s(mods=0x%02X)", kc_name(g_ev[i].key), g_ev[i].mods);
        printf("\n");
    }
    t_end();
}

/* ========================================================================== */
int main(void) {
    printf("== test_func_insert_b: readme.md §4 insertion (host_trace, frame model) ==\n");

    test_i_enter_insert();
    test_I_line_start();
    test_a_after_cursor();
    test_A_line_end();
    test_o_open_below();
    test_O_open_above();
    test_insert_esc_to_normal();
    test_insert_text_recorded_for_dot();

    printf("\n== summary ==\n");
    int bad = 0;
    for (int i = 0; i < g_result_n; i++) {
        printf("  %-44s %s  (%d ok, %d failed)\n", g_results[i].name,
               g_results[i].fail == 0 ? "PASS" : "FAIL", g_results[i].pass, g_results[i].fail);
        if (g_results[i].fail) bad++;
    }
    printf("== test_func_insert_b: %d requirement(s), %d FAIL, checks pass=%d fail=%d ==\n",
           g_result_n, bad, g_pass, g_fail);
    return bad ? 1 : 0;
}
