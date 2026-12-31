# ESPHome firmware for the PETKIT Fresh Element Solo

Local, cloud-free firmware for the **PETKIT Fresh Element Solo** pet feeder, built on
[ESPHome](https://esphome.io). It reuses the feeder's own ESP32. No extra board is needed.

> **Status: 0.6.3, running on two feeders since 31 December 2026.** Un-jamming a real jam and running on real
> batteries have not been tested yet; see [Tested](#tested) before using it.

Listed on [unshittify](https://unshittify.dev/p/esphome-petkit-solo/), a log of hardware made useful again by its owners.

## Features

- Feeding by portions, stopped by the rotation sensor.
- **Motor protection:** at most one feed at a time, 1–6 portions per request
  (configurable), a stop when the rotation sensor goes silent for 10 s, a 90 s absolute
  limit, a forward/reverse interlock and motor off at boot.
- **Up to eight scheduled meals stored on the feeder**, each at any time of day. They keep running when Home Assistant
  is down. Time, portions and on/off are editable from Home Assistant or the feeder's web page and survive reboots.
- Daylight saving: a meal at a time that is skipped that night (2:30) is served an hour later on the clock (3:30), a
  time that comes twice is served once.
- Time from NTP (`pool.ntp.org` by default) and from Home Assistant.
- Result of every feed: `ok`, `no_food_detected` (the motor turned but the optical
  sensor saw no food), `motor_timeout`, `outlet_blocked`, `cancelled`, `interrupted` (the
  feeder restarted during the feed) or `refused_power`. The cause is in *Last fault*. Every
  result except `interrupted` is also sent as the Home Assistant event
  `esphome.petkit_solo_feed`.
- Separate events with a ready-made `message`: `esphome.feeder_food_dispensed`, `esphome.feeder_food_low`,
  `esphome.feeder_fault` (with `fault`: `BLOCK_DOOR`, `BLOCK_FOOD` or `GRAT_ERR`) and `esphome.feeder_jam`. The first three match
  [Triskae's configuration](https://github.com/Triskae/esphome-petkit-element-solo), so automations work with both.
- Physical button: a short press feeds the manual portion count, or cancels the feed that is running. Holding it for 1.5 s feeds while it is held (up to the portion limit).
- Automatic un-jam: when the motor current stays too high, the motor stops, turns back once and tries again (2 attempts by default, up to 5). Turns that are repeated because of this do not count as portions. Every jam sends `esphome.feeder_jam`, also when it cleared by itself: check the amount in the bowl. With un-jam switched off, a jam ends the feed at once.
- Supply and battery voltage, peak motor current and lowest supply voltage of the last feed, un-jam attempts and last restart reason.
- A feed cut short by a restart is reported as `interrupted`. It is not repeated.
- *Skip next meal* (once) and *Pause meals*; *Last feed time* and *Next meal*.
- *Food today* and *Food this month* in grams. This is an estimate: weigh 10 portions, divide by 10 and set
  *Grams per portion*.
- Reminders to replace the desiccant (30 days) and clean the feeder (14 days). 0 switches one off.
- If the outlet is covered at meal time, the meal waits up to an hour for it to clear. If it does not, the meal is
  not served and the result is `outlet_blocked`. *Bowl not emptied* turns on after an hour.
- `Outlet blocked` when something covers the outlet for 2 s with the motor stopped.
- Uses the clock chip on the board, so the schedule survives a restart without network.
- Optional [battery saving](#optional-battery-saving): without mains power the feeder sleeps between meals and still serves
  them on time.
- *Restart if the firmware hangs* (on by default): the clock chip cuts the power after 10 minutes without a sign of life
  and the feeder starts again. This backs up the ESP32's own watchdogs. A planned restart or update stops the countdown first.
- Optional, off by default: feeding beep, food low alarm with hours, child lock, blocking feeds on a power fault,
  button beep, *Mute sounds*, and an LED that also shows the Home Assistant connection.
- Home Assistant entities: *Feed now*, *Manual portions*, *Meal 1–8 time / portions /
  enabled*, *Last feed result*, *Last feed portions*, *Portions today*,
  *Food possibly empty*, Wi-Fi signal, uptime, version, restart.
- Home Assistant action `esphome.<name>_feed` with `portions`.

*Food possibly empty* is inferred from the optical sensor: it turns on when a feed had a portion without visible food. The feeder has no scale and
cannot measure grams or hopper level.

## Hardware

Main board `D4.2_1_MAIN_PCBA_V1.0`, ESP32 (ESP32-WROOM-32D or ESP32-D0WD depending on
the revision).

| GPIO | Function |
|---|---|
| 0 | Wi-Fi/pairing button (low at power-up = bootloader) |
| 2 / 13 | Hopper IR emitter / receiver: no signal on the boards tested, not used here |
| 5 | Status LED |
| 12 | Power source select: low = adapter, high = batteries. **High at reset stops the ESP32 from booting**; not driven here |
| 14 | Optical food sensor |
| 17 / 18 | Motor reverse / forward |
| 19 | Motor driver enable (nSleep) |
| 27 | Rotation sensor (one pulse per portion) |
| 33 | Sensor power enable |
| 34 | Feed button |
| 4 / 15 | I2C clock / data, PCF8563 clock chip (address 0x51) |
| 16 | Buzzer |
| 21 | High when running on batteries, or when GPIO12 is high |
| 23 | Motor driver fault line, not used |
| 32 | Motor current shunt |
| 36 / 39 | Battery / supply voltage, behind a 147/47 divider |
| 1 / 3 | UART TX / RX (used for flashing) |

GPIO 2, 12, 13 and 23 were documented by Triskae and lanrat and not checked here. lanrat also describes a V1.3 board
(`D4-2_MAIN__V1.3_PCBA`, 8 MB flash, no coin cell) on which the clock chip's watchdog restarts the feeder every hour if
nothing restarts the countdown. This firmware restarts it every minute, or stops it.

Other board revisions may differ. Check yours before flashing.

## Installation

The stock firmware is not ESPHome, so the **first flash needs a USB–UART adapter at
3.3 V**. After that, updates are over the air.

A **step-by-step guide with photos** is in [docs/flashing-guide.md](docs/flashing-guide.md).
The short version:

1. Open the feeder and disconnect it from power. Remove the batteries if present.
2. Connect the adapter: adapter TX → board `WIFI_RX0`, adapter RX → board `WIFI_TX0`,
   GND → GND and 3.3 V → `3V3`. Never use 5 V on these pins.
3. Hold the Wi-Fi button (GPIO0) while powering up to enter the bootloader.
4. Check the flash size first: `esptool --port /dev/ttyUSB0 --before no-reset flash-id`.
   Units with 4 MB and 8 MB flash exist; the image works on both.
5. **Back up the whole flash first.** It is the only way back. Use the size from step 4
   (`0x400000` for 4 MB, `0x800000` for 8 MB), read it twice and compare the SHA-256:
   `esptool --port /dev/ttyUSB0 --before no-reset --after no-reset read-flash 0x0 0x800000 petkit-solo-original.bin`
6. Flash the factory image from the release (or build it from
   [`example/petkit-solo.yaml`](example/petkit-solo.yaml) with `esphome compile`):
   `esptool --port /dev/ttyUSB0 --before no-reset --after no-reset write-flash 0x0 petkit-solo-factory.bin`.
   No `secrets.yaml` is needed: Wi-Fi is set up on first boot and Home Assistant
   provisions the API key when you adopt the device.

With only RX/TX/GND/3V3 wired, the adapter cannot reset the ESP32, and it may leave the
bootloader between esptool runs. Before each command, power-cycle with the Wi-Fi button
held, and keep it held until esptool connects.

Install over the network from your own configuration with the remote package:

```yaml
packages:
  petkit_solo: github://Oinq/esphome-petkit-solo/petkit-solo.yaml@v0.6.3
```

## Configuration

Override any of these in `substitutions:`:

| Substitution | Default | Meaning |
|---|---|---|
| `name`, `friendly_name` | `petkit-solo`, `PETKIT Solo` | Device names |
| `timezone` | `UTC` | Time zone used only until Home Assistant connects; afterwards the HA time zone applies. Without Home Assistant, choose *Time zone* on the [web page](#without-home-assistant-the-web-page) |
| `ntp_server_1..3` | `0..2.pool.ntp.org` | NTP servers; use a local one for an offline setup |
| `meal1_time` … `meal8_time` | 07:00, 12:00, 17:00, 21:00, 09:30, 14:30, 19:00, 23:00 | Initial meal times |
| `default_meal_portions` | `2` | Initial portions per meal |
| `default_manual_portions` | `1` | Initial portions for the button / *Feed now* |
| `max_portions` | `6` | Absolute limit per request |
| `pulse_timeout_ms` | `10000` | Stop if no rotation pulse for this long (one portion takes ~4.4 s empty, ~5.9 s with food) |
| `hard_timeout_ms` | `90000` | Absolute limit for one feed, un-jam attempts included |
| `overcurrent_mv` | `799` | Motor current (scaled shunt mV) that counts as a jam |
| `max_unjam_attempts` | `2` | Initial value of *Maximum un-jam attempts* (0 to 5) |
| `half_turn_ms` | `2500` | When a feed starts with the outlet open, a pulse sooner than this only closes it |
| `grams_per_portion` | `10` | Initial value of *Grams per portion* |
| `hang_restart_minutes` | `10` | Restart after this long without a sign of life (2 to 255) |
| `outlet_wait` | `60min` | How long a meal waits for a covered outlet, counted from its own time |
| `battery_checkin_s`, `battery_retry_s` | `3600`, `10800` | Seconds between connections on batteries, and after one without Wi-Fi |
| `battery_debounce_s` | `60` | Seconds without mains power before saving starts |
| `battery_test` | `false` | `true` behaves as if the power were gone, to try the saving with mains power |

Meals are **disabled** on a new device: enable them in Home Assistant or on the web page after setting
the times and portions. Initial values only apply on first boot. After that the values set in Home Assistant
are kept.

Without network time (no Internet, no Home Assistant) the schedule does not run until
the clock is set. Manual feeding still works.

## Optional: Bluetooth proxy

The feeder can also act as an [ESPHome Bluetooth proxy](https://esphome.io/components/bluetooth_proxy/)
for Home Assistant, for example to reach a PETKIT water fountain over BLE. Add the package
after the main one:

```yaml
packages:
  petkit_solo: github://Oinq/esphome-petkit-solo/petkit-solo.yaml@v0.6.3
  bluetooth_proxy: github://Oinq/esphome-petkit-solo/packages/bluetooth-proxy.yaml@v0.6.3
```

- Active proxy with 3 connection slots; passive scanning (interval 320 ms, window 30 ms).
- **BLE scanning is paused while the motor runs**, through the `before_feed` / `after_feed`
  hooks of the main package, so the rotation sensor is not delayed by the radio.
- *Bluetooth proxy* switch in the device configuration: off turns Bluetooth off completely
  (no scanning, no proxy connections, no Improv BLE); remembered across reboots, on by default.
  Useful for troubleshooting or to make Home Assistant use another proxy.
- Adds *Free heap* and *Largest free heap block* diagnostics. Measured on a Solo with
  ESPHome 2026.10.2: about 114 KB free, 90 KB largest block; image 76.5 % of the app partition.

## Optional: battery saving

Included in the release images. In your own configuration it is the package `packages/battery.yaml`:

```yaml
packages:
  petkit_solo: github://Oinq/esphome-petkit-solo/petkit-solo.yaml@v0.6.3
  battery: github://Oinq/esphome-petkit-solo/packages/battery.yaml@v0.6.3
```

| | Mains power | Batteries |
|---|---|---|
| Meals on time | yes | yes |
| Between meals | awake | asleep (light sleep, at most 9 minutes at a time) |
| Wi-Fi and Home Assistant | always | once an hour and at every meal, for about 20 seconds |
| Bluetooth proxy | on | off |
| Web page and updates | always | for 5 minutes after pressing a button |
| LED and sounds | your settings | off |

- Saving starts after a minute without mains power and ends about 2 seconds after it returns.
- *Power mode* is `mains`, `battery` or `battery_saving`. *Next wake* says when the feeder will connect again. If that
  time passes and nothing changes, the batteries may be empty or Wi-Fi is missing: a good trigger for an alert.
- Without Wi-Fi it gives up after 25 seconds and tries again after 3 hours, and at every meal.
- It stays awake when the time is not known or the clock chip does not answer. Meals come before the batteries. It also
  stays awake while a meal waits for a covered outlet, up to an hour, which costs energy.
- While asleep, *Restart if the firmware hangs* waits 20 minutes instead of 10.
- The *Battery saving* switch turns this off.
- A press on a button wakes the feeder. A short press on the feed button also feeds, as always; use the Wi-Fi button to
  open the web page or to update.

How long a set of batteries lasts has not been measured, and the feeder has not run on real batteries with this firmware
yet. See [Tested](#tested).

## Without Home Assistant: the web page

The feeder has its own web page, to feed, change meals and see the status. It works without Home Assistant and is
included in the release images. In your own configuration it is the package `packages/web-page.yaml`:

```yaml
packages:
  petkit_solo: github://Oinq/esphome-petkit-solo/petkit-solo.yaml@v0.6.3
  web_page: github://Oinq/esphome-petkit-solo/packages/web-page.yaml@v0.6.3
```

First use:

1. Connect the feeder to your Wi-Fi (see [Install](docs/flashing-guide.md)), then unplug it and plug it in again.
2. Within 10 minutes, open `http://<feeder address>/` on your own network. Your router lists the address. Log in with
   user name `admin` and password `petkit-solo`.
3. Under *Setup*, choose your own *Web page password* (8 characters or more). The initial password stops working and the
   page asks you to log in again.
4. Choose your *Time zone* and check *Local time*. **Without this, meals run in UTC.** With Home Assistant, leave it on
   *From Home Assistant*.
5. Set the meals.

If you do not choose a password in those 10 minutes, the page locks until the feeder is unplugged and plugged in again.
Meals keep running either way.

**Forgot the password?** Hold the feeder's button while you plug it in, until it beeps (about 5 seconds). The initial
password then works again for 10 minutes.

Know the limits:

- There are no phone alerts without Home Assistant. Problems show only on the page.
- The page uses plain HTTP. Do not open it to the Internet.
- The password protects the page only. Firmware updates over the network have no password unless you add one under
  `ota:` in your own configuration.

## Safety

This firmware drives a motor that feeds an animal. A fault can leave an animal without
food or dispense too much.

- The feeder sees its outlet, not the bowl. It cannot tell that a cat has eaten.
- *Pause meals* stays on until you switch it off, also after a restart.
- Test with supervision and calibrate grams per portion with your food.
- Watch the *Last feed result* and the `esphome.petkit_solo_feed` events.
- Keep an independent way to notice missed meals. [example/home-assistant-alerts.yaml](example/home-assistant-alerts.yaml)
  has Home Assistant automations for this: among others, one checks that every meal was confirmed and one warns when the
  motor jammed.
- If the feeder restarts when the motor starts (*Last feed result* `interrupted`, *Last
  restart reason* `power-on event`), try another power supply first. See
  [Troubleshooting](docs/flashing-guide.md#troubleshooting).
- The timeouts stop the motor when the rotation sensor fails. They cannot detect a
  jam that still produces pulses, or a broken food chute.

Use at your own risk. See the [licence](LICENSE).

## Tested

| Item | Status |
|---|---|
| Configuration valid on ESPHome 2026.10.2 | ✅ |
| Compiles on ESPHome 2026.10.2 (arduino, OTA image ~1.3 MB, 71 % of the app partition) | ✅ |
| Runs on two Solo units (board D4.2): one updated over the air from an older ESPHome, one flashed over UART from the stock firmware (ESP32-D0WD, 8 MB flash) | ✅ |
| Wi-Fi onboarding, Home Assistant adoption, feed now and scheduled meals | ✅ |
| Feed stopped by the rotation sensor; empty hopper reported as `no_food_detected` | ✅ |
| Feeding with food: ~5.9 s per portion, food detected on every meal | ✅ |
| Time zone taken from Home Assistant (meals at local time, Europe/Brussels) | ✅ |
| Optional Bluetooth proxy on both units: meals unaffected (same 11.7 s for 2 portions with and without), ~110 KB free heap; used by Home Assistant to reach a PETKIT EVERSWEET SOLO 2 fountain | ✅ |
| Grams per portion | pending |
| 0.3.0 compiles on ESPHome 2026.12.3 and runs on both units, updated over the air with settings, Wi-Fi and API key kept (77 % of the app partition with the Bluetooth proxy) | ✅ |
| 0.3.0: single portions and scheduled 3-portion meals with food; motor current 109–223 mV, far below the 799 mV jam threshold | ✅ |
| 0.3.0: *Cancel feed* finishes the current portion and stops; a restart during a feed is reported as `interrupted`; *Outlet blocked* turns on with food piled up and clears by itself | ✅ |
| 0.3.0: motor logic against simulated faults (`python3 test/run_motor_test.py`) | ✅ |
| 0.3.1: installed over the air on both units; a scheduled 1-portion meal with food on one of them. The six fixes are covered by the simulator or by review, not by real faults | ✅ |
| 0.4.0: installed over the air on both units; scheduled 1-portion meals with food on both; a skipped meal, paused meals and the counters on one | ✅ |
| 0.4.0: web page on one unit: login with the initial password after plugging in, own password, login again; locked after an update; password reset with the button; ~82–90 KB free heap with the Bluetooth proxy | ✅ |
| 0.4.0: time zone list compared with the tz database for 54 places over 3 years, clock changes included | ✅ |
| 0.4.1: installed over the air on both units; a scheduled 1-portion meal with food; a meal skipped during a manual feed leaves that feed at exactly its own portions | ✅ |
| 0.5.0: installed over the air on one unit, settings of meals 1 to 4 and counters kept (81 % of the app partition and ~87 KB free heap with the Bluetooth proxy and the web page); a scheduled 1-portion meal with food from meal 5; the `esphome.feeder_food_dispensed` event | ✅ |
| 0.5.0: the clock chip's countdown cuts the power on a Revision B board: armed for 3 minutes in a test build, the feeder restarted when it ended (`power-on event`) and came back by itself | ✅ |
| 0.5.0: *Restart if the firmware hangs* on, 10 minutes: no restart in 25 minutes of normal running | ✅ |
| 0.5.0: partial food warning, un-jam limit and covered portions | simulated only |
| 0.5.0: a real firmware hang, food low and fault events, *Mute sounds*, *Button beep*, LED option, several of the new meals on the same day | pending |
| 0.6.0: battery saving on one unit with mains power and a **simulated** power cut: asleep after the configured delay, radio off; a scheduled 1-portion meal with food after waking from sleep, on time; 25 minutes of sleep in three stretches with the hang protection armed; Home Assistant connected again about 5 seconds after waking and kept the last values meanwhile; Bluetooth proxy back when the power returned (82.5 % of the app partition, ~84 KB free heap) | ✅ |
| 0.6.0: installed over the air on both units (0.5.0 before it on one, 0.4.1 on the other), settings of meals 1 to 4 kept; a scheduled 1-portion meal with food from meal 5 on the second unit | ✅ |
| 0.6.0: Bluetooth proxy keeps scanning after a real feed; the 0.4.1 behaviour (scan stops for good) reproduced in a test build and gone with the fix, over 38 connections in 8 minutes | ✅ |
| 0.6.0: days of saving with an inaccurate clock, no Wi-Fi, no Home Assistant, clock changes, buttons, a failing clock chip and power returning at any moment | simulated only |
| 0.6.1: installed over the air on both units, settings kept; a scheduled 1-portion meal with food on each, one of them at 45 seconds past the minute, on time | ✅ |
| 0.6.2: installed over the air on both units, settings kept; a scheduled 1-portion meal with food on each | ✅ |
| 0.6.2: low food warning when the outlet is covered in the last portion | simulated only |
| 0.6.3: installed over the air on both units, settings kept; a scheduled 1-portion meal with food on each, at the same moment and on time | ✅ |
| 0.6.3: ESPHome's own time zone code compared with Linux around every minute of three years, in seven time zones: no difference | ✅ |
| 0.6.3: un-jam with one or more jams at any point of a feed, the jam event, meals on the days the clock changes in eight time zones, the food warning kept after a restart | simulated only |
| 0.6.1: fallback time zone, several meals waiting for the same covered outlet, a meal with seconds while saving power | simulated only; the time zone also checked in the generated code |
| 0.6.0: **real batteries**: switching over without a restart, how long they last, the low battery level, a restart by the clock chip on batteries, waking with a button | pending |
| 0.4.1: pausing or skipping while a meal waits; a feeder running for days without Home Assistant; waiting for a covered outlet, *Bowl not emptied* and the reminders coming due; a real clock change (simulated) | pending |
| 0.3.0: button gestures, clock chip without network, beeps, food low alarm, battery operation | pending |
| Automatic un-jam in a real jam | pending (simulated only) |
| Motor protection in a real jam (per-pulse timeout) | pending |

## Credits

Built on community reverse engineering:

- [rickypr](https://www.reddit.com/r/Esphome/comments/108nqwc/) and
  [pinkpandahug](https://www.reddit.com/r/Esphome/comments/v19c7p/): original ESPHome
  configurations for the Solo.
- [Alexiy2/PetKit-Fresh-Element-Solo](https://github.com/Alexiy2/PetKit-Fresh-Element-Solo):
  GPIO map.
- [foxey](https://gist.github.com/foxey/d9aa8b711ad1a76d3b5271c54302ca09): motor
  protection timeout pattern.
- Triskae ([esphome-petkit-element-solo](https://github.com/Triskae/esphome-petkit-element-solo)): documentation of the stock pinout, motor current thresholds, un-jam behaviour and supply limits. No code was copied.
- lanrat: finding that the clock chip acts as a 60 min hardware watchdog.
- The [Home Assistant community thread](https://community.home-assistant.io/t/338971).

## Licence

[MIT](LICENSE).
