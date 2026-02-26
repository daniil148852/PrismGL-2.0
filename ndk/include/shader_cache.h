#pragma once

#include <GLES3/gl3.h>
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SHADER_CACHE_VERSION 1

typedef struct ShaderCacheEntry {
    uint64_t key;
    GLuint   program;
    uint32_t binary_format;
    uint8_t *binary_data;
    size_t   binary_size;
    bool     dirty;
} ShaderCacheEntry;

typedef struct ShaderCache {
    ShaderCacheEntry entries[256];
    uint32_t         count;
    const char      *cache_dir;
    bool             persistent;
} ShaderCache;

bool   sc_init(ShaderCache *cache, const char *cache_dir, bool persistent);
void   sc_shutdown(ShaderCache *cache);

GLuint sc_get_or_compile(ShaderCache *cache,
                          const char *vert_src, const char *frag_src);

bool   sc_flush_to_disk(const ShaderCache *cache);
bool   sc_load_from_disk(ShaderCache *cache);

uint32_t sc_hit_count(const ShaderCache *cache);
uint32_t sc_miss_count(const ShaderCache *cache);
void     sc_reset_stats(ShaderCache *cache);

#ifdef __cplusplus
}
#endif
