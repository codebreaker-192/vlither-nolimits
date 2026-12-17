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

  usr->r->arrow_tex =
      create_mipmap_texture(ctx, "app/res/textures/arrow_right.png");
  usr->r->hotkey_bg_tex =
      create_mipmap_texture(ctx, "app/res/textures/hotkey_bg.png");
  usr->r->zoom_in_tex =
      create_mipmap_texture(ctx, "app/res/textures/zoom_in_plus.png");
  usr->r->zoom_out_tex =
      create_mipmap_texture(ctx, "app/res/textures/zoom_out_minus.png");
  usr->r->zoom_track_tex =
      create_mipmap_texture(ctx, "app/res/textures/zoom_bg_track.png");
  usr->r->zoom_knob_tex =
      create_mipmap_texture(ctx, "app/res/textures/zoom_knob.png");
  usr->r->zoom_bg_tex =
      create_mipmap_texture(ctx, "app/res/textures/zoom_bg_button.png");
  static const char* icon_paths[4] = {
      "app/res/textures/icon_assist.png", "app/res/textures/icon_bot.png",
      "app/res/textures/icon_restart.png", "app/res/textures/icon_quit.png"};
  for (int i = 0; i < 4; i++)
    usr->r->icon_tex[i] = create_mipmap_texture(ctx, icon_paths[i]);
  usr->r->joy_base_tex =
      create_mipmap_texture(ctx, "app/res/textures/new_joystick_base.png");
  usr->r->joy_knob_tex =
      create_mipmap_texture(ctx, "app/res/textures/joystick_knob.png");
  usr->viewport_widget.arrow = igImplVulkan_AddTexture(
      usr->r->linear_sampler, usr->r->arrow_tex->view,
      VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
  usr->viewport_widget.joy_base = igImplVulkan_AddTexture(
      usr->r->linear_sampler, usr->r->joy_base_tex->view,
      VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
  usr->viewport_widget.joy_knob = igImplVulkan_AddTexture(
      usr->r->linear_sampler, usr->r->joy_knob_tex->view,
      VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
  usr->r->boost_tex =
      create_mipmap_texture(ctx, "app/res/textures/boost_button.png");
  usr->viewport_widget.boost_btn = igImplVulkan_AddTexture(
      usr->r->linear_sampler, usr->r->boost_tex->view,
      VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
  usr->viewport_widget.hotkey_bg = igImplVulkan_AddTexture(
      usr->r->linear_sampler, usr->r->hotkey_bg_tex->view,
      VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
  usr->viewport_widget.icon_assist = igImplVulkan_AddTexture(
      usr->r->linear_sampler, usr->r->icon_tex[0]->view,
      VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
  usr->viewport_widget.icon_bot = igImplVulkan_AddTexture(
      usr->r->linear_sampler, usr->r->icon_tex[1]->view,
      VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
  usr->viewport_widget.icon_restart = igImplVulkan_AddTexture(
      usr->r->linear_sampler, usr->r->icon_tex[2]->view,
      VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
  usr->viewport_widget.icon_quit = igImplVulkan_AddTexture(
      usr->r->linear_sampler, usr->r->icon_tex[3]->view,
      VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
  usr->viewport_widget.zoom_in = igImplVulkan_AddTexture(
      usr->r->linear_sampler, usr->r->zoom_in_tex->view,
      VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
  usr->viewport_widget.zoom_out = igImplVulkan_AddTexture(
      usr->r->linear_sampler, usr->r->zoom_out_tex->view,
      VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
  usr->viewport_widget.zoom_track = igImplVulkan_AddTexture(
      usr->r->linear_sampler, usr->r->zoom_track_tex->view,
      VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
  usr->viewport_widget.zoom_knob = igImplVulkan_AddTexture(
      usr->r->linear_sampler, usr->r->zoom_knob_tex->view,
      VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
  usr->viewport_widget.zoom_bg = igImplVulkan_AddTexture(
      usr->r->linear_sampler, usr->r->zoom_bg_tex->view,
      VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
  // Server button icon: ASTC only, so keep the text fallback when the
  // platform cannot sample it.
  usr->r->globe_tex =
      create_mipmap_texture(ctx, "app/res/textures/globe_icon_bold.png");
  usr->viewport_widget.globe =
      usr->r->globe_tex
          ? igImplVulkan_AddTexture(usr->r->linear_sampler,
                                    usr->r->globe_tex->view,
                                    VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL)
          : VK_NULL_HANDLE;
}

void ui_viewport(tenv* env) {
  tuser_data* usr = env->usr;
  tcontext* ctx = env->ctx;

  // No game image behind menus/settings: the swapchain is cleared instead of
  // showing the last frame from a previous match or HUD editor session.
  if (usr->gdata.curr_screen != PLAYING) return;


  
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