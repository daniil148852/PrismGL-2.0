#include "instancing.h"
#include "gl_wrapper.h"

#include <android/log.h>
#include <string.h>
#include <stdlib.h>

#define LOG_TAG "PrismGL/IR"
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

#define INSTANCE_VBO_DIVISOR 1
#define INSTANCE_ATTRIB_BASE 2

static void setup_instance_attribs(void) {
    size_t stride = sizeof(PrismGLInstanceData);

    for (int col = 0; col < 4; col++) {
        GLuint loc = INSTANCE_ATTRIB_BASE + col;
        glEnableVertexAttribArray(loc);
        glVertexAttribPointer(loc, 4, GL_FLOAT, GL_FALSE,
                              (GLsizei)stride,
                              (void *)(offsetof(PrismGLInstanceData, model) + col * 4 * sizeof(float)));
        glVertexAttribDivisor(loc, INSTANCE_VBO_DIVISOR);
    }

    GLuint tint_loc = INSTANCE_ATTRIB_BASE + 4;
    glEnableVertexAttribArray(tint_loc);
    glVertexAttribPointer(tint_loc, 4, GL_FLOAT, GL_FALSE,
                          (GLsizei)stride,
                          (void *)offsetof(PrismGLInstanceData, tint));
    glVertexAttribDivisor(tint_loc, INSTANCE_VBO_DIVISOR);

    GLuint tex_loc = INSTANCE_ATTRIB_BASE + 5;
    glEnableVertexAttribArray(tex_loc);
    glVertexAttribIPointer(tex_loc, 1, GL_INT,
                           (GLsizei)stride,
                           (void *)offsetof(PrismGLInstanceData, texture_index));
    glVertexAttribDivisor(tex_loc, INSTANCE_VBO_DIVISOR);
}

bool ir_init(InstanceRenderer *ir, GLuint program) {
    memset(ir, 0, sizeof(*ir));
    ir->program_instanced = program;
    ir->u_view_proj = glGetUniformLocation(program, "u_view_proj");
    ir->u_sampler   = glGetUniformLocation(program, "u_samplers");
    return true;
}

void ir_shutdown(InstanceRenderer *ir) {
    for (uint32_t i = 0; i < ir->batch_count; i++) {
        InstanceBatch *b = &ir->batches[i];
        if (b->vbo_instance) glDeleteBuffers(1, &b->vbo_instance);
    }
    memset(ir, 0, sizeof(*ir));
}

InstanceBatch *ir_get_or_create_batch(InstanceRenderer *ir, uint32_t mesh_id) {
    for (uint32_t i = 0; i < ir->batch_count; i++) {
        if (ir->batches[i].mesh_id == mesh_id) return &ir->batches[i];
    }

    if (ir->batch_count >= 64) {
        LOGE("Instance renderer batch table full");
        return NULL;
    }

    InstanceBatch *b = &ir->batches[ir->batch_count++];
    memset(b, 0, sizeof(*b));
    b->mesh_id = mesh_id;

    glGenBuffers(1, &b->vbo_instance);
    glBindBuffer(GL_ARRAY_BUFFER, b->vbo_instance);
    glBufferData(GL_ARRAY_BUFFER,
                 PRISMGL_MAX_INSTANCES * sizeof(PrismGLInstanceData),
                 NULL, GL_DYNAMIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    b->vbo_capacity = PRISMGL_MAX_INSTANCES;

    return b;
}

bool ir_flush_batch(InstanceRenderer *ir, InstanceBatch *batch,
                     GLuint vao, GLuint ebo,
                     uint32_t index_count) {
    if (!batch || batch->count == 0) return true;

    glBindVertexArray(vao);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
    glBindBuffer(GL_ARRAY_BUFFER, batch->vbo_instance);

    if (batch->dirty) {
        glBufferSubData(GL_ARRAY_BUFFER, 0,
                        batch->count * sizeof(PrismGLInstanceData),
                        batch->instances);
        batch->dirty = false;
    }

    setup_instance_attribs();

    glUseProgram(ir->program_instanced);
    glw_draw_instanced(GL_TRIANGLES, (GLsizei)index_count,
                        GL_UNSIGNED_SHORT, (GLsizei)batch->count);

    glBindVertexArray(0);
    return true;
}

void ir_reset_all(InstanceRenderer *ir) {
    for (uint32_t i = 0; i < ir->batch_count; i++) {
        ir->batches[i].count = 0;
        ir->batches[i].dirty = false;
    }
}
