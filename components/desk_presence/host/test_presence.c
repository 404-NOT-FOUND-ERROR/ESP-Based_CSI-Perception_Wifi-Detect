// SPDX-License-Identifier: MIT
/* Deterministic, simulated head-local timestamps. */
#include "desk_presence.h"
#include <assert.h>
#include <stddef.h>
#include <stdio.h>

static desk_input_t frame(uint64_t ms, desk_state_t radar)
{
    return (desk_input_t){
        .now_ms = ms, .radar_ms = ms, .radar = radar,
        .base_online = true, .motion_clear = true
    };
}

static desk_result_t feed(desk_presence_t *p, uint64_t ms, desk_state_t radar)
{
    desk_input_t x = frame(ms, radar);
    return desk_presence_step(p, &x);
}

static void empty_for_three_seconds(desk_presence_t *p, uint64_t start)
{
    assert(!feed(p, start, DESK_EMPTY).glance);
    assert(!feed(p, start + 1500, DESK_EMPTY).glance);
    desk_result_t r = feed(p, start + 3000, DESK_EMPTY);
    assert(!r.glance && r.state == DESK_EMPTY);
}

static void test_single_return(void)
{
    desk_presence_t p = {0};
    assert(feed(&p, 0, DESK_PRESENT).state == DESK_UNKNOWN);
    desk_result_t boot = feed(&p, 1500, DESK_PRESENT);
    assert(boot.state == DESK_PRESENT && !boot.glance);
    assert(feed(&p, 2000, DESK_EMPTY).state == DESK_PRESENT);
    assert(feed(&p, 3500, DESK_EMPTY).state == DESK_PRESENT);
    assert(feed(&p, 4999, DESK_EMPTY).state == DESK_PRESENT);
    assert(feed(&p, 5000, DESK_EMPTY).state == DESK_EMPTY);
    assert(feed(&p, 5500, DESK_PRESENT).state == DESK_EMPTY);
    assert(!feed(&p, 6999, DESK_PRESENT).glance);
    desk_result_t back = feed(&p, 7000, DESK_PRESENT);
    assert(back.state == DESK_PRESENT && back.glance);
    for (unsigned i = 0; i <= 40; ++i) {
        assert(!feed(&p, 7000u + i * 1000u, DESK_PRESENT).glance);
    }
    /* A short miss during quiet sitting does not arm a second greeting. */
    assert(!feed(&p, 48000, DESK_EMPTY).glance);
    assert(!feed(&p, 49500, DESK_EMPTY).glance);
    assert(!feed(&p, 50000, DESK_PRESENT).glance);
    assert(!feed(&p, 51500, DESK_PRESENT).glance);
}

static void test_context_priority(void)
{
    for (unsigned mode = 0; mode < 4; ++mode) {
        desk_presence_t p = {0};
        empty_for_three_seconds(&p, 0);
        assert(!feed(&p, 3500, DESK_PRESENT).glance);
        desk_input_t veto = frame(mode < 2 ? 3500 : 5000, DESK_PRESENT);
        veto.now_ms = mode < 2 ? 4000 : 5000;
        veto.touch = mode % 2 == 0;
        veto.busy = !veto.touch;
        assert(!desk_presence_step(&p, &veto).glance);
        desk_result_t settled = feed(&p, 5000, DESK_PRESENT);
        assert(settled.state == DESK_PRESENT && !settled.glance);
        assert(!feed(&p, 6500, DESK_PRESENT).glance);
        empty_for_three_seconds(&p, 7000);
        assert(!feed(&p, 10500, DESK_PRESENT).glance);
        assert(feed(&p, 12000, DESK_PRESENT).glance);
    }
}

static void test_invalid_evidence(void)
{
    for (unsigned mode = 0; mode < 8; ++mode) {
        desk_presence_t p = {0};
        empty_for_three_seconds(&p, 0);
        assert(!feed(&p, 3500, DESK_PRESENT).glance);
        desk_input_t bad = frame(5000, DESK_PRESENT);
        bad.csi_activity = true;
        switch (mode) {
            case 0: bad.base_online = false; break;
            case 1: bad.motion_clear = false; break;
            case 2: bad.radar = DESK_UNKNOWN; break;
            case 3: bad.radar_ms = 5001; break;
            case 4: bad.now_ms = 3400; bad.radar_ms = 3400; break;
            case 5: bad.radar_ms = 3300; break;
            case 6: bad.radar_ms = 3500; bad.radar = DESK_EMPTY; break;
            case 7: bad.radar = (desk_state_t)99; break;
        }
        desk_result_t b = desk_presence_step(&p, &bad);
        assert(b.state == DESK_UNKNOWN && !b.glance);
        assert(feed(&p, 5500, DESK_PRESENT).state == DESK_UNKNOWN);
        desk_result_t after = feed(&p, 7000, DESK_PRESENT);
        assert(!after.glance && after.state == DESK_PRESENT);
    }
}

static void test_snapshot_age(void)
{
    desk_presence_t p = {0};
    empty_for_three_seconds(&p, 0);
    desk_input_t x = frame(3500, DESK_PRESENT);
    assert(!desk_presence_step(&p, &x).glance);
    x.now_ms = 5500;
    desk_result_t same = desk_presence_step(&p, &x);
    assert(!same.glance && same.state == DESK_EMPTY);
    x.now_ms = 5501;
    assert(desk_presence_step(&p, &x).state == DESK_UNKNOWN);
    x.radar_ms = 5400;
    assert(desk_presence_step(&p, &x).state == DESK_UNKNOWN);
    assert(feed(&p, 6900, DESK_PRESENT).state == DESK_UNKNOWN);
    assert(!feed(&p, 8400, DESK_PRESENT).glance);
    empty_for_three_seconds(&p, 9000);
    assert(!feed(&p, 12500, DESK_PRESENT).glance);
    /* No polling during a gap must not convert a single sample into a return. */
    assert(feed(&p, 14501, DESK_PRESENT).state == DESK_UNKNOWN);
    assert(!feed(&p, 16001, DESK_PRESENT).glance);
    assert(!desk_presence_step(NULL, &x).glance);
    assert(desk_presence_step(&p, NULL).state == DESK_UNKNOWN);
}

static void test_cooldown(void)
{
    for (unsigned early = 0; early <= 1; ++early) {
        desk_presence_t p = {0};
        empty_for_three_seconds(&p, 0);
        assert(!feed(&p, 3500, DESK_PRESENT).glance);
        assert(feed(&p, 5000, DESK_PRESENT).glance);
        assert(feed(&p, 5500, DESK_UNKNOWN).state == DESK_UNKNOWN);
        empty_for_three_seconds(&p, 31500);
        unsigned start = 35000 - early;
        assert(!feed(&p, start, DESK_PRESENT).glance);
        assert(feed(&p, start + 1500, DESK_PRESENT).glance == !early);
        assert(!feed(&p, start + 2000, DESK_PRESENT).glance);
    }
}

static void test_csi_is_annotation(void)
{
    desk_presence_t a = {0}, b = {0};
    for (unsigned i = 0; i < 24; ++i) {
        desk_state_t radar = i < 3 ? DESK_UNKNOWN : i < 10 ? DESK_EMPTY : DESK_PRESENT;
        desk_input_t x = frame((uint64_t)UINT32_MAX - 3000u + i * 500u, radar);
        desk_result_t first = desk_presence_step(&a, &x);
        x.csi_activity = true;
        desk_result_t second = desk_presence_step(&b, &x);
        assert(first.state == second.state && first.glance == second.glance);
        assert(!first.csi_activity && second.csi_activity == (radar != DESK_UNKNOWN));
        assert(first.glance == (i == 13));
    }
}

int main(void)
{
    test_single_return();
    test_context_priority();
    test_invalid_evidence();
    test_snapshot_age();
    test_cooldown();
    test_csi_is_annotation();
    puts("PASS desk presence: arrival, priority, invalidation, age, cooldown, CSI");
    return 0;
}
