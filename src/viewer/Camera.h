#pragma once
#include <glm/glm.hpp>  // 外部ライブラリ（external/glm）

// 注視点の周りを回るカメラ。z が上。
//   方位角 yaw: 注視点から見たカメラの向き（x 軸から反時計回り）
//   仰角 pitch: 地面からの角度
//   distance: 注視点からの距離 [km]
class OrbitCamera {
public:
    void reset(glm::vec3 target, float distance);
    void rotate(float dYawDegrees, float dPitchDegrees);
    void pan(float dxPixels, float dyPixels, float viewportHeightPixels);  // 画面上の移動を地面上の移動にする
    void zoom(float steps);                                                // 正で近づく

    glm::vec3 position() const;
    glm::mat4 viewProjection(float aspect) const;

private:
    glm::vec3 target_{0.0f};
    float yaw_ = -90.0f;
    float pitch_ = 50.0f;
    float distance_ = 50.0f;
    static constexpr float kFovYDegrees = 45.0f;
};
