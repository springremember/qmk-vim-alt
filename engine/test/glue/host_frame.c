/* host_frame.c — frame-aware host model (D30 test-first).  See host_frame.h.
 *
 * Compiled only into the host-frames test TU (with -DKV_HOST_FRAME_MODEL).
 * Implements the QMK host API that qmk_stub.h declares, plus:
 *   - a virtual millisecond clock driven by wait_ms()/host_advance_1ms();
 *   - an endpoint that is sampled every `poll_ms` milliseconds;
 *   - a trace of the reports the host actually received.
 *
 * Report semantics: the firmware's register_* / unregister_* calls update the
 * current keyboard report; the host samples it at its own poll rate.  Two
 * consecutive changes inside one poll window are collapsed: KEEP_LAST samples
 * the newest (endpoint overwrite), KEEP_FIRST samples the oldest and drops the
 * rest (endpoint busy).  That is exactly the layer qmk_stub.h never had.
 */
#include <string.h>
#include "host_frame.h"
#include "qmk_stub.h"

/* ---- trace ---- */
#define HOST_TRACE_CAP 4096
static kbd_report_t s_trace[HOST_TRACE_CAP];
static int          s_trace_n;

/* ---- endpoint (single-slot, the STRICTEST host) ----
 * Real QMK keyboards differ: an old single-buffer endpoint drops/overwrites a
 * report that arrives while the previous one is still in flight; a modern
 * 4-deep FIFO does not.  Tests must be strict, so the model uses ONE slot: the
 * host samples it once per poll period; a second report written in the same
 * window is lost (KEEP_FIRST) or overwrites the first (KEEP_LAST).  A D29-style
 * gap is therefore mandatory, not optional. */
static kbd_report_t s_endpoint;
static bool         s_ep_full;

/* ---- virtual clock ---- */
static uint32_t s_ticks;

/* ---- host polling ---- */
static uint16_t     s_poll_ms;
static host_write_t s_write_policy;
static host_wait_t  s_wait_policy;

/* ---- keyboard report state (firmware side) ---- */
static kbd_report_t s_cur;      /* what the firmware has registered now */
static uint32_t     s_waited_ms;

/* ---- modifier keycodes tracked in s_cur.mods ---- */
static uint8_t mod_bit_of(uint16_t kc) {
    if (kc >= KC_LCTL && kc <= KC_RGUI) return (uint8_t)(1u << (kc - KC_LCTL));
    return 0;
}

static int find_key(uint16_t kc) {
    for (int i = 0; i < 6; i++)
        if (s_cur.keys[i] == (uint8_t)kc) return i;
    return -1;
}

/* Record that the report changed: write it into the single-slot endpoint. */
static void mark_dirty(void) {
    if (s_ep_full && s_write_policy == HOST_KEEP_FIRST) {
        return; /* endpoint busy: new report dropped */
    }
    s_endpoint = s_cur; /* KEEP_LAST overwrites the in-flight report */
    s_ep_full  = true;
}

static void trace_push(const kbd_report_t *r) {
    if (s_trace_n < HOST_TRACE_CAP) s_trace[s_trace_n++] = *r;
}

/* Host samples the endpoint at this instant (one report per poll period). */
static void host_sample(void) {
    if (!s_ep_full) return;
    trace_push(&s_endpoint);
    s_ep_full = false;
}

/* ---- public model API ---- */
void host_reset(uint16_t poll_ms, host_write_t write_policy, host_wait_t wait_policy) {
    memset(s_trace, 0, sizeof(s_trace));
    s_trace_n = 0;
    s_ticks   = 0;
    s_poll_ms = poll_ms ? poll_ms : 1;
    s_write_policy = write_policy;
    s_wait_policy  = wait_policy;
    memset(&s_cur, 0, sizeof(s_cur));
    memset(&s_endpoint, 0, sizeof(s_endpoint));
    s_ep_full    = false;
    s_waited_ms  = 0;
}

void host_advance_1ms(void) {
    s_ticks++;
    if (s_poll_ms && (s_ticks % s_poll_ms) == 0) host_sample();
}

int host_trace_len(void) { return s_trace_n; }

const kbd_report_t *host_trace(int index) {
    if (index < 0 || index >= s_trace_n) return NULL;
    return &s_trace[index];
}

uint32_t host_waited_ms(void) { return s_waited_ms; }
uint32_t host_now_ms(void) { return s_ticks; }

void host_wait_ms(uint32_t ms) {
    s_waited_ms += ms;
    if (s_wait_policy == HOST_WAIT_BLOCK) {
        /* Service is starved: time passes but the endpoint is not sampled. */
        s_ticks += ms;
        return;
    }
    for (uint32_t i = 0; i < ms; i++) host_advance_1ms();
}

/* ---- QMK host API ---- */
uint8_t get_mods(void) { return s_cur.mods; }
void    clear_mods(void) { s_cur.mods = 0; mark_dirty(); }
void    set_mods(uint8_t m) { s_cur.mods = m; mark_dirty(); }

void register_mods(uint8_t m) {
    s_cur.mods |= m;
    mark_dirty();
}
void unregister_mods(uint8_t m) {
    s_cur.mods &= (uint8_t)~m;
    mark_dirty();
}

/* D30 single-report chord primitives (QMK action_util semantics): mutate the
 * report ONLY; nothing is transmitted until send_keyboard_report() runs. */
void add_mods(uint8_t m) { s_cur.mods |= m; }
void del_mods(uint8_t m) { s_cur.mods &= (uint8_t)~m; }
void add_key(uint8_t kc) {
    if (kc == KC_NO) return;
    if (find_key(kc) >= 0) return;
    for (int i = 0; i < 6; i++) {
        if (s_cur.keys[i] == 0) {
            s_cur.keys[i] = kc;
            return;
        }
    }
}
void del_key(uint8_t kc) {
    int i = find_key(kc);
    if (i >= 0) s_cur.keys[i] = 0;
}
/* Test query: is KC_<kc> currently held in the (unsent) report buffer?  Covers
 * both plain keys and modifier bits, so add_mods/add_key paths are visible too. */
bool host_key_held(uint16_t kc) {
    if (kc >= KC_LCTL && kc <= KC_RGUI) {
        uint8_t bit = (uint8_t)(1u << (kc - KC_LCTL));
        return (s_cur.mods & bit) != 0;
    }
    return find_key((uint8_t)kc) >= 0;
}
void send_keyboard_report(void) {
    /* QMK's send_keyboard_report() writes the report into the endpoint once
     * per call.  With the single-slot endpoint above, two sends inside one
     * host poll window collapse (KEEP_FIRST drops the second, KEEP_LAST keeps
     * only the newest) -- which is exactly what a D29/D30 gap prevents. */
    mark_dirty();
}

void register_code(uint16_t kc) {
    uint8_t mb = mod_bit_of(kc);
    if (mb) {
        s_cur.mods |= mb;
        mark_dirty();
        return;
    }
    if (kc == KC_NO) return;
    if (find_key(kc) >= 0) return;
    for (int i = 0; i < 6; i++) {
        if (s_cur.keys[i] == 0) {
            s_cur.keys[i] = (uint8_t)kc;
            mark_dirty();
            return;
        }
    }
    /* 6KRO full: QMK drops the 7th key silently; mirror that. */
}

void unregister_code(uint16_t kc) {
    uint8_t mb = mod_bit_of(kc);
    if (mb) {
        s_cur.mods &= (uint8_t)~mb;
        mark_dirty();
        return;
    }
    if (kc == KC_NO) return;
    int i = find_key(kc);
    if (i >= 0) {
        s_cur.keys[i] = 0;
        mark_dirty();
    }
}

/* Air75 V2 config.h: #define TAP_CODE_DELAY 8.  The real tap_code16() waits
 * that long between press and release; using 0 here made every shortcut /
 * Shift+Esc test blind to its report. */
#define HOST_TAP_CODE_DELAY 8
void tap_code(uint16_t kc) {
    register_code(kc);
    host_wait_ms(HOST_TAP_CODE_DELAY);
    unregister_code(kc);
}

void tap_code16(uint16_t kc) {
    uint8_t  mods = (uint8_t)((kc >> 8) & 0xFF);
    uint16_t base = (uint16_t)(kc & 0xFF);
    if (mods) register_mods(mods);
    register_code(base);
    /* QMK's tap_code16_delay() waits TAP_CODE_DELAY between press and release
     * (quantum.c:137-151; Air75 config.h sets it to 8).  Without this the
     * single-slot endpoint collapses the press+release into one frame and the
     * host never sees the tap -- a model-fidelity artefact (three independent
     * function tests hit exactly this), not a firmware bug. */
    host_wait_ms(HOST_TAP_CODE_DELAY);
    unregister_code(base);
    if (mods) unregister_mods(mods);
}

/* Layer switches (design §4.19). */
void layer_on(uint8_t layer)  { layer_state |= (1UL << layer); }
void layer_off(uint8_t layer) { layer_state &= ~(1UL << layer); }

uint16_t timer_read(void) { return (uint16_t)s_ticks; }
uint16_t timer_elapsed(uint16_t since) { return (uint16_t)((uint16_t)s_ticks - since); }
uint32_t timer_read32(void) { return s_ticks; }
uint32_t timer_elapsed32(uint32_t since) { return s_ticks - since; }
