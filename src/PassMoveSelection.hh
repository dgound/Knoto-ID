#ifndef KNOTOID_PASS_MOVE_SELECTION_HH
#define KNOTOID_PASS_MOVE_SELECTION_HH

#include "FrontierComplexity.hh"
#include "Random.hh"
#include "PolynomialDeadline.hh"

struct PassMoveSelection
{
  FrontierComplexity baseline,candidate;
  bool kept_candidate=false;
  bool baseline_evaluated=true;
};

inline std::ostream& operator<<(std::ostream& out,const PassMoveSelection& choice)
{
  if(!choice.baseline_evaluated)
    return out<<"candidate is crossing-free (optimal width 0); baseline comparison skipped";
  return out<<(choice.kept_candidate ? "candidate" : "baseline")
            <<"; peak width "<<choice.baseline.max_boundary<<" -> "<<choice.candidate.max_boundary
            <<"; log work "<<choice.baseline.log_work<<" -> "<<choice.candidate.log_work;
}

inline void finish_random_simplification(PlanarDiagram& diagram,bool passes,
                                      long moves_III,long unsuccessful_moves_III)
{
  if(moves_III>0)
    {
      diagram.simplify_with_random_reidemeister_moves_III(moves_III,unsuccessful_moves_III);
      if(passes) diagram.simplify_with_pass_moves_fast(); else diagram.simplify();
    }
}

inline void simplify_diagram_pipeline(PlanarDiagram& diagram,bool passes,
                                      long moves_III,long unsuccessful_moves_III)
{
  if(passes) diagram.simplify_with_pass_moves_fast(); else diagram.simplify();
  finish_random_simplification(diagram,passes,moves_III,unsuccessful_moves_III);
}

// Compare complete pipelines, since pass moves can change the random RIII
// trajectory. Both start with the same RNG state. Leave the global RNG at the
// ordinary pipeline's final state so selection cannot perturb later projections.
// Equal estimated costs keep the baseline; the low-level pass API stays raw.
// On small RIII-reduced baselines, also try passes AFTER ordinary reduction.
// This preserves the ordinary RIII trajectory as an alternative to the early
// pass pipeline. Bound this extra work independently of the input size: large
// residual diagrams must not pay for a second complete pass sweep.
namespace pass_selection_detail {
constexpr int late_pass_crossing_limit=256;
inline bool eligible(PlanarDiagram& d)
{
  const int n=d.get_nb_crossings(true);
  return n>=16 && n<=late_pass_crossing_limit;
}

// Preserve the pre-randomization pass result for lazy search. All work here
// is per call. Neither the optional searches nor scoring consume the RNG.
struct SearchSeeds {
  PlanarDiagram direct{false},original{false};
  bool ready=false,can_reorder=false;
  void expand(std::vector<PlanarDiagram>& out,const PolynomialDeadline& limit) const;
};
}
template<typename Cost=FrontierComplexity (*)(PlanarDiagram&)>
inline PassMoveSelection simplify_with_frontier_selection(
    PlanarDiagram& diagram,long moves_III,long unsuccessful_moves_III,
    Cost cost=diagram_frontier_complexity,
    std::vector<PlanarDiagram>* alternatives=nullptr,
    pass_selection_detail::SearchSeeds* seeds=nullptr)
{
  if(alternatives) alternatives->clear();
  if(seeds) *seeds=pass_selection_detail::SearchSeeds();
  PlanarDiagram candidate=diagram;
  PassMoveSelection selection;
#ifdef KNOTOID_WITH_KNOODLE
  if(diagram.is_cyclic() && !diagram.is_planar() && diagram.get_nb_crossings(true)>0)
    {
      candidate.simplify_with_pass_moves_fast();
      if(candidate.get_nb_crossings(true)==0)
        {
          // Zero crossings is a certificate of globally minimal frontier
          // complexity. Running a quadratic baseline/order comparison cannot
          // improve on it. No random moves are needed, so leave RNG untouched.
          selection.baseline_evaluated=false;
          selection.candidate=cost(candidate);
          selection.kept_candidate=true;
          diagram=candidate;
          return selection;
        }
      candidate=diagram;
    }
#endif
  const random_generator_type initial_rng=random_generator;
  diagram.simplify();
  // Reuse the RI/II fixed point. Do not rescan an unbounded raw projection
  // just to try different visit priorities on a small residual diagram.
  if(seeds && !diagram.is_cyclic() &&
     diagram.get_nb_crossings(true)<=2*pass_selection_detail::late_pass_crossing_limit)
    { seeds->original=diagram; seeds->can_reorder=true; }
  finish_random_simplification(diagram,false,moves_III,unsuccessful_moves_III);
  const random_generator_type baseline_rng=random_generator;
  selection.baseline=cost(diagram);
  selection.candidate=selection.baseline;
  // A crossing-free baseline already has zero frontier work.
  if(diagram.get_nb_crossings(true)==0) return selection;
  random_generator=initial_rng;
  try
    {
      using namespace pass_selection_detail;
      candidate.simplify_with_pass_moves_fast();
      if(seeds && !candidate.is_cyclic() && eligible(candidate))
        {
          seeds->direct=candidate;
          seeds->ready=true;
        }
      finish_random_simplification(candidate,true,moves_III,unsuccessful_moves_III);
      selection.candidate=cost(candidate);
      // An oversized ordinary diagram must not disable the endpoint-aware
      // order or separator retries on a smaller pass diagram.
      if(alternatives)
        {
          if(eligible(diagram)) alternatives->push_back(diagram);
          if(eligible(candidate)) alternatives->push_back(candidate);
        }
      if(moves_III>0 && candidate.get_nb_crossings(true)>0 &&
         diagram.get_nb_crossings(true)<=pass_selection_detail::late_pass_crossing_limit)
        {
          // Reuse the baseline already computed above; no second RIII run,
          // alternate shortest-path search or change to the protected engine.
          PlanarDiagram late=diagram;
          late.simplify_with_pass_moves_fast();
          const FrontierComplexity late_cost=cost(late);
          if(alternatives && eligible(late)) alternatives->push_back(late);
          const FrontierComplexity& incumbent=
            selection.candidate.improves_on(selection.baseline) ? selection.candidate : selection.baseline;
          // Keep an already-accepted early candidate unless BOTH estimates
          // improve. Conflicting scores and ties preserve the incumbent.
          if(late_cost.improves_on(incumbent))
            { candidate=late; selection.candidate=late_cost; }
        }
    }
  catch(...)
    { random_generator=baseline_rng; throw; }
  random_generator=baseline_rng;
  if(selection.candidate.improves_on(selection.baseline))
    { diagram=candidate; selection.kept_candidate=true; }
  if(alternatives && diagram.get_nb_crossings(true)<16) alternatives->clear();
  return selection;
}

#endif
