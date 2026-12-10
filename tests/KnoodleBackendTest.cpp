#include "Polygon.hh"
#include "PolynomialInvariant.hh"
#include "PassMoveSelection.hh"
#include <random>

int main()
{
  try
    {
      for(const std::string sign:{"+","-"})
        {
          PlanarDiagram curl(false);
          curl.load_from_string_extended_gauss_code("-1 1 "+sign,true);
          for(bool reverse:{false,true})
            {
              PlanarDiagram diagram=curl;
              if(reverse) diagram.change_orientation();
              const auto choice=simplify_with_frontier_selection(diagram,100000,2000);
              if(diagram.get_nb_crossings(true)!=0 || !choice.kept_candidate)
                throw std::runtime_error("one-crossing closed curl did not simplify");
              PolynomialInvariant engine(diagram,false);
              if(!(engine.get_polynomial_recursive("frontier",true)==Polynomial("1")))
                throw std::runtime_error("one-crossing curl invariant changed");
            }
        }
      std::mt19937 random(57892);
      std::uniform_real_distribution<double> coordinate(-1,1);
      int checked=0,changed=0,nontrivial=0;
      for(int trial=0;trial<300;++trial)
        {
          const int n=8+trial%10;
          std::vector<double> x(n),y(n),z(n);
          for(int i=0;i<n;++i) { x[i]=coordinate(random); y[i]=coordinate(random); z[i]=coordinate(random); }
          Polygon open(x,y,z,false,false);
          if(open.get_planar_diagram(.23,.47,1,false).get_nb_crossings(true)<2) continue;
          Polygon polygon(x,y,z,true,false);
          PlanarDiagram original=polygon.get_planar_diagram(.23,.47,1,false);
          if(trial%2) original.change_orientation();
          PlanarDiagram baseline=original;
          baseline.simplify();
          if(baseline.get_nb_crossings(true)>20) continue;
          PolynomialInvariant first(baseline,false);
          first.set_timeout(20);
          const auto expected=first.get_polynomial_recursive("frontier",true);
          PlanarDiagram fast=original;
          fast.simplify_with_pass_moves_fast();
          if(!fast.check()) throw std::runtime_error("invalid adapter output");
          PolynomialInvariant second(fast,false);
          second.set_timeout(20);
          if(!(expected==second.get_polynomial_recursive("frontier",true)))
            throw std::runtime_error("upstream adapter changed Jones polynomial");
          changed+=fast.get_nb_crossings(true)<original.get_nb_crossings(true);
          nontrivial+=fast.get_nb_crossings(true)>0;
          const auto rng=random_generator;
          const auto choice=simplify_with_frontier_selection(original,0,0);
          if(!choice.baseline_evaluated &&
             (original.get_nb_crossings(true)!=0 || random_generator!=rng || !choice.kept_candidate))
            throw std::runtime_error("invalid crossing-free shortcut");
          ++checked;
        }
      if(checked<200 || !changed || !nontrivial) return 1;
      std::cout<<checked<<" upstream round trips; "<<changed<<" reduced; "<<nontrivial<<" nontrivial\n";
    }
  catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
