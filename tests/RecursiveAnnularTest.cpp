#include "PolynomialInvariant.hh"
#include "PlanarFrontier.hh"
#include "Polygon.hh"
#include <random>

int main()
{
  try
    {
      std::mt19937 random(20261210);
      std::uniform_real_distribution<double> coordinate(-1,1);
      int comparisons=0;
      RecursiveStatistics total;
      for(int trial=0;trial<60;++trial)
        {
          std::vector<double> x(8),y(8),z(8);
          for(int i=0;i<8;++i) { x[i]=coordinate(random); y[i]=coordinate(random); z[i]=coordinate(random); }
          Polygon open(x,y,z,false,false);
          if(open.get_planar_diagram(.23,.47,1,false).get_nb_crossings(true)<2) continue;
          Polygon polygon(x,y,z,true,false);
          PlanarDiagram diagram=polygon.get_planar_diagram(.23,.47,1,false);
          if(diagram.get_nb_crossings(true)<2 || diagram.get_nb_crossings(true)>8) continue;
          diagram.create_regions();
          auto crossings=diagram.get_crossings();
          std::set<int> faces;
          for(auto c:crossings) for(int k=0;k<4;++k) faces.insert(c.get_region(k,(k+1)%4));
          // Every ordered pair, including coincident punctures (ordinary Jones).
          for(int outside:faces) for(int inside:faces)
            {
              FrontierStatistics fs;
              auto terms=decorated_frontier(crossings,true,false,
                frontier_marked_arcs(crossings,outside,inside),65536,4194304,PolynomialDeadline(10),fs);
              auto expected=assemble_decorated_frontier(terms,{"A","v"},true,true,false,diagram.get_writhe());
              RecursiveStatistics rs;
              auto actual=PolynomialInvariant::annular_polynomial_recursive(crossings,diagram.get_writhe(),outside,inside,10,&rs);
              if(!(actual==expected))
                {
                  diagram.save_to_file_list(std::cerr);
                  std::cerr<<"faces "<<outside<<" "<<inside<<"\n"<<actual<<"\n"<<expected<<"\n";
                  throw std::runtime_error("Annular simplifying recursion differs from frontier");
                }
              ++comparisons;
              total.type_I+=rs.type_I; total.type_II+=rs.type_II;
              total.interior_type_I+=rs.interior_type_I; total.interior_type_II+=rs.interior_type_II;
            }
        }
      if(comparisons<100 || !total.interior_type_I || !total.interior_type_II)
        throw std::runtime_error("Insufficient annular branch reduction coverage");
      std::cout<<comparisons<<" annular comparisons; interior RI="<<total.interior_type_I
               <<" RII="<<total.interior_type_II<<"\n";
    }
  catch(const std::exception& e) { std::cerr<<e.what()<<"\n"; return 1; }
}
