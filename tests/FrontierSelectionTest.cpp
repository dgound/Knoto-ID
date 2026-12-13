#include "Polygon.hh"
#include "PolynomialInvariant.hh"
#include "DoubleBranchedCover.hh"
#include "PassMoveEvaluation.hh"
#include "PlanarFrontier.hh"
#include "DecoratedOrder.hh"

namespace {
void require(bool ok,const std::string& message)
{ if(!ok) throw std::runtime_error(message); }
std::string code(PlanarDiagram& diagram)
{ std::ostringstream out; diagram.save_to_file_extended_gauss_code(out,true); return out.str(); }
// Pass selection still scores the original greedy traversal. Measure the
// decorated evaluator's chosen cut independently by toggling arc incidences.
void check_width(PlanarDiagram& diagram,bool planar,std::size_t estimate,std::size_t observed)
{
  require(estimate==diagram_frontier_complexity(diagram).max_boundary,"selection estimate drift");
  std::size_t expected=estimate;
  if(planar)
    {
      const auto crossings=diagram.get_crossings();
      std::vector<int> order;
      std::set<int> cut={-2,-1};
      for(std::size_t c=0;c<crossings.size();++c)
        if(crossings[c].arc1>=0) order.push_back(c);
        else if(crossings[c].arc0>=0) cut.insert(crossings[c].arc0);
      if(decorated_frontier_detail::order_crossings(crossings,order,false,PolynomialDeadline()))
        {
          expected=cut.size();
          for(auto it=order.rbegin();it!=order.rend();++it)
            {
              for(int port=0;port<4;++port)
                {
                  const int arc=crossings[*it].get_arc(port);
                  if(!cut.erase(arc)) cut.insert(arc);
                }
              expected=std::max(expected,cut.size());
            }
          require(cut.size()==2,"incomplete smoothing order");
          require(expected<=estimate,"decorated ordering increased peak width");
        }
    }
  require(observed==expected,"unexpected evaluator width");
}
void check(const std::string& path,bool planar,bool dbc,bool normal,bool expect_candidate,
           bool cyclic=false,std::size_t max_selected_width=0)
{
  random_generator.seed(1);
  Polygon polygon(path,cyclic,false);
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
  if(max_selected_width)
    require(choice.kept_candidate && choice.candidate.max_boundary<=max_selected_width,
            path+": polynomial frontier regression");
  // Both selected and baseline invariants must match, including the annular variable.
  if(dbc)
    require(double_branched_cover_polynomial(baseline,20,"frontier")==
            double_branched_cover_polynomial(selected,20,"frontier"),"DBC changed");
  else
    {
      PolynomialInvariant first(baseline,planar),second(selected,planar);
      first.set_timeout(20); second.set_timeout(20);
      require(first.get_polynomial_recursive("frontier",true)==second.get_polynomial_recursive("frontier",true),"invariant changed");
      check_width(baseline,planar,choice.baseline.max_boundary,first.get_frontier_statistics().max_boundary);
      check_width(selected,planar,cost(selected).max_boundary,second.get_frontier_statistics().max_boundary);
    }
}
void check_crossing_queue()
{
  decorated_frontier_detail::CrossingQueue queue;
  for(int i=0;i<256;++i) queue.insert(i,4,0);
  for(int lo=0,hi=255;lo<hi;++lo,--hi)
    {
      require(queue.best(false)==lo && queue.best(true)==hi,"Greedy tie order drifted");
      queue.erase(lo,4,0);
      queue.erase(hi,4,0);
    }
  queue.insert(200,4,0);
  queue.insert(129,4,4);
  queue.insert(63,2,1);
  queue.insert(0,0,0);
  for(bool reverse:{false,true}) require(queue.best(reverse)==129,"Wrong minimum bucket");
  queue.erase(129,4,4);
  require(queue.best(false)==63,"Wrong priority after deleting a bucket");
}

// Reference outputs of the original sorted triangle search. Exercise
// the arc-range refresh after reductions and the planar exterior labels.
void check_seeded_triangles(const std::string& path)
{
  const std::string open=
    "-1 2 3 4 -5 6 7 -8 -6 -9 10 -11 -4 12 13 -14 -15 16 -17 18 19 -20 -21 22 20 11 5 -12 "
    "-3 -23 -18 24 -25 26 -22 21 -26 25 27 -28 -16 -2 -13 14 1 15 29 8 -7 30 28 17 23 -19 "
    "-24 -27 -10 9 -30 -29 --+-++++++--++--++++++++----+-";
  const std::string closed=
    "1 -2 3 -4 5 -6 -7 -1 8 9 -10 -11 12 10 -13 7 2 -14 15 -16 17 -12 11 -17 16 18 -19 "
    "-3 6 13 -9 -15 -18 -5 4 19 14 -8 -+++++--+++++++----";
  for(int mode=0;mode<3;++mode)
    {
      random_generator.seed(1);
      const bool cyclic=mode==2,planar=mode==1;
      Polygon polygon(path,cyclic,false);
      polygon.simplify_polygon(.23,.47,1);
      auto diagram=polygon.get_planar_diagram(.23,.47,1,planar);
      simplify_diagram_pipeline(diagram,false,100000,2000);
      require(random_generator()==(cyclic ? 1960579426u : 2569029401u),"RIII random sequence changed");
      require(code(diagram)==(cyclic ? closed : open+(planar ? " 5 8 14 16 27 43 46 47 60" : "")),
              "RIII changed the seeded diagram or its exterior");
    }
}

void check_adaptive(const std::string& path,bool planar)
{
  Polygon polygon(path,false,false);
  polygon.simplify_polygon(.23,.47,1);
  auto original=polygon.get_planar_diagram(.23,.47,1,planar);
  auto baseline=original;
  random_generator.seed(1);
  simplify_diagram_pipeline(baseline,false,100000,2000);
  const auto expected_rng=random_generator;
  for(bool arrow:{true,false})
    {
      auto selected=original;
      random_generator.seed(1);
      PassMoveEvaluation passes;
      passes.prepare(selected,100000,2000,arrow,"auto");
      require(passes.pending()==(arrow || planar),"unexpected adaptive eligibility");
      PolynomialInvariant reference(baseline,planar,arrow,false);
      reference.set_timeout(10);
      const auto expected=reference.get_polynomial_recursive("frontier",true);
      require(passes.evaluate(selected,arrow,"auto",10)==expected,"adaptive invariant changed");
      require(selected.check() && selected.is_planar()==planar && !selected.is_cyclic(),
              "invalid winning diagram");
      PolynomialInvariant winner(selected,planar,arrow,false);
      winner.set_timeout(10);
      require(winner.get_polynomial_recursive("frontier",true)==expected,"winner invariant changed");
      require(random_generator==expected_rng,"adaptive RNG drift");
    }

  // Exercise a paused and an uninterrupted sweep on the same decorated order.
  baseline.create_regions();
  const auto cr=baseline.get_crossings();
  int head=-1;
  for(const auto& c:cr) if(c.arc0>0 && c.arc1<0) head=c.region01;
  const auto marked=planar ? frontier_marked_arcs(cr,1,head) : std::set<int>();
  using Sweep=decorated_frontier_detail::PackedSweep;
  const PolynomialDeadline limit(10);
  Sweep full(cr,false,limit,true),paused(cr,false,limit,true);
  Sweep::Workspace workspace;
  require(full.work>0 && full.work==paused.work,"missing endpoint-aware work score");
  require(full.tail_work()==full.work && full.remaining_cost.front()==0 &&
          std::is_sorted(full.remaining_cost.begin(),full.remaining_cost.end()),
          "Wrong suffix work before sweep");
  FrontierStatistics a,b;
  const auto unlimited=std::numeric_limits<std::size_t>::max();
  require(full.advance(cr,true,marked,65536,4194304,limit,a,unlimited),"incomplete sweep");
  require(!paused.advance(cr,true,marked,65536,4194304,limit,b,8,&workspace),"fixture did not pause");
  require(workspace.next.terms.size()==0,"Workspace retained live terms while paused");
  // A second sweep may reuse every scratch page while the first is parked.
  Sweep other(cr,false,limit,true);
  FrontierStatistics stats;
  require(other.advance(cr,false,{},65536,4194304,limit,stats,unlimited,&workspace),
          "Scratch reuse on alternate sweep failed");
  const auto boundary=paused.boundary;
  const auto forecast=paused.upcoming_width_change(cr);
  require(paused.boundary==boundary && std::isfinite(paused.estimate(cr,b.transitions)),
          "Invalid lookahead or mutation of checkpoint");
  double measured=0;
  for(int i=0;i<4;++i)
    {
      require(!paused.advance(cr,true,marked,65536,4194304,limit,b,b.transitions+1,&workspace),
              "Fixture too short to test lookahead");
      measured+=double(paused.boundary.size())-boundary.size();
    }
  require(forecast==measured/4,"Lookahead disagrees with actual frontier widths");
  const auto before=b.transitions;
  const PolynomialDeadline expired(1,PolynomialDeadline::Clock::now()-std::chrono::seconds(2));
  bool caught=false;
  try { paused.advance(cr,true,marked,65536,4194304,expired,b,unlimited,&workspace); }
  catch(const std::runtime_error& e) { caught=std::string(e.what()).find("Timeout")!=std::string::npos; }
  require(caught && before==b.transitions,"resumption ignored deadline");
  require(paused.advance(cr,true,marked,65536,4194304,limit,b,unlimited,&workspace),"resume failed");
  require(a.transitions==b.transitions && a.peak_states==b.peak_states &&
          a.max_boundary==b.max_boundary,"resume recomputed or skipped states");
  require(full.tail_work()==0 && paused.tail_work()==0,"Completed sweep has remaining work");
  const auto x=full.finish(false),y=paused.finish(false);
  require(x.size()==y.size(),"changed decorated support");
  for(const auto& term:x)
    {
      const auto& other=y.at(term.first);
      require(term.second.offset==other.offset && term.second.coefficients==other.coefficients,
              "resume changed Laurent coefficients");
    }

  // Synthetic early checkpoints with moderate and large cost differences.
  full.steps=paused.steps=40;
  full.remaining.resize(25);
  paused.remaining.resize(25);
  full.remaining_cost.assign(41,160);
  paused.remaining_cost.assign(41,100);
  full.current_states=full.current_coefficients=2000;
  full.recent_states=1000;
  paused.current_states=paused.current_coefficients=1000;
  auto trailing=[&](){return full.trailing(paused,1000,1000,1000,1000,1.1);};
  require(trailing(),"Missed growing early candidate");
  paused.current_states=1600;
  require(!trailing(),"Deferred against an equally fast-growing rival");
  full.remaining_cost[25]=500;
  require(trailing(),"Missed large suffix disadvantage");
  full.remaining.resize(20);
  require(!trailing(),"Deferred a candidate near completion");
  full.remaining.resize(25);
  full.remaining_cost.clear();
  require(!trailing(),"Deferred an unscored candidate");

  // Synthetic checkpoint summaries. A short but expensive tail can lose to
  // a longer sweep only if both the order and remaining traffic favor it.
  full.remaining.resize(10);
  full.current_coefficients=10000;
  full.work=100;
  paused.remaining.resize(30);
  paused.current_coefficients=2000;
  paused.work=80;
  require(paused.cheaper_tail_than(full,90,100),"missed cheaper long alternative");
  require(!paused.cheaper_tail_than(full,110,100),"ignored checkpoint priority");
  paused.current_coefficients=4000;
  require(!paused.cheaper_tail_than(full,90,100),"ignored remaining coefficient traffic");
  paused.current_coefficients=2000;
  paused.work=120;
  require(!paused.cheaper_tail_than(full,90,100),"ignored predicted order cost");
}
int cost_calls=0,throw_on_call=0;
FrontierComplexity counted_cost(PlanarDiagram& diagram)
{
  if(++cost_calls==throw_on_call) throw std::runtime_error("test cost failure");
  return diagram_frontier_complexity(diagram);
}
void check_refinement_budget(const std::string& root)
{
  Polygon polygon(root+"/knoodle_runtime_inputs/monotone-128.xyz",false,false);
  auto original=polygon.get_planar_diagram(.23,.47,1,false);
  auto baseline=original;
  simplify_diagram_pipeline(baseline,false,1,1);
  require(baseline.get_nb_crossings(true)>pass_selection_detail::late_pass_crossing_limit,
          "large refinement-budget fixture became small");
  cost_calls=0;
  simplify_with_frontier_selection(original,1,1,counted_cost);
  require(cost_calls==2,"large baseline incurred extra refinement");

  Polygon small(root+"/pass_runtime_inputs/curve-60-0.xyz",true,false);
  small.simplify_polygon(.23,.47,1);
  original=small.get_planar_diagram(.23,.47,1,false);
  auto no_rIII=original; cost_calls=0;
  simplify_with_frontier_selection(no_rIII,0,0,counted_cost);
  require(cost_calls==2,"no-RIII pipeline duplicated its pass candidate");

  random_generator.seed(1); baseline=original;
  simplify_diagram_pipeline(baseline,false,100000,2000);
  const auto baseline_rng=random_generator;
  random_generator.seed(1); cost_calls=0; throw_on_call=3;
  bool caught=false;
  try { simplify_with_frontier_selection(original,100000,2000,counted_cost); }
  catch(const std::runtime_error& e) { caught=std::string(e.what())=="test cost failure"; }
  throw_on_call=0;
  require(caught && cost_calls==3,"late refinement was not exercised");
  require(random_generator==baseline_rng,"late refinement exception changed RNG state");
  require(code(original)==code(baseline),"late refinement exception changed baseline");
}
}
int main(int argc,char** argv)
{
  if(argc!=2) return 2;
  try
    {
      check_crossing_queue();
      const std::string inputs=std::string(argv[1])+"/pass_runtime_inputs/";
      check_seeded_triangles(inputs+"curve-32-1.xyz");
      for(bool planar:{false,true})
        {
          check_adaptive(inputs+"curve-32-2.xyz",planar);
          check(inputs+"curve-32-2.xyz",planar,false,true,false);
          // The stronger protected pass now yields width 24 against 22.
          // Keep the ordinary diagram in both open modes.
          check(inputs+"curve-60-0.xyz",planar,false,true,false);
          check(inputs+"curve-32-1.xyz",planar,false,true,true);
        }
      check(inputs+"curve-32-1.xyz",true,true,false,true);
      check(inputs+"curve-32-2.xyz",true,true,true,true,false,16);
      check(inputs+"curve-60-0.xyz",false,false,true,true,true,16);
      check_refinement_budget(argv[1]);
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
