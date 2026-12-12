// netgen が書き出した線路網ファイルを読み込み、3D で表示する。
//
// 使い方: viewer NETWORK_FILE   （例: viewer out/default/network.txt）
// 操作:
//   左ドラッグ   カメラを回す
//   右ドラッグ   カメラを平行に動かす
//   ホイール     近づく・離れる
//   R            カメラを初めの位置に戻す
//   Esc          終了
//
// ウィンドウと入力は GLFW、OpenGL の関数は Galogen で生成したローダー、行列は GLM を使う（どれも外部のコード）。

#include "viewer/Gl.h"  // GLFW より先に読み込む

#include <GLFW/glfw3.h>  // 外部ライブラリ（GLFW）

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <print>
#include <string>
#include <vector>

#include <glm/gtc/type_ptr.hpp>  // 外部ライブラリ（external/glm）

#include "viewer/Camera.h"
#include "viewer/Mesh.h"
#include "viewer/NetworkData.h"
#include "viewer/Scene.h"
#include "viewer/ShaderProgram.h"
#include "viewer/Shaders.h"

namespace {

// マウスの状態とカメラ。GLFW のコールバックから触るので、ウィンドウに結び付けて持つ。
struct ViewerState {
    OrbitCamera camera;
    glm::vec3 home{0.0f};      // R で戻る注視点
    float homeDistance = 50.0f;
    bool rotating = false;
    bool panning = false;
    double lastX = 0.0, lastY = 0.0;
};

ViewerState& stateOf(GLFWwindow* window) { return *static_cast<ViewerState*>(glfwGetWindowUserPointer(window)); }

void onMouseButton(GLFWwindow* window, int button, int action, int /*mods*/) {
    ViewerState& s = stateOf(window);
    const bool pressed = action == GLFW_PRESS;
    if (button == GLFW_MOUSE_BUTTON_LEFT) s.rotating = pressed;
    if (button == GLFW_MOUSE_BUTTON_RIGHT) s.panning = pressed;
    glfwGetCursorPos(window, &s.lastX, &s.lastY);
}

void onCursorMove(GLFWwindow* window, double x, double y) {
    ViewerState& s = stateOf(window);
    const auto dx = static_cast<float>(x - s.lastX);
    const auto dy = static_cast<float>(y - s.lastY);
    s.lastX = x;
    s.lastY = y;
    if (s.rotating) s.camera.rotate(-0.3f * dx, 0.3f * dy);
    if (s.panning) {
        int width = 0, height = 0;
        glfwGetWindowSize(window, &width, &height);
        s.camera.pan(dx, dy, static_cast<float>(height));
    }
}

void onScroll(GLFWwindow* window, double /*dx*/, double dy) { stateOf(window).camera.zoom(static_cast<float>(dy)); }

void onKey(GLFWwindow* window, int key, int /*scancode*/, int action, int /*mods*/) {
    if (action != GLFW_PRESS) return;
    ViewerState& s = stateOf(window);
    if (key == GLFW_KEY_ESCAPE) glfwSetWindowShouldClose(window, GLFW_TRUE);
    if (key == GLFW_KEY_R) s.camera.reset(s.home, s.homeDistance);
}

// 人口の画像を、地面に貼るテクスチャにする。
GLuint createPopulationTexture(const NetworkData& data) {
    const std::vector<std::uint8_t> rgb = buildPopulationImage(data);
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);  // 1 行の長さが 4 の倍数でなくてもよいように
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, data.gridWidth, data.gridHeight, 0, GL_RGB, GL_UNSIGNED_BYTE, rgb.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return texture;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::println(stderr, "usage: {} NETWORK_FILE", argv[0]);
        return 1;
    }
    NetworkData data;
    std::string error;
    if (!readNetworkFile(argv[1], data, error)) {
        std::println(stderr, "{}", error);
        return 1;
    }
    std::println("{}: {} tracks, {} lines, {} stations", argv[1], data.tracks.size(), data.lines.size(),
                 data.stations.size());

    if (!glfwInit()) {
        std::println(stderr, "failed to initialize GLFW");
        return 1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
    glfwWindowHint(GLFW_SAMPLES, 4);  // 縁のギザギザを抑える（マルチサンプリング）
    GLFWwindow* window = glfwCreateWindow(1280, 800, "railway network viewer", nullptr, nullptr);
    if (window == nullptr) {
        std::println(stderr, "failed to create an OpenGL 3.3 window");
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    ViewerState state;
    state.home = {static_cast<float>(data.widthKm() / 2), static_cast<float>(data.heightKm() / 2), 0.0f};
    state.homeDistance = static_cast<float>(0.9 * std::max(data.widthKm(), data.heightKm()));
    state.camera.reset(state.home, state.homeDistance);
    glfwSetWindowUserPointer(window, &state);
    glfwSetMouseButtonCallback(window, onMouseButton);
    glfwSetCursorPosCallback(window, onCursorMove);
    glfwSetScrollCallback(window, onScroll);
    glfwSetKeyCallback(window, onKey);

    {  // GpuMesh などの OpenGL のオブジェクトを、コンテキストを消す前に片付けるための区切り
        const GLuint program = buildShaderProgram(shaders::kVertex, shaders::kFragment, error);
        if (program == 0) {
            std::println(stderr, "{}", error);
            glfwTerminate();
            return 1;
        }
        const GLint viewProjLoc = glGetUniformLocation(program, "viewProj");
        const GLint lightDirLoc = glGetUniformLocation(program, "lightDir");
        const GLint cameraPosLoc = glGetUniformLocation(program, "cameraPos");
        const GLint useTextureLoc = glGetUniformLocation(program, "useTexture");
        const GLint textureLoc = glGetUniformLocation(program, "populationTexture");

        const GpuMesh ground(buildGround(data));
        const GpuMesh tracks(buildTracks(data));
        const GpuMesh stations(buildStations(data));
        const GLuint populationTexture = createPopulationTexture(data);
        const glm::vec3 lightDir = glm::normalize(glm::vec3{-0.4f, -0.6f, 1.0f});  // 南西の上の方から

        glEnable(GL_DEPTH_TEST);
        glEnable(GL_MULTISAMPLE);
        glClearColor(0.08f, 0.09f, 0.11f, 1.0f);

        while (!glfwWindowShouldClose(window)) {
            int fbWidth = 0, fbHeight = 0;
            glfwGetFramebufferSize(window, &fbWidth, &fbHeight);
            glViewport(0, 0, fbWidth, fbHeight);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

            const float aspect = fbHeight > 0 ? static_cast<float>(fbWidth) / static_cast<float>(fbHeight) : 1.0f;
            const glm::mat4 viewProj = state.camera.viewProjection(aspect);
            const glm::vec3 cameraPos = state.camera.position();

            glUseProgram(program);
            glUniformMatrix4fv(viewProjLoc, 1, GL_FALSE, glm::value_ptr(viewProj));
            glUniform3fv(lightDirLoc, 1, glm::value_ptr(lightDir));
            glUniform3fv(cameraPosLoc, 1, glm::value_ptr(cameraPos));
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, populationTexture);
            glUniform1i(textureLoc, 0);

            glUniform1i(useTextureLoc, GL_TRUE);
            ground.draw();
            glUniform1i(useTextureLoc, GL_FALSE);
            tracks.draw();
            stations.draw();

            glfwSwapBuffers(window);
            glfwPollEvents();
        }
        glDeleteTextures(1, &populationTexture);
        glDeleteProgram(program);
    }
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
