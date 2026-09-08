#ifndef KNOTOID_FRONTIER_JONES_HH
#define KNOTOID_FRONTIER_JONES_HH

#include "PlanarDiagram.hh"
#include "IntegerLaurent.hh"
#include "RollbackUnionFind.hh"
#include <unordered_map>
#include <ctime>

struct FrontierStatistics
{
  std::size_t peak_states,max_boundary,transitions;
  FrontierStatistics():peak_states(0),max_boundary(0),transitions(0) {}
};

class FrontierLimit : public std::runtime_error
{
public:
  explicit FrontierLimit(const char* message):std::runtime_error(message) {}
};

struct FrontierPairingHash
{
  std::size_t operator()(const std::vector<int>& pairing) const
  {
    std::size_t hash=0;
    for(std::size_t i=0;i<pairing.size();++i) hash=hash*131+pairing[i]+1;
    return hash;
  }
};

// Exact bracket DP. The boundary consists of named cut arcs plus two permanent
// terminals for an open curve. The key records partners, not smoothing history.
// Every component hidden behind the boundary is a circle and has already
// contributed delta. This sufficiency argument applies on the sphere only;
// planar nesting and arrow cusps are deliberately outside this engine.
inline IntegerLaurent frontier_jones(const std::vector<Crossing>& crossings,bool cyclic,
                                    int writhe,std::size_t max_states,std::size_t max_coefficients,
                                    time_t timeout,time_t started,FrontierStatistics& statistics)
{
  typedef std::vector<int> Pairing;
  typedef std::unordered_map<Pairing,IntegerLaurent,FrontierPairingHash> States;
  std::vector<int> remaining,endpoints;
  std::map<int,int> incidence;
  for(std::size_t c=0;c<crossings.size();++c)
    {
      if(crossings[c].arc0<0) continue;
      if(crossings[c].arc1<0) endpoints.push_back(crossings[c].arc0);
      else remaining.push_back(c);
      for(int k=0;k<4;++k) if(crossings[c].get_arc(k)>=0) ++incidence[crossings[c].get_arc(k)];
    }
  if(remaining.empty()) return IntegerLaurent(1);
  if((cyclic&&!endpoints.empty())||(!cyclic&&endpoints.size()!=2))
    throw std::invalid_argument("Frontier engine requires a knot or one open component");
  for(std::map<int,int>::const_iterator it=incidence.begin();it!=incidence.end();++it)
    if(it->second!=2) throw std::invalid_argument("Invalid arc incidence for frontier engine");

  std::set<int> active;
  if(!cyclic) { active.insert(-1); active.insert(-2); active.insert(endpoints[0]); active.insert(endpoints[1]); }
  std::vector<int> boundary(active.begin(),active.end());
  Pairing initial(boundary.size(),-1);
  if(!cyclic)
    for(int i=0;i<2;++i)
      {
        int terminal=std::lower_bound(boundary.begin(),boundary.end(),-1-i)-boundary.begin();
        int arc=std::lower_bound(boundary.begin(),boundary.end(),endpoints[i])-boundary.begin();
        initial[terminal]=arc; initial[arc]=terminal;
      }
  States states;
  states[initial]=IntegerLaurent(1);
  statistics=FrontierStatistics(); statistics.peak_states=1;
  std::size_t current_coefficients=1;

  while(!remaining.empty())
    {
      if(timeout>0&&time(NULL)-started>=timeout) throw std::runtime_error("PolynomialInvariant: Timeout.");
      // Deterministic greedy order: minimize the next cut, then maximize the
      // number of incident arcs already attached to the processed tangle.
      std::size_t chosen=0;
      int best_width=std::numeric_limits<int>::max(),best_attached=-1;
      for(std::size_t candidate=0;candidate<remaining.size();++candidate)
        {
          const Crossing& crossing=crossings[remaining[candidate]];
          int width=active.size(),attached=0;
          for(int k=0;k<4;++k)
            {
              int arc=crossing.get_arc(k),multiplicity=0;
              for(int j=0;j<4;++j) if(crossing.get_arc(j)==arc) ++multiplicity;
              if(multiplicity==2) continue; // A self-loop never crosses this cut.
              if(active.count(arc)) { --width; ++attached; } else ++width;
            }
          if(width<best_width||(width==best_width&&attached>best_attached))
            { chosen=candidate; best_width=width; best_attached=attached; }
        }
      Crossing crossing=crossings[remaining[chosen]];
      remaining.erase(remaining.begin()+chosen);
      const int old_size=boundary.size();
      std::map<int,int> old_index;
      for(int i=0;i<old_size;++i) old_index[boundary[i]]=i;
      std::vector<std::pair<int,int> > fixed_connections;
      for(int k=0;k<4;++k)
        {
          int arc=crossing.get_arc(k);
          std::map<int,int>::const_iterator old=old_index.find(arc);
          if(old!=old_index.end()) fixed_connections.push_back(std::make_pair(old->second,old_size+k));
          bool local=false;
          for(int j=0;j<4;++j)
            if(j!=k&&crossing.get_arc(j)==arc)
              { local=true; if(j<k) fixed_connections.push_back(std::make_pair(old_size+j,old_size+k)); }
          if(!local)
            { if(active.count(arc)) active.erase(arc); else active.insert(arc); }
        }
      std::vector<int> next_boundary(active.begin(),active.end()),exposed;
      for(std::size_t i=0;i<next_boundary.size();++i)
        {
          int arc=next_boundary[i];
          std::map<int,int>::const_iterator old=old_index.find(arc);
          if(old!=old_index.end()) exposed.push_back(old->second);
          else
            {
              int k=0; while(k<4&&crossing.get_arc(k)!=arc) ++k;
              if(k==4) throw std::logic_error("Missing frontier port");
              exposed.push_back(old_size+k);
            }
        }
      statistics.max_boundary=std::max(statistics.max_boundary,std::max(boundary.size(),next_boundary.size()));
      States next;
      std::size_t next_coefficients=0;
      for(States::const_iterator state=states.begin();state!=states.end();++state)
        for(int smoothing=0;smoothing<2;++smoothing)
          {
            ++statistics.transitions;
            if((statistics.transitions&1023)==0&&timeout>0&&time(NULL)-started>=timeout)
              throw std::runtime_error("PolynomialInvariant: Timeout.");
            RollbackUnionFind components(old_size+4);
            for(int i=0;i<old_size;++i) if(i<state->first[i]) components.join(i,state->first[i]);
            for(std::size_t i=0;i<fixed_connections.size();++i)
              components.join(fixed_connections[i].first,fixed_connections[i].second);
            if(smoothing==0) { components.join(old_size,old_size+1); components.join(old_size+2,old_size+3); }
            else { components.join(old_size,old_size+3); components.join(old_size+1,old_size+2); }

            std::vector<int> first(old_size+4,-1),counts(old_size+4,0);
            Pairing pairing(exposed.size(),-1);
            for(std::size_t i=0;i<exposed.size();++i)
              {
                int root=components.find(exposed[i]);
                if(++counts[root]>2) throw std::logic_error("Invalid frontier connectivity");
                if(first[root]<0) first[root]=i;
                else { pairing[i]=first[root]; pairing[first[root]]=i; }
              }
            for(std::size_t i=0;i<pairing.size();++i)
              if(pairing[i]<0) throw std::logic_error("Unpaired frontier terminal");
            int circles=0;
            for(int i=0;i<old_size+4;++i)
              if(components.find(i)==i&&counts[i]==0) ++circles;
            // Normalized closed bracket uses delta^(circles-1). At the last
            // crossing at least one circle closes, so remove that factor here.
            if(cyclic&&remaining.empty())
              { if(circles<1) throw std::logic_error("Missing final circle"); --circles; }
            States::iterator destination=next.find(pairing);
            if(destination==next.end())
              {
                if(next.size()>=max_states) throw FrontierLimit("Frontier state budget exceeded");
                destination=next.emplace(pairing,IntegerLaurent()).first;
                statistics.peak_states=std::max(statistics.peak_states,next.size());
              }
            next_coefficients-=destination->second.coefficients.size();
            if(circles==0) destination->second.add_shifted(state->second,smoothing==0 ? 1 : -1);
            else
              {
                IntegerLaurent contribution=state->second;
                for(int circle=0;circle<circles;++circle) contribution.multiply_delta();
                destination->second.add_shifted(contribution,smoothing==0 ? 1 : -1);
              }
            next_coefficients+=destination->second.coefficients.size();
            if(current_coefficients+next_coefficients>max_coefficients)
              throw FrontierLimit("Frontier coefficient budget exceeded");
          }
      for(States::iterator state=next.begin();state!=next.end();)
        { if(state->second.empty()) state=next.erase(state); else ++state; }
      states.swap(next); boundary.swap(next_boundary); current_coefficients=next_coefficients;
    }
  if(states.empty()) return IntegerLaurent();
  if(states.size()!=1) throw std::logic_error("Unexpected final frontier states");
  IntegerLaurent result=states.begin()->second;
  result.shift(-3L*writhe);
  if(writhe%2) result.negate();
  return result;
}
#endif
