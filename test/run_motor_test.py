"""Runs the real motor control and schedule lambdas from petkit-solo.yaml against simulations.

Usage: python3 test/run_motor_test.py   (needs PyYAML and g++)
"""
import pathlib, re, subprocess, tempfile, yaml

root = pathlib.Path(__file__).resolve().parent.parent

class L(yaml.SafeLoader): pass
L.add_multi_constructor("!", lambda l, s, n: l.construct_scalar(n) if isinstance(n, yaml.ScalarNode) else None)
cfg = yaml.load((root / "petkit-solo.yaml").read_text(), L)
lam = next(i for i in cfg["interval"] if i["interval"] == "10ms")["then"][0]["lambda"]

# A meal waits for a running feed before anything else, and again before it decides. Only then may
# it touch the counters. Pausing or skipping during the wait must count.
queue = next(s for s in cfg["script"] if s["id"] == "scheduled_feed")
steps = queue["then"]
assert queue["mode"] == "queued" and [next(iter(x)) for x in steps] == ["script.wait", "if", "script.wait", "if"]
wait, decide = steps[1]["if"], steps[3]["if"]
assert "portions_done" not in str(wait) and "target_portions" not in str(wait)
until = next(x["wait_until"] for x in wait["then"] if "wait_until" in x)["condition"]["lambda"]
for text in (until, decide["condition"]["lambda"]):
    assert "pause_meals" in text and "skip_next_meal" in text
assert [next(iter(x)) for x in decide["else"]] == ["script.execute", "script.wait"]
# Battery readings: no long window, and none taken while the motor runs.
battery = next(s for s in cfg["sensor"] if s.get("id") == "battery_voltage")
assert [next(iter(f)) for f in battery["filters"]] == ["multiply", "lambda"], battery["filters"]
assert "motor_state" in battery["filters"][1]["lambda"]
print("PASS meal queue and battery filter")
lam = re.sub(r"\$\{(\w+)\}", lambda m: str(cfg["substitutions"][m[1]]), lam)
glob = "\n".join(f'{g["type"]} {g["id"]}{{{g.get("initial_value","")}}};' for g in cfg["globals"])
src = (root / "test/motor_test.cpp").read_text().replace("//GLOBALS", glob).replace("//LAMBDA", lam)


def run(source):
    with tempfile.TemporaryDirectory() as d:
        f = pathlib.Path(d) / "t.cpp"
        f.write_text(source)
        subprocess.run(["g++", "-std=c++20", "-Wall", "-Wno-unused-variable", "-o", d + "/t", str(f)], check=True)
        return subprocess.run([d + "/t"]).returncode


def script(name):
    return next(s for s in cfg["script"] if s["id"] == name)["then"][0]["lambda"]


sched = (root / "test/schedule_test.cpp").read_text()
# All four meals use the same once-per-local-minute guard.
guards = {t["on_time"][0]["if"]["condition"]["and"][1]["lambda"] for t in cfg["datetime"] if t["type"] == "time" and "on_time" in t}
assert len(guards) == 1, guards
sched = sched.replace("//DUE", guards.pop())
sched = sched.replace("//PUBLISH", script("publish_stats")).replace("//ROLL", script("roll_stats"))
raise SystemExit(run(src) | run(sched))
