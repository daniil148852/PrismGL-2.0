package dev.prismgl.plugin

import android.app.Activity
import android.content.Intent
import android.os.Bundle
import android.util.Log
import android.widget.Toast

class PluginRegistrationActivity : Activity() {

    companion object {
        private const val TAG = "PrismGL/RegActivity"
        const val ACTION_REGISTER   = "dev.prismgl.plugin.REGISTER"
        const val ACTION_UNREGISTER = "dev.prismgl.plugin.UNREGISTER"
        const val ACTION_STATUS     = "dev.prismgl.plugin.STATUS"
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)

        val action = intent?.action ?: Intent.ACTION_MAIN

        when (action) {
            ACTION_REGISTER -> {
                LauncherRegistry.register(this)
                val launchers = LauncherRegistry.registeredLaunchers(this)
                val msg = if (launchers.isEmpty()) {
                    "PrismGL: no supported launchers found"
                } else {
                    "PrismGL registered with: ${launchers.joinToString { it.displayName }}"
                }
                Toast.makeText(this, msg, Toast.LENGTH_LONG).show()
                Log.i(TAG, msg)
                setResult(RESULT_OK)
            }

            ACTION_UNREGISTER -> {
                LauncherRegistry.unregister(this)
                Toast.makeText(this, "PrismGL: unregistered from all launchers", Toast.LENGTH_SHORT).show()
                setResult(RESULT_OK)
            }

            ACTION_STATUS -> {
                val launchers = LauncherRegistry.registeredLaunchers(this)
                val version   = PrismGLNative.nativeVersion()
                val msg = buildString {
                    appendLine("PrismGL v$version")
                    if (launchers.isEmpty()) {
                        appendLine("Not registered with any launcher")
                    } else {
                        launchers.forEach { appendLine("• ${it.displayName}") }
                    }
                }
                Toast.makeText(this, msg.trim(), Toast.LENGTH_LONG).show()
                Log.i(TAG, msg)
                setResult(RESULT_OK)
            }

            Intent.ACTION_MAIN -> {
                LauncherRegistry.register(this)
                val launchers = LauncherRegistry.registeredLaunchers(this)
                if (launchers.isEmpty()) {
                    Toast.makeText(
                        this,
                        "PrismGL v${PrismGLNative.nativeVersion()} installed. No supported launchers detected.",
                        Toast.LENGTH_LONG
                    ).show()
                } else {
                    Toast.makeText(
                        this,
                        "PrismGL v${PrismGLNative.nativeVersion()} ready for: ${launchers.joinToString { it.displayName }}",
                        Toast.LENGTH_LONG
                    ).show()
                }
                setResult(RESULT_OK)
            }

            else -> {
                Log.w(TAG, "Unknown action: $action")
                setResult(RESULT_CANCELED)
            }
        }

        finish()
    }
}
