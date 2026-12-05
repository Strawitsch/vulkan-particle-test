#version 450
// Вершинный шейдер для сетки/гизмо (линии). Простой transform + цвет.

layout(location = 0) in vec3 inPos;
layout(location = 1) in vec4 inColor;
layout(location = 0) out vec4 outColor;

layout(set = 0, binding = 0) uniform SceneUBO {
    mat4 viewProj;
    vec4 cursor;
    vec2 resolution;
    vec2 params;
} scene;

void main() {
    gl_Position = scene.viewProj * vec4(inPos, 1.0);
    outColor = inColor;
}
