#include "GameClock.hpp"

#include <cstdint>
#include <cstdio>
#include <string>

namespace {

const int64_t kMinutesPerDay = 24 * 60;

int64_t wrapDay(int64_t m) {
  return ((m % kMinutesPerDay) + kMinutesPerDay) % kMinutesPerDay;
}

}  // namespace

GameClock::GameClock(int minutes, int limit)
    : total_(wrapDay(minutes)), limit_(-1) {
  if (limit != kNoLimit) {
    limit_ = wrapDay(limit);
    if (limit_ <= total_) {
      limit_ += kMinutesPerDay;  // the limit hour on the next day
    }
  }
}

int GameClock::minutes() const {
  return static_cast<int>(total_ % kMinutesPerDay);
}

int GameClock::advance(int minutes) {
  if (minutes <= 0) {
    return 0;
  }
  int64_t next = total_ + minutes;
  if (limit_ >= 0 && next > limit_) {
    next = limit_;
  }
  const int midnights =
      static_cast<int>(next / kMinutesPerDay - total_ / kMinutesPerDay);
  total_ = next;
  return midnights;
}

bool GameClock::atLimit() const { return limit_ >= 0 && total_ >= limit_; }

std::string GameClock::format() const {
  char buf[16];
  std::snprintf(buf, sizeof(buf), "%02d:%02d", minutes() / 60, minutes() % 60);
  return buf;
}
