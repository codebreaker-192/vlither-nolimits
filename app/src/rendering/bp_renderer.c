#include "bp_renderer.h"
#include <stdlib.h>
#include <string.h>

static void bp_renderer_record_cmd(bp_renderer* r, uint32_t idx, bool solid) {
  if (r->num_cmds > 0 && r->cmds[r->num_cmds - 1].solid == solid) {
    r->cmds[r->num_cmds - 1].count++;
    return;
  }
  if (r->num_cmds >= r->max_cmds) {
    int next_cap = r->max_cmds * 2;
    bp_draw_cmd* next = realloc(r->cmds, (size_t)next_cap * sizeof(bp_draw_cmd));
    if (!next) return;
    r->cmds = next;
    r->max_cmds = next_cap;
  }
  r->cmds[r->num_cmds++] = (bp_draw_cmd){
      .start = idx,
      .count = 1,
      .solid = solid,
  };
}

static VkPipeline create_bp_pipeline(
    tcontext* ctx, VkPipelineLayout layout, VkRenderPass pass,
    const char* vs_path, const char* fs_path,
    const VkPipelineVertexInputStateCreateInfo* vertex_input) {
  VkShaderModule vertex_shader = tcontext_create_shader(ctx, vs_path);
  VkShaderModule fragment_shader = tcontext_create_shader(ctx, fs_path);

  VkPipeline pipeline = VK_NULL_HANDLE;
  vkCreateGraphicsPipelines(
      ctx->device, ctx->pipeline_cache, 1,
      &(VkGraphicsPipelineCreateInfo){
          .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
          .pNext = NULL,
          .flags = 0,
          .stageCount = 2,
          .pStages =
              (VkPipelineShaderStageCreateInfo[]){
                  {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                   .pNext = NULL,
                   .flags = 0,
                   .stage = VK_SHADER_STAGE_VERTEX_BIT,
                   .module = vertex_shader,
                   .pName = "main",
                   .pSpecializationInfo = NULL},
                  {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                   .pNext = NULL,
                   .flags = 0,
                   .stage = VK_SHADER_STAGE_FRAGMENT_BIT,
                   .module = fragment_shader,
                   .pName = "main",
                   .pSpecializationInfo = NULL}},
          .pVertexInputState = vertex_input,
          .pInputAssemblyState =
              &(VkPipelineInputAssemblyStateCreateInfo){
                  .sType =
                      VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
                  .pNext = NULL,
                  .flags = 0,
                  .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP,
                  .primitiveRestartEnable = VK_FALSE},
          .pTessellationState = NULL,
          .pViewportState =
              &(VkPipelineViewportStateCreateInfo){
                  .sType =
                      VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
                  .pNext = NULL,
                  .flags = 0,
                  .viewportCount = 1,
                  .scissorCount = 1},
          .pRasterizationState =
              &(VkPipelineRasterizationStateCreateInfo){
                  .sType =
                      VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
                  .pNext = NULL,
                  .flags = 0,
                  .depthClampEnable = VK_FALSE,
                  .rasterizerDiscardEnable = VK_FALSE,
                  .polygonMode = VK_POLYGON_MODE_FILL,
                  .cullMode = VK_CULL_MODE_NONE,
                  .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,
                  .depthBiasEnable = VK_FALSE,
                  .depthBiasConstantFactor = 0.0f,
                  .depthBiasClamp = 0.0f,
                  .depthBiasSlopeFactor = 0.0f,
                  .lineWidth = 1.0f},
          .pMultisampleState =
              &(VkPipelineMultisampleStateCreateInfo){
                  .sType =
                      VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
                  .pNext = NULL,
                  .flags = 0,
                  .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
                  .sampleShadingEnable = VK_FALSE,
                  .minSampleShading = 0.0f,
                  .pSampleMask = NULL,
                  .alphaToCoverageEnable = VK_FALSE,
                  .alphaToOneEnable = VK_FALSE},
          .pDepthStencilState =
              &(VkPipelineDepthStencilStateCreateInfo){
                  .sType =
                      VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
                  .pNext = NULL,
                  .flags = 0,
                  .depthTestEnable = VK_FALSE,
              },
          .pColorBlendState =
              &(VkPipelineColorBlendStateCreateInfo){
                  .sType =
                      VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
                  .pNext = NULL,
                  .flags = 0,
                  .logicOpEnable = VK_FALSE,
                  .logicOp = VK_LOGIC_OP_COPY,
                  .attachmentCount = 1,
                  .pAttachments =
                      &(VkPipelineColorBlendAttachmentState){
                          .blendEnable = VK_TRUE,
                          .srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA,
                          .dstColorBlendFactor =
                              VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
                          .colorBlendOp = VK_BLEND_OP_ADD,
                          .srcAlphaBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA,
                          .dstAlphaBlendFactor =
                              VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
                          .alphaBlendOp = VK_BLEND_OP_ADD,
                          .colorWriteMask = VK_COLOR_COMPONENT_R_BIT |
                                            VK_COLOR_COMPONENT_G_BIT |
                                            VK_COLOR_COMPONENT_B_BIT |
                                            VK_COLOR_COMPONENT_A_BIT},
                  .blendConstants = {0.0f, 0.0f, 0.0f, 0.0f}},
          .pDynamicState =
              &(VkPipelineDynamicStateCreateInfo){
                  .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
                  .pNext = NULL,
                  .flags = 0,
                  .dynamicStateCount = 2,
                  .pDynamicStates =
                      (VkDynamicState[]){VK_DYNAMIC_STATE_VIEWPORT,
                                         VK_DYNAMIC_STATE_SCISSOR}},
          .layout = layout,
          .renderPass = pass,
          .subpass = 0,
          .basePipelineHandle = VK_NULL_HANDLE,
          .basePipelineIndex = 0},
      NULL, &pipeline);

  if (vertex_shader != VK_NULL_HANDLE)
    vkDestroyShaderModule(ctx->device, vertex_shader, NULL);
  if (fragment_shader != VK_NULL_HANDLE)
    vkDestroyShaderModule(ctx->device, fragment_shader, NULL);

  return pipeline;
}

bp_renderer* bp_renderer_create(tcontext* ctx, int max_instances,
                                VkPipelineLayout layout, VkRenderPass pass) {
  bp_renderer* r = calloc(1, sizeof(bp_renderer));

  VkPipelineVertexInputStateCreateInfo textured_input = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
      .vertexBindingDescriptionCount = 2,
      .pVertexBindingDescriptions =
          (VkVertexInputBindingDescription[]){
              {.binding = 0,
               .stride = 2 * sizeof(float),
               .inputRate = VK_VERTEX_INPUT_RATE_VERTEX},
              {.binding = 1,
               .stride = sizeof(bp_instance),
               .inputRate = VK_VERTEX_INPUT_RATE_INSTANCE},
          },
      .vertexAttributeDescriptionCount = 6,
      .pVertexAttributeDescriptions =
          (VkVertexInputAttributeDescription[]){
              {.location = 0,
               .binding = 0,
               .format = VK_FORMAT_R32G32_SFLOAT,
               .offset = 0},
              {.location = 1,
               .binding = 1,
               .format = VK_FORMAT_R32G32B32A32_SFLOAT,
               .offset = 0},
              {.location = 2,
               .binding = 1,
               .format = VK_FORMAT_R32G32B32A32_SFLOAT,
               .offset = offsetof(bp_instance, uv_rect)},
              {.location = 3,
               .binding = 1,
               .format = VK_FORMAT_R32G32B32A32_SFLOAT,
               .offset = offsetof(bp_instance, color)},
              {.location = 4,
               .binding = 1,
               .format = VK_FORMAT_R32G32B32A32_SFLOAT,
               .offset = offsetof(bp_instance, size)},
              {.location = 5,
               .binding = 1,
               .format = VK_FORMAT_R32_SFLOAT,
               .offset = offsetof(bp_instance, tex)}}};

  VkPipelineVertexInputStateCreateInfo solid_input = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
      .vertexBindingDescriptionCount = 2,
      .pVertexBindingDescriptions =
          (VkVertexInputBindingDescription[]){
              {.binding = 0,
               .stride = 2 * sizeof(float),
               .inputRate = VK_VERTEX_INPUT_RATE_VERTEX},
              {.binding = 1,
               .stride = sizeof(bp_solid_instance),
               .inputRate = VK_VERTEX_INPUT_RATE_INSTANCE},
          },
      .vertexAttributeDescriptionCount = 3,
      .pVertexAttributeDescriptions =
          (VkVertexInputAttributeDescription[]){
              {.location = 0,
               .binding = 0,
               .format = VK_FORMAT_R32G32_SFLOAT,
               .offset = 0},
              {.location = 1,
               .binding = 1,
               .format = VK_FORMAT_R32G32B32_SFLOAT,
               .offset = offsetof(bp_solid_instance, circ)},
              {.location = 2,
               .binding = 1,
               .format = VK_FORMAT_R32G32B32A32_SFLOAT,
               .offset = offsetof(bp_solid_instance, color)}}};

  r->pipeline = create_bp_pipeline(ctx, layout, pass,
                                   "app/res/shaders/bin/bpv.spv",
                                   "app/res/shaders/bin/bpf.spv",
                                   &textured_input);
  r->solid_pipeline = create_bp_pipeline(ctx, layout, pass,
                                         "app/res/shaders/bin/bpsv.spv",
                                         "app/res/shaders/bin/bpsf.spv",
                                         &solid_input);

  r->instance_buffer =
      tdbuffer_create(ctx, NULL, max_instances * sizeof(bp_instance),
                      VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
  r->solid_instance_buffer =
      tdbuffer_create(ctx, NULL, max_instances * sizeof(bp_solid_instance),
                      VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
  r->instances = malloc((size_t)max_instances * sizeof(bp_instance));
  r->solid_instances =
      malloc((size_t)max_instances * sizeof(bp_solid_instance));
  r->max_cmds = 256;
  r->cmds = malloc((size_t)r->max_cmds * sizeof(bp_draw_cmd));
  r->max_instances = max_instances;
  r->num_instances = 0;
  r->num_solid_instances = 0;
  r->num_cmds = 0;

  return r;
}

void bp_renderer_push(bp_renderer* r, const bp_instance* instance) {
  if (r->num_instances >= r->max_instances) return;
  uint32_t idx = (uint32_t)r->num_instances++;
  r->instances[idx] = *instance;
  bp_renderer_record_cmd(r, idx, false);
}

void bp_renderer_push_solid(bp_renderer* r, const bp_solid_instance* instance) {
  if (r->num_solid_instances >= r->max_instances) return;
  uint32_t idx = (uint32_t)r->num_solid_instances++;
  r->solid_instances[idx] = *instance;
  bp_renderer_record_cmd(r, idx, true);
}

void bp_renderer_clear(bp_renderer* r) {
  r->num_instances = 0;
  r->num_solid_instances = 0;
  r->num_cmds = 0;
}

void bp_renderer_render(bp_renderer* r, tcontext* ctx) {
  if (r->num_cmds == 0) return;

  tcontext_frame* fr = ctx->frames + ctx->current_frame;
  if (r->num_instances > 0) {
    memcpy(r->instance_buffer[ctx->current_frame].data, r->instances,
           (size_t)r->num_instances * sizeof(bp_instance));
  }
  if (r->num_solid_instances > 0) {
    memcpy(r->solid_instance_buffer[ctx->current_frame].data,
           r->solid_instances,
           (size_t)r->num_solid_instances * sizeof(bp_solid_instance));
  }

  int last_solid = -1;
  for (int i = 0; i < r->num_cmds; i++) {
    const bp_draw_cmd* cmd = &r->cmds[i];
    int is_solid = cmd->solid ? 1 : 0;
    if (is_solid != last_solid) {
      if (is_solid) {
        vkCmdBindPipeline(fr->cmd, VK_PIPELINE_BIND_POINT_GRAPHICS,
                          r->solid_pipeline);
        vkCmdBindVertexBuffers(
            fr->cmd, 1, 1,
            &r->solid_instance_buffer[ctx->current_frame].handle,
            (VkDeviceSize[]){0});
      } else {
        vkCmdBindPipeline(fr->cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, r->pipeline);
        vkCmdBindVertexBuffers(
            fr->cmd, 1, 1, &r->instance_buffer[ctx->current_frame].handle,
            (VkDeviceSize[]){0});
      }
      last_solid = is_solid;
    }
    ctx->draw_calls++;
    vkCmdDraw(fr->cmd, 4, cmd->count, 0, cmd->start);
  }
}

void bp_renderer_destroy(bp_renderer* r, tcontext* ctx) {
  free(r->cmds);
  free(r->solid_instances);
  free(r->instances);
  tdbuffer_destroy(ctx, r->solid_instance_buffer);
  tdbuffer_destroy(ctx, r->instance_buffer);
  vkDestroyPipeline(ctx->device, r->solid_pipeline, NULL);
  vkDestroyPipeline(ctx->device, r->pipeline, NULL);
  free(r);
}
