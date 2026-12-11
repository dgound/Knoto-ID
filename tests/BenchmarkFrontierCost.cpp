// Structural selection cost only, without simplification or polynomial work.
#include "Polygon.hh"
#include "DoubleBranchedCover.hh"
#include <chrono>
#include <iomanip>

int main(int argc,char** argv)
{
  if(argc!=3 || (std::string(argv[2])!="sphere" && std::string(argv[2])!="dbc")) return 2;
  const bool dbc=std::string(argv[2])=="dbc";
  Polygon polygon(argv[1],false,false);
  auto diagram=polygon.get_planar_diagram(.23,.47,1,dbc);
  const auto start=std::chrono::steady_clock::now();
  const auto cost=dbc ? double_branched_cover_frontier_complexity(diagram)
                      : diagram_frontier_complexity(diagram);
  std::cout<<std::setprecision(14)<<diagram.get_nb_crossings(true)<<'\t'
           <<cost.max_boundary<<'\t'<<cost.log_work<<'\t'
           <<std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count()<<'\n';
}
