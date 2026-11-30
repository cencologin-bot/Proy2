cmake_minimum_required(VERSION 3.22.1)
project(pokerpanel LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(pokerpanel SHARED jni.cpp)
target_include_directories(pokerpanel PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
# -O3 al final para que gane incluso en Debug (el render es por software)
target_compile_options(pokerpanel PRIVATE -Wall -O3)
target_link_libraries(pokerpanel jnigraphics android log)
target_link_options(pokerpanel PRIVATE -Wl,-z,max-page-size=16384)
