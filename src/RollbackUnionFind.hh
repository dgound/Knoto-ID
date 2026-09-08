#ifndef KNOTOID_ROLLBACK_UNION_FIND_HH
#define KNOTOID_ROLLBACK_UNION_FIND_HH

#include <vector>
#include <cstddef>
#include <algorithm>

// Union by size, deliberately without path compression so every write can be
// undone. A snapshot is valid until rolling back past it or calling reset().
class RollbackUnionFind
{
  struct Change { int child,root,size; };
  std::vector<int> parent,sizes;
  std::vector<Change> changes;
public:
  explicit RollbackUnionFind(int n=0) { reset(n); }
  void reset(int n)
  {
    parent.resize(n); sizes.assign(n,1); changes.clear();
    for(int i=0;i<n;++i) parent[i]=i;
  }
  int add_vertex()
  {
    int n=parent.size(); parent.push_back(n); sizes.push_back(1); return n;
  }
  int find(int vertex) const
  {
    while(parent[vertex]!=vertex) vertex=parent[vertex];
    return vertex;
  }
  void join(int a,int b)
  {
    a=find(a); b=find(b);
    if(a==b) return;
    if(sizes[a]<sizes[b]) std::swap(a,b);
    Change change={b,a,sizes[a]}; changes.push_back(change);
    parent[b]=a; sizes[a]+=sizes[b];
  }
  std::size_t snapshot() const { return changes.size(); }
  void rollback(std::size_t snapshot)
  {
    while(changes.size()>snapshot)
      {
        Change change=changes.back(); changes.pop_back();
        parent[change.child]=change.child; sizes[change.root]=change.size;
      }
  }
  int labels(std::vector<int>& result) const
  {
    std::vector<int> names(parent.size(),-1);
    result.resize(parent.size()); int count=0;
    for(std::size_t i=0;i<parent.size();++i)
      {
        int root=find(i);
        if(names[root]<0) names[root]=count++;
        result[i]=names[root];
      }
    return count;
  }
};

class UnionFindScope
{
  RollbackUnionFind& components;
  std::size_t checkpoint;
public:
  explicit UnionFindScope(RollbackUnionFind& components):components(components),checkpoint(components.snapshot()) {}
  ~UnionFindScope() { components.rollback(checkpoint); }
private:
  UnionFindScope(const UnionFindScope&);
  UnionFindScope& operator=(const UnionFindScope&);
};
#endif
