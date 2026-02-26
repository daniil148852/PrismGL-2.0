package dev.prismgl.plugin

import android.content.Context
import android.content.SharedPreferences
import android.util.Log

object LauncherRegistry {

    private const val TAG   = "PrismGL/Registry"
    private const val PREFS = "prismgl_launchers"

    data class LauncherEntry(
        val packageName: String,
        val displayName: String,
        val registered: Boolean,
        val timestampMs: Long,
    )

    private val knownLaunchers = listOf(
        "com.mojang.minecraftpe"      to "Minecraft PE",
        "net.kdt.pojavlaunch"         to "PojavLauncher",
        "net.kdt.pojavlaunch.debug"   to "PojavLauncher (Debug)",
        "com.multicraft.game"         to "MultiCraft",
        "com.mcreator.android"        to "MCreator",
        "com.tbfly.pclauncher"        to "PCL2/Mobile",
        "dev.pvme.launcher"           to "PVME Launcher",
    )

    fun register(context: Context) {
        val prefs = prefs(context)
        val editor = prefs.edit()
        var count = 0

        knownLaunchers.forEach { (pkg, name) ->
            if (isPackageInstalled(context, pkg)) {
                editor.putBoolean("registered_$pkg", true)
                editor.putLong("ts_$pkg", System.currentTimeMillis())
                Log.i(TAG, "Registered with launcher: $name ($pkg)")
                count++
            }
        }

        editor.putString("prismgl_version", PrismGLNative.nativeVersion())
        editor.apply()

        Log.i(TAG, "Registered with $count launcher(s)")
    }

    fun unregister(context: Context) {
        prefs(context).edit().clear().apply()
        Log.i(TAG, "Unregistered from all launchers")
    }

    fun registeredLaunchers(context: Context): List<LauncherEntry> {
        val prefs = prefs(context)
        return knownLaunchers.mapNotNull { (pkg, name) ->
            val registered = prefs.getBoolean("registered_$pkg", false)
            val ts = prefs.getLong("ts_$pkg", 0L)
            if (registered) LauncherEntry(pkg, name, true, ts) else null
        }
    }

    private fun isPackageInstalled(context: Context, packageName: String): Boolean = try {
        context.packageManager.getPackageInfo(packageName, 0)
        true
    } catch (_: Exception) {
        false
    }

    private fun prefs(context: Context): SharedPreferences =
        context.getSharedPreferences(PREFS, Context.MODE_PRIVATE)
}
