"""Runs the real motor control and schedule lambdas from petkit-solo.yaml against simulations.

Usage: python3 test/run_motor_test.py   (needs PyYAML and g++)
"""
import pathlib, re, subprocess, tempfile, yaml

root = pathlib.Path(__file__).resolve().parent.parent

class L(yaml.SafeLoader): pass
L.add_multi_constructor("!", lambda l, s, n: l.construct_scalar(n) if isinstance(n, yaml.ScalarNode) else None)
cfg = yaml.load((root / "petkit-solo.yaml").read_text(), L)
lam = next(i for i in cfg["interval"] if i["interval"] == "10ms")["then"][0]["lambda"]

def script(name):
    return next(s for s in cfg["script"] if s["id"] == name)["then"][0]["lambda"]


# A meal waits for a running feed before anything else, and again before it decides. Only then may
# it touch the counters. Pausing or skipping during the wait must count.
queue = next(s for s in cfg["script"] if s["id"] == "scheduled_feed")
steps = queue["then"]
assert queue["mode"] == "queued" and [next(iter(x)) for x in steps] == ["script.wait", "if", "script.wait", "if"]
wait, decide = steps[1]["if"], steps[3]["if"]
assert "portions_done" not in str(wait) and "target_portions" not in str(wait)
waiting = next(x["wait_until"] for x in wait["then"] if "wait_until" in x)
until = waiting["condition"]["lambda"]
for text in (until, decide["condition"]["lambda"]):
    assert "pause_meals" in text and "skip_next_meal" in text
assert [next(iter(x)) for x in decide["else"]] == ["script.execute", "script.wait"]
# Battery readings: no long window, and none taken while the motor runs.
battery = next(s for s in cfg["sensor"] if s.get("id") == "battery_voltage")
assert [next(iter(f)) for f in battery["filters"]] == ["multiply", "lambda"], battery["filters"]
assert "motor_state" in battery["filters"][1]["lambda"]
print("PASS meal queue and battery filter")
# Eight meals, each wired to its own switch, time and portions, and off on a new device.
meals = [t for t in cfg["datetime"] if t["type"] == "time"]
assert [t["id"] for t in meals] == [f"meal{n}_time_entity" for n in range(1, 9)]
for n, t in enumerate(meals, 1):
    step = t["on_time"][0]["if"]
    assert step["condition"]["and"][0] == {"switch.is_on": f"meal{n}_enabled"}
    assert step["then"][0]["script.execute"] == {"id": "scheduled_feed", "portions": f"return (int) id(meal{n}_portions).state;",
                                                 "due_ms": "return millis();"}
    assert t["name"] == f"Meal {n} time" and t["initial_value"] == "${meal%d_time}" % n
    assert next(s for s in cfg["switch"] if s.get("id") == f"meal{n}_enabled")["restore_mode"] == "RESTORE_DEFAULT_OFF"
assert queue["max_runs"] >= len(meals)
# Time zone at start: ESPHome uses the zone of the last source, and one without `timezone` gets the zone of the
# computer that builds it. Only Home Assistant's may be without, or its own zone would never be applied.
clocks = cfg["time"]
assert [c["platform"] for c in clocks if "timezone" not in c] == ["homeassistant"]
assert {c["timezone"] for c in clocks if "timezone" in c} == {"${timezone}"} and "timezone" in clocks[-1]
print("PASS time zone at start")
# The clock chip's watchdog is set at boot, after every clock write and every minute, and stopped before a restart.
code = next(s for s in cfg["script"] if s["id"] == "save_time_to_rtc")["then"][1]["lambda"]
assert 0 < code.index("write_time()") < code.index("rtc_watchdog")
dog = script("rtc_watchdog")
on, off = dog.split("} else {")
assert [x.split(")")[0] for x in on.split("write_byte(")[1:]] == ["0x0E, 0x03", "0x0F, ${hang_restart_minutes}", "0x01, 0x11", "0x0E, 0x83"]
assert "0x01, 0x00" in off and "0x83" not in off
assert 2 <= int(cfg["substitutions"]["hang_restart_minutes"]) <= 255
minute = next(i for i in cfg["interval"] if i["interval"] == "60s")["then"]
assert {"script.execute": "rtc_watchdog"} in minute
assert "0x0E, 0x03" in cfg["esphome"]["on_shutdown"][0]["lambda"]
assert "rtc_watchdog" in cfg["esphome"]["on_boot"][1]["then"][0]["lambda"]
# Every beep obeys Mute sounds.
raw = (root / "petkit-solo.yaml").read_text()
assert raw.count("rtttl.play") == 3 and raw.count("switch.is_off: mute_sounds") == 2 and raw.count("id(mute_sounds).state") == 1
# Bluetooth scanning must be continuous again after a feed; ESPHome's default is a single scan.
proxy = yaml.load((root / "packages/bluetooth-proxy.yaml").read_text(), L)
resume = next(x for x in proxy["script"] if "esp32_ble_tracker.start_scan" in str(x))["then"][0]["if"]
assert resume["then"] == [{"esp32_ble_tracker.start_scan": {"continuous": True}}]
assert "set_scan_continuous(true)" in resume["else"][0]["lambda"]
print("PASS eight meals, clock chip watchdog and mute")
lam = re.sub(r"\$\{(\w+)\}", lambda m: str(cfg["substitutions"][m[1]]), lam)
glob = "\n".join(f'{g["type"]} {g["id"]}{{{g.get("initial_value","")}}};' for g in cfg["globals"])
src = (root / "test/motor_test.cpp").read_text().replace("//GLOBALS", glob).replace("//LAMBDA", lam)
low = re.search(r"bool low = .*;", next(s for s in cfg["script"] if s["id"] == "feed_script").__str__().replace("\\n", "\n"))[0]
src = src.replace("//LOW", low)


def run(source):
    with tempfile.TemporaryDirectory() as d:
        f = pathlib.Path(d) / "t.cpp"
        f.write_text(source)
        subprocess.run(["g++", "-std=c++20", "-Wall", "-Wno-unused-variable", "-o", d + "/t", str(f)], check=True)
        return subprocess.run([d + "/t"]).returncode


sched = (root / "test/schedule_test.cpp").read_text()
# All meals use the same once-per-local-minute guard.
guards = {t["on_time"][0]["if"]["condition"]["and"][1]["lambda"] for t in cfg["datetime"] if t["type"] == "time" and "on_time" in t}
assert len(guards) == 1, guards
sched = sched.replace("//DUE", guards.pop())
sched = sched.replace("//PUBLISH", script("publish_stats")).replace("//ROLL", script("roll_stats"))
# The power saving package, with the real meal calculation.
pack = yaml.load((root / "packages/battery.yaml").read_text(), L)
tick = next(i for i in pack["interval"] if i["interval"] == "1s")["then"][0]["lambda"]
assert pack["substitutions"]["battery_test"] == "false"
tick = re.sub(r"\$\{(\w+)\}", lambda m: str(pack["substitutions"][m[1]]), tick)
due = next(iter({t["on_time"][0]["if"]["condition"]["and"][1]["lambda"] for t in cfg["datetime"]}))
power = (root / "test/battery_test.cpp").read_text()
power = power.replace("//PUBLISH", script("publish_stats")).replace("//DUE", due).replace("//BATTERY", tick)
# Pins that wake the ESP32 must not use interrupts: a level interrupt would never stop firing.
for pin in ("manual_feed_button", "wifi_button", "on_battery"):
    assert next(b for b in cfg["binary_sensor"] if b["id"] == pin)["use_interrupt"] is False
outlet = (root / "test/queue_test.cpp").read_text()
outlet = outlet.replace("//WAIT", wait["condition"]["lambda"]).replace("//UNTIL", until)
outlet = outlet.replace("//TIMEOUT", waiting["timeout"].replace("${outlet_wait}", cfg["substitutions"]["outlet_wait"]))
outlet = outlet.replace("//DECIDE", decide["condition"]["lambda"])
raise SystemExit(run(src) | run(sched) | run(power) | run(outlet))
