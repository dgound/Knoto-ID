#ifndef KNOTOID_DECORATED_FRONTIER_HH
#define KNOTOID_DECORATED_FRONTIER_HH

#include "FrontierJones.hh"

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

  inline void add_edge(std::vector<std::vector<HalfEdge> >& graph,
                       std::vector<int>& edge_parity,
                       int from,int to,int word,int parity)
  {
    const int edge=static_cast<int>(edge_parity.size());
    edge_parity.push_back(parity&1);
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

  typedef std::vector<int> Key;
  typedef std::map<int,IntegerLaurent> WindingTerms;
  typedef std::unordered_map<Key,WindingTerms,FrontierPairingHash> States;

  inline std::size_t count_states(const States& states)
  {
    std::size_t count=0;
    for(States::const_iterator it=states.begin();it!=states.end();++it)
      count+=it->second.size();
    return count;
  }

  inline std::size_t count_coefficients(const States& states)
  {
    std::size_t count=0;
    for(States::const_iterator it=states.begin();it!=states.end();++it)
      for(WindingTerms::const_iterator q=it->second.begin();q!=it->second.end();++q)
        count+=q->second.coefficients.size();
    return count;
  }
}

inline std::map<std::pair<int,int>,IntegerLaurent> decorated_frontier(
    const std::vector<Crossing>& crossings,bool cyclic,bool arrow,
    const std::set<int>& marked_arcs,std::size_t max_states,
    std::size_t max_coefficients,time_t timeout,time_t started,
    FrontierStatistics& statistics)
{
  using namespace decorated_frontier_detail;
  typedef std::map<std::pair<int,int>,IntegerLaurent> Result;

  std::vector<int> remaining,endpoints;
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
  if(remaining.empty())
    {
      Result result;
      result[std::make_pair(0,0)]=IntegerLaurent(1);
      statistics=FrontierStatistics();
      statistics.peak_states=1;
      return result;
    }

  std::sort(endpoints.begin(),endpoints.end());
  if(!cyclic&&endpoints[0]!=0)
    throw std::invalid_argument("Open decorated frontier expects endpoint arc 0 as the tail");

  // -2 is the tail terminal and -1 is the head terminal. Since the boundary
  // is sorted, the final open cusp word is read from boundary vertex 0 to 1.
  std::set<int> active;
  if(!cyclic)
    {
      active.insert(-2);
      active.insert(-1);
      active.insert(endpoints[0]);
      active.insert(endpoints[1]);
    }
  std::vector<int> boundary(active.begin(),active.end());
  Key initial(boundary.size()*3,0);
  if(!cyclic)
    for(int i=0;i<2;++i)
      {
        const int terminal_arc=i==0 ? endpoints[0] : endpoints[1];
        const int terminal=i==0 ? -2 : -1;
        const int terminal_index=static_cast<int>(std::lower_bound(boundary.begin(),boundary.end(),terminal)-boundary.begin());
        const int arc_index=static_cast<int>(std::lower_bound(boundary.begin(),boundary.end(),terminal_arc)-boundary.begin());
        initial[3*terminal_index]=arc_index;
        initial[3*arc_index]=terminal_index;
      }

  States states;
  states[initial][0]=IntegerLaurent(1);
  statistics=FrontierStatistics();
  statistics.peak_states=1;
  std::size_t current_coefficients=1;
  std::size_t current_states=1;

  while(!remaining.empty())
    {
      if(timeout>0&&time(NULL)-started>=timeout)
        throw std::runtime_error("Decorated frontier: Timeout.");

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
              for(int j=0;j<4;++j)
                if(crossing.get_arc(j)==arc) ++multiplicity;
              if(multiplicity==2) continue;
              if(active.count(arc)) { --width; ++attached; }
              else ++width;
            }
          if(width<best_width||(width==best_width&&attached>best_attached))
            { chosen=candidate; best_width=width; best_attached=attached; }
        }

      const Crossing crossing=crossings[remaining[chosen]];
      remaining.erase(remaining.begin()+chosen);
      const int old_size=static_cast<int>(boundary.size());
      std::map<int,int> old_index;
      for(int i=0;i<old_size;++i) old_index[boundary[i]]=i;

      struct Connection { int first,second,arc; };
      std::vector<Connection> fixed_connections;
      for(int k=0;k<4;++k)
        {
          const int arc=crossing.get_arc(k);
          std::map<int,int>::const_iterator old=old_index.find(arc);
          if(old!=old_index.end())
            {
              Connection edge={old->second,old_size+k,arc};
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
      std::size_t next_coefficients=0,next_states=0;

      for(States::const_iterator state=states.begin();state!=states.end();++state)
        for(int smoothing=0;smoothing<2;++smoothing)
          {
            ++statistics.transitions;
            if((statistics.transitions&1023)==0&&timeout>0&&time(NULL)-started>=timeout)
              throw std::runtime_error("Decorated frontier: Timeout.");

            const int node_count=old_size+4;
            std::vector<std::vector<HalfEdge> > graph(node_count);
            std::vector<int> edge_parity;
            const Key& old_key=state->first;
            if(old_key.size()!=static_cast<std::size_t>(3*old_size))
              throw std::logic_error("Invalid decorated-frontier key size");
            for(int i=0;i<old_size;++i)
              {
                const int partner=old_key[3*i];
                if(partner<0||partner>=old_size||old_key[3*partner]!=i)
                  throw std::logic_error("Invalid decorated-frontier pairing");
                if(i<partner)
                  {
                    const int word=old_key[3*i+1];
                    if(old_key[3*partner+1]!=reverse_word(word)||
                       old_key[3*i+2]!=old_key[3*partner+2])
                      throw std::logic_error("Inconsistent decorated-frontier path data");
                    add_edge(graph,edge_parity,i,partner,word,old_key[3*i+2]);
                  }
              }
            for(std::size_t i=0;i<fixed_connections.size();++i)
              add_edge(graph,edge_parity,fixed_connections[i].first,
                       fixed_connections[i].second,0,
                       marked_arcs.count(fixed_connections[i].arc)&1);

            if(smoothing==0)
              {
                add_edge(graph,edge_parity,old_size,old_size+1,
                         cusp_letter(crossing,0,1,arrow),0);
                add_edge(graph,edge_parity,old_size+2,old_size+3,
                         cusp_letter(crossing,2,3,arrow),0);
              }
            else
              {
                add_edge(graph,edge_parity,old_size,old_size+3,
                         cusp_letter(crossing,0,3,arrow),0);
                add_edge(graph,edge_parity,old_size+1,old_size+2,
                         cusp_letter(crossing,1,2,arrow),0);
              }

            std::vector<int> node_to_exposed(node_count,-1);
            for(std::size_t i=0;i<exposed.size();++i)
              {
                if(exposed[i]<0||exposed[i]>=node_count||node_to_exposed[exposed[i]]>=0)
                  throw std::logic_error("Invalid decorated-frontier exposed node");
                node_to_exposed[exposed[i]]=static_cast<int>(i);
              }
            for(int node=0;node<node_count;++node)
              {
                const std::size_t expected=node_to_exposed[node]>=0 ? 1u : 2u;
                if(graph[node].size()!=expected)
                  throw std::logic_error("Invalid decorated-frontier graph degree");
              }

            Key new_key(exposed.size()*3,0);
            std::vector<char> visited(node_count,false);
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
                new_key[3*start_index]=finish_index;
                new_key[3*start_index+1]=word;
                new_key[3*start_index+2]=parity;
                new_key[3*finish_index]=static_cast<int>(start_index);
                new_key[3*finish_index+1]=reverse_word(word);
                new_key[3*finish_index+2]=parity;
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

            const int smoothing_shift=smoothing==0 ? 1 : -1;
            for(WindingTerms::const_iterator source=state->second.begin();
                source!=state->second.end();++source)
              {
                IntegerLaurent contribution=source->second;
                for(int circle=0;circle<contractible;++circle)
                  contribution.multiply_delta();
                contribution.shift(smoothing_shift);
                const int next_winding=source->first+essential;
                typename States::iterator destination=next.find(new_key);
                if(destination==next.end())
                  {
                    if(next_states>=max_states)
                      throw FrontierLimit("Decorated frontier state budget exceeded");
                    destination=next.emplace(new_key,WindingTerms()).first;
                  }
                WindingTerms::iterator target=destination->second.find(next_winding);
                if(target==destination->second.end())
                  {
                    if(next_states>=max_states)
                      throw FrontierLimit("Decorated frontier state budget exceeded");
                    target=destination->second.emplace(next_winding,IntegerLaurent()).first;
                    ++next_states;
                    statistics.peak_states=std::max(statistics.peak_states,next_states);
                  }
                next_coefficients-=target->second.coefficients.size();
                target->second.add_shifted(contribution,0);
                next_coefficients+=target->second.coefficients.size();
                if(current_coefficients+next_coefficients>max_coefficients)
                  throw FrontierLimit("Decorated frontier coefficient budget exceeded");
                if(target->second.empty())
                  {
                    destination->second.erase(target);
                    --next_states;
                    if(destination->second.empty()) next.erase(destination);
                  }
              }
          }

      states.swap(next);
      boundary.swap(next_boundary);
      current_coefficients=count_coefficients(states);
      current_states=count_states(states);
      if(current_coefficients>max_coefficients||current_states>max_states)
        throw FrontierLimit("Decorated frontier budget exceeded");
    }

  Result result;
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
          if(state->first.size()!=6||state->first[0]!=1||state->first[3]!=0)
            throw std::logic_error("Unexpected decorated frontier boundary for open diagram");
          cusp_word=state->first[1];
        }
      for(WindingTerms::const_iterator q=state->second.begin();q!=state->second.end();++q)
        result[std::make_pair(cusp_word,q->first)].add_shifted(q->second,0);
    }
  return result;
}

#endif
