cmake_minimum_required(VERSION 3.22)
project(autobuff VERSION 1.0)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON) #clangd需求

find_package(OpenCV REQUIRED COMPONENTS core imgproc ximgproc video highgui)
find_package(yaml-cpp REQUIRED)

add_executable(DTEST
    test/detectorTest.cpp
    src/buff_module/detector.cpp
    src/utility/imageProcess.cpp
    src/utility/visulazation.cpp
    src/utility/benchmark.cpp
)

target_include_directories(DTEST PRIVATE
    ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(DTEST PRIVATE
    ${OpenCV_LIBS}
    yaml-cpp
)