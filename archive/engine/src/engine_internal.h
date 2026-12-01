/* engine_internal.h — shared state and internal helpers of the engine.
 *
 * REWRITE 4 (2026-12): engine.c was split into state.c / rec.c / feed.c /
 * engine.c.  Everything here is internal to the engine sources; the public
 * API stays in ../include/kv.h.
 */
#ifndef ENGINE_INTERNAL_H
#define ENGINE_INTERNAL_H

#include <stdint.h>
#include <stdbool.h>
#include "../include/kv.h"
#include "classify.h"
#include "ctx.h"
#include "emit.h"
#include "command.h"

#define REC_MAX 64

/* internal feed result: consumed / pass-through / needs re-identification */
typedef enum { R_CONSUMED = 0, R_PASSTHROUGH, R_REIDENTIFY } kv_feed_t;

/* ---- shared state (defined in state.c) ---- */
extern bool         s_enabled;
extern kv_mode_t    s_mode;
extern kv_state_t   s_state;
extern kv_ctx_t     s_ctx;
extern kv_keycode_t s_rec[REC_MAX];
extern bool         s_rec_iscnt[REC_MAX];
extern int          s_rec_len;
extern bool         s_rec_change;
extern bool         s_rec_overflow;
extern bool         s_ins_typed;
extern int          s_ins_count;
extern kv_keycode_t s_last[REC_MAX];
extern bool         s_last_iscnt[REC_MAX];
extern int          s_last_len;
extern bool         s_replaying;
extern int          s_last_cost;
extern uint8_t      s_visual_digits;
extern bool         s_visual_gp;

/* ---- common.c ---- */
void        reset_pending(void);
int         digit_of(kv_keycode_t kc);
bool        kc_is_count_digit(kv_keycode_t kc, kv_state_t st_before);
kv_keycode_t digit_kc(int d);
int         fold_counts(int n, int n2);
kv_motion_t motion_of(kv_keycode_t kc);
void        abort_input(void);

/* ---- rec.c (. repeat) ---- */
void rec_push(kv_keycode_t kc, bool is_cnt);
bool rec_should_record(kv_token_t t);
bool rec_is_change(kv_token_t t, kv_keycode_t kc);
void rec_commit(void);
void rec_clear(void);
void rec_commit_insert(void);
void rec_replay(void);
void rec_replay_n(int n);

/* ---- normal.c / visual.c ---- */
void       do_single(kv_token_t t, kv_keycode_t kc);
kv_feed_t  feed_normal(kv_keycode_t kc);
kv_feed_t  feed_visual(kv_keycode_t kc);

#endif /* ENGINE_INTERNAL_H */
