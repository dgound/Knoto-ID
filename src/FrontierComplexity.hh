#ifndef KNOTOID_FRONTIER_COMPLEXITY_HH
#define KNOTOID_FRONTIER_COMPLEXITY_HH

#include "PlanarDiagram.hh"
#include <cmath>
#include <limits>

// Shared with both exact frontier evaluators: stable ties use stored crossing
// order. Self-loops do not cross the cut.
inline std::size_t frontier_next_crossing(const std::vector<Crossing>& crossings,
                                         const std::vector<int>& remaining,
                                         const std::set<int>& active)
{
  std::size_t chosen=0;
  int best_width=std::numeric_limits<int>::max(),best_attached=-1;
  for(std::size_t candidate=0;candidate<remaining.size();++candidate)
    {
      const Crossing& crossing=crossings[remaining[candidate]];
      int width=static_cast<int>(active.size()),attached=0;
      for(int k=0;k<4;++k)
        {
          const int arc=crossing.get_arc(k);
          int multiplicity=0;
          for(int j=0;j<4;++j) if(crossing.get_arc(j)==arc) ++multiplicity;
          if(multiplicity==2) continue;
          if(active.count(arc)) { --width; ++attached; } else ++width;
        }
      if(width<best_width||(width==best_width&&attached>best_attached))
        { chosen=candidate; best_width=width; best_attached=attached; }
    }
  return chosen;
}

struct FrontierComplexity
{
  std::size_t max_boundary=0;
  // log(sum_i (i+1) Catalan(boundary_before_i/2)). This estimates pairing
  // work weighted by Laurent span growth. It is a structural heuristic, not
  // an actual state count or a bound for decorated (planar/arrow/annular) DP.
  double log_work=-std::numeric_limits<double>::infinity();
  // Deliberately require BOTH improvements. Equal peak widths can hide large
  // differences in actual state counts; retain the baseline when uncertain.
  bool improves_on(const FrontierComplexity& other) const
  { return max_boundary<other.max_boundary && log_work<other.log_work; }
};

inline FrontierComplexity frontier_complexity(const std::vector<Crossing>& crossings,bool cyclic)
{
  FrontierComplexity result;
  std::vector<int> remaining;
  std::set<int> active;
  if(!cyclic) { active.insert(-1); active.insert(-2); }
  for(std::size_t c=0;c<crossings.size();++c)
    if(crossings[c].arc0>=0)
      {
        if(crossings[c].arc1<0) active.insert(crossings[c].arc0);
        else remaining.push_back(c);
      }
  std::size_t step=0;
  while(!remaining.empty())
    {
      result.max_boundary=std::max(result.max_boundary,active.size());
      const double pairs=active.size()/2;
      const double term=std::log(static_cast<double>(++step))+
        std::lgamma(2*pairs+1)-std::lgamma(pairs+1)-std::lgamma(pairs+2);
      const double high=std::max(result.log_work,term),low=std::min(result.log_work,term);
      result.log_work=high+std::log1p(std::exp(low-high));
      const std::size_t chosen=frontier_next_crossing(crossings,remaining,active);
      const Crossing& crossing=crossings[remaining[chosen]];
      remaining.erase(remaining.begin()+chosen);
      for(int k=0;k<4;++k)
        {
          const int arc=crossing.get_arc(k);
          bool local=false;
          for(int j=0;j<4;++j) if(j!=k&&crossing.get_arc(j)==arc) local=true;
          if(!local) { if(active.count(arc)) active.erase(arc); else active.insert(arc); }
        }
      result.max_boundary=std::max(result.max_boundary,active.size());
    }
  return result;
}

inline FrontierComplexity diagram_frontier_complexity(PlanarDiagram& diagram)
{ return frontier_complexity(diagram.get_crossings(),diagram.is_cyclic()); }

#endif
