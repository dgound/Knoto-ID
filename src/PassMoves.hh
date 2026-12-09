// Pass rerouting for Knoto-ID. Distributed under the project's GPL-2.0-or-later.
// Algorithmic reference: Henrik Schumacher's Knoodle, PassSimplifier
// (88eae5389fcaba0314e87862f1f97c590cf82fda): hide a uniform over/under
// strand and search the dual graph for a shorter replacement. This is an
// independent implementation for Knoto-ID's oriented, single-component PD.
#ifndef KNOTOID_PASS_MOVES_HH
#define KNOTOID_PASS_MOVES_HH

#include "PlanarDiagram.hh"
#include "PassSearch.hh"
#include <numeric>

namespace pass_moves_detail {
struct UnionFind {
  std::vector<int> parent,rank;
  explicit UnionFind(int n) : parent(n),rank(n,0) { std::iota(parent.begin(),parent.end(),0); }
  int root(int a) { return parent[a]==a ? a : parent[a]=root(parent[a]); }
  void join(int a,int b)
  {
    a=root(a); b=root(b); if(a==b) return;
    if(rank[a]<rank[b]) std::swap(a,b);
    parent[b]=a; if(rank[a]==rank[b]) ++rank[a];
  }
};
struct Visit { int crossing, slot; };

// A union of closed faces is a disk precisely when it is a connected surface
// with one boundary component and Euler characteristic one. Reject pinches at
// vertices, endpoint-containing faces, and (in the plane) the exterior face.
// This deliberately conservative certificate is stronger than matching any
// polynomial: it supplies a support for an endpoint/infinity-avoiding isotopy.
inline bool disk_support(std::vector<Crossing>& cr, const std::vector<int>& left,
                         const std::vector<int>& right, const std::set<int>& faces,
                         bool planar, const std::vector<std::vector<int>>& face_arcs,
                         const std::vector<std::array<int,2>>& ends)
{
  if(planar && faces.count(1)) return false;
  // Enumerate the closed face union locally. The former implementation scanned
  // every crossing and arc and allocated diagram-sized union-finds per move.
  std::vector<int> edges,vertices,face_ids(faces.begin(),faces.end());
  for(int f:faces) edges.insert(edges.end(),face_arcs[f].begin(),face_arcs[f].end());
  std::sort(edges.begin(),edges.end());
  edges.erase(std::unique(edges.begin(),edges.end()),edges.end());
  for(int a:edges) { vertices.push_back(ends[a][0]); vertices.push_back(ends[a][1]); }
  std::sort(vertices.begin(),vertices.end());
  vertices.erase(std::unique(vertices.begin(),vertices.end()),vertices.end());
  if(static_cast<int>(vertices.size())-static_cast<int>(edges.size())+
     static_cast<int>(faces.size())!=1) return false;
  UnionFind boundary(static_cast<int>(vertices.size())),connected(static_cast<int>(faces.size()));
  std::vector<int> degree(vertices.size(),0);
  int boundary_edges=0,first_boundary=-1;
  for(int c:vertices) if(cr[c].arc1<0) return false;
  for(int a:edges)
    {
      const bool l=faces.count(left[a]),r=faces.count(right[a]);
      if(l && r)
        connected.join(std::lower_bound(face_ids.begin(),face_ids.end(),left[a])-face_ids.begin(),
                       std::lower_bound(face_ids.begin(),face_ids.end(),right[a])-face_ids.begin());
      if(l!=r)
        {
          const int x=std::lower_bound(vertices.begin(),vertices.end(),ends[a][0])-vertices.begin();
          const int y=std::lower_bound(vertices.begin(),vertices.end(),ends[a][1])-vertices.begin();
          ++degree[x]; ++degree[y]; boundary.join(x,y);
          ++boundary_edges; first_boundary=x;
        }
    }
  if(!boundary_edges) return false;
  const int boundary_root=boundary.root(first_boundary),face_root=connected.root(0);
  for(int i=0;i<static_cast<int>(vertices.size());++i)
    if(degree[i] && (degree[i]!=2 || boundary.root(i)!=boundary_root)) return false;
  for(int i=0;i<static_cast<int>(faces.size());++i)
    if(connected.root(i)!=face_root) return false;
  return true;
}

// Input has compact, traversal-ordered arc labels and up-to-date regions.
// Output is assembled simultaneously, so smoothing an old crossing cannot
// invalidate an arc that a replacement crossing still needs to reference.
inline bool shorten(std::vector<Crossing>& cr, bool cyclic, bool planar,
                    std::vector<Crossing>& result)
{
  const int n=static_cast<int>(cr.size())-(cyclic?0:2), visits_count=2*n;
  if(n<2) return false;
  const int arcs=visits_count+(cyclic?0:1);
  std::vector<Visit> visits(visits_count,Visit{-1,-1});
  std::vector<int> left(arcs,-1),right(arcs,-1);
  int max_region=0;
  std::set<int> protected_faces;
  if(planar) protected_faces.insert(1);
  for(int c=0;c<static_cast<int>(cr.size());++c)
    {
      if(cr[c].arc1<0)
        {
          protected_faces.insert(cr[c].region01);
          left[cr[c].arc0]=right[cr[c].arc0]=cr[c].region01;
          max_region=std::max(max_region,cr[c].region01);
          continue;
        }
      for(int p=0;p<4;++p)
        {
          max_region=std::max(max_region,cr[c].get_region(p,(p+1)%4));
          const int a=cr[c].get_arc(p),b=cr[c].get_arc((p+2)%4);
          if(b==(a+1)%arcs)
            {
              if(a>=visits_count || visits[a].crossing!=-1)
                throw std::logic_error("Pass moves: ambiguous oriented visit");
              visits[a]=Visit{c,p};
              left[a]=cr[c].get_region(p,(p+3)%4);
              right[a]=cr[c].get_region(p,(p+1)%4);
            }
        }
    }
  for(const Visit& v:visits)
    if(v.crossing<0) throw std::logic_error("Pass moves: missing oriented visit");
  for(int a=0;a<arcs;++a)
    if(left[a]<0 || right[a]<0) throw std::logic_error("Pass moves: missing arc face");

  // Break passes at protected faces, not just at endpoints themselves. Merely
  // refusing to cross endpoint arcs would still permit a forbidden endpoint
  // sweep. The disk certificate below also excludes enclosing a puncture.
  std::vector<bool> allowed(cr.size(),true);
  if(!cyclic || planar)
    for(int c=0;c<static_cast<int>(cr.size());++c)
      for(int p=0;p<4;++p)
        if(protected_faces.count(cr[c].get_region(p,(p+1)%4))) allowed[c]=false;

  std::vector<std::vector<int>> face_arcs(max_region+1);
  std::vector<std::array<int,2>> ends(arcs,std::array<int,2>{{-1,-1}});
  if(!cyclic || planar)
    {
      for(int a=0;a<arcs;++a)
        {
          face_arcs[left[a]].push_back(a);
          if(right[a]!=left[a]) face_arcs[right[a]].push_back(a);
        }
      for(int c=0;c<static_cast<int>(cr.size());++c)
        for(int p=0;p<(cr[c].arc1<0 ? 1 : 4);++p)
          {
            const int a=cr[c].get_arc(p);
            ends[a][ends[a][0]<0 ? 0 : 1]=c;
          }
    }
  PassSearch search(left,right,max_region+1,protected_faces,cyclic && !planar);
  for(int start=0;start<visits_count;++start)
    {
      const Visit initial=visits[start];
      if(!allowed[initial.crossing]) continue;
      const int parity=initial.slot%2; // odd = over, even = under
      const int previous=(start+visits_count-1)%visits_count;
      if((cyclic || start>0) && allowed[visits[previous].crossing] &&
         visits[previous].slot%2==parity) continue; // maximal run only
      int length=0;
      std::set<int> removed, support;
      while(length<visits_count && (cyclic || start+length<visits_count))
        {
          const Visit v=visits[(start+length)%visits_count];
          if(v.slot%2!=parity || !allowed[v.crossing] || removed.count(v.crossing)) break;
          removed.insert(v.crossing);
          for(int p=0;p<4;++p) support.insert(cr[v.crossing].get_region(p,(p+1)%4));
          ++length;
        }
      if(length<2) continue;
      // Endpoints themselves never belong to the moving strand.
      if(!cyclic && (start==0 || start+length==visits_count)) continue;
      std::vector<Step> path;
      if(!search.shortest(start,length,path)) continue;
      for(const Step& step:path) { support.insert(step.from); support.insert(step.to); }
      if((!cyclic || planar) && !disk_support(cr,left,right,support,planar,face_arcs,ends)) continue;

      std::vector<Crossing> nodes=cr;
      std::vector<Visit> moving;
      std::map<int,Visit> inserted;
      for(const Step& step:path)
        {
          const int c=static_cast<int>(nodes.size());
          nodes.push_back(Crossing());
          const bool left_to_right=step.from==left[step.arc];
          // CCW slots, with underpass in slots 0/2. Preserve orientation of
          // both the stationary strand and the newly routed strand.
          const int moving_slot=parity ? (left_to_right?3:1) : 0;
          const int stationary_slot=parity ? 0 : (left_to_right?1:3);
          moving.push_back(Visit{c,moving_slot});
          inserted.emplace(step.arc,Visit{c,stationary_slot});
        }
      std::vector<Visit> events;
      for(int a=0;a<visits_count;++a)
        {
          if(a==start) events.insert(events.end(),moving.begin(),moving.end());
          const auto it=inserted.find(a);
          if(it!=inserted.end()) events.push_back(it->second);
          if(!removed.count(visits[a].crossing)) events.push_back(visits[a]);
        }
      // Endpoint arcs are never crossed: their two sides are the same face.
      // Knoto-ID's one-crossing knot convention requires the under-visit first.
      if(cyclic && events.size()==2 && events[0].slot%2==1)
        std::swap(events[0],events[1]);
      const int new_arcs=static_cast<int>(events.size())+(cyclic?0:1);
      for(int i=0;i<static_cast<int>(events.size());++i)
        {
          const Visit v=events[i];
          nodes[v.crossing].set_arc(v.slot,i);
          nodes[v.crossing].set_arc((v.slot+2)%4,(i+1)%new_arcs);
        }
      result.clear();
      // Keep traversal order and put endpoints first/last: both the existing
      // RII simplifier and exhaustive smoothing depend on that convention.
      int tail=-1,head=-1;
      if(!cyclic)
        for(int c=0;c<static_cast<int>(cr.size());++c) if(cr[c].arc1<0)
          {
            if(cr[c].arc0==0) { tail=c; nodes[c].arc0=0; }
            else { head=c; nodes[c].arc0=new_arcs-1; }
          }
      if(tail>=0) result.push_back(nodes[tail]);
      std::set<int> emitted;
      for(const Visit& v:events)
        {
          if(emitted.insert(v.crossing).second) result.push_back(nodes[v.crossing]);
        }
      if(head>=0) result.push_back(nodes[head]);
      return true;
    }
  return false;
}
} // namespace pass_moves_detail
#endif
