package dev.prismgl.plugin

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.Service
import android.content.Context
import android.content.Intent
import android.os.Binder
import android.os.IBinder
import android.util.Log
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.cancel
import kotlinx.coroutines.delay
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch

class PrismGLService : Service() {

    private val scope = CoroutineScope(Dispatchers.Default + SupervisorJob())
    private val binder = LocalBinder()
    private var renderer: PrismGLRenderer? = null

    inner class LocalBinder : Binder() {
        fun getService(): PrismGLService = this@PrismGLService
    }

    override fun onCreate() {
        super.onCreate()
        createNotificationChannel()
        startForeground(NOTIFICATION_ID, buildNotification())
        Log.i(TAG, "PrismGLService started")
        startStatsReporting()
    }

    override fun onBind(intent: Intent?): IBinder = binder

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        when (intent?.action) {
            ACTION_STOP -> stopSelf()
        }
        return START_STICKY
    }

    override fun onDestroy() {
        renderer?.shutdown()
        renderer = null
        scope.cancel()
        Log.i(TAG, "PrismGLService stopped")
        super.onDestroy()
    }

    fun attachRenderer(r: PrismGLRenderer) {
        renderer = r
    }

    fun detachRenderer() {
        renderer = null
    }

    private fun startStatsReporting() {
        scope.launch {
            while (isActive) {
                delay(5_000)
                val stats = renderer?.getStats() ?: continue
                Log.d(TAG, "Stats: fps=${stats.fps.format(1)} " +
                        "dc=${stats.drawCalls} " +
                        "inst=${stats.instancesDrawn} " +
                        "sc_hits=${stats.shaderCacheHits}/${stats.shaderCacheHits + stats.shaderCacheMisses} " +
                        "scale=${stats.currentUpscaleFactor.format(2)}")
            }
        }
    }

    private fun createNotificationChannel() {
        val channel = NotificationChannel(
            CHANNEL_ID,
            "PrismGL Renderer",
            NotificationManager.IMPORTANCE_LOW
        ).apply {
            description = "PrismGL renderer service is active"
        }
        val nm = getSystemService(Context.NOTIFICATION_SERVICE) as NotificationManager
        nm.createNotificationChannel(channel)
    }

    private fun buildNotification(): Notification =
        Notification.Builder(this, CHANNEL_ID)
            .setContentTitle("PrismGL")
            .setContentText("Custom renderer active")
            .setSmallIcon(android.R.drawable.ic_menu_gallery)
            .build()

    private fun Float.format(decimals: Int) = "%.${decimals}f".format(this)

    companion object {
        private const val TAG             = "PrismGLService"
        private const val CHANNEL_ID      = "prismgl_service"
        private const val NOTIFICATION_ID = 1001
        const val ACTION_STOP             = "dev.prismgl.plugin.STOP_SERVICE"
    }
}
