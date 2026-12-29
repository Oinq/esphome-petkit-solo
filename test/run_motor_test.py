"""Runs the real motor control lambda from petkit-solo.yaml against a simulated feeder.

Usage: python3 test/run_motor_test.py   (needs PyYAML and g++)
"""
import pathlib, re, subprocess, tempfile, yaml

root = pathlib.Path(__file__).resolve().parent.parent

class L(yaml.SafeLoader): pass
L.add_multi_constructor("!", lambda l, s, n: l.construct_scalar(n) if isinstance(n, yaml.ScalarNode) else None)
cfg = yaml.load((root / "petkit-solo.yaml").read_text(), L)
lam = next(i for i in cfg["interval"] if i["interval"] == "10ms")["then"][0]["lambda"]
lam = re.sub(r"\$\{(\w+)\}", lambda m: str(cfg["substitutions"][m[1]]), lam)
glob = "\n".join(f'{g["type"]} {g["id"]}{{{g.get("initial_value","")}}};' for g in cfg["globals"])
src = (root / "test/motor_test.cpp").read_text().replace("//GLOBALS", glob).replace("//LAMBDA", lam)
with tempfile.TemporaryDirectory() as d:
    f = pathlib.Path(d) / "t.cpp"; f.write_text(src)
    subprocess.run(["g++", "-std=c++20", "-Wall", "-Wno-unused-variable", "-o", d + "/t", str(f)], check=True)
    raise SystemExit(subprocess.run([d + "/t"]).returncode)
