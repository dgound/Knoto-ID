#ifndef KNOTOID_KNOODLE_BACKEND_HH
#define KNOTOID_KNOODLE_BACKEND_HH
#include <vector>
// Four CCW arcs per crossing, incoming under-arc first. Closed knots only.
std::vector<int> knoodle_simplify_closed(const std::vector<int>& code);
#endif
