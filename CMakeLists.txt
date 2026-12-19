cmake_minimum_required(VERSION 3.20)
project(MiniSQL LANGUAGES CXX)

set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
    add_compile_options(/W4 /permissive-)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_library(minisql src/database.cpp src/sql.cpp src/pages.cpp src/storage.cpp)
target_include_directories(minisql PUBLIC include)
target_compile_features(minisql PUBLIC cxx_std_20)

add_executable(minisql_cli apps/minisql_cli.cpp)
target_link_libraries(minisql_cli PRIVATE minisql)

include(CTest)
if(BUILD_TESTING)
    add_executable(minisql_tests tests/core.cpp)
    target_link_libraries(minisql_tests PRIVATE minisql)
    add_executable(advanced tests/advanced.cpp)
    target_link_libraries(advanced PRIVATE minisql)
    add_test(NAME advanced COMMAND advanced)
    add_executable(crash_probe tests/crash.cpp)
    target_link_libraries(crash_probe PRIVATE minisql)
    add_test(NAME recovery COMMAND ${CMAKE_COMMAND} "-DPROBE=$<TARGET_FILE:crash_probe>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/crash.cmake")
    add_test(NAME core COMMAND minisql_tests)
    add_test(NAME demo COMMAND ${CMAKE_COMMAND}
        "-DCLI=$<TARGET_FILE:minisql_cli>"
        "-DINPUT=${CMAKE_CURRENT_SOURCE_DIR}/examples/demo.sql"
        "-DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/tests/demo.out"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/demo.cmake")
endif()
add_executable(bench benchmarks/run.cpp)
target_link_libraries(bench PRIVATE minisql)
