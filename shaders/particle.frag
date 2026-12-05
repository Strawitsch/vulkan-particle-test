#version 450
// Фрагментный шейдер: мягкая круглая "частица" со свечением.

layout(location = 0) in vec4 inColor;
layout(location = 0) out vec4 outColor;

void main() {
    // Координаты внутри точки gl_PointCoord [0..1]
    vec2 uv = gl_PointCoord * 2.0 - 1.0;
    float d = length(uv);
    if (d > 1.0) discard;
    float alpha = smoothstep(1.0, 0.0, d);
    float glow  = exp(-d * 3.0);
    vec3 rgb = inColor.rgb * (alpha * 0.6 + glow);
    outColor = vec4(rgb, inColor.a * alpha);
}
