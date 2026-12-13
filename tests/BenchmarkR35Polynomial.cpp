// Replay a planar loop-arrow case from benchmark_r35.py on the baseline's
// solved subset. Include skipped directions in the random RIII trajectory.
#include "Polygon.hh"
#include "PolynomialInvariant.hh"
#include "PassMoveSelection.hh"
#include <chrono>
#include <fstream>
#include <iostream>
#include <sstream>

int main(int argc,char** argv)
{
  if(argc!=3)
    {
      std::cerr<<"Usage: benchmark_r35_polynomial BASELINE_CASE_DIR SEED\n";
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
  while(directions>>x>>y>>z>>weight)
    {
      ++total;
      if(!std::getline(saved,line)) return 2;
      std::istringstream row(line);
      std::string expected;
      for(int i=0;i<5;++i) if(!std::getline(row,expected,'\t')) return 2;
      Polygon polygon=original;
      polygon.set_closure(x,y,z,"open");
      polygon.simplify_polygon(x,y,z);
      auto diagram=polygon.get_planar_diagram(x,y,z,true);
      simplify_with_frontier_selection(diagram,100000,2000,diagram_frontier_complexity);
      if(expected=="0" || expected=="TIMEOUT") continue;
      PolynomialInvariant engine(diagram,true,true);
      engine.set_timeout(10);
      const auto start=Clock::now();
      const auto value=engine.get_polynomial_recursive("auto",true);
      seconds+=std::chrono::duration<double>(Clock::now()-start).count();
      if(value.to_string()!=expected)
        {
          std::cerr<<"Polynomial mismatch at projection "<<total<<"\n";
          return 1;
        }
      ++solved;
      transitions+=engine.get_frontier_statistics().transitions;
    }
  if(total!=100 || solved==0 || std::getline(saved,line)) return 2;
  std::cout<<"solved\tseconds\ttransitions\n"<<solved<<"\t"<<seconds<<"\t"<<transitions<<"\n";
}
