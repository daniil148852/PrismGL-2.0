package dev.prismgl.plugin

data class PrismGLConfig(
    val renderWidth: Int         = 0,
    val renderHeight: Int        = 0,
    val displayWidth: Int        = 0,
    val displayHeight: Int       = 0,
    val backend: Backend         = Backend.GLES3,
    val upscaleMode: UpscaleMode = UpscaleMode.BILINEAR,
    val upscaleFactor: Float     = 1.0f,
    val shaderCacheEnabled: Boolean  = true,
    val instancingEnabled: Boolean   = true,
    val adaptiveFpsEnabled: Boolean  = true,
    val targetFps: Int           = 60,
    val cacheDir: String?        = null,
) {
    enum class Backend(val id: Int) {
        GLES3(0),
        VULKAN(1),
    }

    enum class UpscaleMode(val id: Int) {
        NONE(0),
        BILINEAR(1),
        FSR(2),
    }
}

data class PrismGLStats(
    val framesRendered: Int,
    val drawCalls: Int,
    val instancesDrawn: Int,
    val shaderCacheHits: Int,
    val shaderCacheMisses: Int,
    val avgFrameTimeMs: Float,
    val currentUpscaleFactor: Float,
    val gpuMemoryKb: Int,
) {
    val fps: Float get() = if (avgFrameTimeMs > 0f) 1000f / avgFrameTimeMs else 0f

    companion object {
        fun fromFloatArray(arr: FloatArray): PrismGLStats = PrismGLStats(
            framesRendered       = arr[0].toInt(),
            drawCalls            = arr[1].toInt(),
            instancesDrawn       = arr[2].toInt(),
            shaderCacheHits      = arr[3].toInt(),
            shaderCacheMisses    = arr[4].toInt(),
            avgFrameTimeMs       = arr[5],
            currentUpscaleFactor = arr[6],
            gpuMemoryKb          = arr[7].toInt(),
        )
    }
}
