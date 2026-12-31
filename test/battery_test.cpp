// Runs the real power saving lambda from packages/battery.yaml, together with the real publish_stats
// and meal guard, against a simulated feeder: days of sleep with an inaccurate clock, power that comes
// and goes, no Wi-Fi, buttons and daylight saving time.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <functional>
#include <map>
#include <string>
#include <vector>
#define id(x) x
#define ESP_LOGI(...)
#define ESP_LOGW(...)
#define ESP_LOGE(...)
struct ESPTime {
  int second, minute, hour, day_of_month, month, year; time_t timestamp; bool ok = true;
  bool is_valid() const { return ok; }
  static ESPTime make(time_t t, bool utc) {
    tm c; utc ? gmtime_r(&t, &c) : localtime_r(&t, &c);
    return {c.tm_sec, c.tm_min, c.tm_hour, c.tm_mday, c.tm_mon + 1, c.tm_year + 1900, t};
  }
  static ESPTime from_epoch_utc(time_t t) { return make(t, true); }
  static ESPTime from_epoch_local(time_t t) { return make(t, false); }
  std::string strftime(const char *f) const { char b[64]; tm c; gmtime_r(&timestamp, &c); ::strftime(b, 64, f, &c); return b; }
};
double real_t = 0, sys_t = 0, drift = 0; // real time, the ESP32's own idea of it, error while asleep
bool sys_ok = true, chip_ok = true;
uint32_t tick_ms = 5000; // stands still during light sleep
uint32_t millis() { return tick_ms; }
struct Clock {
  ESPTime now() { auto n = ESPTime::from_epoch_local((time_t) sys_t); n.ok = sys_ok; return n; }
  ESPTime utcnow() { auto n = ESPTime::from_epoch_utc((time_t) sys_t); n.ok = sys_ok; return n; }
} local_time;
struct Text { std::string state; bool set = false; bool has_state() { return set; } void publish_state(const std::string &s) { state = s; set = true; } };
struct Num { float state = 0; void publish_state(float v) { state = v; } };
struct Bin { bool state = false; void publish_state(bool v) { state = v; } };
struct Hm { int hour, minute, second = 0; };
struct Script { std::function<void()> f; bool running = false; int n = 0; void execute() { n++; if (f) f(); } bool is_running() { return running; } };
struct Sleep { void execute(int seconds); } saving_sleep;
void do_publish();
Script publish_stats{do_publish}, save_stats, roll_stats{do_publish}, feed_script, scheduled_feed;
Text last_feed_time, next_meal, power_mode, next_wake;
Num portions_today, food_today, food_month, desiccant_left, cleaning_left, desiccant_days{30}, cleaning_days{14};
Bin desiccant_due, cleaning_due, meal1_enabled{true}, meal2_enabled{true}, meal3_enabled{true}, meal4_enabled, meal5_enabled, meal6_enabled, meal7_enabled, meal8_enabled, skip_next_meal, pause_meals;
Hm meal1_time_entity{7, 0}, meal2_time_entity{13, 0}, meal3_time_entity{20, 0}, meal4_time_entity{2, 30}, meal5_time_entity{9, 30}, meal6_time_entity{14, 30}, meal7_time_entity{19, 0}, meal8_time_entity{23, 15};
std::array<uint32_t, 8> stats{};
uint32_t next_meal_ts = 0;
int motor_state = 0, saving_phase = 0;
bool battery_mode = false, saving_clock_ok = true, saving_ble_was_on = false, saving_button = false;
Bin on_battery, battery_saving{true}, manual_feed_button, wifi_button;
bool radio = true, sensors = true, bluetooth = true, wifi_available = true, ha_available = true;
uint32_t radio_since = 0;
namespace wifi { struct W { bool is_connected() { return radio && wifi_available && tick_ms - radio_since > 4000; } } w; W *global_wifi_component = &w; }
bool said_goodbye = false;
namespace api { struct A { bool is_connected(bool) { return ha_available && !said_goodbye && wifi::w.is_connected() && tick_ms - radio_since > 8000; } } a; A *global_api_server = &a; }
Script saving_radio_on{[] { if (!radio) { radio = true; radio_since = tick_ms; } said_goodbye = false; sensors = true; }};
Script saving_goodbye{[] { said_goodbye = true; }};
Script saving_bluetooth_off{[] { bluetooth = false; }};
Script saving_radio_off{[] { radio = false; sensors = false; bluetooth = false; }};
Script saving_restore{[] { saving_radio_on.execute(); bluetooth = true; }};
Script saving_read_clock{[] { saving_clock_ok = chip_ok; if (chip_ok) sys_t = std::floor(real_t); }};

void do_publish() {
//PUBLISH
}
bool due() {
//DUE
}
void battery_tick() {
//BATTERY
}

int bad = 0;
void check(const char *n, bool ok) { printf("%s %s\n", ok ? "PASS" : "FAIL", n); bad += !ok; }
double asleep_s = 0, awake_s = 0;
int sleeps = 0, wakes = 0, longest = 0;
double button_at = 0, power_at = 0; // events during sleep
std::vector<std::pair<double, double>> served; // when, wanted
bool sleep_with_radio = false, slept_while_feeding = false;
void Sleep::execute(int seconds) {
  sleeps++;
  longest = std::max(longest, seconds);
  if (radio || bluetooth || sensors) sleep_with_radio = true;
  if (feed_script.running) slept_while_feeding = true;
  double wake = real_t + seconds * (1 + drift);
  if (button_at > real_t && button_at < wake) { wake = button_at; saving_button = true; }
  if (power_at > real_t && power_at < wake) { wake = power_at; on_battery.state = false; }
  sys_t += (wake - real_t) / (1 + drift);
  asleep_s += wake - real_t;
  real_t = wake;
  saving_read_clock.execute();
}
// The meal trigger of ESPHome: every second since the last check, at most 15 minutes back.
time_t last_check = 0;
double feed_end = 0;
void second() {
  real_t += 1; sys_t += 1; tick_ms += 1000; awake_s += 1;
  if (power_at != 0 && real_t >= power_at) on_battery.state = false;
  if (feed_script.running && real_t >= feed_end) feed_script.running = false;
  time_t now = (time_t) sys_t;
  Hm *times[] = {&meal1_time_entity, &meal2_time_entity, &meal3_time_entity, &meal4_time_entity};
  Bin *on[] = {&meal1_enabled, &meal2_enabled, &meal3_enabled, &meal4_enabled};
  if (sys_ok) {
    if (last_check != 0 && now > last_check && now - last_check <= 900)
      for (time_t t = last_check + 1; t <= now; t++) {
        auto c = ESPTime::from_epoch_local(t);
        for (int i = 0; i < 4; i++)
          if (on[i]->state && c.second == times[i]->second && c.hour == times[i]->hour && c.minute == times[i]->minute && due()) {
            served.push_back({real_t, (double) t});
            feed_script.running = true;
            feed_end = real_t + 20;
          }
      }
    if (now > last_check || last_check - now > 900) last_check = now;
  }
  if (tick_ms % 60000 == 0) publish_stats.execute();
  int before = saving_phase;
  battery_tick();
  if (before == 4 && saving_phase == 0) wakes++;
}
void until(double t) { while (real_t < t) second(); }
time_t local(int y, int mo, int d, int h, int mi) { tm c{}; c.tm_year = y - 1900; c.tm_mon = mo - 1; c.tm_mday = d; c.tm_hour = h; c.tm_min = mi; c.tm_isdst = -1; return mktime(&c); }
void jump(time_t t) { real_t = sys_t = t; last_check = t; served.clear(); asleep_s = awake_s = 0; sleeps = wakes = 0; publish_stats.execute(); }
double worst() { double w = 0; for (auto &s : served) w = std::max(w, std::fabs(s.first - s.second)); return w; }
int main() {
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1); tzset();
  jump(local(2026, 12, 29, 10, 30));
  until(real_t + 7200); check("mains: never sleeps, everything on", sleeps == 0 && radio && bluetooth && sensors && !battery_mode && power_mode.state == "mains" && next_wake.state.empty());
  on_battery.state = true; until(real_t + 30); on_battery.state = false; until(real_t + 60);
  check("a 30 second power cut changes nothing", sleeps == 0 && bluetooth && !battery_mode && power_mode.state == "mains");

  on_battery.state = true; until(real_t + 10); check("power gone: says so at once", power_mode.state == "battery" && !battery_mode);
  until(real_t + 300); check("saving after a minute, asleep without radio", power_mode.state == "battery_saving" && sleeps > 0 && !radio && !bluetooth && !next_wake.state.empty());
  for (double d : {0.0, 0.05, -0.05}) {
    drift = d; jump(local(2026, 12, 30, 0, 30)); until(local(2027, 1, 2, 0, 30));
    char b[120]; snprintf(b, sizeof(b), "three days, clock %+.0f%%: 9 meals, worst %.0f s off, awake %.1f%%", d * 100, worst(), 100 * awake_s / (awake_s + asleep_s));
    check(b, served.size() == 9 && worst() <= 2 && awake_s / (awake_s + asleep_s) < 0.03);
  }
  drift = 0.05;
  printf("     %d connections in three days\n", wakes);
  // The hour starts again at every meal, so a day has 23 or 24 of them.
  check("connects every hour and at the meals", wakes >= 68 && wakes <= 75);
  check("never slept with the radio or sensors on, nor during a feed", !sleep_with_radio && !slept_while_feeding);
  check("no stretch over 9 minutes", longest <= 540);

  wifi_available = false; jump(local(2027, 1, 5, 0, 30)); until(real_t + 86400);
  check("no Wi-Fi: 3 meals on time, fewer attempts", served.size() == 3 && worst() <= 2 && wakes <= 12);
  wifi_available = true; ha_available = false; jump(local(2027, 1, 6, 0, 30)); until(real_t + 86400);
  printf("     %d connections in a day without Home Assistant\n", wakes);
  check("no Home Assistant: 3 meals on time, every hour", served.size() == 3 && worst() <= 2 && wakes >= 22);
  ha_available = true;

  jump(local(2027, 3, 27, 21, 0)); until(local(2027, 3, 28, 21, 0));
  check("into summer time: 3 meals on time", served.size() == 3 && worst() <= 2 && ESPTime::from_epoch_local(served[0].first).hour == 7);
  meal4_enabled.state = true;
  jump(local(2027, 10, 30, 21, 0)); until(local(2027, 10, 31, 21, 0));
  check("into winter time: 2:30 once, 4 meals on time", served.size() == 4 && worst() <= 2);
  meal4_enabled.state = false;

  jump(local(2027, 1, 8, 9, 0)); until(real_t + 600); button_at = real_t + 1000; until(button_at + 200);
  check("a button wakes it: Wi-Fi on", radio && wifi::w.is_connected() && saving_phase == 0);
  until(button_at + 400); check("and it sleeps again after 5 minutes", saving_phase == 4 && !radio);

  jump(local(2027, 1, 8, 10, 0)); until(real_t + 600); power_at = real_t + 1000; until(power_at + 10);
  check("power back: everything on within 10 seconds", !battery_mode && radio && bluetooth && sensors && power_mode.state == "mains" && next_wake.state.empty());
  int n = sleeps; until(local(2027, 1, 8, 13, 30)); check("and it stays awake, meal served", sleeps == n && served.size() == 1);
  power_at = 0;

  on_battery.state = true; battery_saving.state = false; until(real_t + 600);
  check("saving switched off: awake on batteries", sleeps == n && radio && power_mode.state == "battery");
  battery_saving.state = true; until(real_t + 600); check("switched on again: sleeps", sleeps > n);

  // Meals close together: 13:00 and 13:02.
  meal4_enabled.state = true; meal4_time_entity = {13, 2}; jump(local(2027, 1, 9, 12, 0)); until(real_t + 7200);
  check("two meals 2 minutes apart are both served", served.size() == 2 && worst() <= 2);
  meal4_enabled.state = false;
  // A meal with seconds, also when the hourly connection ends around it.
  meal4_enabled.state = true; bool seconds_ok = true;
  for (int start = 0; start < 60; start++) {
    meal4_time_entity = {15, start, 45}; jump(local(2027, 1, 9, 14, 0)); until(local(2027, 1, 9, 16, 5));
    seconds_ok &= served.size() == 1 && worst() <= 2;
  }
  check("a meal at 45 seconds past the minute is on time", seconds_ok);
  meal4_enabled.state = false;
  // The clock chip fails while asleep.
  jump(local(2027, 1, 10, 9, 0)); until(real_t + 600); chip_ok = false; until(real_t + 1200); n = sleeps; until(real_t + 500);
  check("clock chip fails: stays awake", sleeps == n && radio);
  until(local(2027, 1, 10, 13, 5)); check("and still serves", served.size() == 1);
  chip_ok = true; until(real_t + 1500); check("chip answers again: sleeps", saving_phase == 4);
  // Power back in the middle of the way to sleep.
  jump(local(2027, 1, 11, 9, 0)); on_battery.state = false; until(real_t + 100); on_battery.state = true;
  while (saving_phase != 3) second();
  on_battery.state = false; until(real_t + 20); check("power back while falling asleep", !battery_mode && radio && bluetooth && sensors);
  // Without a valid time it never sleeps.
  sys_ok = false; on_battery.state = true; n = sleeps; until(real_t + 7200);
  check("time not known: never sleeps", sleeps == n && radio && battery_mode);
  printf("%d failures\n", bad);
  return bad != 0;
}
