// Paired replay with no dependency on previously solved directions.
// Usage: benchmark_r35_holdout input.xyz directions.txt mode seed [direction]
#include "DoubleBranchedCover.hh"
#include "PassMoveEvaluation.hh"
#include "Polygon.hh"
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>

int main(int argc,char** argv)
{
  if(argc!=5 && argc!=6) return 2;
  const int only=argc==6 ? std::stoi(argv[5]) : 0;
  if(only<0) return 2;
  using Clock=std::chrono::steady_clock;
  const std::string mode=argv[3];
  const bool screen=mode=="screen",dbc=mode=="dbc",closed=mode=="rays";
  const bool planar=screen || dbc || mode=="planar";
  const bool arrow=mode=="planar" || mode=="sphere";
  if(!planar && !closed && !arrow) return 2;
  random_generator.seed(std::stoul(argv[4]));
  Polygon original(argv[1],closed,false);
  std::ifstream directions(argv[2]);
  std::cout<<"direction\tstatus\tadaptive\tcrossings\tprepare_s\tpoly_s\tpolynomial\tgauss\n"
           <<std::setprecision(10);
  int count=0;
  double x,y,z;
  while(directions>>x>>y>>z)
    {
      ++count;
      const auto begin=Clock::now();
      Polygon curve=original;
      curve.set_closure(x,y,z,closed?"rays":"open");
      curve.simplify_polygon(x,y,z);
      auto diagram=curve.get_planar_diagram(x,y,z,planar);
      if(diagram.is_cyclic()!=closed || diagram.is_planar()!=planar)
        throw std::logic_error("Projected diagram has the wrong closure or surface");
      PassMoveEvaluation passes;
      if(screen)
        simplify_diagram_pipeline(diagram,false,100000,2000);
      else
        passes.prepare(diagram,100000,2000,arrow,"auto",
                       dbc ? double_branched_cover_frontier_complexity : diagram_frontier_complexity);
      // Keep the random simplification trajectory for an isolated retry.
      // Polynomial evaluation itself consumes no random numbers.
      if(only && only!=count) continue;
      const bool adaptive=passes.pending();
      const auto start=Clock::now();
      Polynomial value;
      std::string status="ok";
      if(!screen)
        try
          {
            value=dbc ? double_branched_cover_polynomial(diagram,1,"auto")
                      : passes.evaluate(diagram,arrow,"auto",1);
          }
        catch(const FrontierLimit&) { status="limit"; }
        catch(const std::length_error& e)
          {
            // DBC auto may exhaust the frontier and exceed the mask
            // width of the exhaustive fallback before the deadline.
            if(!dbc || std::string(e.what())!="DoubleBranchedCover: exhaustive state count exceeds machine mask width")
              throw;
            status="dbc_limit";
          }
        catch(const std::runtime_error& e)
          {
            if(std::string(e.what()).find("Timeout.")==std::string::npos) throw;
            status="timeout";
          }
      const auto stop=Clock::now();
      std::ostringstream gauss;
      if(!screen) diagram.save_to_file_extended_gauss_code(gauss,true);
      std::cout<<count<<'\t'<<status<<'\t'<<adaptive<<'\t'<<diagram.get_nb_crossings(true)
               <<'\t'<<std::chrono::duration<double>(start-begin).count()
               <<'\t'<<std::chrono::duration<double>(stop-start).count()
               <<'\t'<<(!screen && status=="ok" ? value.to_string() : "")
               <<'\t'<<gauss.str()<<'\n';
      if(only) return 0;
    }
  return !only && count && directions.eof() ? 0 : 2;
}
