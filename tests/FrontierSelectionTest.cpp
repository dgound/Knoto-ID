#include "Polygon.hh"
#include "PolynomialInvariant.hh"
#include "DoubleBranchedCover.hh"
#include "PassMoveSelection.hh"

namespace {
void require(bool ok,const std::string& message)
{ if(!ok) throw std::runtime_error(message); }
std::string code(PlanarDiagram& diagram)
{ std::ostringstream out; diagram.save_to_file_extended_gauss_code(out,true); return out.str(); }
void check(const std::string& path,bool planar,bool dbc,bool normal,bool expect_candidate)
{
  random_generator.seed(1);
  Polygon polygon(path,false,false);
  if(normal) polygon.simplify_polygon(.23,.47,1);
  PlanarDiagram original=polygon.get_planar_diagram(.23,.47,1,planar);
  const auto initial_rng=random_generator;
  PlanarDiagram baseline=original;
  simplify_diagram_pipeline(baseline,false,normal?100000:0,2000);
  const auto expected_rng=random_generator;
  random_generator=initial_rng;
  PlanarDiagram selected=original;
  auto cost=dbc ? double_branched_cover_frontier_complexity : diagram_frontier_complexity;
  const auto choice=simplify_with_frontier_selection(selected,normal?100000:0,2000,cost);
  require(choice.kept_candidate==expect_candidate,path+": unexpected choice");
  require(random_generator==expected_rng,"selection perturbed subsequent RNG state");
  require(selected.check(),"invalid selected diagram");
  if(!choice.kept_candidate) require(code(selected)==code(baseline),"did not retain exact baseline");
  else require(choice.candidate.improves_on(choice.baseline),"accepted worse cost");
  // Both selected and baseline invariants must match, including the annular variable.
  if(dbc)
    require(double_branched_cover_polynomial(baseline,20,"frontier")==
            double_branched_cover_polynomial(selected,20,"frontier"),"DBC changed");
  else
    {
      PolynomialInvariant first(baseline,planar),second(selected,planar);
      first.set_timeout(20); second.set_timeout(20);
      require(first.get_polynomial_recursive("frontier",true)==second.get_polynomial_recursive("frontier",true),"invariant changed");
      require(first.get_frontier_statistics().max_boundary==choice.baseline.max_boundary,"baseline frontier order drift");
      require(second.get_frontier_statistics().max_boundary==cost(selected).max_boundary,"selected frontier order drift");
    }
}
}
int main(int argc,char** argv)
{
  if(argc!=2) return 2;
  try
    {
      const std::string inputs=std::string(argv[1])+"/pass_runtime_inputs/";
      for(bool planar:{false,true})
        {
          check(inputs+"curve-60-0.xyz",planar,false,true,false);
          check(inputs+"curve-32-1.xyz",planar,false,true,true);
        }
      check(inputs+"curve-32-1.xyz",true,true,false,false);
      check(inputs+"curve-32-2.xyz",true,true,true,true);
      // A crossing-free lift is the essential annular core; cost is zero.
      PlanarDiagram trivial(true);
      trivial.load_from_string_extended_gauss_code(
        "-1 2 3 -4 -5 -6 7 5 8 1 -3 4 -8 6 -7 -2 -+---++- 0 3 9 10 12",false);
      auto choice=simplify_with_frontier_selection(trivial,0,2000,double_branched_cover_frontier_complexity);
      require(choice.kept_candidate && trivial.get_nb_crossings(true)==0,"missed trivial lift");
      require(choice.candidate.max_boundary==0 && std::isinf(choice.candidate.log_work),"empty lift cost");
      const auto state=random_generator;
      choice=simplify_with_frontier_selection(trivial,100000,2000,double_branched_cover_frontier_complexity);
      require(!choice.kept_candidate && state==random_generator,"trivial baseline should short circuit");
      // Equal-width costs are inconclusive even if estimated work is smaller.
      FrontierComplexity a,b; a.max_boundary=b.max_boundary=22; a.log_work=1; b.log_work=2;
      require(!a.improves_on(b),"accepted equal-width uncertainty");
      std::cout<<"Frontier selection, RNG, lifted DBC, and polynomial regression checks passed\n";
    }
  catch(const std::exception& error) { std::cerr<<error.what()<<'\n'; return 1; }
}
