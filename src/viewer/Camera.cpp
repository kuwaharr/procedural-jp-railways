#include "viewer/Camera.h"

#include <algorithm>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>  // 外部ライブラリ（external/glm）

void OrbitCamera::reset(glm::vec3 target, float distance) {
    target_ = target;
    distance_ = distance;
    yaw_ = -90.0f;  // 南（y の小さい側）から北を見る
    pitch_ = 50.0f;
}

void OrbitCamera::rotate(float dYawDegrees, float dPitchDegrees) {
    yaw_ += dYawDegrees;
    pitch_ = std::clamp(pitch_ + dPitchDegrees, 5.0f, 89.0f);  // 真上と地面すれすれは避ける
}

void OrbitCamera::pan(float dxPixels, float dyPixels, float viewportHeightPixels) {
    // 注視点の距離で、画面の 1 画素が地面でどのくらいの長さになるか（おおよそ）。
    const float kmPerPixel =
        2.0f * distance_ * std::tan(glm::radians(kFovYDegrees) / 2.0f) / std::max(viewportHeightPixels, 1.0f);
    const float yaw = glm::radians(yaw_);
    const glm::vec3 right{-std::sin(yaw), std::cos(yaw), 0.0f};   // 画面の右向き（地面上）
    const glm::vec3 forward{-std::cos(yaw), -std::sin(yaw), 0.0f};  // 画面の奥向き（地面上）
    target_ += (-dxPixels * right + dyPixels * forward) * kmPerPixel;
}

void OrbitCamera::zoom(float steps) { distance_ = std::clamp(distance_ * std::pow(0.9f, steps), 1.0f, 200.0f); }

glm::vec3 OrbitCamera::position() const {
    const float yaw = glm::radians(yaw_), pitch = glm::radians(pitch_);
    return target_ + distance_ * glm::vec3{std::cos(pitch) * std::cos(yaw), std::cos(pitch) * std::sin(yaw),
                                           std::sin(pitch)};
}

glm::mat4 OrbitCamera::viewProjection(float aspect) const {
    const glm::mat4 view = glm::lookAt(position(), target_, glm::vec3{0, 0, 1});
    const glm::mat4 proj = glm::perspective(glm::radians(kFovYDegrees), aspect, 0.05f, 500.0f);
    return proj * view;
}
