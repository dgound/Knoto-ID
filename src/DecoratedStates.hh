#ifndef KNOTOID_DECORATED_STATES_HH
#define KNOTOID_DECORATED_STATES_HH

#include "DecoratedLaurent.hh"
#include <boost/container/small_vector.hpp>
#include <algorithm>
#include <cstdint>
#include <deque>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace decorated_frontier_detail
{
  // Two integers per boundary port: (2*partner + marked parity, cusp word).
  using Key=std::vector<int>;
  using WindingTerms=boost::container::small_vector<std::pair<int,Laurent>,1>;

  // All keys in one layer have the same width. Grow in reusable blocks and
  // store the common single winding term inline. A paused sweep needs only
  // the layer. The lookup index lives only during advance().
  struct States
  {
    std::size_t width=0;
    static constexpr std::size_t block_size=16;
    std::vector<Key> blocks;
    std::deque<WindingTerms> terms;

    const int* key(std::size_t row) const
    {
      return width ? blocks[row/block_size].data()+(row%block_size)*width : nullptr;
    }

    void store(std::size_t row,const Key& key)
    {
      if(!width) return;
      const auto block=row/block_size;
      if(block==blocks.size()) blocks.emplace_back();
      auto& data=blocks[block];
      // Round the allocation to four ports. Nearby layer widths can share
      // these blocks without repeatedly doubling large key buffers.
      if(data.size()<block_size*width) data=Key(block_size*((width+7)/8*8));
      std::copy(key.begin(),key.end(),data.begin()+(row%block_size)*width);
    }

    void trim()
    {
      if(width) blocks.resize((terms.size()+block_size-1)/block_size);
      else blocks.clear();
    }

    void reset(std::size_t key_width)
    {
      if(key_width>Key().max_size()/block_size-7)
        throw std::length_error("Decorated frontier key block too large");
      width=key_width;
      terms.clear();
    }
  };

  // One index per advance(), reused for every output layer. Bucket heads
  // and collision links are row indices, so no pointers into growing arrays
  // survive an insertion. Cancelled rows can be reused immediately.
  class StateIndex
  {
    static std::size_t none() { return std::numeric_limits<std::size_t>::max(); }
    std::vector<std::size_t> heads,links;
    std::size_t free_row=none();

    static std::uint64_t hash(const Key& key)
    {
      std::uint64_t h=key.size();
      for(std::size_t i=0;i<key.size();i+=2)
        {
          const auto port=std::uint64_t(std::uint32_t(key[i])) |
                          (std::uint64_t(std::uint32_t(key[i+1]))<<32);
          h=h*0x9e3779b97f4a7c15ULL+port;
        }
      return h^(h>>32);
    }

  public:
    void reset(States& layer,std::size_t width,std::size_t expected)
    {
      if(width%2) throw std::logic_error("Invalid decorated-frontier key width");
      layer.reset(width);
      heads.assign(std::max<std::size_t>(1,expected),none());
      links.clear();
      free_row=none();
    }

    std::size_t find_or_insert(States& layer,const Key& key)
    {
      if(key.size()!=layer.width) throw std::logic_error("Invalid decorated-frontier key size");
      auto& head=heads[hash(key)%heads.size()];
      for(auto row=head;row!=none();row=links[row])
        if(key.empty() || std::equal(key.begin(),key.end(),layer.key(row))) return row;
      std::size_t row=free_row;
      if(row==none())
        {
          row=layer.terms.size();
          layer.terms.emplace_back();
          links.push_back(head);
        }
      else
        {
          free_row=links[row];
          links[row]=head;
        }
      layer.store(row,key);
      head=row;
      return row;
    }

    // Only called when the last winding term has cancelled.
    void erase_empty(const Key& key,std::size_t row)
    {
      auto* link=&heads[hash(key)%heads.size()];
      while(*link!=row)
        {
          if(*link==none()) throw std::logic_error("Missing decorated-frontier row");
          link=&links[*link];
        }
      *link=links[row];
      links[row]=free_row;
      free_row=row;
    }
  };
}
#endif
