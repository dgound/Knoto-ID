// Structural work counters; run separately from the runtime measurements.
#include "Polygon.hh"
#include "InPlacePassMoves.hh"
int main(int argc,char** argv) {
  if(argc!=3) return 2;
  const std::string family=argv[2];
  if(family!="knot" && family!="sphere" && family!="plane") return 2;
  const bool cyclic=family=="knot",planar=family=="plane";
  Polygon polygon(argv[1],cyclic,false);
  auto d=polygon.get_planar_diagram(.23,.47,1,planar);
  const auto initial=d.get_nb_crossings(true);
  d.simplify(); d.create_regions();
  if(d.get_nb_crossings(true)<2) return 3;
  pass_moves_detail::InPlacePassEngine engine(d.get_crossings(),cyclic,planar);
  engine.simplify(); auto cr=engine.export_diagram(); PlanarDiagram result(cr,planar);
  if(!result.check()) return 4;
  std::cout<<"{\"initial\":"<<initial<<",\"after_RI_II\":"<<d.get_nb_crossings(true)
           <<",\"final\":"<<result.get_nb_crossings(true);
#define FIELD(name) std::cout<<",\"" #name "\":"<<engine.stats.name;
  FIELD(passes) FIELD(loop_collapses) FIELD(blocked_loops) FIELD(searches)
  FIELD(candidates) FIELD(queue_pops) FIELD(full_sweeps) FIELD(retraced_darts)
#undef FIELD
  std::cout<<"}\n";
}
