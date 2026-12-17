// Host-side texture packer: PNG -> KTX1 with a full mip chain, compressed as
// ASTC (Android) and optionally BC7 (desktop). Not shipped in the app.
//
// Build ASTC only (no BC7 dependency):
//   g++ -O2 -std=c++17 -march=native tools/texpack.cpp <astcenc sources> \
//       -I thermite/src/external/stb -I <astcenc include> \
//       -lpthread -lm -o texpack
//
// Build with BC7 too:
//   ... -DTEXPACK_BC7 <bc7enc sources> ...
//
// Usage:
//   texpack <input.png> [output_base] [astc_block]
//   astc_block is WxH, default 8x8 (4x4, 5x4, ..., 12x12).

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include "astcenc.h"
#ifdef TEXPACK_BC7
#include "bc7enc.h"
#endif

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

static void write_u32(FILE* f, uint32_t v) { fwrite(&v, 4, 1, f); }

static bool write_ktx(const char* path, uint32_t gl_internal_format, int width,
                      int height,
                      const std::vector<std::vector<uint8_t>>& mips) {
  FILE* f = fopen(path, "wb");
  if (!f) {
    printf("cannot write %s\n", path);
    return false;
  }
  const uint8_t identifier[12] = {0xAB, 'K',  'T',  'X', ' ', '1',
                                 '1',  0xBB, '\r', '\n', 0x1A, '\n'};
  fwrite(identifier, 1, 12, f);
  write_u32(f, 0x04030201);  // endianness
  write_u32(f, 0);           // glType
  write_u32(f, 1);           // glTypeSize
  write_u32(f, 0);           // glFormat
  write_u32(f, gl_internal_format);
  write_u32(f, 0x1908);  // GL_RGBA base internal format
  write_u32(f, (uint32_t)width);
  write_u32(f, (uint32_t)height);
  write_u32(f, 0);  // pixelDepth
  write_u32(f, 0);  // numberOfArrayElements
  write_u32(f, 1);  // numberOfFaces
  write_u32(f, (uint32_t)mips.size());
  write_u32(f, 0);  // bytesOfKeyValueData

  for (const auto& mip : mips) {
    write_u32(f, (uint32_t)mip.size());
    fwrite(mip.data(), 1, mip.size(), f);
    size_t padding = (4 - (mip.size() % 4)) % 4;
    for (size_t i = 0; i < padding; i++) fputc(0, f);
  }
  fclose(f);
  return true;
}

static void downsample(const std::vector<uint8_t>& src, int sw, int sh,
                       std::vector<uint8_t>& dst, int& dw, int& dh) {
  dw = std::max(1, sw / 2);
  dh = std::max(1, sh / 2);
  dst.assign((size_t)dw * dh * 4, 0);
  for (int y = 0; y < dh; y++) {
    int y0 = y * sh / dh;
    int y1 = std::min(sh, (y + 1) * sh / dh);
    if (y1 <= y0) y1 = y0 + 1;
    for (int x = 0; x < dw; x++) {
      int x0 = x * sw / dw;
      int x1 = std::min(sw, (x + 1) * sw / dw);
      if (x1 <= x0) x1 = x0 + 1;
      uint32_t acc[4] = {0, 0, 0, 0};
      uint32_t n = 0;
      for (int yy = y0; yy < y1; yy++) {
        for (int xx = x0; xx < x1; xx++) {
          const uint8_t* p = &src[((size_t)yy * sw + xx) * 4];
          for (int c = 0; c < 4; c++) acc[c] += p[c];
          n++;
        }
      }
      uint8_t* o = &dst[((size_t)y * dw + x) * 4];
      for (int c = 0; c < 4; c++) o[c] = (uint8_t)((acc[c] + n / 2) / n);
    }
  }
}

typedef struct {
  int w, h;
  uint32_t gl_format;  // GL_COMPRESSED_RGBA_ASTC_<w>x<h>_KHR
} astc_block_format;

static const astc_block_format k_astc_blocks[] = {
    {4, 4, 0x93B0},   {5, 4, 0x93B1},   {5, 5, 0x93B2},  {6, 5, 0x93B3},
    {6, 6, 0x93B4},   {8, 5, 0x93B5},   {8, 6, 0x93B6},  {8, 8, 0x93B7},
    {10, 5, 0x93B8},  {10, 6, 0x93B9},  {10, 8, 0x93BA}, {10, 10, 0x93BB},
    {12, 10, 0x93BC}, {12, 12, 0x93BD}};

static int g_block_w = 8;
static int g_block_h = 8;
static int g_thread_count = 1;
static astcenc_context* g_astc_context = NULL;
static astcenc_config g_astc_config;

static bool astc_init(int block_w, int block_h) {
  if (astcenc_config_init(ASTCENC_PRF_LDR, block_w, block_h, 1,
                          ASTCENC_PRE_MEDIUM, 0,
                          &g_astc_config) != ASTCENC_SUCCESS) {
    return false;
  }
  return astcenc_context_alloc(&g_astc_config, (unsigned)g_thread_count,
                              &g_astc_context) == ASTCENC_SUCCESS;
}

static bool compress_astc(const uint8_t* rgba, int w, int h,
                          std::vector<uint8_t>& out) {
  astcenc_image image;
  image.dim_x = (unsigned int)w;
  image.dim_y = (unsigned int)h;
  image.dim_z = 1;
  image.data_type = ASTCENC_TYPE_U8;
  void* slices[1] = {(void*)rgba};
  image.data = slices;

  astcenc_swizzle swizzle = {ASTCENC_SWZ_R, ASTCENC_SWZ_G, ASTCENC_SWZ_B,
                            ASTCENC_SWZ_A};
  size_t blocks = (size_t)((w + g_block_w - 1) / g_block_w) *
                  (size_t)((h + g_block_h - 1) / g_block_h);
  out.resize(blocks * 16);

  if (g_thread_count <= 1) {
    astcenc_error result = astcenc_compress_image(
        g_astc_context, &image, &swizzle, out.data(), out.size(), 0);
    astcenc_compress_reset(g_astc_context);
    return result == ASTCENC_SUCCESS;
  }

  // astcenc splits one image across the threads of its context; every thread
  // calls compress_image with its own index.
  std::vector<std::thread> threads;
  std::vector<astcenc_error> results(g_thread_count, ASTCENC_SUCCESS);
  for (int t = 0; t < g_thread_count; t++) {
    threads.emplace_back([&, t]() {
      results[t] = astcenc_compress_image(g_astc_context, &image, &swizzle,
                                          out.data(), out.size(), (uint32_t)t);
    });
  }
  for (auto& th : threads) th.join();
  astcenc_compress_reset(g_astc_context);
  for (astcenc_error r : results) {
    if (r != ASTCENC_SUCCESS) return false;
  }
  return true;
}

#ifdef TEXPACK_BC7
static void compress_bc7(const uint8_t* rgba, int w, int h,
                         std::vector<uint8_t>& out) {
  static bool bc7_ready = false;
  static bc7enc_compress_block_params params;
  if (!bc7_ready) {
    bc7enc_compress_block_init();
    bc7enc_compress_block_params_init(&params);
    bc7_ready = true;
  }

  int bw = (w + 3) / 4;
  int bh = (h + 3) / 4;
  out.resize((size_t)bw * bh * 16);
  uint8_t block[4 * 4 * 4];
  for (int by = 0; by < bh; by++) {
    for (int bx = 0; bx < bw; bx++) {
      for (int y = 0; y < 4; y++) {
        for (int x = 0; x < 4; x++) {
          int sx = std::min(w - 1, bx * 4 + x);
          int sy = std::min(h - 1, by * 4 + y);
          memcpy(&block[(y * 4 + x) * 4], &rgba[((size_t)sy * w + sx) * 4], 4);
        }
      }
      bc7enc_compress_block(&out[((size_t)by * bw + bx) * 16], block, &params);
    }
  }
}
#endif

int main(int argc, char** argv) {
  if (argc < 2) {
    printf("usage: texpack <input.png> [output_base] [astc_block WxH]\n");
    return 1;
  }
  const char* input = argv[1];
  std::string base = input;
  size_t dot = base.find_last_of('.');
  if (dot != std::string::npos) base = base.substr(0, dot);
  if (argc > 2) base = argv[2];

  int block_w = 8, block_h = 8;
  if (argc > 3 && sscanf(argv[3], "%dx%d", &block_w, &block_h) != 2) {
    printf("bad astc block '%s'\n", argv[3]);
    return 1;
  }
  uint32_t astc_gl_format = 0;
  for (const astc_block_format& b : k_astc_blocks) {
    if (b.w == block_w && b.h == block_h) astc_gl_format = b.gl_format;
  }
  if (astc_gl_format == 0) {
    printf("unsupported astc block %dx%d\n", block_w, block_h);
    return 1;
  }
  g_block_w = block_w;
  g_block_h = block_h;
  unsigned hw = std::thread::hardware_concurrency();
  g_thread_count = hw ? (int)hw : 1;
  if (g_thread_count > 8) g_thread_count = 8;

  int w = 0, h = 0, channels = 0;
  uint8_t* pixels = stbi_load(input, &w, &h, &channels, 4);
  if (!pixels) {
    printf("cannot load %s\n", input);
    return 1;
  }
  printf("loaded %s: %dx%d, astc %dx%d, %d threads\n", input, w, h, block_w,
         block_h, g_thread_count);

  // Mip chain (clamped to 1x1).
  std::vector<std::vector<uint8_t>> mip_pixels;
  std::vector<int> mip_w, mip_h;
  mip_pixels.emplace_back(pixels, pixels + (size_t)w * h * 4);
  mip_w.push_back(w);
  mip_h.push_back(h);
  stbi_image_free(pixels);
  while (mip_w.back() > 1 || mip_h.back() > 1) {
    std::vector<uint8_t> next;
    int nw = 0, nh = 0;
    downsample(mip_pixels.back(), mip_w.back(), mip_h.back(), next, nw, nh);
    mip_pixels.push_back(std::move(next));
    mip_w.push_back(nw);
    mip_h.push_back(nh);
  }
  printf("mips: %zu\n", mip_pixels.size());

  if (!astc_init(g_block_w, g_block_h)) {
    printf("ASTC init failed\n");
    return 1;
  }
  std::vector<std::vector<uint8_t>> astc_mips;
#ifdef TEXPACK_BC7
  std::vector<std::vector<uint8_t>> bc7_mips;
#endif
  for (size_t i = 0; i < mip_pixels.size(); i++) {
    std::vector<uint8_t> astc_data;
    if (!compress_astc(mip_pixels[i].data(), mip_w[i], mip_h[i], astc_data)) {
      printf("ASTC compression failed at mip %zu\n", i);
      return 1;
    }
    astc_mips.push_back(std::move(astc_data));
    printf("  mip %zu: %dx%d\r", i, mip_w[i], mip_h[i]);
    fflush(stdout);

#ifdef TEXPACK_BC7
    std::vector<uint8_t> bc7_data;
    compress_bc7(mip_pixels[i].data(), mip_w[i], mip_h[i], bc7_data);
    bc7_mips.push_back(std::move(bc7_data));
#endif
  }
  printf("\n");
  astcenc_context_free(g_astc_context);

  std::string astc_path = base + ".astc.ktx";
  if (!write_ktx(astc_path.c_str(), astc_gl_format, w, h, astc_mips)) return 1;
#ifdef TEXPACK_BC7
  std::string bc7_path = base + ".bc7.ktx";
  if (!write_ktx(bc7_path.c_str(), 0x8E8C, w, h, bc7_mips)) return 1;
  printf("wrote %s and %s\n", astc_path.c_str(), bc7_path.c_str());
#else
  printf("wrote %s\n", astc_path.c_str());
#endif
  return 0;
}
