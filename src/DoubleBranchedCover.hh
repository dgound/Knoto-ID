// Double branched cover invariant for planar knotoids.
//
// C++ port of double_branched_cover/two_fold_py3.py (D. Goundaroulis et al.).
// Given the extended oriented Gauss code of a planar knotoid, this builds the
// double branched cover (a knot in a solid torus) and evaluates its Jones
// polynomial (in variables A and v).
//
// Input Gauss code (all three parts required):
//   gauss  : crossing sequence, positive = overpass, negative = underpass
//            (e.g. {1,-2,-1,2}). Arc labels are the positions 0..gauss.size().
//   signs  : sign per crossing (+1/-1), indexed by |label|-1 (e.g. {-1,-1}).
//   outer  : arc labels touching the outer region (e.g. {0,2,3}).

#ifndef DOUBLEBRANCHEDCOVER_HH
#define DOUBLEBRANCHEDCOVER_HH

#include <ctime>
#include <map>
#include "PassMoveSelection.hh"
#include "FrontierJones.hh"
#include <stdexcept>
#include <string>
#include <vector>
#include <Polynomial.hh>
#include <PlanarDiagram.hh>
#include "FrontierComplexity.hh"
#include "RecursiveStatistics.hh"

class DBCInputError : public std::runtime_error
{
public:
  using std::runtime_error::runtime_error;
};

// The double branched cover of a planar knotoid: a knot in a solid torus,
// described by its Gauss code plus the arcs bounding the two distinguished
// (outer / inner) regions of the annulus.
struct DBCLift
{
  std::vector<int> gauss;    // Gauss code of the lift
  std::vector<int> signs;    // crossing signs of the lift
  std::vector<int> outside;  // arc labels on the outer region boundary
  std::vector<int> inside;   // arc labels on the inner region boundary
  // Exact face IDs in the deterministically traced lifted PD. The arc vectors
  // remain for source compatibility and for manually constructed DBCLift data.
  int outside_region = -1;
  int inside_region = -1;
};

// Build the double branched cover ("gc_in_st" in the reference).
DBCLift double_branched_cover_lift(const std::vector<int> &gauss,
                                   const std::vector<int> &signs,
                                   const std::vector<int> &outer);

// Jones polynomial (in A and v) of a knot in a solid torus ("jones_poly_st").
// timeout (in seconds, 0 = no timeout) throws std::runtime_error if exceeded.
Polynomial solid_torus_jones_polynomial(const DBCLift &lift, time_t timeout = 0,
                                         const std::string &method = "default",
                                         RecursiveStatistics* statistics = nullptr);

// Full invariant from a planar knotoid's extended oriented Gauss code.
Polynomial double_branched_cover_polynomial(const std::vector<int> &gauss,
                                            const std::vector<int> &signs,
                                            const std::vector<int> &outer,
                                            time_t timeout = 0,
                                            const std::string &method = "default");

// Full invariant from a KnotoID planar PlanarDiagram (flag_planar == true).
Polynomial double_branched_cover_polynomial(PlanarDiagram &diagram, time_t timeout = 0,
                                            const std::string &method = "default");

// Optional recursive diagnostics, also retained when evaluation times out.
Polynomial double_branched_cover_polynomial(PlanarDiagram &diagram,time_t timeout,
    const std::string &method,RecursiveStatistics* statistics);

// Structural frontier cost of the actual lifted diagram (no polynomial work).
FrontierComplexity double_branched_cover_frontier_complexity(PlanarDiagram& diagram);

// One projection only. Keep the exact lifts scored during structural
// selection, including both distinguished face IDs, until evaluation.
class DBCPassEvaluation
{
  struct Entry { DBCLift lift; FrontierComplexity cost; };
  std::map<std::string,Entry> scored;
  std::vector<PlanarDiagram> alternatives;
  pass_selection_detail::SearchSeeds seeds;
public:
  PassMoveSelection prepare(PlanarDiagram& diagram,long moves,long unsuccessful);
  Polynomial evaluate(PlanarDiagram& diagram,time_t timeout,const std::string& method,
                      FrontierRecovery recovery=nullptr) const;
};

#endif
