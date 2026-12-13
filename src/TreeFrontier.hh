#ifndef KNOTOID_EXPERIMENTAL_TREE_FRONTIER_HH
#define KNOTOID_EXPERIMENTAL_TREE_FRONTIER_HH

#include "DecoratedFrontier.hh"

// Opt-in contraction tree over intervals of a crossing order. The leaves
// run the ordinary exact sweep on disjoint sets of crossings. Each internal
// node consumes their common arcs and sums equal decorated boundary states.
namespace tree_frontier {
using namespace decorated_frontier_detail;
using Piece=PackedSweep;

struct Budget
{
  std::size_t states=65536, slots=4194304;
  Budget excluding(const Piece& p) const
  {
    if(p.current_states>=states || p.current_coefficients>=slots)
      throw FrontierLimit("Tree storage exhausted");
    return {states-p.current_states,slots-p.current_coefficients};
  }
};

struct Evaluator
{
  const std::vector<Crossing>& cr;
  bool cyclic, arrow;
  const std::set<int>& marked;
  const PolynomialDeadline& deadline;
  std::size_t joins=0,pairs=0;
  std::vector<int> order;
  Piece::Workspace workspace;
  struct Plan { double cost=0,rows=1; int split=-1; };
  std::vector<std::vector<Plan>> plan;

  Evaluator(const std::vector<Crossing>& crossings,bool closed,bool use_arrow,
            const std::set<int>& marked_arcs,const PolynomialDeadline& limit)
    : cr(crossings),cyclic(closed),arrow(use_arrow),marked(marked_arcs),deadline(limit) {}

  void check() const
  {
    if(deadline.expired()) throw std::runtime_error("Tree frontier: Timeout.");
  }

  // Keep a packed sweep for single-crossing extensions. A genuine
  // binary join needs to pay for a Cartesian product of winding rows.
  void partition(const std::vector<int>& initial)
  {
    const int n=order.size();
    plan.assign(n+1,std::vector<Plan>(n+1));
    for(int i=0;i<n;++i)
      {
        check();
        std::set<int> cut;
        if(!i) cut.insert(initial.begin(),initial.end());
        double linear=0;
        for(int j=i+1;j<=n;++j)
          {
            for(int k=0;k<4;++k)
              {
                int arc=cr[order[j-1]].get_arc(k);
                if(!cut.erase(arc)) cut.insert(arc);
              }
            const int ports=int(cut.size());
            const double rows=std::min(2*plan[i][j-1].rows,
              std::exp2((arrow ? 0.95 : 0.75)*std::max(0,ports-2)));
            linear+=2*plan[i][j-1].rows*(j-i);
            plan[i][j]={linear,rows,-1};
          }
      }
    for(int len=2;len<=n;++len)
      {
        check();
        for(int i=0,j=len;j<=n;++i,++j)
          {
            auto& p=plan[i][j];
            // The linear frontier already exhausted its budget. Require
            // a different evaluation at the root, even if it costs more.
            if(len==n) p.cost=std::numeric_limits<double>::infinity();
            for(int k=i+1;k<j;++k)
              {
                const auto& a=plan[i][k];
                const auto& b=plan[k][j];
                const double cost=a.cost+b.cost+a.rows*b.rows*(len+(k-i)*(j-k));
                if(cost<p.cost) { p.cost=cost; p.split=k; }
              }
          }
      }
  }

  Piece start_piece(bool terminals)
  {
    if(terminals) return Piece(cr,cyclic,deadline);
    Piece out({},true,deadline);
    out.states.terms.emplace_back();
    out.states.terms[0].emplace_back(0,Laurent(1));
    return out;
  }

  // Use only the checked sum/shift operations of the production Laurent
  // type. Binary doubling also works for coefficients beyond 64 bits.
  Laurent product(const Laurent& a,const Laurent& b)
  {
    check();
    if(a.size()<b.size()) return product(b,a);
    const auto factor=b.dense();
    Laurent result;
    for(std::size_t j=0;j<factor.coefficients.size();++j)
      {
        if(!(j%16)) check();
        auto c=factor.coefficients[j];
        if(!c) continue;
        Laurent power;
        if(c<0)
          {
            // -a = delta*A^2*a + A^4*a in compressed exponent units.
            // Construct the negative without direct coefficient access.
            Laurent delta=a;
            delta.multiply_delta();
            power.add_shifted(delta,1);
            power.add_shifted(a,2);
            c=-c;
          }
        else if(c==1)
          { result.add_shifted(a,factor.offset+long(j)); continue; }
        else power=a;
        while(c!=0)
          {
            if((c&1)!=0) result.add_shifted(power,factor.offset+long(j));
            c>>=1;
            if(c!=0) power.add_shifted(power,0);
          }
      }
    return result;
  }

  Piece join(const Piece& a,const Piece& b,Budget budget)
  {
    ++joins;
    budget=budget.excluding(a).excluding(b);
    if(b.current_states && a.current_states>1000000/b.current_states)
      throw FrontierLimit("Tree join pair limit");
    Piece out({},true,deadline);
    std::vector<int> labels=a.boundary;
    labels.insert(labels.end(),b.boundary.begin(),b.boundary.end());
    const int start=a.boundary.size(),n=labels.size();
    std::vector<int> mate(n,-1),parity(n),port(n,-1),ends;
    std::map<int,int> exposed;
    for(int v=0;v<n;++v)
      {
        auto found=exposed.emplace(labels[v],v);
        if(found.second) continue;
        const int u=found.first->second;
        if(u>=start || v<start || labels[v]<0) throw std::logic_error("Invalid shared arc");
        mate[u]=v; mate[v]=u;
        parity[u]=parity[v]=marked.count(labels[v]);
        exposed.erase(found.first);
      }
    for(auto entry:exposed)
      {
        port[entry.second]=out.boundary.size();
        out.boundary.push_back(entry.first);
        ends.push_back(entry.second);
      }
    out.active.insert(out.boundary.begin(),out.boundary.end());
    out.current_states=out.current_coefficients=0;
    out.steps=a.steps+b.steps;
    PackedKey key(2*ends.size());
    LayerIndex<PackedKey> index;
    index.reset(out.states,key.size(),std::min(budget.states,a.current_states*b.current_states));
    std::vector<char> visited(n);
    for(std::size_t l=0;l<a.states.terms.size();++l)
      for(std::size_t r=0;r<b.states.terms.size();++r)
      {
        if(!r) check();
        if(a.states.terms[l].empty()) break;
        if(b.states.terms[r].empty()) continue;
        if(!(pairs++%64)) check();
        const auto* x=a.states.key(l);
        const auto* y=b.states.key(r);
        std::fill(visited.begin(),visited.end(),0);
        int winding=0;
        int circles=0;
        auto trace=[&](int first) {
          int word=0,odd=0,v=first;
          for(;;)
            {
              if(visited[v]) throw std::logic_error("Broken tree matching");
              visited[v]=1;
              const auto* state=v<start ? x : y;
              const int offset=v<start ? 0 : start;
              const int index=2*(v-offset);
              const int u=offset+state[index]/2;
              if(u<0 || u>=n || visited[u]) throw std::logic_error("Invalid tree partner");
              visited[u]=1;
              word=concatenate_words(word,state[index+1]);
              odd^=state[index]&1;
              if(mate[u]<0)
                {
                  const int l=port[first],r=port[u];
                  if(l<0) throw std::logic_error("Circle reached an external port");
                  key[2*l]=2*r+odd; key[2*l+1]=word;
                  key[2*r]=2*l+odd; key[2*r+1]=reverse_word(word);
                  return;
                }
              // A cut arc was still exposed on both children. Count it
              // exactly once as it disappears from the parent boundary.
              odd^=parity[u];
              v=mate[u];
              if(v==first) break;
            }
          if(odd) ++winding; else ++circles;
        };
        for(int v:ends) if(!visited[v]) trace(v);
        for(int v=0;v<n;++v) if(!visited[v]) trace(v);
        const auto row=index.find_or_insert(out.states,key);
        auto& sums=out.states.terms[row];
        for(const auto& ta:a.states.terms[l]) for(const auto& tb:b.states.terms[r])
          {
            check();
            auto p=product(ta.second,tb.second);
            for(int k=0;k<circles;++k) p.multiply_delta();
            auto* term=sums.find_or_insert(winding+ta.first+tb.first);
            auto& sum=term->second;
            if(sum.empty()) ++out.current_states;
            out.current_coefficients-=sum.size();
            if(sum.empty()) sum=std::move(p);
            else sum.add_shifted(p,0);
            out.current_coefficients+=sum.size();
            if(sum.empty()) { sums.erase(term); --out.current_states; }
            if(out.current_coefficients>budget.slots || out.current_states>budget.states)
              throw FrontierLimit("Tree output exceeds budget");
          }
        if(sums.empty()) index.erase_empty(key,row);
      }
    return out;
  }

  Piece evaluate(int i,int j,Budget budget)
  {
    check();
    // Collapse a chain of one-crossing extensions into one sweep.
    // Its initial state is either a leaf or the result of a binary join.
    int end=j;
    while(end-i>1 && plan[i][end].split==end-1 &&
          !(end==int(order.size()) && !i)) --end;
    const int k=plan[i][end].split;
    Piece piece({},true,deadline);
    if(k<0)
      {
        piece=start_piece(!i);
        end=i;
      }
    else
      {
        auto left=evaluate(i,k,budget);
        auto right=evaluate(k,end,budget.excluding(left));
        piece=join(left,right,budget);
      }
    piece.steps=j-i;
    piece.ordered=true;
    piece.remaining.assign(order.begin()+end,order.begin()+j);
    std::reverse(piece.remaining.begin(),piece.remaining.end());
    FrontierStatistics stats;
    if(end!=j)
      piece.advance(cr,arrow,marked,budget.states,budget.slots,deadline,stats,
                    std::numeric_limits<std::size_t>::max(),&workspace);
    return piece;
  }

  Sweep::Result run(Budget budget={})
  {
    check();
    Sweep seed(cr,cyclic,deadline,!cyclic);
    if(!seed.steps) return seed.finish(cyclic);
    if(seed.steps>SeparatorOrder::capacity) throw FrontierLimit("Tree planner crossing limit");
    seed.use_separator_order(cr,deadline);
    order.assign(seed.remaining.rbegin(),seed.remaining.rend());
    partition(seed.boundary);
    auto root=evaluate(0,order.size(),budget);
    if(root.boundary!=(cyclic ? Key{} : Key{-2,-1})) throw std::logic_error("Unclosed tree boundary");
    auto result=root.finish(cyclic);
    check();
    return result;
  }
};
}
#endif
