#include "KnotoidNames.hh"
#include "Polynomial.hh"
#include <fstream>
#include <iostream>

int main(int argc,char** argv)
{
  if(argc!=2) return 2;
  const std::pair<const char*,const NameTable*> sources[]={
    {"knot_names",&internal_names(true,false,false)},
    {"knotoid_names_planar",&internal_names(false,true,false)},
    {"knotoid_names_planar_arrow",&internal_names(false,true,true)},
    {"knotoid_names_sphere",&internal_names(false,false,false)},
    {"knotoid_names_sphere_arrow",&internal_names(false,false,true)}
  };
  for(const auto& source:sources)
    {
      std::ifstream file(std::string(argv[1])+"/"+source.first+".txt");
      if(!file) return 2;
      std::map<std::string,std::string> reference;
      std::string line;
      while(std::getline(file,line))
        {
          if(!line.empty() && line.back()=='\r') line.pop_back();
          const auto tab=line.find('\t');
          Polynomial p;
          if(tab==std::string::npos || !p.load_from_string(line.substr(tab+1))) return 2;
          auto& names=reference[p.to_string()];
          if(!names.empty()) names+='|';
          names+=line.substr(0,tab);
        }
      if(reference.empty() || source.second->lookup("invalid")!="UNKNOWN") return 1;
      for(const auto& row:reference)
        if(source.second->lookup(row.first)!=row.second)
          {
            std::cerr<<source.first<<" lookup mismatch for "<<row.second<<std::endl;
            return 1;
          }
    }
}
