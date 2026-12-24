// CorvusAPI - CorvusSoftware
// Copyright (C) 2026 CorvusSoftware
// SPDX-License-Identifier: MIT
#include <corvusapi.h>
#include <stdio.h>
#include <string.h>

#define REQUIRE(x) do { if (!(x)) { \
    fprintf(stderr, "FAIL %d: %s\n", __LINE__, #x); return 1; \
} } while (0)

static unsigned callbacks;
static uint8_t tone[2];
static void video(void *user, const uint32_t *data, uint32_t width, uint32_t height, size_t stride) {
    (void)user; (void)height; (void)stride;
    ++callbacks;
    tone[0] = (uint8_t)data[0];
    tone[1] = width == 2 ? (uint8_t)data[1] : 0;
}

int main(void) {
    struct { corvus_peripherals_api api; uint64_t tail; } probe;
    memset(&probe, 0xA5, sizeof(probe));
    probe.api.struct_size = sizeof(probe.api);
    corvus_peripherals_api before = probe.api;
    REQUIRE(!corvus_get_peripherals_api(2, &probe.api) && !memcmp(&before, &probe.api, sizeof(before)));
    probe.api.struct_size = sizeof(probe.api) - 1;
    before = probe.api;
    REQUIRE(!corvus_get_peripherals_api(1, &probe.api) && !memcmp(&before, &probe.api, sizeof(before)));
    REQUIRE(!corvus_get_peripherals_api(1, NULL));
    probe.api.struct_size = sizeof(probe);
    const uint64_t tail = probe.tail;
    REQUIRE(corvus_get_peripherals_api(1, &probe.api) && probe.tail == tail);
    const corvus_peripherals_api *io = &probe.api;
    REQUIRE(io->struct_size == sizeof(*io) && io->api_version == 1);
    REQUIRE(io->sensors && io->set_sensor && io->rumble);

    corvus_core_api base = {.struct_size = sizeof(base)};
    corvus_subsystem_api subs = {.struct_size = sizeof(subs)};
    REQUIRE(corvus_get_api(0, &base) && corvus_get_subsystem_api(1, &subs));
    corvus_host host = {.struct_size = sizeof(host), .video_frame = video};
    void *core = base.create(&host);
    REQUIRE(core);
    REQUIRE(!io->sensors(NULL, 0) && !io->sensors(core, 0));
    REQUIRE(!io->rumble(NULL, 0) && !io->rumble(core, 0));
    REQUIRE(!io->set_sensor(NULL, 0, CORVUS_SENSOR_LIGHT, 0, 0));
    REQUIRE(!io->set_sensor(core, 0, CORVUS_SENSOR_LIGHT, 0, 0));

    const uint8_t bytes[] = {100, 50};
    const corvus_game games[2] = {
        {.struct_size = sizeof(corvus_game), .rom_data = bytes, .rom_size = 1},
        {.struct_size = sizeof(corvus_game), .rom_data = bytes + 1, .rom_size = 1}};
    REQUIRE(base.load_game(core, games));
    REQUIRE(io->sensors(core, 0) == (CORVUS_SENSOR_LIGHT | CORVUS_SENSOR_TILT));
    REQUIRE(!io->sensors(core, 1) && !io->sensors(core, UINT32_MAX));
    REQUIRE(base.run_frame(core) && tone[0] == 100 && !io->rumble(core, 0));

    /* Absent, unknown and combined sensors have no effect. */
    const uint32_t refused[] = {0, CORVUS_SENSOR_ROTATION, 1u << 31,
                                CORVUS_SENSOR_LIGHT | CORVUS_SENSOR_TILT};
    for (size_t i = 0; i < sizeof(refused) / sizeof(refused[0]); ++i)
        REQUIRE(!io->set_sensor(core, 0, refused[i], 32767, 32767));
    REQUIRE(!io->set_sensor(core, 1, CORVUS_SENSOR_LIGHT, 32767, 0));
    REQUIRE(base.run_frame(core) && tone[0] == 100);

    /* Readings apply from the next frame, without callbacks, and are clamped. */
    const unsigned old = callbacks;
    REQUIRE(io->set_sensor(core, 0, CORVUS_SENSOR_LIGHT, INT32_MAX, INT32_MIN) && callbacks == old);
    REQUIRE(base.run_frame(core) && tone[0] == 131);
    REQUIRE(io->set_sensor(core, 0, CORVUS_SENSOR_LIGHT, INT32_MIN, 0));
    REQUIRE(base.run_frame(core) && tone[0] == 100);
    REQUIRE(io->set_sensor(core, 0, CORVUS_SENSOR_TILT, INT32_MIN, 16384));
    REQUIRE(base.run_frame(core) && tone[0] == 94);
    REQUIRE(base.reset(core) && base.run_frame(core) && tone[0] == 94);

    /* The motor follows the emulated frames, not the button itself. */
    base.set_button(core, 0, CORVUS_BUTTON_B, 1);
    REQUIRE(!io->rumble(core, 0));
    REQUIRE(base.run_frame(core));
    REQUIRE(io->rumble(core, 0) == CORVUS_PERIPHERALS_FULL_SCALE);
    REQUIRE(io->rumble(core, 0) == CORVUS_PERIPHERALS_FULL_SCALE && !io->rumble(core, 1));
    base.set_button(core, 0, CORVUS_BUTTON_B, 0);
    REQUIRE(base.run_frame(core) && !io->rumble(core, 0));
    base.set_button(core, 0, CORVUS_BUTTON_B, 1);
    REQUIRE(base.run_frame(core) && io->rumble(core, 0));
    REQUIRE(base.reset(core) && !io->rumble(core, 0));
    base.set_button(core, 0, CORVUS_BUTTON_B, 1);
    REQUIRE(base.run_frame(core) && io->rumble(core, 0));

    /* Unloading stops the motor and every new content starts at rest. */
    base.unload_game(core);
    REQUIRE(!io->sensors(core, 0) && !io->rumble(core, 0));
    REQUIRE(!io->set_sensor(core, 0, CORVUS_SENSOR_TILT, 1, 1));
    REQUIRE(subs.load(core, "pair", games, 2));
    REQUIRE(!io->rumble(core, 0) && base.run_frame(core) && tone[0] == 100 && tone[1] == 50);
    REQUIRE(!io->rumble(core, 0) && !io->rumble(core, 1));
    REQUIRE(io->sensors(core, 1) == io->sensors(core, 0) && !io->sensors(core, 2));
    REQUIRE(io->set_sensor(core, 1, CORVUS_SENSOR_LIGHT, 32767, 0));
    base.set_button(core, 1, CORVUS_BUTTON_B, 1);
    REQUIRE(base.run_frame(core) && tone[0] == 100 && tone[1] == 81);
    REQUIRE(!io->rumble(core, 0) && io->rumble(core, 1) == CORVUS_PERIPHERALS_FULL_SCALE);
    base.destroy(core);
    puts("PASS optional sensors and rumble negotiation, scales, lifetime and slots");
    return 0;
}
