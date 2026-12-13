#include "DoubleBranchedCover.hh"
#include "PassMoveEvaluation.hh"
#include "Polygon.hh"
#include "ProtectedPassSearch.hh"
#include <random>

namespace {
void require(bool condition,const char* message)
{
  if(!condition) throw std::logic_error(message);
}

std::string code(PlanarDiagram& diagram)
{
  std::ostringstream out;
  diagram.save_to_file_extended_gauss_code(out,true);
  return out.str();
}

void check_equal(PlanarDiagram reference,PlanarDiagram candidate)
{
  require(candidate.check() && !candidate.is_cyclic() &&
          candidate.is_planar()==reference.is_planar(),"changed domain");
  const bool planar=reference.is_planar();
  for(bool arrow:{false,true}) {
    PolynomialInvariant a(reference,planar,arrow), b(candidate,planar,arrow);
    require(a.get_polynomial_recursive("frontier",true)==b.get_polynomial_recursive("frontier",true),
            "protected alternative changed polynomial");
  }
  if(planar)
    require(double_branched_cover_polynomial(reference,10,"frontier")==
            double_branched_cover_polynomial(candidate,10,"frontier"),"changed marked lift");
}

void neutral_search(bool planar)
{
  // Synthetic RI/II/pass fixed point with a reduction across neutral triangles.
  std::string input="-1 -2 -3 -4 -5 6 4 -7 8 -9 -10 -11 12 2 13 -14 10 -15 16 9 "
    "14 17 1 -12 -18 -6 5 19 -8 -13 -17 11 15 -16 -19 7 3 18 -+-++++-+--+-+--+--";
  if(planar) input+=" 5 12 18 24 25 27 32 34 38";
  PlanarDiagram d(planar);
  d.load_from_string_extended_gauss_code(input,false);
  require(d.simplify_with_pass_moves()==0,"fixture failed to stall");
  const auto before=code(d);
  const auto rng=random_generator;
  PolynomialDeadline clock;
  pass_moves_detail::ProtectedPassSearch search(clock);
  std::vector<PlanarDiagram> reductions;
  search.explore(d,reductions);
  require(search.neutral_trials && search.deep_trials && search.duplicates,"neutral beam untested");
  require(search.trials<=2*d.get_nb_crossings(true),"search exceeded its work cap");
  require(reductions.size()==1 && reductions.front().get_nb_crossings(true)==9,"lost neutral reduction");
  check_equal(d,reductions.front());
  pass_selection_detail::SearchSeeds seeds;
  seeds.original=seeds.direct=d;
  seeds.ready=seeds.can_reorder=true;
  std::vector<PlanarDiagram> a,b;
  const PolynomialDeadline expired(1,PolynomialDeadline::Clock::now()-std::chrono::seconds(2));
  seeds.expand(a,expired);
  require(a.empty(),"search restarted expired deadline");
  seeds.expand(a,clock);
  seeds.expand(b,clock);
  require(a.size()==5 && a.size()==b.size(),"incomplete protected schedules");
  for(size_t i=0;i<a.size();++i) {
    require(code(a[i])==code(b[i]),"nondeterministic schedule");
    check_equal(d,a[i]);
  }
  require(code(d)==before && rng==random_generator,"speculation altered input or RNG");
}

void singleton()
{
  // A large RI/II result may disable the packed engine for itself only.
  std::mt19937 rng(95123);
  std::uniform_real_distribution<double> u(-1,1);
  for(int trial=0;trial<32;++trial) {
    std::vector<double> x(60),y(60),z(60);
    for(int i=0;i<60;++i) { x[i]=u(rng); y[i]=u(rng); z[i]=u(rng); }
    Polygon polygon(x,y,z,false,false);
    auto d=polygon.get_planar_diagram(.23,.47,1,true), ordinary=d;
    ordinary.simplify();
    if(ordinary.get_nb_crossings(true)<=pass_selection_detail::late_pass_crossing_limit) continue;
    auto direct=d;
    direct.simplify_with_pass_moves();
    if(!pass_selection_detail::eligible(direct)) continue;
    const auto state=random_generator;
    PassMoveEvaluation evaluator;
    evaluator.prepare(d,0,0,true,"auto");
    require(evaluator.pending(),"eligible reduced diagram excluded by oversized baseline");
    require(state==random_generator,"deterministic pass preparation consumed RNG");
    return;
  }
  throw std::logic_error("no singleton fixture");
}
}

int main()
{
  try {
    neutral_search(false);
    neutral_search(true);
    singleton();
  } catch(const std::exception& e) {
    std::cerr<<e.what()<<"\n";
    return 1;
  }
}
