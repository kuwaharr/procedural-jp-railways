cmake_minimum_required(VERSION 3.20)
project(procedural_jp_railways C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# 外部ライブラリ: stb_image_write（PNG 書き出し）
add_library(stb_image_write STATIC external/stb/stb_image_write_impl.cpp)
target_include_directories(stb_image_write PUBLIC external/stb)

# 外部ライブラリ: canvas_ity（確認用の画像に線や図形を描く）
add_library(canvas_ity STATIC external/canvas_ity/canvas_ity_impl.cpp)
target_include_directories(canvas_ity PUBLIC external/canvas_ity)

# 自作部分
add_library(railways_core STATIC
  src/noise/ValueNoise.cpp
  src/population/AnalyticGenerator.cpp
  src/io/ImageWriter.cpp
  src/io/NetworkImages.cpp
  src/io/NetworkFile.cpp
  src/io/Settings.cpp
  src/io/AsciiGrid.cpp
  src/network/ZoneGrid.cpp
  src/network/Demand.cpp
  src/network/FlowAssignment.cpp
  src/network/TrackSelection.cpp
  src/network/LineExtraction.cpp
  src/network/Smoothing.cpp
  src/network/Stations.cpp
  src/pipeline/RunNetgen.cpp
)
target_include_directories(railways_core PUBLIC src)
target_link_libraries(railways_core PRIVATE stb_image_write canvas_ity)
target_compile_options(railways_core PRIVATE -Wall -Wextra)

add_executable(netgen apps/netgen.cpp)
target_link_libraries(netgen PRIVATE railways_core)
target_compile_options(netgen PRIVATE -Wall -Wextra)

# ---- 3D ビューア ----
# 外部: Galogen（google/galogen）で生成した OpenGL 3.3 core の関数ローダー（出所は external/README.md）
add_library(galogen STATIC external/galogen/gl_core_3_3.c)
target_include_directories(galogen PUBLIC external/galogen)

# 外部: GLM（行列とベクトル。ヘッダーのみ）
add_library(glm INTERFACE)
target_include_directories(glm INTERFACE external/glm)

# GLFW（ウィンドウと入力）と OpenGL は、システムに入っているものを使う（WSL では libglfw3-dev）。
# 見つからなければ viewer と railways は作らない（netgen はそのまま作れる）。
find_package(glfw3 3.3 QUIET)
find_package(OpenGL QUIET)
if(glfw3_FOUND AND OPENGL_FOUND)
  # 自作部分（ビューア）
  add_library(viewer_core STATIC
    src/viewer/RunViewer.cpp
    src/viewer/NetworkData.cpp
    src/viewer/ShaderProgram.cpp
    src/viewer/Mesh.cpp
    src/viewer/Scene.cpp
    src/viewer/Camera.cpp
  )
  target_include_directories(viewer_core PUBLIC src)
  target_link_libraries(viewer_core PRIVATE galogen glm glfw OpenGL::GL ${CMAKE_DL_LIBS})
  target_compile_options(viewer_core PRIVATE -Wall -Wextra)

  add_executable(viewer apps/viewer.cpp)
  target_link_libraries(viewer PRIVATE viewer_core)
  target_compile_options(viewer PRIVATE -Wall -Wextra)

  # netgen と viewer を続けて実行する
  add_executable(railways apps/railways.cpp)
  target_link_libraries(railways PRIVATE railways_core viewer_core)
  target_compile_options(railways PRIVATE -Wall -Wextra)
else()
  message(STATUS "GLFW 3.3 or OpenGL not found: viewer and railways are not built")
endif()
