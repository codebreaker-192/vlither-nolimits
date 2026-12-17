#version 450
layout(location = 0) in vec2 uv;
layout(location = 2) in vec4 color;
layout(location = 0) out vec4 outColor;
void main() {
  vec2 p = uv * 2.0 - 1.0;
  float d2 = dot(p, p);
  if (d2 > 0.64) discard;
  float v = (1.0 - d2 * 1.5625) * 0.35;
  outColor = vec4(color.rgb, color.a * v);
}
