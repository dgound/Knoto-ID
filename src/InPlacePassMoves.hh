// Persistent oriented ribbon graph for protected pass moves.
// GPL-2.0-or-later; see PassMoves.hh for the algorithmic reference.
#ifndef KNOTOID_IN_PLACE_PASS_MOVES_HH
#define KNOTOID_IN_PLACE_PASS_MOVES_HH
#include "PassMoves.hh"
#include "PolynomialDeadline.hh"
#include "PassMoveDependencies.hh"
#include "PassMovePriorityQueue.hh"
#include <cstdint>
#include <limits>
#include <deque>

namespace pass_moves_detail {
// Stable crossing/visit IDs are recycled only between moves. An arc is named
// by its destination visit. Face boundaries survive until a move touches them;
// only those boundaries are detached and retraced. Compact PD labels exist only
// at the input/output boundary, never in the mutation/search loop.
class InPlacePassEngine {
  friend struct ProtectedPassSearch;
  struct Node { bool alive=false, endpoint=false; };
  bool cyclic,planar,debug,cache_enabled;
  int count=0,first=-1,tail=-1,head=-1,outside=-1;
  std::vector<Node> nodes;
  std::vector<int> twin,face,prev,next,slot,free_nodes,free_faces;
  std::vector<std::uint64_t> order;
  std::vector<int> face_head,face_size;
  // A face is already a cycle in the ribbon graph. Store only its first dart
  // and length; retain exactly the former boundary iteration order.
  struct BoundaryIterator {
    const InPlacePassEngine* engine; int dart,remaining;
    int operator*() const { return dart; }
    BoundaryIterator& operator++() { dart=engine->successor(dart); --remaining; return *this; }
    bool operator!=(const BoundaryIterator& other) const { return remaining!=other.remaining; }
  };
  struct BoundaryRange {
    const InPlacePassEngine* engine; int head,size;
    BoundaryIterator begin() const { return {engine,head,size}; }
    BoundaryIterator end() const { return {engine,-1,0}; }
  };
  BoundaryRange boundary(int f) const { return {this,face_head[f],face_size[f]}; }
  // Epoch workspaces: starting a search/certificate never clears the diagram.
  std::vector<int> stamp,parent,members,last,link,perimeter;
  std::array<std::vector<int>,2> bfs_seen,bfs_dist,bfs_prev;
  std::array<std::vector<Step>,2> bfs_via;
  std::vector<int> hidden,edge_stamp,vertex_index,face_index,vertices,cert_faces;
  int epoch=0,certificate_epoch=0,watch_epoch=0;
  std::vector<int> loop_stamp,loop_position,watch_prune_at;
  std::vector<unsigned char> queued;
  std::vector<std::uint64_t> queue_ticket;
  std::deque<std::pair<int,std::uint64_t>> pass_queue;
  bool scheduling_active=false,untracked_failures=false;
  std::array<std::vector<int>,2> fronts;
  std::vector<int> next_front;
  std::vector<Step> ordered_edges;
  // Face order survives queries and order relabeling. Only detached faces
  // lose their adjacency; arc sides are refreshed on both sides of a move.
  struct ArcSides { int left=-1,right=-1; bool blocked=false; };
  std::vector<ArcSides> arc_sides;
  std::vector<std::vector<int>> ordered_arcs;
  std::vector<int> retrace_seen;
  int retrace_epoch=0,support_epoch=0;
  std::vector<int> support_stamp;
  void refresh_arc(int a) {
    const int l=left(a),r=right(a);
    arc_sides[a]=ArcSides{l,r,l==r || forbidden(l) || forbidden(r)};
  }
  void prepare_search() {
    if(!arc_sides.empty()) return;
    const auto fcap=face_head.size();
    stamp.assign(fcap,0); parent.resize(fcap); members.resize(fcap); last.resize(fcap); link.resize(fcap);
    perimeter.resize(fcap);
    for(int side=0;side<2;++side) { bfs_seen[side].assign(fcap,0); bfs_dist[side].resize(fcap); bfs_prev[side].resize(fcap); bfs_via[side].resize(fcap); }
    hidden.assign(next.size(),0);
    arc_sides.resize(next.size()); ordered_arcs.resize(fcap);
    for(int f=0;f<static_cast<int>(face_head.size());++f) for(int d:boundary(f)) refresh_arc(arc(d));
  }
  const std::vector<int>& adjacency(int f) {
    auto& arcs=ordered_arcs[f];
    if(arcs.empty()) {
      arcs.reserve(face_size[f]);
      for(int d:boundary(f)) arcs.push_back(arc(d));
      std::sort(arcs.begin(),arcs.end(),[&](int a,int b){ return order[a]<order[b]; });
    }
    return arcs;
  }
  void begin_support() {
    if(support_stamp.empty()) support_stamp.assign(face_head.size(),0);
    ++support_epoch;
  }
  void add_support(int f,std::vector<int>& fs) {
    if(support_stamp[f]!=support_epoch) { support_stamp[f]=support_epoch; fs.push_back(f); }
  }
  static void order_support(std::vector<int>& fs) {
    // Preserve face retirement/reuse and therefore the existing move schedule.
    std::sort(fs.begin(),fs.end());
  }
  void enqueue(int v,bool local=true) {
    if(!scheduling_active || v<0 || endpoint(v) || !nodes[v/2].alive || queued[v]) return;
    queued[v]=true;
    const auto item=std::make_pair(v,++queue_ticket[v]);
    if(local) pass_queue.push_front(item); else pass_queue.push_back(item);
  }
  void enqueue_all() {
    ++stats.full_sweeps;
    if(first<0) return;
    int v=first;
    while(v!=head) { enqueue(v,false); v=next[v]; if(v==first) break; }
  }
  std::vector<int> watched_stamp,watched,cache_generation;
  std::vector<unsigned char> cache_valid;
  PassDependencies watchers;
  std::size_t subscriptions=0,subscription_limit=0;
  void invalidate_cache(int start) {
    if(cache_valid[start]) watchers.invalidate();
    cache_valid[start]=false;
  }
  void watch(int f) {
    if(watched_stamp[f]!=watch_epoch) { watched_stamp[f]=watch_epoch; watched.push_back(f); }
  }
  void watch_node(int c) {
    if(c<0 || !nodes[c].alive) return;
    for(int p=0;p<(nodes[c].endpoint?1:4);++p) watch(face[4*c+p]);
  }
  void cache_failure(int start) {
    // A failed search can inspect most of a diagram. Bound the total cache
    // storage linearly; uncached failures are simply searched again.
    if(!cache_enabled || subscriptions+watched.size()>subscription_limit) { untracked_failures=true; return; }
    cache_valid[start]=true;
    for(int f:watched) {
      // Keep the same pruning thresholds and insertion order as the vector
      // cache, while reclaiming whole blocks without copying retained lists.
      if(watchers.size(f)>=static_cast<std::size_t>(watch_prune_at[f])) {
        subscriptions-=watchers.prune_validated(f,[&](const std::pair<int,int>& item) {
          return cache_valid[item.first] && cache_generation[item.first]==item.second;
        });
        watch_prune_at[f]=std::max<std::size_t>(64,2*watchers.size(f));
      }
      watchers.append(f,{start,cache_generation[start]}); ++subscriptions;
    }
  }
  std::vector<int> work,exterior_work;
  PassMovePriorityQueue dirty;
  bool endpoint(int v) const { return nodes[v/2].endpoint; }
  bool live_dart(int d) const { return d>=0 && nodes[d/4].alive && (!nodes[d/4].endpoint || d%4==0); }
  int in(int v) const { return 4*(v/2)+slot[v]; }
  int out(int v) const { return endpoint(v)?in(v):4*(v/2)+(slot[v]+2)%4; }
  int successor(int d) const { return twin[nodes[d/4].endpoint?d:4*(d/4)+(d%4+3)%4]; }
  int arc(int d) const {
    int v=2*(d/4)+(d%2);
    return nodes[d/4].endpoint ? (v==tail?next[v]:v) : (d%4==slot[v]?v:next[v]);
  }
  int left(int v) const { return face[in(v)]; }
  int right(int v) const { return endpoint(v)?left(v):face[4*(v/2)+(slot[v]+1)%4]; }
  int exterior() const { return outside<0?-1:face[outside]; }
  bool forbidden(int f) const {
    return (planar && f==exterior()) || (!cyclic && (f==face[in(tail)] || f==face[in(head)]));
  }
  bool allowed(int c) const {
    if(c<0 || !nodes[c].alive || nodes[c].endpoint) return false;
    if(cyclic && !planar) return true;
    for(int p=0;p<4;++p) if(forbidden(face[4*c+p])) return false;
    return true;
  }
  void connect(int u,int v) { twin[out(u)]=in(v); twin[in(v)]=out(u); }
  void relabel() {
    ++stats.order_relabels;
    const std::uint64_t stride=std::numeric_limits<std::uint64_t>::max()/(2ULL*count+2);
    std::uint64_t key=stride;
    if(first<0) return;
    int v=first;
    do { order[v]=key; key+=stride; v=next[v]; } while(v>=0 && v!=first && v!=head);
    if(!cyclic) { order[tail]=0; order[head]=std::numeric_limits<std::uint64_t>::max(); }
    // Relabeling invalidates priority keys, but not the set of scheduled nodes.
    std::vector<int> pending;
    while(!dirty.empty()) pending.push_back(dirty.pop()); for(int c:pending) schedule(c);
  }
  std::uint64_t node_order(int c) const { return std::min(order[2*c],order[2*c+1]); }
  void schedule(int c) {
    if(c>=0 && nodes[c].alive && !nodes[c].endpoint) {
      dirty.insert(node_order(c),c);
      enqueue(2*c); enqueue(2*c+1);
    }
  }
  void insert_before(int v,int target) {
    int p=prev[target];
    std::uint64_t lo=(target==first && cyclic)?0:order[p];
    if(order[target]-lo<=1) { relabel(); lo=(target==first && cyclic)?0:order[p]; }
    order[v]=lo+(order[target]-lo)/2;
    prev[v]=p; next[v]=target; next[p]=v; prev[target]=v;
    connect(p,v); connect(v,target);
    if(target==first) first=v;
  }
  void unlink(int v) {
    int p=prev[v],q=next[v];
    if(q==v) { first=-1; }
    else { next[p]=q; prev[q]=p; connect(p,q); if(first==v) first=q; }
    prev[v]=next[v]=-1;
  }
  void erase_node(int c) {
    dirty.erase(c);
    for(int v:{2*c,2*c+1}) { invalidate_cache(v); ++cache_generation[v]; queued[v]=false; }
    unlink(2*c); unlink(2*c+1);
    nodes[c].alive=false; free_nodes.push_back(c); --count;
  }
  void corners(int c,std::vector<int>& fs) {
    for(int p=0;p<(nodes[c].endpoint?1:4);++p) add_support(face[4*c+p],fs);
  }
  void detach(const std::vector<int>& fs) {
    work.clear(); exterior_work.clear();
    const int ext=exterior();
    for(int f:fs) {
      if(f<0 || face_size[f]==0) throw std::logic_error("In-place pass: invalid touched face");
      if(!ordered_arcs.empty()) {
        if(ordered_arcs[f].capacity()>64) std::vector<int>().swap(ordered_arcs[f]);
        else ordered_arcs[f].clear();
      }
      watchers.each(f,[&](const std::pair<int,int>& item) {
        if(cache_generation[item.first]==item.second) {
          invalidate_cache(item.first); enqueue(item.first);
        }
      });
      watch_prune_at[f]=64;
      subscriptions-=watchers.size(f); watchers.clear(f);
      for(int d:boundary(f)) { work.push_back(d); face[d]=-1; }
      if(planar && f==ext) for(int d:boundary(f)) exterior_work.push_back(d);
      face_head[f]=-1; face_size[f]=0;
      free_faces.push_back(f);
    }
  }
  void retrace() {
    ++retrace_epoch;
    for(int start:work) if(live_dart(start) && face[start]<0) {
      if(free_faces.empty()) throw std::logic_error("In-place pass: exhausted face slots");
      int f=free_faces.back(); free_faces.pop_back();
      int d=start; face_head[f]=start; face_size[f]=0;
      do {
        if(!live_dart(d) || face[d]>=0) throw std::logic_error("In-place pass: incomplete face support");
        face[d]=f; ++face_size[f]; ++stats.retraced_darts;
        // A protected face can grow at a remote corner. This can split a
        // formerly uniform allowed run, creating a new start at the next
        // crossing even when that crossing's own faces did not change.
        if(scheduling_active && retrace_seen[d/4]!=retrace_epoch) {
          // Preserve the first encounter and its queue order. No queue entry
          // is consumed during retracing, so later corners add no new work.
          retrace_seen[d/4]=retrace_epoch;
          for(int p=0;p<(nodes[d/4].endpoint?1:2);++p) {
            int v=2*(d/4)+p;
            enqueue(v); enqueue(prev[v]); enqueue(next[v]);
          }
        }
        d=successor(d);
      } while(d!=start);
    }
    if(planar && !live_dart(outside)) {
      outside=-1;
      for(int d:exterior_work) if(live_dart(d)) { outside=d; break; }
      if(outside<0 && count>0) throw std::logic_error("In-place pass: lost exterior marker");
    }
    if(!arc_sides.empty()) for(int d:work) if(live_dart(d)) refresh_arc(arc(d));
    if(debug) audit();
  }
  void touch(int f) {
    if(stamp[f]==epoch) return;
    watch(f);
    stamp[f]=epoch; parent[f]=members[f]=last[f]=f; link[f]=-1; perimeter[f]=face_size[f];
  }
  int root(int f) {
    touch(f); int r=f; while(parent[r]!=r) r=parent[r];
    while(parent[f]!=f) { int p=parent[f]; parent[f]=r; f=p; } return r;
  }
  void join(int a,int b) {
    a=root(a); b=root(b); if(a==b) return;
    parent[b]=a; link[last[a]]=members[b]; last[a]=last[b]; perimeter[a]+=perimeter[b];
  }
  bool bidirectional(int source,int target,int limit,std::vector<Step>& path) {
    fronts[0].assign(1,source); fronts[1].assign(1,target);
    bfs_seen[0][source]=bfs_seen[1][target]=epoch;
    bfs_dist[0][source]=bfs_dist[1][target]=0;
    std::uint64_t weight[2]={static_cast<std::uint64_t>(perimeter[source]),static_cast<std::uint64_t>(perimeter[target])};
    int meet=-1,best=limit;
    while(!fronts[0].empty() && !fronts[1].empty()) {
      if(bfs_dist[0][fronts[0][0]]+bfs_dist[1][fronts[1][0]]+1>=limit) break;
      int side=weight[0]<=weight[1]?0:1,other=1-side;
      next_front.clear(); weight[side]=0;
      for(int r:fronts[side]) {
        auto visit=[&](const Step& step,int q) {
          if(bfs_seen[side][q]==epoch) return;
          bfs_seen[side][q]=epoch; bfs_dist[side][q]=bfs_dist[side][r]+1;
          bfs_prev[side][q]=r; bfs_via[side][q]=step;
          next_front.push_back(q); weight[side]+=perimeter[q];
          if(bfs_seen[other][q]==epoch && bfs_dist[side][q]+bfs_dist[other][q]<best) {
            best=bfs_dist[side][q]+bfs_dist[other][q]; meet=q;
          }
        };
        if(link[members[r]]<0) {
          // Most expanded components are a single unchanged face. Scan its
          // persistent ordered adjacency directly, without a per-query sort.
          const int f=members[r];
          for(int a:adjacency(f)) {
            if(hidden[a]==epoch) continue;
            const auto& e=arc_sides[a];
            const int to=e.left==f?e.right:e.left;
            // This face was watched when its component was touched. root()
            // watches the opposite face on first use; blocked edges still
            // need that dependency even though they never enter the search.
            if(e.blocked) { watch(to); continue; }
            const int q=root(to);
            if(q!=r) visit(Step{a,f,to},q);
          }
        } else {
          // Contracted components combine several faces. Keep precisely the
          // existing global arc tie-break for the selected shortest route.
          ordered_edges.clear();
          for(int f=members[r];f>=0;f=link[f]) for(int a:adjacency(f)) {
            if(hidden[a]==epoch) continue;
            const auto& e=arc_sides[a];
            const int to=e.left==f?e.right:e.left;
            if(e.blocked) { watch(to); continue; }
            const int q=root(to);
            if(q!=r && bfs_seen[side][q]!=epoch) ordered_edges.push_back(Step{a,f,to});
          }
          std::sort(ordered_edges.begin(),ordered_edges.end(),[&](const Step& a,const Step& b){ return order[a.arc]<order[b.arc]; });
          for(const Step& step:ordered_edges) visit(step,root(step.to));
        }
      }
      fronts[side].swap(next_front);
      if(meet>=0) break;
    }
    if(meet<0) return false;
    for(int r=meet;r!=source;r=bfs_prev[0][r]) path.push_back(bfs_via[0][r]);
    std::reverse(path.begin(),path.end());
    for(int r=meet;r!=target;r=bfs_prev[1][r]) {
      const Step& s=bfs_via[1][r]; path.push_back(Step{s.arc,s.to,s.from});
    }
    return true;
  }
  bool shortest_impl(const std::vector<int>& run,std::vector<Step>& path) {
    prepare_search();
    ++epoch; path.clear();
    for(int v:run) { hidden[v]=epoch; join(left(v),right(v)); }
    int finish=next[run.back()]; hidden[finish]=epoch; join(left(finish),right(finish));
    int source=root(left(run.front())),target=root(left(finish));
    if(source==target) return true;
    return bidirectional(source,target,run.size(),path);
  }
  bool shortest(const std::vector<int>& run,std::vector<Step>& path) {
    ++stats.searches;
    const bool found=shortest_impl(run,path);
    if(debug) {
      std::vector<int> ids,left_faces,right_faces;
      int v=first,start_index=-1;
      do {
        if(v==run.front()) start_index=ids.size();
        ids.push_back(v); left_faces.push_back(left(v)); right_faces.push_back(right(v));
        v=next[v];
      } while(v!=first && v!=head);
      if(!cyclic) { ids.push_back(head); left_faces.push_back(left(head)); right_faces.push_back(right(head)); }
      std::set<int> protected_faces;
      for(int f=0;f<static_cast<int>(face_head.size());++f) if(forbidden(f)) protected_faces.insert(f);
      PassSearch oracle(left_faces,right_faces,face_head.size(),protected_faces,false);
      std::vector<Step> expected;
      bool reference=oracle.shortest(start_index,run.size(),expected);
      if(reference!=found || expected.size()!=path.size()) throw std::logic_error("In-place audit: shortest distance changed");
      int r=root(left(run.front()));
      for(const Step& step:path) {
        if(hidden[step.arc]==epoch || forbidden(step.from) || forbidden(step.to) ||
           root(step.from)!=r ||
           !((left(step.arc)==step.from && right(step.arc)==step.to) ||
             (right(step.arc)==step.from && left(step.arc)==step.to)))
          throw std::logic_error("In-place audit: invalid protected shortest path");
        r=root(step.to);
      }
      if(found && r!=root(left(next[run.back()]))) throw std::logic_error("In-place audit: wrong path destination");
    }
    return found;
  }
  bool disk_impl(const std::vector<int>& fs) {
    if(fs.empty()) return false;
    if(edge_stamp.empty()) {
      edge_stamp.assign(next.size(),0); vertex_index.assign(nodes.size(),-1); face_index.assign(face_head.size(),-1);
    }
    for(int f:cert_faces) face_index[f]=-1;
    for(int v:vertices) vertex_index[v]=-1;
    cert_faces.assign(fs.begin(),fs.end()); vertices.clear();
    ++certificate_epoch;
    std::vector<int> edges;
    for(int i=0;i<static_cast<int>(cert_faces.size());++i) {
      int f=cert_faces[i]; if(forbidden(f)) return false;
      face_index[f]=i;
      for(int d:boundary(f)) {
        int a=arc(d); if(edge_stamp[a]==certificate_epoch) continue;
        edge_stamp[a]=certificate_epoch; edges.push_back(a);
        for(int c:{a/2,prev[a]/2}) if(vertex_index[c]<0) {
          if(nodes[c].endpoint) return false;
          vertex_index[c]=vertices.size(); vertices.push_back(c);
        }
      }
    }
    if(static_cast<int>(vertices.size())-static_cast<int>(edges.size())+static_cast<int>(fs.size())!=1) return false;
    UnionFind boundary(vertices.size()),connected(fs.size());
    std::vector<int> degree(vertices.size(),0); int anchor=-1;
    for(int a:edges) {
      watch(left(a)); watch(right(a));
      int l=face_index[left(a)],r=face_index[right(a)];
      if(l>=0 && r>=0) connected.join(l,r);
      if((l>=0)!=(r>=0)) {
        int x=vertex_index[a/2],y=vertex_index[prev[a]/2];
        ++degree[x]; ++degree[y]; boundary.join(x,y); anchor=x;
      }
    }
    if(anchor<0) return false;
    for(int i=0;i<static_cast<int>(vertices.size());++i)
      if(degree[i] && (degree[i]!=2 || boundary.root(i)!=boundary.root(anchor))) return false;
    for(int i=0;i<static_cast<int>(fs.size());++i) if(connected.root(i)!=connected.root(0)) return false;
    return true;
  }
  bool disk(const std::vector<int>& fs) {
    const bool accepted=disk_impl(fs);
    if(debug) {
      std::vector<Crossing> cr(nodes.size());
      std::vector<int> l(next.size(),-1),r(next.size(),-1);
      std::vector<std::array<int,2>> ends(next.size());
      std::vector<std::vector<int>> incidence(face_head.size());
      for(int c=0;c<static_cast<int>(nodes.size());++c) if(nodes[c].alive) {
        if(!nodes[c].endpoint) cr[c].arc1=0;
        for(int p=0;p<(nodes[c].endpoint?1:4);++p) {
          int a=arc(4*c+p); l[a]=left(a); r[a]=right(a);
          ends[a]={{prev[a]/2,a/2}};
        }
      }
      for(int f=0;f<static_cast<int>(face_head.size());++f) {
        for(int d:boundary(f)) incidence[f].push_back(arc(d));
        std::sort(incidence[f].begin(),incidence[f].end());
        incidence[f].erase(std::unique(incidence[f].begin(),incidence[f].end()),incidence[f].end());
      }
      // Exterior and endpoint face checks precede the same topological disk
      // predicate; face IDs in this engine do not reserve the number one.
      bool protected_face=false; for(int f:fs) protected_face|=forbidden(f);
      bool reference=!protected_face && disk_support(cr,l,r,std::set<int>(fs.begin(),fs.end()),false,incidence,ends);
      if(reference!=accepted) throw std::logic_error("In-place audit: disk certificate differs from reference");
    }
    return accepted;
  }
  void reduce_local() {
    while(!dirty.empty()) {
      int c=dirty.pop();
      if(!nodes[c].alive) continue;
      std::vector<int> remove;
      int merge_a=-1,merge_b=-1;
      // A one-dart face is an empty curl; a two-dart face with matching
      // over/under ends on both edges is a cancellable Reidemeister II bigon.
      for(int p=0;p<4 && remove.empty();++p) {
        int f=face[4*c+p]; if(planar && f==exterior()) continue;
        if(face_size[f]==1) remove={c};
        else if(face_size[f]==2) {
          int d=face_head[f],e=successor(d),m=(d/4==c?e/4:d/4);
          if(m==c || nodes[m].endpoint) continue;
          if((d%2)==(twin[d]%2) && (e%2)==(twin[e]%2)) {
            remove={c,m};
            merge_a=face[d^2]; merge_b=face[e^2];
          }
        }
      }
      if(remove.empty()) continue;
      std::vector<int> fs; begin_support();
      std::vector<int> neighbors;
      for(int n:remove) { corners(n,fs); for(int p=0;p<4;++p) neighbors.push_back(twin[4*n+p]/4); }
      int exterior_replacement=-1;
      if(planar && remove.size()==2 && (exterior()==merge_a || exterior()==merge_b)) {
        // RII merges the faces opposite the empty bigon. The exterior can
        // be a monogon at a removed crossing, with no surviving old dart.
        // In that case carry its marker into the other merging face, rather
        // than choosing an arbitrary touched face or relaxing protection.
        const auto survives=[&](int d) { return d/4!=remove[0] && d/4!=remove[1]; };
        bool exterior_survives=false;
        for(int d:boundary(exterior())) if(survives(d)) { exterior_survives=true; break; }
        if(!exterior_survives) {
          const int other=exterior()==merge_a?merge_b:merge_a;
          for(int d:boundary(other)) if(survives(d)) { exterior_replacement=d; break; }
        }
      }
      order_support(fs); detach(fs);
      if(exterior_replacement>=0) exterior_work.push_back(exterior_replacement);
      for(int n:remove) erase_node(n);
      retrace(); ++stats.local_reductions;
      for(int n:neighbors) schedule(n);
    }
  }
  void apply(const std::vector<int>& run,const std::vector<Step>& path,const std::vector<int>& support) {
    std::vector<int> new_moving,new_stationary,neighbors;
    const int parity=run.front()%2;
    // Read old sides before detaching faces. New nodes cannot reuse this move's
    // removed nodes: path arcs may still be anchored to their stationary visits.
    for(const Step& step:path) {
      if(free_nodes.empty()) throw std::logic_error("In-place pass: exhausted crossing slots");
      int c=free_nodes.back(); free_nodes.pop_back();
      nodes[c].alive=true; nodes[c].endpoint=false; ++count;
      bool lr=step.from==left(step.arc);
      int m=2*c+parity,s=2*c+1-parity;
      slot[m]=parity?(lr?3:1):0; slot[s]=parity?0:(lr?1:3);
      new_moving.push_back(m); new_stationary.push_back(s);
      neighbors.push_back(step.arc/2); neighbors.push_back(prev[step.arc]/2);
    }
    for(int v:run) for(int p=0;p<4;++p) neighbors.push_back(twin[4*(v/2)+p]/4);
    detach(support);
    for(std::size_t i=0;i<path.size();++i) insert_before(new_stationary[i],path[i].arc);
    for(int v:new_moving) insert_before(v,run.front());
    for(int v:run) erase_node(v/2);
    for(int v:new_moving) for(int p=0;p<4;++p) { face[4*(v/2)+p]=-1; work.push_back(4*(v/2)+p); }
    retrace(); ++stats.passes;
    for(int n:neighbors) schedule(n);
    for(int v:new_moving) schedule(v/2);
    reduce_local();
  }
  // The complement of a disk containing the proposed support must contain
  // both endpoints and (in the plane) infinity. Flood from those punctures
  // without crossing the support. Only the other components may be filled.
  // Run the ordinary disk proof again, including its single-boundary check.
  // The filler faces participate in the proof only, never in detach().
  bool certify(const std::vector<int>& support) {
    if(disk(support)) return true;
    std::vector<unsigned char> marked(face_head.size(),0);
    for(int f:support) {
      if(forbidden(f)) return false;
      marked[f]=1;
    }
    std::vector<int> pending;
    auto mark=[&](int f) {
      if(!marked[f]) { marked[f]=1; pending.push_back(f); }
    };
    mark(left(tail)); mark(left(head));
    if(planar) mark(exterior());
    while(!pending.empty()) {
      int f=pending.back(); pending.pop_back();
      for(int d:boundary(f)) mark(face[twin[d]]);
    }
    auto filled=support;
    for(int f=0;f<static_cast<int>(face_head.size());++f)
      if(face_size[f] && !marked[f]) filled.push_back(f);
    return filled.size()>support.size() && disk(filled);
  }

  // Move the exterior witness off every crossing about to change. A corner
  // outside the moving disk remains on the same side of the new strand.
  template<class Affected>
  bool anchor_exterior(Affected affected) {
    if(!planar || !affected(outside/4)) return true;
    for(int d:boundary(exterior())) if(!affected(d/4)) { outside=d; return true; }
    return false;
  }

  void add_path(const std::vector<Step>& path,std::vector<int>& support) {
    for(const Step& step:path) { add_support(step.from,support); add_support(step.to,support); }
    order_support(support);
  }

  // A pass can lie on the boundary of a safe disk even if its other side
  // meets an endpoint face. Search the uncontracted dual on the chosen side,
  // forbidding crossings of the old strand. Every old edge must remain on
  // the boundary of the certified disk, even after filling holes.
  bool side_pass(const std::vector<int>& run,bool use_left) {
    auto side=[&](int v) { return use_left?left(v):right(v); };
    const int finish=next[run.back()];
    prepare_search(); ++epoch; ++stats.searches;
    for(int v:run) hidden[v]=epoch;
    hidden[finish]=epoch;
    int source=root(side(run.front())),target=root(side(finish));
    std::vector<Step> path;
    if(source!=target && !bidirectional(source,target,run.size(),path)) return false;
    std::vector<int> support; begin_support();
    for(int v:run) add_support(side(v),support);
    add_support(side(finish),support);
    add_path(path,support);
    if(!certify(support)) return false;
    auto internal=[&](int v) { return face_index[use_left?right(v):left(v)]>=0; };
    if(internal(finish) || std::any_of(run.begin(),run.end(),internal)) return false;
    if(!anchor_exterior([&](int c) {
      return std::find(run.begin(),run.end(),2*c+run.front()%2)!=run.end();
    })) return false;
    if(cert_faces.size()>support.size()) ++stats.filled_disks;
    // Retire all changed face records, including the stationary side. These
    // bookkeeping faces need not belong to the swept disk.
    for(int v:run) corners(v/2,support);
    order_support(support);
    apply(run,path,support); ++stats.side_passes;
    return true;
  }

  bool retry_pass(const std::vector<int>& run,bool subpass) {
    std::vector<Step> path;
    if(!shortest(run,path)) return false;
    std::vector<int> support; begin_support();
    for(int v:run) corners(v/2,support);
    add_path(path,support);
    if(certify(support)) {
      if(cert_faces.size()>support.size()) ++stats.filled_disks;
      apply(run,path,support);
      if(subpass) ++stats.subpasses;
      return true;
    }
    if(subpass) return false;
    // If the route simply recrosses a stationary strand at either end,
    // leave that crossing in place and recompute the smaller route/proof.
    auto unchanged=[&](int v,int a) { return (v^1)==a || next[v^1]==a; };
    size_t lo=0,hi=path.size();
    while(lo<hi && unchanged(run[lo],path[lo].arc)) ++lo;
    while(hi>lo && unchanged(run[run.size()-path.size()+hi-1],path[hi-1].arc)) --hi;
    const size_t trim=lo+path.size()-hi;
    if(trim>0 && run.size()-trim>=2 &&
       retry_pass(std::vector<int>(run.begin()+lo,run.end()-(path.size()-hi)),true)) return true;
    // A shorter subroute also shortens the full contracted route (follow
    // the omitted ends at unit cost). Only enumerate windows after a failed
    // disk proof, never when the full shortest-path search found no saving.
    for(size_t omit=1;omit<=3 && omit+2<=run.size();++omit)
      for(size_t begin=0;begin<=omit;++begin) {
        if(omit==trim && begin==lo) continue;
        std::vector<int> window(run.begin()+begin,run.end()-(omit-begin));
        if(retry_pass(window,true)) return true;
      }
    return false;
  }

  // Try the maximal eligible section in each of three domains (both sides,
  // left only, right only). Limit the number of additional searches per run.
  bool section(int start,int domain) {
    auto eligible=[&](int v) {
      if(endpoint(v) || v%2!=start%2 || prev[v]==tail || next[v]==head) return false;
      if(!domain) return allowed(v/2);
      auto side=[&](int a){ return domain==1?left(a):right(a); };
      return !forbidden(side(v)) && !forbidden(side(next[v]));
    };
    if(!eligible(start) || eligible(prev[start]) || !eligible(next[start])) return false;
    std::vector<int> run;
    for(int v=start;eligible(v);v=next[v]) run.push_back(v);
    if(domain) return side_pass(run,domain==1);
    return retry_pass(run,false);
  }

  // A triangular RIII swaps three disjoint adjacent pairs of visits, with
  // signs and cyclic port orders unchanged. The strict queue requires proof
  // of an immediate legal RII. Only isolated search copies allow neutral flips.
  bool triangle(int f,bool speculative=false) {
    if(face_size[f]!=3 || forbidden(f)) return false;
    const int a=face_head[f],b=successor(a),c=successor(b);
    if(a/4==b/4 || a/4==c/4 || b/4==c/4) return false;
    auto inside=[&](int n){ return n==a/4 || n==b/4 || n==c/4; };
    auto cw=[](int d){ return 4*(d/4)+(d%4+3)%4; };
    bool over=false,under=false,cancel=false;
    for(int d:{a,b,c}) {
      const int e=twin[d];
      if(inside(twin[d^2]/4) || inside(twin[e^2]/4)) return false;
      if(d%2==e%2) {
        if(d%2) over=true; else under=true;
      }
      // After the flip the internal ports d,p face the old external
      // neighbors of their opposite ends. The surviving corner v must
      // bound the new empty bigon and must not contain infinity.
      const int p=cw(d),u=twin[e^2],v=twin[twin[p]^2];
      if(!nodes[v/4].endpoint && cw(v)==u && !forbidden(face[v]) &&
         d%2==u%2 && p%2==v%2) cancel=true;
    }
    if(!over || !under || (!speculative && !cancel) || !anchor_exterior(inside)) return false;
    std::vector<int> support; begin_support();
    for(int d:{a,b,c}) corners(d/4,support);
    order_support(support); detach(support);
    for(int d:{a,b,c}) {
      int e=twin[d],x=2*(d/4)+d%2,y=2*(e/4)+e%2;
      if(out(x)!=d) std::swap(x,y);
      int before=prev[x],after=next[y];
      if(first==x) first=y;
      std::swap(order[x],order[y]);
      next[before]=y; prev[y]=before; connect(before,y);
      next[y]=x; prev[x]=y; connect(y,x);
      next[x]=after; prev[after]=x; connect(x,after);
    }
    retrace();
    int old_count=count;
    for(int d:{a,b,c}) schedule(d/4);
    reduce_local();
    if(count<old_count) { ++stats.passes; ++stats.triangle_reductions; }
    else if(!speculative) throw std::logic_error("In-place pass: RIII did not unlock reduction");
    return true;
  }

  bool improve_open(const PolynomialDeadline* limit) {
    // Retry only after the ordinary cached queue stalls. Filled supports
    // depend on remote complementary faces, so do not cache these failures.
    for(int v=first;v!=head;v=next[v]) {
      if(limit && limit->expired()) return false;
      if(section(v,0) || section(v,1) || section(v,2)) return true;
      for(int d:{in(v),out(v)}) if(face_head[face[d]]==d && triangle(face[d])) return true;
    }
    return false;
  }

  bool try_candidate(int start) {
    if(!nodes[start/2].alive || endpoint(start)) return false;
    if(allowed(start/2)) {
      int p=prev[start];
      while(p>=0 && !endpoint(p) && p%2==start%2 && allowed(p/2)) {
        start=p; p=prev[start];
      }
    }
    queued[start]=false;
    if(cache_valid[start]) return false;
    ++stats.candidates; ++watch_epoch; watched.clear(); ++cache_generation[start];
    watch_node(start/2);
    if(!allowed(start/2)) { cache_failure(start); return false; }
    int previous=prev[start]; watch_node(previous/2);
    if(!endpoint(previous)) { loop_stamp[previous/2]=watch_epoch; loop_position[previous/2]=-1; }
    std::vector<int> run;
    int v=start;
    do {
      watch_node(v/2);
      if(endpoint(v)) break;
      // A repeated crossing closes a simple loop: all its interior visits
      // have one over/under parity. Inspect this BEFORE stopping at the other
      // parity, so loops at either end of a maximal pass are recognized.
      if(loop_stamp[v/2]==watch_epoch) {
        const int pos=loop_position[v/2];
        std::vector<int> loop(run.begin()+std::max(0,pos),run.end());
        if(pos<0) loop.push_back(v);
        bool safe=!loop.empty();
        for(int u:loop) safe &= allowed(u/2);
        if(safe) {
          std::vector<int> support; begin_support();
          for(int u:loop) corners(u/2,support);
          order_support(support);
          // Closed spherical knots have no punctures. Every protected case
          // needs the same endpoint/exterior-avoiding disk as pass rerouting.
          if((cyclic && !planar) || disk(support)) {
            apply(loop,std::vector<Step>(),support); ++stats.loop_collapses;
            enqueue(start); // a suffix loop may leave the run prefix alive
            return true;
          }
          ++stats.blocked_loops;
        }
      }
      if(v%2!=start%2 || !allowed(v/2)) break;
      queued[v]=false; // discard other queued visits of this same maximal run
      loop_stamp[v/2]=watch_epoch; loop_position[v/2]=run.size();
      run.push_back(v); v=next[v];
    } while(v!=start);
    if(run.size()>=2 && (cyclic || (prev[start]!=tail && v!=head))) {
      std::vector<Step> path;
      if(shortest(run,path)) {
        std::vector<int> support; begin_support();
        for(int u:run) corners(u/2,support);
        add_path(path,support);
        if((cyclic && !planar) || disk(support)) {
          apply(run,path,support); return true;
        }
      }
    }
    cache_failure(start);
    return false;
  }

public:
  struct Statistics {
    std::uint64_t initial_darts=0,retraced_darts=0,order_relabels=0,passes=0,local_reductions=0,
      loop_collapses=0,blocked_loops=0,searches=0,candidates=0,queue_pops=0,full_sweeps=0,
      filled_disks=0,subpasses=0,side_passes=0,triangle_reductions=0;
  } stats;
  InPlacePassEngine(const std::vector<Crossing>& cr,bool is_cyclic,bool is_planar,bool audit_moves=false,bool use_cache=true,std::size_t dependency_multiplier=32)
    :cyclic(is_cyclic),planar(is_planar),debug(audit_moves),cache_enabled(use_cache) {
    const int capacity=2*cr.size()+4,fcap=capacity+4;
    subscription_limit=dependency_multiplier*capacity;
    nodes.resize(capacity); twin.assign(4*capacity,-1); face.assign(4*capacity,-1);
    dirty.resize(capacity);
    prev.assign(2*capacity,-1); next=prev; slot=prev; order.resize(2*capacity);
    face_head.assign(fcap,-1); face_size.assign(fcap,0); watchers.resize(fcap); watched_stamp.assign(fcap,-1);
    cache_valid.assign(2*capacity,false); cache_generation.assign(2*capacity,0);
    watch_prune_at.assign(fcap,64); retrace_seen.assign(capacity,0);
    loop_stamp.assign(capacity,-1); loop_position.resize(capacity);
    queued.assign(2*capacity,false); queue_ticket.assign(2*capacity,0);
    for(int c=capacity-1;c>=static_cast<int>(cr.size());--c) free_nodes.push_back(c);
    for(int f=fcap-1;f>=0;--f) free_faces.push_back(f);
    count=cr.size()-(cyclic?0:2);
    const int arcs=2*count+(cyclic?0:1);
    std::vector<int> visits(2*count,-1),arc_end(arcs,-1);
    for(int c=0;c<static_cast<int>(cr.size());++c) {
      nodes[c].alive=true; nodes[c].endpoint=cr[c].arc1<0;
      if(nodes[c].endpoint) { int v=2*c; slot[v]=0; if(cr[c].arc0==0 && tail<0) tail=v; else head=v; }
      for(int p=0;p<(nodes[c].endpoint?1:4);++p) {
        int a=cr[c].get_arc(p),d=4*c+p;
        if(a<0 || a>=arcs) throw std::logic_error("In-place pass: invalid input arc");
        if(arc_end[a]<0) arc_end[a]=d; else { twin[d]=arc_end[a]; twin[arc_end[a]]=d; }
        if(planar && (nodes[c].endpoint?cr[c].region01:cr[c].get_region(p,(p+3)%4))==1) outside=d;
        if(!nodes[c].endpoint && cr[c].get_arc((p+2)%4)==(a+1)%arcs) {
          if(a>=2*count || visits[a]>=0) throw std::logic_error("In-place pass: ambiguous visit");
          visits[a]=2*c+p%2; slot[visits[a]]=p;
        }
        work.push_back(d);
      }
    }
    if(count>0) first=visits.front(); else if(!cyclic) first=head;
    for(int i=0;i<2*count;++i) {
      int v=visits[i]; if(v<0) throw std::logic_error("In-place pass: missing visit");
      prev[v]=i?visits[i-1]:(cyclic?visits.back():tail);
      next[v]=i+1<2*count?visits[i+1]:(cyclic?visits.front():head);
    }
    if(!cyclic) { next[tail]=first; prev[head]=count?visits.back():tail; }
    relabel(); stats.order_relabels=0;
    retrace(); stats.initial_darts=stats.retraced_darts; stats.retraced_darts=0;
    scheduling_active=cache_enabled;
    if(scheduling_active) enqueue_all();
  }
  // Independent full partition oracle for tests/debug. Production uses only
  // affected-face retracing. Also checks incidence and the oriented visit list.
  void audit() const {
    std::vector<int> oracle(face.size(),-1),mapping(face_head.size(),-1),listed(face.size(),0);
    int nf=0,nd=0;
    for(int c=0;c<static_cast<int>(nodes.size());++c) if(nodes[c].alive)
      for(int p=0;p<(nodes[c].endpoint?1:4);++p) {
        int d=4*c+p; ++nd;
        if(!live_dart(twin[d]) || twin[twin[d]]!=d) throw std::logic_error("In-place audit: twin mismatch");
        if(oracle[d]>=0) continue;
        int x=d,f=face[d];
        if(f<0 || mapping[f]>=0) throw std::logic_error("In-place audit: merged faces");
        mapping[f]=nf;
        do {
          if(!live_dart(x) || oracle[x]>=0 || face[x]!=f) throw std::logic_error("In-place audit: split face");
          oracle[x]=nf; x=successor(x);
        } while(x!=d);
        ++nf;
      }
    for(int f=0;f<static_cast<int>(face_head.size());++f) for(int d:boundary(f))
      if(!live_dart(d) || face[d]!=f || ++listed[d]!=1) throw std::logic_error("In-place audit: boundary mismatch");
    if(!arc_sides.empty()) {
      for(int f=0;f<static_cast<int>(face_head.size());++f) for(int d:boundary(f)) {
        const int a=arc(d),l=left(a),r=right(a);
        const auto& e=arc_sides[a];
        if(e.left!=l || e.right!=r || e.blocked!=(l==r || forbidden(l) || forbidden(r)))
          throw std::logic_error("In-place audit: stale arc protection/adjacency");
      }
      for(int f=0;f<static_cast<int>(face_head.size());++f) if(!ordered_arcs[f].empty()) {
        std::vector<int> expected;
        for(int d:boundary(f)) expected.push_back(arc(d));
        std::sort(expected.begin(),expected.end(),[&](int a,int b){ return order[a]<order[b]; });
        if(expected!=ordered_arcs[f]) throw std::logic_error("In-place audit: stale face ordering");
      }
    }
    for(int d=0;d<static_cast<int>(face.size());++d) if(live_dart(d) && listed[d]!=1) throw std::logic_error("In-place audit: missing dart");
    int nv=0;
    if(first>=0) {
      int v=first;
      while(v!=head) {
        if(v<0 || !nodes[v/2].alive || endpoint(v) || ++nv>2*count) throw std::logic_error("In-place audit: visit cycle");
        int q=next[v]; if(prev[q]!=v || twin[out(v)]!=in(q)) throw std::logic_error("In-place audit: oriented incidence");
        v=q; if(cyclic && v==first) break;
      }
    }
    if(!cyclic && (prev[first]!=tail || next[tail]!=first || twin[in(tail)]!=in(first)))
      throw std::logic_error("In-place audit: endpoint incidence mismatch");
    if(nv!=2*count || (planar && nd>0 && !live_dart(outside))) throw std::logic_error("In-place audit: count/marker mismatch");
  }
  int simplify(const PolynomialDeadline* limit=nullptr) {
    do { drain(limit); } while(!cyclic && count>1 && improve_open(limit));
    return stats.passes;
  }
private:
  void drain(const PolynomialDeadline* limit) {
    if(!cache_enabled) {
      // Exhaustive reference scheduler for differential fixed-point tests.
      while(count>1) {
        bool changed=false; int v=first;
        do {
          if(limit && limit->expired()) return;
          const int p=prev[v];
          if(allowed(v/2) && !(p>=0 && !endpoint(p) && p%2==v%2 && allowed(p/2)) &&
             try_candidate(v)) { changed=true; break; }
          v=next[v];
        } while(v!=first && v!=head);
        if(!changed) break;
      }
      return;
    }
    std::uint64_t sweep_changes=stats.passes+stats.local_reductions;
    while(count>1) {
      if(limit && limit->expired()) return;
      if(pass_queue.empty()) {
        // If a dependency subscription exceeded the linear memory budget,
        // revisit untracked failures after changes rather than lose a move.
        const auto changes=stats.passes+stats.local_reductions;
        if(!untracked_failures || changes==sweep_changes) break;
        sweep_changes=changes; enqueue_all();
        if(pass_queue.empty()) break;
      }
      auto item=pass_queue.front(); pass_queue.pop_front(); ++stats.queue_pops;
      int v=item.first;
      if(!queued[v] || item.second!=queue_ticket[v] || !nodes[v/2].alive) continue;
      queued[v]=false; try_candidate(v);
    }
  }
public:
  int finish_exhaustively() {
    cache_enabled=false; scheduling_active=false;
    const int before=stats.passes;
    std::fill(cache_valid.begin(),cache_valid.end(),false);
    return simplify()-before;
  }
  std::vector<Crossing> export_diagram() const {
    std::vector<Crossing> result;
    if(count==0) {
      if(!cyclic) { result.assign(2,Crossing(0)); if(planar) result[0].region01=result[1].region01=1; }
      return result;
    }
    std::vector<int> ids(nodes.size(),-1);
    if(!cyclic) { result.push_back(Crossing(0)); if(planar && face[in(tail)]==exterior()) result.back().region01=1; }
    int v=first,a=0,arcs=2*count+(cyclic?0:1);
    do {
      int c=v/2;
      if(ids[c]<0) {
        ids[c]=result.size(); result.push_back(Crossing());
        if(planar) for(int p=0;p<4;++p) if(face[4*c+p]==exterior()) result.back().set_region(p,(p+3)%4,1);
      }
      result[ids[c]].set_arc(slot[v],a);
      result[ids[c]].set_arc((slot[v]+2)%4,(a+1)%arcs);
      ++a; v=next[v];
    } while(v!=first && v!=head);
    if(!cyclic) { result.push_back(Crossing(arcs-1)); if(planar && face[in(head)]==exterior()) result.back().region01=1; }
    return result;
  }
};
} // namespace pass_moves_detail
#endif
