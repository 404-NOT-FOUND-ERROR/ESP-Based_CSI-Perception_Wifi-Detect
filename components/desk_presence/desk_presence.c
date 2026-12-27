// SPDX-License-Identifier: MIT
#include "desk_presence.h"

/* Drop evidence at discontinuities. Keep the action budget across reconnects. */
static desk_result_t invalidate(desk_presence_t *p)
{
    p->candidate = DESK_UNKNOWN;
    p->state = DESK_UNKNOWN;
    p->armed = false;
    p->require_new_sample = true;
    p->last_radar_ms = p->last_now_ms;
    return (desk_result_t){0};
}

desk_result_t desk_presence_step(desk_presence_t *p, const desk_input_t *in)
{
    if (!p) return (desk_result_t){0};
    if (!in || in->now_ms < p->last_now_ms) return invalidate(p);
    p->last_now_ms = in->now_ms;

    const uint64_t t = in->radar_ms;
    if (!in->base_online || !in->motion_clear ||
        (in->radar != DESK_EMPTY && in->radar != DESK_PRESENT) ||
        t > in->now_ms || in->now_ms - t > DESK_FRESH_MS) {
        return invalidate(p);
    }
    /* A cached frame from before a reset cannot start a new observation. */
    if (p->require_new_sample && t <= p->last_radar_ms) return (desk_result_t){0};
    p->require_new_sample = false;

    if (p->candidate != DESK_UNKNOWN) {
        if (t < p->last_radar_ms || (t == p->last_radar_ms && p->candidate != in->radar)) {
            return invalidate(p);
        }
        if (t - p->last_radar_ms > DESK_FRESH_MS) {
            p->candidate = DESK_UNKNOWN;
            p->state = DESK_UNKNOWN;
            p->armed = false;
        }
    }
    p->last_radar_ms = t;
    if (p->candidate != in->radar) {
        p->candidate = in->radar;
        p->since_ms = t;
    }

    /* Dwell advances only on new source samples. Context can veto on any tick. */
    const uint64_t dwell = t - p->since_ms;
    bool glance = false;
    if (in->radar == DESK_EMPTY) {
        if (dwell >= DESK_EMPTY_MS) {
            p->state = DESK_EMPTY;
            p->armed = true;
        }
    } else {
        const bool cooling = p->issued &&
            (t < p->last_glance_ms || t - p->last_glance_ms < DESK_COOLDOWN_MS);
        if (in->touch || in->busy || cooling) p->armed = false;
        if (dwell >= DESK_PRESENT_MS) {
            p->state = DESK_PRESENT;
            glance = p->armed;
            p->armed = false;
            if (glance) {
                p->issued = true;
                p->last_glance_ms = in->now_ms;
            }
        }
    }
    return (desk_result_t){p->state, glance, in->csi_activity};
}
