#pragma once

#include <GLES3/gl3.h>
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum UpscaleAlgorithm {
    UPSCALE_ALGO_NONE     = 0,
    UPSCALE_ALGO_BILINEAR = 1,
    UPSCALE_ALGO_FSR1     = 2,
} UpscaleAlgorithm;

typedef struct AdaptiveUpscaler {
    UpscaleAlgorithm algorithm;

    int src_width;
    int src_height;
    int dst_width;
    int dst_height;

    float current_factor;
    float target_factor;
    float min_factor;
    float max_factor;

    int    target_fps;
    float  fps_low_threshold;
    float  fps_high_threshold;
    float  smoothing_alpha;

    GLuint fbo_offscreen;
    GLuint tex_offscreen;
    GLuint tex_sharpened;
    GLuint program_bilinear;
    GLuint program_fsr_easu;
    GLuint program_fsr_rcas;
    GLuint vao_fullscreen;
    GLuint vbo_fullscreen;

    float  measured_fps;
    uint64_t last_frame_ns;
} AdaptiveUpscaler;

bool upscaler_init(AdaptiveUpscaler *u,
                   int src_w, int src_h,
                   int dst_w, int dst_h,
                   UpscaleAlgorithm algo,
                   float initial_factor,
                   int target_fps);

void upscaler_shutdown(AdaptiveUpscaler *u);

void upscaler_update_fps(AdaptiveUpscaler *u, float measured_fps);
void upscaler_adapt(AdaptiveUpscaler *u);

GLuint upscaler_get_offscreen_fbo(const AdaptiveUpscaler *u);
bool   upscaler_blit_to_screen(AdaptiveUpscaler *u);

float  upscaler_get_factor(const AdaptiveUpscaler *u);
bool   upscaler_set_factor(AdaptiveUpscaler *u, float factor);

#ifdef __cplusplus
}
#endif
