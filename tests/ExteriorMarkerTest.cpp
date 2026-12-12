#include "Polygon.hh"
#include "PolynomialInvariant.hh"
#include "DoubleBranchedCover.hh"
#include "PassMoveSelection.hh"
#include "InPlacePassMoves.hh"

namespace {
void require(bool ok,const char* message)
{ if(!ok) throw std::runtime_error(message); }
Polynomial invariant(PlanarDiagram diagram,int kind)
{
  if(kind==2) return double_branched_cover_polynomial(diagram,20,"frontier");
  PolynomialInvariant engine(diagram,true,kind==1);
  engine.set_timeout(20);
  return engine.get_polynomial_recursive("frontier",true);
}
struct Case { const char* file; unsigned seed; double x,y,z; const char* arrow; };
const Case cases[]={
  {"chain_93.xyz",1034193403U,-0.37236795004120277,0.07641441922312955,0.9249340226831881,
   "-A^(-16)+A^(-12)+A^(-4)"},
  {"chain_398.xyz",2573540174U,-0.0679622364016421,0.5525832317391631,-0.8306821933952779,"1"}
};
}

int main(int argc,char** argv)
{
  if(argc!=2) return 2;
  try {
    int comparisons=0;
    for(const auto& fixture:cases) {
      Polygon curve(std::string(argv[1])+"/input/exterior_marker/"+fixture.file,false,false);
      curve.simplify_polygon(fixture.x,fixture.y,fixture.z);
      auto projected=curve.get_planar_diagram(fixture.x,fixture.y,fixture.z,true);
      for(int reverse=0;reverse<2;++reverse) {
        auto original=projected;
        if(reverse) original.change_orientation();
        auto baseline=original;
        random_generator.seed(fixture.seed);
        simplify_diagram_pipeline(baseline,false,100000,2000);
        const auto baseline_rng=random_generator;
        // Audit every mutation, including the exterior/endpoint arc cache.
        auto raw=original; raw.set_debug(true);
        random_generator.seed(fixture.seed);
        simplify_diagram_pipeline(raw,true,100000,2000);
        auto selected=original; selected.set_debug(true);
        random_generator.seed(fixture.seed);
        simplify_with_frontier_selection(selected,100000,2000,diagram_frontier_complexity);
        require(random_generator==baseline_rng,"frontier selection changed RNG state");
        auto dbc_selected=original; dbc_selected.set_debug(true);
        random_generator.seed(fixture.seed);
        simplify_with_frontier_selection(dbc_selected,100000,2000,double_branched_cover_frontier_complexity);
        require(random_generator==baseline_rng,"DBC selection changed RNG state");
        for(auto* d:{&raw,&selected,&dbc_selected}) {
          require(d->check() && !d->is_cyclic() && d->is_planar(),"invalid planar knotoid output");
          for(int kind=0;kind<3;++kind) {
            require(invariant(baseline,kind)==invariant(*d,kind),"exterior transfer changed invariant");
            ++comparisons;
          }
        }
        if(!reverse) require(invariant(selected,1)==Polynomial(fixture.arrow),"stored loop-arrow reference mismatch");
        std::cout<<fixture.file<<" reverse="<<reverse<<": baseline/raw/selected crossings "
                 <<baseline.get_nb_crossings(true)<<"/"<<raw.get_nb_crossings(true)<<"/"
                 <<selected.get_nb_crossings(true)<<"\n";
      }
    }
    std::cout<<comparisons<<" planar loop-bracket, loop-arrow and DBC comparisons passed\n";
  } catch(const std::exception& error) { std::cerr<<error.what()<<"\n"; return 1; }
}
