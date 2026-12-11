// Differential certificate/order checks and deterministic old/new diagram dump.
#include "Polygon.hh"
#include "PassMoves.hh"
#include "FrontierComplexity.hh"
#include <random>
#include <fstream>

namespace {
void require(bool ok,const char* message) { if(!ok) throw std::runtime_error(message); }
FrontierComplexity reference_cost(const std::vector<Crossing>& cr,bool cyclic)
{
  FrontierComplexity result;
  std::set<int> active;
  if(!cyclic) { active.insert(-1); active.insert(-2); }
  std::vector<int> remaining;
  for(int c=0;c<static_cast<int>(cr.size());++c)
    if(cr[c].arc0>=0)
      { if(cr[c].arc1<0) active.insert(cr[c].arc0); else remaining.push_back(c); }
  std::size_t step=0;
  while(!remaining.empty())
    {
      result.max_boundary=std::max(result.max_boundary,active.size());
      const double pairs=active.size()/2;
      const double term=std::log(static_cast<double>(++step))+std::lgamma(2*pairs+1)
        -std::lgamma(pairs+1)-std::lgamma(pairs+2);
      const double high=std::max(result.log_work,term),low=std::min(result.log_work,term);
      result.log_work=high+std::log1p(std::exp(low-high));
      const auto chosen=frontier_next_crossing(cr,remaining,active);
      const Crossing& c=cr[remaining[chosen]];
      remaining.erase(remaining.begin()+chosen);
      for(int p=0;p<4;++p)
        {
          const int arc=c.get_arc(p);
          bool loop=false;
          for(int q=0;q<4;++q) if(q!=p && c.get_arc(q)==arc) loop=true;
          if(!loop) { if(active.count(arc)) active.erase(arc); else active.insert(arc); }
        }
      result.max_boundary=std::max(result.max_boundary,active.size());
    }
  return result;
}
int certificates=0,diagrams=0;
void inspect(PlanarDiagram diagram,std::ostream& output,std::mt19937& rng)
{
  diagram.create_regions();
  auto cr=diagram.get_crossings();
  const auto reference=reference_cost(cr,diagram.is_cyclic());
  const auto actual=frontier_complexity(cr,diagram.is_cyclic());
  require(reference.max_boundary==actual.max_boundary && reference.log_work==actual.log_work,
          "frontier selection cost changed");
#ifdef NATIVE_OPTIMIZATION_CHECKS
  if(diagram.get_nb_crossings(true)>0)
    {
      const int arcs=diagram.get_nb_arcs();
      std::vector<int> left(arcs,-1),right(arcs,-1);
      std::vector<std::array<int,2>> ends(arcs,std::array<int,2>{{-1,-1}});
      std::set<int> regions;
      for(int c=0;c<static_cast<int>(cr.size());++c)
        for(int p=0;p<(cr[c].arc1<0 ? 1 : 4);++p)
          {
            const int a=cr[c].get_arc(p);
            ends[a][ends[a][0]<0 ? 0 : 1]=c;
            if(cr[c].arc1<0) left[a]=right[a]=cr[c].region01;
            else if(cr[c].get_arc((p+2)%4)==(a+1)%arcs)
              { left[a]=cr[c].get_region(p,(p+3)%4); right[a]=cr[c].get_region(p,(p+1)%4); }
            regions.insert(cr[c].get_region(p,(p+1)%4));
          }
      const int count=*regions.rbegin()+1;
      std::vector<std::vector<int>> face_arcs(count);
      for(int a=0;a<arcs;++a)
        { face_arcs[left[a]].push_back(a); if(left[a]!=right[a]) face_arcs[right[a]].push_back(a); }
      pass_moves_detail::DiskSupport fast(count,arcs,cr.size());
      for(int trial=0;trial<100;++trial)
        {
          std::set<int> faces;
          for(int f:regions) if(rng()%4==0) faces.insert(f);
          for(bool planar:{false,true})
            {
              require(fast.check(cr,left,right,faces,planar,face_arcs,ends)==
                      pass_moves_detail::disk_support(cr,left,right,faces,planar,face_arcs,ends),
                      "disk protection changed");
              ++certificates;
            }
        }
    }
#endif
  diagram.simplify();
  diagram.save_to_file_extended_gauss_code(output,true);
  diagram.simplify_with_pass_moves();
  require(diagram.check(),"invalid pass output");
  diagram.save_to_file_extended_gauss_code(output,true);
  ++diagrams;
}
}

int main(int argc,char** argv)
{
  if(argc!=2) return 2;
  try
    {
      std::ofstream output(argv[1]);
      require(bool(output),"cannot open output");
      std::mt19937 coordinates(77183),certificate_rng(91263);
      std::uniform_real_distribution<double> value(-1,1);
      for(int trial=0;trial<500;++trial)
        {
          const int n=8+trial%33;
          std::vector<double> x(n),y(n),z(n);
          for(int i=0;i<n;++i) { x[i]=value(coordinates); y[i]=value(coordinates); z[i]=value(coordinates); }
          for(int family=0;family<3;++family)
            {
              Polygon open(x,y,z,false,false);
              if(open.get_planar_diagram(.23,.47,1,false).get_nb_crossings(true)<2) continue;
              Polygon polygon(x,y,z,family==0,false);
              PlanarDiagram diagram=polygon.get_planar_diagram(.23,.47,1,family==2);
              inspect(diagram,output,certificate_rng);
              diagram.change_orientation();
              inspect(diagram,output,certificate_rng);
            }
        }
      std::cout<<diagrams<<" diagrams; "<<certificates<<" disk certificate comparisons\n";
    }
  catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
