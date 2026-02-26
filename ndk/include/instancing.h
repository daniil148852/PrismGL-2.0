#pragma once

#include <GLES3/gl3.h>
#include <stdint.h>
#include <stdbool.h>
#include "prismgl.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct InstanceBatch {
    uint32_t            mesh_id;
    PrismGLInstanceData instances[PRISMGL_MAX_INSTANCES];
    uint32_t            count;

    GLuint vbo_instance;
    size_t vbo_capacity;

    bool dirty;
} InstanceBatch;

typedef struct InstanceRenderer {
    InstanceBatch batches[64];
    uint32_t      batch_count;

    GLuint program_instanced;
    int    u_view_proj;
    int    u_sampler;
} InstanceRenderer;

bool ir_init(InstanceRenderer *ir, GLuint program);
void ir_shutdown(InstanceRenderer *ir);

InstanceBatch *ir_get_or_create_batch(InstanceRenderer *ir, uint32_t mesh_id);
bool           ir_flush_batch(InstanceRenderer *ir, InstanceBatch *batch,
                               GLuint vao, GLuint ebo,
                               uint32_t index_count);
void           ir_reset_all(InstanceRenderer *ir);

#ifdef __cplusplus
}
#endif
