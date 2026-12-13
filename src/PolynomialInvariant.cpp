// Copyright (C) 2017 by SIB Swiss Institute of Bioinformatics, Julien Dorier and Dimos Goundaroulis.
// 
// This file is part of project Knoto-ID.
// 
// Knoto-ID is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 2 of the License, or
// (at your option) any later version.
// 
// Knoto-ID is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
// 
// You should have received a copy of the GNU General Public License
// along with Knoto-ID.  If not, see <http://www.gnu.org/licenses/>.


#include "PolynomialInvariant.hh"
#include "PlanarFrontier.hh"
#include "PassMoveEvaluation.hh"
#include <deque>
#include <memory>
#include <cmath>


using namespace std;
using namespace boost;

//************************************************************
//**********************   PolynomialInvariant   **********************
//************************************************************
PolynomialInvariant::PolynomialInvariant(PlanarDiagram & diagram_original,bool flag_planar,bool flag_arrow_polynomial,bool flag_debug):flag_planar(flag_planar),flag_debug(flag_debug),diagram(diagram_original),flag_arrow_polynomial(flag_arrow_polynomial)
{
  
  //NOTE: region 1 corresponds to exterior, and is only used if flag_planar=true. Otherwise, region numbering starts at 2.
  //NOTE: crossings will be split in two ways (crossing_type): 0 or 1
  //
  //    |         |    
  //  -----  by --/ /--   (case crossing_type=0)
  //    |           |
  //    
  //
  //    |           |  
  //  -----  by --\ \--   (case crossing_type=1)
  //    |         |

  //additionaly, we define two tables mapping crossing_number to edges:
  //map_crossing_to_edge_1[n]=pair<e1,flag1> such that
  //map_crossing_to_edge_2[n]=pair<e2,flag2> such that
  // if flag1: graph_regions[e1].length=2*crossing_type[n]
  // if flag2: graph_regions[e2].length=2-2*crossing_type[n]
  //Note: if flag1=false: e1 is not defined
  //Note: if flag2=false: e2 is not defined (no edge corresponding to this crossing
  
  // For the writhe of the diagram, we use the following sign convention:
  //
  //     ^
  //     |
  //  <------   => -1
  //     | 
  //    
  //     ^
  //     |
  //  ------>   => +1
  //     | 
  //    

  //create graph_region
  diagram.create_regions();
  if(flag_debug)
    {
      cerr<<"PD_code"<<endl;
      diagram.save_to_file_list(cerr);
    }
  //create "distance" graph with nodes=regions, edges = nb arcs to cross (with property d=nb arcs to cross)
  crossings=diagram.get_crossings();
  normalization_writhe=diagram.get_writhe();
  initialize_region_graph();
}

PolynomialInvariant::PolynomialInvariant(const vector<Crossing>& annular_crossings,
    int writhe,int outside,int inside)
  : flag_annular(true),annular_outside(outside),annular_inside(inside),
    normalization_writhe(writhe),flag_debug(false),flag_planar(false),
    diagram(false),crossings(annular_crossings),flag_arrow_polynomial(false)
{
  if(crossings.empty()) throw invalid_argument("Annular recursion requires a nonempty PD");
  initialize_region_graph();
  if(!flag_cyclic) throw invalid_argument("Annular recursion requires closed curves");
  for(int r:{outside,inside})
    if(r<0 || static_cast<size_t>(r)>=map_region_to_vertex.size() ||
       map_region_to_vertex[r]==graph_traits<graph_t>::null_vertex())
      throw invalid_argument("Annular recursion: missing marked face");
}

Polynomial PolynomialInvariant::annular_polynomial_recursive(const vector<Crossing>& crossings,
    int writhe,int outside,int inside,time_t timeout,RecursiveStatistics* statistics)
{
  PolynomialInvariant engine(crossings,writhe,outside,inside);
  engine.set_timeout(timeout);
  try
    {
      Polynomial result=engine.get_polynomial_recursive("recursive-simplify",true);
      if(statistics) *statistics=engine.get_recursive_statistics();
      return result;
    }
  catch(...)
    { if(statistics) *statistics=engine.get_recursive_statistics(); throw; }
}

bool PolynomialInvariant::protected_region(int region) const
{
  return flag_annular ? region==annular_outside || region==annular_inside
    : region==1 || region==region_endpoint1 || region==region_endpoint2;
}

Polynomial PolynomialInvariant::recursive_zero() const
{
  return exact_recursive ? Polynomial::from_integer_laurent(IntegerLaurent(),var_names,
                            vector<long>(var_names.size(),0)) : Polynomial(var_names);
}

void PolynomialInvariant::initialize_region_graph()
{
  timeout=0;
  use_region_cache=false;
  verify_region_cache=false;
  input_crossing_count=0;
  for(const Crossing& c:crossings) if(c.arc0>=0 && c.arc1>=0) ++input_crossing_count;
  boundary_arc_capacity=0;
  for(size_t c=0;c<crossings.size();++c)
    for(int k=0;k<4;++k) boundary_arc_capacity=max(boundary_arc_capacity,crossings[c].get_arc(k)+1);
  if(crossings.size()==0&&flag_planar)
    {
      //problem when using flag_planar=true with empty diagram. Since for empty diagrams there is no need for inside/outside information, we can as well set flag_planar=false
      flag_planar=false;
    }
  int r,ri,rj,d;
  region_endpoint1=-1;//endpoint 1 is in region region_endpoint1
  region_endpoint2=-1;//endpoint 2 is in region region_endpoint2
  crossing_endpoint1=-1;//endpoint 1 is in region region_endpoint1
  crossing_endpoint2=-1;//endpoint 2 is in region region_endpoint2
  vertex_descriptor vid,vid_i,vid_j;
  edge_descriptor eid;
  bool flag_found;
  EdgeProperties edge_prop;  
  map_crossing_to_edge_1.resize(crossings.size());
  map_crossing_to_edge_2.resize(crossings.size());
  //initialize to false
  for(int i=0;i<map_crossing_to_edge_1.size();i++)
    {
      map_crossing_to_edge_1[i].second=false;
      map_crossing_to_edge_2[i].second=false;
    }
  //vertex: property region -> vertex correspond to this region
  //edges: property length -> length = number of arcs to cross from source vertex (region) to target vertex (region), i.e. distance
  for(int n=0;n<crossings.size();n++)
    {
      if(crossings[n].arc0<0&&crossings[n].arc1<0&&crossings[n].arc2<0&&crossings[n].arc3<0)// removed
	continue;
      if(crossings[n].arc0>=0&&crossings[n].arc1<0&&crossings[n].arc2<0&&crossings[n].arc3<0)//endpoint => store region
	{
	  if(crossings[n].arc0==0)//first endpoint
	    {
	      region_endpoint1=crossings[n].region01;
	      crossing_endpoint1=n;
	    }
	  else
	    {
	      region_endpoint2=crossings[n].region01;
	      crossing_endpoint2=n;
	    }
	}
      //add nodes
      for(int i=0;i<4;i++)
	{
	  if(crossings[n].get_arc(i)<0)// removed or endpoint
	    continue;
	  r=crossings[n].get_region(i,(i+1)%4);
	  if(map_region_to_vertex.size()<r+1)
	    map_region_to_vertex.resize(r+1,graph_traits<graph_t>::null_vertex());
	  if(map_region_to_vertex[r]==graph_traits<graph_t>::null_vertex())//does not exist yet
	    {
	      vid=add_vertex(graph_regions);
	      graph_regions[vid].region=r;
	      map_region_to_vertex[r]=vid;
	    }	  
	}
      //add edges
      for(int i=0;i<4;i++)
	{
	  if(crossings[n].get_arc(i)<0)// removed or endpoint
	    continue;
	  ri=crossings[n].get_region(i,(i+1)%4);
	  vid_i=map_region_to_vertex[ri];
	  for(int j=i+1;j<4;j++)
	      {
		if(crossings[n].get_arc(j)<0)// removed or endpoint
		  continue;
		rj=crossings[n].get_region(j,(j+1)%4);
		vid_j=map_region_to_vertex[rj];
		map<pair<int,int>,vector<int> >::iterator it;
		d=1;
		if(j==i+2)//j>i always
		  {
		    d=2;//corresponds to original crossing configuration-n;//temporary (for debug), it can as will be left uninitialized (AND !=1) since it will be replaced later when type of crossing is known
		  }
		//ni -> nj
		edge_prop.length=d;
		if(edge_prop.length!=1)
		  {
		    edge_prop.sign=1-2*(i%2);
		    edge_prop.crossing=n;

		  }
		else
		  {
		    edge_prop.sign=0;
		    edge_prop.crossing=-1;
		  }

		edge_prop.multiplicity=1;
		//check if edge vid_i-vid_j exist with same length and sign. If yes, simply increment multiplicity. otherwise add edge
		//WARNING: if edge_prop.length!=1, i.e.  j==i+2 => always add
		bool flag_add=true;
		if(edge_prop.length==1)
		  {
		    for(graph_traits<graph_t>::out_edge_iterator it = out_edges(vid_i,graph_regions).first;it!=out_edges(vid_i,graph_regions).second;it++)
		      {
			if(target((*it),graph_regions)==vid_j&&graph_regions[*it].length==edge_prop.length&&graph_regions[*it].sign==edge_prop.sign)
			  {
			    flag_add=false;
			    //increment multiplicity
			    graph_regions[*it].multiplicity+=1;
			    break;
			  }
		      }
		  }
		if(flag_add)
		  {
		    tie(eid,flag_found)=add_edge(vid_i,vid_j, edge_prop,graph_regions);
		    if(edge_prop.length!=1)//=> j==i+2
		      {
			if(i%2==0)
			  map_crossing_to_edge_2[n]=make_pair(eid,true);
			else
			  map_crossing_to_edge_1[n]=make_pair(eid,true);
		      }
		  }
		    
	      }
	}
    }
  //check
  if(flag_planar&&map_region_to_vertex[1]==graph_traits<graph_t>::null_vertex())
    {
      cerr<<"ERROR PolynomialInvariant() flag_planar=true but exterior region not found"<<endl;
      exit(1);
    }
  if((region_endpoint1<0&&region_endpoint2>=0)||(region_endpoint1>=0&&region_endpoint2<0))
    {
      if(input_crossing_count==0)//only one arc
	{
	  if(region_endpoint1>=0)
	    region_endpoint2=region_endpoint1;
	  else if(region_endpoint2>=0)
	    region_endpoint1=region_endpoint2;
	}
      else
	{
	  cerr<<"ERROR PolynomialInvariant() found only one endpoint."<<endl;
	  exit(1);
	}
    }
  flag_cyclic=true;
  if(region_endpoint1>=0)
    flag_cyclic=false;

  /////////////////////
  //flag_cyclic=true, flag_planar=* flag_arrow_polynomial=*
  // => classical jones
  // => variables: A
  //
  //flag_cyclic=false, flag_planar=false flag_arrow_polynomial=false
  // => jones for knotoids
  // => variables: A
  //
  //flag_cyclic=false, flag_planar=true flag_arrow_polynomial=false
  // => Turaev loop bracket for knotoids
  // => variables: A,v
  //
  //flag_cyclic=false, flag_planar=false flag_arrow_polynomial=true
  // => arrow polynomial for knotoids
  // => variables: A, L1, L2, ... (L=lambda)
  //
  //flag_cyclic=false, flag_planar=true flag_arrow_polynomial=true
  // => loop arrow polynomial for knotoids
  // => variables: A,v,m1,m2,..,w1,w2,...,p1,p2,...,q1,q2,...

  var_names.clear();
  var_names.push_back("A");
  if(flag_annular) var_names.push_back("v");
  if(!flag_cyclic)
    {
      if(flag_planar)
	var_names.push_back("v");
      if(flag_arrow_polynomial)
	{
	  int nb_arcs=diagram.get_nb_arcs();
	  kinks.resize(nb_arcs);
	  if(flag_planar)
	    {
	      for(int i=0;i<nb_arcs/2;i++)
		{
		  stringstream ss;
		  ss<<i+1;
		  var_names.push_back("m"+ss.str());
		  var_names.push_back("w"+ss.str());	 
		  var_names.push_back("p"+ss.str());
		  var_names.push_back("q"+ss.str());	 
		}
	    }
	  else
	    {
	      for(int i=0;i<nb_arcs/2;i++)
		{
		  stringstream ss;
		  ss<<i+1;
		  var_names.push_back("L"+ss.str());
		}
	    }
	}
    }

  /////////debug graph//////////
  if(flag_debug)
    {
      cerr<<"--------------------------------------------"<<endl;      
      cerr<<"Jones polynomial: Distance Graph "<<endl;
      for(int i=0;i<map_region_to_vertex.size();i++)
	cerr<<" map_region_to_vertex["<<i<<"]="<<map_region_to_vertex[i]<<endl;
      for(int i=0;i<map_crossing_to_edge_1.size();i++)
	{
	  if(map_crossing_to_edge_1[i].second)
	    cerr<<" map_crossing_to_edge_1["<<i<<"]="<<map_crossing_to_edge_1[i].first<<" (r"<<graph_regions[source(map_crossing_to_edge_1[i].first,graph_regions)].region<<"-r"<< graph_regions[target(map_crossing_to_edge_1[i].first,graph_regions)].region<<")"<<endl;
	}
      for(int i=0;i<map_crossing_to_edge_2.size();i++)
	{
	  if(map_crossing_to_edge_2[i].second)
	    cerr<<" map_crossing_to_edge_2["<<i<<"]="<<map_crossing_to_edge_2[i].first<<" (r"<<graph_regions[source(map_crossing_to_edge_2[i].first,graph_regions)].region<<"-r"<< graph_regions[target(map_crossing_to_edge_2[i].first,graph_regions)].region<<")"<<endl;;
	}
      int n=0;
      for (graph_traits<graph_t>::vertex_iterator it = vertices(graph_regions).first; it!=vertices(graph_regions).second;it++)
	{
	  cerr<<" vertex "<<n<<": graph_regions["<<(*it)<<"].region="<<graph_regions[*it].region<<endl;
	  n++;
	}
      n=0;
      for (graph_traits<graph_t>::edge_iterator it = edges(graph_regions).first; it!=edges(graph_regions).second;it++)
	{      
	  cerr<<" edge "<<n<<": "<<source((*it),graph_regions)<<"-"<<target((*it),graph_regions)<<" (r"<<graph_regions[source((*it),graph_regions)].region<<"-r"<<graph_regions[target((*it),graph_regions)].region<<")"<<" i.e. graph_regions["<<(*it)<<"].length="<<graph_regions[*it].length<<" sign="<<graph_regions[*it].sign<<" multiplicity="<<graph_regions[*it].multiplicity<<endl;
	  n++;
	}
      if(flag_planar)
	cerr<<"Region exterior=1 node index: map_region_to_vertex[1]="<<map_region_to_vertex[1]<<endl;
      cerr<<"Region endpoint1="<<region_endpoint1<<" node index: map_region_to_vertex["<<region_endpoint1<<"]=";
      if(region_endpoint1>=0)
	cerr<<map_region_to_vertex[region_endpoint1]<<endl;
      else
	cerr<<"NA"<<endl;
      cerr<<"Region endpoint2="<<region_endpoint2<<" node index: map_region_to_vertex["<<region_endpoint2<<"]=";
      if(region_endpoint2>=0)
	cerr<<map_region_to_vertex[region_endpoint2]<<endl;
      else
	cerr<<"NA"<<endl;

    }


}

//---------------------------------------------------------------------------

Polynomial PolynomialInvariant::get_polynomial_simple()
{
  if(flag_arrow_polynomial&&!flag_cyclic)
    {
      cerr<<"ERROR PolynomialInvariant::get_polynomial_simple(): not implemented for (loop) arrow polynomial"<<endl;
      exit(1);
    }
  if(input_crossing_count==0)
    {
      Polynomial polynomial_jones(var_names);
      polynomial_jones.add(1);
      return polynomial_jones;
    }
  //we define a bit vector to store crossing types:
  // crossing_type[n]=0,1 if crossings[n] is set to type 0 or 1.
  // Note: it is also defined for n corresponding to endpoints, but ignored.

  //In this function, we evaluate the jones polynomial as:
  //jones(A,v)=(-A^3)^(-writhe)*sum_s (-A^2-A^(-2))^p(s)*v^q(s)*A^sigma(s)
  //were the sum runs over all realizations of the bit vector crossing_type (one realization of crossing_type is denoted s) WARNING: ignoring endpoints
  // sigma(s)=(number of crossing_type 0) - (number of crossing_type 1)  (WARNING: ignoring endpoints)
  // for knotoids:
  //   p(s)=number of rings disjoint from the segment joining the two endpoints
  //   q(s)=number of rings containing the segment joining the two endpoints (=0 on the sphere)
  // for closed knots:
  //   p(s)=number of rings - 1
  //   q(s)=0
  // writhe=writhe of the diagram, with following sign convention:
  //
  //     ^
  //     |
  //  <------   => -1
  //     | 
  //    
  //     ^
  //     |
  //  ------>   => +1
  //     | 
  //    
  
  ////////////loop over all combinations of crossing_type/////////////
  Polynomial polynomial_jones(var_names);
  Polynomial polynomial_A(var_names);//A
  polynomial_A.add(1,"A");
  Polynomial polynomial_A_inv(var_names);//A^-1
  polynomial_A_inv.add(1,"A",-1);
  Polynomial polynomial_delta(var_names);//-A^2-A^-2
  polynomial_delta.add(-1,"A",2);
  polynomial_delta.add(-1,"A",-2);
  vector<int> crossing_type(crossings.size());
  combination_first(crossing_type);

  deadline=PolynomialDeadline(timeout);
  t0=time(NULL);
  t1=time(NULL);
  count_real=0;
  bool flag_output_status=false;
  do
    {
      count_real+=1;
      if(deadline.expired()) throw runtime_error("PolynomialInvariant: Timeout.");
      if(!flag_debug&&time(NULL)-t1>=2)
	{
	  time_t t_tot=time(NULL)-t0;
	  if(flag_cyclic)
	    cerr<<"\r"<<"Polynomial "<<int(0.5+100*count_real*100.0/pow(2.0,(double)crossing_type.size()))/100.0<<" %"<<" elapsed time: "<<t_tot<<" s, remaining time: "<<lround(t_tot*pow(2.0,(double)crossing_type.size())/(double)count_real-t_tot)<<" s          ";
	  else
	    cerr<<"\r"<<"Polynomial "<<int(0.5+100*count_real*100/pow(2.0,(double)crossing_type.size()-2))/100.0<<" %"<<" elapsed time: "<<t_tot<<" s, remaining time: "<<lround(t_tot*pow(2.0,(double)crossing_type.size()-2)/(double)count_real-t_tot)<<" s          ";
	  t1=time(NULL);
	  flag_output_status=true;
	}
      if(flag_debug)
	{
	  cerr<<"crossing_type: ";
	  for(int i=0;i<crossing_type.size();i++)
	    cerr<<crossing_type[i];
	  cerr<<endl;
	}
      //assign length to each edge
      for(int n=0;n<map_crossing_to_edge_1.size();n++)
	if(map_crossing_to_edge_1[n].second)
	  graph_regions[map_crossing_to_edge_1[n].first].length=2*crossing_type[n];
      for(int n=0;n<map_crossing_to_edge_2.size();n++)
	if(map_crossing_to_edge_2[n].second)
	  graph_regions[map_crossing_to_edge_2[n].first].length=2-2*crossing_type[n];

      if(flag_debug)
	{
	  ///output graph
	  cerr<<" Distance Graph: "<<endl;
	  int n=0;
	  for (graph_traits<graph_t>::vertex_iterator it = vertices(graph_regions).first; it!=vertices(graph_regions).second;it++)
	    {
	      cerr<<"  vertex "<<n<<": graph_regions["<<(*it)<<"].region="<<graph_regions[*it].region<<endl;
	      n++;
	    }
	  n=0;
	  for (graph_traits<graph_t>::edge_iterator it = edges(graph_regions).first; it!=edges(graph_regions).second;it++)
	    {      
	      cerr<<"  edge "<<n<<": "<<source((*it),graph_regions)<<"-"<<target((*it),graph_regions)<<" (r"<<graph_regions[source((*it),graph_regions)].region<<"-r"<<graph_regions[target((*it),graph_regions)].region<<")"<<" i.e. graph_regions["<<(*it)<<"].length="<<graph_regions[*it].length<<endl;
	      n++;
	    }
	}

      //shortest path
      int shortest_path_length=-1;
      if(flag_planar&&!flag_cyclic)
	{
	  vector<int> distances(num_vertices(graph_regions));
	  dijkstra_shortest_paths(graph_regions,map_region_to_vertex[1], 
				  weight_map(get(&EdgeProperties::length, graph_regions))
				  .distance_map(make_iterator_property_map(distances.begin(),get(vertex_index, graph_regions))));
	  shortest_path_length=distances[map_region_to_vertex[region_endpoint2]];
	}
      
      //filter graph (keep only edges of length 0):
      graph_t_zero_length graph_regions_filtered(graph_regions, edge_predicate_zero_length(graph_regions)); 
      //nb connected components
      vector<int> vertex_component(num_vertices(graph_regions_filtered));
      int ncomponents = connected_components(graph_regions_filtered, &vertex_component[0]);

      //////eval polynomial
      int nrings=ncomponents-1;
      int q=0;//nb rings containing the segment => =0 if not planar (on the sphere)
      if(shortest_path_length>=0)
	q=shortest_path_length;//nb rings containing the segment
      int p=nrings-q;//nb ring disjoints from the segment;
      if(flag_cyclic)
	p=p-1;//
      int sigma=0;//nb0-nb1
      for(int i=0;i<crossing_type.size();i++)
	{
	  if(!flag_cyclic&&i==0)continue;// (ignore endpoints)
	  if(!flag_cyclic&&i==crossing_type.size()-1)continue;// (ignore endpoints)
	  if(crossing_type[i]==0)
	    sigma+=1;
	  else
	    sigma-=1;
	}
      Polynomial tmp(var_names);//1
      tmp.add(1);//1	    
      //(-A^2-A^-2)^p
      for(int i=0;i<p;i++)//p always positive
	tmp.multiply(polynomial_delta,true);
      //multiply by v^q
      if(q>0)
	{
	  Polynomial polynomial_vq(var_names);//v^q
	  polynomial_vq.add(1,"v",q);
	  tmp.multiply(polynomial_vq,true);
	}
      //multiply by A^sigma
      if(sigma>0)
	{
	  for(int i=0;i<sigma;i++)
	    tmp.multiply(polynomial_A,true);
	}
      else//sigma<0
	{
	  for(int i=0;i<-sigma;i++)
	    tmp.multiply(polynomial_A_inv,true);
	}
      polynomial_jones.add(tmp,true);
      if(flag_debug)
	{
	  cerr<<" Distance graph: shortest_path_length="<<shortest_path_length<<endl;
	  cerr<<" Distance graph (only length 0 edges): nb components="<<ncomponents<<endl;
	  cerr<<" nrings="<<nrings<<endl;
	  cerr<<" q="<<q<<endl;
	  cerr<<" p="<<p<<endl;
	  cerr<<" sigma="<<sigma<<endl;
	  cerr<<" contribution to polynomial: "<<tmp<<endl;
	}      
    }
  while(combination_next(crossing_type));

  if(flag_output_status)
    cerr<<endl;

  //evaluate writhe
  int writhe=normalization_writhe;
  //multiply polynomial_jones by  (-A^3)^-writhe =(-A^-sign(writhe)*3)^|writhe|
  if(writhe>0)
    {
      Polynomial tmp(var_names);
      tmp.add(-1,"A",-3);//-A^-3
      for(int i=0;i<writhe;i++)
	polynomial_jones.multiply(tmp,true);
    }
  else//writhe<0
    {
      Polynomial tmp(var_names);      
      tmp.add(-1,"A",3);//-A^3
      for(int i=0;i<-writhe;i++)
	polynomial_jones.multiply(tmp,true);
    }
  

  if(flag_debug)
    {
      cerr<<"polynomial_jones="<<polynomial_jones<<endl;
      cerr<<"writhe="<<writhe<<endl;
      cerr<<"PD_code"<<endl;
      diagram.save_to_file_list(cerr);
    }
  return polynomial_jones;
}


//---------------------------------------------------------------------------

Polynomial PolynomialInvariant::get_polynomial_recursive(string method,bool flag_silent)
{
  return evaluate_recursive(method,flag_silent,PolynomialDeadline(timeout));
}

Polynomial PolynomialInvariant::recover_frontier(FrontierRecovery recovery,const PolynomialDeadline& limit)
{
  std::set<int> marked;
  if(flag_planar && !flag_cyclic)
    marked=frontier_marked_arcs(crossings,1,region_endpoint2);
  const bool arrow=flag_arrow_polynomial && !flag_cyclic;
  const auto terms=recovery(crossings,flag_cyclic,arrow,marked,
                            frontier_max_states,frontier_max_coefficients,limit);
  auto result=assemble_decorated_frontier(terms,var_names,flag_cyclic,flag_planar,arrow,normalization_writhe);
  if(limit.expired()) throw runtime_error("PolynomialInvariant: Timeout.");
  return result;
}

Polynomial PolynomialInvariant::evaluate_recursive(string method,bool flag_silent,
    const PolynomialDeadline& limit,FrontierRecovery recovery)
{
  deadline=limit;
  t0=time(NULL);
  frontier_statistics=FrontierStatistics();
  recursive_statistics=RecursiveStatistics();
  exact_recursive=method=="recursive-simplify";
  if(exact_recursive) method="default";
  if(method=="auto"||method=="frontier")
    {
      const bool classical_frontier=flag_cyclic||(!flag_planar&&!flag_arrow_polynomial);
      try
        {
          if(classical_frontier)
            return Polynomial::from_integer_laurent(frontier_jones(crossings,flag_cyclic,normalization_writhe,
              frontier_max_states,frontier_max_coefficients,deadline,frontier_statistics));
          return decorated_planar_polynomial(crossings,var_names,flag_cyclic,flag_planar,
            flag_arrow_polynomial,region_endpoint2,normalization_writhe,frontier_max_states,
            frontier_max_coefficients,deadline,frontier_statistics);
        }
      catch(const FrontierLimit&)
        {
          if(recovery)
            {
              try { return recover_frontier(recovery,limit); }
              catch(const FrontierLimit&) { if(method=="frontier") throw; }
            }
          else if(method=="frontier") throw;
        }
      method="default"; // Auto falls back to recursive arithmetic if a frontier budget is exceeded.
    }
  if(deadline.expired()) throw runtime_error("PolynomialInvariant: Timeout.");
  use_region_cache=method!="legacy";
  verify_region_cache=method=="verify";
  if(method=="legacy"||method=="verify") method="default";
  region_components.reset(num_vertices(graph_regions));
  for(size_t c=0;c<crossings.size();++c)
    {
      if(map_crossing_to_edge_1[c].second) graph_regions[map_crossing_to_edge_1[c].first].length=2;
      if(map_crossing_to_edge_2[c].second) graph_regions[map_crossing_to_edge_2[c].first].length=2;
    }
  if(input_crossing_count==0)
    {
      Polynomial polynomial_jones=recursive_zero();
      polynomial_jones.add(1);
      return polynomial_jones;
    }

  
  //NOTE: region 1 corresponds to exterior, and is only used if flag_planar=true. Otherwise, region numbering starts at 2.
  //NOTE: crossings will be split in two ways (crossing_type): 0 or 1 (or 2=not original crossing)
  //
  //    |         |    
  //  -----  by --/ /--   (case crossing_type=0)
  //    |           |
  //    
  //
  //    |           |  
  //  -----  by --\ \--   (case crossing_type=1)
  //    |         |
  //we define a bit vector to store crossing types:
  // crossing_type[n]=0,1 if crossings[n] is set to type 0 or 1.
  // Note: it is also defined for n corresponding to endpoints, but ignored.

  //For loop arrow polynomial, variable conventions
  //
  //     /\/ => m 
  //
  //     \/\ => w
  //
  //   /-----\
  //   | /\/ | => p
  //   \-----/
  //
  //   /-----\
  //   | \/\ | => q
  //   \-----/
  //
    
  Polynomial polynomial_jones=recursive_zero();


  set<int> remaining_crossings;
  for(int n=0;n<crossings.size();n++)
    {
      if(crossings[n].arc0>=0&&crossings[n].arc1>=0&&crossings[n].arc2>=0&&crossings[n].arc3>=0)//not endpoint, not removed
	remaining_crossings.insert(n);
    }
  vector<int> crossing_type(crossings.size(),2);//2 => original crossing
  recursion_level=0;
  count_max=0;
  count_real=0;
  t1=t0;
  polynomial_jones=jones_recursive(method,crossing_type,remaining_crossings);
  if(t1!=t0)
    cerr<<endl;
  if(flag_debug&&!flag_silent)
    {
      if(flag_cyclic)
	cerr<<"fraction of evaluations done: "<<count_real*100.0/pow(2.0,(double)crossing_type.size()) <<"%"<<endl;
      else
	cerr<<"fraction of evaluations done: "<<count_real*100.0/pow(2.0,(double)crossing_type.size()-2) <<"%"<<endl;
    }

  //evaluate writhe
  int writhe=normalization_writhe;
  //multiply polynomial_jones by  (-A^3)^-writhe 
  Polynomial tmp=recursive_zero();
  if(writhe%2==0)
    tmp.add(1,"A",-3*writhe);//(-A^-3)^-writhe
  else
    tmp.add(-1,"A",-3*writhe);//(-A^-3)^-writhe
  polynomial_jones.multiply(tmp,true);
  
  if(flag_debug)
    {
      cerr<<"writhe="<<writhe<<endl;
      cerr<<"PD_code"<<endl;
      diagram.save_to_file_list(cerr);

    }
  return  polynomial_jones;
}






//////////////////////////////////////////////////////////////////////
//Private
//////////////////////////////////////////////////////////////////////

//---------------------------------------------------------------------------

void PolynomialInvariant::join_smoothed_crossing(int n,int type)
{
  if(!use_region_cache) return;
  const pair<edge_descriptor,bool>& edge=type==0 ? map_crossing_to_edge_1[n] : map_crossing_to_edge_2[n];
  if(edge.second)
    region_components.join(source(edge.first,graph_regions),target(edge.first,graph_regions));
}

int PolynomialInvariant::get_region_components(vector<int>& labels)
{
  int count=0;
  if(use_region_cache) count=region_components.labels(labels);
  if(!use_region_cache||verify_region_cache)
    {
      graph_t_zero_length filtered(graph_regions,edge_predicate_zero_length(graph_regions));
      vector<int> reference(num_vertices(graph_regions));
      int reference_count=reference.empty() ? 0 : connected_components(filtered,&reference[0]);
      if(verify_region_cache&&(count!=reference_count||labels!=reference))
        throw logic_error("Region component cache disagrees with graph");
      if(!use_region_cache) { labels.swap(reference); count=reference_count; }
    }
  return count;
}

Polynomial PolynomialInvariant::jones_recursive(string method,vector<int> & crossing_type,set<int> &remaining_crossings,int last_smoothed_crossing)
{
  UnionFindScope restore_components(region_components);
  ++recursive_statistics.nodes;
  if(deadline.expired())
    throw runtime_error("PolynomialInvariant: Timeout.");
  if(!flag_debug&&time(NULL)-t1>=2)
    {
      time_t t_tot=time(NULL)-t0;
      
      if(flag_cyclic)
	cerr<<"\r"<<"Polynomial "<<int(0.5+100*count_max*100.0/pow(2.0,(double)crossing_type.size()))/100.0<<" %"<<" elapsed time: "<<t_tot<<" s          "; //, remaining time: "<<lround(t_tot*pow(2.0,(double)crossing_type.size())/(double)count_max-t_tot)<<" s          "; 
      else
	cerr<<"\r"<<"Polynomial "<<int(0.5+100*count_max*100/pow(2.0,(double)(crossing_type.size()-2)))/100.0<<" %"<<" elapsed time: "<<t_tot<<" s          "; //, remaining time: "<<lround(t_tot*pow(2.0,(double)(crossing_type.size()-2))/(double)count_max-t_tot)<<" s          ";
      t1=time(NULL);
    }
  string debug_spacer;
  if(flag_debug)
    {
      recursion_level++;
      
      for(int i=1;i<recursion_level;i++)
	debug_spacer+="| ";
      cerr<<debug_spacer<<"start remaining_crossings.size()="<<remaining_crossings.size()<<" last_crossing="<<last_smoothed_crossing<<" recursion level="<<recursion_level<<endl;
    }
  if(flag_debug)
    {
      cerr<<debug_spacer<<"| current crossing_type ";
      for(int i=0;i<crossing_type.size();i++)
	cerr<<crossing_type[i];
      cerr<<endl;
    }

  vector<int> smoothed_crossings;//store crossings smoothed in this function call
  Polynomial polynomial_result=recursive_zero();
  Polynomial polynomial_tmp=recursive_zero();
  int total_typeI_removal=0;//=(nb positive type I removal)-(nb negative type I removal) => to evaluate correction (-A^3)^total_typeI_removal to the jones polynomial
  vector<int> total_multiplicity;//total_multiplicity[r]=sum of multiplicity in region r. If regions r1 and r2 are merged, it will contain the same informatoin for both regions. Only used if method="region_order"
  vector<int> total_sign;//total_sign[r]=sum of sign in region r. only used if method="region_order"
  if(remaining_crossings.size()>0)//not finished => try simplifications
    {
      //////////////////////////try to simplify diagram with type I and II reidemeister moves/////////////////
      //keep only zero length edges
      graph_t_zero_length graph_regions_filtered(graph_regions, edge_predicate_zero_length(graph_regions)); 
      //nb connected components (each connected component correspond to a group of regions that are merged)
      vector<int> vertex_component(num_vertices(graph_regions_filtered));
      int ncomponents = get_region_components(vertex_component);
      vector<int> component_multiplicity(ncomponents,0);//component_multiplicity[n]=total multiplicity of component n (i.e. vertices such that vertex_components[v]=n)
      vector<int> component_sign(ncomponents,0);
      vector<int> component_exterior(ncomponents,false);//component_exterior[n]==true if component n contains exterior regions (i.e. region 1) OR endpoints regions (region_endpoint1/2)
      vector<bool> component_removed(ncomponents,false);//component_removed[n]==true if the component has been removed (merged with another component)
      for (graph_traits<graph_t>::vertex_iterator it=vertices(graph_regions).first; it!=vertices(graph_regions).second;it++)
	{
	  if(protected_region(graph_regions[*it].region))
	    component_exterior[vertex_component[*it]]=true;
	  for(graph_traits<graph_t>::out_edge_iterator e = out_edges(*it,graph_regions).first;e!=out_edges(*it,graph_regions).second;e++)
	    {
	      if(graph_regions[*e].length==2&&graph_regions[*e].crossing>=0&&crossing_type[graph_regions[*e].crossing]==2)//only edges of length 2 are considered that not yet smoothed
		{
		  component_sign[vertex_component[*it]]+=graph_regions[*e].sign;
		  component_multiplicity[vertex_component[*it]]+=graph_regions[*e].multiplicity;
		}
	    }
	}
      if(flag_debug)
	{
	  for(int i=0;i<ncomponents;i++)
	    {
	      if(component_removed[i])
		continue;
	      cerr<<debug_spacer<<"| component["<<i<<"] ext="<<component_exterior[i]<<" sign="<<component_sign[i]<<" mult="<<component_multiplicity[i]<<" (regions:";
	      for (graph_traits<graph_t>::vertex_iterator it=vertices(graph_regions).first; it!=vertices(graph_regions).second;it++)
		{
		  if(vertex_component[*it]==i)
		    cerr<<" "<<graph_regions[*it].region;
		}
	      cerr<<")"<<endl;
	      
	    }
	}
      const auto adjust_crossing=[&](int n,int amount) {
        const pair<edge_descriptor,bool> edges[2]={map_crossing_to_edge_1[n],map_crossing_to_edge_2[n]};
        for(int side=0;side<2;++side) if(edges[side].second)
          {
            edge_descriptor edge=edges[side].first;
            int a=vertex_component[source(edge,graph_regions)],b=vertex_component[target(edge,graph_regions)];
            component_sign[a]+=amount*graph_regions[edge].sign;
            component_sign[b]+=amount*graph_regions[edge].sign;
            component_multiplicity[a]+=amount*graph_regions[edge].multiplicity;
            component_multiplicity[b]+=amount*graph_regions[edge].multiplicity;
          }
      };
      const auto merge_statistics=[&](int a,int b) {
        if(a==b) return;
        component_sign[a]+=component_sign[b]; component_sign[b]=0;
        component_multiplicity[a]+=component_multiplicity[b]; component_multiplicity[b]=0;
        component_exterior[a]=component_exterior[a]||component_exterior[b]; component_exterior[b]=false;
      };
      //search for possible simplifications
      int nb_simplifications=1;
      do//loop while nb_simplications>0
	{
	  nb_simplifications=0;
	  for(int i=0;i<ncomponents;i++)
	    {
	      if(component_removed[i])
		continue;

	      //type II
	      bool flag_remove_typeII=false;
	      bool flag_remove_typeI=false;
	      if(component_exterior[i]==false&&component_sign[i]==0&&component_multiplicity[i]==2)
		{
		  flag_remove_typeII=true;
		  if(flag_debug)
		    {
		      cerr<<debug_spacer<<"| test component "<<i<<" (type II): regions";
		      for (graph_traits<graph_t>::vertex_iterator it=vertices(graph_regions).first; it!=vertices(graph_regions).second;it++)
			{
			  if(vertex_component[*it]==i)
			    cerr<<" "<<graph_regions[*it].region;
			}
		      cerr<<" ************"<<endl;
		    }
		}
	      //type I
	      if(component_exterior[i]==false&&component_multiplicity[i]==1)
		{
		  flag_remove_typeI=true;
		  if(flag_debug)
		    {
		      cerr<<debug_spacer<<"| test component "<<i<<" (type I): regions";
		      for (graph_traits<graph_t>::vertex_iterator it=vertices(graph_regions).first; it!=vertices(graph_regions).second;it++)
			{
			  if(vertex_component[*it]==i)
			    cerr<<" "<<graph_regions[*it].region;
			}
		      cerr<<" ************"<<endl;
		    }
		}
	  
	      if(flag_remove_typeII||flag_remove_typeI)
		{
		  int n=-10;
		  //find edges correspondoing to crossings to be smoothed. For type II, check that both edges are not on the same crossing.
		  //Check that the region has a unique boundary (i.e. no holes in the region), i.e. build a graph (graph_boundary) with vertex=arcs and edge=two arcs are connected at a crossings => nb boundary=nb component of this graph (note: we reuse graph_t, but store arc index in the "region" node property
		  graph_t graph_boundary;
                  RollbackUnionFind boundary_components;
                  const bool build_reference_boundary=!use_region_cache||verify_region_cache;
                  const auto boundary_vertex=[&]() -> vertex_descriptor {
                    int v=boundary_components.add_vertex();
                    if(build_reference_boundary) add_vertex(graph_boundary);
                    return v;
                  };
                  const auto boundary_edge=[&](vertex_descriptor a,vertex_descriptor b) {
                    boundary_components.join(a,b);
                    if(build_reference_boundary) add_edge(a,b,graph_boundary);
                  };
		  vector<vertex_descriptor> map_arc_to_vertex(boundary_arc_capacity,graph_traits<graph_t>::null_vertex());
		  vector<edge_descriptor> edges;//contain edges (from graph_regions) corresponding to crossings to be smoothed
		  for (graph_traits<graph_t>::vertex_iterator it=vertices(graph_regions).first; it!=vertices(graph_regions).second;it++)
		    {
		      if(vertex_component[*it]==i)
			{
			  for(graph_traits<graph_t>::out_edge_iterator e = out_edges(*it,graph_regions).first;e!=out_edges(*it,graph_regions).second;e++)
			    {
			      //if more that one edge, check that both edges are not on the same crossing:
			      if(graph_regions[*e].length==2&&graph_regions[*e].crossing>=0&&crossing_type[graph_regions[*e].crossing]==2)//only edges of length 2 are considered that not yet smoothed
				{
				  edges.push_back(*e);
				  if(n==graph_regions[*e].crossing)
				    {
				      flag_remove_typeII=false;
				      break;
				    }
				  n=graph_regions[*e].crossing;
				}
			      //check that the region has a unique boundary (i.e. no holes in the region) => build graph of arcs connections
			      if((graph_regions[*e].length==2||graph_regions[*e].length==0)&&graph_regions[*e].crossing>=0)//only edges of length 2 or 0 (i.e. corresponding to opposite sides of the crossing)
				{
				  int c=graph_regions[*e].crossing;
				  int a;
				  if(crossings[c].arc0<0||crossings[c].arc1<0||crossings[c].arc2<0||crossings[c].arc3<0)//endpoint or empty
				    continue;
				  //add vertices & edges
				  for(int k=0;k<4;k++)
				    {
				      if(graph_regions[*it].region==crossings[c].get_region(k,(k+1)%4))
					{
					  if(crossing_type[c]==2)
					    {
					      a=crossings[c].get_arc(k);
					      if(map_arc_to_vertex[a]==graph_traits<graph_t>::null_vertex())
						map_arc_to_vertex[a]=boundary_vertex();
					      a=crossings[c].get_arc((k+1)%4);
					      if(map_arc_to_vertex[a]==graph_traits<graph_t>::null_vertex())
						map_arc_to_vertex[a]=boundary_vertex();
					      boundary_edge(map_arc_to_vertex[crossings[c].get_arc(k)],map_arc_to_vertex[crossings[c].get_arc((k+1)%4)]);
					    }
					  else if((k%2==1&&crossing_type[c]==0)||(k%2==0&&crossing_type[c]==1))
					    {					  
					      a=crossings[c].get_arc(k);
					      if(map_arc_to_vertex[a]==graph_traits<graph_t>::null_vertex())
						map_arc_to_vertex[a]=boundary_vertex();
					      a=crossings[c].get_arc((k+3)%4);
					      if(map_arc_to_vertex[a]==graph_traits<graph_t>::null_vertex())
						map_arc_to_vertex[a]=boundary_vertex();
					      boundary_edge(map_arc_to_vertex[crossings[c].get_arc(k)],map_arc_to_vertex[crossings[c].get_arc((k+3)%4)]);
					      a=crossings[c].get_arc((k+1)%4);
					      if(map_arc_to_vertex[a]==graph_traits<graph_t>::null_vertex())
						map_arc_to_vertex[a]=boundary_vertex();
					      a=crossings[c].get_arc((k+2)%4);
					      if(map_arc_to_vertex[a]==graph_traits<graph_t>::null_vertex())
						map_arc_to_vertex[a]=boundary_vertex();
					      boundary_edge(map_arc_to_vertex[crossings[c].get_arc((k+1)%4)],map_arc_to_vertex[crossings[c].get_arc((k+2)%4)]);
					    }
					  else if((k%2==0&&crossing_type[c]==0)||(k%2==1&&crossing_type[c]==1))
					    {
					      a=crossings[c].get_arc(k);
					      if(map_arc_to_vertex[a]==graph_traits<graph_t>::null_vertex())
						map_arc_to_vertex[a]=boundary_vertex();
					      a=crossings[c].get_arc((k+1)%4);
					      if(map_arc_to_vertex[a]==graph_traits<graph_t>::null_vertex())
						map_arc_to_vertex[a]=boundary_vertex();
					      boundary_edge(map_arc_to_vertex[crossings[c].get_arc(k)],map_arc_to_vertex[crossings[c].get_arc((k+1)%4)]);
					    }
					}
				    }
				}

			    }
			}
		    }
		  if(flag_remove_typeII||flag_remove_typeI)
		    {
		      //check that the boundary of the (union of) region has only one component
		      vector<int> vertex_component_tmp;
                      int ncomponents=boundary_components.labels(vertex_component_tmp);
                      if(build_reference_boundary)
                        {
                          vector<int> reference(num_vertices(graph_boundary));
                          int reference_count=reference.empty() ? 0 : connected_components(graph_boundary,&reference[0]);
                          if(verify_region_cache&&(reference_count!=ncomponents||reference!=vertex_component_tmp))
                            throw logic_error("Boundary component cache disagrees with graph");
                          if(!use_region_cache) ncomponents=reference_count;
                        }
		      if(ncomponents!=1)
			{
			  flag_remove_typeII=false;
			  flag_remove_typeI=false;
			}		      
		      if(flag_remove_typeII&&edges.size()!=2)
			{
			  cerr<<"OUPS edges.size()!=2 ("<<edges.size()<<")"<<endl;
			  exit(1);
			}			    
		      if(flag_remove_typeI&&edges.size()!=1)
			{
			  cerr<<"OUPS edges.size()!=1 ("<<edges.size()<<")"<<endl;
			  exit(1);
			}			    
		    }
		  //simplify type I/II: update crossing_type, graph_regions edge length
		  if(flag_remove_typeII||flag_remove_typeI)
		    {
		      if(flag_debug)
			{
			  if(flag_remove_typeII)
			    cerr<<debug_spacer<<"| remove component "<<i<<" (type II): regions";
			  if(flag_remove_typeI)
			    cerr<<debug_spacer<<"| remove component "<<i<<" (type I): regions";		      
			  for (graph_traits<graph_t>::vertex_iterator it=vertices(graph_regions).first; it!=vertices(graph_regions).second;it++)
			    {
			      if(vertex_component[*it]==i)
				cerr<<" "<<graph_regions[*it].region;
			    }
			  cerr<<" ***********************"<<endl;
			}
                  if(flag_remove_typeI)
                    { ++recursive_statistics.type_I; if(last_smoothed_crossing>=0) ++recursive_statistics.interior_type_I; }
                  else
                    { ++recursive_statistics.type_II; if(last_smoothed_crossing>=0) ++recursive_statistics.interior_type_II; }
		      //find corresponding edges & crossing and set crossing_type, graph_regions edge length
		      for(int j=0;j<edges.size();j++)
			{
			  int n=graph_regions[edges[j]].crossing;
                          if(use_region_cache) adjust_crossing(n,-1);
			  //add to smoothed crossings
			  smoothed_crossings.push_back(n);
			  //update crossing_type
			  if(graph_regions[edges[j]].sign==+1)			
			    crossing_type[n]=1;
			  if(graph_regions[edges[j]].sign==-1)
			    crossing_type[n]=0;
			  total_typeI_removal+=graph_regions[edges[j]].sign;//we also sum for type, but it does not contribute since total sign in type=0
			  //assign length to edge n in graph_region
			  if(map_crossing_to_edge_1[n].second)
			    graph_regions[map_crossing_to_edge_1[n].first].length=2*crossing_type[n];
			  if(map_crossing_to_edge_2[n].second)
			    graph_regions[map_crossing_to_edge_2[n].first].length=2-2*crossing_type[n];  
			  join_smoothed_crossing(n,crossing_type[n]);
			  //erase n from remaining_crossings
			  remaining_crossings.erase(n);
			  count_max+=pow(2.0,(double)remaining_crossings.size());
			}
		    }
		  if(flag_remove_typeII)
		    {
		      //merge components n2,n3 to n1
		      int n1=vertex_component[source(edges[0],graph_regions)];
		      int n2=vertex_component[target(edges[0],graph_regions)];
		      int n3=vertex_component[target(edges[1],graph_regions)];
		      if(n1==n2||n1==n3)
			{
			  cerr<<"OUPS n1==n2||n1==n3"<<endl;
			  exit(1);
			}
                      if(use_region_cache)
                        { merge_statistics(n1,n2); if(n3!=n2) merge_statistics(n1,n3); }
		      //rename component in vertex_component
		      for (graph_traits<graph_t>::vertex_iterator it=vertices(graph_regions).first; it!=vertices(graph_regions).second;it++)
			{
			  if(vertex_component[*it]==n2||vertex_component[*it]==n3)
			    vertex_component[*it]=n1;
			}
		      //set components n2,n3 as removed
		      component_removed[n2]=true;
		      component_removed[n3]=true;
		    }
		  //type I simplification
		  else if(flag_remove_typeI)
		    {
		      //merge components n2 to n1
		      int n1=vertex_component[source(edges[0],graph_regions)];
		      int n2=vertex_component[target(edges[0],graph_regions)];
		      if(n1==n2)
			{
			  cerr<<"OUPS n1==n2"<<endl;
			  exit(1);
			}
                      if(use_region_cache) merge_statistics(n1,n2);
		      //rename component in vertex_component
		      for (graph_traits<graph_t>::vertex_iterator it=vertices(graph_regions).first; it!=vertices(graph_regions).second;it++)
			{
			  if(vertex_component[*it]==n2)
			    vertex_component[*it]=n1;
			}
		      //set components n2 as removed
		      component_removed[n2]=true;
		    }

		  //reevaluate component_multiplicity/sign/exterior
		  if(flag_remove_typeII||flag_remove_typeI)
		    {
		      nb_simplifications++;
		      if(!use_region_cache||verify_region_cache)
                        {
                          vector<int> reference_sign(ncomponents,0),reference_multiplicity(ncomponents,0),reference_exterior(ncomponents,false);
                          for(graph_traits<graph_t>::vertex_iterator v=vertices(graph_regions).first;v!=vertices(graph_regions).second;++v)
                            {
                              int component=vertex_component[*v],region=graph_regions[*v].region;
                              if(protected_region(region)) reference_exterior[component]=true;
                              for(graph_traits<graph_t>::out_edge_iterator edge=out_edges(*v,graph_regions).first;edge!=out_edges(*v,graph_regions).second;++edge)
                                if(graph_regions[*edge].length==2&&graph_regions[*edge].crossing>=0&&crossing_type[graph_regions[*edge].crossing]==2)
                                  {
                                    reference_sign[component]+=graph_regions[*edge].sign;
                                    reference_multiplicity[component]+=graph_regions[*edge].multiplicity;
                                  }
                            }
                          if(verify_region_cache&&(component_sign!=reference_sign||component_multiplicity!=reference_multiplicity||component_exterior!=reference_exterior))
                            throw logic_error("Incremental region statistics disagree with graph");
                          if(!use_region_cache)
                            {
                              component_sign.swap(reference_sign); component_multiplicity.swap(reference_multiplicity);
                              component_exterior.swap(reference_exterior);
                            }
                        }
                      if(flag_debug)
			{
			  cerr<<debug_spacer<<"| current crossing_type ";
			  for(int i=0;i<crossing_type.size();i++)
			    cerr<<crossing_type[i];
			  cerr<<endl;
			  for(int i=0;i<ncomponents;i++)
			    {
			      if(component_removed[i])
				continue;
			      cerr<<debug_spacer<<"| component["<<i<<"] ext="<<component_exterior[i]<<" sign="<<component_sign[i]<<" mult="<<component_multiplicity[i]<<" (regions:";
			      for (graph_traits<graph_t>::vertex_iterator it=vertices(graph_regions).first; it!=vertices(graph_regions).second;it++)
				{
				  if(vertex_component[*it]==i)
				    cerr<<" "<<graph_regions[*it].region;
				}
			      cerr<<")"<<endl;
			  
			    }
			}
		  
		    }
		}
	      //set crossing_type to 0 or 1 for removed crossings...
	      //add to smoothed_crossings
	      //update graph_region.length?
	      //warning: type I => modify polynomial.... *(-A)^+/-3
	      //warning erase from remaining_crossings
	      //=> update
	      //vector<int> vertex_component[v]
	      //int ncomponents
	      //vector<int> component_multiplicity[n]
	      //vector<int> component_sign[n]
	      //vector<int> component_exterior[n]
	  
	    }
	  if(flag_debug)
	    {
	      cerr<<debug_spacer<<"| total_typeI_removal="<<total_typeI_removal<<endl;
	    }
	}while(nb_simplifications>0);
      // Map each region to its component's score in one pass.
      total_multiplicity.assign(map_region_to_vertex.size(),0);
      total_sign.assign(map_region_to_vertex.size(),0);
      for(graph_traits<graph_t>::vertex_iterator it=vertices(graph_regions).first;it!=vertices(graph_regions).second;++it)
        {
          int region=graph_regions[*it].region, component=vertex_component[*it];
          total_multiplicity[region]=component_multiplicity[component];
          total_sign[region]=component_sign[component];
        }
    }
  
  
  if(remaining_crossings.size()==0)//finished
    {
      ++recursive_statistics.leaves;
      count_real+=1;
      count_max+=1;
      if(flag_debug)
	{
	  cerr<<debug_spacer<<"| current crossing_type ";
	  for(int i=0;i<crossing_type.size();i++)
	    cerr<<crossing_type[i];
	  cerr<<" -> finished "<<endl;
	}
      //shortest path
      int shortest_path_length=-1;
      if(flag_annular || (flag_planar&&!flag_cyclic))
	{
	  vector<int> distances(num_vertices(graph_regions));
	  //dijkstra_shortest_paths(graph, Source, predecessor_map(&parents[0]).distance_map(&distances[0]));
	  dijkstra_shortest_paths(graph_regions,map_region_to_vertex[flag_annular ? annular_outside : 1],
				  weight_map(get(&EdgeProperties::length, graph_regions))
				  .distance_map(make_iterator_property_map(distances.begin(),get(vertex_index, graph_regions)))
				  );
	  shortest_path_length=distances[map_region_to_vertex[flag_annular ? annular_inside : region_endpoint2]];
	}
      //filter graph (keep only edges of length 0):
      graph_t_zero_length graph_regions_filtered(graph_regions, edge_predicate_zero_length(graph_regions)); 
      //nb connected components
      vector<int> vertex_component(num_vertices(graph_regions_filtered));
      int ncomponents = get_region_components(vertex_component);

      //////eval polynomial
      int nrings=ncomponents-1;
      int q=0;//nb rings containing the segment => =0 if not planar (on the sphere)
      if(shortest_path_length>=0)
	q=shortest_path_length;//nb rings containing the segment
      int p=nrings-q;//nb ring disjoints from the segment;
      // An annular state with essential circles contributes delta^(nrings-q).
      // Only states without essential circles use the reduced Jones factor.
      if(flag_cyclic && (!flag_annular || q==0))
	p=p-1;//

      int nb_kinks=-1;
      if(flag_arrow_polynomial&&!flag_cyclic)
	{
	  //follow segment
	  int n1=crossing_endpoint1,n2;
	  int pos_in,pos_out=0;
	  int orientation_in=0,orientation_out=0; //+1 or -1, 0 => not yet initialized
	  int kink_direction=0; //+1 => left handed, -1 => right handed, 0 => not yet initialized
	  while(true)
	    {
	      n2=crossings[n1].get_connected_crossing(pos_out);
	      if(n2==crossing_endpoint2)
		{
		  //endpoint2 => oriented from n1 to n2
		  orientation_out=+1;
		  if(kink_direction!=0&&orientation_out!=orientation_in)
		    {
		      if(nb_kinks>=0&&kinks[nb_kinks]==kink_direction)//remove last kink from kinks and ignore current kink
			{
			  nb_kinks--;
			}
		      else//add kink to kinks
			{
			  nb_kinks++;
			  kinks[nb_kinks]=kink_direction;
			}
		    }
		  break;
		}
	      pos_in=-1;
	      for(int i=0;i<4;i++)
		if(crossings[n2].get_connected_crossing(i)==n1&&crossings[n2].get_arc(i)==crossings[n1].get_arc(pos_out)&&(!(n1==n2&&pos_out==i)))
		  {
		    pos_in=i;
		    break;
		  }
	      if(pos_in<0)
		{
		  cerr<<"ERROR following segment "<<method<<endl;
		  exit(1);		  
		}
	      //orientation
	      if(crossings[n2].get_arc(pos_in)<crossings[n2].get_arc((pos_in+2)%4))//oriented from n1 to n2
		{
		  orientation_out=+1;
		}
	      else
		{
		  orientation_out=-1;
		}
	      if(kink_direction!=0&&orientation_out!=orientation_in)
		{
		  if(nb_kinks>=0&&kinks[nb_kinks]==kink_direction)//remove last kink from kinks and ignore current kink
		    {
		      nb_kinks--;
		    }
		  else//add kink to kinks
		    {
		      nb_kinks++;
		      kinks[nb_kinks]=kink_direction;
		    }
		}
	      if(crossing_type[n2]==0)
		{
		  if(pos_in==0){pos_out=1;kink_direction=-1;}
		  else if(pos_in==1){pos_out=0;kink_direction=+1;}
		  else if(pos_in==2){pos_out=3;kink_direction=-1;}
		  else if(pos_in==3){pos_out=2;kink_direction=+1;}
		}
	      else if(crossing_type[n2]==1)
		{
		  if(pos_in==0){pos_out=3;kink_direction=+1;}
		  else if(pos_in==1){pos_out=2;kink_direction=-1;}
		  else if(pos_in==2){pos_out=1;kink_direction=+1;}
		  else if(pos_in==3){pos_out=0;kink_direction=-1;}
		}
	      orientation_in=orientation_out;
	      n1=n2;
	    }
	      
	}
      nb_kinks++;
      if(flag_arrow_polynomial&&!flag_cyclic&&nb_kinks>0)
	{
	  stringstream k_str;
	  k_str<<nb_kinks/2;

	  polynomial_result.add(1);//1	    
	  //(-A^2-A^-2)^p
	  if(p>0)//p=nb rings disjoint from segment
	    {
	      Polynomial polynomial_delta=recursive_zero();//-A^2-A^-2
	      polynomial_delta.add(-1,"A",2);
	      polynomial_delta.add(-1,"A",-2);
	      for(int i=0;i<p;i++)//p always positive
		polynomial_result.multiply(polynomial_delta,true);
	    }
	  //multiply by pk^q or qk^q
	  if(q>0)//q=nb rings enclosing segment.  q>0 only with flag_planar
	    {
	      Polynomial polynomial_tmp=recursive_zero();//var^q
	      if(kinks[0]<0)
		polynomial_tmp.add(1,"p"+k_str.str(),q);//WARNING: variables p1,p2,... not the same as p defined above
	      else
		polynomial_tmp.add(1,"q"+k_str.str(),q);//WARNING: variables p1,p2,... not the same as p defined above
	      polynomial_result.multiply(polynomial_tmp,true);
	    }
	  else//multiply by Lk (if flag_planar=false) or mk or wk (if flag_planar=true)
	    {
	      Polynomial polynomial_tmp=recursive_zero();//Lk
	      if(flag_planar)
		{
		  if(kinks[0]<0)		  
		    polynomial_tmp.add(1,"m"+k_str.str());
		  else		    
		    polynomial_tmp.add(1,"w"+k_str.str());
		}
	      else
		{
		  polynomial_tmp.add(1,"L"+k_str.str());
		}
	      polynomial_result.multiply(polynomial_tmp,true);
	    }
	}
      else
	{
	  polynomial_result.add(1);//1	    
	  //(-A^2-A^-2)^p
	  if(p>0)//p=nb rings disjoint from segment
	    {
	      Polynomial polynomial_delta=recursive_zero();//-A^2-A^-2
	      polynomial_delta.add(-1,"A",2);
	      polynomial_delta.add(-1,"A",-2);
	      for(int i=0;i<p;i++)//p always positive
		polynomial_result.multiply(polynomial_delta,true);
	    }
	  //multiply by v^q
	  if(q>0)//q=nb rings enclosing segment
	    {
	      Polynomial polynomial_vq=recursive_zero();//v^q
	      polynomial_vq.add(1,"v",q);
	      polynomial_result.multiply(polynomial_vq,true);
	    }
	}      
      //multiply by (-A^3)^total_typeI_removal
      Polynomial polynomial_A3=recursive_zero();//(-A^3)^total_typeI_removal
      if(total_typeI_removal%2==0)
	polynomial_A3.add(1,"A",3*total_typeI_removal);
      else
	polynomial_A3.add(-1,"A",3*total_typeI_removal);
      polynomial_result.multiply(polynomial_A3,true);
      if(flag_debug)
	{
	  cerr<<debug_spacer<<"| Distance graph: shortest_path_length="<<shortest_path_length<<endl;
	  cerr<<debug_spacer<<"| Distance graph (only length 0 edges): nb components="<<ncomponents<<endl;
	  cerr<<debug_spacer<<"| nrings="<<nrings<<endl;
	  cerr<<debug_spacer<<"| p="<<p<<endl;
	  cerr<<debug_spacer<<"| q="<<q<<endl;
	  cerr<<debug_spacer<<"| nb_kinks="<<nb_kinks<<" (for (loop) arrow polynomial)"<<endl;
	  cerr<<debug_spacer<<"| contribution to jones polynomial: "<<polynomial_result<<endl;
	}      
      if(flag_debug)
	{
	  cerr<<debug_spacer<<"end  recursion level="<<recursion_level<<endl;
	  recursion_level--;
	}
      //add back smoothed crossings to remaining_crossings
      for(int i=0;i<smoothed_crossings.size();i++)
	{
	  int n=smoothed_crossings[i];
	  remaining_crossings.insert(n);
	  crossing_type[n]=2;//only necessary if passed by reference
	  //assign length 2 to each edge n in graph_region
	  if(map_crossing_to_edge_1[n].second)
	    graph_regions[map_crossing_to_edge_1[n].first].length=2;
	  if(map_crossing_to_edge_2[n].second)
	    graph_regions[map_crossing_to_edge_2[n].first].length=2;
	}      
      return polynomial_result;
    }
  
  if(flag_debug)
    {
      cerr<<debug_spacer<<"| current crossing_type ";
      for(int i=0;i<crossing_type.size();i++)
	cerr<<crossing_type[i];
      cerr<<endl;
    }

  //choose next crossing & remove from remaining_crossings
  int n;
  set<int>::iterator it;
  if(method=="crossing_order")
    {
      //pick next crossing
      it=remaining_crossings.begin();
    }
  else if(method=="arc_order")
    {
      //find next crossing with lowest input arc
      int best_arc=-1,arc;
      for(set<int>::iterator it_tmp=remaining_crossings.begin();it_tmp!=remaining_crossings.end();it_tmp++)
	{
	  for(int i=0;i<4;i++)
	    {
	      arc=crossings[*it_tmp].get_arc(i);
	      if(arc>=0)
		{
		  if(best_arc<0||arc<best_arc)
		    {
		      best_arc=arc;
		      it=it_tmp;
		    }
		}
	    }
	}
    }
  else if(method=="default"||method=="region_order")
    {
      //find next crossing with lowest input arc
      //order by considering opposite regions for each crossings (2 pairs):
      //for pair 1: (min multiplicity between 2 regions), (sum multiplicy), (|sum sign|). Same for pair2
      vector<int> score_best;
      int c,r1,r2;
      it=remaining_crossings.begin();//just in case;
      for(set<int>::iterator it_tmp=remaining_crossings.begin();it_tmp!=remaining_crossings.end();it_tmp++)
	{
	  c=(*it_tmp);
	  if(crossings[c].arc0<0||crossings[c].arc1<0||crossings[c].arc2<0||crossings[c].arc3<0)//endpoint or empty
	    continue;
	  if(map_crossing_to_edge_1[c].second==false)
	    continue;
	  int pair=0;
	  int min_multiplicity1;
	  int sum_multiplicity1;
	  int sum_sign1;
	  r1=crossings[c].get_region((pair)%4,(pair+1)%4);
	  r2=crossings[c].get_region((pair+2)%4,(pair+3)%4);
	  min_multiplicity1=min(total_multiplicity[r1],total_multiplicity[r2]);
	  sum_multiplicity1=total_multiplicity[r1]+total_multiplicity[r2];
	  sum_sign1=fabs(total_sign[r1])+fabs(total_sign[r2]);
	  pair=1;
	  int min_multiplicity2;
	  int sum_multiplicity2;
	  int sum_sign2;
	  r1=crossings[c].get_region((pair)%4,(pair+1)%4);
	  r2=crossings[c].get_region((pair+2)%4,(pair+3)%4);
	  min_multiplicity2=min(total_multiplicity[r1],total_multiplicity[r2]);
	  sum_multiplicity2=total_multiplicity[r1]+total_multiplicity[r2];
	  sum_sign2=fabs(total_sign[r1])+fabs(total_sign[r2]);
	  //find best pair:
	  if(min_multiplicity2<min_multiplicity1||
	     (min_multiplicity2==min_multiplicity1&&sum_multiplicity2<sum_multiplicity1)||
	     (min_multiplicity2==min_multiplicity1&&sum_multiplicity2==sum_multiplicity1&&sum_sign2<sum_sign1))
	    {
	      int tmp=min_multiplicity1;
	      min_multiplicity1=min_multiplicity2;
	      min_multiplicity2=tmp;
	      tmp=sum_multiplicity1;
	      sum_multiplicity1=sum_multiplicity2;
	      sum_multiplicity2=tmp;
	      tmp=sum_sign1;
	      sum_sign1=sum_sign2;
	      sum_sign2=tmp;
	    }
	  if(score_best.size()==0)
	    {
	      score_best.push_back(min_multiplicity1);
	      score_best.push_back(sum_multiplicity1);
	      score_best.push_back(sum_sign1);
	      score_best.push_back(min_multiplicity2);
	      score_best.push_back(sum_multiplicity2);
	      score_best.push_back(sum_sign2);
	    }
	  if(score_best[0]>min_multiplicity1||
	     (score_best[0]==min_multiplicity1&&score_best[1]>sum_multiplicity1)||
	     (score_best[0]==min_multiplicity1&&score_best[1]==sum_multiplicity1&&score_best[2]>sum_sign1)||
	     (score_best[0]==min_multiplicity1&&score_best[1]==sum_multiplicity1&&score_best[2]==sum_sign1&&score_best[3]>min_multiplicity2)||
	     (score_best[0]==min_multiplicity1&&score_best[1]==sum_multiplicity1&&score_best[2]==sum_sign1&&score_best[3]==min_multiplicity2&&score_best[4]>sum_multiplicity2)||
	     (score_best[0]==min_multiplicity1&&score_best[1]==sum_multiplicity1&&score_best[2]==sum_sign1&&score_best[3]==min_multiplicity2&&score_best[4]==sum_multiplicity2&&score_best[5]>sum_sign2))
	    {
	      it=it_tmp;
	      score_best[0]=min_multiplicity1;
	      score_best[1]=sum_multiplicity1;
	      score_best[2]=sum_sign1;
	      score_best[3]=min_multiplicity2;
	      score_best[4]=sum_multiplicity2;
	      score_best[5]=sum_sign2;
	    }
	  if(flag_debug)
	    {
	      cerr<<" region-order: ("<<min_multiplicity1<<","<<sum_multiplicity1<<","<<sum_sign1<<","<<min_multiplicity2<<","<<sum_multiplicity2<<","<<sum_sign2<<")  best:";
	      cerr<<" best: ("<<score_best[0]<<","<<score_best[1]<<","<<score_best[2]<<","<<score_best[3]<<","<<score_best[4]<<","<<score_best[5]<<") (crossing "<<(*it_tmp)<<", best crossing "<<(*it)<<")"<<endl;
	    }
	}
    }
  else
    {
      cerr<<"ERROR PolynomialInvariant::jones_recursive(): unkown method "<<method<<endl;
      exit(1);
    }
  n=(*it);
  remaining_crossings.erase(it);
  smoothed_crossings.push_back(n);

  const size_t branch_checkpoint=region_components.snapshot();
  crossing_type[n]=0;
  join_smoothed_crossing(n,0);
  //assign length to edge n in graph_region
  if(map_crossing_to_edge_1[n].second)
    graph_regions[map_crossing_to_edge_1[n].first].length=2*crossing_type[n];
  if(map_crossing_to_edge_2[n].second)
    graph_regions[map_crossing_to_edge_2[n].first].length=2-2*crossing_type[n];  
  polynomial_result=jones_recursive(method,crossing_type,remaining_crossings,n);
  polynomial_result.shift_exponents("A",1);//A*jones_recursive(crossing_type=0)
  region_components.rollback(branch_checkpoint);
  crossing_type[n]=1;
  join_smoothed_crossing(n,1);
  //assign length to edge n in graph_region
  if(map_crossing_to_edge_1[n].second)
    graph_regions[map_crossing_to_edge_1[n].first].length=2*crossing_type[n];
  if(map_crossing_to_edge_2[n].second)
    graph_regions[map_crossing_to_edge_2[n].first].length=2-2*crossing_type[n];  
  polynomial_tmp=jones_recursive(method,crossing_type,remaining_crossings,n);
  polynomial_tmp.shift_exponents("A",-1);//A^-1*jones_recursive(crossing_type=1)

  polynomial_result.add(polynomial_tmp,true);//A^1*jones_recursive(crossing_type=0)+A^(-1)*jones_recursive(crossing_type=1)
  //multiply by (-A^3)^total_typeI_removal
  Polynomial polynomial_A3=recursive_zero();//(-A^3)^total_typeI_removal
  if(total_typeI_removal%2==0)
    polynomial_A3.add(1,"A",3*total_typeI_removal);
  else
    polynomial_A3.add(-1,"A",3*total_typeI_removal);
  polynomial_result.multiply(polynomial_A3,true);

  //add back smoothed crossings to remaining_crossings
  for(int i=0;i<smoothed_crossings.size();i++)
    {
      int n=smoothed_crossings[i];
      remaining_crossings.insert(n);
      crossing_type[n]=2;//only necessary if passed by reference
      //assign length 2 to each edge n in graph_region
      if(map_crossing_to_edge_1[n].second)
	graph_regions[map_crossing_to_edge_1[n].first].length=2;
      if(map_crossing_to_edge_2[n].second)
	graph_regions[map_crossing_to_edge_2[n].first].length=2;
    }
  if(flag_debug)
    {
      cerr<<debug_spacer<<"end n="<<n<<" recursion level="<<recursion_level<<endl;
      recursion_level--;
    }
  return polynomial_result;

}

//---------------------------------------------------------------------------

void PolynomialInvariant::combination_first(vector<int> & bits)
{
  for(int i=0;i<bits.size();i++)
    bits[i]=0;
}

//---------------------------------------------------------------------------

bool PolynomialInvariant::combination_next(vector<int> & bits)
{
  int i1=0;
  int i2=bits.size()-1;
  if(!flag_cyclic)
    {
      i1=i1+1;
      i2=i2-1;
    }
  for(int i=i2;i>=i1;i--)
    {
      bits[i]=1-bits[i];
      if(bits[i]==1)
	{
	  return true;
	}
      else if(i==i1)
	{
	  return false;
	}
    }
  return true;
}

// Restarting a polynomial for every trial wastes the short time budget.
// Pause only between crossings, where a sweep is an exact resumable state.
Polynomial PassMoveEvaluation::evaluate(PlanarDiagram& diagram,bool arrow,const string& method,
                                        time_t timeout,bool debug,FrontierRecovery recovery)
{
  const PolynomialDeadline limit(timeout);
  if(!pending())
    {
      PolynomialInvariant engine(diagram,diagram.is_planar(),arrow,debug);
      engine.set_timeout(timeout);
      return engine.evaluate_recursive(method,true,limit,recovery);
    }
  // Only bounded open diagrams reach the adaptive candidate queue.
  static_assert(pass_selection_detail::late_pass_crossing_limit<=decorated_frontier_detail::packed_crossing_limit,
                "Adaptive pass candidates must fit the packed frontier");
  using Sweep=decorated_frontier_detail::PackedSweep;
  struct Trial
  {
    size_t index;
    std::unique_ptr<PolynomialInvariant> engine;
    std::unique_ptr<Sweep> sweep;
    std::set<int> marked;
    double priority;
    vector<int> first_retry;
    bool deferred=false;
    size_t prior_states=0,prior_slots=0;
  };
  deque<Trial> trials; // stable addresses while adding speculative candidates
  // Skip identical ordered diagrams to avoid redundant retries. Compare
  // the actual ports and sector labels, including endpoint regions.
  auto same=[](const vector<Crossing>& a,const vector<Crossing>& b) {
    if(a.size()!=b.size()) return false;
    for(size_t i=0;i<a.size();++i)
      for(int p=0;p<4;++p)
        if(a[i].get_arc(p)!=b[i].get_arc(p) ||
           a[i].get_region(p,(p+1)%4)!=b[i].get_region(p,(p+1)%4)) return false;
    return true;
  };
  vector<PlanarDiagram> extra;
  auto candidate=[&](size_t i)->PlanarDiagram& {
    return i<alternatives.size() ? alternatives[i] : extra[i-alternatives.size()];
  };
  const auto add_trial=[&](size_t i) {
      if(limit.expired()) throw runtime_error("PolynomialInvariant: Timeout.");
      Trial t;
      t.index=i;
      t.engine.reset(new PolynomialInvariant(candidate(i),diagram.is_planar(),arrow,debug));
      auto& e=*t.engine;
      if(std::any_of(trials.begin(),trials.end(),[&](const Trial& other) {
           return same(other.engine->crossings,e.crossings);
         })) return;
      // A new sweep starts with one live state and coefficient. Never
      // exceed the joint budget, including already parked layers.
      size_t states=1,slots=1;
      for(const auto& other:trials) if(other.sweep) {
        states+=other.sweep->current_states;
        slots+=other.sweep->current_coefficients;
      }
      if(states>e.frontier_max_states || slots>e.frontier_max_coefficients) return;
      if(e.flag_planar)
        t.marked=frontier_marked_arcs(e.crossings,1,e.region_endpoint2);
      t.sweep.reset(new Sweep(e.crossings,false,limit,true));
      t.priority=t.sweep->work;
      e.frontier_statistics.peak_states=1;
      trials.push_back(std::move(t));
  };
  for(size_t i=0;i<alternatives.size();++i) add_trial(i);

  // The ordering predicts cuts, while the bounded probes measure the
  // decorated states and coefficient storage that those cuts actually need.
  constexpr size_t short_probe=8192, long_probe=65536;
  const auto unlimited=std::numeric_limits<size_t>::max();
  Polynomial result;
  Sweep::Workspace workspace;
  auto advance=[&](Trial& t,size_t stop) {
    if(limit.expired()) throw runtime_error("PolynomialInvariant: Timeout.");
    auto& e=*t.engine;
    auto& s=*t.sweep;
    auto& stats=e.frontier_statistics;
    if(stats.transitions>=stop) return false;
    size_t states=e.frontier_max_states,coefficients=e.frontier_max_coefficients;
    for(const auto& other:trials) if(&other!=&t && other.sweep)
      {
        states-=other.sweep->current_states;
        coefficients-=other.sweep->current_coefficients;
      }
    try
      {
        const bool complete=s.advance(e.crossings,arrow,t.marked,states,coefficients,
                                      limit,stats,stop,&workspace);
        if(debug) cerr<<"Pass candidate "<<t.index<<" work="<<s.work
          <<" remaining="<<s.remaining.size()<<" states="<<s.current_states
          <<" transitions="<<stats.transitions<<endl;
        if(complete)
          {
            result=assemble_decorated_frontier(s.finish(false),e.var_names,false,
                                               e.flag_planar,arrow,e.normalization_writhe);
            if(limit.expired()) throw runtime_error("PolynomialInvariant: Timeout.");
            diagram=candidate(t.index);
            return true;
          }
        t.priority=s.estimate(e.crossings,stats.transitions);
      }
    catch(const FrontierLimit&)
      {
        if(debug) cerr<<"Pass candidate "<<t.index<<" exhausted its frontier budget"<<endl;
        // A failed layer may still own partial sums. Release them before
        // allowing the next candidate to use the joint storage budget.
        workspace.next.reset(0);
        t.sweep.reset();
      }
    return false;
  };

  // Keep all parked sweeps available, including deferred alternatives.
  vector<Trial*> queue;
  for(auto& t:trials) queue.push_back(&t);
  auto rank=[&]() {
    queue.erase(std::remove_if(queue.begin(),queue.end(),
                               [](Trial* t){return !t->sweep;}),queue.end());
    std::stable_sort(queue.begin(),queue.end(),[](Trial* a,Trial* b) {
      if(a->deferred!=b->deferred) return !a->deferred;
      return a->priority<b->priority;
    });
  };
  rank();
  for(auto* t:queue)
    {
      if(advance(*t,short_probe)) return result;
      // Finish inexpensive diagrams before starting another sweep.
      if(t==queue.front() && t->sweep && t->sweep->current_states<=512 &&
         2*t->sweep->remaining.size()<=size_t(t->sweep->steps) &&
         advance(*t,long_probe)) return result;
    }

  rank();
  // With a single candidate there is no competing checkpoint. Let it
  // finish an extended probe before exploring other protected diagrams.
  // An existing portfolio gets its regular orders and separator retries
  // first, so speculation cannot displace a successful primary sweep.
  bool expanded=false;
  const auto expand=[&]() {
      expanded=true;
      const size_t first=alternatives.size(),prior=trials.size();
      seeds.expand(extra,limit);
      for(size_t i=first;i<first+extra.size();++i) {
        if(candidate(i).get_nb_crossings(true)<16) {
          PolynomialInvariant small(candidate(i),diagram.is_planar(),arrow,debug);
          result=small.evaluate_recursive(method,true,limit,recovery);
          diagram=candidate(i);
          return true;
        }
        add_trial(i);
      }
      for(size_t i=prior;i<trials.size();++i) {
        auto& t=trials[i];
        if(advance(t,short_probe)) return true;
        if(t.sweep) queue.push_back(&t);
      }
      rank();
      return false;
  };
  if(seeds.ready && trials.size()==1 && (queue.empty() ||
     (decorated_frontier_detail::SeparatorOrder::eligible(queue.front()->sweep->steps) &&
      (queue.front()->sweep->current_states>512 ||
       2*queue.front()->sweep->remaining.size()>size_t(queue.front()->sweep->steps)))))
    {
      if(!queue.empty() && advance(*queue.front(),3*long_probe)) return result;
      if(expand()) return result;
    }
  if(!queue.empty())
    {
      auto* leader=queue.front();
      const double best=leader->priority;
      const bool clear=queue.size()==1 || queue[1]->priority>2*best;
      // Compare two successive checkpoints before spending the full
      // long probe. Keep all alternatives resumable under the same clock.
      bool compare=queue.size()>1;
      Trial* light=nullptr;
      for(auto* t:queue)
        {
          if(t!=leader && leader->sweep &&
             (t->priority>5*best || limit.used_fraction()>0.25))
            { t->deferred=true; continue; }
          if(!compare) continue;
          if(!t->sweep->tail_work() || 2*t->sweep->remaining.size()<=size_t(t->sweep->steps))
            {
              if(t==leader) compare=false;
              continue;
            }
          t->prior_states=t->sweep->current_states;
          t->prior_slots=t->sweep->current_coefficients;
          if(advance(*t,2*short_probe)) return result;
          // Check the leader first. If it is within the four-crossing
          // forecast of halfway, let it finish its long probe before
          // paying for additional checkpoints on other diagrams.
          if(t==leader && (!t->sweep ||
             2*t->sweep->remaining.size()<=size_t(t->sweep->steps)+8))
            compare=false;
          if(t->sweep && (!light || t->sweep->tail_work()<light->sweep->tail_work()))
            light=t;
        }
      if(light)
        for(auto* t:queue)
          if(t!=light && t->sweep && t->prior_states && !t->deferred &&
             t->sweep->trailing(*light->sweep,t->prior_states,t->prior_slots,
                                light->prior_states,light->prior_slots,t->priority/light->priority))
            t->deferred=true;
      for(auto* t:queue)
        {
          if(!t->sweep || t->deferred) continue;
          if(advance(*t,long_probe)) return result;
          // An established lead and a short remaining tail justify a bounded
          // extension before paying for the other candidates' long probes.
          if(t==leader && clear && t->sweep && limit.used_fraction()<0.20 &&
             3*t->sweep->remaining.size()<=size_t(t->sweep->steps) &&
             t->sweep->current_states<4096 && advance(*t,3*long_probe)) return result;
        }
      rank();
      // Accept a forecast-sized tie only if the earlier leader also has
      // a comparable or smaller live layer. Otherwise keep the narrow tie.
      if(leader->sweep && !leader->deferred)
        {
          const auto* rival=queue.front();
          const double margin=leader->sweep->current_states<=
            (1+Sweep::trend_limit())*rival->sweep->current_states ? Sweep::trend_limit() : 0.05;
          if(leader->priority<=(1+margin)*rival->priority)
            {
              auto pos=std::find(queue.begin(),queue.end(),leader);
              std::rotate(queue.begin(),pos,pos+1);
            }
        }
    }

  // Check for a surge after committing to a candidate. Give a competing
  // checkpoint one chance to finish before a runaway layer uses the budget.
  // Do not discard any progress or reset the deadline when switching.
  if(queue.size()>1 && !queue[1]->deferred)
    {
      auto& lead=*queue[0];
      const auto& rival=*queue[1];
      const auto& engine=*lead.engine;
      // Fixed intervals keep a late surge visible even after a long sweep.
      constexpr size_t interval=2*long_probe;
      for(size_t stop=interval;stop<=unlimited-interval;stop+=interval)
        {
          const auto states=lead.sweep->current_states,slots=lead.sweep->current_coefficients;
          if(advance(lead,stop)) return result;
          if(!lead.sweep || limit.used_fraction()>=0.50) break;
          const auto& s=*lead.sweep;
          const bool tail=3*s.remaining.size()<=size_t(s.steps);
          if(tail && !rival.sweep->cheaper_tail_than(s,rival.priority,lead.priority))
            continue;
          // Demand stronger evidence for displacing an established sweep.
          // A rising layer near a predicted contraction can be short-lived.
          const bool first=stop==interval && !tail;
          const size_t divisor=(first || tail) ? 6 : 3;
          const bool pressure=s.current_states>engine.frontier_max_states/divisor ||
                              s.current_coefficients>engine.frontier_max_coefficients/divisor;
          if(pressure && s.current_states>3*states && s.current_coefficients>3*slots &&
             (first || s.upcoming_width_change(engine.crossings)>=0))
            {
              if(debug) cerr<<"Pausing growing pass candidate "<<lead.index<<endl;
              std::swap(queue[0],queue[1]);
              break;
            }
        }
    }
  for(auto* t:queue)
    if(t->sweep && advance(*t,unlimited)) return result;
  // At this point every candidate exceeded a storage limit. Give the
  // same diagrams a different series of edge cuts before falling back
  // to recursion. No parked states survive and the clock is unchanged.
  // Widen only after every narrower retry has failed. A larger beam
  // can return the same permutation, which would repeat the same work.
  for(int breadth:{32,128})
    {
      queue.clear();
      for(auto& t:trials)
        {
          const auto& cr=t.engine->crossings;
          if(!decorated_frontier_detail::SeparatorOrder::eligible(t.engine->input_crossing_count))
            continue;
          t.sweep.reset(new Sweep(cr,false,limit,true));
          if(!t.sweep->use_separator_order(cr,limit,breadth,&t.first_retry))
            { t.sweep.reset(); continue; }
          if(breadth==32) t.first_retry=t.sweep->remaining;
          t.priority=t.sweep->work;
          t.deferred=false;
          queue.push_back(&t);
        }
      rank();
      for(auto* t:queue)
        {
          if(debug) cerr<<"Retrying pass candidate "<<t->index<<" with edge separators (beam "<<breadth<<")"<<endl;
          if(advance(*t,unlimited)) return result;
        }
    }
  if(seeds.ready && !expanded && !limit.expired()) {
    queue.clear();
    if(expand()) return result;
    for(auto* t:queue)
      if(advance(*t,long_probe)) return result;
    rank();
    for(auto* t:queue)
      if(advance(*t,unlimited)) return result;
  }
  // Retry only after the entire adaptive queue and both separator orders.
  // Report the actual candidate whose polynomial completed.
  if(recovery)
    for(auto& t:trials)
      {
        try { result=t.engine->recover_frontier(recovery,limit); }
        catch(const FrontierLimit&) { continue; }
        diagram=candidate(t.index);
        return result;
      }
  if(method=="frontier") throw FrontierLimit("All pass candidates exceeded frontier limits");
  if(limit.expired()) throw runtime_error("PolynomialInvariant: Timeout.");
  PolynomialInvariant fallback(diagram,diagram.is_planar(),arrow,debug);
  fallback.set_timeout(timeout);
  return fallback.evaluate_recursive("default",true,limit);
}
