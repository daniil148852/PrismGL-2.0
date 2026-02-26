#pragma once

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PRISMGL_VERSION_MAJOR 2
#define PRISMGL_VERSION_MINOR 0
#define PRISMGL_VERSION_PATCH 0

#define PRISMGL_MAX_INSTANCES       4096
#define PRISMGL_SHADER_CACHE_SIZE   256
#define PRISMGL_UPSCALE_MAX_FACTOR  4.0f
#define PRISMGL_UPSCALE_MIN_FACTOR  0.25f

typedef enum PrismGLStatus {
    PRISMGL_OK                  = 0,
    PRISMGL_ERROR_INIT          = -1,
    PRISMGL_ERROR_SHADER        = -2,
    PRISMGL_ERROR_BUFFER        = -3,
    PRISMGL_ERROR_UNSUPPORTED   = -4,
    PRISMGL_ERROR_OOM           = -5,
} PrismGLStatus;

typedef enum PrismGLBackend {
    PRISMGL_BACKEND_GLES3   = 0,
    PRISMGL_BACKEND_VULKAN  = 1,
} PrismGLBackend;

typedef enum PrismGLUpscaleMode {
    PRISMGL_UPSCALE_NONE     = 0,
    PRISMGL_UPSCALE_BILINEAR = 1,
    PRISMGL_UPSCALE_FSR      = 2,
} PrismGLUpscaleMode;

typedef struct PrismGLConfig {
    int                 render_width;
    int                 render_height;
    int                 display_width;
    int                 display_height;
    PrismGLBackend      backend;
    PrismGLUpscaleMode  upscale_mode;
    float               upscale_factor;
    bool                shader_cache_enabled;
    bool                instancing_enabled;
    bool                adaptive_fps_enabled;
    int                 target_fps;
    const char         *cache_dir;
} PrismGLConfig;

typedef struct PrismGLInstanceData {
    float model[16];
    float tint[4];
    int   texture_index;
    int   _pad[3];
} PrismGLInstanceData;

typedef struct PrismGLStats {
    uint32_t frames_rendered;
    uint32_t draw_calls;
    uint32_t instances_drawn;
    uint32_t shader_cache_hits;
    uint32_t shader_cache_misses;
    float    avg_frame_time_ms;
    float    current_upscale_factor;
    uint32_t gpu_memory_kb;
} PrismGLStats;

PrismGLStatus prismgl_init(const PrismGLConfig *config);
void          prismgl_shutdown(void);

PrismGLStatus prismgl_begin_frame(void);
PrismGLStatus prismgl_end_frame(void);

PrismGLStatus prismgl_draw_instances(uint32_t mesh_id,
                                     const PrismGLInstanceData *instances,
                                     uint32_t count);

PrismGLStatus prismgl_upload_mesh(uint32_t mesh_id,
                                  const float *vertices, uint32_t vertex_count,
                                  const uint16_t *indices, uint32_t index_count);

PrismGLStatus prismgl_upload_texture(uint32_t tex_id,
                                     const void *pixels,
                                     int width, int height,
                                     int format);

PrismGLStatus prismgl_set_upscale_factor(float factor);
PrismGLStatus prismgl_set_target_fps(int fps);

void prismgl_get_stats(PrismGLStats *out_stats);
const char *prismgl_status_string(PrismGLStatus status);

#ifdef __cplusplus
}
#endif
