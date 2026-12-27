// SPDX-License-Identifier: MIT
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Starting values for desktop replay. All times are in head-local milliseconds. */
enum {
    DESK_EMPTY_MS = 3000,
    DESK_PRESENT_MS = 1500,
    DESK_FRESH_MS = 2000,
    DESK_COOLDOWN_MS = 30000
};

typedef enum { DESK_UNKNOWN, DESK_EMPTY, DESK_PRESENT } desk_state_t;

typedef struct {
    uint64_t now_ms;
    uint64_t radar_ms;       /* Source time mapped to the head clock, not poll time. */
    desk_state_t radar;
    bool base_online;        /* Fresh heartbeat for this base session. */
    bool motion_clear;       /* Fresh evidence of both head and base being still. */
    bool busy;               /* Conversation, tool, practice, cancel or other lock. */
    bool touch;              /* A touch in this tick takes priority. */
    bool csi_activity;       /* Optional fresh activity annotation, defaults off. */
} desk_input_t;

typedef struct {
    desk_state_t state;       /* Last confirmed state while evidence remains valid. */
    bool glance;              /* Single tick proposal, never queued for later. */
    bool csi_activity;        /* Annotation only. False includes unavailable CSI. */
} desk_result_t;

/* Zero-initialize once per head boot. Keep private to one task. */
typedef struct {
    uint64_t last_now_ms, last_radar_ms, since_ms, last_glance_ms;
    desk_state_t state, candidate;
    bool armed, require_new_sample, issued;
} desk_presence_t;

/* Feed snapshots on context changes and on clock ticks, including during silence. */
desk_result_t desk_presence_step(desk_presence_t *p, const desk_input_t *in);

#ifdef __cplusplus
}
#endif
