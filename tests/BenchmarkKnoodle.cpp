// Build only when KNOODLE_SOURCE_DIR points to a recursive upstream checkout.
// This is the actual upstream implementation, not the native pass prototype.
#include <filesystem>
// ReAPR initializes upstream's logger lazily; keep its files in temporary
// storage instead of the upstream default user's home directory.
#define TOOLS_LOG_DIR std::filesystem::temp_directory_path()
#define TOOLS_LOG_NAME "knotoid_knoodle_benchmark_log"
#define TOOLS_PROFILE_NAME "knotoid_knoodle_benchmark_profile"
#include "tools/knoodlesimplify_config.hpp"
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <vector>
#include <tuple>

int main(int argc,char** argv)
{
  if(argc!=5) return 2;
  using Complex=Knoodle::PlanarDiagramComplex<std::int64_t>;
  using Diagram=Complex::PD_T;
  std::ifstream input(argv[1]);
  std::vector<std::int64_t> entries;
  std::int64_t value;
  while(input>>value) entries.push_back(value);
  if(!input.eof() || entries.empty() || entries.size()%4) return 2;
  Diagram original=Diagram::FromUnsignedPDCode(entries.data(),entries.size()/4);
  if(original.InvalidQ()) return 3;
  const std::string preset=argv[2];
  const int repeats=std::stoi(argv[3]);
  if((preset!="5" && preset!="5-local2" && preset!="6-budget") || repeats<1) return 2;
  Config config;
  config.simplify_level=preset=="6-budget"?6:5;
  if(preset=="5-local2") config.local_opt_level=2;
  if(preset=="6-budget") { config.max_reapr_attempts=1; config.rotation_trials=5; }
  const auto args=BuildSimplifyArgs(config);
  // Check every settings field, including those omitted by the upstream debug
  // printer. Our earlier default-settings + embedding_trials=0 control should
  // be identical to the real CLI level-5 preset at the tested upstream commit.
  const auto fields=[](const Complex::Simplify_Args_T& a) {
    return std::tie(a.compress_initialQ,a.local_opt_level,a.strategy,
      a.start_max_dist,a.final_max_dist,a.rerouteQ,a.disconnectQ,a.splitQ,
      a.compressQ,a.compression_threshold,a.embedding_trials,a.rotation_trials,
      a.permute_randomQ,a.energy,a.scaling,a.z_grid_size,a.randomize_bends,
      a.randomize_virtual_edgesQ,a.compaction_method,a.canonicalizeQ);
  };
  Complex::Simplify_Args_T previous;
  previous.embedding_trials=0;
  if(preset=="5" && fields(args)!=fields(previous))
    { std::cerr<<"Level 5 differs from the previous control settings\n"; return 5; }
  std::cerr<<"preset="<<preset<<"; previous_control_settings_identical="<<(fields(args)==fields(previous)?"true":"false")<<"\n";
  PrintSimplifyArgs(args,std::cerr);
  std::cout<<std::setprecision(12);
  for(int repeat=0;repeat<repeats;++repeat)
    {
      Complex complex{Diagram(original)};
      const auto start=std::chrono::steady_clock::now();
      complex.Simplify(args);
      const double elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
      std::cout<<original.CrossingCount()<<'\t'<<complex.CrossingCount()<<'\t'<<elapsed<<std::endl;
      if(std::string(argv[4])!="-")
        {
          const std::string path=std::string(argv[4])+(repeat?"."+std::to_string(repeat):"");
          std::ofstream output(path);
          output<<"PD[";
          if(complex.CrossingCount()>0)
            {
              Diagram diagram=complex.ToSingleDiagram();
              if(diagram.InvalidQ()) return 4;
              auto code=diagram.template PDCode<std::int64_t,{.signQ=false,.colorQ=false}>();
              for(std::int64_t c=0;c<diagram.CrossingCount();++c)
                {
                  if(c) output<<',';
                  output<<"X["<<code(c,0)<<','<<code(c,1)<<','<<code(c,2)<<','<<code(c,3)<<']';
                }
            }
          output<<"]\n";
        }
    }
}
