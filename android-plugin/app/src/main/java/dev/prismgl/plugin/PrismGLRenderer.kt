package dev.prismgl.plugin

import android.util.Log
import android.view.Surface
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.cancel
import kotlinx.coroutines.delay
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch

class PrismGLRenderer(private val config: PrismGLConfig) {

    private val scope = CoroutineScope(Dispatchers.Default + SupervisorJob())
    private var renderJob: Job? = null
    private var initialized = false

    fun init(surface: Surface): Boolean {
        val result = PrismGLNative.nativeInit(
            surface         = surface,
            renderWidth     = config.renderWidth,
            renderHeight    = config.renderHeight,
            displayWidth    = config.displayWidth,
            displayHeight   = config.displayHeight,
            backend         = config.backend.id,
            upscaleMode     = config.upscaleMode.id,
            upscaleFactor   = config.upscaleFactor,
            shaderCache     = config.shaderCacheEnabled,
            instancing      = config.instancingEnabled,
            adaptiveFps     = config.adaptiveFpsEnabled,
            targetFps       = config.targetFps,
            cacheDir        = config.cacheDir,
        )

        initialized = (result == 0)
        if (!initialized) {
            Log.e(TAG, "PrismGLNative.nativeInit failed with code $result")
        }
        return initialized
    }

    fun startRenderLoop(onFrame: (() -> Unit)? = null) {
        if (!initialized) return
        val targetMs = 1000L / config.targetFps.coerceAtLeast(1)

        renderJob = scope.launch {
            while (isActive) {
                val frameStart = System.currentTimeMillis()

                PrismGLNative.nativeBeginFrame()
                onFrame?.invoke()
                PrismGLNative.nativeEndFrame()

                val elapsed = System.currentTimeMillis() - frameStart
                val remaining = targetMs - elapsed
                if (remaining > 0) delay(remaining)
            }
        }
    }

    fun stopRenderLoop() {
        renderJob?.cancel()
        renderJob = null
    }

    fun setUpscaleFactor(factor: Float) {
        if (initialized) PrismGLNative.nativeSetUpscaleFactor(factor)
    }

    fun setTargetFps(fps: Int) {
        if (initialized) PrismGLNative.nativeSetTargetFps(fps)
    }

    fun getStats(): PrismGLStats? {
        if (!initialized) return null
        return PrismGLStats.fromFloatArray(PrismGLNative.nativeGetStats())
    }

    fun shutdown() {
        stopRenderLoop()
        if (initialized) {
            PrismGLNative.nativeShutdown()
            initialized = false
        }
        scope.cancel()
    }

    companion object {
        private const val TAG = "PrismGLRenderer"
    }
}
