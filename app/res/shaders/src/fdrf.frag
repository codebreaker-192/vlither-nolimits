#version 450
layout(location = 0) in vec2 uv;
layout(location = 1) in vec4 color;
layout(location = 3) in float flicker;
layout(location = 0) out vec4 outColor;
void main() {
  vec2 p = uv * 2.0 - 1.0;
  float d2 = dot(p, p);
  if (d2 > 0.25 || d2 < 0.09) discard;
  outColor = vec4(mix(color.rgb, vec3(1.0), flicker * 0.5), color.a);
}
