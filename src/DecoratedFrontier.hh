#ifndef KNOTOID_DECORATED_FRONTIER_HH
#define KNOTOID_DECORATED_FRONTIER_HH

#include "FrontierJones.hh"
#include "DecoratedOrder.hh"

#include <array>
#include <map>
#include <set>
#include <unordered_map>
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

  struct HalfEdge
  {
    int to;
    int edge;
    int word;
    int parity;
  };

  // Every transition vertex has degree one (exposed) or two (internal).
  // Retain insertion order: it fixes path orientation and cusp-word reduction.
  struct TransitionVertex
  {
    std::array<HalfEdge,2> edges;
    unsigned char count=0;
    void push_back(const HalfEdge& edge) {
      if(count==2) throw std::logic_error("Invalid decorated-frontier graph degree");
      edges[count++]=edge;
    }
    std::size_t size() const { return count; }
    const HalfEdge& operator[](std::size_t i) const { return edges[i]; }
  };

  inline void add_edge(std::vector<TransitionVertex>& graph,int& edge_count,
                       int from,int to,int word,int parity)
  {
    const int edge=edge_count++;
    HalfEdge forward={to,edge,word,parity&1};
    HalfEdge backward={from,edge,reverse_word(word),parity&1};
    graph[from].push_back(forward);
    graph[to].push_back(backward);
  }

  inline int cusp_letter(const Crossing& crossing,int from,int to,bool arrow)
  {
    if(!arrow) return 0;
    const bool from_incoming=crossing.get_arc(from)<crossing.get_arc((from+2)%4);
    const bool to_incoming=crossing.get_arc(to)<crossing.get_arc((to+2)%4);
    if(from_incoming!=to_incoming) return 0;
    return to==(from+1)%4 ? -1 : 1;
  }

  // Two integers per boundary port: (2*partner + marked parity, cusp word).
  typedef std::vector<int> Key;
  typedef std::map<int,IntegerLaurent> WindingTerms;
  typedef std::unordered_map<Key,WindingTerms,FrontierPairingHash> States;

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
// Transition scratch is never shared between diagrams or saved on a pause.
struct Sweep
{
  using Result=std::map<std::pair<int,int>,IntegerLaurent>;
  std::vector<int> remaining,boundary;
  std::set<int> active;
  States states;
  std::size_t current_coefficients=1,current_states=1;
  long steps=0;
  bool ordered=false;
  double work=0;

  Sweep(const std::vector<Crossing>& crossings,bool cyclic,
        const PolynomialDeadline& deadline,bool adaptive=false);
  bool advance(const std::vector<Crossing>& crossings,bool arrow,
               const std::set<int>& marked_arcs,std::size_t max_states,
               std::size_t max_coefficients,const PolynomialDeadline& deadline,
               FrontierStatistics& statistics,std::size_t stop_after);
  Result finish(bool cyclic) const;
};

inline Sweep::Sweep(const std::vector<Crossing>& crossings,bool cyclic,
                    const PolynomialDeadline& deadline,bool adaptive)
{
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
  Key initial(boundary.size()*2,0);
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

  states[initial][0]=IntegerLaurent(1);
  steps=static_cast<long>(remaining.size());
  ordered=order_crossings(crossings,remaining,cyclic,deadline,adaptive ? &work : nullptr);
}

inline bool Sweep::advance(const std::vector<Crossing>& crossings,bool arrow,
                           const std::set<int>& marked_arcs,std::size_t max_states,
                           std::size_t max_coefficients,const PolynomialDeadline& deadline,
                           FrontierStatistics& statistics,std::size_t stop_after)
{
  // Invocation-local scratch survives states, smoothings and crossing steps.
  std::vector<TransitionVertex> graph;
  std::vector<int> node_to_exposed;
  std::vector<char> visited;
  Key new_key;
  while(!remaining.empty())
    {
      if(deadline.expired())
        throw std::runtime_error("Decorated frontier: Timeout.");

      const std::size_t chosen=ordered ? remaining.size()-1 : frontier_next_crossing(crossings,remaining,active);

      const Crossing crossing=crossings[remaining[chosen]];
      remaining.erase(remaining.begin()+chosen);
      const int old_size=static_cast<int>(boundary.size());
      std::map<int,int> old_index;
      for(int i=0;i<old_size;++i) old_index[boundary[i]]=i;

      struct Connection { int first,second,arc,parity; };
      std::vector<Connection> fixed_connections;
      for(int k=0;k<4;++k)
        {
          const int arc=crossing.get_arc(k);
          std::map<int,int>::const_iterator old=old_index.find(arc);
          if(old!=old_index.end())
            {
              Connection edge={old->second,old_size+k,arc,0};
              fixed_connections.push_back(edge);
            }
          bool local=false;
          for(int j=0;j<4;++j)
            if(j!=k&&crossing.get_arc(j)==arc)
              {
                local=true;
                if(j<k)
                  {
                    Connection edge={old_size+j,old_size+k,arc,0};
                    fixed_connections.push_back(edge);
                  }
              }
          if(!local)
            {
              if(active.count(arc)) active.erase(arc);
              else active.insert(arc);
            }
        }

      std::vector<int> next_boundary(active.begin(),active.end());
      std::vector<int> exposed;
      exposed.reserve(next_boundary.size());
      for(std::size_t i=0;i<next_boundary.size();++i)
        {
          const int arc=next_boundary[i];
          std::map<int,int>::const_iterator old=old_index.find(arc);
          if(old!=old_index.end()) exposed.push_back(old->second);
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
      States next;
      next.reserve(std::min(max_states,states.size()*2));
      std::size_t next_coefficients=0,next_states=0;

      const int node_count=old_size+4;
      graph.resize(node_count); visited.resize(node_count);
      new_key.resize(exposed.size()*2);
      node_to_exposed.assign(node_count,-1);
      for(std::size_t i=0;i<exposed.size();++i)
        {
          if(exposed[i]<0||exposed[i]>=node_count||node_to_exposed[exposed[i]]>=0)
            throw std::logic_error("Invalid decorated-frontier exposed node");
          node_to_exposed[exposed[i]]=static_cast<int>(i);
        }
      for(Connection& connection:fixed_connections)
        connection.parity=marked_arcs.count(connection.arc)&1;
      const int smoothing_words[2][2]={
        {cusp_letter(crossing,0,1,arrow),cusp_letter(crossing,2,3,arrow)},
        {cusp_letter(crossing,0,3,arrow),cusp_letter(crossing,1,2,arrow)}};

      for(States::const_iterator state=states.begin();state!=states.end();++state)
        for(int smoothing=0;smoothing<2;++smoothing)
          {
            ++statistics.transitions;
            if((statistics.transitions&1023)==0&&deadline.expired())
              throw std::runtime_error("Decorated frontier: Timeout.");

            for(TransitionVertex& vertex:graph) vertex.count=0;
            int edge_count=0;
            const Key& old_key=state->first;
            if(old_key.size()!=static_cast<std::size_t>(2*old_size))
              throw std::logic_error("Invalid decorated-frontier key size");
            for(int i=0;i<old_size;++i)
              {
                const int partner=old_key[2*i]/2;
                if(partner<0||partner>=old_size||old_key[2*partner]/2!=i)
                  throw std::logic_error("Invalid decorated-frontier pairing");
                if(i<partner)
                  {
                    const int word=old_key[2*i+1];
                    if(old_key[2*partner+1]!=reverse_word(word)||
                       (old_key[2*i]&1)!=(old_key[2*partner]&1))
                      throw std::logic_error("Inconsistent decorated-frontier path data");
                    add_edge(graph,edge_count,i,partner,word,old_key[2*i]&1);
                  }
              }
            for(std::size_t i=0;i<fixed_connections.size();++i)
              add_edge(graph,edge_count,fixed_connections[i].first,
                       fixed_connections[i].second,0,
                       fixed_connections[i].parity);

            if(smoothing==0)
              {
                add_edge(graph,edge_count,old_size,old_size+1,
                         smoothing_words[0][0],0);
                add_edge(graph,edge_count,old_size+2,old_size+3,
                         smoothing_words[0][1],0);
              }
            else
              {
                add_edge(graph,edge_count,old_size,old_size+3,
                         smoothing_words[1][0],0);
                add_edge(graph,edge_count,old_size+1,old_size+2,
                         smoothing_words[1][1],0);
              }

            for(int node=0;node<node_count;++node)
              {
                const std::size_t expected=node_to_exposed[node]>=0 ? 1u : 2u;
                if(graph[node].size()!=expected)
                  throw std::logic_error("Invalid decorated-frontier graph degree");
              }

            std::fill(visited.begin(),visited.end(),false);
            int contractible=0,essential=0;
            for(std::size_t start_index=0;start_index<exposed.size();++start_index)
              {
                const int start=exposed[start_index];
                if(visited[start]) continue;
                int current=start,previous_edge=-1,word=0,parity=0;
                visited[current]=true;
                int finish_index=-1;
                while(true)
                  {
                    int chosen_half=-1;
                    for(std::size_t h=0;h<graph[current].size();++h)
                      if(graph[current][h].edge!=previous_edge)
                        { chosen_half=static_cast<int>(h); break; }
                    if(chosen_half<0)
                      throw std::logic_error("Broken decorated-frontier path");
                    const HalfEdge edge=graph[current][chosen_half];
                    word=concatenate_words(word,edge.word);
                    parity^=edge.parity;
                    previous_edge=edge.edge;
                    current=edge.to;
                    if(node_to_exposed[current]>=0)
                      {
                        finish_index=node_to_exposed[current];
                        if(current==start||visited[current])
                          throw std::logic_error("Decorated-frontier path returned to an exposed node");
                        visited[current]=true;
                        break;
                      }
                    if(visited[current])
                      throw std::logic_error("Decorated-frontier path entered a visited component");
                    visited[current]=true;
                  }
                if(finish_index<0||finish_index==static_cast<int>(start_index))
                  throw std::logic_error("Invalid decorated-frontier exposed path");
                new_key[2*start_index]=2*finish_index+parity;
                new_key[2*start_index+1]=word;
                new_key[2*finish_index]=2*static_cast<int>(start_index)+parity;
                new_key[2*finish_index+1]=reverse_word(word);
              }

            for(int start=0;start<node_count;++start)
              if(!visited[start])
                {
                  int current=start,previous_edge=-1,parity=0;
                  visited[current]=true;
                  bool closed=false;
                  while(true)
                    {
                      int chosen_half=-1;
                      for(std::size_t h=0;h<graph[current].size();++h)
                        if(graph[current][h].edge!=previous_edge)
                          { chosen_half=static_cast<int>(h); break; }
                      if(chosen_half<0)
                        throw std::logic_error("Broken decorated-frontier circle");
                      const HalfEdge edge=graph[current][chosen_half];
                      parity^=edge.parity;
                      previous_edge=edge.edge;
                      current=edge.to;
                      if(current==start) { closed=true; break; }
                      if(visited[current])
                        throw std::logic_error("Decorated-frontier cycle joined an existing component");
                      visited[current]=true;
                    }
                  if(!closed) throw std::logic_error("Unclosed decorated-frontier component");
                  if(parity) ++essential;
                  else ++contractible;
                }

            const int smoothing_shift=smoothing==0 ? 1 : 0;
            auto destination=next.find(new_key);
            if(destination==next.end())
              destination=next.emplace(new_key,WindingTerms()).first;
            auto& terms=destination->second;
            for(const auto& source:state->second)
              {
                auto target=terms.emplace(source.first+essential,IntegerLaurent());
                if(target.second)
                  {
                    if(next_states>=max_states)
                      throw FrontierLimit("Decorated frontier state budget exceeded");
                    statistics.peak_states=std::max(statistics.peak_states,++next_states);
                  }
                IntegerLaurent& sum=target.first->second;
                next_coefficients-=sum.coefficients.size();
                if(!contractible)
                  sum.add_shifted(source.second,smoothing_shift);
                else
                  {
                    IntegerLaurent contribution=source.second;
                    for(int circle=0;circle<contractible;++circle)
                      contribution.multiply_delta(1);
                    if(sum.empty())
                      {
                        contribution.shift(smoothing_shift);
                        sum=std::move(contribution);
                      }
                    else sum.add_shifted(contribution,smoothing_shift);
                  }
                next_coefficients+=sum.coefficients.size();
                if(current_coefficients+next_coefficients>max_coefficients)
                  throw FrontierLimit("Decorated frontier coefficient budget exceeded");
                if(sum.empty())
                  {
                    terms.erase(target.first);
                    --next_states;
                  }
              }
            if(terms.empty()) next.erase(destination);
          }

      states.swap(next);
      boundary.swap(next_boundary);
      current_coefficients=next_coefficients;
      current_states=next_states;
      if(statistics.transitions>=stop_after) break;
    }
  return remaining.empty();
}

inline Sweep::Result Sweep::finish(bool cyclic) const
{
  if(!remaining.empty()) throw std::logic_error("Incomplete decorated frontier");
  Result result;
  if(!steps)
    {
      result[std::make_pair(0,0)]=IntegerLaurent(1);
      return result;
    }
  for(States::const_iterator state=states.begin();state!=states.end();++state)
    {
      int cusp_word=0;
      if(cyclic)
        {
          if(!state->first.empty())
            throw std::logic_error("Unexpected decorated frontier boundary for knot");
        }
      else
        {
          if(state->first.size()!=4||state->first[0]/2!=1||state->first[2]/2!=0)
            throw std::logic_error("Unexpected decorated frontier boundary for open diagram");
          cusp_word=state->first[1];
        }
      for(WindingTerms::const_iterator q=state->second.begin();q!=state->second.end();++q)
        result[std::make_pair(cusp_word,q->first)].add_shifted(expand_exponents(q->second,steps),0);
    }
  return result;
}
} // namespace decorated_frontier_detail

inline std::map<std::pair<int,int>,IntegerLaurent> decorated_frontier(
    const std::vector<Crossing>& crossings,bool cyclic,bool arrow,
    const std::set<int>& marked_arcs,std::size_t max_states,
    std::size_t max_coefficients,const PolynomialDeadline& deadline,
    FrontierStatistics& statistics)
{
  decorated_frontier_detail::Sweep sweep(crossings,cyclic,deadline);
  statistics=FrontierStatistics();
  statistics.peak_states=1;
  sweep.advance(crossings,arrow,marked_arcs,max_states,max_coefficients,deadline,
                statistics,std::numeric_limits<std::size_t>::max());
  return sweep.finish(cyclic);
}

#endif
