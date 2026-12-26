import modules.common;

struct vs_input {
  [[vk::location(0)]] float2 pos;
  [[vk::location(1)]] float4 circ;
  [[vk::location(2)]] float4 uv;
  [[vk::location(3)]] float4 color;
  [[vk::location(4)]] float4 size;
  [[vk::location(5)]] float tex;
};

struct vs_output {
  float4 clipspace : SV_Position;
  [[vk::location(0)]] float2 uv;
  [[vk::location(1)]] float2 uv2;
  [[vk::location(2)]] float4 color;
  [[vk::location(3)]] float mask;
  [[vk::location(4)]] float tex;
};

[[vk::binding(0, 0)]] ConstantBuffer<Global> global;
[[vk::binding(1, 0)]] Sampler2D tex_atlas;
[[vk::binding(4, 0)]] Sampler2D tex_sprites;

vs_output vs_main(vs_input input) {
  vs_output output;

  float2 size = input.size.xy;
  float mask = 0.0;
  if (size.x <= 0.0 || size.y <= 0.0) {
    size = float2(input.circ.z, input.circ.z);
    mask = 1.0;
  }

  float2 p = (input.pos - 0.5) * (size + EDGE_SOFTNESS);

  float s = sin(input.circ.w);
  float c = cos(input.circ.w);

  float2 r = float2(p.x * c - p.y * s, p.x * s + p.y * c) + 0.5 * (size + EDGE_SOFTNESS * 0.5);

  float2 hv = global.viewport * 0.5;
  float2 wp = r + input.circ.xy;
  float2 o = (wp - hv) / hv;

  output.clipspace = float4(o, 1);
  output.uv = input.pos;
  output.uv2 = input.uv.xy + input.pos * input.uv.zw;
  output.color = input.color;
  output.mask = mask;
  output.tex = input.tex;

  return output;
}

float4 fs_main(vs_output input) {
  float4 c = input.tex > 0.5 ? tex_sprites.Sample(input.uv2).rgba : tex_atlas.Sample(input.uv2).rgba;
  float a = 1.0;
  if (input.mask > 0.5) {
    float d = length(2 * input.uv - 1);
    float p = length(float2(ddx(d), ddy(d)));
    a = smoothstep(0.0, EDGE_SOFTNESS, (1 - d) / p);
  }
  return input.color * float4(c.rgb, a * c.a);
}