/**
 * @file GameClock.hpp
 * @brief Time of day in the game, which can stop at a set hour.
 */
#ifndef GAMECLOCK_HPP_INCLUDED
#define GAMECLOCK_HPP_INCLUDED

#include <cstdint>
#include <string>

/** @brief Game start time: 17:30, riding in at sunset. */
const int kStartMinutes = 17 * 60 + 30;
/** @brief Hour the night ends (04:00); the clock stops there. */
const int kNightEndsMinutes = 4 * 60;
/** @brief Minutes "wait" skips. */
const int kWaitMinutes = 60;
/** @brief Pass as the limit for a clock that never stops. */
const int kNoLimit = -1;

/**
 * @brief A 24-hour clock that only moves forward. It stops at the first time
 * it reaches the limit hour after it starts (e.g. 04:00 the next morning).
 */
class GameClock {
 public:
  /**
   * @param minutes Start time, minutes since midnight (wrapped to 0..1439).
   * @param limit Minute of the day to stop at, or kNoLimit.
   */
  explicit GameClock(int minutes = kStartMinutes,
                     int limit = kNightEndsMinutes);

  /** @brief Minutes since midnight, 0..1439. */
  int minutes() const;

  /**
   * @brief Moves time forward, stopping at the limit (negative is ignored).
   * @return How many midnights were passed.
   */
  int advance(int minutes);

  /** @brief True once the clock has reached its limit. */
  bool atLimit() const;

  /** @brief "HH:MM", e.g. "17:30". */
  std::string format() const;

 private:
  int64_t total_;  // minutes since midnight of the starting day
  int64_t limit_;  // total_ value to stop at, or -1 for none
};

#endif  // GAMECLOCK_HPP_INCLUDED
