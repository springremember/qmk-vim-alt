/* host_frame.h — frame-aware host model for the glue tests (D30 test-first).
 *
 * Why: the existing qmk_stub.h host API is a pure "call log" — `register_code`
 * updates an array and returns; `wait_ms` is a no-op.  That model cannot
 * distinguish "Ctrl is registered 5 ms before V" from "Ctrl and V change in the
 * same host polling frame", so D29/D30-class defects (a modifier report and a
 * key report landing in one frame) survive every gate.
 *
 * This model adds the missing layer: a host that samples the keyboard at a
 * fixed poll period and applies either KEEP_LAST (endpoint overwrite) or
 * KEEP_FIRST (busy -> drop) semantics.  Tests drive the firmware with
 * vim_glue_task() one virtual millisecond at a time (never kv_emit_flush_now),
 * then assert on the trace of reports the host actually received.
 *
 * Enabled by compiling with -DKV_HOST_FRAME_MODEL (qmk_stub.h maps wait_ms()
 * onto host_wait_ms()).  Tests that do not define it keep the old no-op stub.
 */
#pragma once

#include <stdint.h>
#include <stdbool.h>

typedef struct {
    uint8_t mods;
    uint8_t keys[6]; /* boot-protocol style: up to 6 distinct keycodes */
} kbd_report_t;

typedef enum {
    HOST_KEEP_LAST = 0, /* endpoint overwrite: newest report wins */
    HOST_KEEP_FIRST = 1 /* endpoint busy: the new report is dropped */
} host_write_t;

typedef enum {
    HOST_WAIT_YIELD = 0, /* USB/BLE service runs during wait_ms */
    HOST_WAIT_BLOCK = 1  /* service is starved (worst case) */
} host_wait_t;

/* (Re)initialize: host clock 0, empty trace, poll period, endpoint policy. */
void host_reset(uint16_t poll_ms, host_write_t write_policy, host_wait_t wait_policy);

/* Advance the host clock by one millisecond; may sample one report. */
void host_advance_1ms(void);

/* Trace access (reports the host actually received, in order). */
int                 host_trace_len(void);
const kbd_report_t *host_trace(int index);
uint32_t            host_waited_ms(void); /* total ms spent inside wait_ms() */
uint32_t            host_now_ms(void);    /* current host clock */

/* Provided to qmk_stub.h: implements the firmware's blocking wait. */
void host_wait_ms(uint32_t ms);
