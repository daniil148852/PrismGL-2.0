package dev.prismgl.plugin

import android.view.Surface

object PrismGLNative {

    init {
        System.loadLibrary("prismgl")
    }

    @JvmStatic external fun nativeVersion(): String

    @JvmStatic external fun nativeInit(
        surface: Surface,
        renderWidth: Int,
        renderHeight: Int,
        displayWidth: Int,
        displayHeight: Int,
        backend: Int,
        upscaleMode: Int,
        upscaleFactor: Float,
        shaderCache: Boolean,
        instancing: Boolean,
        adaptiveFps: Boolean,
        targetFps: Int,
        cacheDir: String?
    ): Int

    @JvmStatic external fun nativeShutdown()

    @JvmStatic external fun nativeBeginFrame(): Int
    @JvmStatic external fun nativeEndFrame(): Int

    @JvmStatic external fun nativeSetUpscaleFactor(factor: Float): Int
    @JvmStatic external fun nativeSetTargetFps(fps: Int): Int

    @JvmStatic external fun nativeGetStats(): FloatArray
}
