// Compare pass-move results with stored catalogue invariants. Never recompute
// the non-pass polynomial as a replacement reference.
#include "PolynomialInvariant.hh"
#include "DoubleBranchedCover.hh"
#include "PassMoveEvaluation.hh"
#include <chrono>
#include <iomanip>

namespace {
std::vector<std::string> split(const std::string& line)
{
  std::vector<std::string> fields;
  std::istringstream input(line);
  std::string field;
  while(std::getline(input,field,'\t')) fields.push_back(field);
  return fields;
}
std::string gauss(PlanarDiagram& diagram)
{
  std::ostringstream out; diagram.save_to_file_extended_gauss_code(out,true);
  std::string result=out.str();
  std::replace(result.begin(),result.end(),'\n',' ');
  return result;
}
Polynomial evaluate(PlanarDiagram& diagram,const std::string& invariant)
{
  if(invariant=="dbc") return double_branched_cover_polynomial(diagram,10,"frontier");
  PolynomialInvariant engine(diagram,invariant=="loop_arrow",
                             invariant=="arrow" || invariant=="loop_arrow");
  engine.set_timeout(10);
  return engine.get_polynomial_recursive("frontier",true);
}
}

int main(int argc,char** argv)
{
  if(argc!=3) return 2;
  std::ifstream input(argv[1]); std::ofstream output(argv[2]);
  if(!input || !output) return 2;
  output<<"space\tid\tinvariant\tinitial\tselected_crossings\traw_crossings\tselected_candidate"
        <<"\tselected_changed\traw_changed\tselected_status\traw_status\texpected\tselected_polynomial"
        <<"\traw_polynomial\tseconds\texpected_engine\treference_convention\tselected_literal_status\traw_literal_status\n";
  std::string line; std::getline(input,line);
  int rows=0,failures=0;
  while(std::getline(input,line))
    {
      const auto fields=split(line);
      if(fields.size()!=7) return 3;
      const auto start=std::chrono::steady_clock::now();
      const auto& invariant=fields[2];
      const bool planar=invariant=="loop_arrow" || invariant=="dbc";
      int initial=-1,selected_count=-1,raw_count=-1;
      bool kept=false,selected_changed=false,raw_changed=false;
      std::string selected_status="error",raw_status="error",selected_value,raw_value;
      std::string selected_literal="error",raw_literal="error";
      try
        {
          PlanarDiagram original(planar);
          original.load_from_string_extended_gauss_code(fields[3],false);
          if(invariant=="over_closure" || invariant=="under_closure")
            original.close(invariant=="over_closure");
          initial=original.get_nb_crossings(true);
          const std::string original_code=gauss(original);
          PlanarDiagram selected=original,raw=original;
          random_generator.seed(1);
          DBCPassEvaluation cover;
          PassMoveEvaluation passes;
          const bool arrow=invariant=="arrow" || invariant=="loop_arrow";
          const auto selection=invariant=="dbc" ? cover.prepare(selected,100000,2000)
            : passes.prepare(selected,100000,2000,arrow,"frontier");
          kept=selection.kept_candidate;
          random_generator.seed(1);
          simplify_diagram_pipeline(raw,true,100000,2000);
          raw_count=raw.get_nb_crossings(true);
          const std::string raw_code=gauss(raw);
          raw_changed=raw_code!=original_code;
          if(!selected.check() || !raw.check()) throw std::runtime_error("Invalid simplified diagram");
          const Polynomial stored(fields[4]),expected(fields[5]);
          try
            {
              const auto actual=invariant=="dbc" ? cover.evaluate(selected,10,"frontier")
                                                 : passes.evaluate(selected,arrow,"frontier",10);
              selected_value=actual.to_string();
              selected_status=actual==expected ? "match" : "mismatch";
              selected_literal=actual==stored ? "match" : "mismatch";
            }
          catch(const std::exception& error) { selected_value=error.what(); }
          // The exact evaluator can finish on a different protected candidate.
          if(!selected.check()) throw std::runtime_error("Invalid selected diagram");
          selected_count=selected.get_nb_crossings(true);
          const std::string selected_code=gauss(selected);
          selected_changed=selected_code!=original_code;
          if(raw_code==selected_code)
            { raw_status=selected_status; raw_value=selected_value; raw_literal=selected_literal; }
          else
            {
              try
                {
                  const auto actual=evaluate(raw,invariant);
                  raw_value=actual.to_string();
                  raw_status=actual==expected ? "match" : "mismatch";
                  raw_literal=actual==stored ? "match" : "mismatch";
                }
              catch(const std::exception& error) { raw_value=error.what(); }
            }
        }
      catch(const std::exception& error) { selected_value=raw_value=error.what(); }
      for(std::string* text:{&selected_value,&raw_value})
        { std::replace(text->begin(),text->end(),'\t',' '); std::replace(text->begin(),text->end(),'\n',' '); }
      output<<fields[0]<<'\t'<<fields[1]<<'\t'<<invariant<<'\t'<<initial<<'\t'<<selected_count
            <<'\t'<<raw_count<<'\t'<<kept<<'\t'<<selected_changed<<'\t'<<raw_changed
            <<'\t'<<selected_status<<'\t'<<raw_status<<'\t'<<fields[4]<<'\t'<<selected_value
            <<'\t'<<raw_value<<'\t'<<std::setprecision(10)
            <<std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count()
            <<'\t'<<fields[5]<<'\t'<<fields[6]<<'\t'<<selected_literal<<'\t'<<raw_literal<<'\n';
      ++rows;
      if(selected_status!="match" || raw_status!="match")
        { ++failures; std::cerr<<fields[0]<<" "<<fields[1]<<" "<<invariant<<" "<<selected_status<<"/"<<raw_status<<'\n'; }
      if(rows%100==0) { output.flush(); std::cerr<<rows<<" invariant rows checked; "<<failures<<" failures\n"; }
    }
  std::cout<<rows<<" invariant rows checked; "<<failures<<" failures\n";
  return failures ? 1 : 0;
}
