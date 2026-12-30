#version 450

layout(location = 0) in vec2 pos;
layout(location = 1) in vec3 circ;   // x, y, diameter
layout(location = 2) in vec4 color;  // r, g, b, a

layout(location = 0) out vec2 outUv;
layout(location = 1) out vec4 outColor;

layout(binding = 0, set = 0) uniform Global {
  vec2 viewport;
} global;

const float EDGE_SOFTNESS = 2.0;

void main() {
  vec2 p = (pos - 0.5) * (circ.z + EDGE_SOFTNESS) +
           0.5 * (circ.z + EDGE_SOFTNESS * 0.5);
  vec2 hv = global.viewport * 0.5;
  vec2 o = ((p + circ.xy) - hv) / hv;
  gl_Position = vec4(o, 1.0, 1.0);
  outUv = pos;
  outColor = color;
}
