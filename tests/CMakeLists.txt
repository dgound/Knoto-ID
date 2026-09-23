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

if(NOT "${CMAKE_VERSION}" VERSION_LESS "2.8.8")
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
  add_executable(dbc_frontier_test DBCFrontierTest.cpp ${dbc_test_objects})
  target_link_libraries(dbc_frontier_test ${Boost_LIBRARIES})
  add_test(NAME dbc_frontier_engines COMMAND dbc_frontier_test ${CMAKE_CURRENT_SOURCE_DIR})
  if(NOT "${CMAKE_VERSION}" VERSION_LESS "3.1")
    add_executable(invariant_benchmark EXCLUDE_FROM_ALL BenchmarkInvariant.cpp ${invariant_test_objects})
    set_property(TARGET invariant_benchmark PROPERTY CXX_STANDARD 14)
    set_property(TARGET invariant_benchmark PROPERTY CXX_STANDARD_REQUIRED ON)
    target_link_libraries(invariant_benchmark ${Boost_LIBRARIES})
  endif()
endif()
