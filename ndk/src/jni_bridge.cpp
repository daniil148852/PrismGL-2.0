#include <jni.h>
#include "prismgl.h"
#include "gl_wrapper.h"

#include <android/log.h>
#include <android/native_window.h>
#include <android/native_window_jni.h>
#include <string.h>

#define LOG_TAG "PrismGL/JNI"
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

#define JNI_PRISMGL(ret, name) \
    JNIEXPORT ret JNICALL Java_dev_prismgl_plugin_PrismGLNative_##name

static ANativeWindow *g_window = NULL;

extern "C" {

JNI_PRISMGL(jint, nativeInit)(JNIEnv *env, jclass cls,
                               jobject surface,
                               jint render_w, jint render_h,
                               jint display_w, jint display_h,
                               jint backend, jint upscale_mode,
                               jfloat upscale_factor,
                               jboolean shader_cache,
                               jboolean instancing,
                               jboolean adaptive_fps,
                               jint target_fps,
                               jstring cache_dir_j) {
    (void)cls;

    g_window = ANativeWindow_fromSurface(env, surface);
    if (!g_window) {
        LOGE("ANativeWindow_fromSurface failed");
        return PRISMGL_ERROR_INIT;
    }

    if (!glw_init(g_window, display_w, display_h)) {
        ANativeWindow_release(g_window);
        g_window = NULL;
        return PRISMGL_ERROR_INIT;
    }

    const char *cache_dir = NULL;
    if (cache_dir_j) {
        cache_dir = env->GetStringUTFChars(cache_dir_j, NULL);
    }

    PrismGLConfig cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.render_width         = render_w;
    cfg.render_height        = render_h;
    cfg.display_width        = display_w;
    cfg.display_height       = display_h;
    cfg.backend              = (PrismGLBackend)backend;
    cfg.upscale_mode         = (PrismGLUpscaleMode)upscale_mode;
    cfg.upscale_factor       = upscale_factor;
    cfg.shader_cache_enabled = (bool)shader_cache;
    cfg.instancing_enabled   = (bool)instancing;
    cfg.adaptive_fps_enabled = (bool)adaptive_fps;
    cfg.target_fps           = target_fps;
    cfg.cache_dir            = cache_dir;

    PrismGLStatus status = prismgl_init(&cfg);

    if (cache_dir_j && cache_dir) {
        env->ReleaseStringUTFChars(cache_dir_j, cache_dir);
    }

    return (jint)status;
}

JNI_PRISMGL(void, nativeShutdown)(JNIEnv *env, jclass cls) {
    (void)env; (void)cls;
    prismgl_shutdown();
    glw_shutdown();
    if (g_window) {
        ANativeWindow_release(g_window);
        g_window = NULL;
    }
}

JNI_PRISMGL(jint, nativeBeginFrame)(JNIEnv *env, jclass cls) {
    (void)env; (void)cls;
    return (jint)prismgl_begin_frame();
}

JNI_PRISMGL(jint, nativeEndFrame)(JNIEnv *env, jclass cls) {
    (void)env; (void)cls;
    return (jint)prismgl_end_frame();
}

JNI_PRISMGL(jint, nativeSetUpscaleFactor)(JNIEnv *env, jclass cls, jfloat factor) {
    (void)env; (void)cls;
    return (jint)prismgl_set_upscale_factor(factor);
}

JNI_PRISMGL(jint, nativeSetTargetFps)(JNIEnv *env, jclass cls, jint fps) {
    (void)env; (void)cls;
    return (jint)prismgl_set_target_fps(fps);
}

JNI_PRISMGL(jfloatArray, nativeGetStats)(JNIEnv *env, jclass cls) {
    (void)cls;
    PrismGLStats stats;
    prismgl_get_stats(&stats);

    jfloatArray arr = env->NewFloatArray(8);
    if (!arr) return NULL;

    jfloat vals[8] = {
        (jfloat)stats.frames_rendered,
        (jfloat)stats.draw_calls,
        (jfloat)stats.instances_drawn,
        (jfloat)stats.shader_cache_hits,
        (jfloat)stats.shader_cache_misses,
        stats.avg_frame_time_ms,
        stats.current_upscale_factor,
        (jfloat)stats.gpu_memory_kb,
    };
    env->SetFloatArrayRegion(arr, 0, 8, vals);
    return arr;
}

JNI_PRISMGL(jstring, nativeVersion)(JNIEnv *env, jclass cls) {
    (void)cls;
    char buf[32];
    snprintf(buf, sizeof(buf), "%d.%d.%d",
             PRISMGL_VERSION_MAJOR, PRISMGL_VERSION_MINOR, PRISMGL_VERSION_PATCH);
    return env->NewStringUTF(buf);
}

} // extern "C"
