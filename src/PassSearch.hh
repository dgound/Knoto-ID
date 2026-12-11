// Reusable implicit contracted-dual search. See PassMoves.hh for topology.
#ifndef KNOTOID_PASS_SEARCH_HH
#define KNOTOID_PASS_SEARCH_HH

#include <algorithm>
#include <array>
#include <vector>
#include <set>

namespace pass_moves_detail {
struct Step { int arc, from, to; };

// Original face incidence is built once per diagram, not once per candidate
// pass. A pass contracts only its own arcs; linked member lists let the search
// enumerate a merged face lazily. Epochs avoid clearing O(n) arrays per pass.
class PassSearch
{
  const std::vector<int>& left;
  const std::vector<int>& right;
  std::vector<Step> adjacency;
  std::vector<int> offsets;
  std::vector<int> stamp,parent,size,tail,next,hidden;
  std::array<std::vector<int>,2> seen,distance,previous;
  std::array<std::vector<Step>,2> via;
  std::array<std::vector<int>,2> front;
  std::vector<int> next_front;
  std::vector<Step> ordered_edges;
  bool bidirectional;
  int epoch=0;

  int root(int f)
  {
    if(stamp[f]!=epoch)
      {
        stamp[f]=epoch; parent[f]=tail[f]=f; size[f]=1; next[f]=-1;
        return f;
      }
    return parent[f]==f ? f : parent[f]=root(parent[f]);
  }
  void join(int a,int b)
  {
    a=root(a); b=root(b); if(a==b) return;
    if(size[a]<size[b]) std::swap(a,b);
    parent[b]=a; size[a]+=size[b]; next[tail[a]]=b; tail[a]=tail[b];
  }
public:
  PassSearch(const std::vector<int>& l,const std::vector<int>& r,int regions,
             const std::set<int>& forbidden,bool two_sided=true)
    :left(l),right(r),offsets(regions+1,0),stamp(regions,0),parent(regions),
     size(regions),tail(regions),next(regions),hidden(l.size(),0),bidirectional(two_sided)
  {
    for(int a=0;a<static_cast<int>(l.size());++a)
      if(l[a]!=r[a] && !forbidden.count(l[a]) && !forbidden.count(r[a]))
        {
          ++offsets[l[a]+1]; ++offsets[r[a]+1];
        }
    for(int f=1;f<=regions;++f) offsets[f]+=offsets[f-1];
    adjacency.resize(offsets.back());
    std::vector<int> cursor=offsets;
    for(int a=0;a<static_cast<int>(l.size());++a)
      if(l[a]!=r[a] && !forbidden.count(l[a]) && !forbidden.count(r[a]))
        {
          adjacency[cursor[l[a]]++]=Step{a,l[a],r[a]};
          adjacency[cursor[r[a]]++]=Step{a,r[a],l[a]};
        }
    for(int side=0;side<2;++side)
      {
        seen[side].assign(regions,0); distance[side].resize(regions);
        previous[side].resize(regions); via[side].resize(regions);
      }
  }

  bool shortest(int start,int length,std::vector<Step>& path)
  {
    // At most 2*n candidates use this object; valid compact arc labels fit int.
    ++epoch;
    const int arcs=static_cast<int>(left.size()),end=(start+length)%arcs;
    for(int j=0;j<=length;++j)
      {
        const int a=(start+j)%arcs;
        hidden[a]=epoch; join(left[a],right[a]);
      }
    const int source=root(left[start]),target=root(left[end]);
    path.clear();
    if(source==target) return true;
    front[0].assign(1,source); front[1].assign(1,target);
    seen[0][source]=seen[1][target]=epoch;
    distance[0][source]=distance[1][target]=0;
    if(!bidirectional)
      {
        // Preserve the original ascending-arc BFS tie break for decorated
        // diagrams. Equal-length routes can have different frontier costs.
        // Enumerate/sort only visited faces, never the whole contracted graph.
        std::size_t cursor=0;
        while(cursor<front[0].size() && seen[0][target]!=epoch)
          {
            const int f=front[0][cursor++];
            if(distance[0][f]+1>=length) continue;
            ordered_edges.clear();
            for(int member=f;member>=0;member=next[member])
              for(int e=offsets[member];e<offsets[member+1];++e)
                {
                  const Step& step=adjacency[e];
                  if(hidden[step.arc]!=epoch && root(step.to)!=f) ordered_edges.push_back(step);
                }
            if(next[f]>=0) // Each uncontracted face is already in arc order.
              std::sort(ordered_edges.begin(),ordered_edges.end(),
                        [](const Step& a,const Step& b){ return a.arc<b.arc; });
            for(const Step& step:ordered_edges)
              {
                const int to=root(step.to);
                if(seen[0][to]==epoch) continue;
                seen[0][to]=epoch; distance[0][to]=distance[0][f]+1;
                previous[0][to]=f; via[0][to]=step; front[0].push_back(to);
              }
          }
        if(seen[0][target]!=epoch) return false;
        for(int f=target;f!=source;f=previous[0][f]) path.push_back(via[0][f]);
        std::reverse(path.begin(),path.end());
        return true;
      }
    int meet=-1,best=length;
    while(!front[0].empty() && !front[1].empty())
      {
        // Each wave is a complete distance layer. Expanding the smaller wave
        // (Knoodle's default strategy) cannot skip a shorter meeting path.
        if(distance[0][front[0][0]]+distance[1][front[1][0]]+1>=length) break;
        const int side=front[0].size()<=front[1].size() ? 0 : 1,other=1-side;
        next_front.clear();
        for(int f:front[side])
          for(int member=f;member>=0;member=next[member])
            for(int e=offsets[member];e<offsets[member+1];++e)
              {
                const Step& step=adjacency[e];
                if(hidden[step.arc]==epoch) continue;
                const int to=root(step.to);
                if(to==f || seen[side][to]==epoch) continue;
                seen[side][to]=epoch;
                distance[side][to]=distance[side][f]+1;
                previous[side][to]=f; via[side][to]=step;
                next_front.push_back(to);
                if(seen[other][to]==epoch && distance[side][to]+distance[other][to]<best)
                  { meet=to; best=distance[side][to]+distance[other][to]; }
              }
        front[side].swap(next_front);
        if(meet>=0) break;
      }
    if(meet<0) return false;
    for(int f=meet;f!=source;f=previous[0][f]) path.push_back(via[0][f]);
    std::reverse(path.begin(),path.end());
    for(int f=meet;f!=target;f=previous[1][f])
      {
        const Step& step=via[1][f];
        path.push_back(Step{step.arc,step.to,step.from});
      }
    return true;
  }
};
}
#endif
