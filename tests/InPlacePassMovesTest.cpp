#include "Polygon.hh"
#include "InPlacePassMoves.hh"
#include <random>

int main(int argc,char** argv)
{
  if(argc!=2) return 2;
  try {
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
  } catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
