// SPDX-License-Identifier: MIT
#include "desk_radar.h"

#include <string.h>

static bool parse_line(desk_radar_tx_t *tx)
{
    if (tx->used == 3 && memcmp(tx->line, "OFF", 3) == 0) {
        tx->present = false;
        tx->distance_raw = 0;
        return true;
    }

    const size_t prefix = sizeof("distance:") - 1;
    if (tx->used <= prefix || memcmp(tx->line, "distance:", prefix) != 0) {
        return false;
    }
    size_t pos = prefix;
    if (tx->line[pos] == ' ') {
        ++pos;
    }
    if (pos == tx->used || tx->used - pos > 5) {
        return false;
    }
    uint32_t distance = 0;
    for (; pos < tx->used; ++pos) {
        const uint8_t c = tx->line[pos];
        if (c < '0' || c > '9') {
            return false;
        }
        distance = distance * 10u + (c - '0');
    }
    if (distance > UINT16_MAX) {
        return false;
    }
    tx->present = true;
    tx->distance_raw = (uint16_t)distance;
    return true;
}

bool desk_radar_feed(desk_radar_tx_t *tx, uint8_t byte, uint32_t now_ms)
{
    if (!tx) {
        return false;
    }
    if (now_ms - tx->byte_ms > 250u) {
        tx->used = 0;
        tx->discard = false;
    }
    tx->byte_ms = now_ms;
    if (byte == '\r' || byte == '\n') {
        const bool accepted = !tx->discard && parse_line(tx);
        tx->used = 0;
        tx->discard = false;
        if (accepted) {
            tx->reading_ms = now_ms;
            tx->pending = true;
        }
        return accepted;
    }
    if (byte < 32 || byte > 126 || tx->used >= sizeof(tx->line)) {
        tx->discard = true; /* Discard the whole line, including a valid-looking suffix. */
    } else if (!tx->discard) {
        tx->line[tx->used++] = byte;
    }
    return false;
}

/* The head/base protocol sums the command and data, modulo 256. */
static uint8_t checksum(const uint8_t *frame)
{
    unsigned sum = 0;
    for (size_t i = 4; i < DESK_RADAR_FRAME_SIZE - 1; ++i) {
        sum += frame[i];
    }
    return (uint8_t)sum;
}

bool desk_radar_encode(desk_radar_tx_t *tx, uint32_t now_ms,
                       uint8_t frame[DESK_RADAR_FRAME_SIZE])
{
    if (!tx || !frame || !tx->pending) {
        return false;
    }
    const uint32_t age = now_ms - tx->reading_ms;
    if (age > DESK_RADAR_SOURCE_TTL_MS) {
        tx->pending = false;
        return false;
    }
    if (tx->sent && now_ms - tx->sent_ms < DESK_RADAR_PERIOD_MS) {
        return false;
    }

    frame[0] = 0xaa;
    frame[1] = 0x55;
    frame[2] = 0;
    frame[3] = 1 + DESK_RADAR_PAYLOAD_SIZE;
    frame[4] = DESK_RADAR_CMD;
    frame[5] = DESK_RADAR_VERSION;
    frame[6] = tx->present;
    frame[7] = (uint8_t)(tx->distance_raw >> 8);
    frame[8] = (uint8_t)tx->distance_raw;
    frame[9] = tx->next_sequence++;
    frame[10] = (uint8_t)((age + 9u) / 10u); /* Round age up, never refresh old data. */
    frame[11] = checksum(frame);
    tx->sent = true;
    tx->sent_ms = now_ms;
    tx->pending = false;
    return true;
}

bool desk_radar_payload(desk_radar_rx_t *rx, uint8_t command,
                        const uint8_t *payload, size_t length, uint32_t now_ms)
{
    if (!rx || !payload || command != DESK_RADAR_CMD || length != DESK_RADAR_PAYLOAD_SIZE ||
        payload[0] != DESK_RADAR_VERSION || payload[1] > 1 ||
        payload[5] > DESK_RADAR_SOURCE_TTL_MS / 10u) {
        return false;
    }
    const uint16_t distance = (uint16_t)((uint16_t)payload[2] << 8 | payload[3]);
    if (payload[1] == 0 && distance != 0) {
        return false;
    }
    if (rx->valid && now_ms - rx->received_ms <= DESK_RADAR_TTL_MS) {
        const uint8_t delta = (uint8_t)(payload[4] - rx->sequence);
        if (delta == 0 || delta >= 128) {
            return false;
        }
    }
    rx->present = payload[1] == 1;
    rx->distance_raw = distance;
    rx->sequence = payload[4];
    rx->age_10ms = payload[5];
    rx->received_ms = now_ms;
    rx->valid = true;
    return true;
}

bool desk_radar_receive(desk_radar_rx_t *rx, const uint8_t *frame,
                        size_t length, uint32_t now_ms)
{
    if (!frame || length != DESK_RADAR_FRAME_SIZE || frame[0] != 0xaa ||
        frame[1] != 0x55 || frame[2] != 0 || frame[3] != 1 + DESK_RADAR_PAYLOAD_SIZE ||
        frame[11] != checksum(frame)) {
        return false;
    }
    return desk_radar_payload(rx, frame[4], &frame[5], DESK_RADAR_PAYLOAD_SIZE, now_ms);
}

desk_radar_sample_t desk_radar_read(desk_radar_rx_t *rx, uint32_t now_ms,
                                    bool base_online)
{
    const desk_radar_sample_t unknown = {0};
    if (!rx || !rx->valid) {
        return unknown;
    }
    const uint32_t elapsed = now_ms - rx->received_ms;
    if (!base_online || elapsed > DESK_RADAR_TTL_MS) {
        rx->valid = false;
        return unknown;
    }
    const uint32_t age = elapsed + 10u * rx->age_10ms;
    if (age > DESK_RADAR_TTL_MS) {
        return unknown;
    }
    return (desk_radar_sample_t){
        .known = true, .present = rx->present, .distance_raw = rx->distance_raw,
        .age_ms = age, .sequence = rx->sequence,
    };
}
