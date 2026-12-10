#include "PassSearch.hh"
#include <numeric>
#include <queue>
#include <random>
#include <iostream>

int main()
{
  using namespace pass_moves_detail;
  std::mt19937 random(846298);
  int checked=0;
  for(int graph=0;graph<300;++graph)
    {
      const int regions=3+random()%40,arcs=10+random()%100;
      std::vector<int> left(arcs),right(arcs);
      for(int a=0;a<arcs;++a) { left[a]=random()%regions; right[a]=random()%regions; }
      const std::set<int> forbidden=graph%2 ? std::set<int>{0,1} : std::set<int>{};
      PassSearch search(left,right,regions,forbidden,graph%3!=0);
      for(int trial=0;trial<100;++trial)
        {
          const int start=random()%arcs,length=2+random()%(arcs-2),end=(start+length)%arcs;
          std::vector<int> component(regions),hidden(arcs,0);
          std::iota(component.begin(),component.end(),0);
          // Deliberately simple independent oracle: relabel all vertices on
          // every contraction, explicitly build the graph, then ordinary BFS.
          for(int j=0;j<=length;++j)
            {
              int a=(start+j)%arcs,l=component[left[a]],r=component[right[a]];
              hidden[a]=1;
              for(int& f:component) if(f==r) f=l;
            }
          std::vector<std::vector<int>> adjacency(regions);
          for(int a=0;a<arcs;++a)
            if(!hidden[a] && !forbidden.count(left[a]) && !forbidden.count(right[a]))
              {
                adjacency[component[left[a]]].push_back(component[right[a]]);
                adjacency[component[right[a]]].push_back(component[left[a]]);
              }
          const int source=component[left[start]],target=component[left[end]];
          std::vector<int> distance(regions,-1);
          std::queue<int> queue; queue.push(source); distance[source]=0;
          while(!queue.empty())
            {
              int f=queue.front(); queue.pop();
              for(int next:adjacency[f]) if(distance[next]<0)
                { distance[next]=distance[f]+1; queue.push(next); }
            }
          std::vector<Step> path;
          const bool found=search.shortest(start,length,path);
          if(found!=(distance[target]>=0 && distance[target]<length) ||
             (found && static_cast<int>(path.size())!=distance[target])) return 1;
          int position=source;
          if(found)
            {
              for(const Step& s:path)
                {
                  if(hidden[s.arc] || forbidden.count(s.from) || forbidden.count(s.to) ||
                     component[s.from]!=position ||
                     !((left[s.arc]==s.from && right[s.arc]==s.to) ||
                       (right[s.arc]==s.from && left[s.arc]==s.to))) return 2;
                  position=component[s.to];
                }
              if(position!=target) return 3;
            }
          ++checked;
        }
    }
  std::cout<<checked<<" contracted shortest paths matched independent BFS\n";
}
