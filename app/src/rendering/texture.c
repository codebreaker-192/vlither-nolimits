#include "texture.h"
#include <external/stb/stb_image.h>
#include <string.h>

#ifdef __ANDROID__
#include <android/log.h>
#define TEXLOG(...) \
  __android_log_print(ANDROID_LOG_INFO, "VlitherTex", __VA_ARGS__)
#else
#define TEXLOG(...) ((void)0)
#endif

typedef struct {
  uint32_t gl_format;
  VkFormat vk_format;
} compressed_gl_format;

// GL internal formats of the compressed KTX variants. The block size is read
// from the file header, so adding e.g. a 10x10 or 12x12 ASTC variant needs no
// loader change.
static const compressed_gl_format k_compressed_formats[] = {
    {0x93B0, VK_FORMAT_ASTC_4x4_UNORM_BLOCK},
    {0x93B1, VK_FORMAT_ASTC_5x4_UNORM_BLOCK},
    {0x93B2, VK_FORMAT_ASTC_5x5_UNORM_BLOCK},
    {0x93B3, VK_FORMAT_ASTC_6x5_UNORM_BLOCK},
    {0x93B4, VK_FORMAT_ASTC_6x6_UNORM_BLOCK},
    {0x93B5, VK_FORMAT_ASTC_8x5_UNORM_BLOCK},
    {0x93B6, VK_FORMAT_ASTC_8x6_UNORM_BLOCK},
    {0x93B7, VK_FORMAT_ASTC_8x8_UNORM_BLOCK},
    {0x93B8, VK_FORMAT_ASTC_10x5_UNORM_BLOCK},
    {0x93B9, VK_FORMAT_ASTC_10x6_UNORM_BLOCK},
    {0x93BA, VK_FORMAT_ASTC_10x8_UNORM_BLOCK},
    {0x93BB, VK_FORMAT_ASTC_10x10_UNORM_BLOCK},
    {0x93BC, VK_FORMAT_ASTC_12x10_UNORM_BLOCK},
    {0x93BD, VK_FORMAT_ASTC_12x12_UNORM_BLOCK},
    {0x8E8C, VK_FORMAT_BC7_UNORM_BLOCK},
};

static VkFormat gl_internal_to_vk(uint32_t gl_format) {
  for (size_t i = 0;
       i < sizeof(k_compressed_formats) / sizeof(k_compressed_formats[0]); i++) {
    if (k_compressed_formats[i].gl_format == gl_format)
      return k_compressed_formats[i].vk_format;
  }
  return VK_FORMAT_UNDEFINED;
}

static bool texture_format_supported(tcontext* ctx, VkFormat format) {
  VkFormatProperties props;
  vkGetPhysicalDeviceFormatProperties(ctx->ph_device, format, &props);
  return (props.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT) &&
         (props.optimalTilingFeatures & VK_FORMAT_FEATURE_TRANSFER_DST_BIT);
}

// Loads a KTX1 file holding a full compressed mip chain. Returns NULL if the
// file is missing or malformed so the caller can fall back to PNG.
static texture* create_ktx_texture(tcontext* ctx, const char* filename) {
  size_t file_size = 0;
  void* file_data = tload_file(filename, &file_size);
  if (!file_data) return NULL;

  const uint8_t* bytes = (const uint8_t*)file_data;
  const uint8_t identifier[12] = {0xAB, 'K',  'T',  'X', ' ', '1',
                                 '1',  0xBB, '\r', '\n', 0x1A, '\n'};
  if (file_size < 64 || memcmp(bytes, identifier, 12) != 0) {
    tfree_file(file_data);
    return NULL;
  }

  uint32_t header[13];
  memcpy(header, bytes + 12, sizeof(header));
  uint32_t endianness = header[0];
  uint32_t gl_internal_format = header[4];
  uint32_t width = header[6];
  uint32_t height = header[7];
  uint32_t depth = header[8];
  uint32_t array_elements = header[9];
  uint32_t faces = header[10];
  uint32_t mip_count = header[11];
  uint32_t kv_bytes = header[12];

  VkFormat format = gl_internal_to_vk(gl_internal_format);
  if (endianness != 0x04030201 || format == VK_FORMAT_UNDEFINED ||
      !texture_format_supported(ctx, format) || depth != 0 ||
      array_elements != 0 || faces != 1 || width == 0 || height == 0 ||
      mip_count == 0) {
    tfree_file(file_data);
    return NULL;
  }

  TEXLOG("%s: %ux%u, %u mips, vk format %d", filename, width, height, mip_count,
         (int)format);

  const uint8_t* cursor = bytes + 64 + kv_bytes;
  const uint8_t* end = bytes + file_size;
  const uint8_t** mip_data = malloc(mip_count * sizeof(uint8_t*));
  uint32_t* mip_sizes = malloc(mip_count * sizeof(uint32_t));
  bool valid = true;
  for (uint32_t i = 0; i < mip_count; i++) {
    if (cursor + 4 > end) {
      valid = false;
      break;
    }
    uint32_t image_size = 0;
    memcpy(&image_size, cursor, 4);
    cursor += 4;
    if (cursor + image_size > end) {
      valid = false;
      break;
    }
    mip_data[i] = cursor;
    mip_sizes[i] = image_size;
    cursor += image_size;
    cursor += (4 - (image_size % 4)) % 4;  // KTX mip padding
  }
  if (!valid) {
    free(mip_data);
    free(mip_sizes);
    tfree_file(file_data);
    return NULL;
  }

  texture* r = malloc(sizeof(texture));
  VkResult result = vmaCreateImage(
      ctx->allocator,
      &(VkImageCreateInfo){
          .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
          .pNext = NULL,
          .flags = 0,
          .imageType = VK_IMAGE_TYPE_2D,
          .format = format,
          .extent = {width, height, 1},
          .mipLevels = mip_count,
          .arrayLayers = 1,
          .samples = VK_SAMPLE_COUNT_1_BIT,
          .tiling = VK_IMAGE_TILING_OPTIMAL,
          .usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
          .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
          .queueFamilyIndexCount = 0,
          .pQueueFamilyIndices = NULL,
          .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED},
      &(VmaAllocationCreateInfo){
          .flags = 0, .usage = VMA_MEMORY_USAGE_AUTO, .priority = 1.0f},
      &r->image, &r->memory, NULL);
  if (result != VK_SUCCESS) {
    free(r);
    free(mip_data);
    free(mip_sizes);
    tfree_file(file_data);
    return NULL;
  }

  size_t total = 0;
  for (uint32_t i = 0; i < mip_count; i++) total += mip_sizes[i];

  VkBuffer staging_buffer;
  VmaAllocation staging_memory;
  VmaAllocationInfo staging_info;
  result = vmaCreateBuffer(
      ctx->allocator,
      &(VkBufferCreateInfo){.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
                            .pNext = NULL,
                            .flags = 0,
                            .size = total,
                            .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                            .sharingMode = VK_SHARING_MODE_EXCLUSIVE},
      &(VmaAllocationCreateInfo){
          .flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
                   VMA_ALLOCATION_CREATE_MAPPED_BIT,
          .usage = VMA_MEMORY_USAGE_AUTO},
      &staging_buffer, &staging_memory, &staging_info);

  size_t offset = 0;
  for (uint32_t i = 0; i < mip_count; i++) {
    memcpy((uint8_t*)staging_info.pMappedData + offset, mip_data[i],
           mip_sizes[i]);
    offset += mip_sizes[i];
  }

  vkResetCommandBuffer(ctx->transfer_cmd, 0);
  vkBeginCommandBuffer(ctx->transfer_cmd,
                       &(VkCommandBufferBeginInfo){
                           .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
                           .pNext = NULL,
                           .flags = 0,
                           .pInheritanceInfo = NULL});
  vkCmdPipelineBarrier(
      ctx->transfer_cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
      VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1,
      &(VkImageMemoryBarrier){
          .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
          .pNext = NULL,
          .srcAccessMask = VK_ACCESS_NONE,
          .dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
          .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
          .newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
          .srcQueueFamilyIndex = ctx->queue_family,
          .dstQueueFamilyIndex = ctx->queue_family,
          .image = r->image,
          .subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                               .baseMipLevel = 0,
                               .levelCount = mip_count,
                               .baseArrayLayer = 0,
                               .layerCount = 1}});

  offset = 0;
  for (uint32_t i = 0; i < mip_count; i++) {
    vkCmdCopyBufferToImage(
        ctx->transfer_cmd, staging_buffer, r->image,
        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1,
        &(VkBufferImageCopy){
            .bufferOffset = offset,
            .bufferRowLength = 0,
            .bufferImageHeight = 0,
            .imageSubresource = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                                 .mipLevel = i,
                                 .baseArrayLayer = 0,
                                 .layerCount = 1},
            .imageOffset = {0, 0, 0},
            .imageExtent = {GLM_MAX(1u, width >> i), GLM_MAX(1u, height >> i),
                            1}});
    offset += mip_sizes[i];
  }

  vkCmdPipelineBarrier(
      ctx->transfer_cmd, VK_PIPELINE_STAGE_TRANSFER_BIT,
      VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, NULL, 0, NULL, 1,
      &(VkImageMemoryBarrier){
          .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
          .pNext = NULL,
          .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
          .dstAccessMask = VK_ACCESS_SHADER_READ_BIT,
          .oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
          .newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
          .srcQueueFamilyIndex = ctx->queue_family,
          .dstQueueFamilyIndex = ctx->queue_family,
          .image = r->image,
          .subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                               .baseMipLevel = 0,
                               .levelCount = mip_count,
                               .baseArrayLayer = 0,
                               .layerCount = 1}});
  vkEndCommandBuffer(ctx->transfer_cmd);

  VkResult submit_result = vkQueueSubmit(
      ctx->queue, 1,
      &(VkSubmitInfo){.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
                      .pNext = NULL,
                      .commandBufferCount = 1,
                      .pCommandBuffers = &ctx->transfer_cmd},
      ctx->transfer_fence);
  VkResult wait_result = vkWaitForFences(ctx->device, 1, &ctx->transfer_fence,
                                        VK_TRUE, 5000000000ULL);
  vkResetFences(ctx->device, 1, &ctx->transfer_fence);

  vmaDestroyBuffer(ctx->allocator, staging_buffer, staging_memory);
  free(mip_data);
  free(mip_sizes);
  free(file_data);

  if (submit_result != VK_SUCCESS || wait_result != VK_SUCCESS) {
    vmaDestroyImage(ctx->allocator, r->image, r->memory);
    free(r);
    return NULL;
  }

  // ASTC decoded to plain 8-bit: same look for 8-bit art, less bandwidth
  // and power on mobile.
  VkImageViewASTCDecodeModeEXT decode = {
      .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_ASTC_DECODE_MODE_EXT,
      .pNext = NULL,
      .decodeMode = VK_FORMAT_R8G8B8A8_UNORM};
  bool is_astc = format >= VK_FORMAT_ASTC_4x4_UNORM_BLOCK &&
                 format <= VK_FORMAT_ASTC_12x12_SRGB_BLOCK;
  vkCreateImageView(
      ctx->device,
      &(VkImageViewCreateInfo){
          .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
          .pNext = (ctx->astc_decode_mode && is_astc) ? &decode : NULL,
          .flags = 0,
          .image = r->image,
          .viewType = VK_IMAGE_VIEW_TYPE_2D,
          .format = format,
          .components = {VK_COMPONENT_SWIZZLE_IDENTITY,
                         VK_COMPONENT_SWIZZLE_IDENTITY,
                         VK_COMPONENT_SWIZZLE_IDENTITY,
                         VK_COMPONENT_SWIZZLE_IDENTITY},
          .subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                               .baseMipLevel = 0,
                               .levelCount = mip_count,
                               .baseArrayLayer = 0,
                               .layerCount = 1}},
      NULL, &r->view);

  r->size[0] = width;
  r->size[1] = height;
  return r;
}

// Tries the precompressed variants next to the PNG (ASTC first, then BC7).
static texture* try_create_compressed_texture(tcontext* ctx,
                                             const char* png_filename) {
  char base[512];
  snprintf(base, sizeof(base), "%s", png_filename);
  char* dot = strrchr(base, '.');
  if (dot) *dot = '\0';

  char path[600];
  // Each platform samples its native format: ASTC on mobile, BC7 on desktop.
  // The actual block size is read from the KTX header.
#ifdef __ANDROID__
  const char* suffixes[] = {".astc.ktx", ".bc7.ktx"};
#else
  const char* suffixes[] = {".bc7.ktx", ".astc.ktx"};
#endif

  for (size_t i = 0; i < sizeof(suffixes) / sizeof(suffixes[0]); i++) {
    snprintf(path, sizeof(path), "%s%s", base, suffixes[i]);
    texture* t = create_ktx_texture(ctx, path);
    if (t) return t;
  }
  return NULL;
}

texture* create_mipmap_texture(tcontext* ctx, const char* filename) {
  texture* compressed = try_create_compressed_texture(ctx, filename);
  if (compressed) return compressed;

  texture* r = malloc(sizeof(texture));

  VkBuffer staging_buffer = VK_NULL_HANDLE;
  VmaAllocation staging_memory = VK_NULL_HANDLE;
  VmaAllocationInfo staging_info = {0};

  int w = 0, h = 0, c = 0;
  size_t file_size = 0;
  void* file_data = tload_file(filename, &file_size);
  stbi_uc* data = NULL;
  if (file_data) {
    data = stbi_load_from_memory((const stbi_uc*)file_data, (int)file_size, &w, &h, &c, 4);
    tfree_file(file_data);
  }
  // Missing or corrupt image: never create a 0-sized buffer or memcpy from
  // NULL.
  if (!data || w <= 0 || h <= 0) {
    stbi_image_free(data);
    free(r);
    return NULL;
  }
  VkFormatProperties fmt_props;
  vkGetPhysicalDeviceFormatProperties(ctx->ph_device, VK_FORMAT_R8G8B8A8_UNORM,
                                      &fmt_props);
  bool can_blit =
      (fmt_props.optimalTilingFeatures & VK_FORMAT_FEATURE_BLIT_SRC_BIT) &&
      (fmt_props.optimalTilingFeatures & VK_FORMAT_FEATURE_BLIT_DST_BIT) &&
      (fmt_props.optimalTilingFeatures &
       VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT);
  int mip_levels = can_blit ? (uint32_t)(floorf(log2f(GLM_MAX(w, h))) + 1) : 1;


  VkResult tex_result = vmaCreateBuffer(
      ctx->allocator,
      &(VkBufferCreateInfo){.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
                            .pNext = NULL,
                            .flags = 0,
                            .size = w * h * 4,
                            .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                            .sharingMode = VK_SHARING_MODE_EXCLUSIVE},
      &(VmaAllocationCreateInfo){
          .flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
                   VMA_ALLOCATION_CREATE_MAPPED_BIT,
          .usage = VMA_MEMORY_USAGE_AUTO},
      &staging_buffer, &staging_memory, &staging_info);
  if (tex_result != VK_SUCCESS || !staging_info.pMappedData) {
    if (tex_result == VK_SUCCESS)
      vmaDestroyBuffer(ctx->allocator, staging_buffer, staging_memory);
    stbi_image_free(data);
    free(r);
    return NULL;
  }

  memcpy(staging_info.pMappedData, data, w * h * 4);
  stbi_image_free(data);

  tex_result = vmaCreateImage(
      ctx->allocator,
      &(VkImageCreateInfo){.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
                           .pNext = NULL,
                           .flags = 0,
                           .imageType = VK_IMAGE_TYPE_2D,
                           .format = VK_FORMAT_R8G8B8A8_UNORM,
                           .extent = {w, h, 1},
                           .mipLevels = mip_levels,
                           .arrayLayers = 1,
                           .samples = VK_SAMPLE_COUNT_1_BIT,
                           .tiling = VK_IMAGE_TILING_OPTIMAL,
                           .usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT |
                                    VK_IMAGE_USAGE_SAMPLED_BIT,
                           .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
                           .queueFamilyIndexCount = 0,
                           .pQueueFamilyIndices = NULL,
                           .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED},
      &(VmaAllocationCreateInfo){
          .flags = 0, .usage = VMA_MEMORY_USAGE_AUTO, .priority = 1.0f},
      &r->image, &r->memory, NULL);
  if (tex_result != VK_SUCCESS) {
    vmaDestroyBuffer(ctx->allocator, staging_buffer, staging_memory);
    free(r);
    return NULL;
  }

  vkResetCommandBuffer(ctx->transfer_cmd, 0);
  vkBeginCommandBuffer(ctx->transfer_cmd,
                       &(VkCommandBufferBeginInfo){
                           .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
                           .pNext = NULL,
                           .flags = 0,
                           .pInheritanceInfo = NULL});
  vkCmdPipelineBarrier(
      ctx->transfer_cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
      VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1,
      &(VkImageMemoryBarrier){
          .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
          .pNext = NULL,
          .srcAccessMask = VK_ACCESS_NONE,
          .dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
          .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
          .newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
          .srcQueueFamilyIndex = ctx->queue_family,
          .dstQueueFamilyIndex = ctx->queue_family,
          .image = r->image,
          .subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                               .baseMipLevel = 0,
                               .levelCount = 1,
                               .baseArrayLayer = 0,
                               .layerCount = 1}});
  vkCmdCopyBufferToImage(
      ctx->transfer_cmd, staging_buffer, r->image,
      VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &(VkBufferImageCopy){
        .bufferOffset = 0,
        .bufferRowLength = 0,
        .bufferImageHeight = 0,
        .imageSubresource = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                             .mipLevel = 0,
                             .baseArrayLayer = 0,
                             .layerCount = 1},
        .imageOffset = {0, 0, 0},
        .imageExtent = {w, h, 1}});

  vkCmdPipelineBarrier(
      ctx->transfer_cmd, VK_PIPELINE_STAGE_TRANSFER_BIT,
      VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1,
      &(VkImageMemoryBarrier){
          .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
          .pNext = NULL,
          .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
          .dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT,
          .oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
          .newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
          .srcQueueFamilyIndex = ctx->queue_family,
          .dstQueueFamilyIndex = ctx->queue_family,
          .image = r->image,
          .subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                               .baseMipLevel = 0,
                               .levelCount = 1,
                               .baseArrayLayer = 0,
                               .layerCount = 1}});

  for (int i = 1; i < mip_levels; i++) {
    vkCmdPipelineBarrier(
      ctx->transfer_cmd, VK_PIPELINE_STAGE_TRANSFER_BIT,
      VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1,
      &(VkImageMemoryBarrier){
          .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
          .pNext = NULL,
          .srcAccessMask = VK_ACCESS_NONE,
          .dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT,
          .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
          .newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
          .srcQueueFamilyIndex = ctx->queue_family,
          .dstQueueFamilyIndex = ctx->queue_family,
          .image = r->image,
          .subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                               .baseMipLevel = i,
                               .levelCount = 1,
                               .baseArrayLayer = 0,
                               .layerCount = 1}});

    vkCmdBlitImage(ctx->transfer_cmd, r->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, r->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &(VkImageBlit){
      .srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, i - 1, 0, 1},
      .srcOffsets = {{0, 0, 0}, {(int32_t)GLM_MAX(1, w >> (i - 1)), (int32_t)GLM_MAX(1, h >> (i - 1)), 1}},
      .dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, i, 0, 1},
      .dstOffsets = {{0, 0, 0}, {(int32_t)GLM_MAX(1, w >> i), (int32_t)GLM_MAX(1, h >> i), 1}}
    }, VK_FILTER_LINEAR);

    vkCmdPipelineBarrier(
      ctx->transfer_cmd, VK_PIPELINE_STAGE_TRANSFER_BIT,
      VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1,
      &(VkImageMemoryBarrier){
          .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
          .pNext = NULL,
          .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
          .dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT,
          .oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
          .newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
          .srcQueueFamilyIndex = ctx->queue_family,
          .dstQueueFamilyIndex = ctx->queue_family,
          .image = r->image,
          .subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                               .baseMipLevel = i,
                               .levelCount = 1,
                               .baseArrayLayer = 0,
                               .layerCount = 1}});
  }

  vkCmdPipelineBarrier(
      ctx->transfer_cmd, VK_PIPELINE_STAGE_TRANSFER_BIT,
      VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, NULL, 0, NULL, 1,
      &(VkImageMemoryBarrier){
          .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
          .pNext = NULL,
          .srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT,
          .dstAccessMask = VK_ACCESS_SHADER_READ_BIT,
          .oldLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
          .newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
          .srcQueueFamilyIndex = ctx->queue_family,
          .dstQueueFamilyIndex = ctx->queue_family,
          .image = r->image,
          .subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                               .baseMipLevel = 0,
                               .levelCount = mip_levels,
                               .baseArrayLayer = 0,
                               .layerCount = 1}});
                               
  vkEndCommandBuffer(ctx->transfer_cmd);

  VkResult tex_submit = vkQueueSubmit(
      ctx->queue, 1,
      &(VkSubmitInfo){.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
                      .pNext = NULL,
                      .commandBufferCount = 1,
                      .pCommandBuffers = &ctx->transfer_cmd},
      ctx->transfer_fence);
  VkResult tex_wait =
      vkWaitForFences(ctx->device, 1, &ctx->transfer_fence, VK_TRUE, 5000000000ULL);
  if (tex_submit != VK_SUCCESS || tex_wait != VK_SUCCESS) {
    // Drain the queue before freeing anything it may still be reading.
    vkQueueWaitIdle(ctx->queue);
    vkResetFences(ctx->device, 1, &ctx->transfer_fence);
    vmaDestroyBuffer(ctx->allocator, staging_buffer, staging_memory);
    vmaDestroyImage(ctx->allocator, r->image, r->memory);
    free(r);
    return NULL;
  }
  vkResetFences(ctx->device, 1, &ctx->transfer_fence);

  vkCreateImageView(
      ctx->device,
      &(VkImageViewCreateInfo){
          .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
          .pNext = NULL,
          .flags = 0,
          .image = r->image,
          .viewType = VK_IMAGE_VIEW_TYPE_2D,
          .format = VK_FORMAT_R8G8B8A8_UNORM,
          .components = {VK_COMPONENT_SWIZZLE_IDENTITY,
                         VK_COMPONENT_SWIZZLE_IDENTITY,
                         VK_COMPONENT_SWIZZLE_IDENTITY,
                         VK_COMPONENT_SWIZZLE_IDENTITY},
          .subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                               .baseMipLevel = 0,
                               .levelCount = mip_levels,
                               .baseArrayLayer = 0,
                               .layerCount = 1}},
      NULL, &r->view);

  vmaDestroyBuffer(ctx->allocator, staging_buffer, staging_memory);

  r->size[0] = w;
  r->size[1] = h;

  return r;
}

texture* create_minimap_texture(tcontext* ctx, int width) {
  texture* r = malloc(sizeof(texture));
  vmaCreateImage(
      ctx->allocator,
      &(VkImageCreateInfo){
          .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
          .pNext = NULL,
          .flags = 0,
          .imageType = VK_IMAGE_TYPE_2D,
          .format = VK_FORMAT_R8_UNORM,
          .extent = {width, width, 1},
          .mipLevels = 1,
          .arrayLayers = 1,
          .samples = VK_SAMPLE_COUNT_1_BIT,
          .tiling = VK_IMAGE_TILING_OPTIMAL,
          .usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
          .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
          .queueFamilyIndexCount = 0,
          .pQueueFamilyIndices = NULL,
          .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED},
      &(VmaAllocationCreateInfo){
          .flags = 0, .usage = VMA_MEMORY_USAGE_AUTO, .priority = 1.0f},
      &r->image, &r->memory, NULL);

  vkResetCommandBuffer(ctx->transfer_cmd, 0);
  vkBeginCommandBuffer(ctx->transfer_cmd,
                       &(VkCommandBufferBeginInfo){
                           .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
                           .pNext = NULL,
                           .flags = 0,
                           .pInheritanceInfo = NULL});
  vkCmdPipelineBarrier(
      ctx->transfer_cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
      VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, NULL, 0, NULL, 1,
      &(VkImageMemoryBarrier){
          .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
          .pNext = NULL,
          .srcAccessMask = VK_ACCESS_NONE,
          .dstAccessMask = VK_ACCESS_SHADER_READ_BIT,
          .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
          .newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
          .srcQueueFamilyIndex = ctx->queue_family,
          .dstQueueFamilyIndex = ctx->queue_family,
          .image = r->image,
          .subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                               .baseMipLevel = 0,
                               .levelCount = 1,
                               .baseArrayLayer = 0,
                               .layerCount = 1}});

  vkEndCommandBuffer(ctx->transfer_cmd);

  VkResult tex_submit = vkQueueSubmit(
      ctx->queue, 1,
      &(VkSubmitInfo){.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
                      .pNext = NULL,
                      .commandBufferCount = 1,
                      .pCommandBuffers = &ctx->transfer_cmd},
      ctx->transfer_fence);
  if (tex_submit != VK_SUCCESS) {
    return NULL;
  }
  VkResult tex_wait =
      vkWaitForFences(ctx->device, 1, &ctx->transfer_fence, VK_TRUE, 5000000000ULL);
  if (tex_wait != VK_SUCCESS) {
    return NULL;
  }
  vkResetFences(ctx->device, 1, &ctx->transfer_fence);

  vkCreateImageView(
      ctx->device,
      &(VkImageViewCreateInfo){
          .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
          .pNext = NULL,
          .flags = 0,
          .image = r->image,
          .viewType = VK_IMAGE_VIEW_TYPE_2D,
          .format = VK_FORMAT_R8_UNORM,
          .components = {VK_COMPONENT_SWIZZLE_IDENTITY,
                         VK_COMPONENT_SWIZZLE_IDENTITY,
                         VK_COMPONENT_SWIZZLE_IDENTITY,
                         VK_COMPONENT_SWIZZLE_IDENTITY},
          .subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                               .baseMipLevel = 0,
                               .levelCount = 1,
                               .baseArrayLayer = 0,
                               .layerCount = 1}},
      NULL, &r->view);

  r->size[0] = width;
  r->size[1] = width;

  return r;
}

void destroy_texture(tcontext* ctx, texture* tex) {
  vkDestroyImageView(ctx->device, tex->view, NULL);
  vmaDestroyImage(ctx->allocator, tex->image, tex->memory);

  free(tex);
}
