#ifndef KNOTOID_DECORATED_FRONTIER_HH
#define KNOTOID_DECORATED_FRONTIER_HH

#include "FrontierJones.hh"
#include "DecoratedOrder.hh"
#include "SeparatorOrder.hh"
#include "DecoratedStates.hh"

#include <array>
#include <cmath>
#include <map>
#include <set>
#include <type_traits>
#include <utility>
#include <vector>
#include <limits>
#include <ctime>

// Frontier smoothing states decorated with the information needed by the
// planar loop-arrow and annular (double-branched-cover) evaluations.
//
// The returned Laurent polynomials are unnormalized bracket contributions:
// every contractible closed component contributes delta=-A^2-A^-2. The first
// key coordinate is the signed length of the reduced open cusp word (zero for
// cyclic diagrams); the second is the number of marked-arc-odd closed loops.
// Normalization and the interpretation of these coordinates belong to the
// caller.
namespace decorated_frontier_detail
{
  inline long word_length(int word)
  {
    return word<0 ? -static_cast<long>(word) : static_cast<long>(word);
  }

  inline int encode_word(int first_sign,long length)
  {
    if(length==0) return 0;
    if(length>std::numeric_limits<int>::max())
      throw std::overflow_error("Decorated frontier cusp word is too long");
    return static_cast<int>(first_sign<0 ? -length : length);
  }

  // A reversed traversal reverses the word and changes every cusp sign. Since
  // reduced words alternate, only the parity of their length matters.
  inline int reverse_word(int word)
  {
    return (word_length(word)&1) ? -word : word;
  }

  // Concatenate two reduced alternating words, cancelling adjacent equal
  // letters. If the seam agrees, cancellation proceeds through the shorter
  // whole word; otherwise the two words remain alternating at the seam.
  inline int concatenate_words(int left,int right)
  {
    if(left==0) return right;
    if(right==0) return left;
    const long left_length=word_length(left);
    const long right_length=word_length(right);
    const int left_first=left<0 ? -1 : 1;
    const int right_first=right<0 ? -1 : 1;
    const int left_last=(left_length&1) ? left_first : -left_first;
    if(left_last!=right_first)
    {
      if(left_length>std::numeric_limits<int>::max()-right_length)
        throw std::overflow_error("Decorated frontier cusp word is too long");
      return encode_word(left_first,left_length+right_length);
    }
    const long cancelled=std::min(left_length,right_length);
    if(left_length>right_length)
      return encode_word(left_first,left_length-right_length);
    if(right_length>left_length)
    {
      const int residual_first=(cancelled&1) ? -right_first : right_first;
      return encode_word(residual_first,right_length-left_length);
    }
    return 0;
  }

  inline int cusp_letter(const Crossing& crossing,int from,int to,bool arrow)
  {
    if(!arrow) return 0;
    const bool from_incoming=crossing.get_arc(from)<crossing.get_arc((from+2)%4);
    const bool to_incoming=crossing.get_arc(to)<crossing.get_arc((to+2)%4);
    if(from_incoming!=to_incoming) return 0;
    return to==(from+1)%4 ? -1 : 1;
  }

  // Ports 0..3 belong to this crossing. Higher indices refer to the next
  // boundary, including both terminals. Each link is oriented away from its
  // port. Everything disjoint from these four ports survives both smoothings.
  struct Link { int to,word,parity; };
  using Ports=std::array<Link,4>;

  template<bool Annular=false,class BoundaryKey>
  inline void connect(Ports& ports,BoundaryKey& key,int from,int to,int word,int parity)
  {
    if(from<4) ports[from]={to,word,parity};
    else if(to>=4)
      {
        key[(Annular?1:2)*(from-4)]=2*(to-4)+parity;
        if(!Annular) key[2*(from-4)+1]=word;
      }
  }

  template<bool Annular=false,class BoundaryKey>
  inline void smooth(Ports& ports,BoundaryKey& key,int a,int b,int letter,
                     int& contractible,int& essential)
  {
    const Link left=ports[a],right=ports[b];
    if(left.to==b)
      {
        if(left.parity) ++essential;
        else ++contractible;
        return;
      }
    // Splice the two paths in traversal order. A remaining internal port
    // stores the link until the second splice exposes it or closes a circle.
    const int word=Annular ? 0 : concatenate_words(concatenate_words(reverse_word(left.word),letter),right.word);
    const int parity=left.parity^right.parity;
    connect<Annular>(ports,key,left.to,right.to,word,parity);
    connect<Annular>(ports,key,right.to,left.to,reverse_word(word),parity);
  }

  // After k smoothings all A exponents e have parity k. Store only
  // (e+k)/2, so A and A^-1 shift by 1 and 0, respectively. In these
  // coordinates delta shifts by +/-1. Charge only stored coefficient slots
  // to the frontier budget and expand once at the output boundary.
  inline IntegerLaurent expand_exponents(const IntegerLaurent& p,long steps)
  {
    IntegerLaurent result;
    if(p.empty()) return result;
    result.offset=IntegerLaurent::checked_add(IntegerLaurent::checked_add(p.offset,p.offset),-steps);
    result.coefficients.resize(2*p.coefficients.size()-1);
    for(std::size_t i=0;i<p.coefficients.size();++i)
      result.coefficients[2*i]=p.coefficients[i];
    return result;
  }
}

namespace decorated_frontier_detail
{
// A checkpoint contains only the exact boundary after a complete crossing.
// One serial evaluator can reuse workspace between advances. A checkpoint
// has no references into the workspace, even when changing candidates.
// Annular Jones states need only the partner and marked parity. The
// omitted cusp word is identically zero for a closed, non-arrow sweep.
template<class BoundaryKey,bool Annular=false>
struct SweepImpl
{
  static constexpr int stride=Annular ? 1 : 2;
  struct Workspace
  {
    StateLayer<BoundaryKey> next;
    LayerIndex<BoundaryKey> index;
  };
  using Result=std::map<std::pair<int,int>,IntegerLaurent>;
  std::vector<int> remaining,boundary;
  std::set<int> active;
  StateLayer<BoundaryKey> states;
  std::size_t current_coefficients=1,current_states=1;
  long steps=0;
  bool ordered=false;
  double work=0;
  std::vector<double> remaining_cost;
  double recent_states=1,recent_coefficients=1;

  // Estimate the mean cut change over the next four crossings. Toggling
  // incidences handles self-loops and leaves the two terminals untouched.
  double upcoming_width_change(const std::vector<Crossing>& crossings) const
  {
    if(!ordered || remaining.empty()) return 0;
    auto cut=active;
    const auto count=std::min<std::size_t>(4,remaining.size());
    double change=0;
    for(std::size_t i=0;i<count;++i)
      {
        const auto& c=crossings[remaining[remaining.size()-1-i]];
        for(int p=0;p<4;++p)
          if(!cut.erase(c.get_arc(p))) cut.insert(c.get_arc(p));
        change+=double(cut.size())-active.size();
      }
    return change/count;
  }

  // Install a complete alternate order on a fresh sweep only. The
  // original forecast describes different cuts and must not be reused.
  bool use_separator_order(const std::vector<Crossing>& crossings,
                           const PolynomialDeadline& deadline,std::size_t breadth=32,
                           const std::vector<int>* previous=nullptr)
  {
    if(remaining.size()!=static_cast<std::size_t>(steps))
      throw std::logic_error("Cannot reorder a partially evaluated sweep");
    auto plan=separator_order(crossings,remaining,deadline,breadth);
    if(plan.remaining.empty() || plan.remaining==remaining ||
       (previous && plan.remaining==*previous)) return false;
    remaining.swap(plan.remaining);
    remaining_cost.clear();
    work=plan.work;
    ordered=true;
    return true;
  }

  double tail_work() const { return remaining_cost.empty() ? 0 : remaining_cost[remaining.size()]; }

  // Avoid chasing a temporary peak near completion. Defer only with a
  // large structural disadvantage, or when both live states and storage
  // are climbing against a much steadier rival with a cheaper suffix.
  bool trailing(const SweepImpl& light,std::size_t prior,std::size_t slots,
                std::size_t their_prior,std::size_t their_slots,double ratio) const
  {
    if(!tail_work() || !light.tail_work()) return false;
    if(remaining.size()*2<=std::size_t(steps) || light.remaining.size()*2<=std::size_t(light.steps))
      return false;
    if(tail_work()>4*light.tail_work() && ratio>=0.75) return true;
    return tail_work()>1.25*light.tail_work() && ratio>1 &&
           current_states>1.5*prior && current_coefficients>1.5*slots &&
           current_states>1.5*recent_states &&
           light.current_states<=1.25*their_prior && light.current_coefficients<=1.5*their_slots;
  }

  static constexpr double trend_limit() { return 0.12; }

  double estimate(const std::vector<Crossing>& crossings,std::size_t transitions) const
  {
    const double left=remaining.size(),done=steps-left;
    // Bound the influence of fluctuating short-term measurements.
    const double growth=std::log2((1+current_states)/(1+recent_states))+
                        std::log2((1+current_coefficients)/(1+recent_coefficients));
    const double trend=0.03*upcoming_width_change(crossings)+0.02*growth;
    return (transitions/done+current_states)*left*std::sqrt(work)*
           (1+std::max(-trend_limit(),std::min(trend_limit(),trend)));
  }

  // A short tail can still be expensive if every layer carries many long
  // polynomials. Require both the ordering estimate and the projected
  // coefficient traffic to favor a parked checkpoint before switching late.
  bool cheaper_tail_than(const SweepImpl& leader,double priority,double leader_priority) const
  {
    return priority<leader_priority && work<leader.work &&
           double(current_coefficients)*remaining.size() <
           double(leader.current_coefficients)*leader.remaining.size();
  }

  SweepImpl(const std::vector<Crossing>& crossings,bool cyclic,
        const PolynomialDeadline& deadline,bool adaptive=false);
  bool advance(const std::vector<Crossing>& crossings,bool arrow,
               const std::set<int>& marked_arcs,std::size_t max_states,
               std::size_t max_coefficients,const PolynomialDeadline& deadline,
               FrontierStatistics& statistics,std::size_t stop_after,Workspace* workspace=nullptr);
  Result finish(bool cyclic) const;
};

using Sweep=SweepImpl<Key>;
using PackedSweep=SweepImpl<PackedKey>;

template<class BoundaryKey,bool Annular>
inline SweepImpl<BoundaryKey,Annular>::SweepImpl(const std::vector<Crossing>& crossings,bool cyclic,
                    const PolynomialDeadline& deadline,bool adaptive)
{
  if(Annular && !cyclic) throw std::logic_error("Annular keys require a closed diagram");
  std::vector<int> endpoints;
  std::map<int,int> incidence;
  for(std::size_t c=0;c<crossings.size();++c)
    {
      if(crossings[c].arc0<0) continue;
      if(crossings[c].arc1<0)
        {
          if(crossings[c].arc2>=0||crossings[c].arc3>=0)
            throw std::invalid_argument("Malformed decorated-frontier endpoint");
          endpoints.push_back(crossings[c].arc0);
        }
      else
        {
          for(int k=0;k<4;++k)
            if(crossings[c].get_arc(k)<0)
              throw std::invalid_argument("Malformed decorated-frontier crossing");
          remaining.push_back(static_cast<int>(c));
        }
      for(int k=0;k<4;++k)
        if(crossings[c].get_arc(k)>=0) ++incidence[crossings[c].get_arc(k)];
    }

  if((cyclic&&!endpoints.empty())||(!cyclic&&endpoints.size()!=2))
    throw std::invalid_argument("Decorated frontier requires a knot or one open component");
  for(std::map<int,int>::const_iterator it=incidence.begin();it!=incidence.end();++it)
    if(it->second!=2)
      throw std::invalid_argument("Invalid arc incidence for decorated frontier");
  if(remaining.empty()) return;
  if(std::is_same<BoundaryKey,PackedKey>::value && remaining.size()>packed_crossing_limit)
    throw std::logic_error("Diagram exceeds packed frontier bounds");

  std::sort(endpoints.begin(),endpoints.end());
  if(!cyclic&&endpoints[0]!=0)
    throw std::invalid_argument("Open decorated frontier expects endpoint arc 0 as the tail");

  // -2 is the tail terminal and -1 is the head terminal. Since the boundary
  // is sorted, the final open cusp word is read from boundary vertex 0 to 1.
  if(!cyclic)
    {
      active.insert(-2);
      active.insert(-1);
      active.insert(endpoints[0]);
      active.insert(endpoints[1]);
    }
  boundary.assign(active.begin(),active.end());
  BoundaryKey initial(boundary.size()*2,0);
  if(!cyclic)
    for(int i=0;i<2;++i)
      {
        const int terminal_arc=i==0 ? endpoints[0] : endpoints[1];
        const int terminal=i==0 ? -2 : -1;
        const int terminal_index=static_cast<int>(std::lower_bound(boundary.begin(),boundary.end(),terminal)-boundary.begin());
        const int arc_index=static_cast<int>(std::lower_bound(boundary.begin(),boundary.end(),terminal_arc)-boundary.begin());
        initial[2*terminal_index]=2*arc_index;
        initial[2*arc_index]=2*terminal_index;
      }

  states.width=initial.size();
  states.store(0,initial);
  states.terms.emplace_back();
  states.terms[0].emplace_back(0,Laurent(1));
  steps=static_cast<long>(remaining.size());
  ordered=order_crossings(crossings,remaining,cyclic,deadline,adaptive ? &work : nullptr,
                          adaptive ? &remaining_cost : nullptr);
}

template<class BoundaryKey,bool Annular>
inline bool SweepImpl<BoundaryKey,Annular>::advance(const std::vector<Crossing>& crossings,bool arrow,
                           const std::set<int>& marked_arcs,std::size_t max_states,
                           std::size_t max_coefficients,const PolynomialDeadline& deadline,
                           FrontierStatistics& statistics,std::size_t stop_after,Workspace* workspace)
{
  if(Annular && arrow) throw std::logic_error("Annular keys cannot store arrow words");
  // Invocation-local scratch survives states, smoothings and crossing steps.
  std::vector<int> remap,marked;
  Laurent scratch;
  BoundaryKey new_key;
  Workspace local_workspace;
  auto& next=(workspace ? *workspace : local_workspace).next;
  auto& index=(workspace ? *workspace : local_workspace).index;
  struct Connection { int first,second,arc; };
  std::vector<Connection> fixed_connections;
  std::vector<int> next_boundary,exposed;
  while(!remaining.empty())
    {
      if(deadline.expired())
        throw std::runtime_error("Decorated frontier: Timeout.");

      const std::size_t chosen=ordered ? remaining.size()-1 : frontier_next_crossing(crossings,remaining,active);
      const Crossing crossing=crossings[remaining[chosen]];
      remaining.erase(remaining.begin()+chosen);
      const int old_size=static_cast<int>(boundary.size());
      // Most boundaries are short. Keep logarithmic lookup for wide
      // diagrams and sparse arc labels, including large annular lifts.
      std::map<int,int> positions;
      if(old_size>48)
        for(int i=0;i<old_size;++i) positions.emplace(boundary[i],i);
      auto old_index=[&](int arc) {
        if(!positions.empty())
          {
            const auto it=positions.find(arc);
            return it==positions.end() ? old_size : it->second;
          }
        return static_cast<int>(std::find(boundary.begin(),boundary.end(),arc)-boundary.begin());
      };

      fixed_connections.clear();
      for(int k=0;k<4;++k)
        {
          const int arc=crossing.get_arc(k);
          const int old=old_index(arc);
          if(old!=old_size)
            {
              Connection edge={old,old_size+k,arc};
              fixed_connections.push_back(edge);
            }
          bool local=false;
          for(int j=0;j<4;++j)
            if(j!=k&&crossing.get_arc(j)==arc)
              {
                local=true;
                if(j<k)
                  {
                    Connection edge={old_size+j,old_size+k,arc};
                    fixed_connections.push_back(edge);
                  }
              }
          if(!local)
            {
              if(active.count(arc)) active.erase(arc);
              else active.insert(arc);
            }
        }

      // If exactly two old arcs leave and two fresh arcs enter, recycle
      // their slots. The other partners need no renumbering. Terminals
      // never leave and remain at indices 0 and 1 on open diagrams.
      const bool replace_pair=fixed_connections.size()==2 &&
        fixed_connections[0].first<old_size && fixed_connections[1].first<old_size;
      const bool fresh=fixed_connections.empty() ||
        (fixed_connections.size()==1 && fixed_connections[0].first<old_size);
      int outgoing=-1,other_outgoing=-1;
      if(replace_pair)
        {
          next_boundary=boundary;
          const int a=fixed_connections[0].second-old_size;
          const int b=fixed_connections[1].second-old_size;
          int count=0;
          for(int k=0;k<4;++k)
            if(k!=a && k!=b)
              next_boundary[fixed_connections[count++].first]=crossing.get_arc(k);
          if((a^b)&1)
            {
              outgoing=fixed_connections[0].first;
              other_outgoing=fixed_connections[1].first;
            }
        }
      else next_boundary.assign(active.begin(),active.end());
      exposed.clear();
      exposed.reserve(next_boundary.size());
      for(std::size_t i=0;i<next_boundary.size();++i)
        {
          const int arc=next_boundary[i];
          const int old=old_index(arc);
          if(old!=old_size) exposed.push_back(old);
          else
            {
              int port=0;
              while(port<4&&crossing.get_arc(port)!=arc) ++port;
              if(port==4) throw std::logic_error("Missing decorated-frontier port");
              exposed.push_back(old_size+port);
            }
        }

      statistics.max_boundary=std::max(statistics.max_boundary,
          std::max(boundary.size(),next_boundary.size()));
      index.reset(next,exposed.size()*stride,std::min(max_states,current_states*2));
      std::size_t next_coefficients=0,next_states=0;

      // Precompute the index permutation and the parity contribution of
      // each disappearing arc just once per crossing.
      Ports fixed{};
      remap.assign(old_size,-1);
      marked.assign(old_size,0);
      new_key.resize(exposed.size()*stride);
      for(std::size_t i=0;i<exposed.size();++i)
        {
          const int node=exposed[i],out=4+static_cast<int>(i);
          if(node<old_size) remap[node]=out;
          else fixed[node-old_size]={out,0,0};
        }
      for(const Connection& edge:fixed_connections)
        {
          const int port=edge.second-old_size;
          const int parity=marked_arcs.count(edge.arc)&1;
          if(edge.first<old_size)
            {
              remap[edge.first]=port;
              marked[edge.first]=parity;
            }
          else
            {
              const int other=edge.first-old_size;
              fixed[other]={port,0,parity};
              fixed[port]={other,0,parity};
            }
        }
      if(std::find(remap.begin(),remap.end(),-1)!=remap.end())
        throw std::logic_error("Missing decorated-frontier connection");
      const int smoothing_words[2][2]={
        {cusp_letter(crossing,0,1,arrow),cusp_letter(crossing,2,3,arrow)},
        {cusp_letter(crossing,0,3,arrow),cusp_letter(crossing,1,2,arrow)}};

      if(states.width!=static_cast<std::size_t>(stride*old_size))
        throw std::logic_error("Invalid decorated-frontier key size");
      for(std::size_t row=0;row<states.terms.size();++row)
        {
          auto& sources=states.terms[row];
          if(sources.empty()) continue;
          const auto* key=states.key(row);
          Ports base=fixed;
          if(replace_pair) std::copy_n(key,states.width,new_key.data());
          const int visits=replace_pair ? 2 : old_size;
          for(int j=0;j<visits;++j)
            {
              const int i=replace_pair ? fixed_connections[j].first : j;
              const int partner=key[stride*i]/2;
              const int word=Annular ? 0 : key[2*i+1];
              if(partner<0 || partner>=old_size || key[stride*partner]/2!=i ||
                 (!Annular && key[2*partner+1]!=reverse_word(word)) ||
                 ((key[stride*partner]^key[stride*i])&1))
                throw std::logic_error("Invalid decorated-frontier pairing");
              connect<Annular>(base,new_key,remap[i],remap[partner],word,
                      (key[stride*i]&1)^marked[i]^marked[partner]);
            }
          // A circle closure can give both smoothings the same boundary.
          // Reuse only a live indexed row, after exact key comparison.
          const auto none=std::numeric_limits<std::size_t>::max();
          auto sibling=none;
          for(int smoothing=0;smoothing<2;++smoothing)
            {
              ++statistics.transitions;
              if((statistics.transitions&1023)==0 && deadline.expired())
                throw std::runtime_error("Decorated frontier: Timeout.");
              int contractible=0,essential=0;
              Ports ports=base;
              smooth<Annular>(ports,new_key,0,smoothing?3:1,smoothing_words[smoothing][0],contractible,essential);
              smooth<Annular>(ports,new_key,smoothing?1:2,smoothing?2:3,smoothing_words[smoothing][1],contractible,essential);

              const int shift=1-smoothing;
              // With zero or one incoming arc, the new local pair(s)
              // identify the smoothing. With two adjacent incoming arcs
              // only the through smoothing can leave the outputs apart.
              // It is invertible: strip the fixed cusp letters and marked
              // parities. Such a row cannot merge or cancel in this layer.
              const bool unique=fresh ||
                (outgoing>=0 && new_key[stride*outgoing]/2!=other_outgoing);
              std::size_t destination;
              if(unique) destination=index.append_unique(next,new_key);
              else if(sibling!=none &&
                      (new_key.empty() || std::equal(new_key.begin(),new_key.end(),next.key(sibling))))
                destination=sibling;
              else destination=index.find_or_insert(next,new_key);
              auto& terms=next.terms[destination];
              for(auto& source:sources)
                {
                  const int winding=source.first+essential;
                  auto* target=terms.find_or_insert(winding);
                  if(target->second.empty())
                    {
                      if(next_states>=max_states)
                        throw FrontierLimit("Decorated frontier state budget exceeded");
                      statistics.peak_states=std::max(statistics.peak_states,++next_states);
                      // This is a fresh sum. Multiply directly in the target
                      // instead of constructing and copying a temporary.
                      if(smoothing) target->second=std::move(source.second);
                      else target->second.add_shifted(source.second,shift);
                      for(int circle=0;circle<contractible;++circle) target->second.multiply_delta();
                    }
                  else
                    {
                      next_coefficients-=target->second.size();
                      if(!smoothing && contractible) scratch=source.second;
                      auto& value=(!smoothing && contractible) ? scratch : source.second;
                      for(int circle=0;circle<contractible;++circle) value.multiply_delta();
                      target->second.add_shifted(value,shift);
                    }
                  auto& sum=target->second;
                  next_coefficients+=sum.size();
                  if(current_coefficients+next_coefficients>max_coefficients)
                    throw FrontierLimit("Decorated frontier coefficient budget exceeded");
                  if(sum.empty())
                    {
                      terms.erase(target);
                      --next_states;
                    }
                }
              if(terms.empty()) index.erase_empty(new_key,destination);
              else if(!unique) sibling=destination;
            }
          // Release the last untransferred buffers now, while the
          // following rows can still reuse them.
          sources.clear();
        }

      states.terms.finish_consumed();
      std::swap(states,next);
      boundary.swap(next_boundary);
      recent_states=0.75*recent_states+0.25*current_states;
      recent_coefficients=0.75*recent_coefficients+0.25*current_coefficients;
      current_coefficients=next_coefficients;
      current_states=next_states;
      if(statistics.transitions>=stop_after) break;
    }
  // Drop spare key blocks before the sweep is parked or assembled.
  states.trim();
  if(workspace) next.reset(0);
  return remaining.empty();
}

template<class BoundaryKey,bool Annular>
inline typename SweepImpl<BoundaryKey,Annular>::Result SweepImpl<BoundaryKey,Annular>::finish(bool cyclic) const
{
  if(!remaining.empty()) throw std::logic_error("Incomplete decorated frontier");
  Result result;
  if(!steps)
    {
      result[std::make_pair(0,0)]=IntegerLaurent(1);
      return result;
    }
  for(std::size_t row=0;row<states.terms.size();++row)
    {
      if(states.terms[row].empty()) continue;
      const auto* key=states.key(row);
      int cusp_word=0;
      if(cyclic)
        {
          if(states.width!=0)
            throw std::logic_error("Unexpected decorated frontier boundary for knot");
        }
      else
        {
          if(states.width!=4||key[0]/2!=1||key[2]/2!=0)
            throw std::logic_error("Unexpected decorated frontier boundary for open diagram");
          cusp_word=key[1];
        }
      for(const auto& term:states.terms[row])
        result[std::make_pair(cusp_word,term.first)].add_shifted(expand_exponents(term.second.dense(),steps),0);
    }
  return result;
}
} // namespace decorated_frontier_detail

template<bool Annular=false>
inline std::map<std::pair<int,int>,IntegerLaurent> decorated_frontier(
    const std::vector<Crossing>& crossings,bool cyclic,bool arrow,
    const std::set<int>& marked_arcs,std::size_t max_states,
    std::size_t max_coefficients,const PolynomialDeadline& deadline,
    FrontierStatistics& statistics)
{
  using namespace decorated_frontier_detail;
  auto run=[&](auto&& sweep) {
    statistics=FrontierStatistics();
    statistics.peak_states=1;
    const auto unlimited=std::numeric_limits<std::size_t>::max();
    try
      {
        sweep.advance(crossings,arrow,marked_arcs,max_states,max_coefficients,deadline,
                      statistics,unlimited);
      }
    catch(const FrontierLimit&)
      {
        if(!SeparatorOrder::eligible(sweep.steps)) throw;
        // Release the failed layer before allocating its replacement.
        // Statistics accumulate both attempts under the original limits.
        sweep.states.reset(0);
        using Engine=typename std::decay<decltype(sweep)>::type;
        sweep=Engine(crossings,cyclic,deadline);
        if(!sweep.use_separator_order(crossings,deadline)) throw;
        sweep.advance(crossings,arrow,marked_arcs,max_states,max_coefficients,deadline,
                      statistics,unlimited);
      }
    return sweep.finish(cyclic);
  };
  // A valid open diagram includes two endpoint records. Larger diagrams
  // retain the full-width representation, including large annular lifts.
  if(crossings.size()<=packed_crossing_limit+(cyclic ? 0 : 2))
    return run(SweepImpl<PackedKey,Annular>(crossings,cyclic,deadline));
  return run(SweepImpl<Key,Annular>(crossings,cyclic,deadline));
}

#endif
