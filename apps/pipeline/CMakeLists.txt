# kestrel-pipeline: live/recorded stream -> geolocated tracks; serves the web map (Crow).
FetchContent_Declare(asio URL https://github.com/chriskohlhoff/asio/archive/refs/tags/asio-1-38-2.tar.gz)
# SOURCE_SUBDIR points nowhere: we only want Crow's headers, not its CMake (which wants a system asio).
FetchContent_Declare(crow URL https://github.com/CrowCpp/Crow/archive/refs/tags/v1.3.5.tar.gz SOURCE_SUBDIR none)
FetchContent_MakeAvailable(asio crow)
find_package(Threads REQUIRED)

add_executable(kestrel-pipeline src/main.cpp)
target_include_directories(kestrel-pipeline SYSTEM PRIVATE ${crow_SOURCE_DIR}/include ${asio_SOURCE_DIR}/asio/include)
target_link_libraries(kestrel-pipeline PRIVATE kestrel_core Threads::Threads)
