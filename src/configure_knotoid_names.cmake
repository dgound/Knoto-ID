# Catalogs store canonical polynomials without operator<<'s leading space.
# Sort by that key at build time so each CLI can search read-only storage.
file(WRITE "${DEST}/KnotoidNames.cpp" "#include <KnotoidNames.hh>\n")
foreach(catalog knot_names knotoid_names_sphere knotoid_names_planar
                knotoid_names_sphere_arrow knotoid_names_planar_arrow)
  file(READ "${SOURCE}/${catalog}.txt" rows)
  string(REPLACE "\r" "" rows "${rows}")
  string(REGEX REPLACE "([^\t\n]+)\t([^\n]+)\n?" " \\2\t\\1;" rows "${rows}")
  string(REGEX REPLACE ";$" "" rows "${rows}")
  list(SORT rows)
  string(REGEX REPLACE "([^\t;]+)\t([^;]+);?" "{\"\\1\",\"\\2\"},\n" entries "${rows}")
  file(APPEND "${DEST}/KnotoidNames.cpp"
       "static const NameEntry ${catalog}_rows[]={\n${entries}};\n"
       "const NameTable ${catalog}(${catalog}_rows);\n")
endforeach()
