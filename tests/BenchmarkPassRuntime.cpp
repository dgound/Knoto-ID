// Stage timings of the same C++ pipeline used by polynomial_invariant.
// A fresh process per job permits an external wall-clock limit as well.
#include "Polygon.hh"
#include "PolynomialInvariant.hh"
#include "DoubleBranchedCover.hh"
#include "FrontierJones.hh"
#include "PassMoveSelection.hh"
#include <chrono>
#include <iomanip>
#include <cstdlib>

using Clock=std::chrono::steady_clock;
double seconds(Clock::time_point start)
{ return std::chrono::duration<double>(Clock::now()-start).count(); }

int main(int argc,char** argv)
{
  if(argc!=8 && argc!=9)
    {
      std::cerr<<"Usage: pass_runtime_benchmark XYZ FAMILY PASSES PROFILE METHOD TIMEOUT REPEATS [--stats|--cost]\n";
      return 2;
    }
  const std::string family=argv[2],profile=argv[4],method=argv[5];
  const bool passes=std::atoi(argv[3])!=0,cyclic=family=="knot";
  const bool arrow=family=="sphere-arrow" || family=="plane-arrow";
  const bool planar=family=="plane" || family=="plane-arrow" || family=="dbc";
  const int timeout=std::atoi(argv[6]),repeats=std::atoi(argv[7]);
  const bool costs=argc==9 && std::string(argv[8])=="--cost";
  const bool diagnostics=argc==9 && std::string(argv[8])=="--stats";
  if((family!="knot" && family!="sphere" && family!="plane" && family!="dbc" && !arrow) ||
     (profile!="isolated" && profile!="default") ||
     (method!="frontier" && method!="default" && method!="recursive-simplify") || repeats<1 || timeout<1 ||
     (argc==9 && ((!diagnostics && !costs) || (diagnostics && family=="dbc" && method!="recursive-simplify") || repeats!=1))) return 2;
  std::cout<<std::setprecision(12);
  for(int repeat=0;repeat<repeats;++repeat)
    {
      const auto total_start=Clock::now();
      random_generator.seed(1);
      Polygon polygon(argv[1],cyclic,false);
      if(profile=="default") polygon.simplify_polygon(0.23,0.47,1);
      PlanarDiagram diagram=polygon.get_planar_diagram(0.23,0.47,1,planar);
      const int initial=diagram.get_nb_crossings(true);
      const double projection=seconds(total_start);
      const auto simplify_start=Clock::now();
      PassMoveSelection choice;
      if(passes)
        choice=simplify_with_frontier_selection(diagram,profile=="default" ? 100000 : 0,2000,
          family=="dbc" ? double_branched_cover_frontier_complexity : diagram_frontier_complexity);
      else simplify_diagram_pipeline(diagram,false,profile=="default" ? 100000 : 0,2000);
      const double simplification=seconds(simplify_start);
      if(passes && !choice.baseline_evaluated)
        std::cout<<"selection_certificate\tcrossing_free"<<std::endl;
      else if(passes)
        std::cout<<"selection\t"<<choice.kept_candidate<<"\t"<<choice.baseline.max_boundary
                 <<"\t"<<choice.candidate.max_boundary<<"\t"<<choice.baseline.log_work
                 <<"\t"<<choice.candidate.log_work<<std::endl;

      // Emit before evaluation so an externally killed worker retains its
      // crossing counts and preprocessing time in the parent report.
      std::cout<<"prepared\t"<<repeat<<"\t"<<initial<<"\t"
               <<diagram.get_nb_crossings(true)<<"\t"<<projection<<"\t"
               <<simplification<<std::endl;
      // Separate diagnostic invocation: do not put statistics collection in
      // the timed benchmark path. DBC recursion also exposes these diagnostics.
      if(costs)
        {
          const auto cost=family=="dbc" ? double_branched_cover_frontier_complexity(diagram) : diagram_frontier_complexity(diagram);
          std::cout<<"cost\t"<<cost.max_boundary<<"\t"<<cost.log_work<<std::endl;
          return 0;
        }
      if(diagnostics)
        {
          std::string outcome="ok";
          RecursiveStatistics recursive;
          FrontierStatistics frontier;
          if(family=="dbc")
            {
              try { double_branched_cover_polynomial(diagram,timeout,method,&recursive); }
              catch(const std::exception& error) { outcome=error.what(); }
            }
          else
            {
              PolynomialInvariant engine(diagram,planar,arrow);
              engine.set_timeout(timeout);
              try { engine.get_polynomial_recursive(method,true); }
              catch(const std::exception& error) { outcome=error.what(); }
              recursive=engine.get_recursive_statistics();
              frontier=engine.get_frontier_statistics();
            }
          if(method=="recursive-simplify" || method=="default")
            std::cout<<"recursive_stats\t"<<outcome<<"\t"<<recursive.nodes<<"\t"<<recursive.leaves
                     <<"\t"<<recursive.type_I<<"\t"<<recursive.type_II<<"\t"<<recursive.interior_type_I
                     <<"\t"<<recursive.interior_type_II<<std::endl;
          else std::cout<<"stats\t"<<outcome<<"\t"<<frontier.peak_states<<"\t"
                        <<frontier.max_boundary<<"\t"<<frontier.transitions<<std::endl;
          return 0;
        }
      const auto evaluation_start=Clock::now();
      std::string status="ok",detail;
      Polynomial result;
      try
        {
          if(family=="dbc")
            result=double_branched_cover_polynomial(diagram,timeout,method);
          else
            {
              PolynomialInvariant engine(diagram,planar,arrow);
              engine.set_timeout(timeout);
              result=engine.get_polynomial_recursive(method,true);
            }
        }
      catch(const FrontierLimit& error) { status="resource_limit"; detail=error.what(); }
      catch(const std::exception& error)
        {
          detail=error.what();
          status=detail.find("Timeout")!=std::string::npos ? "timeout" : "error";
        }
      const double evaluation=seconds(evaluation_start),total=seconds(total_start);
      std::cout<<"result\t"<<repeat<<"\t"<<status<<"\t"<<evaluation<<"\t"<<total<<"\t"
               <<(status=="ok" ? result.to_string() : detail)<<std::endl;
      if(status!="ok") break;
    }
}
