#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#define id(x) x
#define ESP_LOGW(...)
struct Sensor { bool state = false; };
struct Out { bool on = false; void set_state(bool s) { on = s; } };
struct Adc { float v = 0; float sample() { return v; } };
static uint32_t T = 1000;
uint32_t millis() { return T; }
Sensor rotation_sensor, food_sensor, auto_unjam;
Out motor_enable, motor_in_a, motor_in_b;
Adc motor_current, supply_adc;
struct Num { float state = 2; } unjam_limit;
//GLOBALS
bool food_low() {
//LOW
  return low;
}
bool jam_event() {
//JAM
}
void tick() {
//LAMBDA
}
// Simulated feeder: one turn = 5300 ms, outlet closed for the last 350 ms of a turn.
struct Plant {
  double pos = 5100;                       // ms of travel, 0..5300
  double turns_fwd = 0;                    // net forward travel in turns
  double jam_at = -1; bool jam_clears = true, dead_sensor = false, no_food = false, covered = false;
  double food_until = 1e9;                 // turns after which the hopper is empty
  double coast = 0;                        // ms of travel after the brake
  double rolling = 0;                      // what is left of it
  int clears_after = 1;                    // reversals needed to clear the jam
  int back_jams = 0; double back_jam_ms = 0; // the first reversals jam too, after this much travel
  int reversals = 0; double back_ms = 0;   // counted here
  bool stuck = false;
  double furthest = 0;                     // food falls once per turn, not again when a turn is repeated
  bool reversed = false, bad_drive = false; int prev = 0;
};
Plant p; int failures = 0;
void step() {
  T += 10;
  int d = !motor_enable.on ? 0 : motor_in_a.on && motor_in_b.on ? 3 : motor_in_b.on ? 1 : motor_in_a.on ? 2 : 0;
  if ((p.prev == 1 && d == 2) || (p.prev == 2 && d == 1)) p.bad_drive = true;  // no pause between directions
  if (p.prev && p.prev < 3 && d == 3) {
    double coast = p.stuck ? std::min(p.coast, 300.0) : p.coast; // a motor that is stuck hardly rolls on
    p.rolling = p.prev == 1 ? coast : -coast;
  }
  if (d == 1 || d == 2) p.rolling = 0;
  if (d == 2 && p.prev != 2) { p.reversals++; p.back_ms = 0; }
  p.prev = d;
  bool jam = d == 1 && p.jam_at >= 0 && p.turns_fwd >= p.jam_at;
  if (d == 2 && p.reversals <= p.back_jams && p.back_ms >= p.back_jam_ms) jam = true;
  if (d == 1 || d == 2) p.stuck = jam;
  float mv = d == 0 || d == 3 ? 0 : jam ? 1100 : 350;
  if (d == 2) { p.reversed = true; if (p.jam_clears && p.reversals >= p.clears_after) p.jam_at = -1; }
  double travel = jam ? 0 : d == 1 ? 10 : d == 2 ? -10 : p.rolling > 0 ? 10 : p.rolling < 0 ? -10 : 0;
  if (d == 0 || d == 3) p.rolling -= travel;
  if (d == 2) p.back_ms += 10;
  p.pos = std::fmod(p.pos + travel + 5300, 5300);
  p.turns_fwd += travel / 5300.0;
  const bool fresh = p.turns_fwd > p.furthest;
  if (fresh) p.furthest = p.turns_fwd;
  bool was = food_sensor.state;
  rotation_sensor.state = !p.dead_sensor && p.pos >= 4950;
  food_sensor.state = p.covered || (!p.no_food && p.turns_fwd < p.food_until && fresh && p.pos > 2000 && p.pos < 2100);
  if (food_sensor.state && !was) food_pulses += 1;
  motor_current.v = mv * 11.0f / 16.0f / 1000.0f;
  supply_adc.v = 5.0f / 3.12766f;
  tick();
}
void start(int n) {
  for (int i = 0; i < 100; i++) step();
  uint32_t now = T;
  target_portions = n; portions_done = portions_with_food = portions_covered = food_pulses = unjam_attempts = feed_result = 0;
  hold_feed = hold_released = cancel_requested = beam_was_clear = last_portion_covered = motor_reverse = false;
  overcurrent_ms = last_jam_ms = 0; peak_current = 0; min_supply = NAN;
  turns_again = 0; closing_first = !rotation_sensor.state;
  feed_start_ms = run_start_ms = last_pulse_ms = now; motor_state = 1;
  p.turns_fwd = p.furthest = 0; p.reversals = 0;
}
uint32_t run(std::function<void(uint32_t)> f = nullptr) {
  uint32_t t0 = T;
  while (motor_state != 0 && T - t0 < 200000) { if (f) f(T - t0); step(); }
  for (int i = 0; i < 50; i++) step();
  return T - t0;
}
void check(const char *name, bool ok) {
  bool off = !motor_enable.on && !motor_in_a.on && !motor_in_b.on;
  ok = ok && off && !p.bad_drive && motor_state == 0;
  printf("%s %-42s result=%d done=%d food=%d unjam=%d turns=%.2f\n", ok ? "PASS" : "FAIL", name, feed_result, portions_done, portions_with_food, unjam_attempts, p.turns_fwd);
  if (!ok) failures++;
}
int main() {
  auto_unjam.state = true;
  p = {}; start(3); run(); check("3 portions", feed_result == 1 && portions_done == 3 && portions_with_food == 3 && p.turns_fwd > 2.8 && p.turns_fwd < 3.2);
  start(3); run(); check("second feed in a row", feed_result == 1 && portions_done == 3 && p.turns_fwd > 2.8 && p.turns_fwd < 3.2);
  p = {}; p.coast = 500; start(3); run(); start(3); run(); check("motor coasts past the slot, no extra portion", portions_done == 3 && p.turns_fwd > 2.8 && p.turns_fwd < 3.2);
  p = {}; p.pos = 4000; start(2); run(); check("outlet left open: closes it first", portions_done == 2 && p.turns_fwd > 2.0 && p.turns_fwd < 2.4);
  p = {}; p.no_food = true; start(2); run(); check("empty hopper", feed_result == 1 && portions_with_food == 0 && !last_portion_covered);
  p = {}; p.covered = true; start(2); run(); check("outlet covered", feed_result == 1 && last_portion_covered);
  p = {}; p.jam_at = 1.4; start(3); run(); check("jam cleared by reversing", feed_result == 1 && portions_done == 3 && p.reversed && unjam_attempts == 1);
  p = {}; p.jam_at = 1.4; p.jam_clears = false; start(3); uint32_t t = run(); check("permanent jam stops", feed_result == 4 && portions_done < 3 && t < 91000);
  p = {}; p.jam_at = 0.5; p.jam_clears = false; auto_unjam.state = false; start(3); t = run(); check("un-jam off: a jam stops without reversing", feed_result == 4 && !p.reversed && unjam_attempts == 0 && t < 5000);
  p = {}; p.jam_at = 0; p.jam_clears = false; start(3); t = run(); check("un-jam off: jam from the start stops in 1.5 s", feed_result == 4 && !p.reversed && portions_done == 0 && t < 1500);
  auto_unjam.state = true;
  for (int limit : {0, 5}) {
    unjam_limit.state = limit;
    p = {}; p.jam_at = 0.5; p.jam_clears = false; start(3); t = run();
    check(limit ? "limit of 5 un-jam attempts" : "limit of 0 un-jam attempts", feed_result == 4 && unjam_attempts == limit && t < 91000);
  }
  // Jams anywhere, cleared by the first, second or third reversal, while the motor rolls on a little after the
  // brake and the reversal may jam as well: a feed that ends "ok" has really made its turns, no more and no less.
  int ended = 0, wrong = 0, no_food = 0, silent = 0;
  double least = 99, most = 0;
  for (int coast : {0, 100, 300, 500}) for (int clears = 1; clears <= 3; clears++) for (int back_jams : {0, 1, 2})
    for (int back_ms : {600, 2000, 4000}) for (int pos : {4960, 5100, 5290}) for (int at = 0; at < 60; at++) {
      p = {}; p.pos = pos; p.coast = coast; p.jam_at = at * 0.05 + 0.02; p.clears_after = clears;
      p.back_jams = back_jams; p.back_jam_ms = back_ms;
      start(3); run();
      if (unjam_attempts > 0 && !jam_event()) silent++;
      if (feed_result != 1) continue;
      ended++;
      double turns = p.turns_fwd;
      least = std::min(least, turns); most = std::max(most, turns);
      if (portions_done != 3 || turns < 2.85 || turns > 3.17) wrong++;
      if (portions_with_food != 3) no_food++;
    }
  printf("     %d feeds with jams ended ok: %.2f to %.2f turns for 3 portions, %d wrong, %d with a portion without food\n",
         ended, least, most, wrong, no_food);
  p = {}; check("jams never cost or add a portion", ended > 3000 && wrong == 0 && no_food == 0 && silent == 0);
  unjam_limit.state = 2;
  p = {}; p.jam_at = 0.12; p.clears_after = 2; start(3); run([](uint32_t) { if (p.reversals == 1 && !motor_reverse) p.jam_at = 0.12; });
  check("two jams right after each other", feed_result == 1 && portions_done == 3 && p.turns_fwd > 2.8 && jam_event());
  p = {}; start(2); run(); check("no jam, no jam event", !jam_event());
  p = {}; p.jam_at = 0.5; p.jam_clears = false; auto_unjam.state = false; start(1); run(); check("un-jam off: a jam event too", jam_event());
  auto_unjam.state = true;
  p = {}; start(3); run(); check("full hopper is not low", !food_low() && portions_with_food == 3);
  p = {}; p.food_until = 1; start(3); run(); check("food runs out during a feed: low", food_low() && portions_with_food == 1 && portions_done == 3);
  p = {}; p.no_food = true; start(1); run(); check("no food at all: low", food_low());
  p = {}; p.covered = true; start(2); run(); check("covered outlet is not low", !food_low());
  p = {}; start(3); run([](uint32_t ms) { p.covered = ms > 4800 && ms < 10800; }); check("outlet covered in the middle is not low", !food_low() && portions_with_food == 2 && portions_covered == 1);
  // Something that covers the outlet during a portion looks like food in that portion; the next ones are covered.
  p = {}; p.no_food = true; start(3); run([](uint32_t ms) { p.covered = ms > 8000; }); check("none, covering, covered: low", food_low() && portions_with_food == 1 && portions_covered == 1 && last_portion_covered);
  p = {}; p.food_until = 1; start(4); run([](uint32_t ms) { p.covered = ms > 13000; }); check("food, none, covering, covered: low", food_low() && portions_with_food == 2 && portions_covered == 1 && last_portion_covered);
  p = {}; start(3); run([](uint32_t ms) { p.covered = ms > 8000; }); check("food, food, covered: not low", !food_low() && portions_with_food == 2 && portions_covered == 1 && last_portion_covered);
  p = {}; start(6); run([](uint32_t ms) { if (ms > 7000) cancel_requested = true; }); check("cancelled feed is not low", !food_low());
  p = {}; p.dead_sensor = true; start(3); t = run(); check("rotation sensor dead: stops in 10 s", feed_result == 3 && t < 12000 && peak_current < 700);
  p = {}; start(6); run([](uint32_t ms) { if (ms > 7000) cancel_requested = true; }); check("cancel closes the outlet", feed_result == 2 && portions_done == 2 && p.pos >= 4950);
  p = {}; start(1); run([](uint32_t ms) { if (ms > 3000) cancel_requested = true; }); check("cancel in the last portion is reported", feed_result == 2 && portions_done == 1 && p.pos >= 4950);
  p = {}; start(2); run([](uint32_t ms) { if (ms > 7000) cancel_requested = true; }); check("cancel in the second of two portions", feed_result == 2 && portions_done == 2);
  p = {}; start(6); hold_feed = true; run([](uint32_t ms) { if (ms > 7000) hold_released = true; }); check("hold: stops after release", feed_result == 1 && portions_done == 2);
  p = {}; start(6); T += 0; run(); check("6 portions (maximum)", feed_result == 1 && portions_done == 6);
  T = 0xFFFFF000u; p = {}; start(2); run(); check("clock counter wraps around", feed_result == 1 && portions_done == 2);
  printf("%d failures\n", failures);
  return failures != 0;
}
