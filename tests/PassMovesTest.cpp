#include "Polygon.hh"
#include "PolynomialInvariant.hh"
#include "DoubleBranchedCover.hh"
#include "InPlacePassMoves.hh"
#include <random>

namespace {
int checked=0,changed[3]={0,0,0},comparisons=0,loop_cases[3]={0,0,0};
std::string context;
void require(bool ok,const std::string& message)
{ if(!ok) throw std::runtime_error(context+": "+message); }
void equal(const Polynomial& a,const Polynomial& b)
{
  ++comparisons;
  if(!(a==b))
    { std::cerr<<a<<"\n"<<b<<"\n"; require(false,"invariant changed"); }
}
void check(PlanarDiagram before,int family)
{
  before.simplify();
  PlanarDiagram after=before;
  const int moves=after.simplify_with_pass_moves();
  require(after.check(),"invalid output");
  require(before.is_cyclic()==after.is_cyclic(),"endpoints changed");
  require(after.get_nb_crossings(true)<=before.get_nb_crossings(true),"crossings increased");
  require(moves==0 || after.get_nb_crossings(true)<before.get_nb_crossings(true),"move did not reduce");
  require(after.simplify_with_pass_moves()==0,"not at fixed point");
  ++checked;
  if(!moves) return;
  if(before.get_nb_crossings(true)>1) {
    before.create_regions();
    pass_moves_detail::InPlacePassEngine traced(before.get_crossings(),family==0,family==2,true);
    traced.simplify();
    if(traced.stats.loop_collapses) ++loop_cases[family];
  }
  ++changed[family];
  const bool planar=family==2;
  for(int arrow=0;arrow<(family==0?1:2);++arrow)
    {
      PolynomialInvariant first(before,planar,arrow),second(after,planar,arrow);
      first.set_timeout(20); second.set_timeout(20);
      equal(first.get_polynomial_recursive("frontier",true),
            second.get_polynomial_recursive("frontier",true));
      if(!arrow && before.get_nb_crossings(true)<=12)
        equal(first.get_polynomial_simple(),second.get_polynomial_simple());
    }
  if(planar && before.get_nb_crossings(true)<=8)
    equal(double_branched_cover_polynomial(before,20,"frontier"),
          double_branched_cover_polynomial(after,20,"frontier"));
}
}

int main(int argc,char** argv)
{
  if(argc!=2) return 2;
  try
    {
      {
        std::vector<Crossing> endpoints(2,Crossing(0));
        endpoints[0].region01=endpoints[1].region01=1;
        PlanarDiagram arc(endpoints,true);
        context="trivial planar knotoid DBC";
        equal(double_branched_cover_polynomial(arc,0,"frontier"),
              Polynomial("v",std::vector<std::string>{"A","v"}));
      }
      {
        // The same spherical embedding with each possible exterior region.
        // Some spherical reroutings must be blocked when infinity is protected.
        PlanarDiagram sphere(false);
        sphere.load_from_string_extended_gauss_code(
          "-1 -2 -3 4 2 -5 6 1 5 3 -4 -6 ++----",false);
        sphere.create_regions();
        std::vector<Crossing> original=sphere.get_crossings();
        std::set<int> regions;
        for(Crossing& c:original) for(int p=0;p<(c.arc1<0?1:4);++p)
          regions.insert(c.get_region(p,(p+1)%4));
        PlanarDiagram reduced=sphere;
        require(reduced.simplify_with_pass_moves()>0,"spherical regression did not reduce");
        bool blocked=false;
        for(int exterior:regions)
          {
            std::vector<Crossing> planar=original;
            for(Crossing& c:planar) for(int p=0;p<4;++p)
              c.set_region(p,(p+1)%4,c.get_region(p,(p+1)%4)==exterior?1:-1);
            PlanarDiagram diagram(planar,true),result=diagram;
            result.simplify_with_pass_moves();
            blocked |= result.get_nb_crossings(true)>reduced.get_nb_crossings(true);
            context="exterior region "+std::to_string(exterior);
            check(diagram,2);
          }
        require(blocked,"planar exterior failed to constrain spherical rerouting");
      }
      {
        // A non-minimal 19-crossing knotoid whose protected over-loop is
        // actually collapsed. Exercise all open invariants, including DBC,
        // rather than relying only on minimal catalogue entries.
        const char* codes[]={"1 2 3 4 5 6 7 8 9 10 -2 11 -12 -5 -13 -7 -14 -15 -10 -3 -11 -1 -16 17 -18 12 -4 -9 -19 14 -17 16 15 19 -8 13 -6 18 +--++--+-+--++-++-+","1 2 3 4 5 6 7 8 9 10 -2 11 -12 -5 -13 -7 -14 -15 -10 -3 -11 -1 -16 17 -18 12 -4 -9 -19 14 -17 16 15 19 -8 13 -6 18 +--++--+-+--++-++-+ 0 12 21 22 24 25 31 38"};
        for(int family=1;family<=2;++family) {
          context="protected loop-collapse regression family "+std::to_string(family);
          PlanarDiagram original(family==2);
          original.load_from_string_extended_gauss_code(codes[family-1],false);
          check(original,family);
          if(family==2) {
            PlanarDiagram reduced=original; reduced.simplify_with_pass_moves();
            equal(double_branched_cover_polynomial(original,20,"frontier"),
                  double_branched_cover_polynomial(reduced,20,"frontier"));
          }
        }
      }
      const char* families[]={"closed","open_sphere","open_plane"};
      for(int f=0;f<3;++f) for(int fixture=0;fixture<3;++fixture)
        {
          std::string path=std::string(argv[1])+"/input/input_diagram_"+families[f]+"_"+std::to_string(fixture)+".txt";
          std::ifstream input(path); require(bool(input),"missing fixture");
          std::string line;
          while(std::getline(input,line)) if(!line.empty())
            {
              context=path+" "+line;
              PlanarDiagram diagram(f==2); diagram.load_from_string_KnotTheory(line);
              check(diagram,f);
            }
        }
      std::mt19937 random(910237);
      std::uniform_real_distribution<double> coordinate(-1,1);
      for(int trial=0;trial<600;++trial)
        {
          const int size=8+trial%7;
          std::vector<double> x(size),y(size),z(size);
          for(int i=0;i<size;++i) { x[i]=coordinate(random); y[i]=coordinate(random); z[i]=coordinate(random); }
          for(int f=0;f<3;++f)
            {
              context="random "+std::to_string(trial)+" family "+std::to_string(f);
              // The existing polygon projector rejects one of the two cyclic
              // one-crossing labelings. Avoid that unrelated input path by
              // requiring at least two crossings before adding the closing edge.
              if(f==0)
                {
                  Polygon open(x,y,z,false,false);
                  if(open.get_planar_diagram(0.23,0.47,1,false).get_nb_crossings(true)<2) continue;
                }
              Polygon polygon(x,y,z,f==0,false);
              PlanarDiagram diagram=polygon.get_planar_diagram(0.23,0.47,1,f==2);
              diagram.simplify();
              if(diagram.get_nb_crossings(true)>16) continue;
              std::ostringstream code; diagram.save_to_file_extended_gauss_code(code,true);
              context+=" "+code.str();
              check(diagram,f);
              diagram.change_orientation();
              check(diagram,f);
            }
        }
      for(int f=0;f<3;++f)
        require(changed[f]>0,std::string("no pass moves exercised for ")+families[f]);
      for(int f=0;f<3;++f) require(loop_cases[f]>0,"loop-collapse invariants not exercised");
      std::cout<<checked<<" diagrams; changed knot/sphere/plane: "
               <<changed[0]<<"/"<<changed[1]<<"/"<<changed[2]
               <<"; "<<comparisons<<" invariant comparisons; loop cases "
               <<loop_cases[0]<<"/"<<loop_cases[1]<<"/"<<loop_cases[2]<<"\n";
    }
  catch(const std::exception& error)
    { std::cerr<<context<<"\n"<<error.what()<<"\n"; return 1; }
}
