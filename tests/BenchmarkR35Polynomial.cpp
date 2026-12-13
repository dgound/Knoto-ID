// Replay a planar loop-arrow case from benchmark_r35.py on the baseline's
// solved subset. Include skipped directions in the random RIII trajectory.
#include "Polygon.hh"
#include "PolynomialInvariant.hh"
#include "PassMoveEvaluation.hh"
#include <chrono>
#include <fstream>
#include <iostream>
#include <sstream>

int main(int argc,char** argv)
{
  const bool phases=argc==4 && std::string(argv[3])=="--phases";
  const bool adaptive=phases || (argc==4 && std::string(argv[3])=="--adaptive");
  const bool paired=adaptive || (argc==4 && std::string(argv[3])=="--structural");
  if(argc!=3 && !paired)
    {
      std::cerr<<"Usage: benchmark_r35_polynomial BASELINE_CASE_DIR SEED [--adaptive|--structural|--phases]\n";
      return 2;
    }
  using Clock=std::chrono::steady_clock;
  const std::string root=std::string(argv[1])+"/";
  random_generator.seed(std::stoul(argv[2]));
  Polygon original(root+"input.xyz",false,false);
  std::ifstream directions(root+"projections.txt"),saved(root+"directions.tsv");
  std::string line;
  std::getline(saved,line);
  int total=0,solved=0;
  double seconds=0;
  std::size_t transitions=0;
  double x,y,z,weight;
  if(paired) std::cout<<"direction\tseconds\tstatus"
                      <<(phases ? "\tprojection_seconds\tsimplification_seconds" : "")<<"\n";
  while(directions>>x>>y>>z>>weight)
    {
      ++total;
      if(!std::getline(saved,line)) return 2;
      std::istringstream row(line);
      std::string expected;
      for(int i=0;i<5;++i) if(!std::getline(row,expected,'\t')) return 2;
      const auto begin=phases ? Clock::now() : Clock::time_point{};
      Polygon polygon=original;
      polygon.set_closure(x,y,z,"open");
      polygon.simplify_polygon(x,y,z);
      auto diagram=polygon.get_planar_diagram(x,y,z,true);
      const auto projected=phases ? Clock::now() : Clock::time_point{};
      PassMoveEvaluation passes;
      if(adaptive) passes.prepare(diagram,100000,2000,true,"auto");
      else simplify_with_frontier_selection(diagram,100000,2000);
      if(expected=="0" || expected=="TIMEOUT") continue;
      // Paired runs include polynomial setup and all probes under one second.
      // No mode argument retains the original 10-second arithmetic benchmark.
      auto start=Clock::now();
      auto report=[&](double elapsed,const char* status) {
        std::cout<<total<<"\t"<<elapsed<<"\t"<<status;
        if(phases) std::cout<<"\t"<<std::chrono::duration<double>(projected-begin).count()
                            <<"\t"<<std::chrono::duration<double>(start-projected).count();
        std::cout<<"\n";
      };
      Polynomial value;
      try
        {
          if(adaptive) value=passes.evaluate(diagram,true,"auto",1);
          else
            {
              PolynomialInvariant engine(diagram,true,true);
              engine.set_timeout(paired?1:10);
              if(!paired) start=Clock::now();
              value=engine.get_polynomial_recursive("auto",true);
              transitions+=engine.get_frontier_statistics().transitions;
            }
        }
      catch(const std::runtime_error& e)
        {
          if(!paired || std::string(e.what()).find("Timeout.")==std::string::npos) throw;
          report(std::chrono::duration<double>(Clock::now()-start).count(),"TIMEOUT");
          continue;
        }
      const auto elapsed=std::chrono::duration<double>(Clock::now()-start).count();
      if(value.to_string()!=expected)
        {
          std::cerr<<"Polynomial mismatch at projection "<<total<<"\n";
          return 1;
        }
      if(paired) report(elapsed,"ok");
      seconds+=elapsed;
      ++solved;
    }
  if(total!=100 || solved==0 || std::getline(saved,line)) return 2;
  if(!paired) std::cout<<"solved\tseconds\ttransitions\n"<<solved<<"\t"<<seconds<<"\t"<<transitions<<"\n";
}
