// Indexed local-reduction queue. GPL-2.0-or-later.
#ifndef KNOTOID_PASS_MOVE_PRIORITY_QUEUE_HH
#define KNOTOID_PASS_MOVE_PRIORITY_QUEUE_HH
#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

namespace pass_moves_detail {
class PassMovePriorityQueue {
  using Entry=std::pair<std::uint64_t,int>;
  std::vector<Entry> heap;
  std::vector<int> position;
  void exchange(int a,int b) {
    std::swap(heap[a],heap[b]);
    position[heap[a].second]=a; position[heap[b].second]=b;
  }
  void up(int i) {
    while(i>0 && heap[i]<heap[(i-1)/2]) { int p=(i-1)/2; exchange(i,p); i=p; }
  }
  void down(int i) {
    for(;;) {
      int child=2*i+1;
      if(child>=static_cast<int>(heap.size())) return;
      if(child+1<static_cast<int>(heap.size()) && heap[child+1]<heap[child]) ++child;
      if(!(heap[child]<heap[i])) return;
      exchange(i,child); i=child;
    }
  }
public:
  void resize(int capacity) { heap.clear(); heap.reserve(capacity); position.assign(capacity,-1); }
  bool empty() const { return heap.empty(); }
  void insert(std::uint64_t priority,int node) {
    if(position[node]>=0) return;
    position[node]=heap.size(); heap.emplace_back(priority,node); up(heap.size()-1);
  }
  void erase(int node) {
    int i=position[node]; if(i<0) return;
    exchange(i,heap.size()-1); heap.pop_back(); position[node]=-1;
    if(i<static_cast<int>(heap.size())) {
      if(i>0 && heap[i]<heap[(i-1)/2]) up(i); else down(i);
    }
  }
  int pop() { int node=heap.front().second; erase(node); return node; }
};
}
#endif
