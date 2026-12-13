#ifndef KNOTOID_SEPARATOR_ORDER_HH
#define KNOTOID_SEPARATOR_ORDER_HH

#include "PlanarDiagram.hh"
#include "PolynomialDeadline.hh"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <stdexcept>
#include <utility>
#include <vector>

namespace decorated_frontier_detail
{
  // A path of nested edge separators. Each step adds one crossing to
  // the processed side. Only the permutation is used by the evaluator.
  // No diagram, face, endpoint, arc label or smoothing state is edited.
  struct SeparatorOrder
  {
    // Limit this recovery search to large diagrams and bounded masks.
    static constexpr int capacity=512;
    static bool eligible(std::size_t n) { return n>=64 && n<=capacity; }

    std::vector<int> remaining; // consumed from the back
    double work=0;
  };

  inline SeparatorOrder separator_order(const std::vector<Crossing>& crossings,
                                       const std::vector<int>& ids,
                                       const PolynomialDeadline& deadline,
                                       std::size_t breadth=32)
  {
    constexpr int capacity=SeparatorOrder::capacity;
    if(breadth!=32 && breadth!=128) throw std::invalid_argument("Unsupported separator search width");
    if(!SeparatorOrder::eligible(ids.size())) return {};
    if(deadline.expired()) throw std::runtime_error("Decorated frontier: Timeout.");
    const int n=static_cast<int>(ids.size());
    const int words=(n+63)/64;
    std::vector<std::array<int,4>> neighbors(n);
    std::map<int,std::pair<int,int>> first;
    for(int i=0;i<n;++i)
      for(int j=0;j<4;++j)
        {
          neighbors[i][j]=-1;
          const auto entry=first.emplace(crossings[ids[i]].get_arc(j),std::make_pair(i,j));
          if(entry.second) continue;
          const auto other=entry.first->second;
          neighbors[i][j]=other.first;
          neighbors[other.first][other.second]=i;
        }

    // A self-loop contributes nothing. Parallel arcs count separately.
    // An arc to an endpoint adds one permanent port when its crossing
    // enters the cut. The true terminal connections stay in the sweep.
    struct Cut
    {
      std::array<signed char,capacity> change{};
      std::array<std::uint64_t,capacity/64> taken{};
      std::vector<int> fringe;
      double work=0;
      int width=0;
    };
    struct Extension
    {
      int parent,vertex;
      double work,rank;
      std::uint64_t hash;
    };
    std::vector<Cut> beam(1),next;
    beam.reserve(breadth);
    next.reserve(breadth);
    for(int i=0;i<n;++i)
      {
        const auto& row=neighbors[i];
        beam[0].change[i]=4-std::count(row.begin(),row.end(),i);
        beam[0].fringe.push_back(i);
      }

    std::vector<Extension> options;
    std::vector<std::pair<int,int>> path(n*breadth);
    for(int depth=0;depth<n;++depth)
      {
        if(deadline.expired()) throw std::runtime_error("Decorated frontier: Timeout.");
        options.clear();
        next.clear();
        for(int k=0;k<static_cast<int>(beam.size());++k)
          {
            const auto& cut=beam[k];
            int best=4;
            for(int v:cut.fringe) best=std::min<int>(best,cut.change[v]);
            // Prefer closing the cut. If no contraction is available,
            // allow an extra pair of ports to escape a local minimum.
            const int bound=best<0 ? best : best+2;
            // Only relative scores matter. Bound the exponent even for
            // a maximally wide 512-crossing graph.
            const double work=cut.work+std::ldexp(double(depth+1),std::min(960,cut.width));
            for(int v:cut.fringe) if(cut.change[v]<=bound)
              {
                const int width=cut.width+cut.change[v];
                // Charge the proposed separator for a short horizon.
                const double rank=work+std::ldexp(4.*(depth+2),std::min(960,width));
                std::uint64_t hash=0;
                for(int j=0;j<words;++j)
                  {
                    const auto bit=v/64==j ? std::uint64_t(1)<<(v%64) : 0;
                    hash=(hash^(cut.taken[j]|bit))*0x9e3779b97f4a7c15ULL;
                  }
                options.push_back({k,v,work,rank,hash});
              }
          }
        std::sort(options.begin(),options.end(),[](const Extension& a,const Extension& b) {
          if(a.rank!=b.rank) return a.rank<b.rank;
          if(a.hash!=b.hash) return a.hash<b.hash;
          if(a.parent!=b.parent) return a.parent<b.parent;
          return a.vertex<b.vertex;
        });
        // Identical vertex sets have identical possible continuations.
        // Keep the cheapest prefix, comparing all bits on a hash match.
        std::array<std::uint64_t,128> hashes{};
        for(const auto& choice:options)
          {
            const auto& parent=beam[choice.parent];
            const int v=choice.vertex;
            auto taken=parent.taken;
            taken[v/64]|=std::uint64_t(1)<<(v%64);
            bool seen=false;
            for(std::size_t i=0;i<next.size();++i)
              if(hashes[i]==choice.hash && taken==next[i].taken) { seen=true; break; }
            if(seen) continue;
            hashes[next.size()]=choice.hash;
            path[depth*breadth+next.size()]={choice.parent,v};
            next.push_back(parent);
            auto& cut=next.back();
            cut.taken=taken;
            cut.work=choice.work;
            cut.width+=cut.change[v];
            constexpr int processed=5; // all valid changes lie in [-4,4]
            cut.change[v]=processed;
            if(!depth) cut.fringe.clear();
            else cut.fringe.erase(std::find(cut.fringe.begin(),cut.fringe.end(),v));
            for(int u:neighbors[v]) if(u>=0 && cut.change[u]!=processed)
              {
                if(std::find(cut.fringe.begin(),cut.fringe.end(),u)==cut.fringe.end())
                  cut.fringe.push_back(u);
                cut.change[u]-=2;
              }
            if(next.size()==breadth) break;
          }
        if(next.empty()) return {}; // no connected continuation
        beam.swap(next);
      }
    SeparatorOrder result;
    result.work=beam.front().work;
    result.remaining.reserve(n);
    int k=0;
    for(int i=n-1;i>=0;--i)
      {
        const auto step=path[i*breadth+k];
        result.remaining.push_back(ids[step.second]);
        k=step.first;
      }
    return result;
  }
}
#endif
