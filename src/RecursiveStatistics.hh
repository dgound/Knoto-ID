#ifndef KNOTOID_RECURSIVE_STATISTICS_HH
#define KNOTOID_RECURSIVE_STATISTICS_HH
#include <cstdint>
struct RecursiveStatistics
{
  std::uint64_t nodes=0,leaves=0,type_I=0,type_II=0;
  // Reductions after at least one genuine skein branch, excluding the root.
  std::uint64_t interior_type_I=0,interior_type_II=0;
};
#endif
