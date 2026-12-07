add_executable(core_tests core_tests.cpp)
target_link_libraries(core_tests PRIVATE netsim_core)
set_target_properties(core_tests PROPERTIES AUTOMOC OFF AUTOUIC OFF)
add_test(NAME core_tests COMMAND core_tests)

add_executable(persistence_tests persistence_tests.cpp)
target_link_libraries(persistence_tests PRIVATE netsim_persistence)
add_test(NAME persistence_tests COMMAND persistence_tests)

add_executable(simulation_tests simulation_tests.cpp)
target_link_libraries(simulation_tests PRIVATE netsim_simulation)
add_test(NAME simulation_tests COMMAND simulation_tests)
