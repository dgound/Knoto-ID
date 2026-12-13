#ifndef KNOTOID_DECORATED_ORDER_HH
#define KNOTOID_DECORATED_ORDER_HH

#include "PlanarDiagram.hh"
#include "PolynomialDeadline.hh"
#include <algorithm>
#include <array>
#include <boost/multiprecision/integer.hpp>
#include <cstdint>
#include <map>
#include <vector>

// Only permute the order of the two-term smoothing sums. Arc numbers,
// crossing orientations, marked arcs and terminal connections never move.
// A requested score enables the open-candidate search. Unscored calls
// preserve the original traversal (including for DBC and non-pass runs).
namespace decorated_frontier_detail
{
  // The greedy score 5*degree - 11*attached ranges from -24 to 20.
  // Each bucket holds crossing indices in traversal order. Selecting its
  // first or last bit reproduces the original forward/reverse tie breaks.
  class CrossingQueue
  {
    using Bits=std::uint64_t;
    std::array<std::array<Bits,4>,45> buckets{};
    Bits occupied=0;
  public:
    static constexpr std::size_t capacity=4*64;

    void insert(int v,int degree,int attached)
    {
      const int k=24+5*degree-11*attached;
      buckets[k][v/64]|=Bits(1)<<(v%64);
      occupied|=Bits(1)<<k;
    }

    void erase(int v,int degree,int attached)
    {
      const int k=24+5*degree-11*attached;
      auto& row=buckets[k];
      row[v/64]&=~(Bits(1)<<(v%64));
      if(!(row[0]|row[1]|row[2]|row[3])) occupied&=~(Bits(1)<<k);
    }

    int best(bool reverse) const
    {
      const auto& row=buckets[boost::multiprecision::lsb(occupied)];
      if(reverse)
        {
          int b=3;
          while(!row[b]) --b;
          return 64*b+boost::multiprecision::msb(row[b]);
        }
      int b=0;
      while(!row[b]) ++b;
      return 64*b+boost::multiprecision::lsb(row[b]);
    }
  };

  inline bool order_crossings(const std::vector<Crossing>& crossings,
                              std::vector<int>& remaining,bool cyclic,
                              const PolynomialDeadline& deadline,double* score=nullptr,
                              std::vector<double>* tail=nullptr)
  {
    // Bound the quadratic search. Callers use the original greedy traversal
    // outside this range.
    if(remaining.size()<16 || remaining.size()>CrossingQueue::capacity) return false;
    const int n=static_cast<int>(remaining.size());

    // Untouched terminal/arc pairs have fixed connectivity and contribute
    // no choices. Charge the terminal only after its crossing is processed.
    // This changes the cost model only. Both terminals remain in the DP.
    const bool effective=score && !cyclic;
    // Self loops never cross the cut. Keep parallel edges with multiplicity.
    std::vector<std::array<int,4>> neighbors(n);
    std::map<int,std::pair<int,int>> first;
    for(int i=0;i<n;++i)
      for(int p=0;p<4;++p)
        {
          neighbors[i][p]=-1;
          auto entry=first.emplace(crossings[remaining[i]].get_arc(p),std::make_pair(i,p));
          if(!entry.second)
            {
              const auto other=entry.first->second;
              neighbors[i][p]=other.first;
              neighbors[other.first][other.second]=i;
            }
        }

    const int initial=(cyclic || effective) ? 0 : 4;
    std::vector<int> degree(n),attached(n),position(n),width(n+1),order(n),best;
    std::vector<double> cost(2*n+5,1);
    for(std::size_t w=1;w<cost.size();++w) cost[w]=2*cost[w-1];
    auto delta=[&](int v,int cut) {
      int change=0;
      for(int u:neighbors[v]) if(u!=v)
        change+=(u<0 ? !effective : position[u]<cut) ? -1 : 1;
      return change;
    };
    auto measure=[&]() {
      double work=0;
      width[0]=initial;
      for(int i=0;i<n;++i) position[order[i]]=i;
      for(int i=0;i<n;++i)
        {
          width[i+1]=width[i]+delta(order[i],i);
          work+=(i+1)*cost[width[i]];
        }
      return work;
    };

    auto refine=[&](int peak_cap) {
      // Sift a crossing through adjacent cuts. Moving it earlier adds its
      // incident-edge delta to each traversed prefix, moving it later removes
      // that delta. Only those prefixes change. Never increase the peak cut.
      if(peak_cap>10)
        for(int pass=0;pass<(effective?4:3);++pass)
          {
            if(deadline.expired()) throw std::runtime_error("Decorated frontier: Timeout.");
            bool changed=false;
            // The initial measurement and each accepted move already
            // maintain every position and cut width.
            for(int k=0;k<n;++k)
              {
                const int i=pass%2 ? n-1-k : k;
                const int v=order[i];
                // A sift does not change the neighbor positions until a
                // move is accepted. Self-loops do not contribute to degree.
                const auto& adj=neighbors[v];
                auto rank=[&](int u) {
                  if(u==v) return n;
                  if(u<0) return effective ? n : -1;
                  return position[u];
                };
                const int a=rank(adj[0]),b=rank(adj[1]),c=rank(adj[2]),d=rank(adj[3]);
                auto local_delta=[&](int j) {
                  return degree[v]-2*((a<j)+(b<j)+(c<j)+(d<j));
                };
                int to=i;
                double gain=0,total=0;
                for(int j=i-1;j>=0;--j)
                  {
                    const int change=local_delta(j);
                    // Moving farther left can only increase this delta.
                    // No crossing adds more than four ports, so once it
                    // reaches four no later gain can beat the incumbent.
                    if(change==4) break;
                    const int w=width[j]+change;
                    if(w>peak_cap) break;
                    total+=(j+2)*(cost[width[j+1]]-cost[w]);
                    if(total>gain) { gain=total; to=j; }
                  }
                total=0;
                for(int j=i+1;j<n;++j)
                  {
                    const int change=local_delta(j+1);
                    if(change==-4) break;
                    const int w=width[j+1]-change;
                    if(w>peak_cap) break;
                    total+=(j+1)*(cost[width[j]]-cost[w]);
                    if(total>gain) { gain=total; to=j; }
                  }
                if(to!=i)
                  {
                    order.erase(order.begin()+i);
                    order.insert(order.begin()+to,v);
                    // The prefix through the last affected index contains
                    // the same vertices as before, so its cut is unchanged.
                    const int lo=std::min(i,to),hi=std::max(i,to);
                    for(int j=lo;j<=hi;++j) position[order[j]]=j;
                    for(int j=lo;j<hi;++j) width[j+1]=width[j]+delta(order[j],j);
                    changed=true;
                  }
              }
            if(!changed) break;
          }
    };

    // Try the original greedy order first, then grow from different seeds.
    // Favor small cuts, especially late in the sum when polynomials are wide.
    double best_work=0;
    int best_peak=0;
    const int seeds=std::min(n,effective?32:12);
    std::vector<int> initial_attached(n,0);
    for(int i=0;i<n;++i)
      for(int u:neighbors[i])
        {
          degree[i]+=u!=i;
          initial_attached[i]+=u<0 && !effective;
        }
    CrossingQueue queue;
    for(int trial=0;trial<=seeds;++trial)
      {
        if(deadline.expired()) throw std::runtime_error("Decorated frontier: Timeout.");
        attached=initial_attached;
        for(int i=0;i<n;++i) queue.insert(i,degree[i],attached[i]);
        for(int i=0;i<n;++i)
          {
            const int v=trial && i==0 ? (trial-1)*n/seeds : queue.best(effective && trial%2);
            order[i]=v;
            queue.erase(v,degree[v],attached[v]);
            attached[v]=-1;
            for(int u:neighbors[v]) if(u>=0 && attached[u]>=0)
              {
                queue.erase(u,degree[u],attached[u]);
                ++attached[u];
                queue.insert(u,degree[u],attached[u]);
              }
          }
        double work=measure();
        const int peak=*std::max_element(width.begin(),width.end());
        // Optimize each seed before comparing it. Peak effective width
        // alone is a poor predictor of decorated state growth.
        if(effective && peak>10) { refine(peak); work=measure(); }
        if(!trial || ((effective || peak<=best_peak) && work<best_work))
          {
            best=order; best_work=work; best_peak=peak;
            if(!effective && best_peak<=10) break;
          }
      }

    order=best;
    if(effective)
      {
        *score=best_work;
        if(tail)
          {
            measure();
            // Build from the end to avoid subtracting large nearly equal
            // scores. Index by the number of unprocessed crossings.
            tail->assign(n+1,0);
            for(int j=n-1;j>=0;--j) (*tail)[n-j]=(*tail)[n-j-1]+(j+1)*cost[width[j]];
          }
      }
    else if(best_peak>10) { measure(); refine(best_peak); }
    // The evaluator consumes this vector from the back.
    const auto original=remaining;
    for(int i=0;i<n;++i) remaining[n-1-i]=original[order[i]];
    return true;
  }
}
#endif
