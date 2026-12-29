"""Writes the time zone list of packages/web-page.yaml (between the BEGIN/END markers) from the system tz database.

Usage: python3 tools/time_zones.py
"""
import pathlib, re

ZONES = [  # label, tz database name
    ("Azores", "Atlantic/Azores"),
    ("Lisbon, London, Dublin", "Europe/Lisbon"),
    ("Reykjavik, Dakar", "Etc/UTC"),
    ("Brussels, Paris, Berlin, Madrid, Rome", "Europe/Brussels"),
    ("Lagos", "Africa/Lagos"),
    ("Athens, Helsinki, Kyiv, Bucharest", "Europe/Athens"),
    ("Cairo", "Africa/Cairo"),
    ("Jerusalem", "Asia/Jerusalem"),
    ("Johannesburg", "Africa/Johannesburg"),
    ("Istanbul, Moscow, Nairobi", "Europe/Istanbul"),
    ("Dubai", "Asia/Dubai"),
    ("Karachi", "Asia/Karachi"),
    ("Delhi, Mumbai", "Asia/Kolkata"),
    ("Dhaka", "Asia/Dhaka"),
    ("Bangkok, Jakarta", "Asia/Bangkok"),
    ("Beijing, Singapore, Perth", "Asia/Shanghai"),
    ("Tokyo, Seoul", "Asia/Tokyo"),
    ("Adelaide", "Australia/Adelaide"),
    ("Brisbane", "Australia/Brisbane"),
    ("Sydney, Melbourne", "Australia/Sydney"),
    ("Auckland", "Pacific/Auckland"),
    ("Sao Paulo, Buenos Aires", "America/Sao_Paulo"),
    ("Santiago", "America/Santiago"),
    ("Halifax", "America/Halifax"),
    ("New York, Toronto", "America/New_York"),
    ("Bogota, Lima", "America/Bogota"),
    ("Chicago", "America/Chicago"),
    ("Mexico City", "America/Mexico_City"),
    ("Denver", "America/Denver"),
    ("Phoenix", "America/Phoenix"),
    ("Los Angeles", "America/Los_Angeles"),
    ("Anchorage", "America/Anchorage"),
    ("Honolulu", "Pacific/Honolulu"),
]
NAME = r"(?:<[^>]+>|[A-Za-z]+)"
OFFSET = r"[+-]?\d+(?::\d+)?"


def seconds(text):
    sign = -1 if text.startswith("-") else 1
    parts = [int(p) for p in text.lstrip("+-").split(":")]
    return sign * (parts[0] * 3600 + (parts[1] * 60 if len(parts) > 1 else 0))


def posix(name):
    return pathlib.Path("/usr/share/zoneinfo", name).read_bytes().split(b"\n")[-2].decode()


def rule(text):
    day, _, at = text.partition("/")
    month, week, dow = day[1:].split(".")
    return "{%d, 0, DST::MONTH_WEEK_DAY, %s, %s, %s}" % (seconds(at) if at else 7200, month, week, dow)


def entry(name):
    m = re.fullmatch(f"{NAME}({OFFSET})(?:{NAME}({OFFSET})?,(M[^,]+),(M[^,]+))?", posix(name))
    std = seconds(m[1])
    if not m[3]:
        return "{%d, 0, {}, {}}" % std
    return "{%d, %d, %s, %s}" % (std, seconds(m[2]) if m[2] else std - 3600, rule(m[3]), rule(m[4]))


def main():
    path = pathlib.Path(__file__).resolve().parent.parent / "packages/web-page.yaml"
    text = path.read_text()
    options = "".join(f'      - "{label}"\n' for label, _ in ZONES)
    table = "".join(f"            {entry(name)}, // {label}\n" for label, name in ZONES)
    for tag, body in (("OPTIONS", options), ("TABLE", table)):
        text, n = re.subn(rf"(?s)([^\n]*BEGIN {tag}\n).*?([^\n]*END {tag})", lambda m: m[1] + body + m[2], text)
        assert n == 1, tag
    path.write_text(text)


if __name__ == "__main__":
    main()
