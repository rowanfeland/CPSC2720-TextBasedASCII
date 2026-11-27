/**
 * @file TimeSource.hpp
 * @brief Where real (wall-clock) time comes from, so tests can fake it.
 */
#ifndef TIMESOURCE_HPP_INCLUDED
#define TIMESOURCE_HPP_INCLUDED

/** @brief A steadily increasing count of real seconds. */
class ITimeSource {
 public:
  virtual ~ITimeSource() {}

  /** @brief Seconds since some fixed moment; never goes backwards. */
  virtual double seconds() = 0;
};

/** @brief Real time from the system's steady clock. */
class SteadyTimeSource : public ITimeSource {
 public:
  /** @brief Seconds since an arbitrary fixed moment. */
  double seconds() override;
};

#endif  // TIMESOURCE_HPP_INCLUDED
