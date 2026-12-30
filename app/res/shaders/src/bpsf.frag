#version 450

layout(location = 0) in vec2 uv;
layout(location = 1) in vec4 color;

layout(location = 0) out vec4 outColor;

const float EDGE_SOFTNESS = 2.0;

void main() {
  float d = length(2.0 * uv - 1.0);
  float p = length(vec2(dFdx(d), dFdy(d)));
  float a = smoothstep(0.0, EDGE_SOFTNESS, (1.0 - d) / p);
  outColor = vec4(color.rgb, color.a * a);
}
