#find all files in tests/bin (not ending in ~)
file(GLOB test_scripts "${CMAKE_CURRENT_SOURCE_DIR}/bin/*[^~]" )

FOREACH (test_script ${test_scripts})
	get_filename_component(test_script_name ${test_script} NAME)
	add_test(NAME ${test_script_name} COMMAND ${test_script}  ${CMAKE_CURRENT_SOURCE_DIR}) 
ENDFOREACH(test_script)

include_directories(${PROJECT_SOURCE_DIR}/src ${Boost_INCLUDE_DIR})
add_executable(polynomial_shift_test PolynomialShiftTest.cpp ${PROJECT_SOURCE_DIR}/src/Polynomial.cpp)
target_link_libraries(polynomial_shift_test ${Boost_LIBRARIES})
add_test(NAME polynomial_shift_arithmetic COMMAND polynomial_shift_test)
add_executable(pass_search_test PassSearchTest.cpp)
add_test(NAME pass_search_shortest_paths COMMAND pass_search_test)

if(NOT "${CMAKE_VERSION}" VERSION_LESS "2.8.8")
  add_executable(name_table_test NameTableTest.cpp
    $<TARGET_OBJECTS:polynomial_objects> $<TARGET_OBJECTS:knotoidnames_objects>)
  target_link_libraries(name_table_test ${Boost_LIBRARIES})
  add_test(NAME internal_name_tables COMMAND name_table_test ${PROJECT_SOURCE_DIR}/examples)
  set(invariant_test_objects
    $<TARGET_OBJECTS:planardiagram_objects>
    $<TARGET_OBJECTS:planargraph_objects>
    $<TARGET_OBJECTS:polynomialinvariant_objects>
    $<TARGET_OBJECTS:polynomial_objects>
    $<TARGET_OBJECTS:random_objects>)
  add_executable(invariant_arithmetic_test InvariantArithmeticTest.cpp ${invariant_test_objects})
  target_link_libraries(invariant_arithmetic_test ${Boost_LIBRARIES})
  add_test(NAME invariant_recursive_vs_brute_force
    COMMAND invariant_arithmetic_test ${CMAKE_CURRENT_SOURCE_DIR})
  add_executable(benchmark_r35_polynomial EXCLUDE_FROM_ALL BenchmarkR35Polynomial.cpp
    ${invariant_test_objects} $<TARGET_OBJECTS:polygon_objects>)
  target_link_libraries(benchmark_r35_polynomial ${Boost_LIBRARIES})
  add_executable(enhanced_invariant_test EnhancedInvariantTest.cpp ${invariant_test_objects} $<TARGET_OBJECTS:polygon_objects>)
  target_link_libraries(enhanced_invariant_test ${Boost_LIBRARIES})
  add_test(NAME enhanced_invariant_engines COMMAND enhanced_invariant_test ${CMAKE_CURRENT_SOURCE_DIR})
  set(dbc_test_objects
    $<TARGET_OBJECTS:planardiagram_objects>
    $<TARGET_OBJECTS:planargraph_objects>
    $<TARGET_OBJECTS:polynomialinvariant_objects>
    $<TARGET_OBJECTS:polynomial_objects>
    $<TARGET_OBJECTS:doublebranchedcover_objects>
    $<TARGET_OBJECTS:random_objects>)
  add_executable(benchmark_r35_holdout EXCLUDE_FROM_ALL BenchmarkR35Holdout.cpp
    ${dbc_test_objects} $<TARGET_OBJECTS:polygon_objects>)
  target_link_libraries(benchmark_r35_holdout ${Boost_LIBRARIES})
  add_executable(dbc_frontier_test DBCFrontierTest.cpp ${dbc_test_objects})
  target_link_libraries(dbc_frontier_test ${Boost_LIBRARIES})
  add_test(NAME dbc_frontier_engines COMMAND dbc_frontier_test ${CMAKE_CURRENT_SOURCE_DIR})
  add_executable(pass_moves_test PassMovesTest.cpp ${dbc_test_objects} $<TARGET_OBJECTS:polygon_objects>)
  target_link_libraries(pass_moves_test ${Boost_LIBRARIES})
  add_test(NAME pass_moves_invariance COMMAND pass_moves_test ${CMAKE_CURRENT_SOURCE_DIR})
  add_executable(staged_pass_test StagedPassTest.cpp ${dbc_test_objects} $<TARGET_OBJECTS:polygon_objects>)
  target_link_libraries(staged_pass_test ${Boost_LIBRARIES})
  add_test(NAME staged_pass_alternatives COMMAND staged_pass_test)
  add_executable(frontier_selection_test FrontierSelectionTest.cpp ${dbc_test_objects} $<TARGET_OBJECTS:polygon_objects>)
  target_link_libraries(frontier_selection_test ${Boost_LIBRARIES})
  add_test(NAME pass_moves_frontier_selection COMMAND frontier_selection_test ${CMAKE_CURRENT_SOURCE_DIR})
  add_executable(native_pass_optimization_test NativePassOptimizationTest.cpp
    ${dbc_test_objects} $<TARGET_OBJECTS:polygon_objects>)
  set_property(TARGET native_pass_optimization_test PROPERTY COMPILE_DEFINITIONS NATIVE_OPTIMIZATION_CHECKS)
  target_link_libraries(native_pass_optimization_test ${Boost_LIBRARIES})
  add_test(NAME native_pass_optimization_certificates COMMAND native_pass_optimization_test
    ${CMAKE_CURRENT_BINARY_DIR}/native_pass_diagrams.txt)
  add_executable(in_place_pass_moves_test InPlacePassMovesTest.cpp
    ${dbc_test_objects} $<TARGET_OBJECTS:polygon_objects>)
  target_link_libraries(in_place_pass_moves_test ${Boost_LIBRARIES})
  add_test(NAME in_place_pass_moves_topology COMMAND in_place_pass_moves_test ${CMAKE_CURRENT_SOURCE_DIR})
  add_executable(exterior_marker_test ExteriorMarkerTest.cpp
    ${dbc_test_objects} $<TARGET_OBJECTS:polygon_objects>)
  target_link_libraries(exterior_marker_test ${Boost_LIBRARIES})
  add_test(NAME pass_moves_exterior_marker COMMAND exterior_marker_test ${CMAKE_CURRENT_SOURCE_DIR})
  add_executable(recursive_annular_test RecursiveAnnularTest.cpp ${invariant_test_objects} $<TARGET_OBJECTS:polygon_objects>)
  target_link_libraries(recursive_annular_test ${Boost_LIBRARIES})
  add_test(NAME recursive_annular_simplification COMMAND recursive_annular_test)
  if(KNOTOID_USE_KNOODLE)
    add_executable(knoodle_backend_test KnoodleBackendTest.cpp ${dbc_test_objects} $<TARGET_OBJECTS:polygon_objects>)
    target_link_libraries(knoodle_backend_test ${Boost_LIBRARIES})
    add_test(NAME knoodle_backend_invariance COMMAND knoodle_backend_test)
  endif()
  if(NOT "${CMAKE_VERSION}" VERSION_LESS "3.1")
    add_executable(classification_pass_audit EXCLUDE_FROM_ALL ClassificationPassAudit.cpp ${dbc_test_objects})
    target_link_libraries(classification_pass_audit ${Boost_LIBRARIES})
    add_executable(invariant_benchmark EXCLUDE_FROM_ALL BenchmarkInvariant.cpp ${invariant_test_objects})
    set_property(TARGET invariant_benchmark PROPERTY CXX_STANDARD 14)
    set_property(TARGET invariant_benchmark PROPERTY CXX_STANDARD_REQUIRED ON)
    target_link_libraries(invariant_benchmark ${Boost_LIBRARIES})
    add_executable(pass_runtime_benchmark EXCLUDE_FROM_ALL BenchmarkPassRuntime.cpp
      ${dbc_test_objects} $<TARGET_OBJECTS:polygon_objects>)
    target_link_libraries(pass_runtime_benchmark ${Boost_LIBRARIES})
    add_executable(simplifier_benchmark EXCLUDE_FROM_ALL BenchmarkSimplifier.cpp
      ${dbc_test_objects} $<TARGET_OBJECTS:polygon_objects>)
    target_link_libraries(simplifier_benchmark ${Boost_LIBRARIES})
    add_executable(pass_work_benchmark EXCLUDE_FROM_ALL BenchmarkPassWork.cpp
      ${dbc_test_objects} $<TARGET_OBJECTS:polygon_objects>)
    target_link_libraries(pass_work_benchmark ${Boost_LIBRARIES})
    add_executable(frontier_cost_benchmark EXCLUDE_FROM_ALL BenchmarkFrontierCost.cpp
      ${dbc_test_objects} $<TARGET_OBJECTS:polygon_objects>)
    target_link_libraries(frontier_cost_benchmark ${Boost_LIBRARIES})
    set(KNOODLE_SOURCE_DIR "" CACHE PATH "Optional recursive Knoodle checkout for upstream benchmarks")
    if(KNOODLE_SOURCE_DIR)
      add_executable(knoodle_benchmark EXCLUDE_FROM_ALL BenchmarkKnoodle.cpp)
      set_property(TARGET knoodle_benchmark PROPERTY CXX_STANDARD 20)
      target_include_directories(knoodle_benchmark PRIVATE
        ${KNOODLE_SOURCE_DIR}
        ${KNOODLE_SOURCE_DIR}/submodules/Tensors
        ${KNOODLE_SOURCE_DIR}/submodules/Min-Cost-Flow-Class/OPTUtils
        ${KNOODLE_SOURCE_DIR}/submodules/Min-Cost-Flow-Class/MCFClass
        ${KNOODLE_SOURCE_DIR}/submodules/Min-Cost-Flow-Class/MCFSimplex)
      if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        target_compile_options(knoodle_benchmark PRIVATE -fenable-matrix)
      endif()
    endif()
  endif()
endif()
