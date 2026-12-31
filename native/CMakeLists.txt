# Thaleia の C++ 版。計画は spec/plan/cpp-port.md
#   cmake --preset verify && cmake --build --preset verify && ctest --preset verify
cmake_minimum_required(VERSION 3.24)

project(thaleia_native VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(WIN32)
  set(LUDIARS_CXX_MSVC_CONFORMANCE ON)
endif()
include(cmake/LudiarsCxxBaseline.cmake)
include(cmake/dependencies.cmake)
include(cmake/ThaleiaTargets.cmake)
include(CTest)

add_subdirectory(src)
if(BUILD_TESTING)
  add_subdirectory(tests)
endif()

ludiars_cxx_check_targets(PREFIX thaleia_ MODE WARNING)
