#ifndef KNOTOID_DECORATED_ORDER_HH
#define KNOTOID_DECORATED_ORDER_HH

#include "PlanarDiagram.hh"
#include "PolynomialDeadline.hh"
#include <algorithm>
#include <array>
#include <map>
#include <vector>

// Only permute the order of the two-term smoothing sums. Arc numbers,
// crossing orientations, marked arcs and terminal connections never move.
// Deliberately independent of the cost comparison used to select pass moves.
namespace decorated_frontier_detail
{
  inline bool order_crossings(const std::vector<Crossing>& crossings,
                              std::vector<int>& remaining,bool cyclic,
                              const PolynomialDeadline& deadline)
  {
    // Bound the quadratic search. Callers use the original greedy traversal
    // outside this range.
    if(remaining.size()<16 || remaining.size()>256) return false;
    const int n=static_cast<int>(remaining.size());

    // A missing neighbor (-1) is a terminal that is already in the cut.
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

    const int initial=cyclic ? 0 : 4;
    std::vector<int> degree(n),attached(n),position(n),width(n+1),order(n),best;
    std::vector<double> cost(2*n+5,1);
    for(std::size_t w=1;w<cost.size();++w) cost[w]=2*cost[w-1];
    auto delta=[&](int v,int cut) {
      int change=0;
      for(int u:neighbors[v]) if(u!=v)
        change+=(u<0 || position[u]<cut) ? -1 : 1;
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

    // Try the original greedy order first, then grow from different seeds.
    // Favor small cuts, especially late in the sum when polynomials are wide.
    double best_work=0;
    int best_peak=0;
    const int seeds=std::min(n,12);
    for(int trial=0;trial<=seeds;++trial)
      {
        if(deadline.expired()) throw std::runtime_error("Decorated frontier: Timeout.");
        for(int i=0;i<n;++i)
          {
            degree[i]=attached[i]=0;
            for(int u:neighbors[i])
              {
                degree[i]+=u!=i;
                attached[i]+=u<0;
              }
          }
        for(int i=0;i<n;++i)
          {
            int v=-1,score=100;
            if(trial && i==0) v=(trial-1)*n/seeds;
            else for(int j=0;j<n;++j) if(attached[j]>=0)
              {
                const int value=5*(degree[j]-2*attached[j])-attached[j];
                if(value<score) { score=value; v=j; }
              }
            order[i]=v;
            attached[v]=-1;
            for(int u:neighbors[v]) if(u>=0 && attached[u]>=0) ++attached[u];
          }
        const double work=measure();
        const int peak=*std::max_element(width.begin(),width.end());
        if(!trial || (peak<=best_peak && work<best_work))
          {
            best=order; best_work=work; best_peak=peak;
            if(best_peak<=10) break;
          }
      }

    // Sift a crossing through adjacent cuts. Moving it earlier adds its
    // incident-edge delta to each traversed prefix, moving it later removes
    // that delta. Only those prefixes change. Never increase the peak cut.
    order=best;
    if(best_peak>10)
      for(int pass=0;pass<3;++pass)
        {
          if(deadline.expired()) throw std::runtime_error("Decorated frontier: Timeout.");
          bool changed=false;
          measure();
          for(int k=0;k<n;++k)
            {
              const int i=pass%2 ? n-1-k : k;
              const int v=order[i];
              int to=i;
              double gain=0,total=0;
              for(int j=i-1;j>=0;--j)
                {
                  const int w=width[j]+delta(v,j);
                  if(w>best_peak) break;
                  total+=(j+2)*(cost[width[j+1]]-cost[w]);
                  if(total>gain) { gain=total; to=j; }
                }
              total=0;
              for(int j=i+1;j<n;++j)
                {
                  const int w=width[j+1]-delta(v,j+1);
                  if(w>best_peak) break;
                  total+=(j+1)*(cost[width[j]]-cost[w]);
                  if(total>gain) { gain=total; to=j; }
                }
              if(to!=i)
                {
                  order.erase(order.begin()+i);
                  order.insert(order.begin()+to,v);
                  measure();
                  changed=true;
                }
            }
          if(!changed) break;
        }
    // The evaluator consumes this vector from the back.
    const auto original=remaining;
    for(int i=0;i<n;++i) remaining[n-1-i]=original[order[i]];
    return true;
  }
}
#endif
