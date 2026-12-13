// Diagnostic only. Evaluate a saved diagram without simplifying it again.
#include "DoubleBranchedCover.hh"
#include "PolynomialInvariant.hh"
#include "DecoratedFrontier.hh"
#include <iostream>

static auto wider(const std::vector<Crossing>& cr,bool cyclic,bool arrow,
                  const std::set<int>& marked,std::size_t states,std::size_t slots,
                  const PolynomialDeadline& deadline)
{
  FrontierStatistics stats;
  return decorated_frontier(cr,cyclic,arrow,marked,states*2,slots*2,deadline,stats);
}

int main(int argc,char** argv) {
  if(argc!=2) return 2;
  std::string mode=argv[1],code;
  const bool closed=mode=="rays",planar=mode=="dbc" || mode=="planar";
  if(!std::getline(std::cin,code)) return 2;
  PlanarDiagram diagram(planar);
  diagram.load_from_string_extended_gauss_code(code,closed);
  if(diagram.is_cyclic()!=closed || !diagram.check()) return 2;
  try {
    if(mode=="dbc") {
      DBCPassEvaluation evaluator;
      std::cout<<evaluator.evaluate(diagram,5,"frontier",wider).to_string()<<"\n";
    } else {
      PolynomialInvariant evaluator(diagram,planar,!closed);
      evaluator.set_timeout(5);
      evaluator.set_frontier_limits(131072,8388608);
      std::cout<<evaluator.get_polynomial_recursive("frontier",true).to_string()<<"\n";
    }
  } catch(const FrontierLimit&) {
    std::cout<<"limit\n";
  } catch(const std::runtime_error& e) {
    if(std::string(e.what()).find("Timeout.")==std::string::npos) throw;
    std::cout<<"timeout\n";
  }
}
