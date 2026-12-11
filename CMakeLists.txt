# C++ build: core library + pipeline + Catch2 tests.
# (The Python extension is built separately by scikit-build-core via packages/kestrel/pyproject.toml.)
cmake_minimum_required(VERSION 3.24)
project(kestrel LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
include(FetchContent)

add_subdirectory(packages/kestrel)
add_subdirectory(apps/pipeline)

include(CTest)
if(BUILD_TESTING)
  FetchContent_Declare(Catch2 URL https://github.com/catchorg/Catch2/archive/refs/tags/v3.7.1.tar.gz)
  FetchContent_MakeAvailable(Catch2)
  include(Catch)
  file(GLOB KESTREL_CPP_TESTS CONFIGURE_DEPENDS packages/kestrel/tests/*.cpp apps/pipeline/tests/*.cpp)
  add_executable(kestrel_tests ${KESTREL_CPP_TESTS})
  target_link_libraries(kestrel_tests PRIVATE kestrel_core Catch2::Catch2WithMain)
  catch_discover_tests(kestrel_tests)
endif()
