#ifndef KNOTOID_PLANAR_FRONTIER_HH
#define KNOTOID_PLANAR_FRONTIER_HH

#include "DecoratedFrontier.hh"
#include <algorithm>
#include <map>
#include <queue>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

// Mark the diagram arcs crossed by a dual path from the exterior face to the
// face containing the second endpoint. A smoothed circle is essential exactly
// when it separates these two faces.
inline std::set<int> frontier_marked_arcs(const std::vector<Crossing>& crossings,
                                          int source_region,int target_region)
{
  if(source_region<0||target_region<0)
    throw std::invalid_argument("Marked frontier regions must be nonnegative");
  if(source_region==target_region) return std::set<int>();

  typedef std::pair<int,int> FacePair;
  struct ArcIncidence
  {
    FacePair faces;
    int count;
    ArcIncidence(const FacePair& f):faces(f),count(1) {}
  };
  std::map<int,ArcIncidence> incidences;
  for(std::size_t c=0;c<crossings.size();++c)
    {
      const Crossing& stored=crossings[c];
      if(stored.arc0<0||stored.arc1<0||stored.arc2<0||stored.arc3<0) continue;
      Crossing crossing=stored; // get_region is not declared const.
      for(int k=0;k<4;++k)
        {
          const int arc=crossing.get_arc(k);
          const int first_face=crossing.get_region((k+3)%4,k);
          const int second_face=crossing.get_region(k,(k+1)%4);
          if(arc<0||first_face<0||second_face<0)
            throw std::logic_error("Invalid crossing incidence in planar frontier");
          const FacePair faces=std::minmax(first_face,second_face);
          std::map<int,ArcIncidence>::iterator found=incidences.find(arc);
          if(found==incidences.end()) incidences.insert(std::make_pair(arc,ArcIncidence(faces)));
          else
            {
              if(found->second.faces!=faces)
                throw std::logic_error("The two sides of a diagram arc disagree on adjacent regions");
              if(++found->second.count>2)
                throw std::logic_error("A diagram arc has more than two crossing incidences");
            }
        }
    }

  typedef std::pair<int,int> NeighborArc;
  std::map<int,std::vector<NeighborArc> > dual;
  for(std::map<int,ArcIncidence>::const_iterator it=incidences.begin();it!=incidences.end();++it)
    if(it->second.faces.first!=it->second.faces.second)
      {
        dual[it->second.faces.first].push_back(std::make_pair(it->second.faces.second,it->first));
        dual[it->second.faces.second].push_back(std::make_pair(it->second.faces.first,it->first));
      }

  std::queue<int> pending;
  std::map<int,int> parent_region,parent_arc;
  parent_region[source_region]=source_region;
  pending.push(source_region);
  while(!pending.empty()&&parent_region.find(target_region)==parent_region.end())
    {
      const int region=pending.front(); pending.pop();
      const std::vector<NeighborArc>& neighbors=dual[region];
      for(std::size_t i=0;i<neighbors.size();++i)
        if(parent_region.insert(std::make_pair(neighbors[i].first,region)).second)
          {
            parent_arc[neighbors[i].first]=neighbors[i].second;
            pending.push(neighbors[i].first);
          }
    }
  if(parent_region.find(target_region)==parent_region.end())
    throw std::runtime_error("Exterior and endpoint regions are disconnected in the diagram dual graph");

  std::set<int> marked;
  for(int region=target_region;region!=source_region;region=parent_region.find(region)->second)
    marked.insert(parent_arc.find(region)->second);
  return marked;
}

inline std::size_t frontier_variable_index(const std::vector<std::string>& variables,
                                           const std::string& name)
{
  std::vector<std::string>::const_iterator found=std::find(variables.begin(),variables.end(),name);
  if(found==variables.end())
    throw std::invalid_argument("Decorated frontier requires missing polynomial variable "+name);
  return static_cast<std::size_t>(found-variables.begin());
}

// Convert decorated state sums into the variable convention already used by
// PolynomialInvariant. `word` is the signed reduced cusp count and `loops` is
// the number of essential circles.
inline Polynomial assemble_decorated_frontier(
  const std::map<std::pair<int,int>,IntegerLaurent>& terms,
  const std::vector<std::string>& variables,bool cyclic,bool planar,bool arrow,int writhe)
{
  const std::vector<long> zero_exponents(variables.size(),0);
  Polynomial result=Polynomial::from_integer_laurent(IntegerLaurent(),variables,zero_exponents);
  // Polynomial sorts its variables. Resolve the fixed exponents in that
  // order once per group, then accumulate directly into the exact result.
  const auto ordered=result.get_variable_names();
  for(std::map<std::pair<int,int>,IntegerLaurent>::const_iterator it=terms.begin();it!=terms.end();++it)
    {
      IntegerLaurent value=it->second;
      if(value.empty()) continue;
      const int word=it->first.first;
      const int loops=it->first.second;
      if(loops<0) throw std::logic_error("Negative essential-loop count in decorated frontier");
      if(cyclic&&loops==0) value.divide_delta_exact();

      long writhe_shift=0;
      const long negative_writhe=-static_cast<long>(writhe);
      writhe_shift=IntegerLaurent::checked_add(writhe_shift,negative_writhe);
      writhe_shift=IntegerLaurent::checked_add(writhe_shift,negative_writhe);
      writhe_shift=IntegerLaurent::checked_add(writhe_shift,negative_writhe);
      value.shift(writhe_shift);
      if(writhe%2) value.negate();

      std::vector<long> exponents(variables.size(),0);
      if(!arrow||word==0||cyclic)
        {
          if(loops>0)
            exponents[frontier_variable_index(ordered,"v")]=loops;
        }
      else
        {
          const long long absolute_word=word<0?-static_cast<long long>(word):static_cast<long long>(word);
          if(absolute_word%2!=0)
            throw std::logic_error("Reduced decorated frontier cusp count is odd");
          const long pair_index=static_cast<long>(absolute_word/2);
          std::string variable;
          long exponent=1;
          if(planar&&loops>0)
            {
              variable=(word<0?"p":"q")+std::to_string(pair_index);
              exponent=loops;
            }
          else if(planar)
            variable=(word<0?"m":"w")+std::to_string(pair_index);
          else
            variable="L"+std::to_string(pair_index);
          exponents[frontier_variable_index(ordered,variable)]=exponent;
        }
      result.add_integer_laurent(value,std::move(exponents));
    }
  return result;
}

inline Polynomial decorated_planar_polynomial(
  const std::vector<Crossing>& crossings,const std::vector<std::string>& variables,
  bool cyclic,bool planar,bool arrow,int target_region,int writhe,
  std::size_t max_states,std::size_t max_coefficients,const PolynomialDeadline& deadline,
  FrontierStatistics& statistics)
{
  if(crossings.empty())
    return Polynomial::from_integer_laurent(IntegerLaurent(1),variables,
                                             std::vector<long>(variables.size(),0));
  std::set<int> marked_arcs;
  if(planar&&!cyclic)
    marked_arcs=frontier_marked_arcs(crossings,1,target_region);
  const std::map<std::pair<int,int>,IntegerLaurent> terms=decorated_frontier(
    crossings,cyclic,arrow,marked_arcs,max_states,max_coefficients,deadline,statistics);
  return assemble_decorated_frontier(terms,variables,cyclic,planar,arrow,writhe);
}

#endif
