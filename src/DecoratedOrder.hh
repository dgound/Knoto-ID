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
// A requested score enables the open-candidate search. Unscored calls
// preserve the original traversal (including for DBC and non-pass runs).
namespace decorated_frontier_detail
{
  inline bool order_crossings(const std::vector<Crossing>& crossings,
                              std::vector<int>& remaining,bool cyclic,
                              const PolynomialDeadline& deadline,double* score=nullptr)
  {
    // Bound the quadratic search. Callers use the original greedy traversal
    // outside this range.
    if(remaining.size()<16 || remaining.size()>256) return false;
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
                    if(w>peak_cap) break;
                    total+=(j+2)*(cost[width[j+1]]-cost[w]);
                    if(total>gain) { gain=total; to=j; }
                  }
                total=0;
                for(int j=i+1;j<n;++j)
                  {
                    const int w=width[j+1]-delta(v,j+1);
                    if(w>peak_cap) break;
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
    };

    // Try the original greedy order first, then grow from different seeds.
    // Favor small cuts, especially late in the sum when polynomials are wide.
    double best_work=0;
    int best_peak=0;
    const int seeds=std::min(n,effective?32:12);
    for(int trial=0;trial<=seeds;++trial)
      {
        if(deadline.expired()) throw std::runtime_error("Decorated frontier: Timeout.");
        for(int i=0;i<n;++i)
          {
            degree[i]=attached[i]=0;
            for(int u:neighbors[i])
              {
                degree[i]+=u!=i;
                attached[i]+=u<0 && !effective;
              }
          }
        for(int i=0;i<n;++i)
          {
            int v=-1,best_value=100;
            if(trial && i==0) v=(trial-1)*n/seeds;
            else for(int q=0;q<n;++q)
              {
                const int j=effective && trial%2 ? n-1-q : q;
                if(attached[j]<0) continue;
                const int value=5*(degree[j]-2*attached[j])-attached[j];
                if(value<best_value) { best_value=value; v=j; }
              }
            order[i]=v;
            attached[v]=-1;
            for(int u:neighbors[v]) if(u>=0 && attached[u]>=0) ++attached[u];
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
    if(effective) *score=best_work;
    else refine(best_peak);
    // The evaluator consumes this vector from the back.
    const auto original=remaining;
    for(int i=0;i<n;++i) remaining[n-1-i]=original[order[i]];
    return true;
  }
}
#endif
