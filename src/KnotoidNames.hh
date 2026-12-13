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


#ifndef KNOTOID_NAMES_HH
#define KNOTOID_NAMES_HH

#include <algorithm>
#include <map>
#include <string>

struct NameEntry { const char* polynomial; const char* names; };

class NameTable
{
  const NameEntry *first,*last;
public:
  template<std::size_t N>
  constexpr explicit NameTable(const NameEntry (&rows)[N]):first(rows),last(rows+N) {}

  std::string lookup(const std::string& key) const
  {
    auto pos=std::lower_bound(first,last,key,
      [](const NameEntry& row,const std::string& value) { return value.compare(row.polynomial)>0; });
    if(pos==last || key!=pos->polynomial) return "UNKNOWN";
    std::string names=pos->names;
    while(++pos!=last && key==pos->polynomial)
      { names+="|"; names+=pos->names; }
    return names;
  }
};

// Generated from the five canonical catalogs by configure_knotoid_names.cmake.
extern const NameTable knot_names, knotoid_names_sphere, knotoid_names_planar,
                       knotoid_names_sphere_arrow, knotoid_names_planar_arrow;

inline const NameTable& internal_names(bool cyclic,bool planar,bool arrow)
{
  if(cyclic) return knot_names;
  if(planar) return arrow ? knotoid_names_planar_arrow : knotoid_names_planar;
  return arrow ? knotoid_names_sphere_arrow : knotoid_names_sphere;
}

inline std::string lookup_name(const NameTable* catalog,
                               const std::map<std::string,std::string>& external,
                               const std::string& polynomial)
{
  if(catalog)
    {
      if(polynomial=="TIMEOUT" || polynomial=="failed_projection") return polynomial;
      return catalog->lookup(polynomial);
    }
  auto it=external.find(polynomial);
  return it==external.end() ? "UNKNOWN" : it->second;
}

#endif
