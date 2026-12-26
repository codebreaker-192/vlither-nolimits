#include "tcontext.h"

#ifdef __ANDROID__
#include <android/log.h>
#include <android/native_window.h>
#include <vulkan/vulkan_android.h>
#if VLITHER_DEBUG_LOGS
#define VKLOG(...) \
  __android_log_print(ANDROID_LOG_INFO, "VlitherVK", __VA_ARGS__)
#else
#define VKLOG(...) ((void)0)
#endif
#else
#define VKLOG(...) ((void)0)
#endif


#include <string.h>
#include <time.h>

#include "../core/tenv.h"

// Frames are allocated once for this many slots; fif can change at runtime
// (it only selects how many of them rotate). 3 is the practical maximum for
// frames in flight on mobile/desktop; more slots only waste VRAM.
#define TCONTEXT_MAX_FIF 3

static void _tcontext_pre_present(tcontext* context) {
  if (context->pre_present_hook)
    context->pre_present_hook(context->pre_present_userdata);
}



static int _tcontext_transform_degrees(VkSurfaceTransformFlagBitsKHR transform) {
  switch (transform) {
    case VK_SURFACE_TRANSFORM_ROTATE_90_BIT_KHR: return 90;
    case VK_SURFACE_TRANSFORM_ROTATE_180_BIT_KHR: return 180;
    case VK_SURFACE_TRANSFORM_ROTATE_270_BIT_KHR: return 270;
    default: return 0;
  }
}

static bool _tcontext_refresh_surface_format(tcontext* context) {
  uint32_t format_count = 0;
  vkGetPhysicalDeviceSurfaceFormatsKHR(context->ph_device, context->surface,
                                       &format_count, NULL);
  if (format_count == 0) return false;
  VkSurfaceFormatKHR* formats = malloc(format_count * sizeof(*formats));
  if (!formats) return false;
  VkResult result = vkGetPhysicalDeviceSurfaceFormatsKHR(
      context->ph_device, context->surface, &format_count, formats);
  if (result != VK_SUCCESS) {
    free(formats);
    return false;
  }
  bool current_supported = false;
  for (uint32_t i = 0; i < format_count; i++) {
    if (formats[i].format == context->surface_format.format &&
        formats[i].colorSpace == context->surface_format.colorSpace) {
      current_supported = true;
      break;
    }
  }
  VkSurfaceFormatKHR selected = context->surface_format;
  if (!current_supported) {
    selected = formats[0];
    for (uint32_t i = 0; i < format_count; i++) {
      if (formats[i].colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR &&
          (formats[i].format == VK_FORMAT_R8G8B8A8_UNORM ||
           formats[i].format == VK_FORMAT_B8G8R8A8_UNORM)) {
        selected = formats[i];
        break;
      }
    }
  }
  free(formats);
  bool changed = selected.format != context->surface_format.format ||
                 selected.colorSpace != context->surface_format.colorSpace;
  if (changed) context->surface_format = selected;
  return changed;
}


void _tcontext_create_instance(tcontext* context) {
#ifdef VLITHER_GAMEACTIVITY
  uint32_t instance_ext_count = 2;
  const char* instance_ext_names[] = {VK_KHR_SURFACE_EXTENSION_NAME,
                                      VK_KHR_ANDROID_SURFACE_EXTENSION_NAME};

  // Validation layers are not shipped on every device: enable them only when
  // the loader actually exposes them (TEST-008), so a normal APK pays nothing.
  bool validation = false;
#if VLITHER_DEBUG_LOGS
  uint32_t layer_count = 0;
  if (vkEnumerateInstanceLayerProperties(&layer_count, NULL) == VK_SUCCESS &&
      layer_count > 0) {
    VkLayerProperties* layers = malloc(layer_count * sizeof(*layers));
    if (layers &&
        vkEnumerateInstanceLayerProperties(&layer_count, layers) == VK_SUCCESS) {
      for (uint32_t i = 0; i < layer_count; i++) {
        if (strcmp(layers[i].layerName, "VK_LAYER_KHRONOS_validation") == 0)
          validation = true;
      }
    }
    free(layers);
  }
#endif

  vkCreateInstance(
      &(VkInstanceCreateInfo){
          .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
          .pNext = NULL,
          .flags = 0,
          .pApplicationInfo =
              &(VkApplicationInfo){.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
                                   .pNext = NULL,
                                   .pApplicationName = "app",
                                   .applicationVersion = 1,
                                   .pEngineName = "thermite",
                                   .engineVersion = 1,
                                   .apiVersion = VK_API_VERSION_1_0},
          .enabledLayerCount = validation ? 1 : 0,
#if VLITHER_DEBUG_LOGS
          .ppEnabledLayerNames = (const char*[]){"VK_LAYER_KHRONOS_validation"},
#else
          .ppEnabledLayerNames = NULL,
#endif
          .enabledExtensionCount = instance_ext_count,
          .ppEnabledExtensionNames = instance_ext_names},
      NULL, &context->instance);
#endif
}

void _tcontext_create_surface(tcontext* context, twindow* window) {
#ifdef VLITHER_GAMEACTIVITY
  vkCreateAndroidSurfaceKHR(
      context->instance,
      &(VkAndroidSurfaceCreateInfoKHR){
          .sType = VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR,
          .pNext = NULL,
          .flags = 0,
          .window = (ANativeWindow*)window->native_window},
      NULL, &context->surface);
#endif
}

int _tcontext_select_device(tcontext* context) {
  uint32_t device_count;
  vkEnumeratePhysicalDevices(context->instance, &device_count, NULL);
  VkPhysicalDevice* devices = malloc(device_count * sizeof(VkPhysicalDevice));
  typedef struct {
    int score;
    VkSurfaceFormatKHR selected_format;
    int selected_queue;
    bool supports_fifo;
    bool supports_swapchain;
  } score;
  score* scores = malloc(device_count * sizeof(score));
  vkEnumeratePhysicalDevices(context->instance, &device_count, devices);

  for (uint32_t i = 0; i < device_count; i++) {
    scores[i].score = -1;
    int selected_format = -1;
    scores[i].selected_queue = -1;
    scores[i].supports_fifo = false;

    VkPhysicalDeviceProperties properties;
    vkGetPhysicalDeviceProperties(devices[i], &properties);
    uint32_t format_count;
    vkGetPhysicalDeviceSurfaceFormatsKHR(devices[i], context->surface,
                                         &format_count, NULL);
    VkSurfaceFormatKHR* formats =
        malloc(format_count * sizeof(VkSurfaceFormatKHR));
    vkGetPhysicalDeviceSurfaceFormatsKHR(devices[i], context->surface,
                                         &format_count, formats);

    for (uint32_t j = 0; j < format_count; j++) {
      if ((formats[j].colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR &&
           formats[j].format == VK_FORMAT_R8G8B8A8_UNORM) ||
          (formats[j].colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR &&
           formats[j].format == VK_FORMAT_B8G8R8A8_UNORM)) {
        selected_format = (int)j;
        break;
      }
    }
    if (selected_format == -1 && format_count > 0) {
      selected_format = 0;
    }

    uint32_t present_mode_count;
    vkGetPhysicalDeviceSurfacePresentModesKHR(devices[i], context->surface,
                                              &present_mode_count, NULL);
    VkPresentModeKHR* present_modes =
        malloc(present_mode_count * sizeof(VkPresentModeKHR));
    vkGetPhysicalDeviceSurfacePresentModesKHR(
        devices[i], context->surface, &present_mode_count, present_modes);

    for (uint32_t j = 0; j < present_mode_count; j++) {
      if (present_modes[j] == VK_PRESENT_MODE_FIFO_KHR)
        scores[i].supports_fifo = true;
    }

    uint32_t queue_family_count;
    vkGetPhysicalDeviceQueueFamilyProperties(devices[i], &queue_family_count,
                                             NULL);
    VkQueueFamilyProperties* queue_family_proprties =
        malloc(queue_family_count * sizeof(VkQueueFamilyProperties));
    vkGetPhysicalDeviceQueueFamilyProperties(devices[i], &queue_family_count,
                                             queue_family_proprties);

    for (uint32_t j = 0; j < queue_family_count; j++) {
      VkBool32 supports_presentation;
      vkGetPhysicalDeviceSurfaceSupportKHR(devices[i], j, context->surface,
                                           &supports_presentation);

      if ((queue_family_proprties[j].queueFlags & VK_QUEUE_GRAPHICS_BIT) &&
          (queue_family_proprties[j].queueFlags & VK_QUEUE_COMPUTE_BIT) &&
          supports_presentation) {
        scores[i].selected_queue = (int)j;
        break;
      }
    }

    free(queue_family_proprties);

    uint32_t extension_count;
    vkEnumerateDeviceExtensionProperties(devices[i], NULL, &extension_count,
                                         NULL);
    VkExtensionProperties* extensions =
        malloc(extension_count * sizeof(VkExtensionProperties));
    vkEnumerateDeviceExtensionProperties(devices[i], NULL, &extension_count,
                                         extensions);

    for (uint32_t j = 0; j < extension_count; j++) {
      if (strcmp(extensions[j].extensionName,
                 VK_KHR_SWAPCHAIN_EXTENSION_NAME) == 0) {
        scores[i].supports_swapchain = true;
        break;
      }
    }

    free(extensions);

    // FIFO is the only mode guaranteed everywhere.
    if (selected_format != -1 && scores[i].supports_fifo &&
        scores[i].selected_queue != -1 &&
        properties.deviceType != VK_PHYSICAL_DEVICE_TYPE_CPU) {
      scores[i].selected_format = formats[selected_format];
      scores[i].score = 0;

      if (properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU)
        scores[i].score++;
    }

    free(present_modes);
    free(formats);
  }

  int selected_device = -1;
  int highest_score = -1;

  for (uint32_t i = 0; i < device_count; i++) {
    if (scores[i].score == -1) continue;

    if (scores[i].score > highest_score) {
      highest_score = scores[i].score;
      selected_device = (int)i;
    }
  }

  if (selected_device == -1) {
    free(scores);
    free(devices);
    return 0;
  }

  context->queue_family = (uint32_t)scores[selected_device].selected_queue;
  context->surface_format = scores[selected_device].selected_format;

  VkPhysicalDeviceProperties properties;
  context->ph_device = devices[selected_device];
  vkGetPhysicalDeviceProperties(context->ph_device, &properties);
  context->gpu_vendor = properties.vendorID;

  free(scores);
  free(devices);
  return 1;
}

void _tcontext_create_device(tcontext* context) {
  uint32_t extension_count = 0;
  vkEnumerateDeviceExtensionProperties(context->ph_device, NULL,
                                       &extension_count, NULL);
  VkExtensionProperties* extensions =
      malloc(extension_count * sizeof(VkExtensionProperties));
  vkEnumerateDeviceExtensionProperties(context->ph_device, NULL,
                                       &extension_count, extensions);
  context->astc_decode_mode = false;
  for (uint32_t i = 0; i < extension_count; i++) {
    if (strcmp(extensions[i].extensionName,
               VK_EXT_ASTC_DECODE_MODE_EXTENSION_NAME) == 0) {
      context->astc_decode_mode = true;
    }
  }

  const char* enabled_extensions[8];
  uint32_t enabled_count = 0;
  enabled_extensions[enabled_count++] = VK_KHR_SWAPCHAIN_EXTENSION_NAME;
  if (context->astc_decode_mode) {
    enabled_extensions[enabled_count++] = VK_EXT_ASTC_DECODE_MODE_EXTENSION_NAME;
  }
  free(extensions);

  vkCreateDevice(
      context->ph_device,
      &(VkDeviceCreateInfo){
          .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
          .pNext = NULL,
          .flags = 0,
          .queueCreateInfoCount = 1,
          .pQueueCreateInfos =
              &(VkDeviceQueueCreateInfo){
                  .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
                  .pNext = NULL,
                  .flags = 0,
                  .queueFamilyIndex = context->queue_family,
                  .queueCount = 1,
                  .pQueuePriorities = &(float){1.0f}},
          .enabledLayerCount = 0,
          .ppEnabledLayerNames = NULL,
          .enabledExtensionCount = enabled_count,
          .ppEnabledExtensionNames = enabled_extensions},
      NULL, &context->device);

  vkGetDeviceQueue(context->device, context->queue_family, 0, &context->queue);
}

bool _tcontext_create_swapchain(tcontext* context) {
  VkSurfaceCapabilitiesKHR capabilities;
  vkGetPhysicalDeviceSurfaceCapabilitiesKHR(context->ph_device,
                                            context->surface, &capabilities);

  VkExtent2D extent = capabilities.currentExtent;
  if (extent.width == UINT32_MAX || extent.height == UINT32_MAX) {
    // Wayland reports an undefined extent for resizable windows: we choose.
    extent.width = (uint32_t)context->window->size[0];
    extent.height = (uint32_t)context->window->size[1];
  }
#ifdef __ANDROID__
  if (extent.height > extent.width) {
    uint32_t tmp = extent.width;
    extent.width = extent.height;
    extent.height = tmp;
  }
#endif
  if (extent.width < capabilities.minImageExtent.width)
    extent.width = capabilities.minImageExtent.width;
  if (extent.width > capabilities.maxImageExtent.width)
    extent.width = capabilities.maxImageExtent.width;
  if (extent.height < capabilities.minImageExtent.height)
    extent.height = capabilities.minImageExtent.height;
  if (extent.height > capabilities.maxImageExtent.height)
    extent.height = capabilities.maxImageExtent.height;

  context->size[0] = (int)extent.width;
  context->size[1] = (int)extent.height;

  {
    uint32_t min_images = capabilities.minImageCount;
    if ((uint32_t)context->fif > min_images)
      min_images = (uint32_t)context->fif;
    if (capabilities.maxImageCount > 0 &&
        min_images > capabilities.maxImageCount) {
      min_images = capabilities.maxImageCount;
    }
    context->min_image_count = min_images;
  }

  // Logical size is the app's orientation (context->size). If the surface is
  // rotated, try to pre-rotate into the panel's native orientation.
  context->swapchain_size[0] = context->size[0];
  context->swapchain_size[1] = context->size[1];
  context->pre_rotated = false;
  context->pre_rotate_degrees = 0;
  VkSurfaceTransformFlagBitsKHR pre_transform = capabilities.currentTransform;
#ifdef __ANDROID__
  int rotation = _tcontext_transform_degrees(capabilities.currentTransform);
  bool can_pre_rotate =
      rotation != 0 &&
      (capabilities.supportedTransforms & capabilities.currentTransform);
  if (can_pre_rotate) {
    context->pre_rotate_degrees = rotation;
    if (rotation == 90 || rotation == 270) {
      context->swapchain_size[0] = context->size[1];
      context->swapchain_size[1] = context->size[0];
    }
  } else if (capabilities.supportedTransforms &
             VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR) {
    pre_transform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
  }
#endif

  VkCompositeAlphaFlagBitsKHR composite_alpha =
      VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
#ifdef __ANDROID__
  if (!(capabilities.supportedCompositeAlpha &
        VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR)) {
    composite_alpha = VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
  }
#endif

  VkSwapchainCreateInfoKHR swapchain_info = {
      .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
      .pNext = NULL,
      .flags = 0,
      .surface = context->surface,
      .minImageCount = context->min_image_count,
      .imageFormat = context->surface_format.format,
      .imageColorSpace = context->surface_format.colorSpace,
      .imageExtent = {(uint32_t)context->swapchain_size[0],
                      (uint32_t)context->swapchain_size[1]},
      .imageArrayLayers = 1,
      .imageUsage =
        VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
        ((capabilities.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_SRC_BIT)
             ? VK_IMAGE_USAGE_TRANSFER_SRC_BIT
             : (VkImageUsageFlags)0),
      .imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
      .queueFamilyIndexCount = 0,
      .pQueueFamilyIndices = NULL,
      .preTransform = pre_transform,
      .compositeAlpha = composite_alpha,
      .presentMode = VK_PRESENT_MODE_FIFO_KHR,
      .clipped = VK_TRUE,
      .oldSwapchain = context->old_swapchain};

  VkResult result = vkCreateSwapchainKHR(context->device, &swapchain_info, NULL,
                                         &context->swapchain);
  if (result != VK_SUCCESS && context->pre_rotate_degrees != 0) {
    // Driver refused the native extent/transform: fall back to identity.
    context->pre_rotate_degrees = 0;
    context->swapchain_size[0] = context->size[0];
    context->swapchain_size[1] = context->size[1];
    swapchain_info.imageExtent = (VkExtent2D){(uint32_t)context->size[0],
                                             (uint32_t)context->size[1]};
    swapchain_info.preTransform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
    result = vkCreateSwapchainKHR(context->device, &swapchain_info, NULL,
                                 &context->swapchain);
  }
  context->pre_rotated =
      result == VK_SUCCESS && context->pre_rotate_degrees != 0;
  pre_transform = swapchain_info.preTransform;
  VKLOG("swapchain: currentExtent=%ux%u currentTransform=0x%x "
        "preTransform=0x%x extent=%ux%u swapchainExtent=%ux%u preRotate=%d "
        "surfaceMin=%u surfaceMax=%u "
        "minImageCount=%u fif=%d gpu=0x%x mode=%s result=%d",
        capabilities.currentExtent.width, capabilities.currentExtent.height,
        capabilities.currentTransform, pre_transform, extent.width,
        extent.height, context->swapchain_size[0], context->swapchain_size[1],
        context->pre_rotate_degrees, capabilities.minImageCount,
        capabilities.maxImageCount, context->min_image_count, context->fif,
        context->gpu_vendor, "FIFO", result);
  if (result != VK_SUCCESS) {
    context->swapchain = VK_NULL_HANDLE;
    context->swapchain_ok = false;
    return false;
  }
  return true;
}

void _tcontext_create_renderpass(tcontext* context) {
  vkCreateRenderPass(
      context->device,
      &(VkRenderPassCreateInfo){
          .sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
          .pNext = NULL,
          .flags = 0,
          .attachmentCount = 1,
          .pAttachments =
              &(VkAttachmentDescription){
                  .flags = 0,
                  .format = context->surface_format.format,
                  .samples = VK_SAMPLE_COUNT_1_BIT,
                  .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
                  .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
                  .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
                  .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
                  .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
                  .finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR},
          .subpassCount = 1,
          .pSubpasses =
              &(VkSubpassDescription){
                  .flags = 0,
                  .pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,
                  .inputAttachmentCount = 0,
                  .pInputAttachments = NULL,
                  .colorAttachmentCount = 1,
                  .pColorAttachments =
                      &(VkAttachmentReference){
                          .attachment = 0,
                          .layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL},
                  .pResolveAttachments = NULL,
                  .pDepthStencilAttachment = NULL,
                  .preserveAttachmentCount = 0,
                  .pPreserveAttachments = NULL},
          .dependencyCount = 1,
          .pDependencies =
              (VkSubpassDependency[]){
                  // Color-only pass: no depth/stencil attachment, so only the
                  // color dependency is declared.
                  {.srcSubpass = VK_SUBPASS_EXTERNAL,
                   .dstSubpass = 0,
                   .srcStageMask =
                       VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                   .dstStageMask =
                       VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                   .srcAccessMask = 0,
                   .dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
                                    VK_ACCESS_COLOR_ATTACHMENT_READ_BIT,
                   .dependencyFlags = 0}}},
      NULL, &context->renderpass);
}

void _tcontext_create_views(tcontext* context) {
  vkGetSwapchainImagesKHR(context->device, context->swapchain,
                          &context->image_count, NULL);
  VKLOG("swapchain: %u images", context->image_count);
  context->swapchain_frames =
      malloc(context->image_count * sizeof(_tcontext_swapchain_frame));

  VkImage* images = malloc(context->image_count * sizeof(VkImage));
  vkGetSwapchainImagesKHR(context->device, context->swapchain,
                          &context->image_count, images);

  for (uint32_t i = 0; i < context->image_count; i++)
    context->swapchain_frames[i].image = images[i];

  free(images);

  for (uint32_t i = 0; i < context->image_count; i++) {
    vkCreateImageView(
        context->device,
        &(VkImageViewCreateInfo){
            .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
            .pNext = NULL,
            .flags = 0,
            .image = context->swapchain_frames[i].image,
            .viewType = VK_IMAGE_VIEW_TYPE_2D,
            .format = context->surface_format.format,
            .components =
                (VkComponentMapping){.r = VK_COMPONENT_SWIZZLE_IDENTITY,
                                     .g = VK_COMPONENT_SWIZZLE_IDENTITY,
                                     .b = VK_COMPONENT_SWIZZLE_IDENTITY,
                                     .a = VK_COMPONENT_SWIZZLE_IDENTITY},
            .subresourceRange =
                (VkImageSubresourceRange){
                    .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                    .baseMipLevel = 0,
                    .levelCount = 1,
                    .baseArrayLayer = 0,
                    .layerCount = 1}},
        NULL, &context->swapchain_frames[i].image_view);

    vkCreateFramebuffer(
        context->device,
        &(VkFramebufferCreateInfo){
            .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
            .pNext = NULL,
            .flags = 0,
            .renderPass = context->renderpass,
            .attachmentCount = 1,
            .pAttachments = &context->swapchain_frames[i].image_view,
            .width = context->swapchain_size[0],
            .height = context->swapchain_size[1],
            .layers = 1},
        NULL, &context->swapchain_frames[i].framebuffer);
  }
}

void _tcontext_create_frames(tcontext* context) {
  context->frames = malloc(context->fif_capacity * sizeof(tcontext_frame));
  context->render_completes =
      malloc(context->image_count * sizeof(VkSemaphore));

  for (int i = 0; i < context->fif_capacity; i++) {
    memset(&context->frames[i], 0, sizeof(tcontext_frame));
    vkCreateSemaphore(context->device,
                      &(VkSemaphoreCreateInfo){
                          .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
                          .pNext = NULL,
                          .flags = 0},
                      NULL, &context->frames[i].present_complete);
    vkCreateFence(
        context->device,
        &(VkFenceCreateInfo){.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
                             .pNext = NULL,
                             .flags = VK_FENCE_CREATE_SIGNALED_BIT},
        NULL, &context->frames[i].wait_fence);
  }

  for (uint32_t i = 0; i < context->image_count; i++) {
    vkCreateSemaphore(context->device,
                      &(VkSemaphoreCreateInfo){
                          .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
                          .pNext = NULL,
                          .flags = 0},
                      NULL, &context->render_completes[i]);
  }

  vkCreateCommandPool(
      context->device,
      &(VkCommandPoolCreateInfo){
          .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
          .pNext = NULL,
          .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
          .queueFamilyIndex = context->queue_family},
      NULL, &context->cmd_pool);

  VkCommandBuffer* cmd_buffers =
      malloc((context->fif_capacity + 1) * sizeof(VkCommandBuffer));
  vkAllocateCommandBuffers(
      context->device,
      &(VkCommandBufferAllocateInfo){
          .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
          .pNext = NULL,
          .commandPool = context->cmd_pool,
          .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
          .commandBufferCount = context->fif_capacity + 1},
      cmd_buffers);

  for (int i = 0; i < context->fif_capacity; i++)
    context->frames[i].cmd = cmd_buffers[i];

  context->transfer_cmd = cmd_buffers[context->fif_capacity];

  free(cmd_buffers);

  vkCreateFence(
      context->device,
      &(VkFenceCreateInfo){.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
                           .pNext = NULL,
                           .flags = 0},
      NULL, &context->transfer_fence);
}

void _tcontext_create_allocator(tcontext* context) {
  vmaCreateAllocator(
      &(VmaAllocatorCreateInfo){.flags = 0,
                                .physicalDevice = context->ph_device,
                                .device = context->device,
                                .instance = context->instance,
                                .vulkanApiVersion = VK_API_VERSION_1_0},
      &context->allocator);
}

VkShaderModule tcontext_create_shader(tcontext* context, const char* filename) {
  size_t file_size = 0;
  void* content = tload_file(filename, &file_size);
  if (!content) {
    return VK_NULL_HANDLE;
  }

  VkShaderModule module;
  vkCreateShaderModule(context->device,
                       &(VkShaderModuleCreateInfo){
                           .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
                           .pNext = NULL,
                           .flags = 0,
                           .codeSize = file_size,
                           .pCode = (const uint32_t*)content,
                       },
                       NULL, &module);
  free(content);
  return module;
}

void _tcontext_create_pipeline_cache(tcontext* context) {
  void* cache_data = NULL;
  size_t cache_size = 0;
  char* pref = tget_pref_path("vlither", "nolimits");
  if (pref) {
    char path[512];
    snprintf(path, sizeof(path), "%spipeline_cache.bin", pref);
    cache_data = tload_file(path, &cache_size);
    free(pref);
  }

  VkResult result = vkCreatePipelineCache(
      context->device,
      &(VkPipelineCacheCreateInfo){
          .sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO,
          .pNext = NULL,
          .flags = 0,
          .initialDataSize = cache_size,
          .pInitialData = cache_data},
      NULL, &context->pipeline_cache);
  if (result != VK_SUCCESS) {
    vkCreatePipelineCache(
        context->device,
        &(VkPipelineCacheCreateInfo){
            .sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO},
        NULL, &context->pipeline_cache);
  }
  if (cache_data) free(cache_data);
}

void _tcontext_save_pipeline_cache(tcontext* context) {
  size_t data_size = 0;
  vkGetPipelineCacheData(context->device, context->pipeline_cache, &data_size,
                         NULL);
  if (data_size == 0) return;

  void* data = malloc(data_size);
  if (!data) return;
  if (vkGetPipelineCacheData(context->device, context->pipeline_cache,
                             &data_size, data) == VK_SUCCESS) {
    char* pref = tget_pref_path("vlither", "nolimits");
    if (pref) {
      char path[512];
      snprintf(path, sizeof(path), "%spipeline_cache.bin", pref);
      tsave_file(path, data, data_size);
      free(pref);
    }
  }
  free(data);
}

void _tcontext_create_descriptor_pool(tcontext* context) {
  vkCreateDescriptorPool(
      context->device,
      &(VkDescriptorPoolCreateInfo){
          .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
          .pNext = NULL,
          .flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT,
          // ImGui shares this pool (textures + per-frame sets), so leave
          // headroom instead of failing when more UI textures appear.
          .maxSets = 128,
          .poolSizeCount = 2,
          .pPoolSizes =
              (VkDescriptorPoolSize[]){
                  {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 128},
                  {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 256},
              }},
      NULL, &context->descriptor_pool);
}

tcontext* tcontext_create(twindow* window, int fif) {
  tcontext* context = malloc(sizeof(tcontext));
  context->window = window;
  context->fif_capacity = TCONTEXT_MAX_FIF;
  if (fif < 1) fif = 1;
  if (fif > context->fif_capacity) fif = context->fif_capacity;
  context->fif = fif;
  context->swapchain = VK_NULL_HANDLE;
  context->old_swapchain = VK_NULL_HANDLE;
  context->swapchain_ok = false;
  context->swapchain_suboptimal = false;
  context->current_frame = 0;
  context->image_acquired = false;
  context->pre_present_hook = NULL;
  context->pre_present_userdata = NULL;
  context->renderpass_changed_hook = NULL;
  context->renderpass_changed_userdata = NULL;

  _tcontext_create_instance(context);
  _tcontext_create_surface(context, window);
  if (!_tcontext_select_device(context)) {
    free(context);
    return NULL;
  }
  _tcontext_create_device(context);
  if (!_tcontext_create_swapchain(context)) {
    vkDestroyDevice(context->device, NULL);
    vkDestroySurfaceKHR(context->instance, context->surface, NULL);
    vkDestroyInstance(context->instance, NULL);
    free(context);
    return NULL;
  }
  _tcontext_create_renderpass(context);
  _tcontext_create_views(context);
  _tcontext_create_frames(context);
  _tcontext_create_allocator(context);
  _tcontext_create_pipeline_cache(context);
  _tcontext_create_descriptor_pool(context);
  context->swapchain_ok = true;
  // The window that INIT_WINDOW delivered while twindow_create() was waiting
  // is already the one this context was built from: nothing to rebuild.
  window->_recreate_surface = false;
  return context;
}

static void _tcontext_reset_present_semaphore(tcontext* context,
                                              tcontext_frame* fr) {
  VkSemaphore sem = VK_NULL_HANDLE;
  if (vkCreateSemaphore(context->device,
                        &(VkSemaphoreCreateInfo){
                            .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
                            .pNext = NULL,
                            .flags = 0},
                        NULL, &sem) == VK_SUCCESS) {
    vkDestroySemaphore(context->device, fr->present_complete, NULL);
    fr->present_complete = sem;
  }
}

static void _tcontext_destroy_render_completes(tcontext* context,
                                                uint32_t count) {
  if (!context->render_completes) return;
  for (uint32_t i = 0; i < count; i++) {
    vkDestroySemaphore(context->device, context->render_completes[i], NULL);
  }
  free(context->render_completes);
  context->render_completes = NULL;
}

static void _tcontext_create_render_completes(tcontext* context) {
  context->render_completes =
      malloc(context->image_count * sizeof(VkSemaphore));
  for (uint32_t i = 0; i < context->image_count; i++) {
    vkCreateSemaphore(context->device,
                      &(VkSemaphoreCreateInfo){
                          .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
                          .pNext = NULL,
                          .flags = 0},
                      NULL, &context->render_completes[i]);
  }
}

void tcontext_resize(tcontext* context, const ivec2 size) {
  (void)size;
  if (context->image_acquired) {
    context->image_acquired = false;
    _tcontext_reset_present_semaphore(
        context, context->frames + context->current_frame);
  }
  tcontext_wait_idle(context);
  context->old_swapchain = context->swapchain;

  uint32_t old_image_count = context->image_count;
  if (context->swapchain_frames) {
    for (uint32_t i = 0; i < old_image_count; i++) {
      vkDestroyFramebuffer(context->device,
                           context->swapchain_frames[i].framebuffer, NULL);
      vkDestroyImageView(context->device,
                         context->swapchain_frames[i].image_view, NULL);
    }
    free(context->swapchain_frames);
    context->swapchain_frames = NULL;
  }

  bool ok = _tcontext_create_swapchain(context);
  if (context->old_swapchain != VK_NULL_HANDLE) {
    vkDestroySwapchainKHR(context->device, context->old_swapchain, NULL);
    context->old_swapchain = VK_NULL_HANDLE;
  }
  if (!ok) return;
  _tcontext_create_views(context);

  _tcontext_destroy_render_completes(context, old_image_count);
  _tcontext_create_render_completes(context);

  context->swapchain_ok = true;
  context->swapchain_suboptimal = false;
}

bool tcontext_recreate_surface(tcontext* context, twindow* window) {
  if (!context || !window || !window->native_window) return false;
  void* native_window = window->native_window;
  if (!native_window) {
    context->swapchain_ok = false;
    return false;
  }
  if (context->image_acquired) {
    context->image_acquired = false;
    _tcontext_reset_present_semaphore(
        context, context->frames + context->current_frame);
  }
  tcontext_wait_idle(context);

  uint32_t old_image_count = context->image_count;
  if (context->swapchain_frames) {
    for (uint32_t i = 0; i < old_image_count; i++) {
      vkDestroyFramebuffer(context->device,
                           context->swapchain_frames[i].framebuffer, NULL);
      vkDestroyImageView(context->device,
                         context->swapchain_frames[i].image_view, NULL);
    }
    free(context->swapchain_frames);
    context->swapchain_frames = NULL;
  }

  if (context->swapchain != VK_NULL_HANDLE) {
    vkDestroySwapchainKHR(context->device, context->swapchain, NULL);
    context->swapchain = VK_NULL_HANDLE;
  }
  context->old_swapchain = VK_NULL_HANDLE;

  if (context->surface != VK_NULL_HANDLE) {
    vkDestroySurfaceKHR(context->instance, context->surface, NULL);
    context->surface = VK_NULL_HANDLE;
  }

  VKLOG("recreate surface: window=%p", native_window);
  if (vkCreateAndroidSurfaceKHR(
          context->instance,
          &(VkAndroidSurfaceCreateInfoKHR){
              .sType = VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR,
              .window = (ANativeWindow*)window->native_window},
          NULL, &context->surface) != VK_SUCCESS) {
    VKLOG("recreate surface: vkCreateAndroidSurfaceKHR failed");
    context->swapchain_ok = false;
    return false;
  }

  VkSurfaceFormatKHR old_format = context->surface_format;
  bool format_changed = _tcontext_refresh_surface_format(context);
  if (!_tcontext_create_swapchain(context)) {
    context->surface_format = old_format;
    return false;
  }

  VkRenderPass old_renderpass = VK_NULL_HANDLE;
  if (format_changed) {
    old_renderpass = context->renderpass;
    context->renderpass = VK_NULL_HANDLE;
    _tcontext_create_renderpass(context);
    if (context->renderpass == VK_NULL_HANDLE) {
      context->renderpass = old_renderpass;
      context->surface_format = old_format;
      vkDestroySwapchainKHR(context->device, context->swapchain, NULL);
      context->swapchain = VK_NULL_HANDLE;
      context->swapchain_ok = false;
      return false;
    }
  }

  _tcontext_create_views(context);

  _tcontext_destroy_render_completes(context, old_image_count);
  _tcontext_create_render_completes(context);

  if (format_changed) {
    if (context->renderpass_changed_hook)
      context->renderpass_changed_hook(context->renderpass_changed_userdata);
    if (old_renderpass != VK_NULL_HANDLE)
      vkDestroyRenderPass(context->device, old_renderpass, NULL);
  }

  context->swapchain_ok = true;
  context->swapchain_suboptimal = false;
  return true;
}


bool tcontext_wait_frame(tcontext* context) {
  tcontext_frame* fr = context->frames + context->current_frame;
  if (fr->frame_waited) return true;
  vkWaitForFences(context->device, 1, &fr->wait_fence, VK_TRUE, UINT64_MAX);
  fr->frame_waited = true;
  return true;
}

bool tcontext_acquire_image(tcontext* context) {
  if (!context || !context->swapchain_ok) return false;
#ifdef __ANDROID__
  if (!context->window || !context->window->native_window) return false;
#endif
  if (context->image_acquired) return true;
  tcontext_frame* fr = context->frames + context->current_frame;
  tcontext_wait_frame(context);

  VkResult r = vkAcquireNextImageKHR(context->device, context->swapchain,
                                     1000000000ULL, fr->present_complete,
                                     VK_NULL_HANDLE, &context->current_image);
  if (r == VK_ERROR_OUT_OF_DATE_KHR || r == VK_ERROR_SURFACE_LOST_KHR) {
    VKLOG("acquire: %s", r == VK_ERROR_SURFACE_LOST_KHR ? "SURFACE_LOST"
                                                       : "OUT_OF_DATE");
    if (r == VK_ERROR_SURFACE_LOST_KHR)
      context->window->_recreate_surface = true;
    context->swapchain_ok = false;
    return false;
  }
  if (r == VK_TIMEOUT) {
    return false;
  }
  if (r == VK_SUBOPTIMAL_KHR) context->swapchain_suboptimal = true;
  if (r != VK_SUCCESS && r != VK_SUBOPTIMAL_KHR) {
    VKLOG("acquire failed: %d", r);
    context->swapchain_ok = false;
    return false;
  }
  if (context->current_image >= context->image_count) {
    VKLOG("acquire: image %u out of range (%u)", context->current_image,
          context->image_count);
    context->swapchain_ok = false;
    _tcontext_reset_present_semaphore(context, fr);
    return false;
  }
  context->image_acquired = true;
  return true;
}

void tcontext_discard_image(tcontext* context) {
  if (!context || !context->image_acquired) return;
  tcontext_frame* fr = context->frames + context->current_frame;
  context->image_acquired = false;
  fr->frame_waited = false;
  if (!context->swapchain_ok || context->swapchain == VK_NULL_HANDLE) {
    _tcontext_reset_present_semaphore(context, fr);
    return;
  }
  vkResetFences(context->device, 1, &fr->wait_fence);
  vkResetCommandBuffer(fr->cmd, 0);
  vkBeginCommandBuffer(fr->cmd,
                       &(VkCommandBufferBeginInfo){
                           .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
                           .pNext = NULL,
                           .flags = 0,
                           .pInheritanceInfo = NULL});
  vkEndCommandBuffer(fr->cmd);
  VkResult submit_result = vkQueueSubmit(
      context->queue, 1,
      &(VkSubmitInfo){.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
                      .pNext = NULL,
                      .waitSemaphoreCount = 1,
                      .pWaitSemaphores = &fr->present_complete,
                      .pWaitDstStageMask =
                          &(VkPipelineStageFlags){
                              VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT},
                      .commandBufferCount = 1,
                      .pCommandBuffers = &fr->cmd,
                      .signalSemaphoreCount = 1,
                      .pSignalSemaphores =
                          &context->render_completes[context->current_image]},
      fr->wait_fence);
  if (submit_result != VK_SUCCESS) {
    VkFence fence = VK_NULL_HANDLE;
    if (vkCreateFence(context->device,
                      &(VkFenceCreateInfo){
                          .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
                          .pNext = NULL,
                          .flags = VK_FENCE_CREATE_SIGNALED_BIT},
                      NULL, &fence) == VK_SUCCESS) {
      vkDestroyFence(context->device, fr->wait_fence, NULL);
      fr->wait_fence = fence;
    }
    _tcontext_reset_present_semaphore(context, fr);
    context->swapchain_ok = false;
    return;
  }
  VkResult r = vkQueuePresentKHR(
      context->queue,
      &(VkPresentInfoKHR){
          .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
          .pNext = NULL,
          .waitSemaphoreCount = 1,
          .pWaitSemaphores = &context->render_completes[context->current_image],
          .swapchainCount = 1,
          .pSwapchains = &context->swapchain,
          .pImageIndices = &context->current_image,
          .pResults = NULL});
  if (r == VK_ERROR_OUT_OF_DATE_KHR) {
    context->swapchain_ok = false;
  } else if (r == VK_ERROR_SURFACE_LOST_KHR) {
    context->window->_recreate_surface = true;
    context->swapchain_ok = false;
  } else if (r == VK_SUBOPTIMAL_KHR) {
    context->swapchain_suboptimal = true;
  }
  context->current_frame = (context->current_frame + 1) % context->fif;
}

bool tcontext_begin(tcontext* context) {
  tcontext_frame* fr = context->frames + context->current_frame;
  context->draw_calls = 0;
  tcontext_wait_frame(context);
  if (!context->image_acquired && !tcontext_acquire_image(context)) {
    fr->frame_waited = false;
    return false;
  }
  fr->frame_waited = false;
  context->image_acquired = false;
  // Only after a successful acquire: resetting earlier left the fence
  // unsignaled forever on an early return (the next wait would deadlock).
  vkResetFences(context->device, 1, &fr->wait_fence);

  vkResetCommandBuffer(fr->cmd, 0);
  vkBeginCommandBuffer(fr->cmd,
                       &(VkCommandBufferBeginInfo){
                           .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
                           .pNext = NULL,
                           .flags = 0,
                           .pInheritanceInfo = NULL});

  return true;
}

void tcontext_clear(tcontext* context, const vec4 clear_color) {
  tcontext_frame* fr = context->frames + context->current_frame;
  _tcontext_swapchain_frame* sfr =
      context->swapchain_frames + context->current_image;

  vkCmdBeginRenderPass(
      fr->cmd,
      &(VkRenderPassBeginInfo){
          .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
          .pNext = NULL,
          .renderPass = context->renderpass,
          .framebuffer = sfr->framebuffer,
          .renderArea = {.offset = {.x = 0, .y = 0},
                         .extent = {.width = (uint32_t)context->swapchain_size[0],
                                    .height = (uint32_t)context->swapchain_size[1]}},
          .clearValueCount = 1,
          .pClearValues =
              &(VkClearValue){
                  .color = {.float32 = {clear_color[0], clear_color[1],
                                        clear_color[2], clear_color[3]}}}},
      VK_SUBPASS_CONTENTS_INLINE);
}


void tcontext_end(tcontext* context) {
  tcontext_frame* fr = context->frames + context->current_frame;

  vkCmdEndRenderPass(fr->cmd);
  vkEndCommandBuffer(fr->cmd);

  VkResult submit_result = vkQueueSubmit(
      context->queue, 1,
      &(VkSubmitInfo){.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
                      .pNext = NULL,
                      .waitSemaphoreCount = 1,
                      .pWaitSemaphores = &fr->present_complete,
                      .pWaitDstStageMask =
                          &(VkPipelineStageFlags){
                              VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT},
                      .commandBufferCount = 1,
                      .pCommandBuffers = &fr->cmd,
                      .signalSemaphoreCount = 1,
                      .pSignalSemaphores =
                          &context->render_completes[context->current_image]},
      fr->wait_fence);
  if (submit_result != VK_SUCCESS) {
    VKLOG("submit failed: %d", submit_result);
    // Nothing reached the queue: vkQueuePresentKHR would wait forever on a
    // render_completes semaphore that was never signalled.
    // The fence of this slot will never be signalled either, so replace it
    // with a signalled one to keep the next tcontext_begin() from deadlocking
    // after the swapchain is recovered.
    VkFence fence = VK_NULL_HANDLE;
    if (vkCreateFence(context->device,
                      &(VkFenceCreateInfo){
                          .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
                          .pNext = NULL,
                          .flags = VK_FENCE_CREATE_SIGNALED_BIT},
                      NULL, &fence) == VK_SUCCESS) {
      vkDestroyFence(context->device, fr->wait_fence, NULL);
      fr->wait_fence = fence;
    }
    // present_complete was signalled by the acquire but never waited on:
    // reuse a fresh semaphore so the next acquire is valid.
    VkSemaphore sem = VK_NULL_HANDLE;
    if (vkCreateSemaphore(context->device,
                          &(VkSemaphoreCreateInfo){
                              .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
                              .pNext = NULL,
                              .flags = 0},
                          NULL, &sem) == VK_SUCCESS) {
      vkDestroySemaphore(context->device, fr->present_complete, NULL);
      fr->present_complete = sem;
    }
    context->swapchain_ok = false;
    return;
  }
  _tcontext_pre_present(context);

  VkPresentInfoKHR present_info = {
      .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
      .pNext = NULL,
      .waitSemaphoreCount = 1,
      .pWaitSemaphores = &context->render_completes[context->current_image],
      .swapchainCount = 1,
      .pSwapchains = &context->swapchain,
      .pImageIndices = &context->current_image,
      .pResults = NULL};
  VkResult r = vkQueuePresentKHR(context->queue, &present_info);

  if (r == VK_ERROR_OUT_OF_DATE_KHR) {
    VKLOG("present: OUT_OF_DATE");
    context->swapchain_ok = false;
  } else if (r == VK_ERROR_SURFACE_LOST_KHR) {
    VKLOG("present: SURFACE_LOST");
    context->window->_recreate_surface = true;
    context->swapchain_ok = false;
  } else if (r == VK_SUBOPTIMAL_KHR) {
    VKLOG("present: SUBOPTIMAL");
    context->swapchain_suboptimal = true;
  } else if (r != VK_SUCCESS) {
    VKLOG("present failed: %d", r);
  }
  context->present_count++;

  context->current_frame = (context->current_frame + 1) % context->fif;
}

void tcontext_wait_idle(tcontext* context) { vkQueueWaitIdle(context->queue); }

// Changes the number of frames in flight without recreating anything: every
// slot up to fif_capacity already has its fence/semaphore/command buffer.
void tcontext_set_fif(tcontext* context, int fif) {
  if (!context || fif < 1) return;
  if (fif > context->fif_capacity) fif = context->fif_capacity;
  if (fif == context->fif) return;
  // The semaphores of the slots about to be reused may still have a pending
  // wait in the queue.
  tcontext_discard_image(context);
  tcontext_wait_idle(context);
  for (int i = 0; i < context->fif_capacity; i++)
    context->frames[i].frame_waited = false;
  context->fif = fif;
  context->current_frame = 0;
  if (context->swapchain_ok &&
      context->image_count < (uint32_t)context->fif) {
    tcontext_resize(context, context->size);
  }
}

void tcontext_destroy(tcontext* context) {
  if (!context) return;
  if (context->device) vkDeviceWaitIdle(context->device);
  _tcontext_save_pipeline_cache(context);
  vkDestroyPipelineCache(context->device, context->pipeline_cache, NULL);
  vkDestroyDescriptorPool(context->device, context->descriptor_pool, NULL);
  vmaDestroyAllocator(context->allocator);

  vkDestroyFence(context->device, context->transfer_fence, NULL);
  vkDestroyCommandPool(context->device, context->cmd_pool, NULL);

  if (context->render_completes) {
    for (uint32_t i = 0; i < context->image_count; i++) {
      vkDestroySemaphore(context->device, context->render_completes[i], NULL);
    }
    free(context->render_completes);
  }

  for (int i = 0; i < context->fif_capacity; i++) {
    vkDestroyFence(context->device, context->frames[i].wait_fence, NULL);
    vkDestroySemaphore(context->device, context->frames[i].present_complete,
                       NULL);
  }

  free(context->frames);

  if (context->swapchain_frames) {
    for (uint32_t i = 0; i < context->image_count; i++) {
      vkDestroyFramebuffer(context->device,
                           context->swapchain_frames[i].framebuffer, NULL);
      vkDestroyImageView(context->device,
                         context->swapchain_frames[i].image_view, NULL);
    }
    free(context->swapchain_frames);
    context->swapchain_frames = NULL;
  }
  vkDestroyRenderPass(context->device, context->renderpass, NULL);
  vkDestroySwapchainKHR(context->device, context->swapchain, NULL);
  vkDestroyDevice(context->device, NULL);
  vkDestroySurfaceKHR(context->instance, context->surface, NULL);
  vkDestroyInstance(context->instance, NULL);

  free(context);
}
