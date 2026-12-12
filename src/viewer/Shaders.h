#pragma once

// ビューアのシェーダー（GLSL 3.30）。実行時にファイルを探さなくてよいように、文字列として持つ。
namespace shaders {

// 頂点ごとに位置・法線・色・テクスチャ座標を受け取り、ワールド座標のまま次へ渡す。
inline constexpr const char* kVertex = R"(#version 330 core
layout(location = 0) in vec3 inPos;     // ワールド座標 [km]（z が上）
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec3 inColor;
layout(location = 3) in vec2 inUv;

uniform mat4 viewProj;  // ワールド → クリップ座標

out vec3 fragPos;
out vec3 fragNormal;
out vec3 fragColor;
out vec2 fragUv;

void main() {
    fragPos = inPos;
    fragNormal = inNormal;
    fragColor = inColor;
    fragUv = inUv;
    gl_Position = viewProj * vec4(inPos, 1.0);
}
)";

// 平行光源 1 つの Phong の照明（環境光 + 拡散反射 + 鏡面反射）。
// 地面は人口のテクスチャ、それ以外は頂点の色を地の色にする。
inline constexpr const char* kFragment = R"(#version 330 core
in vec3 fragPos;
in vec3 fragNormal;
in vec3 fragColor;
in vec2 fragUv;

uniform vec3 lightDir;   // 光の来る向き（正規化済み、ワールド座標）
uniform vec3 cameraPos;  // カメラの位置（ワールド座標）
uniform bool useTexture;
uniform sampler2D populationTexture;

out vec4 outColor;

void main() {
    vec3 base = useTexture ? texture(populationTexture, fragUv).rgb : fragColor;
    vec3 n = normalize(fragNormal);
    vec3 v = normalize(cameraPos - fragPos);
    vec3 h = normalize(lightDir + v);
    float ambient = 0.35;
    float diffuse = 0.65 * max(dot(n, lightDir), 0.0);
    float specular = 0.15 * pow(max(dot(n, h), 0.0), 32.0);
    outColor = vec4(base * (ambient + diffuse) + vec3(specular), 1.0);
}
)";

}  // namespace shaders
