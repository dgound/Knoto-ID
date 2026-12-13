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
      std::cout << "DBC frontier checks passed (" << comparisons << " polynomial comparisons).\n";
      return 0;
    }
  catch (const std::exception &error)
    {
      std::cerr << "DBC frontier test failed: " << error.what() << '\n';
      return 1;
    }
}
