// A single process per curve and surface. Each strategy sees the same RNG state.
#include "DoubleBranchedCover.hh"
#include "PassMoveEvaluation.hh"
#include "Polygon.hh"
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>

using Clock=std::chrono::steady_clock;
double elapsed(Clock::time_point from,Clock::time_point to) {
  return std::chrono::duration<double>(to-from).count();
}

int main(int argc,char** argv) {
  if(argc!=6) return 2;
  const std::string mode=argv[3];
  const bool dbc=mode=="dbc", closed=mode=="rays", planar=dbc || mode=="planar";
  const bool arrow=mode=="planar" || mode=="sphere";
  if(!dbc && !closed && !arrow) return 2;

  random_generator.seed(std::stoul(argv[4]));
  Polygon original(argv[1],closed,false);
  std::ifstream directions(argv[2]);
  std::cout<<"direction\tarm\tstatus\tproduction_path\tadaptive\traw\tcrossings\twidth\tprojection_s\tsimplify_s\tpoly_s\tpolynomial\tgauss\n"
           <<std::setprecision(12);
  int count=0;
  double x,y,z;
  const std::string sequence=argv[5];
  while(directions>>x>>y>>z) {
    ++count;
    const auto begin=Clock::now();
    Polygon curve=original;
    curve.set_closure(x,y,z,closed?"rays":"open");
    curve.simplify_polygon(x,y,z);
    auto initial=curve.get_planar_diagram(x,y,z,planar);
    const auto projected=Clock::now();
    if(initial.is_cyclic()!=closed || initial.is_planar()!=planar)
      throw std::logic_error("Wrong projection domain");
    const auto rng=random_generator;
    auto next_rng=rng;
    const auto complexity=dbc ? double_branched_cover_frontier_complexity : diagram_frontier_complexity;
    const std::string order=sequence.substr(2*(count-1),2);
    auto check=order;
    std::sort(check.begin(),check.end());
    if(check!="GP") return 2;
    std::string expected;
    for(char arm:order) {
      random_generator=rng;
      auto diagram=initial;
      const auto start=Clock::now();
      PassMoveEvaluation passes;
      DBCPassEvaluation cover;
      bool full=(arm=='P');
      const int moves=full?100000:0;
      if(dbc) cover.prepare(diagram,moves,2000);
      else passes.prepare(diagram,moves,2000,arrow,"auto");
      const auto prepared=Clock::now();
      const bool adaptive=passes.pending();
      Polynomial value;
      std::string status="ok";
      try {
        value=dbc ? cover.evaluate(diagram,1,"auto") : passes.evaluate(diagram,arrow,"auto",1);
      } catch(const FrontierLimit&) {
        status="limit";
      } catch(const std::length_error& e) {
        if(!dbc || std::string(e.what())!="DoubleBranchedCover: exhaustive state count exceeds machine mask width") throw;
        status="dbc_limit";
      } catch(const std::runtime_error& e) {
        if(std::string(e.what()).find("Timeout.")==std::string::npos) throw;
        status="timeout";
      }
      const auto stop=Clock::now();
      if(arm=='P') next_rng=random_generator;
      if(diagram.is_cyclic()!=closed || diagram.is_planar()!=planar || !diagram.check())
        throw std::logic_error("Invalid output diagram");
      const std::string poly=status=="ok"?value.to_string():"";
      if(status=="ok") {
        if(poly.empty() || (!expected.empty() && expected!=poly))
          throw std::logic_error("Invariant mismatch on "+mode+" direction "+std::to_string(count)+" arm "+arm);
        expected=poly;
      }
      std::ostringstream gauss;
      diagram.save_to_file_extended_gauss_code(gauss,true);
      std::cout<<count<<'\t'<<arm<<'\t'<<status<<'\t'<<full<<'\t'<<adaptive<<'\t'
               <<initial.get_nb_crossings(true)<<'\t'<<diagram.get_nb_crossings(true)<<'\t'
               <<complexity(diagram).max_boundary<<'\t'
               <<elapsed(begin,projected)<<'\t'<<elapsed(start,prepared)<<'\t'<<elapsed(prepared,stop)<<'\t'
               <<poly<<'\t'<<gauss.str()<<std::endl;
    }
    random_generator=next_rng;
  }
  return count && directions.eof()?0:2;
}
