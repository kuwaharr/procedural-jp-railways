#pragma once
// OpenGL の関数は、Galogen で生成したローダー（external/galogen、外部のコード）から使う。
// GLFW には OpenGL のヘッダーを読み込ませない。どのファイルでも、このヘッダーを GLFW より先に読み込む。
#include "gl_core_3_3.h"
#define GLFW_INCLUDE_NONE
