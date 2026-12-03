add_executable(blocked_n_queens
  blocked_n_queens/main.cpp
  blocked_n_queens/instance.cpp
  blocked_n_queens/solver.cpp)
target_compile_features(blocked_n_queens PRIVATE cxx_std_17)
set_target_properties(blocked_n_queens PROPERTIES
  CXX_EXTENSIONS OFF
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

add_executable(guest_seating
  guest_seating/main.cpp
  guest_seating/instance.cpp
  guest_seating/model.cpp)
target_compile_features(guest_seating PRIVATE cxx_std_17)
set_target_properties(guest_seating PROPERTIES
  CXX_EXTENSIONS OFF
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

add_executable(guest_seating_checks
  guest_seating/checks.cpp
  guest_seating/instance.cpp
  guest_seating/model.cpp)
target_compile_features(guest_seating_checks PRIVATE cxx_std_17)
set_target_properties(guest_seating_checks PROPERTIES
  CXX_EXTENSIONS OFF
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

add_executable(killer_sudoku
  killer_sudoku/main.cpp
  killer_sudoku/instance.cpp
  killer_sudoku/solver.cpp
  killer_sudoku/validator.cpp)
target_compile_features(killer_sudoku PRIVATE cxx_std_17)
set_target_properties(killer_sudoku PROPERTIES
  CXX_EXTENSIONS OFF
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

add_executable(killer_sudoku_checks
  killer_sudoku/checks.cpp
  killer_sudoku/instance.cpp
  killer_sudoku/solver.cpp
  killer_sudoku/validator.cpp)
target_compile_features(killer_sudoku_checks PRIVATE cxx_std_17)
set_target_properties(killer_sudoku_checks PROPERTIES
  CXX_EXTENSIONS OFF
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

add_executable(torso torso/main.cpp torso/graph.cpp torso/score.cpp torso/neural.cpp torso/search.cpp)
target_compile_features(torso PRIVATE cxx_std_17)
set_target_properties(torso PROPERTIES
  CXX_EXTENSIONS OFF
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

add_executable(torso_checks torso/checks.cpp torso/graph.cpp torso/score.cpp torso/neural.cpp torso/search.cpp)
target_compile_features(torso_checks PRIVATE cxx_std_17)
set_target_properties(torso_checks PROPERTIES
  CXX_EXTENSIONS OFF
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
add_test(NAME torso_checks COMMAND torso_checks)
