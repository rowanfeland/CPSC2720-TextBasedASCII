#include "TimeSource.hpp"

#include <ctime>

double SteadyTimeSource::seconds() {
  timespec now;
  clock_gettime(CLOCK_MONOTONIC, &now);  // never jumps if the clock is changed
  return now.tv_sec + now.tv_nsec / 1e9;
}
