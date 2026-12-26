#include "viewport.h"

#include "../user.h"

void ui_viewport_init(tenv* env) {
  tuser_data* usr = env->usr;
  tcontext* ctx = env->ctx;

  usr->viewport_widget.scene = malloc(ctx->fif_capacity * sizeof(VkDescriptorSet));
  for (int i = 0; i < ctx->fif_capacity; i++)
    usr->viewport_widget.scene[i] = igImplVulkan_AddTexture(
        usr->r->linear_sampler, usr->r->images[i].color_view_alpha,
        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

  usr->r->ui_atlas_tex =
      create_mipmap_texture(ctx, "app/res/textures/tex_ui_atlas.png");
  usr->viewport_widget.ui_atlas =
      usr->r->ui_atlas_tex
          ? igImplVulkan_AddTexture(usr->r->linear_sampler,
                                    usr->r->ui_atlas_tex->view,
                                    VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL)
          : VK_NULL_HANDLE;
}

void ui_viewport(tenv* env) {
  tuser_data* usr = env->usr;
  tcontext* ctx = env->ctx;

  if (usr->gdata.curr_screen != PLAYING &&
      usr->gdata.curr_screen != SKIN_EDITOR) return;


  
  ImDrawList_AddImage(
      igGetBackgroundDrawList(igGetMainViewport()),
      (ImTextureRef){
          NULL, (ImTextureID)usr->viewport_widget.scene[ctx->current_frame]},
      (ImVec2){}, (ImVec2){env->wnd->size[0], env->wnd->size[1]},
      (ImVec2){0, 0}, (ImVec2){1, 1}, igGetColorU32_Vec4((ImVec4){1, 1, 1, 1}));
}

void ui_viewport_resize(tenv* env) {
  tuser_data* usr = env->usr;
  tcontext* ctx = env->ctx;
  float scale = usr->usrs.render_scale;
  if (scale < 0.35f || scale > 1.00f) scale = 1.00f;
  ivec2 scaled_size = {(int)(ctx->size[0] * scale), (int)(ctx->size[1] * scale)};
  if (scaled_size[0] < 1) scaled_size[0] = 1;
  if (scaled_size[1] < 1) scaled_size[1] = 1;
  renderer_resize(usr->r, ctx, scaled_size);
  // Update the existing descriptor sets in place: freeing and reallocating
  // them on every slider step fragmented the pool and crashed the Mali
  // driver inside ImGui_ImplVulkan_AddTexture.
  for (int i = 0; i < ctx->fif_capacity; i++) {
    vkUpdateDescriptorSets(
        ctx->device, 1,
        &(VkWriteDescriptorSet){
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstSet = usr->viewport_widget.scene[i],
            .dstBinding = 0,
            .descriptorCount = 1,
            .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
            .pImageInfo =
                &(VkDescriptorImageInfo){
                    usr->r->linear_sampler, usr->r->images[i].color_view_alpha,
                    VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}},
        0, NULL);
  }}


void ui_viewport_destroy(tenv* env) {
  tuser_data* usr = env->usr;
  free(usr->viewport_widget.scene);
}