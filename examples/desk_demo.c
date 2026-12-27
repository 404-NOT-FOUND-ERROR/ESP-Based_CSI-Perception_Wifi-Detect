// SPDX-License-Identifier: MIT
// End-to-end simulation. A radar line, the base wire protocol, then the head policy.
// Short encounters use a slower input cadence than the LD2402 to make each step visible.
#include "desk_presence.h"
#include "desk_radar.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum scenario { RETURN, PASS, MEDITATE, ROTATE, OUTAGE, TOUCH, RADIO, COUNT };
static const char *const names[] = {
    "return", "pass", "meditate", "rotate", "outage", "touch", "radio"
};

static int simulate(enum scenario scene, bool json)
{
    desk_presence_t policy = {0};
    desk_radar_tx_t tx = {0};
    desk_radar_rx_t rx = {0};
    unsigned glances = 0;
    if (json) printf("{\"id\":\"%s\",\"ticks\":[", names[scene]);
    for (uint32_t t = 0; t <= 10000; t += DESK_RADAR_PERIOD_MS) {
        const bool person = t >= 3500 && scene != RADIO && (scene != PASS || t < 4500);
        const bool online = !(scene == OUTAGE && t >= 4000 && t < 6500);
        const bool moving = scene == ROTATE && t >= 4000 && t < 5000;
        const bool busy = scene == MEDITATE && t >= 3000 && t < 6500;
        const bool touch = scene == TOUCH && t == 5000;
        // Synthetic link change. No detector or radio is running in this demo.
        const bool csi = scene == RADIO && t >= 3500 && t < 5500;
        const char *line = person ? "distance:85\r\n" : "OFF\r\n";
        const uint32_t base_ms = 63000u + t; // different clock origins
        const uint64_t head_ms = 100000u + t;
        uint8_t bytes[DESK_RADAR_FRAME_SIZE];
        for (const char *p = line; *p; p++)
            desk_radar_feed(&tx, (uint8_t)*p, base_ms);
        if (!desk_radar_encode(&tx, base_ms, bytes)) return 2;
        if (online && !desk_radar_receive(&rx, bytes, sizeof bytes, (uint32_t)head_ms))
            return 3;
        const desk_radar_sample_t sample = desk_radar_read(&rx, (uint32_t)head_ms, online);
        const bool known = sample.known && sample.age_ms <= head_ms;
        const desk_input_t input = {
            .now_ms = head_ms,
            .radar_ms = known ? head_ms - sample.age_ms : 0,
            .radar = known ? (sample.present ? DESK_PRESENT : DESK_EMPTY) : DESK_UNKNOWN,
            .base_online = online, .motion_clear = !moving,
            .busy = busy, .touch = touch, .csi_activity = csi
        };
        const desk_result_t out = desk_presence_step(&policy, &input);
        if (out.glance) ++glances;
        if (out.glance != (scene == RETURN && t == 5000)) return 4;
        if ((moving || !online) && out.state != DESK_UNKNOWN) return 5;
        if (json) {
            printf("%s[%u,%d,%d,%d,%d,%d,%d,%d,%d]",
                   t ? "," : "", (unsigned)t, (int)input.radar, (int)out.state,
                   out.glance, busy, moving, online, touch, out.csi_activity);
        } else if (scene == RETURN && (t == 0 || t == 3000 || t == 3500 || out.glance)) {
            printf("  %5u ms    %-8s    %-8s    %s\n", (unsigned)t,
                   person ? "present" : "empty",
                   out.state == DESK_UNKNOWN ? "unknown" : out.state == DESK_EMPTY ? "empty" : "present",
                   out.glance ? "glance" : "quiet");
        }
    }
    if (json) printf("]}");
    else printf("%-10s  %u glance(s)\n", names[scene], glances);
    return glances == (unsigned)(scene == RETURN) ? 0 : 6;
}

int main(int argc, char **argv)
{
    const bool json = argc == 2 && strcmp(argv[1], "--json") == 0;
    if (argc != 1 && !json) return 1;
    if (json) printf("{\"schema\":\"deskbot.desk-replay.v1\",\"simulated\":true,"
                     "\"fields\":[\"ms\",\"radar\",\"state\",\"glance\",\"busy\","
                     "\"moving\",\"online\",\"touch\",\"csi_activity\"],\"scenes\":[");
    else puts("SIMULATED   radar       state       suggestion");
    for (int i = 0; i < COUNT; ++i) {
        if (i && json) putchar(',');
        int result = simulate((enum scenario)i, json);
        if (result) return result;
    }
    if (json) puts("]}");
    return 0;
}
