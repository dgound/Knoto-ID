#ifndef KNOTOID_PASS_MOVE_SELECTION_HH
#define KNOTOID_PASS_MOVE_SELECTION_HH

#include "FrontierComplexity.hh"
#include "Random.hh"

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

inline void simplify_diagram_pipeline(PlanarDiagram& diagram,bool passes,
                                      long moves_III,long unsuccessful_moves_III)
{
  if(passes) diagram.simplify_with_pass_moves_fast(); else diagram.simplify();
  if(moves_III>0)
    {
      diagram.simplify_with_random_reidemeister_moves_III(moves_III,unsuccessful_moves_III);
      if(passes) diagram.simplify_with_pass_moves_fast(); else diagram.simplify();
    }
}

// Compare complete pipelines, since pass moves can change the random RIII
// trajectory. Both start with the same RNG state. Leave the global RNG at the
// ordinary pipeline's final state so selection cannot perturb later projections.
// Equal estimated costs keep the baseline; the low-level pass API stays raw.
inline PassMoveSelection simplify_with_frontier_selection(
    PlanarDiagram& diagram,long moves_III,long unsuccessful_moves_III,
    FrontierComplexity (*cost)(PlanarDiagram&)=diagram_frontier_complexity)
{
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
  simplify_diagram_pipeline(diagram,false,moves_III,unsuccessful_moves_III);
  const random_generator_type baseline_rng=random_generator;
  selection.baseline=cost(diagram);
  selection.candidate=selection.baseline;
  // A crossing-free baseline already has zero frontier work.
  if(diagram.get_nb_crossings(true)==0) return selection;
  random_generator=initial_rng;
  try
    {
      simplify_diagram_pipeline(candidate,true,moves_III,unsuccessful_moves_III);
      selection.candidate=cost(candidate);
    }
  catch(...)
    { random_generator=baseline_rng; throw; }
  random_generator=baseline_rng;
  if(selection.candidate.improves_on(selection.baseline))
    { diagram=candidate; selection.kept_candidate=true; }
  return selection;
}

#endif
