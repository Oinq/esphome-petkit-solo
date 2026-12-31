// Runs the real publish_stats, roll_stats lambdas from petkit-solo.yaml with a fake clock.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <string>
#include <vector>
#define id(x) x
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
struct Clock { time_t t = 0; bool ok = true; ESPTime now() { auto n = ESPTime::from_epoch_local(t); n.ok = ok; return n; } };
struct Text { std::string state; bool set = false; bool has_state() { return set; } void publish_state(const std::string &s) { state = s; set = true; } };
struct Num { float state = 0; void publish_state(float v) { state = v; } };
struct Bin { bool state = false; void publish_state(bool v) { state = v; } };
struct Hm { int hour, minute, second = 0; };
struct Script { void (*f)(); int n = 0; void execute() { n++; if (f) f(); } };
void do_publish(); void do_roll();
Script publish_stats{do_publish}, save_stats{nullptr}, roll_stats{do_roll};
Clock local_time; Text last_feed_time, next_meal;
Num portions_today, food_today, food_month, desiccant_left, cleaning_left, desiccant_days{30}, cleaning_days{14};
Bin desiccant_due, cleaning_due, meal1_enabled{true}, meal2_enabled{true}, meal3_enabled{true}, meal4_enabled{false}, meal5_enabled, meal6_enabled, meal7_enabled, meal8_enabled, skip_next_meal, pause_meals;
Hm meal1_time_entity{7, 0}, meal2_time_entity{13, 0}, meal3_time_entity{20, 0}, meal4_time_entity{21, 0}, meal5_time_entity{9, 30}, meal6_time_entity{14, 30}, meal7_time_entity{19, 0}, meal8_time_entity{23, 15};
std::array<uint32_t, 8> stats{}; int portions_today_count = 0;
uint32_t next_meal_ts = 0;
void do_publish() {
//PUBLISH
}
void do_roll() {
//ROLL
}
bool due() {
//DUE
}
int bad = 0;
time_t local(int y, int mo, int d, int h, int mi) { tm c{}; c.tm_year = y - 1900; c.tm_mon = mo - 1; c.tm_mday = d; c.tm_hour = h; c.tm_min = mi; c.tm_isdst = -1; return mktime(&c); }
std::string iso(time_t t) { return t ? ESPTime::from_epoch_utc(t).strftime("%Y-%m-%dT%H:%M:%S+00:00") : ""; }
void check(const char *n, bool ok) { printf("%s %-46s next=%s\n", ok ? "PASS" : "FAIL", n, next_meal.state.c_str()); bad += !ok; }
void at(time_t t) { local_time.t = t; roll_stats.execute(); }
int main() {
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1); tzset();
  at(local(2026, 12, 29, 10, 30)); check("next meal is today at 13:00", next_meal.state == iso(local(2026, 12, 29, 13, 0)));
  skip_next_meal.state = true; at(local_time.t); check("skipped: the one after", next_meal.state == iso(local(2026, 12, 29, 20, 0)));
  skip_next_meal.state = false; at(local(2026, 12, 29, 20, 0)); check("at 20:00 the next is tomorrow", next_meal.state == iso(local(2026, 12, 30, 7, 0)));
  meal5_enabled.state = meal6_enabled.state = meal7_enabled.state = meal8_enabled.state = true;
  at(local(2026, 12, 29, 7, 0)); check("eight meals: 9:30 after 7:00", next_meal.state == iso(local(2026, 12, 29, 9, 30)));
  at(local(2026, 12, 29, 20, 0)); check("eight meals: 23:15 after 20:00", next_meal.state == iso(local(2026, 12, 29, 23, 15)));
  meal5_enabled.state = meal6_enabled.state = meal7_enabled.state = meal8_enabled.state = false;
  meal1_time_entity.second = 45;
  at(local(2026, 12, 29, 7, 0) + 10); check("7:00:45 is still today at 7:00:10", next_meal.state == iso(local(2026, 12, 29, 7, 0) + 45));
  at(local(2026, 12, 29, 7, 0) + 45); check("and served at 7:00:45: then 13:00", next_meal.state == iso(local(2026, 12, 29, 13, 0)));
  at(local(2027, 3, 27, 21, 0)); check("7:00:45 into summer time", next_meal.state == iso(local(2027, 3, 28, 7, 0) + 45));
  meal1_time_entity.second = 0;
  pause_meals.state = true; at(local_time.t); check("paused: none", next_meal.state.empty()); pause_meals.state = false;
  at(local(2027, 3, 27, 21, 0)); check("into summer time, 7:00 local", next_meal.state == iso(local(2027, 3, 28, 7, 0)));
  at(local(2027, 10, 30, 21, 0)); check("into winter time, 7:00 local", next_meal.state == iso(local(2027, 10, 31, 7, 0)));
  meal2_enabled.state = meal3_enabled.state = false; skip_next_meal.state = true; at(local(2026, 12, 29, 10, 0)); check("one meal a day, skipped: the day after", next_meal.state == iso(local(2026, 12, 31, 7, 0)));
  meal1_enabled.state = skip_next_meal.state = false; at(local_time.t); check("no meals enabled", next_meal.state.empty());
  stats = {}; at(local(2026, 12, 31, 12, 0)); stats[2] = 6; stats[3] = 600; stats[4] = 9000; portions_today_count = 6;
  at(local_time.t + 60); check("same day keeps the counters", portions_today.state == 6 && food_today.state == 60 && food_month.state == 900);
  at(local(2027, 1, 1, 0, 0)); check("new day and month reset them", portions_today.state == 0 && portions_today_count == 0 && food_today.state == 0 && food_month.state == 0);
  check("reminders count down", desiccant_left.state == 30 && !desiccant_due.state && cleaning_left.state == 14);
  at(local(2027, 1, 14, 13, 0)); check("cleaning due after 14 days", cleaning_due.state && !desiccant_due.state);
  desiccant_days.state = 0; at(local(2027, 3, 1, 0, 0)); check("0 days switches a reminder off", !desiccant_due.state && std::isnan(desiccant_left.state));
  auto before = stats; local_time.ok = false; local_time.t += 86400 * 40; roll_stats.execute(); check("no clock: nothing is reset", stats == before);
  local_time.ok = true;
  time_t first = local(2027, 10, 31, 1, 30) + 3600; // 2:30 comes twice that night
  auto serve = [](time_t t) { local_time.t = t; auto n = local_time.now(); return due() && n.hour == 2 && n.minute == 30; };
  check("2:30 is served the first time", serve(first));
  check("2:30 again an hour later is not", !serve(first + 3600));
  check("2:30 the next day is served", serve(first + 3600 + 86400));
  printf("%d failures\n", bad); return bad != 0;
}
