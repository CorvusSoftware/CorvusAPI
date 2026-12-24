# Optional sensors and rumble extension, version 1

Copyright (C) 2026 CorvusSoftware. SPDX-License-Identifier: MIT.

`corvus_get_peripherals_api` negotiates `CORVUS_PERIPHERALS_API_VERSION == 1`
independently of ABI 0 and the other optional extensions. The CMake package
remains 0.1.0. Some cartridges carry their own sensors or a vibration motor: this
extension lets a host feed the former and reproduce the latter. A missing export
means a legacy module: the base interface remains usable without them.

## Negotiation and ownership

Zero-initialize `corvus_peripherals_api`, set its `struct_size`, and request
version 1. Unknown version, NULL output or capacity below the complete version 1
structure returns 0 without writing any bytes, including `struct_size`. Success
writes only the current structure, sets size/version, and leaves trailing host
bytes intact. All three function pointers are mandatory and valid for the module
lifetime. A core without sensors or without a motor implements them returning 0.
Use the same live opaque base handle. Serialize calls on its owner thread between
frames. No function emits video/audio callbacks or executes a frame.

The core never calls the platform. The host reads the device sensors, or maps
sticks, keys and sliders to them, and drives the device vibration. It also owns
user permission, calibration and screen orientation.

## Sensors

`sensors(core, player)` returns the `corvus_sensor` flags of the content in a
loaded zero-based slot, so a host only enables the hardware a game needs. Hosts
ignore flags they do not know: later revisions may add some.

`set_sensor(core, player, sensor, x, y)` replaces the reading of exactly one
sensor. The game sees it the next time it samples its cartridge.

| Flag | x | y |
| --- | --- | --- |
| `CORVUS_SENSOR_LIGHT` | 0 (darkness) to 32767 (full sun); negative is darkness | ignored |
| `CORVUS_SENSOR_ROTATION` | Speed around the screen's axis, positive clockwise as the player sees the screen; full scale is the fastest speed the sensor measures | ignored |
| `CORVUS_SENSOR_TILT` | -1 g to 1 g, positive when the right side of the console goes down | -1 g to 1 g, positive when its top edge moves away from the player |

Axes span -32768 to 32767. Values outside are clamped, never rejected. A sensor
the content lacks, an unknown flag, zero or several flags at once return 0 without
any effect.

Every successful load starts at rest: dark, still and level. Readings then persist
until replaced or unloaded, including across reset and state restoration. They
describe the host's present, so restoring a state never brings back an old one.

## Rumble

`rumble(core, player)` returns the strength of the motor after the last
`run_frame`, from 0 (stopped) to `CORVUS_PERIPHERALS_FULL_SCALE`. Read it after
each frame. A motor that only turns on and off reports those two bounds alone.
Reading has no side effect. Contents without a motor always return 0.

The value stops being updated when frames stop. The host must stop the device
vibration itself when it pauses, goes to the background or unloads the content.

## Lifetime and failures

NULL/unloaded handles and unavailable slots return 0 from all three functions.
Slots are independent: a paired session has one set of sensors and one motor per
player. Failures may update base `last_error`.

The configurable synthetic example supports light, tilt and an on/off motor driven
by button B. It is not an emulator. Its tests cover ABI bounds, clamping, refused
sensors, reset, unload and independent player slots. The minimal example
deliberately omits the extension to exercise legacy compatibility.
