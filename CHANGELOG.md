# Changelog

## 0.6.3 — 2026-12-31

- Un-jam: the portions are right again after a jam. When the motor jammed twice in a row, or just after a portion, it
  turned back further than the turn that jammed, and the repeated turns counted as new portions. A feed could end as
  `ok` with one or more portions too few.
- New event `esphome.feeder_jam` at every jam, also when it cleared by itself, with a ready-made message: check the amount
  in the bowl. `esphome.petkit_solo_feed` has `unjam_attempts`.
- Daylight saving, spring: a meal at a time that is skipped that night is served, at the moment it would have been
  without the change (2:30 becomes 3:30). Before, it was not served at all.
- Daylight saving, autumn: a restart between the two 2:30s no longer serves that meal twice. *Next meal* is right on both
  days.
- *Food possibly empty* stays on after a restart. Before, a restart cleared it.
- *Cancel feed* also works in the moment before the motor starts.

## 0.6.2 — 2026-12-31

- *Food possibly empty* also turns on when a portion showed no food and the outlet was covered in the last portion of
  the same feed. Before, that feed was not checked at all and could even switch the warning off.

## 0.6.1 — 2026-12-31

- `timezone` now works without Home Assistant. Before, the feeder used the time zone of the computer that built the
  firmware until Home Assistant sent its own or a *Time zone* was chosen on the web page, so meals could run at the
  wrong hour.
- *Next meal* includes the seconds of the meal time. Before, a meal at 7:00:45 counted as 7:00:00, and on batteries the
  feeder could fall asleep just before it and serve it late.
- With a covered outlet, every meal waits at most an hour from its own time. Before, a meal that was queued behind
  another waiting meal got a new hour.

## 0.6.0 — 2026-12-31

- Two power modes, chosen by the feeder itself (`packages/battery.yaml`, included in the release images). With mains
  power nothing changes. On batteries it sleeps between meals, wakes a minute before each one and connects to Home
  Assistant once an hour and at every meal. Bluetooth, the LED and the sounds are off meanwhile. When the power returns
  everything comes back within seconds.
- *Power mode*, *Next wake* and the switch *Battery saving* (on by default).
- Home Assistant keeps the last values while the feeder sleeps, instead of showing it as unavailable.
- Bluetooth proxy: scanning continues after a feed. Before, it stopped for good at the next connection, or 5 minutes
  after the feed, until the feeder restarted. Meals were not affected.
- The *Bluetooth proxy* switch, switched on while saving, takes effect when the power returns.

## 0.5.0 — not released on its own, included in 0.6.0

- Eight meals instead of four, each at any time. Meals 5 to 8 are off until you switch them on; meals 1 to 4 keep
  their settings.
- *Food possibly empty* also turns on when only some portions of a feed showed food, not just when none did. Portions
  served while the outlet was covered are not counted.
- *Maximum un-jam attempts* (0 to 5) can be set from Home Assistant.
- Extra Home Assistant events with a ready-made message: `esphome.feeder_food_dispensed`, `esphome.feeder_food_low` and
  `esphome.feeder_fault`. Same names as in Triskae's configuration.
- *Mute sounds*, *Button beep* and *LED shows Home Assistant connection*, all off by default.
- *Last feed food sensor pulses*, for diagnosis.
- *Restart if the firmware hangs* (on by default): the clock chip cuts the power if the firmware gives no sign of life
  for 10 minutes. The stock firmware does the same after 60. Switched off, the countdown is stopped, also after a clock
  update; ESPHome versions up to at least 2026.10.2 could start it again at the first update after flashing.
- Pull-ups on the rotation and food sensor inputs, as in the stock firmware.

## 0.4.1 — 2026-12-29

- A skipped, paused or blocked meal no longer resets the counter of a manual feed that is running. Before, that feed
  could dispense extra portions.
- Pausing or skipping while a meal waits for the outlet now stops that meal.

## 0.4.0 — 2026-12-29

- *Skip next meal* (once) and *Pause meals*. Both are reported as `skipped` and `paused`.
- *Last feed time* and *Next meal*.
- *Food today* and *Food this month* in grams, estimated from *Grams per portion*. The counters
  now survive a restart.
- Reminders for the desiccant and for cleaning, with days left and a reset button.
- A meal waits up to an hour while the outlet is covered (`waiting_outlet`), then gives up with
  `outlet_blocked`. Can be switched off. *Bowl not emptied* turns on after an hour.
- A meal between 2:00 and 3:00 is no longer served twice on the night the clocks go back.
- Web page on the feeder, for use without Home Assistant (`packages/web-page.yaml`, included in the release
  images). The initial password must be replaced and only works for 10 minutes after plugging in.
- *Time zone* and *Local time* on that page.

## 0.3.1 — 2026-12-29

- A meal that falls during a manual feed is now served right after it. Before, it was lost.
- With *Automatic un-jam* off, a jam still stops the motor at once. Before, only the timeouts did.
- Cancelling during the last portion is reported as `cancelled`, not `ok`.
- The time zone received from Home Assistant is saved, so a restart without it keeps local time.
- *Low battery* reacts within about a minute instead of up to 30.

## 0.3.0 — 2026-12-29

- Supply and battery voltage, *Power fault* and *Low battery*. They only warn, unless
  *Block feeding on power fault* is switched on.
- Motor current, automatic un-jam (on by default) and *Last fault*.
- *Outlet blocked*, *Last restart reason*, *Last feed portions with food*.
- A feed cut short by a restart is reported as `interrupted`.
- *Cancel feed*, button cancel and hold-to-feed, child lock, feeding beep, food low alarm.
- Clock chip support; its 60 min hardware watchdog from the stock firmware is switched off.
- Wi-Fi and API no longer restart the feeder after 15 min without a connection.
- The motor now brakes at the end of a feed instead of coasting.
- The motor logic has a simulator test: `test/run_motor_test.py`.
- Example Home Assistant alerts for missed meals and a covered outlet.
- **Changed:** a short press of the button now cancels a running feed.
- **Changed:** `hard_timeout: 60s` is now `hard_timeout_ms: "90000"`.

## 0.2.0 — 2026-11-09

- **Time zone from Home Assistant.** The `homeassistant` time source no longer sets a time zone,
  so Home Assistant (2026.3 or newer) sends its own on every sync, including daylight saving.
  0.1.0 images had `Europe/London` fixed, so meals ran one hour late elsewhere. The `timezone`
  substitution (default `UTC`) now only applies until Home Assistant connects.
- **Rotation pulse timeout raised from 6 s to 10 s.** With food a portion takes ~5.9 s.
- **Optional Bluetooth proxy** (`packages/bluetooth-proxy.yaml`): active proxy, BLE scanning
  paused while the motor runs, *Bluetooth proxy* on/off switch, free-heap diagnostics.
- `before_feed` / `after_feed` script hooks for optional packages (no-op by default).

## 0.1.0 — 2026-11-08

- First release: portion feeding with motor protection, four meals stored on the feeder,
  Wi-Fi onboarding (access point, Improv serial and BLE), Home Assistant adoption.
