#pragma once
#include <string>

#include "viewer/Gl.h"

// 頂点シェーダーとフラグメントシェーダーをコンパイルしてリンクする。
// 失敗したら 0 を返し、error にコンパイラの出力を入れる。
GLuint buildShaderProgram(const char* vertexSource, const char* fragmentSource, std::string& error);
