#pragma once

#include <GLES3/gl3.h>
#include <EGL/egl.h>
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct GLWrapperState {
    EGLDisplay  egl_display;
    EGLSurface  egl_surface;
    EGLContext  egl_context;
    int         gl_major;
    int         gl_minor;
    bool        has_instancing;
    bool        has_multi_draw;
    bool        has_ssbo;
    bool        has_ubo;
    bool        angle_vulkan_backend;
} GLWrapperState;

bool     glw_init(EGLNativeWindowType window, int width, int height);
void     glw_shutdown(void);

bool     glw_make_current(void);
bool     glw_swap_buffers(void);

bool     glw_probe_extensions(GLWrapperState *state);

GLuint   glw_create_shader(GLenum type, const char *src);
GLuint   glw_link_program(GLuint vert, GLuint frag);
void     glw_delete_program(GLuint program);

GLuint   glw_create_vao(void);
GLuint   glw_create_buffer(GLenum target, GLsizeiptr size,
                            const void *data, GLenum usage);
void     glw_update_buffer(GLuint buf, GLintptr offset,
                            GLsizeiptr size, const void *data);

void     glw_draw_instanced(GLenum mode, GLsizei index_count,
                             GLenum index_type, GLsizei instance_count);

const GLWrapperState *glw_get_state(void);

#ifdef __cplusplus
}
#endif
