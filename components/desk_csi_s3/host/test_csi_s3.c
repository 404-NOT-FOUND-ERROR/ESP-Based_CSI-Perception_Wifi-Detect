// SPDX-License-Identifier: MIT
/* Synthetic signed LLTF pairs. These are not RF measurements. */
#include "desk_csi_s3.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static const desk_csi_s3_window_t window = {
    .link = {.run = 8, .network_generation = 2, .channel = 11,
             .source = {2, 1}, .destination = {2, 2}},
    .start_ms = 1000, .motion_epoch = 3
};
static int8_t bytes[128];

static desk_csi_s3_frame_t sample(uint64_t ms)
{
    return (desk_csi_s3_frame_t){
        .meta = {
            .link = window.link, .at_ms = ms, .rssi_dbm = -51, .fft_gain = -4,
            .agc_gain = 25, .sig_mode = 1, .first_word_invalid = true,
            .motion = {.at_ms = ms, .epoch = 3, .head_locked = true, .stationary = true}
        },
        .lltf = bytes, .length = sizeof(bytes)
    };
}

static void test_power(void)
{
    desk_csi_s3_t ctx = {0};
    assert(desk_csi_s3_open(&ctx, &window));
    for (int i = 0; i < 128; ++i) bytes[i] = (int8_t)(i - 64);
    bytes[10] = -128;
    bytes[11] = -128;
    /* Each expected result uses the two signed inputs at the named pair index. */
    const uint16_t expected[8] = {32768, 3445, 1513, 481, 545, 1625, 3613, 5941};
    desk_csi_s3_frame_t f = sample(1000);
    desk_csi_s3_sample_t out;
    assert(desk_csi_s3_extract(&ctx, &f, &out) == DESK_CSI_S3_OK);
    assert(!memcmp(out.power, expected, sizeof(expected)));
    assert(out.motion_eligible && out.meta.first_word_invalid);
    assert(out.meta.rssi_dbm == -51 && out.meta.agc_gain == 25 &&
           out.meta.fft_gain == -4 && out.meta.sig_mode == 1);
    assert(out.meta.at_ms == 1000 && out.meta.link.run == 8 && out.meta.link.channel == 11);
    memset(bytes, 0, 4);
    f.meta.at_ms += 40;
    f.meta.first_word_invalid = false;
    assert(desk_csi_s3_extract(&ctx, &f, &out) == DESK_CSI_S3_OK);
    assert(!out.meta.first_word_invalid && !memcmp(out.power, expected, sizeof(expected)));
}

static void test_admission(void)
{
    desk_csi_s3_t ctx = {0};
    desk_csi_s3_sample_t out;
    desk_csi_s3_frame_t f = sample(1000);
    assert(desk_csi_s3_extract(&ctx, &f, &out) == DESK_CSI_S3_CLOSED);
    for (unsigned i = 0; i < 6; i++) {
        desk_csi_s3_window_t w = window;
        switch (i) {
            case 0: w.link.run = 0; break;
            case 1: w.link.network_generation = 0; break;
            case 2: w.link.channel = 15; break;
            case 3: memset(w.link.source, 0, 6); break;
            case 4: w.link.destination[0] = 1; break;
            case 5: memcpy(w.link.destination, w.link.source, 6); break;
        }
        assert(!desk_csi_s3_open(&ctx, &w));
    }
    assert(desk_csi_s3_open(&ctx, &window));
    assert(!desk_csi_s3_open(&ctx, &window));
    for (unsigned i = 0; i < 10; i++) {
        desk_csi_s3_frame_t bad = f;
        switch (i) {
            case 0: bad.lltf = NULL; break;
            case 1: bad.length = 127; break;
            case 2: bad.length = 129; break;
            case 3: bad.rx_state = 1; break;
            case 4: bad.cwb = 1; break;
            case 5: bad.meta.link.channel++; break;
            case 6: bad.meta.link.destination[5]++; break;
            case 7: bad.meta.link.source[5]++; break;
            case 8: bad.meta.link.run--; break;
            case 9: bad.meta.link.network_generation++; break;
        }
        const desk_csi_s3_status_t expected = i < 5 ? DESK_CSI_S3_INVALID :
                                              i < 8 ? DESK_CSI_S3_LINK : DESK_CSI_S3_GENERATION;
        assert(desk_csi_s3_extract(&ctx, &bad, &out) == expected);
    }
    assert(desk_csi_s3_extract(&ctx, &f, &out) == DESK_CSI_S3_OK);
    desk_csi_s3_close(&ctx);
    assert(desk_csi_s3_extract(&ctx, &f, &out) == DESK_CSI_S3_CLOSED);
    assert(!out.motion_eligible && !out.power[0]);
    assert(!desk_csi_s3_open(&ctx, &window));
    desk_csi_s3_window_t next = window;
    next.link.run++;
    assert(desk_csi_s3_open(&ctx, &next));
    assert(desk_csi_s3_extract(&ctx, &f, &out) == DESK_CSI_S3_GENERATION);
    f.meta.link = next.link;
    assert(desk_csi_s3_extract(&ctx, &f, &out) == DESK_CSI_S3_OK);
}

static void test_timing(void)
{
    desk_csi_s3_t ctx = {0};
    desk_csi_s3_sample_t out;
    assert(desk_csi_s3_open(&ctx, &window));
    desk_csi_s3_frame_t f = sample(999);
    assert(desk_csi_s3_extract(&ctx, &f, &out) == DESK_CSI_S3_TIME);
    unsigned count = 0;
    for (unsigned t = 0; t < 18000; ++t) {
        f = sample(1000 + t);
        desk_csi_s3_status_t status = desk_csi_s3_extract(&ctx, &f, &out);
        if (t % 40 == 0) {
            assert(status == DESK_CSI_S3_OK);
            ++count;
        } else {
            assert(status == DESK_CSI_S3_THROTTLED);
        }
    }
    assert(count == 450);
    f = sample(19000);
    assert(desk_csi_s3_extract(&ctx, &f, &out) == DESK_CSI_S3_TIME);
    f = sample(1200);
    assert(desk_csi_s3_extract(&ctx, &f, &out) == DESK_CSI_S3_TIME);
}

static void test_motion(void)
{
    desk_csi_s3_t ctx = {0};
    desk_csi_s3_sample_t out;
    assert(desk_csi_s3_open(&ctx, &window));
    for (unsigned i = 0; i < 9; ++i) {
        desk_csi_s3_frame_t f = sample(1000 + i * 40);
        switch (i) {
            case 0: f.meta.motion.at_ms -= 250; break;
            case 1: f.meta.motion.at_ms -= 251; break;
            case 2: f.meta.motion.at_ms++; break;
            case 3: f.meta.motion.epoch = 0; break;
            case 4: f.meta.motion.epoch++; break;
            case 5: f.meta.motion.head_locked = false; break;
            case 6: f.meta.motion.stationary = false; break;
            case 7: f.meta.motion.commanded_motion = true; break;
            case 8: break;
        }
        assert(desk_csi_s3_extract(&ctx, &f, &out) == DESK_CSI_S3_OK);
        assert(out.motion_eligible == (i == 0 || i == 8));
        assert(out.meta.motion.epoch == f.meta.motion.epoch);
    }
}

int main(void)
{
    test_power();
    test_admission();
    test_timing();
    test_motion();
    puts("PASS ESP32-S3 LLTF8: signed pairs, link, window, pacing, motion");
    return 0;
}
