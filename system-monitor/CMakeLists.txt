cmake_minimum_required(VERSION 3.28)
project(obs-system-monitor VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

find_package(libobs REQUIRED)
find_package(obs-frontend-api REQUIRED)
find_package(Qt6 REQUIRED COMPONENTS Widgets)

add_library(obs-system-monitor MODULE
  src/plugin.cpp
  src/monitor.cpp
  src/monitor.hpp
  src/stats.cpp
  src/stats.hpp
  src/views.cpp
  src/views.hpp)
set_target_properties(obs-system-monitor PROPERTIES PREFIX "" CXX_VISIBILITY_PRESET hidden)
target_compile_options(obs-system-monitor PRIVATE -Wall -Wextra)
target_link_libraries(obs-system-monitor PRIVATE OBS::libobs OBS::obs-frontend-api Qt6::Widgets)

# OBS looks for user plugins in <config>/obs-studio/plugins/<name>/bin/64bit.
install(TARGETS obs-system-monitor LIBRARY DESTINATION obs-system-monitor/bin/64bit)

enable_testing()
add_executable(stats-test tests/stats-test.cpp src/stats.cpp)
target_include_directories(stats-test PRIVATE src)
target_compile_options(stats-test PRIVATE -Wall -Wextra)
add_test(NAME stats COMMAND stats-test)
