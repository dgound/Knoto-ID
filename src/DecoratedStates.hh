#ifndef KNOTOID_DECORATED_STATES_HH
#define KNOTOID_DECORATED_STATES_HH

#include "DecoratedLaurent.hh"
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <memory>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace decorated_frontier_detail
{
  // Two integers per boundary port: (2*partner + marked parity, cusp word).
  using Key=std::vector<int>;
  using PackedKey=std::vector<std::int16_t>;
  // At n crossings there are at most 2n+1 arcs and two permanent terminals.
  // Partner and parity need at most 4n+5. Each smoothing introduces at most
  // two cusp letters, so even an unreduced word has magnitude at most 2n.
  constexpr std::size_t packed_crossing_limit=1024;
  static_assert(4*packed_crossing_limit+5<=std::numeric_limits<std::int16_t>::max(),
                "Packed boundary entries must fit in signed 16 bits");
  // Winding counts are nonnegative. A single term needs no iterator
  // metadata, and only rows with distinct winding counts need a vector.
  class WindingTerms
  {
  public:
    using Term=std::pair<int,Laurent>;
  private:
    Term single{-1,Laurent()};
    std::unique_ptr<std::vector<Term>> many;

    Term* insert_other(int winding)
    {
      if(!many)
        {
          many=std::make_unique<std::vector<Term>>();
          many->reserve(2);
          many->push_back(std::move(single));
          single.first=-1;
        }
      auto at=std::lower_bound(many->begin(),many->end(),winding,
        [](const Term& t,int w){return t.first<w;});
      if(at==many->end() || at->first!=winding)
        at=many->emplace(at,winding,Laurent());
      return &*at;
    }

  public:
    bool empty() const { return single.first<0 && !many; }
    Term* begin() { return many ? many->data() : &single; }
    Term* end() { return many ? many->data()+many->size() : &single+(single.first>=0); }
    const Term* begin() const { return many ? many->data() : &single; }
    const Term* end() const { return many ? many->data()+many->size() : &single+(single.first>=0); }
    const Term& front() const { return *begin(); }

    void emplace_back(int winding,Laurent value)
    {
      if(!empty()) throw std::logic_error("Expected empty winding row");
      single.first=winding;
      single.second=std::move(value);
    }

    Term* find_or_insert(int winding)
    {
      if(single.first==winding) return &single;
      if(empty()) { single.first=winding; return &single; }
      return insert_other(winding);
    }

    void erase(Term* term)
    {
      if(!many) { clear(); return; }
      many->erase(many->begin()+(term-many->data()));
      if(many->size()==1)
        {
          single=std::move(many->front());
          many.reset();
        }
    }

    void clear()
    {
      if(single.first>=0)
        {
          single.first=-1;
          single.second=Laurent();
        }
      else if(many)
        {
          many.reset();
          single.second=Laurent();
        }
    }
  };

  // clear() on a deque can return almost every page to the allocator
  // between two equally large layers. Keep pages for the current advance,
  // destroy all live coefficients on reset and trim at a checkpoint.
  class TermRows
  {
    static constexpr std::size_t page_size=64;
    std::vector<std::unique_ptr<WindingTerms[]>> pages;
    std::size_t count=0;
  public:
    std::size_t size() const { return count; }
    WindingTerms& operator[](std::size_t i) { return pages[i/page_size][i%page_size]; }
    const WindingTerms& operator[](std::size_t i) const { return pages[i/page_size][i%page_size]; }
    void emplace_back()
    {
      if(count==pages.size()*page_size)
        pages.push_back(std::make_unique<WindingTerms[]>(page_size));
      ++count;
    }
    void clear()
    {
      for(std::size_t i=0;i<count;++i) (*this)[i].clear();
      count=0;
    }
    // Every nonempty row was cleared as it was consumed.
    void finish_consumed() { count=0; }
    void trim() { pages.resize((count+page_size-1)/page_size); }
  };

  // All keys in one layer have the same width. Grow in reusable blocks and
  // store the common single winding term inline. A paused sweep needs only
  // the layer. The lookup index belongs to the reusable workspace.
  template<class BoundaryKey>
  struct StateLayer
  {
    std::size_t width=0;
    static constexpr std::size_t block_size=64;
    std::vector<BoundaryKey> blocks;
    TermRows terms;

    const typename BoundaryKey::value_type* key(std::size_t row) const
    {
      return width ? blocks[row/block_size].data()+(row%block_size)*width : nullptr;
    }

    void store(std::size_t row,const BoundaryKey& key)
    {
      if(!width) return;
      const auto block=row/block_size;
      if(block==blocks.size()) blocks.emplace_back();
      auto& data=blocks[block];
      // Round the allocation to four ports. Nearby layer widths can share
      // these blocks without repeatedly doubling large key buffers.
      if(data.size()<block_size*width) data=BoundaryKey(block_size*((width+7)/8*8));
      std::copy(key.begin(),key.end(),data.begin()+(row%block_size)*width);
    }

    void trim()
    {
      terms.trim();
      if(width) blocks.resize((terms.size()+block_size-1)/block_size);
      else blocks.clear();
    }

    void reset(std::size_t key_width)
    {
      if(key_width>BoundaryKey().max_size()/block_size-7)
        throw std::length_error("Decorated frontier key block too large");
      width=key_width;
      terms.clear();
    }
  };

  // One index per workspace, reset for every output layer. Bucket heads
  // and collision links are row indices, so no pointers into growing arrays
  // survive an insertion. Cancelled rows can be reused immediately.
  template<class BoundaryKey>
  class LayerIndex
  {
    using Layer=StateLayer<BoundaryKey>;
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

    static std::uint64_t hash(const PackedKey& key)
    {
      // Two ports per word. memcpy allows unaligned loads without aliasing.
      std::uint64_t h=key.size();
      std::size_t i=0;
      for(;i+4<=key.size();i+=4)
        {
          std::uint64_t ports;
          std::memcpy(&ports,key.data()+i,sizeof(ports));
          h=h*0x9e3779b97f4a7c15ULL+ports;
        }
      if(i<key.size())
        {
          std::uint32_t port;
          std::memcpy(&port,key.data()+i,sizeof(port));
          h=h*0x9e3779b97f4a7c15ULL+port;
        }
      return h^(h>>32);
    }

    std::size_t bucket(const BoundaryKey& key) const
    {
      // Map a mixed 32-bit hash to the table by multiply-high. Keep the
      // ordinary reduction for tables wider than 32 bits.
      auto h=hash(key);
      if(heads.size()>std::numeric_limits<std::uint32_t>::max()) return h%heads.size();
      return (std::uint64_t(std::uint32_t(h)*0x9e3779b9u)*heads.size())>>32;
    }

  public:
    void reset(Layer& layer,std::size_t width,std::size_t expected)
    {
      if(width%2) throw std::logic_error("Invalid decorated-frontier key width");
      layer.reset(width);
      heads.assign(std::max<std::size_t>(1,expected),none());
      links.clear();
      free_row=none();
    }

    // Unindexed outputs occupy rows like any other state. Use the same
    // free list to preserve row order, cancellation and peak budgets.
    std::size_t append_unique(Layer& layer,const BoundaryKey& key)
    {
      if(key.size()!=layer.width) throw std::logic_error("Invalid decorated-frontier key size");
      return insert(layer,key,none());
    }

    std::size_t find_or_insert(Layer& layer,const BoundaryKey& key)
    {
      if(key.size()!=layer.width) throw std::logic_error("Invalid decorated-frontier key size");
      auto& head=heads[bucket(key)];
      for(auto row=head;row!=none();row=links[row])
        if(key.empty() || std::equal(key.begin(),key.end(),layer.key(row))) return row;
      const auto row=insert(layer,key,head);
      head=row;
      return row;
    }

  private:
    std::size_t insert(Layer& layer,const BoundaryKey& key,std::size_t head)
    {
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
      return row;
    }

  public:
    // Only called when the last winding term has cancelled.
    void erase_empty(const BoundaryKey& key,std::size_t row)
    {
      auto* link=&heads[bucket(key)];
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

  using States=StateLayer<Key>;
  using StateIndex=LayerIndex<Key>;
}
#endif
