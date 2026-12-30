#ifndef BP_RENDERER_H
#define BP_RENDERER_H

#include <stdbool.h>
#include <stdint.h>
#include <thermite.h>

typedef struct bp_instance {
  vec4s circle;
  vec4s uv_rect;
  vec4s color;
  vec4s size;
  float tex;
} bp_instance;

typedef struct bp_solid_instance {
  vec3s circ;   // x, y, diameter
  vec4s color;  // r, g, b, a
} bp_solid_instance;

typedef struct bp_draw_cmd {
  uint32_t start;
  uint32_t count;
  bool solid;
} bp_draw_cmd;

typedef struct bp_renderer {
  VkPipeline pipeline;
  VkPipeline solid_pipeline;
  tdbuffer* instance_buffer;
  tdbuffer* solid_instance_buffer;
  bp_instance* instances;
  bp_solid_instance* solid_instances;
  bp_draw_cmd* cmds;
  int max_instances;
  int num_instances;
  int num_solid_instances;
  int num_cmds;
  int max_cmds;
} bp_renderer;

bp_renderer* bp_renderer_create(tcontext* ctx, int max_instances,
                                VkPipelineLayout layout, VkRenderPass pass);
void bp_renderer_push(bp_renderer* r, const bp_instance* instance);
void bp_renderer_push_solid(bp_renderer* r, const bp_solid_instance* instance);
void bp_renderer_clear(bp_renderer* r);
void bp_renderer_render(bp_renderer* r, tcontext* ctx);
void bp_renderer_destroy(bp_renderer* r, tcontext* ctx);

#endif
