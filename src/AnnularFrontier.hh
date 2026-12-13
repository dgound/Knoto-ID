#ifndef KNOTOID_ANNULAR_FRONTIER_HH
#define KNOTOID_ANNULAR_FRONTIER_HH

#include "Polynomial.hh"
#include "PlanarFrontier.hh"
#include <memory>

namespace annular_detail {
using namespace decorated_frontier_detail;

constexpr bool more_orders=true;
constexpr bool compact=true;
constexpr std::size_t state_cap=65536, slot_cap=4194304;

struct Input {
  std::vector<Crossing> crossings;
  std::set<int> marked;
  int writhe;
  std::size_t index;
  bool tried;
  const std::vector<int>* gauss;
};

struct Plan {
  const Input* input;
  std::vector<int> order;
  double cost;
};

// A fixed order is consumed from the back. Only the order changes, never
// the crossing IDs, the marked path or the paired annular boundaries.
// Opposite visits of the lifted Gauss walk are the two copies of the
// same base visit. build_cover_pd emits crossings in first-visit order.
// Group those copies in a proposed traversal, without identifying them.
inline std::vector<int> paired_order(const Input& input,const std::vector<int>& order) {
  const auto& gc=*input.gauss;
  const auto n=order.size();
  if(gc.size()!=2*n) return {};
  std::vector<int> id(n+1,-1),mate(n,-1);
  int count=0;
  for(int visit:gc) {
    auto label=std::size_t(std::abs(visit));
    if(!label || label>n) return {};
    if(id[label]<0) id[label]=count++;
  }
  for(std::size_t i=0;i<n;++i) {
    const int a=id[std::abs(gc[i])],b=id[std::abs(gc[2*n-1-i])];
    if(a==b || (mate[a]>=0 && mate[a]!=b) || (mate[b]>=0 && mate[b]!=a)) return {};
    mate[a]=b;
    mate[b]=a;
  }
  std::vector<bool> seen(n);
  std::vector<int> paired;
  for(auto it=order.rbegin();it!=order.rend();++it) {
    const int a=*it,b=mate[a];
    if(b<0) return {};
    if(seen[a]) continue;
    paired.push_back(a);
    paired.push_back(b);
    seen[a]=seen[b]=true;
  }
  return {paired.rbegin(),paired.rend()};
}

// Estimate coefficient traffic over the cuts of this exact permutation.
// Width is a scheduling hint only. The actual states carry marked parity.
inline Plan measure(const Input& input,std::vector<int> order) {
  std::set<int> active;
  double total=0;
  int step=0;
  for(auto it=order.rbegin();it!=order.rend();++it) {
    const auto& c=input.crossings[*it];
    for(int p=0;p<4;++p)
      if(!active.erase(c.get_arc(p))) active.insert(c.get_arc(p));
    total+=std::ldexp(double(++step),std::min(960,int(active.size())));
  }
  return {&input,std::move(order),std::log2(1+total)};
}

inline void plans(const Input& input,const PolynomialDeadline& limit,std::vector<Plan>& out) {
  const auto& cr=input.crossings;
  if(limit.expired()) throw std::runtime_error("DoubleBranchedCover: Timeout.");
  if(!SeparatorOrder::eligible(cr.size())) {
    if(!input.tried) out.push_back({&input,{},0});
    return;
  }
  Sweep original(cr,true,limit);
  auto regular=original.remaining;
  if(!original.ordered && more_orders) {
    // Materialize the same greedy order used by the unscored large sweep.
    auto pending=regular;
    std::set<int> cut;
    for(auto i=regular.rbegin();i!=regular.rend();++i) {
      auto pos=frontier_next_crossing(cr,pending,cut);
      *i=pending[pos];
      pending.erase(pending.begin()+pos);
      for(int p=0;p<4;++p)
        if(!cut.erase(cr[*i].get_arc(p))) cut.insert(cr[*i].get_arc(p));
    }
  }
  auto sep=separator_order(cr,original.remaining,limit);
  if(!more_orders) {
    if(!input.tried) out.push_back({&input,{},0});
    if(!input.tried && !sep.remaining.empty() && sep.remaining!=original.remaining)
      out.push_back({&input,std::move(sep.remaining),0});
    return;
  }
  std::set<std::vector<int>> seen;
  auto add=[&](const std::vector<int>& order,bool tried) {
    if(!order.empty() && seen.insert(order).second && !tried)
      out.push_back(measure(input,order));
  };
  add(regular,input.tried);
  add(sep.remaining,input.tried);
  auto wide=separator_order(cr,original.remaining,limit,128);
  if(wide.remaining.empty()) return;
  add(wide.remaining,false);
  add(paired_order(input,wide.remaining),false);
  std::reverse(wide.remaining.begin(),wide.remaining.end());
  add(wide.remaining,false);
}

// Park only completed layers. Every resume subtracts all parked states and
// coefficients from the shared caps. A candidate that loses storage to a
// checkpoint gets another chance alone with the original full allowance.
template<class KeyType>
bool schedule(const std::vector<Plan>& choices,const PolynomialDeadline& limit,
              Polynomial& result,std::size_t& winner) {
  using Engine=SweepImpl<KeyType,compact>;
  struct Trial {
    const Plan* plan;
    std::unique_ptr<Engine> engine;
    FrontierStatistics stats;
    double score;
  };
  typename Engine::Workspace scratch;
  std::vector<Trial> active;
  std::vector<const Plan*> deferred;
  std::size_t parked=0,slots=0;
  auto start=[&](const Plan& p) {
    if(limit.expired()) throw std::runtime_error("DoubleBranchedCover: Timeout.");
    std::unique_ptr<Engine> engine(new Engine(p.input->crossings,true,limit));
    if(!p.order.empty()) {
      engine->remaining=p.order;
      engine->ordered=true;
    }
    active.push_back({&p,std::move(engine),{},0});
    ++parked;
    ++slots;
  };
  auto advance=[&](Trial& t,std::size_t stop) {
    auto& e=*t.engine;
    const auto& d=*t.plan->input;
    parked-=e.current_states;
    slots-=e.current_coefficients;
    try {
      if(e.advance(d.crossings,false,d.marked,state_cap-parked,slot_cap-slots,limit,t.stats,stop,&scratch)) {
        result=assemble_decorated_frontier(e.finish(true),{"A","v"},true,true,false,d.writhe);
        if(limit.expired()) throw std::runtime_error("DoubleBranchedCover: Timeout.");
        winner=d.index;
        return true;
      }
      parked+=e.current_states;
      slots+=e.current_coefficients;
      const double done=e.steps-e.remaining.size();
      t.score=(t.stats.transitions/done + e.current_states + e.current_coefficients/16.0) *
              e.remaining.size() * (1+e.current_states/e.recent_states);
    } catch(const FrontierLimit&) {
      if(parked) deferred.push_back(t.plan);
      scratch.next.reset(0);
      t.engine.reset();
    }
    return false;
  };
  const auto unlimited=std::numeric_limits<std::size_t>::max();
  std::size_t next=0;
  while(next<choices.size() || !active.empty()) {
    while(next<choices.size() && active.size()<3 && parked<state_cap && slots<slot_cap) {
      start(choices[next++]);
      if(advance(active.back(),4096)) return true;
      if(!active.back().engine) active.pop_back();
    }
    if(active.empty()) break;
    auto best=std::min_element(active.begin(),active.end(),
        [](const Trial& a,const Trial& b){return a.score<b.score;});
    if(advance(*best,unlimited)) return true;
    active.erase(best);
  }
  for(auto p:deferred) {
    start(*p);
    if(advance(active.back(),unlimited)) return true;
    active.clear();
  }
  return false;
}

inline bool retry(const std::vector<Input>& inputs,const PolynomialDeadline& limit,
                  Polynomial& result,std::size_t& winner) {
  std::vector<Plan> choices;
  bool packed=true;
  for(const auto& input:inputs) {
    plans(input,limit,choices);
    if(input.crossings.size()>packed_crossing_limit) packed=false;
  }
  if(more_orders)
    std::stable_sort(choices.begin(),choices.end(),[](const Plan& a,const Plan& b) {
      return a.cost<b.cost;
    });
  return packed ? schedule<PackedKey>(choices,limit,result,winner)
                : schedule<Key>(choices,limit,result,winner);
}
}
#endif
