#ifndef IMGUI_SETUP_H
#define IMGUI_SETUP_H

#include <thermite.h>

void imgui_init(tenv* env);
void imgui_recreate_pipeline(tenv* env);
void imgui_prerender(tenv* env);
void imgui_render(tenv* env, VkCommandBuffer cmd);
void imgui_destroy();

#endif