#include "PolynomialInvariant.hh"

int main(int argc,char** argv)
{
  if(argc!=2) return 2;
  const char* families[]={"closed","open_sphere","open_plane"};
  const char* methods[]={"default","crossing_order","arc_order","region_order"};
  int comparisons=0;
  for(int family=0;family<3;++family)
    for(int fixture=0;fixture<3;++fixture)
      {
        std::ostringstream path;
        path<<argv[1]<<"/input/input_diagram_"<<families[family]<<"_"<<fixture<<".txt";
        std::ifstream file(path.str().c_str());
        if(!file) { std::cerr<<"Cannot open "<<path.str()<<"\n"; return 1; }
        std::string line;
        while(std::getline(file,line))
          {
            if(line.empty()) continue;
            const bool planar=family==2;
            PlanarDiagram diagram(planar);
            std::istringstream input(line);
            diagram.load_from_file_KnotTheory(input);
            // The brute-force evaluator retains general multiplication and
            // does not use the optimized recursive branch combination.
            PolynomialInvariant reference(diagram,planar,false);
            const Polynomial expected=reference.get_polynomial_simple();
            for(int method=0;method<4;++method)
              {
                PolynomialInvariant recursive(diagram,planar,false);
                const Polynomial actual=recursive.get_polynomial_recursive(methods[method],true);
                if(!(actual==expected))
                  {
                    std::cerr<<path.str()<<" ("<<methods[method]<<")\n"
                             <<"Expected:"<<expected<<"\nActual:"<<actual<<"\n";
                    return 1;
                  }
                ++comparisons;
              }
          }
      }
  std::cout<<comparisons<<" recursive/brute-force comparisons passed\n";
  return comparisons==48 ? 0 : 1;
}
