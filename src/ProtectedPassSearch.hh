// Deterministic alternatives for the exact open-diagram evaluators.
#ifndef KNOTOID_PROTECTED_PASS_SEARCH_HH
#define KNOTOID_PROTECTED_PASS_SEARCH_HH
#include "InPlacePassMoves.hh"
#include "PassMoveSelection.hh"
#include <memory>

namespace pass_moves_detail {
struct ProtectedPassSearch {
  using Engine=InPlacePassEngine;
  const PolynomialDeadline& limit;
  int trials=0,neutral_trials=0,deep_trials=0,duplicates=0;
  explicit ProtectedPassSearch(const PolynomialDeadline& clock):limit(clock) {}

  // Neutral RIII leaves visit identities, slots and signs fixed. Record the
  // oriented visit sequence and the exterior sectors, independent of face
  // numbering. A visited set is local to one fixed crossing count.
  static std::vector<int> key(const Engine& e) {
    std::vector<int> code;
    code.reserve(2*e.count);
    for(int v=e.first;v!=e.head;v=e.next[v]) {
      const int outer=e.planar ? (e.face[e.in(v)]==e.exterior())+
                                   2*(e.face[e.out(v)]==e.exterior()) : 0;
      code.push_back(4*v+outer);
    }
    return code;
  }

  static PlanarDiagram diagram(const Engine& e) {
    auto cr=e.export_diagram();
    PlanarDiagram d(cr,e.planar);
    if(d.is_cyclic() || !d.check()) throw std::logic_error("Invalid protected pass alternative");
    return d;
  }

  // Stop starting new searches after the first quarter of the shared clock.
  // The trial cap also applies to evaluations without a timeout.
  bool stop() const { return limit.used_fraction()>=0.25; }

  void explore(PlanarDiagram seed,std::vector<PlanarDiagram>& out) {
    if(seed.is_cyclic() || !pass_selection_detail::eligible(seed)) return;
    seed.create_regions();
    Engine e(seed.get_crossings(),false,seed.is_planar(),false,false);
    const int initial=e.count;
    // Inspect one neutral step followed by the ordinary strictly decreasing
    // simplifier. If that stalls, keep a bounded beam of neutral intermediate
    // diagrams for up to two more flips. Every speculative edit is isolated
    // in a copy. Only strict reductions restart the outer loop.
    constexpr int breadth=4,depth_limit=3;
    using Rank=std::pair<std::size_t,double>;
    using State=std::pair<Rank,Engine>;
    const int budget=2*initial;
    while(e.count>1 && trials<budget && !stop()) {
      std::set<std::vector<int>> seen;
      seen.insert(key(e));
      std::vector<State> layer;
      layer.emplace_back(Rank{},e);
      std::unique_ptr<Engine> best;
      int low=e.count;
      for(int depth=0;depth<depth_limit && low==e.count && !layer.empty();++depth) {
        std::vector<State> beam;
        for(const auto& parent:layer) {
          const auto& state=parent.second;
          for(int f=0;f<static_cast<int>(state.face_size.size());++f) {
            if(state.face_size[f]!=3 || state.forbidden(f)) continue;
            if(stop() || trials>=budget) break;
            Engine trial=state;
            if(!trial.triangle(f,true)) continue;
            ++trials;
            if(depth) ++deep_trials;
            if(trial.count==state.count) {
              ++neutral_trials;
              if(!seen.insert(key(trial)).second) { ++duplicates; continue; }
            }
            trial.simplify(&limit);
            if(limit.expired()) return;
            if(trial.count<low) {
              low=trial.count;
              best.reset(new Engine(std::move(trial)));
            } else if(low==e.count && depth+1<depth_limit) {
              const auto cost=frontier_complexity(trial.export_diagram(),false);
              const Rank rank{cost.max_boundary,cost.log_work};
              auto pos=std::upper_bound(beam.begin(),beam.end(),rank,
                [](const Rank& score,const State& entry){return score<entry.first;});
              if(pos!=beam.end() || beam.size()<breadth) {
                beam.emplace(pos,rank,std::move(trial));
                if(beam.size()>breadth) beam.pop_back();
              }
            }
          }
        }
        layer.swap(beam);
      }
      if(low==e.count) break;
      e=std::move(*best);
    }
    if(e.count<initial) out.push_back(diagram(e));
  }

  // Keep the parametrization, crossings and marked exterior fixed. Only the
  // order in which eligible visits enter the initial pass queue changes.
  void schedules(PlanarDiagram original,std::vector<PlanarDiagram>& out) {
    if(original.is_cyclic() || original.get_nb_crossings(true)<2 || stop()) return;
    original.create_regions();
    const auto cr=original.get_crossings();
    for(int mode=0;mode<3 && !stop();++mode) {
      Engine e(cr,false,original.is_planar());
      auto& q=e.pass_queue;
      if(mode==0) std::reverse(q.begin(),q.end());
      else std::stable_partition(q.begin(),q.end(),[&](const std::pair<int,std::uint64_t>& item) {
        return item.first%2==mode-1;
      });
      e.simplify(&limit);
      if(!limit.expired() && e.count<=pass_selection_detail::late_pass_crossing_limit)
        out.push_back(diagram(e));
    }
  }
};
} // namespace pass_moves_detail
#endif
