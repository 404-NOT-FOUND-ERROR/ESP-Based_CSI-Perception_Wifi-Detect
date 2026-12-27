// SPDX-License-Identifier: MIT
#ifndef DESK_RADAR_H
#define DESK_RADAR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    DESK_RADAR_CMD = 0x08, /* proposed extension, independent of magnetic samples */
    DESK_RADAR_VERSION = 1,
    DESK_RADAR_FRAME_SIZE = 12,
    DESK_RADAR_PAYLOAD_SIZE = 6,
    DESK_RADAR_PERIOD_MS = 500,
    DESK_RADAR_SOURCE_TTL_MS = 1000,
    DESK_RADAR_TTL_MS = 2000,
};

/* Zero-initialize both states. The application serializes access on each MCU.
 * Each side uses its own monotonic millisecond clock, modulo 2^32. */
typedef struct {
    uint32_t byte_ms, reading_ms, sent_ms;
    uint16_t distance_raw;
    uint8_t line[15]; /* distance: + optional space + 5 decimal digits */
    uint8_t used, next_sequence;
    bool discard, pending, present, sent;
} desk_radar_tx_t;

typedef struct {
    uint32_t received_ms;
    uint16_t distance_raw;
    uint8_t sequence, age_10ms;
    bool present, valid;
} desk_radar_rx_t;

typedef struct {
    bool known, present;
    uint16_t distance_raw;
    uint32_t age_ms;
    uint8_t sequence;
} desk_radar_sample_t;

/* C61. True once for each complete OFF or distance line. */
bool desk_radar_feed(desk_radar_tx_t *tx, uint8_t byte, uint32_t now_ms);

/* C61. Produce one frame for the latest unsent reading, at most twice a second.
 * The caller provides DESK_RADAR_FRAME_SIZE bytes and owns UART scheduling. */
bool desk_radar_encode(desk_radar_tx_t *tx, uint32_t now_ms,
                       uint8_t frame[DESK_RADAR_FRAME_SIZE]);

/* S3. Use this entry point after the existing frame decoder checks the envelope. */
bool desk_radar_payload(desk_radar_rx_t *rx, uint8_t command,
                        const uint8_t *payload, size_t length, uint32_t now_ms);

/* S3. For a complete frame, verify the envelope here instead. */
bool desk_radar_receive(desk_radar_rx_t *rx, const uint8_t *frame,
                        size_t length, uint32_t now_ms);

/* Offline invalidates the snapshot. Check known before using any other field. */
desk_radar_sample_t desk_radar_read(desk_radar_rx_t *rx, uint32_t now_ms,
                                    bool base_online);

#ifdef __cplusplus
}
#endif
#endif
