#include "gl_wrapper.h"

#include <GLES3/gl3.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <android/log.h>
#include <string.h>
#include <stdlib.h>

#define LOG_TAG "PrismGL/GLW"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO,  LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

static GLWrapperState g_state;
static bool g_initialized = false;

static const EGLint k_config_attribs[] = {
    EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
    EGL_SURFACE_TYPE,    EGL_WINDOW_BIT,
    EGL_RED_SIZE,        8,
    EGL_GREEN_SIZE,      8,
    EGL_BLUE_SIZE,       8,
    EGL_ALPHA_SIZE,      8,
    EGL_DEPTH_SIZE,      24,
    EGL_STENCIL_SIZE,    8,
    EGL_NONE
};

static const EGLint k_ctx_attribs[] = {
    EGL_CONTEXT_CLIENT_VERSION, 3,
    EGL_NONE
};

static bool try_angle_vulkan_backend(EGLDisplay display) {
    typedef EGLBoolean (*PFNEGLQUERYDISPLAYATTRIBEXTPROC)(EGLDisplay, EGLint, EGLAttrib *);
    PFNEGLQUERYDISPLAYATTRIBEXTPROC fn =
        (PFNEGLQUERYDISPLAYATTRIBEXTPROC)eglGetProcAddress("eglQueryDisplayAttribEXT");
    if (!fn) return false;

    EGLAttrib renderer_type = 0;
    if (!fn(display, EGL_DEVICE_EXT, &renderer_type)) return false;

    const char *exts = eglQueryString(display, EGL_EXTENSIONS);
    if (exts && strstr(exts, "EGL_ANGLE_platform_angle_vulkan")) {
        LOGI("ANGLE Vulkan backend detected");
        return true;
    }
    return false;
}

bool glw_init(EGLNativeWindowType window, int width, int height) {
    (void)width; (void)height;

    memset(&g_state, 0, sizeof(g_state));

    g_state.egl_display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (g_state.egl_display == EGL_NO_DISPLAY) {
        LOGE("eglGetDisplay failed");
        return false;
    }

    EGLint major, minor;
    if (!eglInitialize(g_state.egl_display, &major, &minor)) {
        LOGE("eglInitialize failed");
        return false;
    }
    LOGI("EGL %d.%d initialized", major, minor);

    g_state.angle_vulkan_backend = try_angle_vulkan_backend(g_state.egl_display);

    EGLConfig egl_config;
    EGLint num_configs;
    if (!eglChooseConfig(g_state.egl_display, k_config_attribs, &egl_config, 1, &num_configs)
        || num_configs == 0) {
        LOGE("eglChooseConfig failed");
        return false;
    }

    g_state.egl_surface = eglCreateWindowSurface(
        g_state.egl_display, egl_config, window, NULL);
    if (g_state.egl_surface == EGL_NO_SURFACE) {
        LOGE("eglCreateWindowSurface failed: 0x%x", eglGetError());
        return false;
    }

    g_state.egl_context = eglCreateContext(
        g_state.egl_display, egl_config, EGL_NO_CONTEXT, k_ctx_attribs);
    if (g_state.egl_context == EGL_NO_CONTEXT) {
        LOGE("eglCreateContext failed: 0x%x", eglGetError());
        return false;
    }

    if (!eglMakeCurrent(g_state.egl_display,
                         g_state.egl_surface,
                         g_state.egl_surface,
                         g_state.egl_context)) {
        LOGE("eglMakeCurrent failed: 0x%x", eglGetError());
        return false;
    }

    glw_probe_extensions(&g_state);
    g_initialized = true;

    LOGI("GLES %d.%d | instancing=%d multi_draw=%d ssbo=%d ubo=%d angle_vulkan=%d",
         g_state.gl_major, g_state.gl_minor,
         g_state.has_instancing, g_state.has_multi_draw,
         g_state.has_ssbo, g_state.has_ubo, g_state.angle_vulkan_backend);

    return true;
}

void glw_shutdown(void) {
    if (!g_initialized) return;
    eglMakeCurrent(g_state.egl_display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    eglDestroyContext(g_state.egl_display, g_state.egl_context);
    eglDestroySurface(g_state.egl_display, g_state.egl_surface);
    eglTerminate(g_state.egl_display);
    memset(&g_state, 0, sizeof(g_state));
    g_initialized = false;
}

bool glw_make_current(void) {
    return eglMakeCurrent(g_state.egl_display,
                           g_state.egl_surface,
                           g_state.egl_surface,
                           g_state.egl_context) == EGL_TRUE;
}

bool glw_swap_buffers(void) {
    return eglSwapBuffers(g_state.egl_display, g_state.egl_surface) == EGL_TRUE;
}

bool glw_probe_extensions(GLWrapperState *state) {
    const char *ver = (const char *)glGetString(GL_VERSION);
    if (ver) {
        int ma = 0, mi = 0;
        sscanf(ver, "OpenGL ES %d.%d", &ma, &mi);
        state->gl_major = ma;
        state->gl_minor = mi;
    }

    const char *exts = (const char *)glGetString(GL_EXTENSIONS);
    if (!exts) exts = "";

    state->has_instancing  = (state->gl_major >= 3);
    state->has_multi_draw  = (strstr(exts, "GL_EXT_multi_draw_arrays") != NULL);
    state->has_ssbo        = (state->gl_major > 3 || (state->gl_major == 3 && state->gl_minor >= 1));
    state->has_ubo         = (state->gl_major >= 3);

    return true;
}

GLuint glw_create_shader(GLenum type, const char *src) {
    GLuint shader = glCreateShader(type);
    if (!shader) return 0;

    glShaderSource(shader, 1, &src, NULL);
    glCompileShader(shader);

    GLint compiled = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (!compiled) {
        GLint len = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &len);
        if (len > 0) {
            char *log = (char *)malloc(len);
            glGetShaderInfoLog(shader, len, NULL, log);
            LOGE("Shader compile error: %s", log);
            free(log);
        }
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

GLuint glw_link_program(GLuint vert, GLuint frag) {
    GLuint prog = glCreateProgram();
    if (!prog) return 0;

    glAttachShader(prog, vert);
    glAttachShader(prog, frag);
    glLinkProgram(prog);

    GLint linked = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &linked);
    if (!linked) {
        GLint len = 0;
        glGetProgramiv(prog, GL_INFO_LOG_LENGTH, &len);
        if (len > 0) {
            char *log = (char *)malloc(len);
            glGetProgramInfoLog(prog, len, NULL, log);
            LOGE("Program link error: %s", log);
            free(log);
        }
        glDeleteProgram(prog);
        return 0;
    }

    glDetachShader(prog, vert);
    glDetachShader(prog, frag);
    return prog;
}

void glw_delete_program(GLuint program) {
    if (program) glDeleteProgram(program);
}

GLuint glw_create_vao(void) {
    GLuint vao = 0;
    glGenVertexArrays(1, &vao);
    return vao;
}

GLuint glw_create_buffer(GLenum target, GLsizeiptr size,
                          const void *data, GLenum usage) {
    GLuint buf = 0;
    glGenBuffers(1, &buf);
    glBindBuffer(target, buf);
    glBufferData(target, size, data, usage);
    glBindBuffer(target, 0);
    return buf;
}

void glw_update_buffer(GLuint buf, GLintptr offset,
                        GLsizeiptr size, const void *data) {
    glBindBuffer(GL_ARRAY_BUFFER, buf);
    glBufferSubData(GL_ARRAY_BUFFER, offset, size, data);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void glw_draw_instanced(GLenum mode, GLsizei index_count,
                         GLenum index_type, GLsizei instance_count) {
    glDrawElementsInstanced(mode, index_count, index_type, NULL, instance_count);
}

const GLWrapperState *glw_get_state(void) {
    return g_initialized ? &g_state : NULL;
}
