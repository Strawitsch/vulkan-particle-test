#version 450
// Вершинный шейдер частиц (POINT LIST).
// Паттерн FLYWEIGHT: общие данные типа уже "запечены" в цвет/размер на CPU.

layout(location = 0) in vec3 inPos;
layout(location = 1) in vec4 inColor;
layout(location = 2) in float inSize;

layout(location = 0) out vec4 outColor;

layout(set = 0, binding = 0) uniform SceneUBO {
    mat4 viewProj;
    vec4 cursor;      // xyz — позиция курсора, w — время
    vec2 resolution;
    vec2 params;      // x — baseSize scale, y — unused
} scene;

void main() {
    gl_Position = scene.viewProj * vec4(inPos, 1.0);
    // Размер точки зависит от глубины (перспектива) и базового размера.
    float dist = max(0.1, abs(gl_Position.w));
    gl_PointSize = clamp(inSize * scene.params.x / dist * 60.0, 1.0, 64.0);
    outColor = inColor;
}
