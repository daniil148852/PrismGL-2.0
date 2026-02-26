#include "prismgl.h"
#include "gl_wrapper.h"
#include "shader_cache.h"
#include "upscaler.h"
#include "instancing.h"

#include <android/log.h>
#include <string.h>
#include <time.h>
#include <math.h>

#define LOG_TAG "PrismGL"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO,  LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

#define MAX_MESHES    512
#define MAX_TEXTURES  512

typedef struct MeshEntry {
    GLuint vao;
    GLuint vbo;
    GLuint ebo;
    uint32_t index_count;
    bool valid;
} MeshEntry;

typedef struct TextureEntry {
    GLuint tex_id;
    bool   valid;
} TextureEntry;

static struct {
    bool              initialized;
    PrismGLConfig     config;
    ShaderCache       shader_cache;
    AdaptiveUpscaler  upscaler;
    InstanceRenderer  inst_renderer;

    MeshEntry         meshes[MAX_MESHES];
    TextureEntry      textures[MAX_TEXTURES];

    GLuint            program_world;

    PrismGLStats      stats;
    float             frame_times[60];
    uint32_t          frame_time_idx;
    struct timespec   frame_start;
} g_ctx;

static uint64_t now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

static float compute_avg_frame_time(void) {
    float sum = 0.0f;
    for (int i = 0; i < 60; i++) sum += g_ctx.frame_times[i];
    return sum / 60.0f;
}

PrismGLStatus prismgl_init(const PrismGLConfig *config) {
    if (!config) return PRISMGL_ERROR_INIT;
    if (g_ctx.initialized) {
        LOGE("prismgl_init called twice");
        return PRISMGL_ERROR_INIT;
    }

    memset(&g_ctx, 0, sizeof(g_ctx));
    g_ctx.config = *config;

    const GLWrapperState *glw = glw_get_state();
    if (!glw) {
        LOGE("GL wrapper not initialized before prismgl_init");
        return PRISMGL_ERROR_INIT;
    }

    if (!sc_init(&g_ctx.shader_cache,
                  config->cache_dir ? config->cache_dir : "/data/local/tmp/prismgl_cache",
                  config->shader_cache_enabled)) {
        LOGE("Shader cache init failed");
        return PRISMGL_ERROR_SHADER;
    }

    UpscaleAlgorithm algo;
    switch (config->upscale_mode) {
        case PRISMGL_UPSCALE_FSR:      algo = UPSCALE_ALGO_FSR1;     break;
        case PRISMGL_UPSCALE_BILINEAR: algo = UPSCALE_ALGO_BILINEAR;  break;
        default:                        algo = UPSCALE_ALGO_NONE;      break;
    }

    float factor = (config->upscale_factor > 0.0f) ? config->upscale_factor : 1.0f;
    if (!upscaler_init(&g_ctx.upscaler,
                        config->render_width,  config->render_height,
                        config->display_width, config->display_height,
                        algo, factor,
                        config->target_fps > 0 ? config->target_fps : 60)) {
        LOGE("Upscaler init failed");
        return PRISMGL_ERROR_INIT;
    }

    static const char *vert_src =
        "#version 300 es\n"
        "layout(location=0) in vec3 a_pos;\n"
        "layout(location=1) in vec2 a_uv;\n"
        "layout(location=2) in mat4 a_model;\n"
        "layout(location=6) in vec4 a_tint;\n"
        "layout(location=7) in int  a_tex_idx;\n"
        "uniform mat4 u_view_proj;\n"
        "out vec2 v_uv;\n"
        "out vec4 v_tint;\n"
        "flat out int v_tex_idx;\n"
        "void main() {\n"
        "  gl_Position = u_view_proj * a_model * vec4(a_pos, 1.0);\n"
        "  v_uv      = a_uv;\n"
        "  v_tint    = a_tint;\n"
        "  v_tex_idx = a_tex_idx;\n"
        "}\n";

    static const char *frag_src =
        "#version 300 es\n"
        "precision mediump float;\n"
        "in vec2 v_uv;\n"
        "in vec4 v_tint;\n"
        "flat in int v_tex_idx;\n"
        "uniform sampler2D u_samplers[8];\n"
        "out vec4 frag_color;\n"
        "void main() {\n"
        "  vec4 tex_color = texture(u_samplers[v_tex_idx], v_uv);\n"
        "  frag_color = tex_color * v_tint;\n"
        "}\n";

    g_ctx.program_world = sc_get_or_compile(&g_ctx.shader_cache, vert_src, frag_src);
    if (!g_ctx.program_world) {
        LOGE("World shader compilation failed");
        return PRISMGL_ERROR_SHADER;
    }

    if (!ir_init(&g_ctx.inst_renderer, g_ctx.program_world)) {
        LOGE("Instance renderer init failed");
        return PRISMGL_ERROR_INIT;
    }

    g_ctx.initialized = true;
    LOGI("PrismGL %d.%d.%d initialized (backend=%s, upscale=%.2f)",
         PRISMGL_VERSION_MAJOR, PRISMGL_VERSION_MINOR, PRISMGL_VERSION_PATCH,
         config->backend == PRISMGL_BACKEND_VULKAN ? "Vulkan/ANGLE" : "GLES3",
         factor);

    return PRISMGL_OK;
}

void prismgl_shutdown(void) {
    if (!g_ctx.initialized) return;

    ir_shutdown(&g_ctx.inst_renderer);
    upscaler_shutdown(&g_ctx.upscaler);

    if (g_ctx.program_world) glDeleteProgram(g_ctx.program_world);

    for (int i = 0; i < MAX_MESHES; i++) {
        if (g_ctx.meshes[i].valid) {
            glDeleteVertexArrays(1, &g_ctx.meshes[i].vao);
            glDeleteBuffers(1, &g_ctx.meshes[i].vbo);
            glDeleteBuffers(1, &g_ctx.meshes[i].ebo);
        }
    }
    for (int i = 0; i < MAX_TEXTURES; i++) {
        if (g_ctx.textures[i].valid) {
            glDeleteTextures(1, &g_ctx.textures[i].tex_id);
        }
    }

    sc_flush_to_disk(&g_ctx.shader_cache);
    sc_shutdown(&g_ctx.shader_cache);

    memset(&g_ctx, 0, sizeof(g_ctx));
    LOGI("PrismGL shutdown complete");
}

PrismGLStatus prismgl_begin_frame(void) {
    if (!g_ctx.initialized) return PRISMGL_ERROR_INIT;

    clock_gettime(CLOCK_MONOTONIC, (struct timespec *)&g_ctx.frame_start);

    GLuint fbo = upscaler_get_offscreen_fbo(&g_ctx.upscaler);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, g_ctx.config.render_width, g_ctx.config.render_height);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);

    ir_reset_all(&g_ctx.inst_renderer);
    g_ctx.stats.draw_calls = 0;
    g_ctx.stats.instances_drawn = 0;

    return PRISMGL_OK;
}

PrismGLStatus prismgl_end_frame(void) {
    if (!g_ctx.initialized) return PRISMGL_ERROR_INIT;

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, g_ctx.config.display_width, g_ctx.config.display_height);

    if (!upscaler_blit_to_screen(&g_ctx.upscaler)) {
        LOGE("Upscaler blit failed");
        return PRISMGL_ERROR_INIT;
    }

    glw_swap_buffers();

    struct timespec frame_end;
    clock_gettime(CLOCK_MONOTONIC, &frame_end);
    uint64_t elapsed_ns = ((uint64_t)frame_end.tv_sec * 1000000000ULL + frame_end.tv_nsec)
                        - ((uint64_t)((struct timespec *)&g_ctx.frame_start)->tv_sec * 1000000000ULL
                           + ((struct timespec *)&g_ctx.frame_start)->tv_nsec);
    float frame_ms = (float)elapsed_ns / 1000000.0f;

    g_ctx.frame_times[g_ctx.frame_time_idx % 60] = frame_ms;
    g_ctx.frame_time_idx++;
    g_ctx.stats.frames_rendered++;
    g_ctx.stats.avg_frame_time_ms = compute_avg_frame_time();
    g_ctx.stats.current_upscale_factor = upscaler_get_factor(&g_ctx.upscaler);

    if (g_ctx.config.adaptive_fps_enabled && g_ctx.stats.avg_frame_time_ms > 0.0f) {
        float fps = 1000.0f / g_ctx.stats.avg_frame_time_ms;
        upscaler_update_fps(&g_ctx.upscaler, fps);
        upscaler_adapt(&g_ctx.upscaler);
    }

    g_ctx.stats.shader_cache_hits   = sc_hit_count(&g_ctx.shader_cache);
    g_ctx.stats.shader_cache_misses = sc_miss_count(&g_ctx.shader_cache);

    return PRISMGL_OK;
}

PrismGLStatus prismgl_draw_instances(uint32_t mesh_id,
                                     const PrismGLInstanceData *instances,
                                     uint32_t count) {
    if (!g_ctx.initialized) return PRISMGL_ERROR_INIT;
    if (!instances || count == 0) return PRISMGL_OK;
    if (mesh_id >= MAX_MESHES || !g_ctx.meshes[mesh_id].valid) return PRISMGL_ERROR_BUFFER;

    MeshEntry *mesh = &g_ctx.meshes[mesh_id];
    InstanceBatch *batch = ir_get_or_create_batch(&g_ctx.inst_renderer, mesh_id);
    if (!batch) return PRISMGL_ERROR_OOM;

    uint32_t remaining = count;
    uint32_t offset = 0;

    while (remaining > 0) {
        uint32_t space = PRISMGL_MAX_INSTANCES - batch->count;
        uint32_t to_copy = remaining < space ? remaining : space;

        memcpy(batch->instances + batch->count, instances + offset,
               to_copy * sizeof(PrismGLInstanceData));
        batch->count += to_copy;
        batch->dirty  = true;

        if (batch->count == PRISMGL_MAX_INSTANCES) {
            ir_flush_batch(&g_ctx.inst_renderer, batch,
                           mesh->vao, mesh->ebo, mesh->index_count);
            g_ctx.stats.draw_calls++;
            g_ctx.stats.instances_drawn += batch->count;
            batch->count = 0;
        }

        offset    += to_copy;
        remaining -= to_copy;
    }

    return PRISMGL_OK;
}

PrismGLStatus prismgl_upload_mesh(uint32_t mesh_id,
                                  const float *vertices, uint32_t vertex_count,
                                  const uint16_t *indices, uint32_t index_count) {
    if (!g_ctx.initialized) return PRISMGL_ERROR_INIT;
    if (mesh_id >= MAX_MESHES) return PRISMGL_ERROR_BUFFER;
    if (!vertices || vertex_count == 0 || !indices || index_count == 0) return PRISMGL_ERROR_BUFFER;

    MeshEntry *m = &g_ctx.meshes[mesh_id];

    if (m->valid) {
        glDeleteVertexArrays(1, &m->vao);
        glDeleteBuffers(1, &m->vbo);
        glDeleteBuffers(1, &m->ebo);
    }

    m->vao = glw_create_vao();
    glBindVertexArray(m->vao);

    m->vbo = glw_create_buffer(GL_ARRAY_BUFFER,
                                vertex_count * 5 * sizeof(float),
                                vertices, GL_STATIC_DRAW);

    m->ebo = glw_create_buffer(GL_ELEMENT_ARRAY_BUFFER,
                                index_count * sizeof(uint16_t),
                                indices, GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void *)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void *)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);

    glBindVertexArray(0);

    m->index_count = index_count;
    m->valid       = true;

    return PRISMGL_OK;
}

PrismGLStatus prismgl_upload_texture(uint32_t tex_id,
                                     const void *pixels,
                                     int width, int height,
                                     int format) {
    if (!g_ctx.initialized) return PRISMGL_ERROR_INIT;
    if (tex_id >= MAX_TEXTURES) return PRISMGL_ERROR_BUFFER;
    if (!pixels || width <= 0 || height <= 0) return PRISMGL_ERROR_BUFFER;

    TextureEntry *t = &g_ctx.textures[tex_id];

    if (!t->valid) {
        glGenTextures(1, &t->tex_id);
    }

    glBindTexture(GL_TEXTURE_2D, t->tex_id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

    GLenum gl_format = (format == 4) ? GL_RGBA : GL_RGB;
    glTexImage2D(GL_TEXTURE_2D, 0, gl_format, width, height, 0,
                 gl_format, GL_UNSIGNED_BYTE, pixels);
    glGenerateMipmap(GL_TEXTURE_2D);

    t->valid = true;
    return PRISMGL_OK;
}

PrismGLStatus prismgl_set_upscale_factor(float factor) {
    if (!g_ctx.initialized) return PRISMGL_ERROR_INIT;
    if (!upscaler_set_factor(&g_ctx.upscaler, factor)) return PRISMGL_ERROR_UNSUPPORTED;
    g_ctx.config.upscale_factor = factor;
    return PRISMGL_OK;
}

PrismGLStatus prismgl_set_target_fps(int fps) {
    if (!g_ctx.initialized) return PRISMGL_ERROR_INIT;
    if (fps <= 0) return PRISMGL_ERROR_UNSUPPORTED;
    g_ctx.config.target_fps = fps;
    g_ctx.upscaler.target_fps = fps;
    return PRISMGL_OK;
}

void prismgl_get_stats(PrismGLStats *out_stats) {
    if (!out_stats) return;
    *out_stats = g_ctx.stats;
}

const char *prismgl_status_string(PrismGLStatus status) {
    switch (status) {
        case PRISMGL_OK:                return "OK";
        case PRISMGL_ERROR_INIT:        return "Initialization error";
        case PRISMGL_ERROR_SHADER:      return "Shader error";
        case PRISMGL_ERROR_BUFFER:      return "Buffer error";
        case PRISMGL_ERROR_UNSUPPORTED: return "Unsupported feature";
        case PRISMGL_ERROR_OOM:         return "Out of memory";
        default:                        return "Unknown error";
    }
}
