#include "shader_cache.h"
#include "gl_wrapper.h"

#include <android/log.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#define LOG_TAG "PrismGL/SC"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO,  LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

#define SC_MAGIC   0x50524D43U
#define SC_MAX_BIN 524288

static uint32_t g_hits   = 0;
static uint32_t g_misses = 0;

static uint64_t fnv1a_hash(const char *s1, const char *s2) {
    uint64_t h = 14695981039346656037ULL;
    const uint64_t prime = 1099511628211ULL;
    while (*s1) { h ^= (uint8_t)*s1++; h *= prime; }
    while (*s2) { h ^= (uint8_t)*s2++; h *= prime; }
    return h;
}

static void cache_path(const ShaderCache *cache, uint64_t key, char *out, size_t out_sz) {
    snprintf(out, out_sz, "%s/%016llx.bin", cache->cache_dir, (unsigned long long)key);
}

static bool write_program_binary(const ShaderCache *cache, const ShaderCacheEntry *e) {
    if (!cache->persistent || !e->binary_data || e->binary_size == 0) return false;

    char path[512];
    cache_path(cache, e->key, path, sizeof(path));

    FILE *fp = fopen(path, "wb");
    if (!fp) return false;

    uint32_t header[4] = { SC_MAGIC, SHADER_CACHE_VERSION,
                            (uint32_t)e->binary_format, (uint32_t)e->binary_size };
    fwrite(header, sizeof(header), 1, fp);
    fwrite(e->binary_data, 1, e->binary_size, fp);
    fclose(fp);
    return true;
}

static bool read_program_binary(const ShaderCache *cache, uint64_t key,
                                 uint32_t *fmt, uint8_t **data, size_t *size) {
    char path[512];
    cache_path(cache, key, path, sizeof(path));

    FILE *fp = fopen(path, "rb");
    if (!fp) return false;

    uint32_t header[4];
    if (fread(header, sizeof(header), 1, fp) != 1) { fclose(fp); return false; }
    if (header[0] != SC_MAGIC || header[1] != SHADER_CACHE_VERSION) {
        fclose(fp);
        return false;
    }

    *fmt  = header[2];
    *size = header[3];

    if (*size == 0 || *size > SC_MAX_BIN) { fclose(fp); return false; }

    *data = (uint8_t *)malloc(*size);
    if (!*data) { fclose(fp); return false; }

    if (fread(*data, 1, *size, fp) != *size) {
        free(*data); *data = NULL;
        fclose(fp);
        return false;
    }

    fclose(fp);
    return true;
}

bool sc_init(ShaderCache *cache, const char *cache_dir, bool persistent) {
    memset(cache, 0, sizeof(*cache));
    cache->cache_dir  = cache_dir;
    cache->persistent = persistent;
    g_hits = g_misses = 0;

    if (persistent) {
        struct stat st;
        if (stat(cache_dir, &st) != 0) {
            mkdir(cache_dir, 0755);
        }
        sc_load_from_disk(cache);
    }
    return true;
}

void sc_shutdown(ShaderCache *cache) {
    for (uint32_t i = 0; i < cache->count; i++) {
        ShaderCacheEntry *e = &cache->entries[i];
        if (e->program) glDeleteProgram(e->program);
        free(e->binary_data);
    }
    memset(cache, 0, sizeof(*cache));
}

GLuint sc_get_or_compile(ShaderCache *cache,
                          const char *vert_src, const char *frag_src) {
    uint64_t key = fnv1a_hash(vert_src, frag_src);

    for (uint32_t i = 0; i < cache->count; i++) {
        if (cache->entries[i].key == key && cache->entries[i].program) {
            g_hits++;
            LOGI("Shader cache HIT  key=%016llx", (unsigned long long)key);
            return cache->entries[i].program;
        }
    }

    g_misses++;

    uint32_t fmt  = 0;
    uint8_t *data = NULL;
    size_t   sz   = 0;

    if (cache->persistent && read_program_binary(cache, key, &fmt, &data, &sz)) {
        GLuint prog = glCreateProgram();
        glProgramBinary(prog, (GLenum)fmt, data, (GLsizei)sz);
        free(data);

        GLint ok = 0;
        glGetProgramiv(prog, GL_LINK_STATUS, &ok);
        if (ok) {
            LOGI("Shader cache DISK key=%016llx", (unsigned long long)key);
            g_hits++;
            g_misses--;

            if (cache->count < 256) {
                ShaderCacheEntry *e = &cache->entries[cache->count++];
                e->key     = key;
                e->program = prog;
            }
            return prog;
        }
        LOGE("Disk binary stale for key=%016llx, recompiling", (unsigned long long)key);
        glDeleteProgram(prog);
    }

    GLuint vert = glw_create_shader(GL_VERTEX_SHADER,   vert_src);
    GLuint frag = glw_create_shader(GL_FRAGMENT_SHADER, frag_src);
    if (!vert || !frag) {
        if (vert) glDeleteShader(vert);
        if (frag) glDeleteShader(frag);
        return 0;
    }

    GLuint prog = glw_link_program(vert, frag);
    glDeleteShader(vert);
    glDeleteShader(frag);
    if (!prog) return 0;

    LOGI("Shader cache MISS key=%016llx compiled", (unsigned long long)key);

    if (cache->count < 256) {
        ShaderCacheEntry *e = &cache->entries[cache->count++];
        e->key     = key;
        e->program = prog;
        e->dirty   = true;

        GLint bin_len = 0;
        glGetProgramiv(prog, GL_PROGRAM_BINARY_LENGTH, &bin_len);
        if (bin_len > 0 && bin_len <= SC_MAX_BIN) {
            e->binary_data = (uint8_t *)malloc(bin_len);
            if (e->binary_data) {
                glGetProgramBinary(prog, bin_len, NULL,
                                   (GLenum *)&e->binary_format,
                                   e->binary_data);
                e->binary_size = (size_t)bin_len;
                if (cache->persistent) write_program_binary(cache, e);
            }
        }
    }

    return prog;
}

bool sc_flush_to_disk(const ShaderCache *cache) {
    if (!cache->persistent) return true;
    bool ok = true;
    for (uint32_t i = 0; i < cache->count; i++) {
        const ShaderCacheEntry *e = &cache->entries[i];
        if (e->dirty && e->binary_data) {
            ok &= write_program_binary(cache, e);
        }
    }
    return ok;
}

bool sc_load_from_disk(ShaderCache *cache) {
    (void)cache;
    return true;
}

uint32_t sc_hit_count(const ShaderCache *cache) {
    (void)cache;
    return g_hits;
}

uint32_t sc_miss_count(const ShaderCache *cache) {
    (void)cache;
    return g_misses;
}

void sc_reset_stats(ShaderCache *cache) {
    (void)cache;
    g_hits = g_misses = 0;
}
