// Runs the real waiting time and conditions of scheduled_feed from petkit-solo.yaml: meals that wait for the same
// covered outlet are handled one after another, and each may wait an hour from its own time.
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <vector>
#define id(x) x
struct Bin { bool state = false; };
Bin wait_for_outlet{true}, outlet_blocked, pause_meals, skip_next_meal;
uint32_t now_ms = 0;
uint32_t millis() { return now_ms; }
bool must_wait() {
//WAIT
}
bool wait_over() {
//UNTIL
}
uint32_t timeout(uint32_t due_ms) {
//TIMEOUT
}
bool not_served() {
//DECIDE
}
const uint32_t MIN = 60000;
struct Result { bool served; uint32_t late; }; // late: minutes after its own time
// Meals at these minutes; the outlet is covered from the start and is cleared at minute `clear`.
std::vector<Result> run(uint32_t start, std::vector<uint32_t> meals, uint32_t clear) {
  std::vector<Result> out;
  uint32_t t = 0; // ms since start
  auto at = [&](uint32_t ms) { t = ms; now_ms = start + t; outlet_blocked.state = t < clear * MIN; };
  for (auto m : meals) {
    at(t > m * MIN ? t : m * MIN);
    if (must_wait()) {
      const uint32_t begin = t, limit = timeout(start + m * MIN);
      while (!wait_over() && t - begin < limit) at(t + 1000);
    }
    const bool served = !not_served();
    out.push_back({served, (t - m * MIN) / MIN});
    if (served) at(t + 20000);
  }
  return out;
}
int bad = 0;
void check(const char *n, bool ok) { printf("%s %s\n", ok ? "PASS" : "FAIL", n); bad += !ok; }
int main() {
  for (uint32_t start : {5000u, 0xFFFFFFFFu - 30 * MIN}) { // the second one: millis() starts again at 0 meanwhile
    auto r = run(start, {0, 5}, 90);
    check("12:00 and 12:05, cleared at 13:30: neither is served", !r[0].served && !r[1].served);
    check("each gives up an hour after its own time", r[0].late == 60 && r[1].late == 60);
    r = run(start, {0, 5}, 62);
    check("cleared at 13:02: only the second, 57 minutes late", !r[0].served && r[1].served && r[1].late == 57);
    r = run(start, {0, 5}, 30);
    check("cleared at 12:30: both are served", r[0].served && r[1].served);
    r = run(start, {0, 0, 0, 0, 0, 0, 0, 0}, 480);
    bool ok = true;
    for (auto &x : r) ok &= !x.served && x.late == 60;
    check("eight meals at once: all give up after the same hour", ok);
    r = run(start, {0, 120}, 121);
    check("a later meal has its own hour", !r[0].served && r[1].served && r[1].late == 1);
  }
  printf("%d failures\n", bad);
  return bad != 0;
}
