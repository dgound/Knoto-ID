#ifndef KNOTOID_PASS_MOVE_EVALUATION_HH
#define KNOTOID_PASS_MOVE_EVALUATION_HH

#include "PassMoveSelection.hh"
#include "PolynomialInvariant.hh"

// Only the polynomial evaluator can compare actual smoothing states.
// Diagram-only callers and other invariants retain the structural guard.
class PassMoveEvaluation
{
  std::vector<PlanarDiagram> alternatives;
  pass_selection_detail::SearchSeeds seeds;
public:
  PassMoveSelection prepare(PlanarDiagram& diagram,long moves,long unsuccessful,
                            bool arrow,const std::string& method,
                            FrontierComplexity (*cost)(PlanarDiagram&)=diagram_frontier_complexity)
  {
    alternatives.clear();
    const bool adaptive=cost==diagram_frontier_complexity && !diagram.is_cyclic() &&
      (diagram.is_planar() || arrow) && (method=="auto" || method=="frontier");
    return simplify_with_frontier_selection(diagram,moves,unsuccessful,cost,
                                            adaptive ? &alternatives : nullptr,
                                            adaptive ? &seeds : nullptr);
  }

  bool pending() const { return !alternatives.empty(); }
  Polynomial evaluate(PlanarDiagram& diagram,bool arrow,const std::string& method,
                      time_t timeout,bool debug=false,FrontierRecovery recovery=nullptr);
};

#endif
