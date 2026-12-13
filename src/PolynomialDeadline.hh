#ifndef KNOTOID_POLYNOMIAL_DEADLINE_HH
#define KNOTOID_POLYNOMIAL_DEADLINE_HH

#include <chrono>
#include <ctime>

// One monotonic budget per evaluation, including any fallback. Compare
// elapsed durations to avoid overflowing a time_point for very long limits.
class PolynomialDeadline
{
public:
  using Clock=std::chrono::steady_clock;
  explicit PolynomialDeadline(time_t seconds=0,Clock::time_point start=Clock::now())
    : limit(seconds),started(start) {}

  double used_fraction() const
  {
    if(limit<=0) return 0;
    return std::chrono::duration<double>(Clock::now()-started).count()/limit;
  }

  bool expired() const
  {
    return limit>0 && std::chrono::duration_cast<std::chrono::seconds>(
      Clock::now()-started).count()>=limit;
  }

private:
  time_t limit;
  Clock::time_point started;
};

#endif
