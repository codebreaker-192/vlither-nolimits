#ifndef TCONTEXT_H
#define TCONTEXT_H

#include <stdbool.h>
#include <stdint.h>
#include <vulkan/vulkan.h>
#ifdef __ANDROID__
#include <vulkan/vulkan_android.h>
#endif

#include "../external/vma/vma.h"
#include "../framework/twindow.h"

typedef struct tcontext_frame {
  VkSemaphore present_complete;
  VkFence wait_fence;
  VkCommandBuffer cmd;
  bool frame_waited;
} tcontext_frame;

typedef struct _tcontext_swapchain_frame {
  VkImage image;
  VkImageView image_view;
  VkFramebuffer framebuffer;
} _tcontext_swapchain_frame;

typedef struct tcontext {
  twindow* window;
  VkInstance instance;
  VkSurfaceKHR surface;
  VkPhysicalDevice ph_device;
  VkDevice device;
  VkQueue queue;
  VkSwapchainKHR old_swapchain;
  VkSwapchainKHR swapchain;
  // Optional hook called after the render submit but before presentation.
  void (*pre_present_hook)(void* data);
  void* pre_present_userdata;
  VkDescriptorPool descriptor_pool;
  VkPipelineCache pipeline_cache;

  int fif;
  int fif_capacity;
  int current_frame;
  bool image_acquired;
  bool swapchain_ok;
  bool swapchain_suboptimal;
  bool astc_decode_mode;
  void (*renderpass_changed_hook)(void* data);
  void* renderpass_changed_userdata;
  VkCommandPool cmd_pool;
  tcontext_frame* frames;
  VkSemaphore* render_completes;
  VkCommandBuffer transfer_cmd;
  VkFence transfer_fence;

  uint32_t image_count;
  uint32_t current_image;
  uint32_t min_image_count;
  _tcontext_swapchain_frame* swapchain_frames;
  VkRenderPass renderpass;

  VmaAllocator allocator;

  uint32_t gpu_vendor;
  uint32_t queue_family;
  VkSurfaceFormatKHR surface_format;
  int present_count;
  int draw_calls;
  ivec2 size;
  // Size of the swapchain images. Differs from size when the app is
  // pre-rotated into the panel's native orientation.
  ivec2 swapchain_size;
  bool pre_rotated;
  int pre_rotate_degrees;  // 0, 90, 180 or 270
} tcontext;

VkShaderModule tcontext_create_shader(tcontext* context, const char* filename);

tcontext* tcontext_create(twindow* window, int fif);
void tcontext_resize(tcontext* context, const ivec2 size);
bool tcontext_recreate_surface(tcontext* context, twindow* window);
bool tcontext_begin(tcontext* context);
// Waits for the current slot's fence. Called before sampling input so the
// wait does not age the touch; tcontext_begin() then reuses the result.
bool tcontext_wait_frame(tcontext* context);
bool tcontext_acquire_image(tcontext* context);
void tcontext_discard_image(tcontext* context);
void tcontext_clear(tcontext* context, const vec4 clear_color);
void tcontext_end(tcontext* context);
void tcontext_wait_idle(tcontext* context);
void tcontext_set_fif(tcontext* context, int fif);
void tcontext_destroy(tcontext* context);

#endif
