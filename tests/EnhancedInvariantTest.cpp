#include "PolynomialInvariant.hh"
#include "Polygon.hh"
#include <random>

namespace {
int comparisons=0;
std::string context;
void require(bool condition,const char* message)
{ if(!condition) throw std::runtime_error(message); }
void equal(const Polynomial& a,const Polynomial& b,const char* context)
{
  ++comparisons;
  if(!(a==b))
    { std::cerr<<context<<"\nLeft:"<<a<<"\nRight:"<<b<<"\n"; throw std::runtime_error("Polynomial mismatch"); }
}

void check_diagram(PlanarDiagram diagram,bool planar,bool arrow,bool cyclic)
{
  PolynomialInvariant engine(diagram,planar,arrow);
  engine.set_timeout(10);
  Polynomial reference=engine.get_polynomial_recursive("legacy",true);
  equal(reference,engine.get_polynomial_recursive("default",true),"Cached regions");
  equal(reference,engine.get_polynomial_recursive("verify",true),"Verified regions/statistics/boundaries");
  equal(reference,engine.get_polynomial_recursive("arc_order",true),"Alternative crossing order");
  equal(reference,engine.get_polynomial_recursive("auto",true),"Automatic engine");
  const bool supported=cyclic||diagram.is_cyclic()||(!planar&&!arrow);
  if(supported)
    {
      equal(reference,engine.get_polynomial_recursive("frontier",true),"Frontier bracket");
      equal(reference,engine.get_polynomial_recursive("verify",true),"Reuse after frontier evaluation");
    }
  else
    {
      bool rejected=false;
      try { engine.get_polynomial_recursive("frontier",true); }
      catch(const std::invalid_argument&) { rejected=true; }
      require(rejected,"Unsupported invariant must not use frontier states");
    }
  if(!arrow&&diagram.get_nb_crossings(true)<=12)
    equal(reference,engine.get_polynomial_simple(),"Independent exhaustive smoothing");
  diagram.simplify();
  PolynomialInvariant simplified(diagram,planar,arrow);
  equal(reference,simplified.get_polynomial_recursive("auto",true),"Reidemeister I/II invariance");
}

void check_exact_arithmetic()
{
  IntegerLaurent large(1);
  large.coefficients[0]<<=100;
  Polynomial p=Polynomial::from_integer_laurent(large);
  require(p.to_string()==" + 1267650600228229401496703205376","Large coefficient serialization");
  equal(p,Polynomial(p.to_string(),std::vector<std::string>(1,"A")),"Large coefficient round-trip");
  Polynomial mixed=p;
  mixed.add(0.5);
  Polynomial two(std::vector<std::string>(1,"A")); two.add(2);
  mixed.multiply(two);
  Polynomial expected=p; expected.add(p); expected.add(1);
  equal(mixed,expected,"Exact integer/fraction arithmetic");
  Polynomial alias=p; alias.add(alias);
  IntegerLaurent doubled=large; doubled.add_shifted(large,0);
  equal(alias,Polynomial::from_integer_laurent(doubled),"Exact self-addition");
  for(int shift=-7;shift<=7;++shift)
    {
      IntegerLaurent value(1); value.offset=-3;
      value.coefficients.push_back(-2); value.coefficients.push_back(3);
      IntegerLaurent shifted=value; shifted.shift(shift);
      Polynomial expected_shift=Polynomial::from_integer_laurent(value);
      expected_shift.shift_exponents("A",shift);
      equal(Polynomial::from_integer_laurent(shifted),expected_shift,"Dense exponent translation");
      value.multiply_delta();
      Polynomial delta("-A^2-A^(-2)",std::vector<std::string>(1,"A"));
      expected_shift.multiply(delta);
      value.shift(shift);
      equal(Polynomial::from_integer_laurent(value),expected_shift,"Dense loop-factor multiplication");
    }
}
}

int main(int argc,char** argv)
{
  if(argc!=2) return 2;
  try
    {
      // Exercise the rollback data structure independently of graph traversal.
      RollbackUnionFind components(6);
      components.join(0,1); std::size_t a=components.snapshot();
      components.join(2,3); components.join(0,3); std::size_t b=components.snapshot();
      components.join(4,5); components.join(0,5); components.rollback(b);
      require(components.find(0)==components.find(2)&&components.find(4)!=components.find(5),"Nested rollback");
      components.rollback(a);
      require(components.find(0)==components.find(1)&&components.find(0)!=components.find(2),"Outer rollback");

      check_exact_arithmetic();
      const char* families[]={"closed","open_sphere","open_plane"};
      for(int family=0;family<3;++family)
        for(int fixture=0;fixture<3;++fixture)
          {
            std::ostringstream path; path<<argv[1]<<"/input/input_diagram_"<<families[family]<<"_"<<fixture<<".txt";
            std::ifstream file(path.str().c_str()); require(bool(file),"Missing fixture");
            std::string line;
            while(std::getline(file,line)) if(!line.empty())
              for(int arrow=0;arrow<(family==0 ? 1 : 2);++arrow)
                {
                  PlanarDiagram diagram(family==2); std::istringstream input(line);
                  diagram.load_from_file_KnotTheory(input);
                  context=path.str()+" arrow="+std::to_string(arrow);
                  check_diagram(diagram,family==2,arrow,family==0);
                }
          }

      // Deterministic spatial curves give valid planar diagrams with diverse
      // endpoints, faces, self-loops, and crossing patterns, without assuming
      // an arbitrary Gauss word is realizable in the plane.
      std::mt19937 random(42);
      std::uniform_real_distribution<double> coordinate(-1,1);
      for(int trial=0;trial<32;++trial)
        {
          std::vector<double> x(8),y(8),z(8);
          for(int i=0;i<8;++i) { x[i]=coordinate(random); y[i]=coordinate(random); z[i]=coordinate(random); }
          for(int family=1;family<3;++family)
            {
              Polygon polygon(x,y,z,family==0,false);
              context="Spatial trial "+std::to_string(trial)+" family="+std::to_string(family);
              PlanarDiagram diagram=polygon.get_planar_diagram(0.23,0.47,1,family==2);

              for(int arrow=0;arrow<(family==0 ? 1 : 2);++arrow)
                check_diagram(diagram,family==2,arrow,family==0);
            }
        }

      for(int crossings=10;crossings<=20;crossings+=10)
        {
          context="Weaving braid "+std::to_string(crossings);
          PlanarDiagram diagram(false);
          diagram.load_from_file_KnotTheory(std::string(argv[1])+"/input/frontier_weaving_"+std::to_string(crossings)+".pd");
          check_diagram(diagram,false,false,true);
          std::vector<Crossing> mirrored=diagram.get_crossings();
          for(std::size_t c=0;c<mirrored.size();++c) std::swap(mirrored[c].arc1,mirrored[c].arc3);
          PlanarDiagram mirror(mirrored,false);
          FrontierStatistics statistics;
          IntegerLaurent original=frontier_jones(diagram.get_crossings(),true,diagram.get_writhe(),65536,4194304,10,time(NULL),statistics);
          long inverse_offset=-original.highest();
          std::reverse(original.coefficients.begin(),original.coefficients.end()); original.offset=inverse_offset;
          PolynomialInvariant mirror_engine(mirror,false);
          equal(Polynomial::from_integer_laurent(original),mirror_engine.get_polynomial_recursive("frontier",true),"Mirror substitutes A^-1");
        }

      context="Connected sum of 40 trefoils";
      {
        std::ifstream file((std::string(argv[1])+"/input/frontier_random_braids.pd").c_str());
        require(bool(file),"Missing random braid fixtures");
        std::string line;
        int number=0;
        while(std::getline(file,line)) if(!line.empty())
          {
            context="Random braid "+std::to_string(++number);
            PlanarDiagram diagram(false); diagram.load_from_string_KnotTheory(line);
            check_diagram(diagram,false,false,true);
          }
        require(number==24,"Incomplete random braid fixtures");
      }
      context="Connected sum of 40 trefoils";
      PlanarDiagram composite(false);
      composite.load_from_file_KnotTheory(std::string(argv[1])+"/input/frontier_trefoil_sum_40.pd");
      Polynomial factor("A^4+A^12-A^16",std::vector<std::string>(1,"A"));
      Polynomial expected_composite=Polynomial::from_integer_laurent(IntegerLaurent(1));
      for(int factor_index=0;factor_index<40;++factor_index) expected_composite.multiply(factor);
      PolynomialInvariant composite_engine(composite,false);
      Polynomial composite_result=composite_engine.get_polynomial_recursive("frontier",true);
      equal(expected_composite,composite_result,"Independent connected-sum product beyond double precision");
      equal(composite_result,Polynomial(composite_result.to_string(),std::vector<std::string>(1,"A")),"Large invariant serialization round-trip");

      context="Resource limits";
      PlanarDiagram trefoil(false);
      trefoil.load_from_string_KnotTheory("PD[X[0,3,1,4],X[2,5,3,0],X[4,1,5,2]];");
      PolynomialInvariant engine(trefoil,false);
      Polynomial reference=engine.get_polynomial_recursive("legacy",true);
      engine.set_frontier_limits(1,1);
      bool limited=false;
      try { engine.get_polynomial_recursive("frontier",true); }
      catch(const FrontierLimit&) { limited=true; }
      require(limited,"Frontier resource limit did not trigger");
      equal(reference,engine.get_polynomial_recursive("auto",true),"Fallback after budget exhaustion");
      engine.set_frontier_limits(65536,4194304);
      equal(reference,engine.get_polynomial_recursive("frontier",true),"Reuse after budget exhaustion");
      FrontierStatistics statistics;
      bool timed_out=false;
      try { frontier_jones(trefoil.get_crossings(),true,trefoil.get_writhe(),65536,4194304,1,time(NULL)-2,statistics); }
      catch(const std::runtime_error&) { timed_out=true; }
      require(timed_out,"Frontier timeout did not trigger");

      std::cout<<comparisons<<" enhanced-engine comparisons passed\n";
    }
  catch(const std::exception& error)
    { std::cerr<<context<<": "<<error.what()<<"\n"; return 1; }
  return 0;
}
