cmake_minimum_required(VERSION 3.16)
project(procedural_jp_railways CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# 外部ライブラリ: stb_image_write（PNG 書き出し）
add_library(stb_image_write STATIC external/stb/stb_image_write_impl.cpp)
target_include_directories(stb_image_write PUBLIC external/stb)

# 自作部分
add_library(railways_core STATIC
  src/noise/ValueNoise.cpp
  src/population/AnalyticGenerator.cpp
  src/io/ImageWriter.cpp
)
target_include_directories(railways_core PUBLIC src)
target_link_libraries(railways_core PRIVATE stb_image_write)
target_compile_options(railways_core PRIVATE -Wall -Wextra)

add_executable(popgen apps/popgen.cpp)
target_link_libraries(popgen PRIVATE railways_core)
target_compile_options(popgen PRIVATE -Wall -Wextra)
