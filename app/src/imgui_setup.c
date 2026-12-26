#include "imgui_setup.h"

#define CIMGUI_DEFINE_ENUMS_AND_STRUCTS

#include "cimgui/cimgui.h"
#include "cimgui/cimgui_impl.h"

#include "user.h"

static ImFont* add_font_from_asset(ImFontAtlas* atlas, const char* path,
                                   float size_pixels, ImFontConfig* cfg,
                                   const ImWchar* glyph_ranges) {
  size_t sz = 0;
  void* data = tload_file(path, &sz);
  if (!data) {
    return NULL;
  }
  void* imgui_buf = igMemAlloc(sz);
  memcpy(imgui_buf, data, sz);
  tfree_file(data);
  if (cfg) {
    cfg->FontDataOwnedByAtlas = true;
  }
  return ImFontAtlas_AddFontFromMemoryTTF(atlas, imgui_buf, (int)sz,
                                          size_pixels, cfg, glyph_ranges);
}

void imgui_init(tenv* env) {
  tuser_data* usr = env->usr;

  igCreateContext(NULL);
  igImplVulkan_Init(&(ImGui_ImplVulkan_InitInfo){
      .ApiVersion = VK_API_VERSION_1_0,
      .Instance = env->ctx->instance,
      .PhysicalDevice = env->ctx->ph_device,
      .Device = env->ctx->device,
      .QueueFamily = env->ctx->queue_family,
      .Queue = env->ctx->queue,
      .DescriptorPool = env->ctx->descriptor_pool,
      .DescriptorPoolSize = 0,
      .MinImageCount = env->ctx->min_image_count,
      .ImageCount = env->ctx->fif_capacity,
      .PipelineCache = env->ctx->pipeline_cache,
      .PipelineInfoMain = {.RenderPass = env->ctx->renderpass,
                           .Subpass = 0,
                           .MSAASamples = VK_SAMPLE_COUNT_1_BIT},
      .UseDynamicRendering = false});
  ImGuiIO* io = igGetIO_Nil();
  // io->MouseDrawCursor = true;

  for (int i = 0; i < NUM_FONT_SIZES; i++) {
    ImFontConfig icons_config = {.FontDataOwnedByAtlas = true,
                                 .OversampleH = 0,
                                 .OversampleV = 0,
                                 .GlyphMaxAdvanceX = FLT_MAX,
                                 .RasterizerDensity = 1,
                                 .RasterizerMultiply = 1,
                                 .EllipsisChar = 0,
                                 .MergeMode = true,
                                 .GlyphOffset = (ImVec2){0, 2 + i},
                                 .GlyphMinAdvanceX = 26.0f + i * 6};

    usr->imgui_data.mono_font[i] = add_font_from_asset(
        io->Fonts, "app/res/fonts/mono_regular.ttf", 22 + i * 4, NULL, NULL);

    add_font_from_asset(
        io->Fonts, "app/res/fonts/iconfont.ttf", 22 + i * 4, &icons_config,
        (const ImWchar[]){0xe900, 0xeaea, 0});

    usr->imgui_data.regular_font[i] = add_font_from_asset(
        io->Fonts, "app/res/fonts/regular_regular.ttf", 22 + i * 4, NULL, NULL);

    add_font_from_asset(
        io->Fonts, "app/res/fonts/iconfont.ttf", 22 + i * 4, &icons_config,
        (const ImWchar[]){0xe900, 0xeaea, 0});

    usr->imgui_data.mono_font_bold[i] = add_font_from_asset(
        io->Fonts, "app/res/fonts/mono_bold.ttf", 22 + i * 4, NULL, NULL);

    add_font_from_asset(io->Fonts, "app/res/fonts/iconfont.ttf",
                                   22 + i * 4, &icons_config,
                                   (const ImWchar[]){0xe900, 0xeaea, 0});

    usr->imgui_data.regular_font_bold[i] = add_font_from_asset(
        io->Fonts, "app/res/fonts/regular_bold.ttf", 22 + i * 4, NULL, NULL);

    add_font_from_asset(io->Fonts, "app/res/fonts/iconfont.ttf",
                                   22 + i * 4, &icons_config,
                                   (const ImWchar[]){0xe900, 0xeaea, 0});
  }
  
  io->ConfigFlags |= ImGuiConfigFlags_DockingEnable;
  io->IniFilename = NULL;

  ImGuiStyle* style = igGetStyle();
  style->DockingNodeHasCloseButton = false;
  style->WindowMenuButtonPosition = ImGuiDir_None;
  style->TabCloseButtonMinWidthUnselected = -1;
  style->WindowBorderSize = style->FrameBorderSize = style->ChildBorderSize =
      style->PopupBorderSize = style->TabBorderSize = 1;
  style->FramePadding = (ImVec2){8, 8};
  style->ItemSpacing = (ImVec2){4, 4};
  style->ItemInnerSpacing = (ImVec2){4, 4};
  style->WindowPadding = (ImVec2){4, 4};
  style->GrabMinSize = 18;
  style->FrameRounding = style->TabRounding = style->ChildRounding =
      style->GrabRounding = style->PopupRounding = style->ScrollbarRounding =
          style->WindowRounding = style->TreeLinesRounding = 3;
  style->ScrollbarSize = 10;
  style->DockingSeparatorSize = 1;
  style->ScrollbarPadding = 1;
  style->CellPadding.x = 2;

  igStyleColorsDark(style);
  style->Colors[ImGuiCol_Text] = (ImVec4){0.89f, 0.89f, 0.89f, 1.00f};
  style->Colors[ImGuiCol_WindowBg] = style->Colors[ImGuiCol_PopupBg] =
      (ImVec4){0.20f, 0.20f, 0.20f, 1.00f};
  style->Colors[ImGuiCol_Border] = (ImVec4){0.00f, 0.00f, 0.00f, 1.00f};
  style->Colors[ImGuiCol_BorderShadow] = (ImVec4){1.00f, 1.00f, 1.00f, 0.18f};
  style->Colors[ImGuiCol_FrameBg] = (ImVec4){0.16f, 0.16f, 0.16f, 1.00f};
  style->Colors[ImGuiCol_TitleBgActive] = (ImVec4){0.12f, 0.12f, 0.12f, 1.00f};
  style->Colors[ImGuiCol_Button] = (ImVec4){0.25f, 0.25f, 0.25f, 1.00f};
  style->Colors[ImGuiCol_ButtonHovered] = (ImVec4){0.31f, 0.31f, 0.31f, 1.00f};
  style->Colors[ImGuiCol_Header] = (ImVec4){0.25f, 0.25f, 0.25f, 1.00f};
  style->Colors[ImGuiCol_HeaderHovered] = (ImVec4){0.31f, 0.31f, 0.31f, 1.00f};
  style->Colors[ImGuiCol_TabHovered] = (ImVec4){0.31f, 0.31f, 0.31f, 1.00f};
  style->Colors[ImGuiCol_Tab] = (ImVec4){0.25f, 0.25f, 0.25f, 1.00f};
  style->Colors[ImGuiCol_TabSelected] = (ImVec4){0.31f, 0.31f, 0.31f, 1.00f};
  style->Colors[ImGuiCol_TabSelectedOverline] =
      (ImVec4){0.26f, 0.59f, 0.98f, 0.00f};
  style->Colors[ImGuiCol_TabDimmed] = (ImVec4){0.17f, 0.17f, 0.17f, 1.00f};
  style->Colors[ImGuiCol_TabDimmedSelected] =
      (ImVec4){0.23f, 0.23f, 0.23f, 1.00f};
  style->Colors[ImGuiCol_ModalWindowDimBg] = (ImVec4){0, 0, 0, 0.7f};
  style->Colors[ImGuiCol_FrameBgHovered] = (ImVec4){0.23f, 0.23f, 0.23f, 1.00f};
  style->Colors[ImGuiCol_FrameBgActive] = (ImVec4){0.12f, 0.12f, 0.12f, 1.00f};
  style->Colors[ImGuiCol_SliderGrab] = (ImVec4){0.31f, 0.31f, 0.31f, 1.00f};
  style->Colors[ImGuiCol_SliderGrabActive] =
      (ImVec4){0.31f, 0.31f, 0.31f, 1.00f};
  style->Colors[ImGuiCol_ButtonActive] = (ImVec4){0.14f, 0.14f, 0.14f, 1.00f};
  style->Colors[ImGuiCol_HeaderActive] = (ImVec4){0.14f, 0.14f, 0.14f, 1.00f};
}

void imgui_prerender(tenv* env) {
  igImplVulkan_NewFrame();
#ifdef VLITHER_GAMEACTIVITY
  // Native Android path: size and pointer input come straight from the
  // swapchain and the touch fingers.
  ImGuiIO* io = igGetIO_Nil();
  io->DisplaySize =
      (ImVec2){(float)env->ctx->size[0], (float)env->ctx->size[1]};
  io->DisplayFramebufferScale = (ImVec2){1, 1};
  tmouse* ms = env->ms;
  if (ms && ms->finger_count > 0) {
    ImGuiIO_AddMousePosEvent(io, ms->fingers[0].pos[0], ms->fingers[0].pos[1]);
    ImGuiIO_AddMouseButtonEvent(io, 0, true);
  } else {
    ImGuiIO_AddMouseButtonEvent(io, 0, false);
  }
#endif
  igNewFrame();
}

static ImVec2 _rotate_ui_point(ImVec2 p, ImVec2 logical, int degrees) {
  switch (degrees) {
    case 90: return (ImVec2){logical.y - p.y, p.x};
    case 180: return (ImVec2){logical.x - p.x, logical.y - p.y};
    case 270: return (ImVec2){p.y, logical.x - p.x};
    default: return p;
  }
}

// Rotate vertices and clip rects from logical to native coordinates.
static void _imgui_rotate_draw_data(ImDrawData* draw_data, ImVec2 logical,
                                   int degrees) {
  if (!draw_data || !draw_data->Valid || degrees == 0) return;
  for (int i = 0; i < draw_data->CmdListsCount; i++) {
    ImDrawList* list = draw_data->CmdLists.Data[i];
    for (int v = 0; v < list->VtxBuffer.Size; v++) {
      list->VtxBuffer.Data[v].pos =
          _rotate_ui_point(list->VtxBuffer.Data[v].pos, logical, degrees);
    }
    for (int c = 0; c < list->CmdBuffer.Size; c++) {
      ImDrawCmd* command = &list->CmdBuffer.Data[c];
      ImVec2 a = _rotate_ui_point(
          (ImVec2){command->ClipRect.x, command->ClipRect.y}, logical, degrees);
      ImVec2 b = _rotate_ui_point(
          (ImVec2){command->ClipRect.z, command->ClipRect.w}, logical, degrees);
      command->ClipRect = (ImVec4){a.x < b.x ? a.x : b.x,
                                   a.y < b.y ? a.y : b.y,
                                   a.x > b.x ? a.x : b.x,
                                   a.y > b.y ? a.y : b.y};
    }
  }
}

void imgui_render(tenv* env, VkCommandBuffer cmd) {
  ImDrawData* draw_data = igGetDrawData();
  if (!draw_data) return;

  ImVec2 saved_display = draw_data->DisplaySize;
  ImVec2 saved_scale = draw_data->FramebufferScale;
  if (env->ctx->pre_rotated && env->ctx->pre_rotate_degrees != 0) {
    // The whole UI (scene image + HUD) is rotated on the CPU into the panel's
    // native orientation, then the projection is told that native size.
    _imgui_rotate_draw_data(
        draw_data,
        (ImVec2){(float)env->ctx->size[0], (float)env->ctx->size[1]},
        env->ctx->pre_rotate_degrees);
    draw_data->DisplaySize =
        (ImVec2){(float)env->ctx->swapchain_size[0],
                 (float)env->ctx->swapchain_size[1]};
    draw_data->FramebufferScale = (ImVec2){1, 1};
  }

  igImplVulkan_RenderDrawData(draw_data, cmd, NULL);

  draw_data->DisplaySize = saved_display;
  draw_data->FramebufferScale = saved_scale;
}

void imgui_recreate_pipeline(tenv* env) {
  igImplVulkan_CreateMainPipeline(&(ImGui_ImplVulkan_PipelineInfo){
      .RenderPass = env->ctx->renderpass,
      .Subpass = 0,
      .MSAASamples = VK_SAMPLE_COUNT_1_BIT});
}

void imgui_destroy() {
  igImplVulkan_Shutdown();
  igDestroyContext(NULL);
}