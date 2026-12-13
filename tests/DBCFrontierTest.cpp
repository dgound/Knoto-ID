#include "AnnularFrontier.hh"
#include "DoubleBranchedCover.hh"

#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
int comparisons = 0;

void require(bool condition, const std::string &message)
{
  if (!condition) throw std::runtime_error(message);
}

std::vector<std::string> split(const std::string &value, char delimiter)
{
  std::vector<std::string> result;
  std::stringstream stream(value);
  std::string item;
  while (std::getline(stream, item, delimiter)) result.push_back(item);
  return result;
}

std::vector<int> parse_ints(const std::string &value)
{
  std::vector<int> result;
  for (const std::string &item : split(value, ',')) result.push_back(std::stoi(item));
  return result;
}

void equal(const Polynomial &actual, const Polynomial &expected,
           const std::string &context)
{
  ++comparisons;
  if (!(actual == expected))
    {
      std::cerr << context << "\nActual:   " << actual
                << "\nExpected: " << expected << "\n";
      throw std::runtime_error("DBC polynomial mismatch");
    }
}

template <typename F> void throws(F action, const std::string &context)
{
  try { action(); }
  catch (const std::exception &) { return; }
  throw std::runtime_error(context + " did not throw");
}

void check_python_reference_rows(const std::string &tests_dir)
{
  std::ifstream input((tests_dir + "/input/dbc_reference_21.tsv").c_str());
  require(input.good(), "Cannot open the DBC reference fixture");
  const std::vector<std::string> variables{"A", "v"};
  std::string line;
  int rows = 0;
  while (std::getline(input, line))
    {
      const std::vector<std::string> fields = split(line, '\t');
      require(fields.size() == 4, "Malformed DBC reference fixture row");
      const std::vector<int> gauss = parse_ints(fields[0]);
      const std::vector<int> signs = parse_ints(fields[1]);
      const std::vector<int> outer = parse_ints(fields[2]);
      const Polynomial expected(fields[3], variables);
      equal(double_branched_cover_polynomial(gauss, signs, outer, 0, "default"),
            expected, "Python DBC reference row " + std::to_string(rows + 1));
      equal(double_branched_cover_polynomial(gauss, signs, outer, 0, "frontier"),
            expected, "Frontier DBC row " + std::to_string(rows + 1));
      equal(double_branched_cover_polynomial(gauss, signs, outer, 0, "auto"),
            expected, "Automatic DBC row " + std::to_string(rows + 1));
      equal(double_branched_cover_polynomial(gauss, signs, outer, 0, "recursive-simplify"),
            expected, "Simplifying recursion DBC row " + std::to_string(rows + 1));
      ++rows;
    }
  require(rows == 21, "Expected 21 DBC reference rows");
}

void check_repaired_diagram_simplification()
{
  const std::string code = "1 2 3 -3 -2 -1 -4 -5 -6 4 5 6 -+--+- 1 5";
  PlanarDiagram diagram(true);
  diagram.load_from_string_extended_gauss_code(code, false);
  const std::vector<int> gauss{1,2,3,-3,-2,-1,-4,-5,-6,4,5,6};
  const std::vector<int> signs{-1,1,-1,-1,1,-1};
  const std::vector<int> outer{1,5};
  const Polynomial expected("-A^8*v+A^4*v^3-2*A^4*v", {"A", "v"});
  equal(double_branched_cover_polynomial(diagram, 0, "frontier"), expected,
        "PlanarDiagram DBC before simplification");
  diagram.simplify();
  require(diagram.get_nb_crossings(true) == 1,
          "The six-crossing defect fixture should simplify to one crossing");
  equal(double_branched_cover_polynomial(diagram, 0, "default"), expected,
        "PlanarDiagram DBC after simplification");
  equal(double_branched_cover_polynomial(diagram, 0, "frontier"), expected,
        "Frontier DBC after simplification");
  equal(double_branched_cover_polynomial(gauss, signs, outer, 0, "auto"), expected,
        "Raw-Gauss DBC defect fixture");
}

void check_curl_exteriors()
{
  // The same Gauss word can be a removable curl or enclose infinity.
  // Both sides of each endpoint arc belong to the same face.
  const std::vector<std::string> variables{"A", "v"};
  const Polynomial core("v", variables);
  const Polynomial enclosing("-2*A^4*v+A^4*v^3-A^8*v", variables);
  for (const std::vector<int> &visits : {std::vector<int>{-1,1}, std::vector<int>{1,-1}})
    for (int sign : {-1,1})
      {
        const auto lift = double_branched_cover_lift(visits, {sign}, {0,1,2});
        require(lift.outside_region != lift.inside_region, "Curl boundary faces merged");
        for (const std::string &method : {"default", "frontier", "auto", "recursive-simplify"})
          {
            equal(solid_torus_jones_polynomial(lift, 0, method), core,
                  "Removable curl (" + method + ")");
            if (sign == -1)
              equal(double_branched_cover_polynomial(visits, {sign}, {1}, 0, method),
                    enclosing, "Curl enclosing infinity (" + method + ")");
          }
      }
}

void check_scored_lifts()
{
  PlanarDiagram enclosing(true), removable(true), spherical(false);
  enclosing.load_from_string_extended_gauss_code("-1 1 - 1", false);
  removable.load_from_string_extended_gauss_code("-1 1 - 0 1 2", false);
  spherical.load_from_string_extended_gauss_code("empty_diagram", false);
  const auto expected=double_branched_cover_polynomial(enclosing);
  const Polynomial core("v", {"A","v"});
  require(!(expected==core), "Scored lift fixture lost the exterior distinction");
  DBCPassEvaluation cover;
  cover.prepare(enclosing,0,0);
  for(const std::string& method:{"default","frontier","auto","recursive-simplify"})
    {
      equal(cover.evaluate(enclosing,0,method),expected,"Reuse scored lift with marked faces");
      equal(cover.evaluate(removable,0,method),core,"Discard stale lift after changing exterior");
    }
  throws([&] { cover.evaluate(spherical,0,"auto"); }, "Invalid surface after scoring");
  cover.prepare(removable,0,0);
  equal(cover.evaluate(removable,0,"auto"),core,"Scored trivial lift");
  equal(cover.evaluate(enclosing,0,"auto"),expected,"Recheck after another projection");
}

void check_diagram_domain()
{
  PlanarDiagram closed(true), spherical(false);
  closed.load_from_string_extended_gauss_code("-1 2 -3 1 -2 3 --- 1 3 5", true);
  spherical.load_from_string_extended_gauss_code("empty_diagram", false);
  for (auto *diagram : {&closed, &spherical})
    {
      throws([&] { double_branched_cover_polynomial(*diagram); }, "Invalid DBC diagram");
      throws([&] { double_branched_cover_frontier_complexity(*diagram); }, "Invalid DBC cost");
    }
}

void check_annular_sweeps()
{
  using namespace annular_detail;
  using namespace decorated_frontier_detail;
  // Cyclic two-strand braid. Scattered cuts force exponential growth,
  // whereas the consecutive order keeps a short boundary.
  const int n=65;
  std::vector<Crossing> cr;
  std::vector<int> good,bad;
  for(int i=0;i<n;++i) {
    cr.emplace_back(2*i,2*i+1,(2*i+3)%(2*n),(2*i+2)%(2*n));
    good.push_back(n-1-i);
    bad.push_back((2*i)%n);
  }
  const PolynomialDeadline clock;
  const std::set<int> marked{0,3,7};
  FrontierStatistics stats;
  auto terms=decorated_frontier(cr,true,false,marked,state_cap,slot_cap,clock,stats);
  auto expected=assemble_decorated_frontier(terms,{"A","v"},true,true,false,0);
  SweepImpl<Key,true> sweep(cr,true,clock);
  throws([&]{ sweep.advance(cr,true,marked,state_cap,slot_cap,clock,stats,1); },
         "Arrow evaluation with annular keys");
  throws([&]{ SweepImpl<Key,true> invalid(cr,false,clock); },
         "Open evaluation with annular keys");
  FrontierStatistics resumed;
  require(!sweep.advance(cr,false,marked,state_cap,slot_cap,clock,resumed,1),"Probe must pause");
  require(sweep.states.width==sweep.boundary.size(),"Cusp slots in compact keys");
  while(!sweep.advance(cr,false,marked,state_cap,slot_cap,clock,resumed,resumed.transitions+32)) {}
  equal(assemble_decorated_frontier(sweep.finish(true),{"A","v"},true,true,false,0),
        expected,"Resumed full-width annular states");

  std::vector<int> visits;
  for(int i=1;i<=64;++i) { visits.push_back(i); visits.push_back(-i); }
  Input first{cr,marked,0,0,false,&visits},second{cr,marked,0,1,false,&visits};
  auto order=good;
  order.erase(order.begin());
  auto pairs=paired_order(first,order);
  require(pairs.size()==64,"Missing sheet pairs");
  for(int i=0;i<64;i+=2) require(pairs[i]+pairs[i+1]==63,"Wrong sheet pairing");
  auto poor=measure(first,bad),best=measure(second,good);
  require(best.cost<poor.cost,"Order estimate missed the narrower sweep");
  Polynomial result;
  std::size_t winner=2;
  require(schedule<PackedKey>({poor,best},clock,result,winner) && winner==1,"Lost easier sweep");
  equal(result,expected,"Competing compact sweeps");
  require(!schedule<PackedKey>({poor},clock,result,winner),"Bad order did not exhaust storage");
  const PolynomialDeadline expired(1,PolynomialDeadline::Clock::now()-std::chrono::seconds(2));
  throws([&]{ retry({first,second},expired,result,winner); },"Expired retry clock");
}

void check_empty_and_invalid_inputs()
{
  const std::vector<std::string> variables{"A", "v"};
  const Polynomial core("v", variables);
  const DBCLift trivial = double_branched_cover_lift({}, {}, {0});
  require(trivial.outside_region == 0 && trivial.inside_region == 1,
          "The trivial lift must retain distinct annular boundary markers");
  for (const std::string &method : {"default", "frontier", "auto", "recursive-simplify"})
    equal(solid_torus_jones_polynomial(trivial, 0, method), core,
          "Zero-crossing annular core (" + method + ")");

  throws([] { double_branched_cover_lift({2,-2}, {1}, {0}); }, "Invalid crossing label");
  throws([] { double_branched_cover_lift({1,-1}, {}, {0}); }, "Missing crossing sign");
  throws([] { double_branched_cover_lift({1,-1}, {0}, {0}); }, "Invalid crossing sign");
  throws([] { double_branched_cover_lift({1,-1}, {1}, {99}); }, "Invalid outer arc");
  throws([] { solid_torus_jones_polynomial(DBCLift(), 0, "frontier"); },
         "Empty lift without boundary markers");
  throws([] { solid_torus_jones_polynomial(DBCLift(), 0, "not-a-method"); },
         "Unknown method on empty lift");
}
}

int main(int argc, char **argv)
{
  try
    {
      if (argc != 2) throw std::runtime_error("Pass the tests directory as the only argument");
      check_python_reference_rows(argv[1]);
      check_repaired_diagram_simplification();
      check_empty_and_invalid_inputs();
      check_curl_exteriors();
      check_diagram_domain();
      check_scored_lifts();
      check_annular_sweeps();
      std::cout << "DBC frontier checks passed (" << comparisons << " polynomial comparisons).\n";
      return 0;
    }
  catch (const std::exception &error)
    {
      std::cerr << "DBC frontier test failed: " << error.what() << '\n';
      return 1;
    }
}
