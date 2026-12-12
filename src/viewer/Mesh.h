#pragma once
#include <vector>

#include <glm/glm.hpp>  // 外部ライブラリ（external/glm）

#include "viewer/Gl.h"

// 三角形の集まり。CPU 側で頂点を作り（MeshData）、GPU に送って描く（GpuMesh）。
struct Vertex {
    glm::vec3 pos;     // ワールド座標 [km]（z が上）
    glm::vec3 normal;
    glm::vec3 color;
    glm::vec2 uv;      // 地面のテクスチャ座標（それ以外は 0）
};

struct MeshData {
    std::vector<Vertex> vertices;  // 3 つずつで 1 つの三角形

    void triangle(const Vertex& a, const Vertex& b, const Vertex& c) {
        vertices.push_back(a);
        vertices.push_back(b);
        vertices.push_back(c);
    }
    // 四角形 a-b-c-d（反時計回り）を 2 つの三角形で足す。
    void quad(const Vertex& a, const Vertex& b, const Vertex& c, const Vertex& d) {
        triangle(a, b, c);
        triangle(a, c, d);
    }
};

// GPU 上の頂点バッファ。コピーはできない（OpenGL のオブジェクトを 2 回消さないため）。
class GpuMesh {
public:
    GpuMesh() = default;
    explicit GpuMesh(const MeshData& data);
    ~GpuMesh();
    GpuMesh(const GpuMesh&) = delete;
    GpuMesh& operator=(const GpuMesh&) = delete;
    GpuMesh(GpuMesh&& other) noexcept;
    GpuMesh& operator=(GpuMesh&& other) noexcept;

    void draw() const;

private:
    void release();
    GLuint vao_ = 0;
    GLuint vbo_ = 0;
    GLsizei count_ = 0;
};
