#include "upscaler.h"
#include "gl_wrapper.h"
#include "shader_cache.h"

#include <android/log.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>

#define LOG_TAG "PrismGL/US"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO,  LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

static const float k_fullscreen_quad[] = {
    -1.0f, -1.0f, 0.0f, 0.0f,
     1.0f, -1.0f, 1.0f, 0.0f,
     1.0f,  1.0f, 1.0f, 1.0f,
    -1.0f, -1.0f, 0.0f, 0.0f,
     1.0f,  1.0f, 1.0f, 1.0f,
    -1.0f,  1.0f, 0.0f, 1.0f,
};

static const char *k_vert_blit =
    "#version 300 es\n"
    "layout(location=0) in vec2 a_pos;\n"
    "layout(location=1) in vec2 a_uv;\n"
    "out vec2 v_uv;\n"
    "void main() {\n"
    "  gl_Position = vec4(a_pos, 0.0, 1.0);\n"
    "  v_uv = a_uv;\n"
    "}\n";

static const char *k_frag_bilinear =
    "#version 300 es\n"
    "precision mediump float;\n"
    "uniform sampler2D u_tex;\n"
    "in vec2 v_uv;\n"
    "out vec4 frag_color;\n"
    "void main() {\n"
    "  frag_color = texture(u_tex, v_uv);\n"
    "}\n";

static const char *k_frag_fsr_easu =
    "#version 300 es\n"
    "precision mediump float;\n"
    "uniform sampler2D u_tex;\n"
    "uniform vec4 u_const0;\n"
    "uniform vec4 u_const1;\n"
    "uniform vec4 u_const2;\n"
    "uniform vec4 u_const3;\n"
    "in vec2 v_uv;\n"
    "out vec4 frag_color;\n"
    "void main() {\n"
    "  vec2 texel = v_uv * u_const0.xy;\n"
    "  vec2 f     = fract(texel);\n"
    "  vec2 base  = (texel - f) / u_const0.xy;\n"
    "  vec4 c00   = texture(u_tex, base + vec2( 0.0, 0.0) / u_const0.xy);\n"
    "  vec4 c10   = texture(u_tex, base + vec2( 1.0, 0.0) / u_const0.xy);\n"
    "  vec4 c01   = texture(u_tex, base + vec2( 0.0, 1.0) / u_const0.xy);\n"
    "  vec4 c11   = texture(u_tex, base + vec2( 1.0, 1.0) / u_const0.xy);\n"
    "  frag_color = mix(mix(c00, c10, f.x), mix(c01, c11, f.x), f.y);\n"
    "}\n";

static const char *k_frag_fsr_rcas =
    "#version 300 es\n"
    "precision mediump float;\n"
    "uniform sampler2D u_tex;\n"
    "uniform vec2 u_inv_size;\n"
    "uniform float u_sharpness;\n"
    "in vec2 v_uv;\n"
    "out vec4 frag_color;\n"
    "void main() {\n"
    "  vec4 c  = texture(u_tex, v_uv);\n"
    "  vec4 n  = texture(u_tex, v_uv + vec2(0.0,  u_inv_size.y));\n"
    "  vec4 s  = texture(u_tex, v_uv + vec2(0.0, -u_inv_size.y));\n"
    "  vec4 e  = texture(u_tex, v_uv + vec2( u_inv_size.x, 0.0));\n"
    "  vec4 w  = texture(u_tex, v_uv + vec2(-u_inv_size.x, 0.0));\n"
    "  float mn = min(min(min(min(n.r, s.r), e.r), w.r), c.r);\n"
    "  float mx = max(max(max(max(n.r, s.r), e.r), w.r), c.r);\n"
    "  float amp = clamp(min(mn, 1.0 - mx) / mx, 0.0, 1.0);\n"
    "  amp = inversesqrt(amp) * (-0.125 * u_sharpness);\n"
    "  float weight_sum = 4.0 * amp + 1.0;\n"
    "  frag_color = (amp * (n + s + e + w) + c) / weight_sum;\n"
    "}\n";

static GLuint build_blit_program(const char *frag_src) {
    GLuint vert = glw_create_shader(GL_VERTEX_SHADER,   k_vert_blit);
    GLuint frag = glw_create_shader(GL_FRAGMENT_SHADER, frag_src);
    if (!vert || !frag) {
        if (vert) glDeleteShader(vert);
        if (frag) glDeleteShader(frag);
        return 0;
    }
    GLuint prog = glw_link_program(vert, frag);
    glDeleteShader(vert);
    glDeleteShader(frag);
    return prog;
}

bool upscaler_init(AdaptiveUpscaler *u,
                   int src_w, int src_h,
                   int dst_w, int dst_h,
                   UpscaleAlgorithm algo,
                   float initial_factor,
                   int target_fps) {
    memset(u, 0, sizeof(*u));

    u->algorithm      = algo;
    u->src_width      = src_w;
    u->src_height     = src_h;
    u->dst_width      = dst_w;
    u->dst_height     = dst_h;
    u->current_factor = initial_factor;
    u->target_factor  = initial_factor;
    u->min_factor     = 0.25f;
    u->max_factor     = 1.0f;
    u->target_fps     = target_fps;
    u->fps_low_threshold  = (float)target_fps * 0.85f;
    u->fps_high_threshold = (float)target_fps * 0.97f;
    u->smoothing_alpha    = 0.1f;

    glGenFramebuffers(1, &u->fbo_offscreen);
    glBindFramebuffer(GL_FRAMEBUFFER, u->fbo_offscreen);

    glGenTextures(1, &u->tex_offscreen);
    glBindTexture(GL_TEXTURE_2D, u->tex_offscreen);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, src_w, src_h, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                           GL_TEXTURE_2D, u->tex_offscreen, 0);

    GLuint rbo;
    glGenRenderbuffers(1, &rbo);
    glBindRenderbuffer(GL_RENDERBUFFER, rbo);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, src_w, src_h);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT,
                               GL_RENDERBUFFER, rbo);

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        LOGE("Offscreen FBO incomplete");
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        return false;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    if (algo == UPSCALE_ALGO_FSR1) {
        glGenTextures(1, &u->tex_sharpened);
        glBindTexture(GL_TEXTURE_2D, u->tex_sharpened);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, dst_w, dst_h, 0,
                     GL_RGBA, GL_UNSIGNED_BYTE, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

        u->program_fsr_easu = build_blit_program(k_frag_fsr_easu);
        u->program_fsr_rcas = build_blit_program(k_frag_fsr_rcas);
    } else {
        u->program_bilinear = build_blit_program(k_frag_bilinear);
    }

    glGenVertexArrays(1, &u->vao_fullscreen);
    glBindVertexArray(u->vao_fullscreen);
    u->vbo_fullscreen = glw_create_buffer(GL_ARRAY_BUFFER,
                                           sizeof(k_fullscreen_quad),
                                           k_fullscreen_quad, GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, u->vbo_fullscreen);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void *)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
                          (void *)(2 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);

    LOGI("Upscaler init algo=%d src=%dx%d dst=%dx%d factor=%.2f",
         algo, src_w, src_h, dst_w, dst_h, initial_factor);

    return true;
}

void upscaler_shutdown(AdaptiveUpscaler *u) {
    if (u->fbo_offscreen)   glDeleteFramebuffers(1, &u->fbo_offscreen);
    if (u->tex_offscreen)   glDeleteTextures(1, &u->tex_offscreen);
    if (u->tex_sharpened)   glDeleteTextures(1, &u->tex_sharpened);
    if (u->vao_fullscreen)  glDeleteVertexArrays(1, &u->vao_fullscreen);
    if (u->vbo_fullscreen)  glDeleteBuffers(1, &u->vbo_fullscreen);
    if (u->program_bilinear) glDeleteProgram(u->program_bilinear);
    if (u->program_fsr_easu) glDeleteProgram(u->program_fsr_easu);
    if (u->program_fsr_rcas) glDeleteProgram(u->program_fsr_rcas);
    memset(u, 0, sizeof(*u));
}

void upscaler_update_fps(AdaptiveUpscaler *u, float measured_fps) {
    u->measured_fps = u->measured_fps * (1.0f - u->smoothing_alpha)
                    + measured_fps   * u->smoothing_alpha;
}

void upscaler_adapt(AdaptiveUpscaler *u) {
    float fps = u->measured_fps;
    if (fps < u->fps_low_threshold && u->current_factor > u->min_factor) {
        u->current_factor = fmaxf(u->current_factor - 0.05f, u->min_factor);
        LOGI("Adapt DOWN fps=%.1f factor=%.2f", fps, u->current_factor);
    } else if (fps >= u->fps_high_threshold && u->current_factor < u->max_factor) {
        u->current_factor = fminf(u->current_factor + 0.02f, u->max_factor);
        LOGI("Adapt UP   fps=%.1f factor=%.2f", fps, u->current_factor);
    }
}

GLuint upscaler_get_offscreen_fbo(const AdaptiveUpscaler *u) {
    return u->fbo_offscreen;
}

bool upscaler_blit_to_screen(AdaptiveUpscaler *u) {
    glDisable(GL_DEPTH_TEST);
    glBindVertexArray(u->vao_fullscreen);

    if (u->algorithm == UPSCALE_ALGO_FSR1 && u->program_fsr_easu) {
        glUseProgram(u->program_fsr_easu);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, u->tex_offscreen);
        GLint loc = glGetUniformLocation(u->program_fsr_easu, "u_tex");
        glUniform1i(loc, 0);
        GLint c0 = glGetUniformLocation(u->program_fsr_easu, "u_const0");
        glUniform4f(c0, (float)u->src_width, (float)u->src_height, 0.0f, 0.0f);

        glDrawArrays(GL_TRIANGLES, 0, 6);

        if (u->program_fsr_rcas) {
            glUseProgram(u->program_fsr_rcas);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, u->tex_sharpened);
            loc = glGetUniformLocation(u->program_fsr_rcas, "u_tex");
            glUniform1i(loc, 0);
            GLint inv = glGetUniformLocation(u->program_fsr_rcas, "u_inv_size");
            glUniform2f(inv, 1.0f / u->dst_width, 1.0f / u->dst_height);
            GLint sh = glGetUniformLocation(u->program_fsr_rcas, "u_sharpness");
            glUniform1f(sh, 0.87f);
            glDrawArrays(GL_TRIANGLES, 0, 6);
        }
    } else if (u->program_bilinear) {
        glUseProgram(u->program_bilinear);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, u->tex_offscreen);
        GLint loc = glGetUniformLocation(u->program_bilinear, "u_tex");
        glUniform1i(loc, 0);
        glDrawArrays(GL_TRIANGLES, 0, 6);
    }

    glBindVertexArray(0);
    glEnable(GL_DEPTH_TEST);
    return true;
}

float upscaler_get_factor(const AdaptiveUpscaler *u) {
    return u->current_factor;
}

bool upscaler_set_factor(AdaptiveUpscaler *u, float factor) {
    if (factor < u->min_factor || factor > u->max_factor) return false;
    u->current_factor = factor;
    u->target_factor  = factor;
    return true;
}
