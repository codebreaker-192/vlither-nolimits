#include "kill_screenshots.h"
#include "kill_photo_jni.h"

#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifdef __ANDROID__

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <external/stb/stb_image_write.h>

#include <jni.h>
#include <pthread.h>


#include "../user.h"

// Resources are allocated once and reused. Destroying a submitted Vulkan
// command buffer/fence right after the worker woke up made Mali abort with
// "pthread_mutex_lock called on a destroyed mutex".
typedef struct kill_capture_job {
  VkBuffer buffer;
  VkDeviceMemory memory;
  VkCommandBuffer cmd;
  VkFence fence;
  VkDeviceSize capacity;
  uint32_t width;
  uint32_t height;
  VkDeviceSize row_bytes;
  VkDeviceSize buffer_size;
  int kill_count;
  int rank;
  int total;
  int score;
  // HUD text painted on the photo by Java (it lives in the ImGui layer, so
  // it is not in the offscreen capture). KILL_PHOTO_MAX_NAMES lives in
  // kill_photo_jni.h.
  int name_count;
  char name_text[KILL_PHOTO_MAX_NAMES][MAX_NICKNAME_LEN + 1];
  float name_xy[KILL_PHOTO_MAX_NAMES][2];
  float name_rgb[KILL_PHOTO_MAX_NAMES][3];
  float assist_line[8];  // on, x1, y1, x2, y2, r, g, b
  float assist_thickness;
  int format;  // 0 PNG, 1 JPEG
  bool busy;
  bool submitted;
  int png_ready;
  unsigned char* png;
  int png_size;
} kill_capture_job;

static kill_capture_job capture_job = {0};
static pthread_t kill_thread;
static bool kill_thread_valid = false;
static float r_size_h = 1080.0f;
static tcontext* worker_ctx = NULL;

static void _submit_copy(void* data);

static JNIEnv* _kill_jni_env(void) {
  return tandroid_jni_env();
}

void kill_photos_request_permission(void) {
  JNIEnv* jni = _kill_jni_env();
  jobject activity = tandroid_activity();
  if (!jni || !activity) {
    tandroid_jni_env_release(jni);
    return;
  }
  jclass cls = (*jni)->GetObjectClass(jni, activity);
  if (cls && !(*jni)->ExceptionCheck(jni)) {
    jmethodID method =
        (*jni)->GetMethodID(jni, cls, "requestKillPhotosPermission", "()V");
    if (method && !(*jni)->ExceptionCheck(jni))
      (*jni)->CallVoidMethod(jni, activity, method);
  }
  if ((*jni)->ExceptionCheck(jni)) {
    (*jni)->ExceptionDescribe(jni);
    (*jni)->ExceptionClear(jni);
  }
  if (cls) (*jni)->DeleteLocalRef(jni, cls);
  tandroid_jni_env_release(jni);
}

static bool _create_host_buffer(tcontext* ctx, VkDeviceSize size,
                                VkBuffer* buffer, VkDeviceMemory* memory) {
  if (vkCreateBuffer(ctx->device,
                     &(VkBufferCreateInfo){
                         .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
                         .size = size,
                         .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                         .sharingMode = VK_SHARING_MODE_EXCLUSIVE},
                     NULL, buffer) != VK_SUCCESS)
    return false;

  VkMemoryRequirements req;
  vkGetBufferMemoryRequirements(ctx->device, *buffer, &req);
  VkPhysicalDeviceMemoryProperties props;
  vkGetPhysicalDeviceMemoryProperties(ctx->ph_device, &props);
  uint32_t type = VK_MAX_MEMORY_TYPES;
  for (uint32_t i = 0; i < props.memoryTypeCount; i++) {
    VkMemoryPropertyFlags flags = props.memoryTypes[i].propertyFlags;
    if ((req.memoryTypeBits & (1u << i)) &&
        (flags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) &&
        (flags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)) {
      type = i;
      break;
    }
  }
  if (type == VK_MAX_MEMORY_TYPES) {
    vkDestroyBuffer(ctx->device, *buffer, NULL);
    *buffer = VK_NULL_HANDLE;
    return false;
  }
  if (vkAllocateMemory(ctx->device,
                       &(VkMemoryAllocateInfo){
                           .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
                           .allocationSize = req.size,
                           .memoryTypeIndex = type},
                       NULL, memory) != VK_SUCCESS) {
    vkDestroyBuffer(ctx->device, *buffer, NULL);
    *buffer = VK_NULL_HANDLE;
    return false;
  }
  if (vkBindBufferMemory(ctx->device, *buffer, *memory, 0) != VK_SUCCESS) {
    vkFreeMemory(ctx->device, *memory, NULL);
    vkDestroyBuffer(ctx->device, *buffer, NULL);
    *buffer = VK_NULL_HANDLE;
    *memory = VK_NULL_HANDLE;
    return false;
  }
  return true;
}

static bool _ensure_resources(tcontext* ctx, VkDeviceSize size) {
  if (capture_job.buffer != VK_NULL_HANDLE) {
    if (size <= capture_job.capacity) return true;
    // render_scale grew: the cached buffer is too small. The caller checked
    // that no capture is busy, but drain the device anyway so nothing
    // in-flight touches the buffer while it is destroyed.
    vkDeviceWaitIdle(ctx->device);
    vkDestroyBuffer(ctx->device, capture_job.buffer, NULL);
    vkFreeMemory(ctx->device, capture_job.memory, NULL);
    if (capture_job.fence != VK_NULL_HANDLE)
      vkDestroyFence(ctx->device, capture_job.fence, NULL);
    if (capture_job.cmd != VK_NULL_HANDLE)
      vkFreeCommandBuffers(ctx->device, ctx->cmd_pool, 1, &capture_job.cmd);
    capture_job.buffer = VK_NULL_HANDLE;
    capture_job.memory = VK_NULL_HANDLE;
    capture_job.fence = VK_NULL_HANDLE;
    capture_job.cmd = VK_NULL_HANDLE;
    capture_job.capacity = 0;
  }

  VkBuffer buffer = VK_NULL_HANDLE;
  VkDeviceMemory memory = VK_NULL_HANDLE;
  if (!_create_host_buffer(ctx, size, &buffer, &memory)) return false;
  VkCommandBuffer cmd = VK_NULL_HANDLE;
  if (vkAllocateCommandBuffers(
          ctx->device,
          &(VkCommandBufferAllocateInfo){
              .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
              .commandPool = ctx->cmd_pool,
              .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
              .commandBufferCount = 1},
          &cmd) != VK_SUCCESS) {
    vkFreeMemory(ctx->device, memory, NULL);
    vkDestroyBuffer(ctx->device, buffer, NULL);
    return false;
  }
  VkFence fence = VK_NULL_HANDLE;
  if (vkCreateFence(ctx->device,
                    &(VkFenceCreateInfo){
                        .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO},
                    NULL, &fence) != VK_SUCCESS) {
    vkFreeCommandBuffers(ctx->device, ctx->cmd_pool, 1, &cmd);
    vkFreeMemory(ctx->device, memory, NULL);
    vkDestroyBuffer(ctx->device, buffer, NULL);
    return false;
  }
  capture_job.buffer = buffer;
  capture_job.memory = memory;
  capture_job.cmd = cmd;
  capture_job.fence = fence;
  capture_job.capacity = size;
  return true;
}

void kill_photos_capture_ui(tenv* env) {
  tuser_data* usr = env->usr;
  if (!usr->usrs.save_kill_photos || !usr->gdata.kill_capture_pending ||
      capture_job.busy)
    return;

  tcontext* ctx = env->ctx;
  renderer* r = usr->r;
  if (!r || r->size[0] <= 0 || r->size[1] <= 0) {
    usr->gdata.kill_capture_pending = false;
    return;
  }

  // The offscreen game image never contains HUD or controls, so the photo is
  // taken from it: no need to hide anything on screen (no flicker).
  // Index 6 is "Full screen": the whole image, no crop.
  static const float aspects[] = {1.0f,        16.0f / 9.0f, 9.0f / 16.0f,
                                  16.0f / 10.0f, 4.0f / 3.0f, 3.0f / 2.0f};
  int aspect_idx = usr->usrs.kill_photo_aspect;
  if (aspect_idx < 0 || aspect_idx > 6) aspect_idx = 0;
  float max_w = r->size[0] * 0.90f;
  float max_h = r->size[1] * 0.90f;
  float crop_w = max_w;
  float crop_h = max_w;
  if (aspect_idx == 6) {
    crop_w = (float)r->size[0];
    crop_h = (float)r->size[1];
  } else {
    float aspect = aspects[aspect_idx];
    crop_h = max_w / aspect;
    if (crop_h > max_h) {
      crop_h = max_h;
      crop_w = max_h * aspect;
    }
  }
  uint32_t width = (uint32_t)crop_w & ~1u;
  uint32_t height = (uint32_t)crop_h & ~1u;
  if (width < 2 || height < 2) {
    usr->gdata.kill_capture_pending = false;
    return;
  }
  uint32_t offset_x = (uint32_t)((r->size[0] - (int)width) * 0.5f);
  uint32_t offset_y = (uint32_t)((r->size[1] - (int)height) * 0.5f);
  VkDeviceSize row_bytes = (width * 4 + 255) & ~(VkDeviceSize)255;
  VkDeviceSize buffer_size = row_bytes * height;
  // Allocate for the whole image once, so any ratio fits later.
  VkDeviceSize max_row =
      ((VkDeviceSize)r->size[0] * 4 + 255) & ~(VkDeviceSize)255;
  if (!_ensure_resources(ctx, max_row * (VkDeviceSize)r->size[1])) {
    usr->gdata.kill_capture_pending = false;
    return;
  }
  if (buffer_size > capture_job.capacity) {
    usr->gdata.kill_capture_pending = false;
    return;
  }

  capture_job.width = width;
  capture_job.height = height;
  capture_job.row_bytes = row_bytes;
  capture_job.buffer_size = buffer_size;
  capture_job.kill_count = usr->gdata.data.kills;
  capture_job.rank = usr->gdata.data.rank;
  capture_job.total = usr->gdata.data.slither_count;
  capture_job.score = usr->gdata.data.score;
  r_size_h = (float)r->size[1];
  capture_job.format = usr->usrs.kill_photo_format;

  // Names and the assist line are ImGui-drawn, so they are not in the
  // captured image: collect them here and let Java paint them on the photo.
  game_data* gdata = &usr->gdata;
  float sx = (float)r->size[0] / (float)ctx->size[0];
  float sy = (float)r->size[1] / (float)ctx->size[1];
  float half_w = ctx->size[0] * 0.5f;
  float half_h = ctx->size[1] * 0.5f;
  capture_job.name_count = 0;
  int snakes_len = tdarray_length(gdata->data.snakes);
  if (usr->usrs.hotkeys[HOTKEY_SHOW_NAMES].active) {
    for (int i = 0; i < snakes_len && capture_job.name_count < KILL_PHOTO_MAX_NAMES;
         i++) {
      snake* o = gdata->data.snakes + i;
      if (!o->iiv || o->id == gdata->data.snake_id) continue;
      float nx = half_w + (o->xx + o->fx - gdata->data.view_xx) * gdata->data.gsc;
      // Same offset as the in-game label: below the head.
      float ny = half_h + (o->yy + o->fy - gdata->data.view_yy) * gdata->data.gsc +
                 32.0f + 11.0f * o->sc * gdata->data.gsc;
      float ix = nx * sx - (float)offset_x;
      float iy = ny * sy - (float)offset_y;
      if (ix < 0 || iy < 0 || ix > (float)width || iy > (float)height) continue;
      int k = capture_job.name_count;
      strncpy(capture_job.name_text[k], o->nk, MAX_NICKNAME_LEN);
      capture_job.name_text[k][MAX_NICKNAME_LEN] = 0;
      capture_job.name_xy[k][0] = ix;
      capture_job.name_xy[k][1] = iy;
      vec3s* sc = gdata->cg_colors +
                  (o->cusk ? o->cusk_data[0] : gdata->default_skins[o->cv][1]);
      // Same 0.6 lerp toward white the game uses, so dark skins stay legible.
      capture_job.name_rgb[k][0] = sc->x + (1.0f - sc->x) * 0.6f;
      capture_job.name_rgb[k][1] = sc->y + (1.0f - sc->y) * 0.6f;
      capture_job.name_rgb[k][2] = sc->z + (1.0f - sc->z) * 0.6f;
      capture_job.name_count++;
    }
  }
  capture_job.assist_line[0] = 0.0f;
  capture_job.assist_thickness = 2.0f;
  if (usr->usrs.hotkeys[HOTKEY_ASSIST].active && snakes_len > 0) {
    snake* me = gdata->data.snakes + (snakes_len - 1);
    float aim_scale =
        usr->usrs.control_mode == TOUCH_CONTROL_JOYSTICK ? 2.5f : 1.0f;
    float x1 = half_w + (me->xx + me->fx - gdata->data.view_xx) * gdata->data.gsc;
    float y1 = half_h + (me->yy + me->fy - gdata->data.view_yy) * gdata->data.gsc;
    float x2 = half_w + usr->tcontrols.aim[0] * aim_scale;
    float y2 = half_h + usr->tcontrols.aim[1] * aim_scale;
    if (usr->usrs.control_mode == TOUCH_CONTROL_ARROW) {
      // Mirror the on-screen assist line (ui_overlay.c): the arrow sprite is
      // drawn a fixed distance ahead of the aim point, so the line must end
      // at its center, not at the raw aim point.
      float alen = sqrtf(usr->tcontrols.aim[0] * usr->tcontrols.aim[0] +
                         usr->tcontrols.aim[1] * usr->tcontrols.aim[1]);
      if (alen > 1.0f) {
        float off = ctx->size[1] * 0.06f;
        x2 += usr->tcontrols.aim[0] / alen * off;
        y2 += usr->tcontrols.aim[1] / alen * off;
      }
    }
    capture_job.assist_line[0] = 1.0f;
    capture_job.assist_line[1] = x1 * sx - (float)offset_x;
    capture_job.assist_line[2] = y1 * sy - (float)offset_y;
    capture_job.assist_line[3] = x2 * sx - (float)offset_x;
    capture_job.assist_line[4] = y2 * sy - (float)offset_y;
    capture_job.assist_line[5] = usr->usrs.laser_color[0];
    capture_job.assist_line[6] = usr->usrs.laser_color[1];
    capture_job.assist_line[7] = usr->usrs.laser_color[2];
    capture_job.assist_thickness = usr->usrs.laser_thickness * sy > 1.0f
                                       ? usr->usrs.laser_thickness * sy
                                       : 1.0f;
  }

  capture_job.busy = true;
  capture_job.submitted = false;
  capture_job.png_ready = 0;
  usr->gdata.kill_capture_pending = false;

  VkImage game_image = r->images[ctx->current_frame].color;
  vkResetFences(ctx->device, 1, &capture_job.fence);
  vkResetCommandBuffer(capture_job.cmd, 0);
  vkBeginCommandBuffer(
      capture_job.cmd,
      &(VkCommandBufferBeginInfo){
          .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO});

  VkImageMemoryBarrier to_src = {
      .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
      .srcAccessMask = VK_ACCESS_SHADER_READ_BIT,
      .dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT,
      .oldLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
      .newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
      .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
      .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
      .image = game_image,
      .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
  vkCmdPipelineBarrier(capture_job.cmd, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
                       VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1,
                       &to_src);
  vkCmdCopyImageToBuffer(
      capture_job.cmd, game_image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
      capture_job.buffer, 1,
      &(VkBufferImageCopy){
          .bufferOffset = 0,
          .bufferRowLength = (uint32_t)(row_bytes / 4),
          .bufferImageHeight = height,
          .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
          .imageOffset = {offset_x, offset_y, 0},
          .imageExtent = {width, height, 1}});
  VkImageMemoryBarrier to_shader = to_src;
  to_shader.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
  to_shader.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
  to_shader.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
  to_shader.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
  vkCmdPipelineBarrier(capture_job.cmd, VK_PIPELINE_STAGE_TRANSFER_BIT,
                       VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, NULL, 0,
                       NULL, 1, &to_shader);
  vkEndCommandBuffer(capture_job.cmd);

  ctx->pre_present_hook = _submit_copy;
  ctx->pre_present_userdata = ctx;
}

// Growable memory sink for the JPEG encoder (stb has no jpg-to-mem).
typedef struct mem_writer {
  unsigned char* data;
  int size;
  int cap;
} mem_writer;

static void _mem_write(void* context, void* data, int size) {
  mem_writer* w = (mem_writer*)context;
  // Guard the int arithmetic below: a wrap would under-allocate and then
  // memcpy past the end of the heap buffer.
  if (size <= 0 || w->size > INT_MAX - size) return;
  int needed = w->size + size;
  if (needed > w->cap) {
    int cap = w->cap ? w->cap : 4096;
    while (cap < needed) {
      if (cap > INT_MAX / 2) {
        cap = needed;
        break;
      }
      cap *= 2;
    }
    unsigned char* grown = realloc(w->data, (size_t)cap);
    if (!grown) return;
    w->data = grown;
    w->cap = cap;
  }
  memcpy(w->data + w->size, data, (size_t)size);
  w->size = needed;
}

static void* _kill_worker(void* unused) {
  (void)unused;
  tcontext* ctx = worker_ctx;
  vkWaitForFences(ctx->device, 1, &capture_job.fence, VK_TRUE, UINT64_MAX);

  void* mapped = NULL;
  if (vkMapMemory(ctx->device, capture_job.memory, 0, capture_job.buffer_size,
                  0, &mapped) == VK_SUCCESS) {
    int width = (int)capture_job.width;
    int height = (int)capture_job.height;
    unsigned char* tight = malloc((size_t)width * height * 4);
    if (tight) {
      for (int y = 0; y < height; y++) {
        memcpy(tight + (size_t)y * width * 4,
               (const unsigned char*)mapped + (size_t)y * capture_job.row_bytes,
               (size_t)width * 4);
      }
      // The offscreen image keeps the blended alpha, but the on-screen view
      // forces it to one: do the same or transparent white areas (food glow,
      // shadows) show up as white boxes in the photo.
      for (size_t i = 0; i < (size_t)width * height; i++) tight[i * 4 + 3] = 255;
      int out_size = 0;
      unsigned char* out = NULL;
      if (capture_job.format == 1) {
        mem_writer writer = {0};
        if (stbi_write_jpg_to_func(_mem_write, &writer, width, height, 4,
                                  tight, 92)) {
          out = writer.data;
          out_size = writer.size;
        } else {
          free(writer.data);
        }
      } else {
        out = stbi_write_png_to_mem(tight, width * 4, width, height, 4,
                                   &out_size);
      }
      if (out && out_size > 0) {
        capture_job.png = out;
        capture_job.png_size = out_size;
      }
      free(tight);
    }
    vkUnmapMemory(ctx->device, capture_job.memory);
  }
  __atomic_store_n(&capture_job.png_ready, 1, __ATOMIC_RELEASE);
  return NULL;
}

static void _submit_copy(void* data) {
  tcontext* ctx = (tcontext*)data;
  if (!capture_job.busy || capture_job.submitted) return;
  VkSubmitInfo submit = {
      .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
      .commandBufferCount = 1,
      .pCommandBuffers = &capture_job.cmd};
  if (vkQueueSubmit(ctx->queue, 1, &submit, capture_job.fence) != VK_SUCCESS) {
    capture_job.busy = false;
    return;
  }
  capture_job.submitted = true;
  worker_ctx = ctx;
  pthread_t thread;
  if (pthread_create(&thread, NULL, _kill_worker, NULL) == 0) {
    // Joined in kill_photos_finish/kill_photos_destroy before the resources
    // the worker uses are freed.
    kill_thread = thread;
    kill_thread_valid = true;
  } else {
    vkWaitForFences(ctx->device, 1, &capture_job.fence, VK_TRUE, UINT64_MAX);
    capture_job.busy = false;
    capture_job.submitted = false;
  }
}

void kill_photos_submit(tenv* env) {
  // Submission happens in tcontext's pre-present hook, before presentation.
  (void)env;
}

void kill_photos_finish(tenv* env) {
  if (!capture_job.busy ||
      !__atomic_load_n(&capture_job.png_ready, __ATOMIC_ACQUIRE))
    return;

  if (capture_job.png && capture_job.png_size > 0) {
    JNIEnv* jni = _kill_jni_env();
    jobject activity = tandroid_activity();
    if (jni && activity) {
      const char* names[KILL_PHOTO_MAX_NAMES];
      for (int i = 0; i < capture_job.name_count; i++)
        names[i] = capture_job.name_text[i];
      kill_photo_hud hud = {
          .name_count = capture_job.name_count,
          .names = names,
          .name_xy = &capture_job.name_xy[0][0],
          .name_rgb = &capture_job.name_rgb[0][0],
          .assist_line = capture_job.assist_line,
          .assist_thickness = capture_job.assist_thickness,
          .name_px = (float)r_size_h * 0.015f,
      };
      kill_photo_save(jni, activity, capture_job.png, capture_job.png_size,
                      capture_job.format, capture_job.kill_count,
                      capture_job.rank, capture_job.total, capture_job.score,
                      env->usr->usrs.nickname, &hud);
    }
    tandroid_jni_env_release(jni);
    free(capture_job.png);
  }
  capture_job.png = NULL;
  capture_job.png_size = 0;
  capture_job.png_ready = 0;
  capture_job.busy = false;
  capture_job.submitted = false;
  if (kill_thread_valid) {
    pthread_join(kill_thread, NULL);
    kill_thread_valid = false;
  }
}

// Releases every Vulkan/CPU resource owned by the capture path. Must run
// before tcontext_destroy (the command buffer lives in ctx->cmd_pool).
void kill_photos_destroy(tenv* env) {
  tcontext* ctx = env->ctx;
  if (!ctx) return;
  // The worker waits on this fence before mapping: wait for the GPU copy so
  // it can finish instead of reading a buffer we are about to free.
  if (capture_job.submitted)
    vkWaitForFences(ctx->device, 1, &capture_job.fence, VK_TRUE, UINT64_MAX);
  if (kill_thread_valid) {
    pthread_join(kill_thread, NULL);
    kill_thread_valid = false;
  }
  if (ctx->pre_present_hook == _submit_copy) {
    ctx->pre_present_hook = NULL;
    ctx->pre_present_userdata = NULL;
  }
  if (capture_job.buffer != VK_NULL_HANDLE)
    vkDestroyBuffer(ctx->device, capture_job.buffer, NULL);
  if (capture_job.memory != VK_NULL_HANDLE)
    vkFreeMemory(ctx->device, capture_job.memory, NULL);
  if (capture_job.cmd != VK_NULL_HANDLE)
    vkFreeCommandBuffers(ctx->device, ctx->cmd_pool, 1, &capture_job.cmd);
  if (capture_job.fence != VK_NULL_HANDLE)
    vkDestroyFence(ctx->device, capture_job.fence, NULL);
  free(capture_job.png);
  memset(&capture_job, 0, sizeof(capture_job));
}

#else  // !__ANDROID__

void kill_photos_request_permission(void) {}
void kill_photos_capture_ui(tenv* env) { (void)env; }
void kill_photos_submit(tenv* env) { (void)env; }
void kill_photos_finish(tenv* env) { (void)env; }
void kill_photos_destroy(tenv* env) { (void)env; }

#endif
