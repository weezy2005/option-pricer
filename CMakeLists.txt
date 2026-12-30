cmake_minimum_required(VERSION 3.20)
project(option_pricer VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Threads REQUIRED)

add_library(pricer src/black_scholes.cpp src/monte_carlo.cpp src/binomial.cpp)
target_include_directories(pricer PUBLIC include)
target_link_libraries(pricer PUBLIC Threads::Threads)
if(MSVC)
  target_compile_options(pricer PUBLIC /W4 /WX)
else()
  target_compile_options(pricer PUBLIC -Wall -Wextra -Wpedantic -Werror)
endif()

add_executable(option_pricer src/main.cpp)
target_link_libraries(option_pricer PRIVATE pricer)

enable_testing()
add_executable(pricer_tests tests/tests.cpp)
target_link_libraries(pricer_tests PRIVATE pricer)
add_test(NAME pricer_tests COMMAND pricer_tests)
