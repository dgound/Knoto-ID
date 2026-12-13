#include "Polygon.hh"
#include "InPlacePassMoves.hh"
#include <random>

// Compare pooled subscriptions with ordinary FIFO vectors, including pruning
// across block boundaries, recycled blocks, and independent engine copies.
static void dependency_storage()
{
  pass_moves_detail::PassDependencies pool; pool.resize(31);
  std::vector<std::vector<std::pair<int,int>>> reference(31);
  std::mt19937 random(91271);
  for(int i=0;i<30000;++i) {
    const int f=random()%31,op=random()%20;
    if(op<17) {
      const auto item=std::make_pair(int(random()%100),i);
      pool.append(f,item); reference[f].push_back(item);
    } else if(op<19) {
      const int remainder=random()%3;
      const auto keep=[&](const std::pair<int,int>& item){ return item.first%3==remainder; };
      const auto old=reference[f].size();
      reference[f].erase(std::remove_if(reference[f].begin(),reference[f].end(),
        [&](const std::pair<int,int>& item){ return !keep(item); }),reference[f].end());
      if(pool.prune(f,keep)!=old-reference[f].size()) throw std::logic_error("dependency pruning count");
    } else { pool.clear(f); reference[f].clear(); }
    std::vector<std::pair<int,int>> actual;
    pool.each(f,[&](const std::pair<int,int>& item){ actual.push_back(item); });
    if(actual!=reference[f] || pool.size(f)!=actual.size()) throw std::logic_error("dependency FIFO order");
    if(i%1000==0) {
      auto copy=pool; copy.clear(f); copy.append(f,{-1,-1}); actual.clear();
      pool.each(f,[&](const std::pair<int,int>& item){ actual.push_back(item); });
      if(actual!=reference[f]) throw std::logic_error("dependency copy shares storage");
    }
  }
}

// Epoch shortcuts must match unconditional pruning, including invalidation,
// generation reuse, empty/recycled lists and unchanged logical budget counts.
static void validated_dependencies()
{
  pass_moves_detail::PassDependencies pool,reference;
  pool.resize(31); reference.resize(31);
  std::vector<int> generation(47,0);
  std::vector<bool> valid(47,false);
  std::mt19937 random(615912);
  const auto keep=[&](const std::pair<int,int>& item) {
    return valid[item.first] && generation[item.first]==item.second;
  };
  for(int i=0;i<50000;++i) {
    const int f=random()%31,c=random()%47,op=random()%10;
    if(op<6) {
      if(!valid[c]) { ++generation[c]; valid[c]=true; }
      const auto item=std::make_pair(c,generation[c]);
      pool.append(f,item); reference.append(f,item);
    } else if(op<8) {
      if(valid[c]) pool.invalidate();
      valid[c]=false;
      if(op==7) ++generation[c];
    } else if(op==8) {
      if(pool.prune_validated(f,keep)!=reference.prune(f,keep))
        throw std::logic_error("validated dependency count");
      int calls=0;
      if(pool.prune_validated(f,[&](const std::pair<int,int>& item){ ++calls; return keep(item); }) || calls)
        throw std::logic_error("unchanged dependency list was rescanned");
    } else { pool.clear(f); reference.clear(f); }
    const int begin=i%127==0?0:f,end=i%127==0?31:f+1;
    for(int face=begin;face<end;++face) {
      std::vector<std::pair<int,int>> actual,expected;
      pool.each(face,[&](const std::pair<int,int>& item){ actual.push_back(item); });
      reference.each(face,[&](const std::pair<int,int>& item){ expected.push_back(item); });
      if(actual!=expected || pool.size(face)!=reference.size(face))
        throw std::logic_error("validated dependency FIFO/budget mismatch");
    }
    if(i%997==0) {
      auto copy=pool;
      copy.invalidate();
      if(copy.prune_validated(f,keep)!=reference.prune(f,keep))
        throw std::logic_error("validated dependency copy mismatch");
      pool.prune_validated(f,keep);
    }
  }
}

// Exercise ties, duplicate inserts, arbitrary erasure, recycling and copies.
static void priority_storage()
{
  pass_moves_detail::PassMovePriorityQueue queue; queue.resize(127);
  std::set<std::pair<std::uint64_t,int>> reference;
  std::vector<int> key(127,-1);
  std::mt19937 random(91572);
  for(int i=0;i<50000;++i) {
    int c=random()%127,op=random()%5;
    if(op<3) {
      int priority=random()%31;
      queue.insert(priority,c);
      if(key[c]<0) { key[c]=priority; reference.insert({priority,c}); }
    } else if(op==3) {
      queue.erase(c);
      if(key[c]>=0) { reference.erase({key[c],c}); key[c]=-1; }
    } else if(!reference.empty()) {
      int expected=reference.begin()->second;
      if(queue.pop()!=expected) throw std::logic_error("priority queue ordering");
      reference.erase(reference.begin()); key[expected]=-1;
    }
    if(queue.empty()!=reference.empty()) throw std::logic_error("priority queue emptiness");
    if(i%97==0) {
      auto copy=queue;
      for(auto item:reference) if(copy.pop()!=item.second) throw std::logic_error("priority queue copy/order");
      if(!copy.empty()) throw std::logic_error("priority queue excess entries");
    }
  }
}

int main(int argc,char** argv)
{
  if(argc!=2) return 2;
  try {
    dependency_storage();
    validated_dependencies();
    priority_storage();
    {
      Polygon polygon(std::string(argv[1])+"/knoodle_runtime_inputs/monotone-128.xyz",true,false);
      auto d=polygon.get_planar_diagram(.23,.47,1,false); d.simplify(); d.create_regions();
      pass_moves_detail::InPlacePassEngine engine(d.get_crossings(),true,false,true);
      engine.simplify();
      std::cout<<"closed loop control: "<<engine.stats.loop_collapses<<" collapses, "<<engine.stats.searches<<" searches\n";
      if(!engine.export_diagram().empty() || !engine.stats.loop_collapses || engine.stats.searches)
        throw std::logic_error("closed loop shortcut fell back to general searching");
    }
    std::mt19937 rng(820513);
    std::uniform_real_distribution<double> value(-1,1);
    std::uint64_t passes=0,reductions=0,darts=0,loops[3]={0,0,0},searches=0,pops=0;
    std::uint64_t improved[3][4]={};
    std::uint64_t fingerprint=14695981039346656037ULL;
    const auto hash_integer=[&](int value) {
      const auto bits=static_cast<std::uint32_t>(value);
      for(int byte=0;byte<4;++byte) { fingerprint^=(bits>>(8*byte))&255; fingerprint*=1099511628211ULL; }
    };
    int diagrams=0;
    for(int trial=0;trial<700;++trial) {
      int n=8+trial%65;
      std::vector<double> x(n),y(n),z(n);
      for(int i=0;i<n;++i) { x[i]=value(rng); y[i]=value(rng); z[i]=value(rng); }
      for(int family=0;family<3;++family) for(int reverse=0;reverse<2;++reverse) {
        Polygon polygon(x,y,z,family==0,false);
        auto diagram=polygon.get_planar_diagram(.23,.47,1,family==2);
        if(reverse) diagram.change_orientation();
        diagram.simplify(); diagram.create_regions();
        if(diagram.get_nb_crossings(true)<2) continue;
        pass_moves_detail::InPlacePassEngine engine(diagram.get_crossings(),family==0,family==2,true);
        engine.simplify(); engine.audit();
        auto same_graph=engine;
        if(same_graph.finish_exhaustively()!=0) {
          std::cerr<<"same graph scheduler failure trial="<<trial<<" family="<<family<<" reverse="<<reverse<<"\n";
          throw std::logic_error("missed move before export");
        }
        auto cr=engine.export_diagram(); PlanarDiagram result(cr,family==2);
        hash_integer(cr.size());
        for(const auto& c:cr) for(int value:{c.arc0,c.arc1,c.arc2,c.arc3,c.region01,c.region12,c.region23,c.region30})
          hash_integer(value);
        // A fresh exhaustive restart-from-first scheduler is independent of
        // the local worklist and its dependency invalidations. No enabled
        // shortcut or pass may remain when the local engine reports done.
        result.create_regions();
        if(result.get_nb_crossings(true)>1) {
          pass_moves_detail::InPlacePassEngine exhaustive(result.get_crossings(),family==0,family==2,true,false);
          if(exhaustive.simplify()!=0) {
            std::cerr<<"trial="<<trial<<" family="<<family<<" reverse="<<reverse<<" loops="<<engine.stats.loop_collapses<<"\n";
            result.save_to_file_extended_gauss_code(std::cerr,true); std::cerr<<"\n";
            auto smaller=exhaustive.export_diagram(); PlanarDiagram reduced(smaller,family==2);
            reduced.save_to_file_extended_gauss_code(std::cerr,true); std::cerr<<"\n";
            throw std::logic_error("local scheduling missed an enabled move");
          }
        }
        if(trial<10 || trial==55) {
          // Force the bounded-memory fallback: failures have no subscriptions,
          // so a final sweep must recover remotely enabled moves.
          pass_moves_detail::InPlacePassEngine bounded(diagram.get_crossings(),family==0,family==2,true,true,0);
          bounded.simplify();
          auto proof=bounded;
          if(proof.finish_exhaustively()!=0) throw std::logic_error("bounded scheduler missed a move");
        }
        improved[family][0]+=engine.stats.filled_disks;
        improved[family][1]+=engine.stats.subpasses;
        improved[family][2]+=engine.stats.side_passes;
        improved[family][3]+=engine.stats.triangle_reductions;
        loops[family]+=engine.stats.loop_collapses;
        searches+=engine.stats.searches; pops+=engine.stats.queue_pops;
        if(!result.check() || result.simplify_with_pass_moves()!=0)
          throw std::logic_error("in-place output invalid or not at fixed point");
        passes+=engine.stats.passes; reductions+=engine.stats.local_reductions;
        darts+=engine.stats.retraced_darts; ++diagrams;
      }
    }
    std::cout<<diagrams<<" audited diagrams; "<<passes<<" passes; "<<reductions
             <<" local reductions; "<<darts<<" locally retraced darts; loops knot/sphere/plane "
             <<loops[0]<<"/"<<loops[1]<<"/"<<loops[2]<<"; "<<searches<<" searches; "<<pops<<" queue pops\n";
    for(int family=0;family<3;++family) if(!loops[family]) throw std::logic_error("loop shortcuts untested in a mode");
    std::cout<<"Diagram fingerprint: "<<std::hex<<fingerprint<<std::dec<<'\n';
    for(int family=0;family<3;++family) {
      std::cout<<"family "<<family<<" filled/subpass/side/triangle";
      for(auto n:improved[family]) {
        std::cout<<" "<<n;
        if((n>0)!=(family!=0)) throw std::logic_error("protected pass coverage");
      }
      std::cout<<"\n";
    }
    // Open diagrams now include certified reductions after the queue stalls.
    // Pin the resulting schedule as well as the fixed point and topology.
    if(fingerprint!=0xbb8b5f7d95ca9af2ULL) throw std::logic_error("pass route/schedule changed from baseline");
  } catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
