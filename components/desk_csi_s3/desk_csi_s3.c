// SPDX-License-Identifier: MIT
#include "desk_csi_s3.h"
#include <string.h>

static bool unicast(const uint8_t mac[6])
{
    static const uint8_t zero[6] = {0};
    return (mac[0] & 1u) == 0 && memcmp(mac, zero, 6) != 0;
}

bool desk_csi_s3_open(desk_csi_s3_t *ctx, const desk_csi_s3_window_t *window)
{
    if (!ctx || !window || ctx->active) return false;
    const desk_csi_s3_link_t *link = &window->link;
    if (link->run <= ctx->window.link.run || !link->network_generation ||
        link->channel < 1 || link->channel > 14 || !unicast(link->source) ||
        !unicast(link->destination) || !memcmp(link->source, link->destination, 6)) {
        return false;
    }
    ctx->window = *window;
    ctx->active = true;
    ctx->has_frame = false;
    return true;
}

void desk_csi_s3_close(desk_csi_s3_t *ctx)
{
    if (ctx) ctx->active = false;
}

desk_csi_s3_status_t desk_csi_s3_extract(desk_csi_s3_t *ctx,
    const desk_csi_s3_frame_t *frame, desk_csi_s3_sample_t *out)
{
    if (!out) return DESK_CSI_S3_INVALID;
    *out = (desk_csi_s3_sample_t){0};
    if (!ctx || !frame || !frame->lltf) return DESK_CSI_S3_INVALID;
    if (!ctx->active) return DESK_CSI_S3_CLOSED;
    const desk_csi_s3_meta_t *m = &frame->meta;
    const desk_csi_s3_window_t *w = &ctx->window;
    if (m->link.run != w->link.run ||
        m->link.network_generation != w->link.network_generation) {
        return DESK_CSI_S3_GENERATION;
    }
    if (m->link.channel != w->link.channel ||
        memcmp(m->link.source, w->link.source, 6) ||
        memcmp(m->link.destination, w->link.destination, 6)) return DESK_CSI_S3_LINK;
    if (frame->length != DESK_CSI_S3_BYTES || frame->cwb || frame->rx_state) {
        return DESK_CSI_S3_INVALID;
    }
    if (m->at_ms < w->start_ms || m->at_ms - w->start_ms >= DESK_CSI_S3_WINDOW_MS ||
        (ctx->has_frame && m->at_ms < ctx->last_ms)) return DESK_CSI_S3_TIME;
    if (ctx->has_frame && m->at_ms - ctx->last_ms < DESK_CSI_S3_PERIOD_MS) {
        return DESK_CSI_S3_THROTTLED;
    }

    /* Lowest pair starts at byte 10. Even a bad first word leaves all eight intact. */
    static const uint8_t pairs[DESK_CSI_S3_TONES] = {5, 11, 18, 24, 40, 46, 53, 59};
    for (unsigned i = 0; i < DESK_CSI_S3_TONES; ++i) {
        const int8_t *pair = frame->lltf + 2 * pairs[i];
        const int32_t im = pair[0], re = pair[1];
        out->power[i] = (uint16_t)(im * im + re * re);
    }
    out->meta = *m;
    out->motion_eligible = w->motion_epoch && m->motion.epoch == w->motion_epoch &&
        m->motion.at_ms <= m->at_ms && m->at_ms - m->motion.at_ms <= DESK_CSI_S3_MOTION_MS &&
        m->motion.head_locked && m->motion.stationary && !m->motion.commanded_motion;
    ctx->has_frame = true;
    ctx->last_ms = m->at_ms;
    return DESK_CSI_S3_OK;
}
