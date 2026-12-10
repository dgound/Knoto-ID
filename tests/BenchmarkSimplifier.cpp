// Simplification-only timing on identical projected diagrams. Projection and
// polynomial evaluation are deliberately outside the timed interval.
#include "Polygon.hh"
#include <chrono>
#include <iomanip>

int main(int argc,char** argv)
{
  if(argc!=6) return 2;
  const std::string family=argv[2],method=argv[3];
  const bool cyclic=family=="knot",planar=family=="plane";
  if((family!="knot" && family!="sphere" && family!="plane") ||
     (method!="native" && method!="fast" && method!="none")) return 2;
  Polygon polygon(argv[1],cyclic,false);
  PlanarDiagram original=polygon.get_planar_diagram(.23,.47,1,planar);
  const int repeats=std::stoi(argv[4]);
  if(repeats<1) return 2;
  std::cout<<std::setprecision(12);
  for(int repeat=0;repeat<repeats;++repeat)
    {
      PlanarDiagram diagram=original;
      const auto start=std::chrono::steady_clock::now();
      if(method=="native") diagram.simplify_with_pass_moves();
      if(method=="fast") diagram.simplify_with_pass_moves_fast();
      const double elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
      std::cout<<original.get_nb_crossings(true)<<'\t'<<diagram.get_nb_crossings(true)<<'\t'<<elapsed<<std::endl;
      if(repeat==0 && std::string(argv[5])!="-")
        {
          diagram.save_to_file_KnotTheory(argv[5],true);
          // Four-column CCW PD is shared by Knoodle and Knoto-ID.
          std::ofstream tsv(std::string(argv[5])+".tsv");
          for(const Crossing& c:diagram.get_crossings())
            if(c.arc1>=0) tsv<<c.arc0<<'\t'<<c.arc1<<'\t'<<c.arc2<<'\t'<<c.arc3<<'\n';
        }
    }
}
