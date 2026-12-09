cmake_minimum_required(VERSION 2.8)
project(KNOTOID)

# Required by the exact integer backend with current Boost releases.
set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

SET(KNOTOID_VERSION_MAJOR 1)
SET(KNOTOID_VERSION_MINOR 4)
SET(KNOTOID_VERSION_PATCH 0)


#set STATIC_LINKING=TRUE to link to static libraries
IF(STATIC_LINKING)
    SET(CMAKE_FIND_LIBRARY_SUFFIXES ${CMAKE_STATIC_LIBRARY_SUFFIX})
ENDIF(STATIC_LINKING)

FIND_PACKAGE(Boost REQUIRED  COMPONENTS regex)

# Keep the default build dependency-free beyond Boost. Supplying a recursive
# upstream checkout enables the actual Knoodle reducer for spherical knots.
set(KNOODLE_SOURCE_DIR "" CACHE PATH "Recursive Knoodle source checkout")
option(KNOTOID_USE_KNOODLE "Use Knoodle's fast pass reducer for closed spherical knots" OFF)
if(KNOTOID_USE_KNOODLE)
  if(NOT EXISTS "${KNOODLE_SOURCE_DIR}/Knoodle.hpp")
    message(FATAL_ERROR "KNOTOID_USE_KNOODLE requires KNOODLE_SOURCE_DIR (recursive checkout)")
  endif()
  add_library(knoodle_backend STATIC src/KnoodleBackend.cpp)
  set_property(TARGET knoodle_backend PROPERTY CXX_STANDARD 20)
  set_property(TARGET knoodle_backend PROPERTY POSITION_INDEPENDENT_CODE ON)
  target_include_directories(knoodle_backend PRIVATE ${Boost_INCLUDE_DIRS}
    ${KNOODLE_SOURCE_DIR} ${KNOODLE_SOURCE_DIR}/submodules/Tensors
    ${KNOODLE_SOURCE_DIR}/submodules/Min-Cost-Flow-Class/OPTUtils
    ${KNOODLE_SOURCE_DIR}/submodules/Min-Cost-Flow-Class/MCFClass
    ${KNOODLE_SOURCE_DIR}/submodules/Min-Cost-Flow-Class/MCFSimplex)
  if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_options(knoodle_backend PRIVATE -fenable-matrix)
  endif()
  add_definitions(-DKNOTOID_WITH_KNOODLE)
  link_libraries(knoodle_backend)
  foreach(knoodle_notice IN ITEMS LICENSE submodules/Tensors/LICENSE
      submodules/Tensors/submodules/Tools/LICENSE submodules/Min-Cost-Flow-Class/LICENSE
      deps/pcg-cpp/LICENSE-MIT.txt deps/pcg-cpp/LICENSE-APACHE.txt deps/pcg-cpp/LICENSE.spdx)
    get_filename_component(knoodle_notice_dir "${knoodle_notice}" DIRECTORY)
    install(FILES "${KNOODLE_SOURCE_DIR}/${knoodle_notice}"
      DESTINATION "share/licenses/Knoto-ID/Knoodle/${knoodle_notice_dir}" COMPONENT applications)
  endforeach()
endif()

add_subdirectory (src) 


#######scripts########
add_subdirectory (scripts)

#######doc############
add_subdirectory (doc/) 
add_subdirectory (examples) 


INSTALL( FILES doc/README.txt DESTINATION ./ COMPONENT documentation)
INSTALL( FILES LICENSES DESTINATION ./ COMPONENT documentation)
INSTALL( FILES RELEASE_NOTES.txt DESTINATION ./ COMPONENT documentation)

########################################
# Tests
########################################

enable_testing()

add_subdirectory (tests) 


########################################
# Packages
########################################
SET(CPACK_PACKAGE_NAME "Knoto-ID")
SET(CPACK_PACKAGE_VERSION ${KNOTOID_VERSION_MAJOR}.${KNOTOID_VERSION_MINOR}.${KNOTOID_VERSION_PATCH})
SET(CPACK_GENERATOR "TGZ")


set(CPACK_ARCHIVE_COMPONENT_INSTALL ON)

set(CPACK_COMPONENTS_GROUPING "ALL_COMPONENTS_IN_ONE") 
set(CPACK_COMPONENTS_ALL applications documentation) #other groups defined in "install()": applications, readme and devel 
set(CPACK_COMPONENT_INCLUDE_TOPLEVEL_DIRECTORY ON)
set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY ON)


INCLUDE(CPack)
