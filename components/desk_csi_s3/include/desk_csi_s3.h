// SPDX-License-Identifier: MIT
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    DESK_CSI_S3_BYTES = 128,
    DESK_CSI_S3_TONES = 8,
    DESK_CSI_S3_PERIOD_MS = 40,
    DESK_CSI_S3_WINDOW_MS = 18000,
    DESK_CSI_S3_MOTION_MS = 250
};

typedef struct {
    uint32_t run, network_generation;
    uint8_t source[6], destination[6], channel;
} desk_csi_s3_link_t;

typedef struct {
    desk_csi_s3_link_t link; /* Expected AP to station direction. */
    uint64_t start_ms;
    uint32_t motion_epoch;   /* Zero means no trusted stationary reference. */
} desk_csi_s3_window_t;

typedef struct {
    uint64_t at_ms;
    uint32_t epoch;
    bool head_locked, stationary, commanded_motion;
} desk_csi_s3_motion_t;

typedef struct {
    desk_csi_s3_link_t link;
    desk_csi_s3_motion_t motion;
    uint64_t at_ms;          /* Head-local clock shared with motion and window. */
    int8_t rssi_dbm, fft_gain;
    uint8_t agc_gain, sig_mode;
    bool first_word_invalid;
} desk_csi_s3_meta_t;

typedef struct {
    desk_csi_s3_meta_t meta;
    const int8_t *lltf;      /* Borrowed, interleaved signed imaginary and real. */
    size_t length;
    uint8_t cwb, rx_state;
} desk_csi_s3_frame_t;

typedef struct {
    desk_csi_s3_meta_t meta;
    uint16_t power[DESK_CSI_S3_TONES];
    bool motion_eligible;
} desk_csi_s3_sample_t;

typedef enum {
    DESK_CSI_S3_OK,
    DESK_CSI_S3_INVALID,
    DESK_CSI_S3_CLOSED,
    DESK_CSI_S3_GENERATION,
    DESK_CSI_S3_LINK,
    DESK_CSI_S3_TIME,
    DESK_CSI_S3_THROTTLED
} desk_csi_s3_status_t;

/* One consumer, zero-initialized. The owner controls the Wi-Fi lifecycle. */
typedef struct {
    desk_csi_s3_window_t window;
    uint64_t last_ms;
    bool active, has_frame;
} desk_csi_s3_t;

bool desk_csi_s3_open(desk_csi_s3_t *ctx, const desk_csi_s3_window_t *window);
void desk_csi_s3_close(desk_csi_s3_t *ctx);
/* Only OK produces a sample. Check motion_eligible before comparing features. */
desk_csi_s3_status_t desk_csi_s3_extract(desk_csi_s3_t *ctx,
    const desk_csi_s3_frame_t *frame, desk_csi_s3_sample_t *out);

#ifdef __cplusplus
}
#endif
