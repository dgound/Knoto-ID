// Thin adapter to the separately supplied MIT-licensed Knoodle library.
// No upstream implementation is copied into this repository.
#include "Knoodle.hpp"
#include "KnoodleBackend.hh"
#include <stdexcept>

std::vector<int> knoodle_simplify_closed(const std::vector<int>& code)
{
  if(code.empty()) return {};
  if(code.size()%4) throw std::invalid_argument("Knoodle: incomplete PD code");
  using Complex=Knoodle::PlanarDiagramComplex<std::int64_t>;
  using Diagram=Complex::PD_T;
  Diagram input=Diagram::FromUnsignedPDCode(code.data(),code.size()/4);
  if(input.InvalidQ()) throw std::runtime_error("Knoodle: invalid input diagram");
  Complex complex(std::move(input));
  Complex::Simplify_Args_T args;
  // Production diagrammatic reducer: implicit bidirectional search, in-place
  // rerouting, disconnect and split. No randomized re-embedding/reprojection.
  args.embedding_trials=0;
  complex.Simplify(args);
  if(complex.CrossingCount()==0) return {};
  // Splitting is a connected-sum decomposition, not a disjoint union. Rejoin
  // the factors before returning to Knoto-ID's single-component representation.
  Diagram result=complex.ToSingleDiagram();
  if(result.InvalidQ()) throw std::runtime_error("Knoodle: invalid reconnected diagram");
  auto pd=result.template PDCode<int,{.signQ=false,.colorQ=false}>();
  return std::vector<int>(pd.data(),pd.data()+4*result.CrossingCount());
}
