// SPDX-License-Identifier: MIT
// All input in this test is simulated.
#include "desk_radar.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned feed(desk_radar_tx_t *tx, const char *s, uint32_t ms)
{
    unsigned count = 0;
    while (*s) {
        count += desk_radar_feed(tx, (uint8_t)*s++, ms);
    }
    return count;
}

static void test_fragmentation_and_rate(void)
{
    desk_radar_tx_t tx = {0};
    desk_radar_rx_t rx = {0};
    uint8_t frame[DESK_RADAR_FRAME_SIZE];
    assert(!desk_radar_read(&rx, 0, true).known);
    assert(!desk_radar_encode(&tx, 0, frame));
    assert(feed(&tx, "dist", 5) == 0);
    assert(feed(&tx, "ance:436\r\n", 10) == 1);
    assert(desk_radar_encode(&tx, 10, frame));
    const uint8_t expected[] = {0xaa, 0x55, 0, 7, 8, 1, 1, 1, 0xb4, 0, 0, 0xbf};
    assert(memcmp(expected, frame, sizeof expected) == 0);
    /* Separate MCU clocks, only the relative age crosses the wire. */
    assert(desk_radar_receive(&rx, frame, sizeof frame, 40000));
    desk_radar_sample_t s = desk_radar_read(&rx, 40016, true);
    assert(s.known && s.present && s.age_ms == 16 && s.distance_raw == 436);
    assert(!desk_radar_encode(&tx, 510, frame)); /* no new data */

    assert(feed(&tx, "distance:65535\ndistance:9\nOFF\r\n", 520) == 3);
    assert(desk_radar_encode(&tx, 520, frame));
    assert(desk_radar_receive(&rx, frame, sizeof frame, 40510));
    s = desk_radar_read(&rx, 40510, true);
    assert(s.known && !s.present && s.distance_raw == 0 && s.sequence == 1);
    assert(feed(&tx, "distance: 65535\n", 925) == 1);
    assert(!desk_radar_encode(&tx, 1019, frame));
    assert(desk_radar_encode(&tx, 1020, frame));
    assert(frame[10] == 10);
    assert(desk_radar_payload(&rx, frame[4], frame + 5, 6, 41010));
    s = desk_radar_read(&rx, 42910, true);
    assert(s.known && s.present && s.age_ms == 2000 && s.distance_raw == 65535);
    assert(!desk_radar_read(&rx, 42911, true).known);
    assert(!desk_radar_receive(&rx, frame, sizeof frame, 42912));

    assert(feed(&tx, "OFF\n", 1200) == 1);
    assert(desk_radar_encode(&tx, 2200, frame));
    assert(frame[10] == 100);
    assert(desk_radar_receive(&rx, frame, sizeof frame, 43000));
    assert(!desk_radar_read(&rx, 43001, false).known);
    assert(!desk_radar_read(&rx, 43002, true).known);
    assert(feed(&tx, "OFF\n", 2400) == 1);
    assert(!desk_radar_encode(&tx, 3401, frame));
}

static void test_noise(void)
{
    desk_radar_tx_t tx = {0};
    uint8_t frame[DESK_RADAR_FRAME_SIZE];
    assert(!feed(&tx, "garbage\nOFF0\nOFF \n\nDistance:02\r\n"
                      "distance: \ndistance:-1\ndistance:1x\ndistance:\n"
                      "distance:000000\ndistance:65536\n12345678901234567890OFF\r\n", 1));
    assert(!desk_radar_feed(&tx, 0, 20));
    assert(!feed(&tx, "OFF\n", 20));
    assert(!feed(&tx, "dista", 100));
    assert(!feed(&tx, "nce:23\r\n", 351));
    assert(!desk_radar_encode(&tx, 351, frame));
    assert(feed(&tx, "distance:123\n", 400));
    assert(!feed(&tx, "distance:321.0\n", 401));
    assert(desk_radar_encode(&tx, 402, frame));
    assert(frame[8] == 123 && frame[10] == 1);
    assert(!desk_radar_feed(NULL, 0, 0));
    assert(!desk_radar_encode(NULL, 0, frame));
    assert(!desk_radar_encode(&tx, 0, NULL));
}

static void test_integrity(void)
{
    desk_radar_rx_t rx = {0};
    uint8_t frame[] = {0xaa, 0x55, 0, 7, 8, 1, 0, 0, 0, 0, 0, 9};
    assert(!desk_radar_receive(&rx, NULL, sizeof frame, 0));
    assert(!desk_radar_receive(NULL, frame, sizeof frame, 0));
    assert(!desk_radar_read(NULL, 0, true).known);
    assert(!desk_radar_payload(&rx, 8, NULL, 6, 0));
    for (size_t i = 0; i <= sizeof frame + 1; ++i) {
        if (i != sizeof frame) {
            assert(!desk_radar_receive(&rx, frame, i, 0));
        }
    }
    for (size_t i = 0; i < sizeof frame; ++i) {
        for (int bit = 0; bit < 8; ++bit) {
            frame[i] ^= (uint8_t)(1u << bit);
            assert(!desk_radar_receive(&rx, frame, sizeof frame, 0));
            frame[i] ^= (uint8_t)(1u << bit);
        }
    }
    assert(!desk_radar_payload(&rx, 6, frame + 5, 6, 0)); /* magnetic */
    assert(!desk_radar_payload(&rx, 8, frame + 5, 5, 0));
    assert(!desk_radar_payload(&rx, 8, frame + 5, 7, 0));
    const uint8_t invalid[][6] = {
        {2, 1, 0, 0, 0, 0}, {1, 2, 0, 0, 0, 0},
        {1, 0, 0, 1, 0, 0}, {1, 1, 0, 0, 0, 101}
    };
    for (size_t i = 0; i < sizeof invalid / sizeof invalid[0]; ++i) {
        assert(!desk_radar_payload(&rx, 8, invalid[i], 6, 0));
    }
    assert(!desk_radar_read(&rx, 1, true).known);
    assert(desk_radar_receive(&rx, frame, sizeof frame, 2));
}

static void test_order(void)
{
    desk_radar_rx_t rx = {0};
    uint8_t p[] = {1, 1, 0, 1, 255, 0};
    assert(desk_radar_payload(&rx, 8, p, 6, 100));
    p[4] = 0;
    assert(desk_radar_payload(&rx, 8, p, 6, 600));
    assert(!desk_radar_payload(&rx, 8, p, 6, 700));
    p[4] = 255;
    assert(!desk_radar_payload(&rx, 8, p, 6, 800));
    p[4] = 128;
    assert(!desk_radar_payload(&rx, 8, p, 6, 900));
    assert(desk_radar_read(&rx, 2600, true).age_ms == 2000);
    assert(!desk_radar_read(&rx, 2601, true).known);
    assert(desk_radar_payload(&rx, 8, p, 6, 2700)); /* new link epoch */
}

static void test_one_hour(void)
{
    desk_radar_tx_t tx = {0};
    desk_radar_rx_t rx = {0};
    unsigned sent = 0, received = 0, missing = 0;
    bool occupied = false;
    for (uint32_t t = 0; t < 3600000; t += 5) {
        const uint32_t now = UINT32_C(0xffff0000) + t; /* wrap both millisecond clocks */
        if (t % 165 == 0) {
            occupied = (t / 10000) % 2 == 0;
            assert(feed(&tx, occupied ? "distance:158\r\n" : "OFF\r\n", now) == 1);
            assert(!feed(&tx, "bad\n", now));
        }
        uint8_t frame[DESK_RADAR_FRAME_SIZE];
        if (!desk_radar_encode(&tx, now, frame)) {
            continue;
        }
        assert(t == sent * 500u);
        if (++sent % 11 == 0) {
            ++missing;
            continue;
        }
        assert(desk_radar_receive(&rx, frame, sizeof frame, now + 1));
        ++received;
        desk_radar_sample_t s = desk_radar_read(&rx, now + 2, true);
        assert(s.known && s.present == occupied && s.distance_raw == (occupied ? 158 : 0));
        assert(!desk_radar_receive(&rx, frame, sizeof frame, now + 4));
    }
    assert(sent == 7200 && missing == 654 && received == 6546);
    printf("simulated=true sent=%u received=%u intentional_loss=%u\n", sent, received, missing);
}

int main(void)
{
    test_fragmentation_and_rate();
    test_noise();
    test_integrity();
    test_order();
    test_one_hour();
    return 0;
}
