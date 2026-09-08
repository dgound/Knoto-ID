// Optional benchmark: one PD diagram per line; timings exclude input parsing.
#include "PolynomialInvariant.hh"
#include <chrono>
#include <cstdlib>
#include <iomanip>

int main(int argc,char** argv)
{
  if(argc!=6 || std::atoi(argv[5])<=0)
    {
      std::cerr<<"Usage: invariant_benchmark PD_FILE PLANAR ARROW METHOD REPEATS\n";
      return 2;
    }
  const bool planar=std::atoi(argv[2]), arrow=std::atoi(argv[3]);
  const int repeats=std::atoi(argv[5]);
  std::ifstream file(argv[1]);
  if(!file) { std::cerr<<"Cannot open "<<argv[1]<<"\n"; return 1; }
  std::string line;
  while(std::getline(file,line))
    {
      if(line.empty()) continue;
      PlanarDiagram diagram(planar);
      std::istringstream input(line);
      diagram.load_from_file_KnotTheory(input);
      Polynomial result;
      const std::chrono::steady_clock::time_point start=std::chrono::steady_clock::now();
      for(int i=0;i<repeats;++i)
        {
          PolynomialInvariant engine(diagram,planar,arrow);
          if(std::string(argv[4])=="simple") result=engine.get_polynomial_simple();
          else result=engine.get_polynomial_recursive(argv[4],true);
        }
      const double seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
      std::cout<<diagram.get_nb_crossings(true)<<"\t"<<std::setprecision(9)<<seconds<<"\t"<<result<<"\n";
    }
  return 0;
}
