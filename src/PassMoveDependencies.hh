// Bounded-memory, insertion-ordered dependency lists for the pass work queue.
// GPL-2.0-or-later; see PassMoves.hh.
#ifndef KNOTOID_PASS_MOVE_DEPENDENCIES_HH
#define KNOTOID_PASS_MOVE_DEPENDENCIES_HH
#include <algorithm>
#include <array>
#include <cstdint>
#include <utility>
#include <vector>

namespace pass_moves_detail {
// Shared blocks avoid reallocating/copying a growing vector for every face.
// Pruning compacts in place and returns unused blocks to the pool. Face lists
// retain FIFO order: invalidation order determines the local pass schedule.
class PassDependencies {
  using Item=std::pair<int,int>;
  static constexpr int block_size=16;
  struct Block { std::array<Item,block_size> items; int next=-1; };
  struct List { int first=-1,last=-1; std::size_t size=0; std::uint64_t validated=0; };
  std::vector<Block> blocks;
  std::vector<List> lists;
  int free=-1;
  std::uint64_t invalidation_epoch=1;
  int allocate() {
    if(free<0) { blocks.emplace_back(); return static_cast<int>(blocks.size())-1; }
    int b=free; free=blocks[b].next; blocks[b].next=-1; return b;
  }
  void release(int b) {
    while(b>=0) { int next=blocks[b].next; blocks[b].next=free; free=b; b=next; }
  }
public:
  void resize(std::size_t n) { lists.resize(n); }
  std::size_t size(int f) const { return lists[f].size; }
  void append(int f,Item item) {
    auto& list=lists[f];
    // New subscriptions are valid at insertion. An empty list has no older
    // subscriptions whose validity needs checking.
    if(list.size==0) list.validated=invalidation_epoch;
    if(list.size%block_size==0) {
      int b=allocate();
      if(list.last<0) list.first=b; else blocks[list.last].next=b;
      list.last=b;
    }
    blocks[list.last].items[list.size%block_size]=item; ++list.size;
  }
  // Notify every valid-to-invalid transition. Changes of generation while
  // already invalid do not make any retained subscription valid again.
  void invalidate() { ++invalidation_epoch; }
  template<class Predicate> std::size_t prune_validated(int f,Predicate keep) {
    auto& list=lists[f];
    if(list.validated==invalidation_epoch) return 0;
    const auto removed=prune(f,keep);
    list.validated=invalidation_epoch;
    return removed;
  }
  template<class Function> void each(int f,Function function) const {
    const auto& list=lists[f]; std::size_t remaining=list.size;
    for(int b=list.first;b>=0;b=blocks[b].next) {
      const int n=std::min<std::size_t>(block_size,remaining);
      for(int i=0;i<n;++i) function(blocks[b].items[i]);
      remaining-=n;
    }
  }
  template<class Predicate> std::size_t prune(int f,Predicate keep) {
    auto& list=lists[f];
    const auto old_size=list.size;
    int write=list.first,offset=0,last=-1;
    std::size_t kept=0;
    each(f,[&](Item item) {
      if(!keep(item)) return;
      if(offset==block_size) { write=blocks[write].next; offset=0; }
      blocks[write].items[offset++]=item; last=write; ++kept;
    });
    if(last<0) { release(list.first); list.first=-1; }
    else { release(blocks[last].next); blocks[last].next=-1; }
    list.last=last; list.size=kept;
    return old_size-kept;
  }
  void clear(int f) { release(lists[f].first); lists[f]=List{}; }
};
} // namespace pass_moves_detail
#endif
